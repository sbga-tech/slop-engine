// WitchExecAction.h
// Author: Michael Booth, November 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_EXEC_ACTION_H_
#define _WITCH_EXEC_ACTION_H_

#include "zombiebot/witch/witch.h"

//----------------------------------------------------------------------------------------------
/**
 * Top-level executive Action.
 */
class WitchExecAction : public ZombieAction
{
public:
	WitchExecAction( void );
	virtual ~WitchExecAction() { }

	virtual ZombieAction *InitialContainedAction( Infected *me );

	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );	///< when bot is damaged by something

	virtual const char *GetName( void ) const	{ return "WitchExecAction"; }

private:
	ZombieAction *m_initialAction;
};

#endif // _WITCH_EXEC_ACTION_H_
