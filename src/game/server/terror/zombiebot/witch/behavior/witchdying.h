// WitchDying.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_DYING_H_
#define _WITCH_DYING_H_

#include "zombiebot/witch/witch.h"
#include "zombiebot/infected/infecteddying.h"


//----------------------------------------------------------------------------------------------
/**
 * Dying
 */
class WitchDying : public InfectedDying
{
public:
	WitchDying( const CTakeDamageInfo &info );
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );

	virtual const char *GetName( void ) const	{ return "WitchDying"; }

private:
	bool TryToStartDeathThroes( Infected *me );
	int m_iAttackerUserID;
};


#endif // _WITCH_DYING_H_
