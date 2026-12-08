//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#pragma once
#ifndef CHARGERASSAULT_H
#define CHARGERASSAULT_H

#include "../charger.h"
#include "zombiebot/infected/infected.h"

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class ChargerAssault : public Action< Charger >
{
public:
	ChargerAssault( void );
	virtual ~ChargerAssault() { }

	virtual ActionResult< Charger > OnStart( Charger *me, Action< Charger > *priorAction );
	virtual ActionResult< Charger > Update( Charger *me, float interval );

	virtual ActionResult< Charger > OnSuspend( Charger *me, Action< Charger > *interruptingAction );
	virtual ActionResult< Charger >	OnResume( Charger *me, Action< Charger > *interruptingAction );

	virtual EventDesiredResult< Charger > OnInjured( Charger *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Charger > OnContact( Charger *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Charger > OnShoved( Charger *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Charger > OnStuck( Charger *me );

	virtual const char *GetName( void ) const	{ return "ChargerAssault"; }

	bool ShouldChargeAtVictim( Charger *me, CTerrorPlayer *pVictim );
	CTerrorPlayer *ChoosePummelVictim(  Charger *me, CTerrorPlayer *currentVictim );


private:
	CHandle< CTerrorPlayer >	m_victim;
	DirectChasePath				m_chasePath;
	CountdownTimer				m_ForceAttackTimer;				// If this timer is elapsed, you must attack, no lurking.
	CountdownTimer				m_InhibitMeleeTimer;
	CountdownTimer				m_NextNavMeshCheckTimer;
	IntervalTimer				m_StuckJumpTimer;
};

#endif//CHARGERASSAULT_H