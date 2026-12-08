// SmokerTongueVictim.cpp	
// Author: Michael Booth, June 2008

#include "cbase.h"

#include "../smoker.h"
#include "smokertonguevictim.h"
#include "abilities/baseability.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar TongueRange;
ConVar SmokerTongueDelay( "smoker_tongue_delay", "1.5", FCVAR_CHEAT );

//----------------------------------------------------------------------------------------
SmokerTongueVictim::SmokerTongueVictim( CTerrorPlayer *victim )
{
	m_victim = victim;
}


//----------------------------------------------------------------------------------------
ActionResult< Smoker > SmokerTongueVictim::OnStart( Smoker *me, Action< Smoker > *priorAction )
{
	switch ( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		// extremely long delay on EASY difficulty
		m_delayTimer.Start( SmokerTongueDelay.GetFloat() * 2.0f );
		break;

	case DIFFICULTY_NORMAL:
		// long delay on NORMAL difficulty
		m_delayTimer.Start( SmokerTongueDelay.GetFloat() );
		break;

	case DIFFICULTY_HARD:
	case DIFFICULTY_IMPOSSIBLE:
		m_delayTimer.Start( 0.0f );
		break;
	}

	m_didTongue = false;

	me->Vocalize( "SmokerZombie.Warn" );
	me->DoAnimationEvent( PLAYERANIMEVENT_SMOKER_TONGUE_PREPARE );

	// stop moving
	me->GetLocomotionInterface()->Stop();

	return Continue();
}


//----------------------------------------------------------------------------------------
ActionResult< Smoker > SmokerTongueVictim::Update( Smoker *me, float interval )
{
	if ( m_victim.Get() == NULL || !m_victim->IsAlive() )
	{
		return Done( "No victim" );
	}

	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability == NULL )
	{
		return Done( "No ability!" );
	}

	// watch our victim
	me->GetBodyInterface()->AimHeadTowards( m_victim, IBody::IMPORTANT, 1.0f, NULL, "Aiming at victim" );

	// launch our tongue and wait for it to complete
	if ( m_delayTimer.IsElapsed() ) 
	{
		if ( m_didTongue )
		{
			// wait for vomit to finish
			if ( !ability->IsActive() )
			{
				return Done( "Tongue completed" );
			}
		}
		else
		{
			if ( !ability->HasAbilityTarget() )
			{
				return Done( "Lost my target" );
			}

			// launch tongue
			if ( ability->IsAbilityReadyToFire() && ability->HasAbilityTarget() )
			{
				me->PressFireButton();
				m_didTongue = true;
			}
		}
	}

	return Continue();
}

