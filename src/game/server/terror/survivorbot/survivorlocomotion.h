// SurvivorLocomotion.h
// Locomotor for Survivor Bots
// Author: Michael Booth, November 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_LOCOMOTION_H_
#define _SURVIVOR_LOCOMOTION_H_

#include "nextbotplayerlocomotion.h"


//--------------------------------------------------------------------------------------------------
/**
 * Survivor bot locomotion implementation
 */
class SurvivorLocomotion : public PlayerLocomotion
{
public:
	DECLARE_CLASS( SurvivorLocomotion, PlayerLocomotion );

	SurvivorLocomotion( INextBot *bot );
	virtual ~SurvivorLocomotion() { }

	virtual void Reset( void );								// (EXTEND) reset to initial state
	virtual void Update( void );							// (EXTEND) update internal state

	virtual void Approach( const Vector &goalPos, float goalWeight = 1.0f );	// (EXTEND) move directly towards the given position
	virtual bool IsAreaTraversable( const CNavArea *baseArea ) const;	// return true if given area can be used for navigation	
	virtual bool IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when = EVENTUALLY ) const; 	/// return true if the given entity can be ignored during locomotion

	virtual bool IsScrambling( void ) const;				// is in the middle of a complex action (climbing a ladder, climbing a ledge, jumping, etc) that shouldn't be interrupted

private:
	Vector m_approachAccum;
	float m_approachAccumWeight;
	int m_approachCount;			// the number of approaches that have been applied to the current accumulation

	Vector m_lastPos;				// our postion from last update
	bool m_wasMoving;
	CountdownTimer m_stopTimer;
};

#endif // _SURVIVOR_LOCOMOTION_H_

