// SurvivorEscapeFlames.cpp	
// Get out of the fire!
// Author: Michael Booth, July 2008

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorbot/survivorbehavior/survivorescapeflames.h"
#include "nextbot/behavior/behaviorbackup.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"

#include "survivorbot/survivorlegs/survivorlegsapproach.h"
#include "survivorbot/survivorlegs/survivorlegswait.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
SurvivorAction *SurvivorEscapeFlames::InitialContainedAction( SurvivorBot *me )
{
	// attack enemies as we get out of the fire
	return new SurvivorAttack;
}


//------------------------------------------------------------------------------
class EscapeFlamesScan
{
public:
	EscapeFlamesScan( SurvivorBot *me )
	{
		m_me = me;
		m_safeArea = NULL;
		m_safeRange = FLT_MAX;
	}

	bool operator() ( CNavArea *baseArea )
	{
		// NOTE: The safe range can never get below CostSoFar. We get areas in increasing cost.
		// Therefore, once this happens, we are finished with the scan.
		if ( baseArea->GetCostSoFar() > m_safeRange )
			return false;
		
		SurvivorBotPathCost reachable( m_me );
		if ( reachable( baseArea, baseArea->GetParent(), NULL, NULL, 1.0f ) < 0.0f )
			return false;

		// If it's damaging, we don't want to end up here.
		if ( baseArea->IsDamaging() )
			return true;

		// Compute the effective cost. We increase the cost so far to try to space out survivors.
		// Ideally no more than 1 survivor per 50x50 sized area
		const float perCapitaDensity = 50.0f * 50.0f;
		float friendCapacity = ( baseArea->GetSizeX() * baseArea->GetSizeY() ) / perCapitaDensity;
		int actualCapacity = baseArea->GetPlayerCount( TEAM_SURVIVOR );
		float flEffectiveRange = baseArea->GetCostSoFar() + 200.0f * actualCapacity / friendCapacity;
		if ( flEffectiveRange > m_safeRange )
			return true;

		m_safeArea = (TerrorNavArea *)baseArea;
		m_safeRange = flEffectiveRange;
		return true;
	}

	SurvivorBot *m_me;
	TerrorNavArea *m_safeArea;
	float m_safeRange;
};


//----------------------------------------------------------------------------------------------
TerrorNavArea *SurvivorEscapeFlames::FindSafeArea( SurvivorBot *me )
{
	// find the closest non-damaging area to us
	EscapeFlamesScan escape( me );
	const float searchRadius = 1000.0f;
	SearchSurroundingAreas( me->GetLastKnownArea(), me->GetAbsOrigin(), escape, searchRadius );

	return escape.m_safeArea;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorEscapeFlames::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	// assume we're here because we're in fire
	m_burnTimer.Start();
	m_retryTimer.Invalidate();
	m_safeArea = NULL;

	// push a NULL action so we get a new stack frame to change while this behavior runs
	me->GetIntentionInterface()->PushLegsStack( NULL );

	me->SpeakIfAllowed( "SurvivorBotEscapingFlames", SPEECH_PRIORITY_NORMAL );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorEscapeFlames::Update( SurvivorBot *me, float interval )
{
	TerrorNavArea *myArea = me->GetLastKnownArea();

	if ( myArea == NULL )
	{
		return Done( "No last known area!" );
	}

	bool isBurning = m_burnTimer.HasStarted() && m_burnTimer.IsLessThen( 0.75f );

	if ( isBurning )
	{
		if ( ( !me->GetLocomotionInterface()->IsAttemptingToMove() ||		// i'm standing still
				m_safeArea == NULL || m_safeArea->IsDamaging() || 
				myArea->IsDamaging() ) 
			 && m_retryTimer.IsElapsed() )
		{
			// find the closest non-damaging area to us
			m_safeArea = FindSafeArea( me );

			if ( m_safeArea == NULL )
			{
				// we can't find a way out - try backing up
				Vector justAhead = me->GetLocomotionInterface()->GetFeet() + 10.0f * me->GetLocomotionInterface()->GetMotionVector();
				return ChangeTo( new BehaviorBackUp< SurvivorBot >( justAhead ), "Can't find a way out of the fire, so I'm backing up!" );
			}

			// tell legs to move to a safe place out of the fire
			me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsApproach( m_safeArea->GetCenter() ) );

			m_retryTimer.Start( 1.0f );
		}
	}
	else	// not burning
	{
		if ( me->GetLocomotionInterface()->IsAttemptingToMove() )
		{
			// no longer being hurt by flames - stop
			me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsWait() );
		}

		// wait for a moment before moving on
		if ( m_burnTimer.GetElapsedTime() > 3.0f )
		{
			return Done( "No longer in a damaging area" );
		}
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
void SurvivorEscapeFlames::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->SpeakIfAllowed( "SurvivorBotHasEscapedFlames", SPEECH_PRIORITY_NORMAL );
	me->GetIntentionInterface()->PopLegsStack();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorEscapeFlames::OnIgnite( SurvivorBot *me )
{
	// we're still in the flames
	m_burnTimer.Start();

	// keep going! get out of the flames!
	return TryToSustain( RESULT_CRITICAL );
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorEscapeFlames::OnInjured( SurvivorBot *me, const CTakeDamageInfo &info )
{
	if ( info.GetDamageType() & DMG_BURN )
	{
		// we're still in the flames
		m_burnTimer.Start();
	}

	// keep going! get out of the flames!
	return TryToSustain( RESULT_CRITICAL );
}


//-----------------------------------------------------------------------------------------------------------------
QueryResultType SurvivorEscapeFlames::ShouldHurry( const INextBot *me ) const
{
	// run out of the fire!
	return ANSWER_YES;
}


//-----------------------------------------------------------------------------------------------------------------
QueryResultType SurvivorEscapeFlames::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	// don't stop for anything
	return ANSWER_NO;
}















//----------------------------------------------------------------------------------------------
SurvivorAction *SurvivorEscapeSpit::InitialContainedAction( SurvivorBot *me )
{
	// attack enemies as we get out of the spit
	return new SurvivorAttack;
}


//------------------------------------------------------------------------------
class EscapeSpitScan
{
public:
	EscapeSpitScan( SurvivorBot *me )
	{
		m_me = me;
		m_safeArea = NULL;
		m_safeRange = FLT_MAX;
	}

	bool operator() ( CNavArea *baseArea )
	{
		// NOTE: The safe range can never get below CostSoFar. We get areas in increasing cost.
		// Therefore, once this happens, we are finished with the scan.
		if ( baseArea->GetCostSoFar() > m_safeRange )
			return false;

		SurvivorBotPathCost reachable( m_me );
		if ( reachable( baseArea, baseArea->GetParent(), NULL, NULL, 1.0f ) < 0.0f )
			return false;

		// If it's damaging, we don't want to end up here.
		if ( baseArea->IsDamaging() )
			return true;

		// Compute the effective cost. We increase the cost so far to try to space out survivors.
		// Ideally no more than 1 survivor per 50x50 sized area
//		const float perCapitaDensity = 50.0f * 50.0f;
//		float friendCapacity = ( baseArea->GetSizeX() * baseArea->GetSizeY() ) / perCapitaDensity;
//		int actualCapacity = baseArea->GetPlayerCount( TEAM_SURVIVOR );
//		float flEffectiveRange  = baseArea->GetCostSoFar() + 200.0f * actualCapacity / friendCapacity;
//		if ( flEffectiveRange > m_safeRange )
//			return true;

		m_safeArea = (TerrorNavArea *)baseArea;
		m_safeRange = baseArea->GetCostSoFar();
		return true;
	}

	SurvivorBot *m_me;
	TerrorNavArea *m_safeArea;
	float m_safeRange;
};


//----------------------------------------------------------------------------------------------
TerrorNavArea *SurvivorEscapeSpit::FindSafeArea( SurvivorBot *me )
{
	// find the closest non-damaging area to us
	if( me->IsOnMovingPlatformInMotion() )
	{
		// Don't search nav areas when confined to an elevator. This causes
		// teleporting. Just try backing up.
		return NULL;
	}

	EscapeSpitScan escape( me );
	const float searchRadius = 1200.0f;
	SearchSurroundingAreas( me->GetLastKnownArea(), me->GetAbsOrigin(), escape, searchRadius );

	return escape.m_safeArea;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorEscapeSpit::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	// assume we're here because we're in fire
	m_spitInjuryTimer.Start();
	m_retryTimer.Invalidate();
	m_safeArea = NULL;

	// push a NULL action so we get a new stack frame to change while this behavior runs
	me->GetIntentionInterface()->PushLegsStack( NULL );

	me->SpeakIfAllowed( "SurvivorBotEscapingFlames", SPEECH_PRIORITY_NORMAL );

	m_bCheckedSpitLocation = false;

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorEscapeSpit::Update( SurvivorBot *me, float interval )
{
	TerrorNavArea *myArea = me->GetLastKnownArea();

	if ( myArea == NULL )
	{
		return Done( "No last known area!" );
	}

	bool isStillInSpit = m_spitInjuryTimer.HasStarted() && m_spitInjuryTimer.IsLessThen( 1.0f );

	if ( isStillInSpit )
	{
		if ( ( !me->GetLocomotionInterface()->IsAttemptingToMove() ||		// i'm standing still
			m_safeArea == NULL || m_safeArea->IsDamaging() || 
			myArea->IsDamaging() ) 
			&& m_retryTimer.IsElapsed() )
		{
			// find the closest non-damaging area to us
			m_safeArea = FindSafeArea( me );

			if ( m_safeArea == NULL )
			{
				// we can't find a way out - try backing up
				Vector justAhead = me->GetLocomotionInterface()->GetFeet() + 10.0f * me->GetLocomotionInterface()->GetMotionVector();
				return ChangeTo( new BehaviorBackUp< SurvivorBot >( justAhead ), "Can't find a way out of the spit, so I'm backing up!" );
			}

			// tell legs to move to a safe place out of the fire
			me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsApproach( m_safeArea->GetCenter() ) );

			m_retryTimer.Start( 1.0f );
		}
	}
	else	// not in spit anymore (haven't been damaged by spit in over 1 second.
	{
		if ( me->GetLocomotionInterface()->IsAttemptingToMove() )
		{
			// no longer being hurt by spit - stop
			me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsWait() );
		}

		// Once we're out of the spit, wait before moving on. I wanted to do something that would release the
		// bot if we discovered that the safe place they ran to was ahead of the spit on the flow, but doing
		// so also allowed them to choose behaviors that run right back into the spit, so we just hang onto them.
		if ( m_spitInjuryTimer.GetElapsedTime() > 6.0f )
		{
			return Done( "Finished waiting out the spit" );
		}
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
void SurvivorEscapeSpit::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->SpeakIfAllowed( "SurvivorBotHasEscapedSpit", SPEECH_PRIORITY_NORMAL );
	me->GetIntentionInterface()->PopLegsStack();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorEscapeSpit::OnEnteredSpit( SurvivorBot *me )
{
	// we're still in the spit
	m_spitInjuryTimer.Start();

	m_bCheckedSpitLocation = false;

	// keep going! 
	return TryToSustain( RESULT_CRITICAL );
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorEscapeSpit::OnInjured( SurvivorBot *me, const CTakeDamageInfo &info )
{
	if ( info.GetDamageType() & DMG_SPITTER_ACID )
	{
		// we're still in the spit
		m_spitInjuryTimer.Start();
		m_bCheckedSpitLocation = false;
	}

	// keep going! get out of the flames!
	return TryToSustain( RESULT_CRITICAL );
}


//-----------------------------------------------------------------------------------------------------------------
QueryResultType SurvivorEscapeSpit::ShouldHurry( const INextBot *me ) const
{
	// run out of the fire!
	return ANSWER_YES;
}


//-----------------------------------------------------------------------------------------------------------------
QueryResultType SurvivorEscapeSpit::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	// don't stop for anything
	return ANSWER_NO;
}
