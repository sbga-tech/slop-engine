// TankAttack.h
// The ZombiePlayer is attacking
// Author: Michael Booth, February 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _TANK_ATTACK_H_
#define _TANK_ATTACK_H_

#include "../tank.h"
#include "zombiebot/infected/infected.h"


//----------------------------------------------------------------------------------------------
/**
 * Attack!
 */
class TankAttack : public Action< Tank >
{
public:
	TankAttack( void );

	virtual ActionResult< Tank > OnStart( Tank *me, Action< Tank > *priorAction );
	virtual ActionResult< Tank > Update( Tank *me, float interval );

	virtual EventDesiredResult< Tank > OnMoveToSuccess( Tank *me, const Path *path );
	virtual EventDesiredResult< Tank > OnMoveToFailure( Tank *me, const Path *path, MoveToFailureType reason );
	virtual EventDesiredResult< Tank > OnStuck( Tank *me );
	virtual EventDesiredResult< Tank > OnUnStuck( Tank *me );

	virtual EventDesiredResult< Tank > OnInjured( Tank *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Tank > OnContact( Tank *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Tank > OnShoved( Tank *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Tank > OnCommandAttack( Tank *me, CBaseEntity *victim );		// ordered to attack something
	virtual EventDesiredResult< Tank > OnCommandApproach( Tank *me, const Vector &pos, float range = 0.0f );

	virtual const char *GetName( void ) const	{ return "TankAttack"; }
	
private:
	CHandle< CTerrorPlayer > m_victim;
	DirectChasePath m_chasePath;

	IntervalTimer m_attackTimer;						// how long have we been in this state
	CountdownTimer m_reconsiderAttackTargetTimer;
	CountdownTimer m_throwTimer;
	IntervalTimer m_stuckTimer;							// how long have has it been since something successful has happened
	IntervalTimer m_stasisTimer;

	void UpdateThrowAimError( void );
	//Vector m_throwAimError;
	float m_throwAimError;	// on Easy, we deliberately miss

	void TryToThrowRock( Tank *me );
};


#endif // _TANK_ATTACK_H_
