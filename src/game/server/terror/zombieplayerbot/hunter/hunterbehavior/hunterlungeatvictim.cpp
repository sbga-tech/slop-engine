// HunterLungeAtVictim.cpp	
// Author: Michael Booth, June 2008

#include "cbase.h"

#include "../hunter.h"
#include "hunterlungeatvictim.h"
#include "hunterleaptocover.h"
#include "abilities/baseability.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar HunterPounceLoftRate( "hunter_pounce_loft_rate", ".035", FCVAR_CHEAT, "Hunter adds this angle/distance when pouncing" );
ConVar HunterPounceMaxLoftAngle( "hunter_pounce_max_loft_angle", "45", FCVAR_CHEAT, "Maximum loft angle for Hunter Pounce angle adjustment" );
ConVar HunterPounceAirSpeed( "hunter_pounce_air_speed", "700", FCVAR_CHEAT );


//----------------------------------------------------------------------------------------
HunterLungeAtVictim::HunterLungeAtVictim( CTerrorPlayer *victim )
{
	m_victim = victim;
}


//----------------------------------------------------------------------------------------
ActionResult< Hunter > HunterLungeAtVictim::OnStart( Hunter *me, Action< Hunter > *priorAction )
{
	if ( m_victim.Get() == NULL )
	{
		return Done( "No victim" );
	}

	// reaction time can be super-human, because PZ's can see through walls and anticipate
	switch ( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		m_lungeTimer.Start( RandomFloat( 0.2f, 0.66f ) );
		break;

	case DIFFICULTY_NORMAL:
		m_lungeTimer.Start( RandomFloat( 0.1f, 0.33f ) );
		break;

	case DIFFICULTY_HARD:
	case DIFFICULTY_IMPOSSIBLE:
		m_lungeTimer.Start( 0.1f );
		break;
	}

	// "loft" our aim for far away targets
	float range = me->GetDistanceBetween( m_victim );
	float loftAngle = range * HunterPounceLoftRate.GetFloat();

	if ( loftAngle > HunterPounceMaxLoftAngle.GetFloat() )
	{
		loftAngle = HunterPounceMaxLoftAngle.GetFloat();
	}

	// estimate time to reach them
	const float lungeSpeed = 500.0f;
	float leadTime = range / lungeSpeed;

	// lead victim
	Vector lead = m_victim->GetAbsVelocity() * leadTime;
	m_landingTarget = m_victim->GetAbsOrigin() + lead;

	me->GetBodyInterface()->AimHeadTowards( m_victim->GetAbsOrigin() + Vector( lead.x, lead.y, range * tan( DEG2RAD( loftAngle ) ) ), IBody::CRITICAL, 1.0f, NULL, "Pounce loft angle" );

	if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
	{
		NDebugOverlay::Circle( m_landingTarget, Vector( 1, 0, 0 ), Vector( 0, 1, 0 ), 5.0f, 255, 100, 0, 255, true, 10.0f );
	}

	m_isGoingUp = true;
	m_didLunge = false;

	return Continue();
}


//----------------------------------------------------------------------------------------
ActionResult< Hunter > HunterLungeAtVictim::Update( Hunter *me, float interval )
{
	if ( m_victim.Get() == NULL )
	{
		return Done( "Lost our victim" );
	}

	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability == NULL )
	{
		return Done( "No vomit ability!" );
	}

	// must crouch to pounce
	me->PressCrouchButton();

	if ( m_lungeTimer.IsElapsed() )
	{
		if ( !m_didLunge && ability->IsAbilityReadyToFire() )
		{
			// time to lunge
			me->PressFireButton();
			m_didLunge = true;
			m_lungeTimer.Invalidate();

			// give us a moment to get airborne
			m_landTimer.Start( 1.0f );
		}

		// drive pouncing Hunter's position directly into his victim
/*
		if ( m_didLunge && !me->GetLocomotionInterface()->IsOnGround() && me->IsAttemptingToPounce() )
		{
			float velZ = me->GetAbsVelocity().z;
			if ( velZ < 0.0f )
			{
				m_isGoingUp = false;
			}

			Vector to = m_victim->GetAbsOrigin() - me->GetAbsOrigin();

			if ( m_isGoingUp )
			{
				// on the way up, let gravity act
				to.z = 0.0f;
			}
			to.NormalizeInPlace();


			// force lunge direction at our victim
			Vector vel = HunterPounceAirSpeed.GetFloat() * to;

			if ( m_isGoingUp )
			{
				// on the way up, let gravity act
				vel.z = velZ;
			}

			me->SetAbsVelocity( vel );
		}
		*/

		// aim for the landing target
		m_landingTarget = m_victim->WorldSpaceCenter();
		me->GetLocomotionInterface()->Approach( m_landingTarget );
	}

	me->GetBodyInterface()->AimHeadTowards( m_victim );

	if ( m_didLunge && m_landTimer.IsElapsed() && me->GetLocomotionInterface()->IsOnGround() )
	{
		// lunge is complete
		return Done( "Landed" );
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Hunter > HunterLungeAtVictim::OnContact( Hunter *me, CBaseEntity *other, CGameTrace *result )
{
	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Hunter > HunterLungeAtVictim::OnInjured( Hunter *me, const CTakeDamageInfo &info )
{
	if ( ( info.GetDamageType() & DMG_HEADSHOT ) )
	{
		const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( info.GetAttacker() );

		if ( attackingPlayer )
		{
			// Send a 'hunter_headshot' event
			IGameEvent *event = gameeventmanager->CreateEvent( "hunter_headshot" );
			if ( event )
			{
				event->SetInt( "userid", attackingPlayer->GetUserID() );
				event->SetInt( "hunteruserid", me->GetUserID() );
				event->SetBool( "islunging", !me->GetLocomotionInterface()->IsOnGround() && ( m_victim.Get() ? !m_victim.Get()->IsImmobilized() : true ) );
				gameeventmanager->FireEvent( event );
			}
		}
	}

	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Hunter > HunterLungeAtVictim::OnShoved( Hunter *me, CBaseEntity *pusher )
{
	const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( pusher );

	if ( !me->GetLocomotionInterface()->IsOnGround() && ( m_victim.Get() ? !m_victim.Get()->IsImmobilized() : true )&& attackingPlayer )
	{
		// Send a 'hunter_punched'
		IGameEvent *event = gameeventmanager->CreateEvent( "hunter_punched" );
		if ( event )
		{
			event->SetInt( "userid", attackingPlayer->GetUserID() );
			event->SetInt( "hunteruserid", me->GetUserID() );
			event->SetBool( "islunging", true );
			gameeventmanager->FireEvent( event );
		}
	}

	return TryChangeTo( new HunterLeapToCover, RESULT_IMPORTANT, "Shoved during Pounce - trying to escape now" );
	// return TryDone( RESULT_CRITICAL );
}

