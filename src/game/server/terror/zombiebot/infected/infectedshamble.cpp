//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "vprof.h"

#include "infected.h"
#include "infectedshamble.h"
#include "infectedwander.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//----------------------------------------------------------------------------------------------
InfectedShamble::InfectedShamble()
{
}

//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedShamble::OnStart( Infected *me, ZombieAction *priorAction )
{
	m_shambleChasePath.Invalidate();
	m_pShambleTarget = NULL;

	return Continue();
}

//---------------------------------------------------------------------------------
ZombieActionResult InfectedShamble::Update( Infected *me, float interval )
{
	VPROF_BUDGET( "InfectedShamble::Update", "NextBot" );

	ILocomotion *mover = me->GetLocomotionInterface();
	IBody *body = me->GetBodyInterface();

	// If there's no target to shamble towards, try to find one, or quit.
	if( m_pShambleTarget == NULL )
	{
		if( !FindShambleTarget( me ) )
		{
			return ChangeTo( new InfectedWander() );
		}
	}

	InfectedPathCost cost( me );
	m_shambleChasePath.Update( me, m_pShambleTarget, cost );

	if( m_shambleChasePath.IsValid() )
	{
		// set animation state	
		if ( !mover->IsClimbingOrJumping() && !mover->IsUsingLadder() && mover->IsOnGround() )
		{	
			if ( !body->IsActivity( ACT_TERROR_SHAMBLE ) )
			{
				body->StartActivity( ACT_TERROR_SHAMBLE, IBody::MOTION_CONTROLLED_XY );
			}
		}
	}
	else
	{
		// no valid path - just move directly towards the
		me->GetLocomotionInterface()->Approach( m_pShambleTarget->GetAbsOrigin() );
	}

	return Continue();
}

//-----------------------------------------------------------------------------
// Pick an entity to shamble towards.
//-----------------------------------------------------------------------------
bool InfectedShamble::FindShambleTarget( Infected *me )
{
	ZombieBotVision *vision = me->GetVisionInterface();
	m_pShambleTarget = vision->GetPrimaryRecognizedThreat();

	return m_pShambleTarget != NULL;
}
