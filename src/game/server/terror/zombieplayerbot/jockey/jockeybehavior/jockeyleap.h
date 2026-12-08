// JockeyLeap.h
// Author: Michael Booth, June 2008

#ifndef _JOCKEY_LUNGE_AT_VICTIM_H_
#define _JOCKEY_LUNGE_AT_VICTIM_H_

class Jockey;

//----------------------------------------------------------------------------------------------
/**
 * Lunge through the air into our victim
 */
class JockeyLeap : public Action< Jockey >
{
public:
	JockeyLeap( CTerrorPlayer *victim );
	JockeyLeap( const Vector &location );

	virtual ActionResult< Jockey > OnStart( Jockey *me, Action< Jockey > *priorAction );
	virtual ActionResult< Jockey > Update( Jockey *me, float interval );

	virtual EventDesiredResult< Jockey > OnContact( Jockey *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Jockey > OnShoved( Jockey *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Jockey > OnInjured( Jockey *me, const CTakeDamageInfo &info );

	virtual const char *GetName( void ) const	{ return "JockeyLeap"; }

private:
	CHandle< CTerrorPlayer > m_victim;
	Vector m_location;
	Vector m_landingTarget;
	bool m_didLunge;
	bool m_isGoingUp;

	CountdownTimer m_leapTimer;						// for timing our lunge attack
	CountdownTimer m_landTimer;							// to allow us time to get in the air
};

#endif // _JOCKEY_LUNGE_AT_VICTIM_H_
