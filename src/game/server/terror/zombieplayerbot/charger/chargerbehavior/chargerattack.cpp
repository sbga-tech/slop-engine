//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "director.h"
#include "abilities/baseability.h"
#include "nextbot/nextbotbodyinterface.h"
#include "nextbot/nextbotvisioninterface.h"
#include "nextbot/nextbotlocomotioninterface.h"

#include "../charger.h"
#include "chargerattack.h"
#include "chargerassault.h"
#include "chargerchargeatvictim.h"
#include "chargerevade.h"
#include "nextbot/behavior/behaviormoveto.h"
#include "zombiebot/infected/infected.h"		// for path cost

#include "director_scriptedevents.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar ZombieAttackFlowRange;

extern ConVar z_charge_max_speed;
extern ConVar z_charge_duration;
extern ConVar z_charge_interval;

#define CHARGER_NAV_MESH_CHECK_INTERVAL	10.0f

//----------------------------------------------------------------------------------------------
ChargerAttack::ChargerAttack( void ) : m_chasePath( ChasePath::LEAD_SUBJECT )
{
	m_victim = NULL;
	m_ForceAttackTimer.Invalidate();
	m_InhibitMeleeTimer.Invalidate();
	m_NextNavMeshCheckTimer.Invalidate();
}

//----------------------------------------------------------------------------------------------
ActionResult< Charger > ChargerAttack::OnStart( Charger *me, Action< Charger > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	m_NextNavMeshCheckTimer.Invalidate();

	m_StuckJumpTimer.Start();

	return Continue();
}

//----------------------------------------------------------------------------------------------
ActionResult< Charger > ChargerAttack::Update( Charger *me, float interval )
{
	IBody *body = me->GetBodyInterface();
	ILocomotion *mover = me->GetLocomotionInterface();
	bool bIsChasing = false;

	//----------
	// Every few seconds we make sure we're on the nav mesh, since we may have moved off of it during a charge.
	//----------
	if( m_NextNavMeshCheckTimer.HasStarted() && m_NextNavMeshCheckTimer.IsElapsed() && me->GetLastKnownArea() != NULL )
	{
		m_NextNavMeshCheckTimer.Invalidate();

		if ( !me->GetLastKnownArea()->Contains( me->GetAbsOrigin() ) )
		{
			// Oops, we're off the mesh!
			return SuspendFor( new ChargerReturnToNavMesh, "Off the mesh, returning" );
		}
	}

	//----------
	// select our victim.
	//----------
	m_victim = me->ChooseVictim( m_victim, CHOOSE_VICTIM_IGNORE_INCAP );

	//----------
	// Handle not having a suitable victim.
	//----------
	if ( m_victim.Get() == NULL || !m_victim->IsAlive() )
	{
		// This code will just leave me standing around. Hopefully the next time through
		// the call to ChooseVictim will locate someone for me to chase.
		mover->Stop();
		return Continue();
	}

	//----------
	// if we're on a ladder, just follow our path until we're off of it
	//----------
	if ( m_chasePath.IsValid() && me->GetLocomotionInterface()->IsUsingLadder() )
	{
		InfectedPathCost cost( me );
		m_chasePath.Update( me, m_victim, cost );
		return Continue();
	}

	//----------
	// watch our victim
	//----------
	body->AimHeadTowards( m_victim, IBody::IMPORTANT, 1.0f );

	//----------
	// Handle laying an ambush. In this case, the charger is hiding somewhere waiting for 
	// the survivors to come by or for an opportunity to blend in with a mob.
	//----------
	if( me->IsTryingToAmbush() && !me->ShouldRetreatToCover() )
	{
		// First, see if anything environmental is happening that should send us right into battle. Catch on fire, become exposed, finale starts, etc.
		if( me->IsOnFire() || TheDirector->IsFinale() || TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive() || TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR ) || me->ShouldAdvanceOnSurvivors() )
		{
			// Get in there and fight!
			me->TryToAmbush( false );
		}

		// Nothing has FORCED us to give up our ambush. Now we check to see if we want to do so.
		if ( TheDirector->GetTimeUntilNextMob() < 2.0f || me->IsBehind( m_victim ) )
		{
			// We're either being exposed to the survivors or trying to blend into a mob.
			me->TryToAmbush( false );
		}

		return Continue();
	}

	if ( m_victim->IsRevivingSelf() )
	{
		// get outta there!
		return SuspendFor( new ChargerEvade, "Let the survivor get back up!" );
	}

	if ( me->ShouldRetreatToCover() )
	{
		// get outta there!
		return SuspendFor( new ChargerEvade, "Director told me to retreat!" );
	}

	//----------
	// If we get this far, we have a victim and intend to chase or attack them.
	//----------
	const float chaseRange = 36.0f;
	if ( me->IsRangeGreaterThan( m_victim, chaseRange ) )
	{
		// chase after them!
		InfectedPathCost cost( me );
		m_chasePath.Update( me, m_victim, cost );

		bIsChasing = true;

		if ( !m_chasePath.WasUpdateSuccessful() )
		{
			// no valid path - we're about to execute the fallback that blindly moves us towards our victim. We should
			// run off and evade if we're close to the victim (10 feet in 2D) and the victim is 3 feet or more higher than me.
			// The chances that I'll be able to reach them are very slim (they're on a porch or something) so I should just run off.
			if( ShouldEvadeVictim( me, m_victim ) )
			{
				return SuspendFor( new ChargerEvade );
			}

			// Fallthrough and just blindly drive towards them.
			me->GetLocomotionInterface()->Approach( m_victim->GetAbsOrigin() );
		}

#if 0
		// Commented out at the request of SteveB until after PAX
		if( me->GetLocomotionInterface()->IsStuck() )
		{
			// Because the charger can only attack by touching a survivor, it's important to deal
			// aggressively with stuck situations. Jump if we're stuck, not more frequently than
			// 10 seconds. This could be improved with a little tracing to prevent jumping when
			// a jump would not help.
			if( m_StuckJumpTimer.GetElapsedTime() > 10.0f )
			{
				m_StuckJumpTimer.Start();
				me->PressJumpButton();				
			}
		}
#endif
	}

	//----------
	// Figure out if we should chase, charge, melee or evade
	//----------
	if( !mover->IsUsingLadder() )
	{
		const float flMeleeRange = 36.0f;

		if( me->IsCustomAbilityReadyToFire() )
		{
			if( ShouldChargeAtVictim( me, m_victim ) )
			{
				// Do it. Fire off the charge! If you're trying to ambush, don't try anymore.
				me->TryToAmbush( false );
				m_InhibitMeleeTimer.Start( 3.0f );
				return SuspendFor( new ChargerChargeAtVictim( m_victim ), "Charging!!" );
			}
			else
			{
				// We are able to charge according to the ability, but the local circumstances prevent it.
				// What shall we do instead? Right now, nothing. Keep chasing until circumstances are right,
				// or we get close enough to melee.
			}
		}

		// We have not decided to charge, or we are unable to charge. We should
		// now choose to chase, melee or evade.
		if( m_InhibitMeleeTimer.IsElapsed() )
		{
			if ( me->IsRangeLessThan( m_victim, flMeleeRange ) )
			{
				if( UTIL_IsFacingWithinTolerance( me, m_victim, 0.8f ) )
				{
					// We're close enough to punch, and facing the enemy. 
					trace_t trace;

					UTIL_TraceLine( me->WorldSpaceCenter(), m_victim->WorldSpaceCenter(), MASK_SOLID, me, COLLISION_GROUP_NONE, &trace );

					if( trace.fraction == 1.0f || trace.m_pEnt == m_victim )
					{
						me->PressMeleeButton();
					}
				}
				else if( !bIsChasing && ShouldEvadeVictim( me, m_victim ) )
				{
					// Sometimes when I'm not chasing and can't aqcuire a facing on 
					// my victim, it's an evade situation.
					return SuspendFor( new ChargerEvade );
				}
			}
		}
	}

	return Continue();
}

//----------------------------------------------------------------------------------------------
// If I'm within 10 feet of my enemy in 2d, but they have a 3 feet or better height advantage on
// me, I should evade right now and try to attack again sometime in the near future.
//----------------------------------------------------------------------------------------------
bool ChargerAttack::ShouldEvadeVictim( Charger *me, CTerrorPlayer *pVictim )
{
	float flDiff = pVictim->GetAbsOrigin().z - me->GetAbsOrigin().z;
	if( flDiff > 36.0f )
	{
		Vector vecDiff = pVictim->GetAbsOrigin() - me->GetAbsOrigin();
		if( vecDiff.Length2DSqr() <= Square( 120.0f ) )
		{
			return true;
		}
	}

	return false;
}

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
ActionResult< Charger > ChargerAttack::OnSuspend( Charger *me, Action< Charger > *interruptingAction )
{
	return Continue();
}

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
ActionResult< Charger >	ChargerAttack::OnResume( Charger *me, Action< Charger > *interruptingAction )
{
	CTerrorPlayer *pMyTerrorPlayer = ToTerrorPlayer( me );
	if( pMyTerrorPlayer != NULL && pMyTerrorPlayer->GetQueuedPummelVictim() != NULL )
	{
		m_InhibitMeleeTimer.Start( 2.0f );
	}

	// Throw away any leftover path.
	m_chasePath.Invalidate();

	// Check right away that we didn't charge off the mesh
	m_NextNavMeshCheckTimer.Start( 0.1f );

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerAttack::OnInjured( Charger *me, const CTakeDamageInfo &info )
{
	// take it and attack anyway. The UPDATE code will try to evade if necessary.
	return TryToSustain( RESULT_IMPORTANT );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerAttack::OnContact( Charger *me, CBaseEntity *other, CGameTrace *result )
{
	CTerrorPlayer *player = ToTerrorPlayer( other );
	if ( player && player->GetTeamNumber() == TEAM_SURVIVOR && !player->IsIncapacitated() )
	{
		// if this survivor lands on our head, run off. Otherwise, we just stand under them
		// doing small circles, looking idiotic (sjb)
		if( other->GetAbsOrigin().z > me->EyePosition().z )
		{
			return TrySuspendFor( new ChargerEvade, RESULT_IMPORTANT, "Getting out from under survivor" );
		}

		// don't change targets if our victim is "IT"
		if ( m_victim.Get() == NULL || !m_victim->IsPlayer() || !ToTerrorPlayer( m_victim )->IsIT() )
		{
			// change targets
			m_victim = player;
		}
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerAttack::OnShoved( Charger *me, CBaseEntity *pusher )
{
	// Do not be bashed.
	return TryToSustain();
}

EventDesiredResult< Charger > ChargerAttack::OnStuck( Charger *me )
{
	return TryToSustain();
}

//----------------------------------------------------------------------------------------------
/**
* Commanded to attack, probably due to Charger vomit IT
*/
EventDesiredResult< Charger > ChargerAttack::OnCommandAttack( Charger *me, CBaseEntity *victim )
{
	if ( victim->IsPlayer() && victim->GetTeamNumber() != TEAM_L4D1_SURVIVOR )
	{
		m_victim = ToTerrorPlayer( victim );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
// Determine whether we should charge at this victim. This function assumes you're only 
// calling it when the ability is ready to fire!
//----------------------------------------------------------------------------------------------
bool ChargerAttack::ShouldChargeAtVictim( Charger *me, CTerrorPlayer *pVictim )
{
	// Shorten the charge range just a bit to account for moving enemies. (25%)
	float chargeRange = (z_charge_max_speed.GetFloat() * z_charge_duration.GetFloat() * 0.75f );
	const float chargeMinRange = ( 12.0f * 6.0f );

	float flVerticalDifference = fabs( me->GetAbsOrigin().z - m_victim->GetAbsOrigin().z );

	// Make sure my target is not too high or low.
	bool bTooHigh = false;
	if( flVerticalDifference > 120.0f )
	{
		// Note that the victim is too high to hit. This is not fatal, however, since we
		// may still be capable of slamming into what's near them and making them stumble.
		bTooHigh = true;
	}

	// Verify the victim is reachable
	if( me->IsRangeGreaterThan( m_victim, chargeRange ) )
		return false;

	// Make sure they're not TOO close
	if( me->IsRangeLessThan( m_victim, chargeMinRange ) )
		return false;
		
	// I should be facing the victim.
	if( !UTIL_IsFacingWithinTolerance( me, m_victim, 0.9f ) )
		return false;

	// Check for markup that would prevent this.
	if( me->IsChargeBlocked( me->WorldSpaceCenter(), pVictim->WorldSpaceCenter() ) )
		return false;

	// See if my center can 'see' their center. This is a crude check for
	// obstacles that may be in the way. I might still miss but if I do, it
	// won't be by much and I may still stumble the victim. This, to me, is
	// preferable to risk dying without even attempting an attack (sjb)
	trace_t trace;
	Vector vecMins(-20,-20,-20);
	Vector vecMaxs(20,20,20);
	UTIL_TraceHull( me->WorldSpaceCenter(), pVictim->WorldSpaceCenter(), vecMins, vecMaxs, MASK_NPCSOLID, me, COLLISION_GROUP_NONE, &trace );

	// If the trace breaks, something's in the way!
	if( trace.fraction != 1.0f && trace.m_pEnt != pVictim )
	{
		if( trace.m_pEnt == NULL )
		{
			return false;
		}

		IPhysicsObject *pPhysObj = trace.m_pEnt->VPhysicsGetObject();
		if( pPhysObj == NULL || pPhysObj->GetMass() > 250.0f )
		{
			// Ignore physics objects of low mass
			return false;
		}
	}

	if( bTooHigh )
	{
		// !!!LATER - still try if we could hit close enough to
		// at least make the survivor stumble.
		return false;
	}

	// Charge looks good!
	return true;
}


//----------------------------------------------------------------------------------------------
/**
 * Move in to attack at all cost
 */
EventDesiredResult< Charger > ChargerAttack::OnCommandAssault( Charger *me )
{
	return TryChangeTo( new ChargerAssault, RESULT_CRITICAL, "Assault!" );
}


//----------------------------------------------------------------------------------------------
/**
* For debugging
*/
EventDesiredResult< Charger > ChargerAttack::OnCommandApproach( Charger *me, const Vector &pos, float range )
{
	return TrySuspendFor( new BehaviorMoveTo< Charger, InfectedPathCost >( pos ), RESULT_CRITICAL, "Debug move to" );
}





//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
ActionResult< Charger > ChargerReturnToNavMesh::OnStart( Charger *me, Action< Charger > *priorAction )
{
	//!!!LATER - probably need to write some code to intelligently select the nav mesh 
	// Area that we wish to return to.
	return Continue();
}

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
ActionResult< Charger > ChargerReturnToNavMesh::Update( Charger *me, float interval )
{
	CNavArea *pGoalNavArea = me->GetLastKnownArea();
	assert( pGoalNavArea != NULL );

	if( pGoalNavArea->Contains( me->GetAbsOrigin() ) )
	{
		// When we get back to that nav area, we're good.
		return Done();
	}

	Vector vecGoal = pGoalNavArea->GetCenter();

	// Shuffle towards it.
	me->GetBodyInterface()->AimHeadTowards( vecGoal, IBody::IMPORTANT );
	me->GetLocomotionInterface()->Approach( vecGoal );

	return Continue();
}




