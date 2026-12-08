// SurvivorCloseDoor.cpp	
// Close the given door
// Author: Michael Booth, September 2008

#include "cbase.h"

#include "func_elevator.h"

#include "director.h"
#include "survivorbot/survivorbot.h"
#include "terrorfunctorutils.h"

#include "survivorclosedoor.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



//----------------------------------------------------------------------------------------------
SurvivorCloseDoor::SurvivorCloseDoor( CBasePropDoor *door )
{
	m_door = door;
}


//----------------------------------------------------------------------------------------------
SurvivorAction *SurvivorCloseDoor::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttack;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorCloseDoor::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	me->SpeakIfAllowed( "SurvivorBotMovingToCloseDoorBehindUs", SPEECH_PRIORITY_NORMAL );

	// limit duration of behavior because some doors are unreachable
	m_giveUpTimer.Start( 5.0f );

	me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsApproach( m_door->WorldSpaceCenter() ) );

	return Continue();
}


//----------------------------------------------------------------------------------------------------------------
class CloseDoorReply : public INextBotReply
{
public:
	virtual void OnSuccess( INextBot *bot )
	{
		INextBotPlayerInput *playerInput = dynamic_cast< INextBotPlayerInput * >( bot->GetEntity() );
		if ( playerInput )
		{
			playerInput->PressUseButton();
		}
	}
};


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorCloseDoor::Update( SurvivorBot *me, float interval )
{
	if ( m_door.Get() == NULL )
	{
		return Done( "Door was destroyed" );
	}

	if ( m_door->IsDoorClosed() )
	{
		return Done( "Door is closed" );
	}

	if ( m_giveUpTimer.IsElapsed() )
	{
		return Done( "Taking too much time - giving up" );
	}

	const float lookAtDoorRange = 200.0f;
	const float useDoorRange = 100.0f;

	Vector usePoint = m_door->WorldSpaceCenter();

	if ( me->IsRangeLessThan( usePoint, lookAtDoorRange ) )
	{
		me->GetBodyInterface()->AimHeadTowards( usePoint, IBody::INTERESTING, 1.0f, NULL, "Look at door we're closing" );

		if ( me->IsRangeLessThan( usePoint, useDoorRange ) )
		{
			if ( m_door->IsDoorOpen() )
			{
				// are we facing the object
				Vector to = usePoint - me->EyePosition();
				to.NormalizeInPlace();

				if ( DotProduct( to, me->GetBodyInterface()->GetViewVector() ) > 0.7f )
				{
					// we are looking at it - use it directly to avoid complications
					CBaseEntity *object = m_door;
					object->Use( me, me, USE_ON, 0.0f );
					me->OnUseEntity( object, USE_TOGGLE );

					me->SpeakIfAllowed( "SurvivorBotClosingDoorBehindUs", SPEECH_PRIORITY_NORMAL );

					return Done( "Tried to close the door" );
				}
			}
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorCloseDoor::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->GetIntentionInterface()->PopLegsStack();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorCloseDoor::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Done( "Exiting on resume" );
}


