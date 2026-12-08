// TankIdle.h
// The Tank has not yet seen any Survivors
// Author: Michael Booth, May 2008

#ifndef _TANK_IDLE_H_
#define _TANK_IDLE_H_

#include "../tank.h"
#include "nextbotchasepath.h"

//----------------------------------------------------------------------------------------------
/**
 * Hang around until we see a Survivor to smash.
 */
class TankIdle : public Action< Tank >
{
public:
	TankIdle( void );

	virtual ActionResult< Tank > OnStart( Tank *me, Action< Tank > *priorAction );
	virtual ActionResult< Tank > Update( Tank *me, float interval );

	virtual EventDesiredResult< Tank > OnInjured( Tank *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Tank > OnContact( Tank *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Tank > OnShoved( Tank *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Tank > OnCommandAttack( Tank *me, CBaseEntity *victim );		// ordered to attack something
	virtual EventDesiredResult< Tank > OnCommandApproach( Tank *me, const Vector &pos, float range = 0.0f );

	virtual const char *GetName( void ) const	{ return "TankIdle"; }
	
private:
};


#endif // _TANK_IDLE_H_
