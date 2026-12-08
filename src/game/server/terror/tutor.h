// Tutor.h
// Tutor to teach new players about the game
// Author: Michael Booth, Copyright 2007 Turtle Rock Studios, Inc.

#ifndef _TUTOR_H_
#define _TUTOR_H_

#include "tutorshared.h"
#include "terrorshared.h"

class CTerrorWeapon;


/**
 * The Tutor is only for use in single players games
 * and we therefore assume we are tutoring the local player.
 */
class Tutor
{
public:
	Tutor( void );
	
	void Reset( void );

	bool GiveLesson( TutorLessonType lesson, CBaseEntity *subject = NULL );
	bool GiveBossInfectedLesson( ZombieClassType zombieType, CBaseEntity *subject );
	
	bool OnUseEntity( CBaseEntity *entity );
	
private:
	bool m_hasGivenLesson[ NUM_LESSON_TYPES ];
};


// singleton accessor
extern Tutor &TheTutor( void );


#endif // _TUTOR_H_
