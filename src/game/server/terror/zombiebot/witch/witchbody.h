// WitchBody.h
// Witch body implementation
// Copyright (c) 2008 Valve Corporation - All Rights Reserved

#ifndef _WITCH_BODY_H_
#define _WITCH_BODY_H_

#include "zombiebot/zombiebotbody.h"

class Infected;
class IBody;

//----------------------------------------------------------------------------------------------------------------
/**
 * Witch derives from full-fledged IVision, since her behavior is
 * more complex than the common Infected
 */
//--------------------------------------------------------------------------------------------
class WitchBody : public ZombieBotBody
{
public:
	WitchBody( INextBot *bot ) : ZombieBotBody( bot )
	{
	}

	// events ----------------------------------------------------------------------------------
	virtual void OnInjured( const CTakeDamageInfo &info );			// invoked when bot is damaged by something
};


#endif // _WITCH_BODY_H_
