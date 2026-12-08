// TankBehavior.h
// Author: Michael Booth, May 2008

#ifndef _TANK_BEHAVIOR_H_
#define _TANK_BEHAVIOR_H_

class Tank;

//----------------------------------------------------------------------------------------------
/**
 * Top-level executive Action.
 */
class TankBehavior : public Action< Tank >
{
public:
	virtual Action< Tank > *InitialContainedAction( Tank *me );

	virtual ActionResult< Tank > Update( Tank *me, float interval );
	virtual EventDesiredResult< Tank > OnContact( Tank *me, CBaseEntity *other, CGameTrace *result = NULL );

	virtual const char *GetName( void ) const	{ return "TankBehavior"; }
};

#endif // _TANK_BEHAVIOR_H_
