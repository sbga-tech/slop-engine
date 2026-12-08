// SmokerBehavior.h
// Author: Michael Booth, May 2008

#ifndef _SMOKER_BEHAVIOR_H_
#define _SMOKER_BEHAVIOR_H_

class Smoker;

//----------------------------------------------------------------------------------------------
/**
 * Top-level executive Action.
 */
class SmokerBehavior : public Action< Smoker >
{
public:
	SmokerBehavior() : m_timeStuck( 0 ) {}

	virtual Action< Smoker > *InitialContainedAction( Smoker *me );

	virtual ActionResult< Smoker > Update( Smoker *me, float interval );
	virtual EventDesiredResult< Smoker > OnContact( Smoker *me, CBaseEntity *other, CGameTrace *result = NULL );
	EventDesiredResult< Smoker > OnStuck( Smoker *me );

	virtual const char *GetName( void ) const	{ return "SmokerBehavior"; }
private:
	float m_timeStuck;
};

#endif // _SMOKER_BEHAVIOR_H_
