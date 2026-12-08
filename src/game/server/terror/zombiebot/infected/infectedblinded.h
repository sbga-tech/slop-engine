// InfectedBlinded.h
// Author: Michael Booth, March 2008

#ifndef _INFECTED_BLINDED_H_
#define _INFECTED_BLINDED_H_

#include "infected.h"

//----------------------------------------------------------------------------------------------
/**
 * Stagger around blind for a bit, then recover.
 */
class InfectedBlinded : public ZombieAction
{
public:
	// pass in action to do after we recover from being blind
	InfectedBlinded( ZombieAction *nextAction, const char *blindVocal );
	~InfectedBlinded();

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );

	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result );
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *other );
	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info );	// when bot is damaged by something
	virtual ZombieEventDesiredResult OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys );
	virtual ZombieEventDesiredResult OnBlinded( Infected *me, CBaseEntity *blinder );

	virtual const char *GetName( void ) const	{ return "InfectedBlinded"; }

private:
	ZombieAction *m_nextAction;
	const char *m_blindVocal;

	float m_curve;					// rotation we add as we move around	
	CountdownTimer m_screamTimer;
	CountdownTimer m_blindTimer;
};

#endif // _INFECTED_BLINDED_H_
