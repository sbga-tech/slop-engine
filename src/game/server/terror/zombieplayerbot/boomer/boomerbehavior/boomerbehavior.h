// BoomerBehavior.h
// Author: Michael Booth, May 2008

#ifndef _BOOMER_BEHAVIOR_H_
#define _BOOMER_BEHAVIOR_H_

class Boomer;

//----------------------------------------------------------------------------------------------
/**
 * Top-level executive Action.
 */
class BoomerBehavior : public Action< Boomer >
{
public:
	BoomerBehavior() : m_timeStuck( 0 ) {}

	virtual Action< Boomer > *InitialContainedAction( Boomer *me );

	virtual ActionResult< Boomer > Update( Boomer *me, float interval );
	virtual EventDesiredResult< Boomer > OnContact( Boomer *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Boomer > OnStuck( Boomer *me );

	virtual const char *GetName( void ) const	{ return "BoomerBehavior"; }
private:
	float m_timeStuck;
};

#endif // _BOOMER_BEHAVIOR_H_
