// HunterLeapToCover.h
// Author: Michael Booth, June 2008

#ifndef _HUNTER_LEAP_TO_COVER_H_
#define _HUNTER_LEAP_TO_COVER_H_

class Hunter;

//----------------------------------------------------------------------------------------------
/**
 * Quickly leap to an area not visible to the Survivors 
 */
class HunterLeapToCover : public Action< Hunter >
{
public:
	virtual ActionResult< Hunter > OnStart( Hunter *me, Action< Hunter > *priorAction );
	virtual ActionResult< Hunter > Update( Hunter *me, float interval );

	virtual EventDesiredResult< Hunter > OnContact( Hunter *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Hunter > OnShoved( Hunter *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Hunter > OnInjured( Hunter *me, const CTakeDamageInfo &info );

	virtual const char *GetName( void ) const	{ return "HunterLeapToCover"; }

private:
	TerrorNavArea *m_goalArea;
	CountdownTimer m_timer;
	bool m_didLunge;
};

#endif // _HUNTER_LEAP_TO_COVER_H_
