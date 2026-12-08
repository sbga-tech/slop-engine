// HunterBehavior.h
// Author: Michael Booth, May 2008

#ifndef _HUNTER_BEHAVIOR_H_
#define _HUNTER_BEHAVIOR_H_

class Hunter;

//----------------------------------------------------------------------------------------------
/**
 * Top-level executive Action.
 */
class HunterBehavior : public Action< Hunter >
{
public:
	HunterBehavior() : m_timeStuck( 0 ) {}

	virtual Action< Hunter > *InitialContainedAction( Hunter *me );

	virtual ActionResult< Hunter > Update( Hunter *me, float interval );
	virtual EventDesiredResult< Hunter > OnContact( Hunter *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Hunter > OnStuck( Hunter *me );

	virtual const char *GetName( void ) const	{ return "HunterBehavior"; }
private:
	float m_timeStuck;
};

#endif // _HUNTER_BEHAVIOR_H_
