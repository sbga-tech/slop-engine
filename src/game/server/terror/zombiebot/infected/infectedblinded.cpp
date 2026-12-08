// InfectedBlinded.cpp
// Stagger around blinded for a bit, then become alert
// Author: Michael Booth, March 2008

#include "cbase.h"

#include "infected.h"
#include "infectedshoved.h"
#include "infectedblinded.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
InfectedBlinded::InfectedBlinded( ZombieAction *nextAction, const char *blindVocal )
{
	m_nextAction = nextAction;
	m_blindVocal = blindVocal;
}


//----------------------------------------------------------------------------------------------
InfectedBlinded::~InfectedBlinded()
{
	if ( m_nextAction )
	{
		// we ended before we completed - destroy unused nextAction
		delete m_nextAction;
		m_nextAction = NULL;
	}
}


//----------------------------------------------------------------------------------------------
/**
 * Stagger around blind for a bit, then become alert.
 */
ZombieActionResult InfectedBlinded::OnStart( Infected *me, ZombieAction *priorAction )
{
	m_curve = RandomFloat( -40.0f, 40.0f );
	m_blindTimer.Start( RandomFloat( 8.0f, 12.0f ) );

	me->GetBodyInterface()->SetArousal( IBody::INTENSE );
	
	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedBlinded::Update( Infected *me, float interval )
{
	ZombieBotBody *body = me->GetBodyInterface();

	if ( !body->IsActivity( ACT_TERROR_RUN_ON_FIRE ) )
	{
		// still blind
		body->StartActivity( ACT_TERROR_RUN_ON_FIRE, IBody::MOTION_CONTROLLED_XY );
	}

	// curve a bit while flailing around
	me->SetLocalAngles( me->GetLocalAngles() + QAngle( 0, m_curve * interval, 0 ) );

	// scream in pain
	if ( m_screamTimer.IsElapsed() )
	{
		me->Vocalize( m_blindVocal, MUST_SAY );
		m_screamTimer.Start( RandomFloat( 1.0f, 3.0f ) );
	}

	if ( m_blindTimer.HasStarted() && m_blindTimer.IsElapsed() )
	{
		// blindness has worn off, change to next action
		if ( m_nextAction )
		{
			ZombieAction *next = m_nextAction;

			// clear the pointer since it is becoming active
			m_nextAction = NULL;

			return ChangeTo( next, "Blindness wore off" );
		}

		return Done();
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * Stumble away from collisions
 */
ZombieEventDesiredResult InfectedBlinded::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	if ( other->MyCombatCharacterPointer() != NULL )
	{
		return TrySuspendFor( new InfectedShoved( other ), RESULT_TRY, "Bumped into another Actor while blinded" );
	}
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * If we are hit by a shove attack while blind, die.
 */
ZombieEventDesiredResult InfectedBlinded::OnShoved( Infected *me, CBaseEntity *other )
{
	return TrySuspendFor( new InfectedShoved( other ), RESULT_IMPORTANT, "Shoved by someone while blind" );
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedBlinded::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	// don't react to damage
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedBlinded::OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys )
{
	// don't react to sounds
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedBlinded::OnBlinded( Infected *me, CBaseEntity *blinder )
{
	// restart the blind timer
	float duration = RandomFloat( 8.0f, 12.0f );
	if ( m_blindTimer.GetRemainingTime() < duration )
	{
		m_blindTimer.Start( duration );
	}

	return TryToSustain();
}

