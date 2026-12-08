// HunterLeapToCover.cpp	
// Author: Michael Booth, June 2008

#include "cbase.h"

#include "../hunter.h"
#include "hunterleaptocover.h"
#include "abilities/baseability.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieHunterLungeDistance;
extern ConVar HunterPounceLoftRate;
extern ConVar HunterPounceMaxLoftAngle;
extern ConVar HunterPounceAirSpeed;
extern ConVar HunterCommittedAttackRange;

ConVar HunterLeapAwayGiveUpRange( "hunter_leap_away_give_up_range", "1000", FCVAR_CHEAT );


//----------------------------------------------------------------------------------------
ActionResult< Hunter > HunterLeapToCover::OnStart( Hunter *me, Action< Hunter > *priorAction )
{
	// find an area that we can see, but the fewest other Survivors can
	EscapeScan escape( me );
	SearchSurroundingAreas( me->GetLastKnownArea(), me->GetAbsOrigin(), escape, ZombieHunterLungeDistance.GetFloat() );

	if ( escape.m_escapeArea == NULL || escape.m_visibleEnemyCount > 0 )
	{
		return Done( "No escape found!" );
	}

	m_goalArea = escape.m_escapeArea;

	if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
	{
		NDebugOverlay::HorzArrow( me->GetAbsOrigin(), m_goalArea->GetCenter(), 10.0f, 255, 255, 0, 255, true, 10.0f );
	}

	m_timer.Invalidate();
	m_didLunge = false;

	return Continue();
}


//----------------------------------------------------------------------------------------
ActionResult< Hunter > HunterLeapToCover::Update( Hunter *me, float interval )
{
	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability == NULL )
	{
		return Done( "No ability!" );
	}

	CTerrorPlayer *threat = TheDirector->GetTacticalServices()->GetClosestSurvivor( me );
	if ( threat )
	{
		if ( me->IsRangeGreaterThan( threat, HunterLeapAwayGiveUpRange.GetFloat() ) )
		{
			return Done( "Far away" );
		}

		if ( me->IsRangeLessThan( threat, HunterCommittedAttackRange.GetFloat() ) && !threat->IsRevivingSelf() )
		{
			return Done( "Very close - attack!" );
		}
	}

	me->PressForwardButton();

	if ( me->GetLocomotionInterface()->IsOnGround() )
	{
		if ( m_didLunge )
		{
			// lunge is complete
			return Done( "Escaped!" );
		}

		if ( m_timer.IsElapsed() )
		{
			// keep trying to lunge away, in case there was a CRITICAL priority aim collision, and we got dropped

			// "loft" our aim for far away targets
			float range = me->GetDistanceBetween( m_goalArea->GetCenter() );

			float loftAngle = range * HunterPounceLoftRate.GetFloat();

			if ( loftAngle > HunterPounceMaxLoftAngle.GetFloat() )
			{
				loftAngle = HunterPounceMaxLoftAngle.GetFloat();
			}

			static PressFireButtonReply pressFireButton;
			me->GetBodyInterface()->AimHeadTowards( m_goalArea->GetCenter() + Vector( 0, 0, range * tan( DEG2RAD( loftAngle ) ) ), IBody::CRITICAL, 1.0f, &pressFireButton, "Leap away loft angle" );

			m_timer.Start( 0.2f );
		}
	}
	else // off the ground
	{
		m_didLunge = true;
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Hunter > HunterLeapToCover::OnContact( Hunter *me, CBaseEntity *other, CGameTrace *result )
{
	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Hunter > HunterLeapToCover::OnShoved( Hunter *me, CBaseEntity *pusher )
{
	return TryDone( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Hunter > HunterLeapToCover::OnInjured( Hunter *me, const CTakeDamageInfo &info )
{
	// keep on fleeing
	return TryToSustain( RESULT_CRITICAL );
}

