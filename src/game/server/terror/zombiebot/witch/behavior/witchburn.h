// WitchBurn.h
// Author: Michael Booth, October 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_BURN_H_
#define _WITCH_BURN_H_

#include "zombiebot/witch/witch.h"

//----------------------------------------------------------------------------------------------
/**
 * Run around on fire, attacking anything nearby
 */
class WitchBurn : public ZombieAction
{
public:
	WitchBurn( CBaseEntity *fireStarter );
	
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );	// when bot is damaged by something
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *other );
	virtual ZombieEventDesiredResult OnBlinded( Infected *me, CBaseEntity *blinder );
	virtual ZombieEventDesiredResult OnHitByVomitJar( Infected *me, CBaseEntity *attacker );

	virtual const char *GetName( void ) const	{ return "WitchBurn"; }

private:
	float m_curve;					// rotation we add as we move around	
	bool m_isBlind;					// true if we were blinded after we started burning
	CHandle< CBaseEntity > m_fireStarter;	// attacker who caught us on fire
};


#endif // _WITCH_BURN_H_
