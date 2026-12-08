// TutorClient.h
// Encapsulation of the musical soundtrack controller
// Author: Michael Booth, Copyright 2006 Turtle Rock Studios, Inc.

#ifndef _TUTOR_CLIENT_H_
#define _TUTOR_CLIENT_H_

#include "tutorshared.h"

class C_TerrorPlayer;

/**
 * The TutorClient manages actually presenting lessons to the player
 */
class TutorClient
{
public:
	TutorClient( void );
	virtual ~TutorClient();

	void Reset( void );									///< reset to initial state
	void Update( void );								///< per frame maintenance

	void StartLesson( TutorLessonType lesson, CBaseEntity *subject );

protected:
	TutorLessonType m_currentLesson;		// the lesson we are currently displaying
	EHANDLE m_subject;
	float m_startNarrationTime;
	float m_unpauseTime;					// when to un-pause the game
	float m_origFOV;
	float m_goalFOV;
};


extern TutorClient &TheTutorDisplay( void );

#endif // _TUTOR_CLIENT_H_
