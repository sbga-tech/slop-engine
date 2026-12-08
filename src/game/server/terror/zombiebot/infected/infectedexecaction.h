// InfectedExecAction.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_EXEC_ACTION_H_
#define _INFECTED_EXEC_ACTION_H_

#include "infected.h"
#include "infectedbehavior.h"

//----------------------------------------------------------------------------------------------
/**
 * This is a hack for now.  We need a containing action to allow
 * the InfectedExecAction to return state changes.
 */
class InfectedExecAction : public ZombieAction
{
public:
	InfectedExecAction( void );
	virtual ~InfectedExecAction() { }
	
	virtual ZombieAction *InitialContainedAction( Infected *me );

	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );	///< when bot is damaged by something

	virtual const char *GetName( void ) const	{ return "InfectedExecAction"; }
	
private:
	ZombieAction *m_initialAction;
};

#endif // _INFECTED_EXEC_ACTION_H_
