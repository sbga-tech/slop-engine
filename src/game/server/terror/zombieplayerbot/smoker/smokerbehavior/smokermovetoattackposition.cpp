// SmokerMoveToAttackPosition.cpp	
// Author: Michael Booth, June 2008

#include "cbase.h"

#include "abilities/baseability.h"

#include "zombiebot/infected/infected.h"
#include "../smoker.h"
#include "smokermovetoattackposition.h"
#include "smokertonguevictim.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar TongueRange;


//----------------------------------------------------------------------------------------
/**
 * For use with SearchSurroundingAreas().  Finds high area(s) with LOS to victim.
 */
class TongueAttackPositionScan
{
public:
	struct AttackArea
	{
		TerrorNavArea *area;
		float height;			// delta height above victim
	};

	TongueAttackPositionScan( Smoker *me, CTerrorPlayer *victim )
	{
		m_me = me;
		m_myArea = me->GetLastKnownArea();
		m_victim = victim;
		m_victimArea = victim->GetLastKnownArea();
		m_attackHeightSum = 0.0f;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >( baseArea );
		TerrorNavArea *fromArea = static_cast< TerrorNavArea * >( baseArea->GetParent() );

		if ( area && m_myArea && m_victimArea )
		{
			Vector onMyArea, onVictimArea;
			area->GetClosestPointOnArea( m_victimArea->GetCenter(), &onMyArea );
			m_victimArea->GetClosestPointOnArea( area->GetCenter(), &onVictimArea );

			if ( !area->IsCompletelyVisible( m_victimArea ) )
			{
				// cannot see victim's area from this area - not usable
				return true;
			}

			if ( ( onMyArea - onVictimArea ).IsLengthGreaterThan( 0.9f * TongueRange.GetFloat() ) )
			{
				// too far away for my tongue to reach
				return true;
			}

			InfectedPathCost reachable( m_me );
			if ( reachable( area, fromArea, NULL, NULL, 1.0f ) < 0.0f )
			{
				// not reachable
				return true;
			}

			// keep high area(s) we find
			if ( area->GetCenter().z > m_victim->GetAbsOrigin().z + StepHeight )
			{
				AttackArea attack;
				attack.area = area;
				attack.height = area->GetCenter().z - m_victim->GetAbsOrigin().z;
				m_attackAreaVector.AddToTail( attack );
				m_attackHeightSum += attack.height;
			}
		}

		return true;
	}

	// pick a random area, weighting higher areas as more likely
	TerrorNavArea *SelectAttackArea( void )
	{
		if ( m_attackAreaVector.Count() == 0 )
		{
			return NULL;
		}

		float which = RandomFloat( 0, m_attackHeightSum - 1.0f );

		for( int i=0; i<m_attackAreaVector.Count(); ++i )
		{
			const AttackArea &attack = m_attackAreaVector[i];

			which -= attack.height;

			if ( which <= 0.0f )
			{
				return attack.area;
			}
		}

		return NULL;
	}

	Smoker *m_me;
	TerrorNavArea *m_myArea;
	CTerrorPlayer *m_victim;
	TerrorNavArea *m_victimArea;

	CUtlVector< AttackArea > m_attackAreaVector;
	float m_attackHeightSum;
};



//----------------------------------------------------------------------------------------
SmokerMoveToAttackPosition::SmokerMoveToAttackPosition( CTerrorPlayer *victim )
{
	m_victim = victim;
}


//----------------------------------------------------------------------------------------
void SmokerMoveToAttackPosition::ComputePath( Smoker *me )
{
	if ( !m_victim.Get() )
		return;

	if ( me->GetLocomotionInterface()->IsScrambling() )
	{
		return;
	}

	m_repathTimer.Start( 3.0f );

	TongueAttackPositionScan scout( me, m_victim );
	SearchSurroundingAreas( me->GetLastKnownArea(), me->GetAbsOrigin(), scout, 1.25f * TongueRange.GetFloat() );

	TerrorNavArea *attackArea = scout.SelectAttackArea();

	if ( attackArea == NULL )
	{
		if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
		{
			ConColorMsg( Color( 255, 255, 255, 255 ), "Can't find a good attack area, moving directly towards victim" );
		}

		// move closer and try again
		attackArea = m_victim->GetLastKnownArea();
		m_forceRepathTimer.Start( 2.0f );
	}

	if ( attackArea == NULL )
	{
		return;
	}

	if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
	{
		attackArea->DrawFilled( 255, 255, 0, 255, 999.0f );
	}

	// build path
	SmokerPathCost cost( me, m_victim );
	m_path.Compute( me, attackArea->GetCenter(), cost );
}


//----------------------------------------------------------------------------------------
ActionResult< Smoker > SmokerMoveToAttackPosition::OnStart( Smoker *me, Action< Smoker > *priorAction )
{
	ComputePath( me );

	return Continue();
}


//----------------------------------------------------------------------------------------
ActionResult< Smoker > SmokerMoveToAttackPosition::Update( Smoker *me, float interval )
{
	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability == NULL )
	{
		return Done( "No ability!" );
	}

	// look for opportunistic attacks
	CTerrorPlayer *victim = me->ChooseVictim( m_victim );

	if ( victim )
	{
		// watch our victim
		me->GetBodyInterface()->AimHeadTowards( victim, IBody::IMPORTANT, 1.0f, NULL, "Aiming at victim" );

		if ( ability->HasAbilityTarget() )
		{
			// attack!
			return ChangeTo( new SmokerTongueVictim( victim ), "Victim is close, attack!" );
		}
		else if ( m_victim.Get() == NULL || victim->entindex() != m_victim->entindex() )
		{
			// we changed victims - start over
			return ChangeTo( new SmokerMoveToAttackPosition( victim ), "Changing to new victim" );
		}
	}

	// move into attack position
	m_path.Update( me );

	if ( !m_path.IsValid() )
	{
		// stop so we dont slip off our ledge
		me->SetAbsVelocity( vec3_origin );
	}

	ILocomotion *mover = me->GetLocomotionInterface();

	if ( !mover->IsScrambling() )
	{
		if ( m_forceRepathTimer.HasStarted() && m_forceRepathTimer.IsElapsed() )
		{
			// we want to rethink our path
			ComputePath( me );
		}
		else if ( !m_path.IsValid() && m_repathTimer.IsElapsed() )
		{
			// we have reached our goal, or failed to follow our path
			ComputePath( me );
		}
	}


	return Continue();
}


//----------------------------------------------------------------------------------------
EventDesiredResult< Smoker > SmokerMoveToAttackPosition::OnStuck( Smoker *me )
{
	m_forceRepathTimer.Start( 0.1f );

	return TryContinue();
}

