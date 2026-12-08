// InfectedIntention.h
// Zombie Bot intentional thinking
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _ZOMBIE_BOT_INTENTION_H_
#define _ZOMBIE_BOT_INTENTION_H_

#include "nextbotintentioninterface.h"

class Infected;

//----------------------------------------------------------------------------------------------------------------
/**
 * The interface for intentional thinking by the Infected
 */
class InfectedIntention : public IIntention
{
public:
	InfectedIntention( INextBot *bot );
	virtual ~InfectedIntention();

	virtual void Reset( void );								///< reset to initial state
	virtual void Update( void );							///< update internal state

	virtual INextBotEventResponder *FirstContainedResponder( void ) const;
	virtual INextBotEventResponder *NextContainedResponder( INextBotEventResponder *current ) const;

	virtual ZombieAction *InitialAction( void ) const;		///< return the action to initiate when this bot spawns

	/**
	 * Sometimes we want to pass through other NextBots. OnContact() will always
	 * be invoked, but collision resolution can be skipped if this
 	 * method returns false.
	 */
	virtual bool IsAbleToBlockMovementOf( const INextBot *botInMotion ) const;

protected:
	Infected *m_nextBot;

	Behavior< Infected > *m_behavior;
};


inline INextBotEventResponder *InfectedIntention::FirstContainedResponder( void ) const
{
	return m_behavior;
}


inline INextBotEventResponder *InfectedIntention::NextContainedResponder( INextBotEventResponder *current ) const
{
	return NULL;
}


#endif // _ZOMBIE_BOT_INTENTION_H_
