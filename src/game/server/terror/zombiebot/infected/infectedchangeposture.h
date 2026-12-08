// InfectedChangePosture.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_CHANGE_POSTURE_H_
#define _INFECTED_CHANGE_POSTURE_H_

#include "infected.h"

//----------------------------------------------------------------------------------------------
/**
 * Posture transition helper
 * NOTE: This should go away and be handled by the IBody system
 */
class InfectedChangePosture : public ZombieAction
{
public:
	//---------------------------------------------------------------------------------
	InfectedChangePosture( IBody::PostureType posture )
	{
		m_posture = posture;
	}


	//---------------------------------------------------------------------------------
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction )
	{
		// set the posture we want to achive
		me->GetBodyInterface()->SetDesiredPosture( m_posture );

		return Continue();
	}


	//---------------------------------------------------------------------------------
	virtual ZombieActionResult Update( Infected *me, float interval )
	{
		ZombieBotBody *body = me->GetBodyInterface();

		if ( body->IsInDesiredPosture() )
		{
			return Done();
		}

		if ( !body->IsPostureChanging() )
		{
			// restart the posture change in case something prevented it from
			// starting (like falling)
			body->SetDesiredPosture( m_posture );
		}

		return Continue();
	}

	virtual const char *GetName( void ) const	{ return "InfectedChangePosture"; }

private:
	IBody::PostureType m_posture;
};


#endif // _INFECTED_CHANGE_POSTURE_H_
