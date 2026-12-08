// BoomerVomitOnVictim.h
// Author: Michael Booth, June 2008

#ifndef _BOOMER_VOMIT_ON_VICTIM_H_
#define _BOOMER_VOMIT_ON_VICTIM_H_

class Boomer;

//----------------------------------------------------------------------------------------------
/**
 * Aim at our victim and vomit on them.
 */
class BoomerVomitOnVictim : public Action< Boomer >
{
public:
	BoomerVomitOnVictim( CTerrorPlayer *victim );

	virtual ActionResult< Boomer > OnStart( Boomer *me, Action< Boomer > *priorAction );
	virtual ActionResult< Boomer > Update( Boomer *me, float interval );

	virtual const char *GetName( void ) const	{ return "BoomerVomitOnVictim"; }

private:
	CHandle< CTerrorPlayer > m_victim;
	CountdownTimer m_delayTimer;
	bool m_didVomit;
};

#endif // _BOOMER_VOMIT_ON_VICTIM_H_
