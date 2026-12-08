// SurvivorUseObject.cpp	
// Move to an object and use it
// Author: Michael Booth, December 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorbot/survivorbehavior/survivoruseobject.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"
#include "survivorbot/survivorlegs/survivorlegswait.h"
#include "terrorfunctorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// if object to use gets too close to our feet, we can't aim down far enough to use it
#define TOO_CLOSE 25.0f

//----------------------------------------------------------------------------------------------
SurvivorUseObject::SurvivorUseObject( CBaseEntity *object )
{
	m_object = object;
	m_vecUsePosition = vec3_origin;
	m_useTimer.Invalidate();
}

//----------------------------------------------------------------------------------------------
SurvivorUseObject::SurvivorUseObject( CBaseEntity *object, Vector vecUsePosition )
{
	m_object = object;
	m_vecUsePosition = vecUsePosition;
	m_useTimer.Invalidate();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorUseObject::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	// tell our legs to move us to the object
	if ( m_object.Get() != NULL )
	{
		// switch leg behavior to approaching

		// we may need to approach near the object, instead of directly to it (reviving ledge hanging friends, etc)
		//Vector offset = m_object->GetAbsOrigin() - GetUsePoint( me, m_object );

		if ( m_vecUsePosition != vec3_origin )
		{
			me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsApproach( m_vecUsePosition ) );
		}
		else
		{
			// assume we will be able to path to it
			me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsApproach( m_object ) );
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * Return max range where we can use the given object
 */
float SurvivorUseObject::GetUseRange( SurvivorBot *me, CBaseEntity *object ) const
{
	return 75.0f;
}


//----------------------------------------------------------------------------------------------
/**
 * Return position on object where we can use it
 */
const Vector &SurvivorUseObject::GetUsePoint( SurvivorBot *me, CBaseEntity *object ) const
{
	static Vector usePos;
	object->CollisionProp()->CalcNearestPoint( me->WorldSpaceCenter(), &usePos );

	return usePos;
}


//----------------------------------------------------------------------------------------------
/**
 * Return true if circumstances have changed and we need to give up
 */
bool SurvivorUseObject::ShouldGiveUp( SurvivorBot *me ) const
{
	const RecognizedActor *threat = me->GetIntentionInterface()->GetThreat();
	if ( threat && me->GetIntentionInterface()->IsImmediatelyDangerousTo( me, threat->GetActor() ) )
	{
		// we're under attack!
		return true;
	}

	if ( m_unreachableTimer.IsElapsed() )
	{
		m_unreachableTimer.Start( RandomFloat( 1.0f, 2.0f ) );

		if ( !me->IsReachable( m_object ) )
		{
			// loot is out of reach somehow - we fell, for example
			if ( me->IsDebugging( NEXTBOT_BEHAVIOR | NEXTBOT_ERRORS ) )
			{
				ConColorMsg( Color( 255, 255, 0, 255 ), "%3.2f: %s giving up, object is UNREACHABLE\n", gpGlobals->curtime, me->GetPlayerName() );
			}
			return true;
		}
	}

	return false;
}


//----------------------------------------------------------------------------------------------
/**
 * When we start using the object
 */
void SurvivorUseObject::OnStartUse( SurvivorBot *me )
{
	// wait a short time after using object before moving on
	m_useTimer.Start( 1.0f );

	// stop moving
	me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsWait );
}


//----------------------------------------------------------------------------------------------
/**
 * Return true if we have started using the object
 */
bool SurvivorUseObject::IsUseStarted( SurvivorBot *me ) const
{
	return m_useTimer.HasStarted();
}


//----------------------------------------------------------------------------------------------
/**
 * Return true when we have finished using the object
 */
bool SurvivorUseObject::IsUseFinished( SurvivorBot *me ) const
{
	return m_useTimer.IsElapsed();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorUseObject::Update( SurvivorBot *me, float interval )
{
	IBody *body = me->GetBodyInterface();

	CBaseEntity *object = m_object.Get();
	if ( object == NULL )
	{
		return Done( "The object we wanted to use is gone" );
	}

	CBaseEntity *objectOwner = object->GetOwnerEntity();
	if ( objectOwner != NULL && objectOwner->IsPlayer() )
	{
		return Done( "The object we wanted to use is owned by someone" );
	}

	if ( ShouldGiveUp( me ) )
	{
		return Done( "Situation changed - giving up" );
	}

	if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
	{
		NDebugOverlay::Line( me->EyePosition(), object->WorldSpaceCenter(), 255, 255, 0, true, 0.1f );
		NDebugOverlay::Line( me->EyePosition(), me->EyePosition() + 100.0f * body->GetViewVector(), 255, 0, 0, true, 0.1f );
	}

	if ( IsUseStarted( me ) )
	{
		if ( IsUseFinished( me ) )
		{
			return Done( "Used object" );
		}
		return Continue();
	}

	// are we close enough to use it
	const Vector &usePoint = GetUsePoint( me, object );
	if ( ( ( me->EyePosition() - usePoint ).IsLengthLessThan( GetUseRange( me, object ) ) ||
		   ( me->GetAbsOrigin() - usePoint ).IsLengthLessThan( GetUseRange( me, object ) ) ) && 
		 !me->GetLocomotionInterface()->IsScrambling() ) 
	{
		// look at the object we're trying to use
		body->AimHeadTowards( usePoint, IBody::MANDATORY, 1.0f, NULL, "Look at object to use" );

		// are we facing the object
		Vector to = usePoint - me->EyePosition();
		to.NormalizeInPlace();
		
		if ( DotProduct( to, body->GetViewVector() ) > 0.7f )
		{
			// we are looking at it - use it directly to avoid complications
			object->Use( me, me, USE_ON, 0.0f );
			me->OnUseEntity( object, USE_TOGGLE );

			if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
			{
				ConColorMsg( Color( 255, 255, 0, 255 ), "%3.2f: %s used %s\n", gpGlobals->curtime, me->GetPlayerName(), object->GetClassname() );
			}

			OnStartUse( me );
		}
	}
	else
	{
		// still approaching - look around to clear threats, etc
		me->LookAround();

		// keep our weapons reloaded
		me->MaintainWeaponry();
 	}
		
	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorUseObject::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->GetIntentionInterface()->PopLegsStack();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorUseObject::OnSuspend( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	// forget about this behavior
	return Done();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorUseObject::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorUseObject::OnInjured( SurvivorBot *me, const CTakeDamageInfo &info )
{
	if ( info.GetAttacker() )
	{
		me->GetBodyInterface()->AimHeadTowards( info.GetAttacker()->WorldSpaceCenter(), IBody::IMPORTANT, 2.0f, NULL, "Looking at attacker" );		
		return TryDone( RESULT_CRITICAL );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorUseObject::OnStuck( SurvivorBot *me )
{
	return TryDone( RESULT_CRITICAL, "Giving up because I'm stuck" );
}

