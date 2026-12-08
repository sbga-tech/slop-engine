// JockeyLeap.cpp	
// Author: Michael Booth, June 2008

#include "cbase.h"

#include "../jockey.h"
#include "jockeyleap.h"
#include "abilities/baseability.h"
#include "abilities/leap.h"

#include "debugoverlay_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar JockeyLeapLoftRate( "jockey_pounce_loft_rate", ".035", FCVAR_CHEAT, "Jockey adds this angle/distance when pouncing" );
ConVar JockeyLeapMaxLoftAngle( "jockey_pounce_max_loft_angle", "45", FCVAR_CHEAT, "Maximum loft angle for Jockey Pounce angle adjustment" );
ConVar JockeyLeapAirSpeed( "jockey_pounce_air_speed", "700", FCVAR_CHEAT );

//----------------------------------------------------------------------------------------
JockeyLeap::JockeyLeap( CTerrorPlayer *victim )
{
	m_victim = victim;
	m_location.Zero();
}

JockeyLeap::JockeyLeap( const Vector &location )
{
	m_victim.Set( NULL );
	m_location = location;
}

//----------------------------------------------------------------------------------------
ActionResult< Jockey > JockeyLeap::OnStart( Jockey *me, Action< Jockey > *priorAction )
{
	if ( m_victim.Get() == NULL && m_location.IsZero() )
	{
		return Done( "No victim" );
	}

	// reaction time can be super-human, because PZ's can see through walls and anticipate
	switch ( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		m_leapTimer.Start( RandomFloat( 0.2f, 0.66f ) );
		break;

	case DIFFICULTY_NORMAL:
		m_leapTimer.Start( RandomFloat( 0.1f, 0.33f ) );
		break;

	case DIFFICULTY_HARD:
	case DIFFICULTY_IMPOSSIBLE:
		m_leapTimer.Start( 0.1f );
		break;
	}

	m_didLunge = false;

	return Continue();
}


//----------------------------------------------------------------------------------------
ActionResult< Jockey > JockeyLeap::Update( Jockey *me, float interval )
{
	if ( m_victim.Get() == NULL )
	{
		return Done( "Lost our victim" );
	}

	if ( !m_leapTimer.IsElapsed() )
		return Continue();

	CBaseAbility *pAbility = me->GetCustomAbility();
	if ( pAbility == NULL )
	{
		return Done( "No custom ability!" );
	}

	CLeap *pLeapAbility = dynamic_cast<CLeap *>( pAbility );

	if ( pLeapAbility == NULL )
	{
		return Done( "Ability isn't leap!" );
	}

	if ( m_didLunge )
	{
		if ( me->IsJockeyAttacker() )
		{
			return Done( "Attached" );
		}

		if ( me->GetLocomotionInterface()->IsOnGround() )
		{
			if ( m_landTimer.IsElapsed() )
			{
				return Done( "Landed" );
			}
		}

		return Continue();
	}

	if ( !pLeapAbility->IsAbilityReadyToFire() )
		return Done( "Not ready yet" );

	// lead victim
	const float leapSpeed = 400.0f;
	float leadTime = me->GetDistanceBetween( m_victim ) / leapSpeed;
	Vector lead = m_victim->GetAbsVelocity() * leadTime;
	Vector target = m_victim->WorldSpaceCenter() + lead;
	me->GetBodyInterface()->AimHeadTowards( target );

	Vector delta = target - me->WorldSpaceCenter();
	pLeapAbility->SetOverrideJumpDir( delta );
	pLeapAbility->ActivateAbility();
	pLeapAbility->ClearOverrideJumpDir();

	m_didLunge = true;
	m_leapTimer.Invalidate();

	// give us a moment to get airborne
	m_landTimer.Start( 0.4f );

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Jockey > JockeyLeap::OnContact( Jockey *me, CBaseEntity *other, CGameTrace *result )
{
	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Jockey > JockeyLeap::OnInjured( Jockey *me, const CTakeDamageInfo &info )
{
	if ( ( info.GetDamageType() & DMG_HEADSHOT ) )
	{
		const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( info.GetAttacker() );

		if ( attackingPlayer )
		{
			// Send a 'jockey_headshot' event
			IGameEvent *event = gameeventmanager->CreateEvent( "jockey_headshot" );
			if ( event )
			{
				event->SetInt( "userid", attackingPlayer->GetUserID() );
				event->SetInt( "jockeyuserid", me->GetUserID() );
				event->SetBool( "islunging", !me->GetLocomotionInterface()->IsOnGround() && ( m_victim.Get() ? !m_victim.Get()->IsImmobilized() : true ) );
				gameeventmanager->FireEvent( event );
			}
		}
	}

	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Jockey > JockeyLeap::OnShoved( Jockey *me, CBaseEntity *pusher )
{
	const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( pusher );

	if ( !me->GetLocomotionInterface()->IsOnGround() && ( m_victim.Get() ? !m_victim.Get()->IsImmobilized() : true )&& attackingPlayer )
	{
		// Send a 'jockey_punched'
		IGameEvent *event = gameeventmanager->CreateEvent( "jockey_punched" );
		if ( event )
		{
			event->SetInt( "userid", attackingPlayer->GetUserID() );
			event->SetInt( "jockeyuserid", me->GetUserID() );
			event->SetBool( "islunging", true );
			gameeventmanager->FireEvent( event );
		}
	}

	//return TryChangeTo( new JockeyLeapToCover, RESULT_IMPORTANT, "Shoved during Pounce - trying to escape now" );
	return TryDone( RESULT_CRITICAL );
}

