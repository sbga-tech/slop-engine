// HunterLungeAtVictim.h
// Author: Michael Booth, June 2008

#ifndef _HUNTER_LUNGE_AT_VICTIM_H_
#define _HUNTER_LUNGE_AT_VICTIM_H_

class Hunter;

//----------------------------------------------------------------------------------------------
/**
 * Lunge through the air into our victim
 */
class HunterLungeAtVictim : public Action< Hunter >
{
public:
	HunterLungeAtVictim( CTerrorPlayer *victim );

	virtual ActionResult< Hunter > OnStart( Hunter *me, Action< Hunter > *priorAction );
	virtual ActionResult< Hunter > Update( Hunter *me, float interval );

	virtual EventDesiredResult< Hunter > OnContact( Hunter *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Hunter > OnShoved( Hunter *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Hunter > OnInjured( Hunter *me, const CTakeDamageInfo &info );

	virtual const char *GetName( void ) const	{ return "HunterLungeAtVictim"; }

private:
	CHandle< CTerrorPlayer > m_victim;
	Vector m_landingTarget;
	bool m_didLunge;
	bool m_isGoingUp;

	CountdownTimer m_lungeTimer;						// for timing our lunge attack
	CountdownTimer m_landTimer;							// to allow us time to get in the air
};

#endif // _HUNTER_LUNGE_AT_VICTIM_H_
