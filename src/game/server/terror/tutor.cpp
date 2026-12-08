// Tutor.cpp
// Teach new players how to play
// Author: Michael Booth, Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "tutor.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern void TE_TutorLesson( CBasePlayer *pPlayer, TutorLessonType lesson, CBaseEntity *subject );


ConVar TutorEnabled( "tutor", "0", 0, "Enable the tutor to learn to play the game" );


//------------------------------------------------------------------------------
/** 
 * Singleton accessor. Since references must use instantiated
 * objects, this ensures the singleton is created before it is first used.
 */
Tutor &TheTutor( void )
{
	static Tutor tutor;
	return tutor;
}


//------------------------------------------------------------------------------
Tutor::Tutor( void )
{
	Reset();
}


//------------------------------------------------------------------------------
void Tutor::Reset( void )
{
	for( int i=0; i<NUM_LESSON_TYPES; ++i )
	{
		m_hasGivenLesson[ i ] = false;
	}
}


//------------------------------------------------------------------------------
bool Tutor::GiveLesson( TutorLessonType lesson, CBaseEntity *subject )
{
	if ( !TutorEnabled.GetBool() )
	{
		return false;
	}

	if ( UTIL_GetListenServerHost() == NULL )
	{
		return false;
	}

	if ( m_hasGivenLesson[ lesson ] )
	{
		// already explained this class of Infected
		return false;
	}

	m_hasGivenLesson[ lesson ] = true;

	// send the lesson to the client for display
	TE_TutorLesson( UTIL_GetListenServerHost(), lesson, subject );	

	return true;
}


//------------------------------------------------------------------------------
bool Tutor::GiveBossInfectedLesson( ZombieClassType zombieType, CBaseEntity *subject )
{
	switch( zombieType )
	{
		case ZOMBIE_SMOKER:		return GiveLesson( SEE_SMOKER, subject );
		case ZOMBIE_BOOMER:	return GiveLesson( SEE_BOOMER, subject );
		case ZOMBIE_WITCH:		return GiveLesson( SEE_WITCH, subject );
		case ZOMBIE_HUNTER:		return GiveLesson( SEE_HUNTER, subject );
		case ZOMBIE_TANK:		return GiveLesson( SEE_TANK, subject );
	}

	return false;
}


//------------------------------------------------------------------------------
bool Tutor::OnUseEntity( CBaseEntity *entity )
{
	if ( !TutorEnabled.GetBool() )
	{
		return false;
	}

	return false;
}












