// SmokerTongueVictim.h
// Author: Michael Booth, June 2008

#ifndef _SMOKER_TONGUE_VICTIM_H_
#define _SMOKER_TONGUE_VICTIM_H_

class Smoker;

//----------------------------------------------------------------------------------------------
/**
 * Aim at our victim and vomit on them.
 */
class SmokerTongueVictim : public Action< Smoker >
{
public:
	SmokerTongueVictim( CTerrorPlayer *victim );
	virtual ~SmokerTongueVictim() { }

	virtual ActionResult< Smoker > OnStart( Smoker *me, Action< Smoker > *priorAction );
	virtual ActionResult< Smoker > Update( Smoker *me, float interval );

	virtual const char *GetName( void ) const	{ return "SmokerTongueVictim"; }

private:
	CHandle< CTerrorPlayer > m_victim;
	CountdownTimer m_delayTimer;
	bool m_didTongue;
};

#endif // _SMOKER_TONGUE_VICTIM_H_
