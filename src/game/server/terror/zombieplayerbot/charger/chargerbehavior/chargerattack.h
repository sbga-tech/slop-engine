//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef CHARGERATTACK_H
#define CHARGERATTACK_H

#include "../charger.h"
#include "zombiebot/infected/infected.h"

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class ChargerAttack : public Action< Charger >
{
public:
	ChargerAttack( void );
	virtual ~ChargerAttack() { }

	virtual ActionResult< Charger > OnStart( Charger *me, Action< Charger > *priorAction );
	virtual ActionResult< Charger > Update( Charger *me, float interval );

	virtual ActionResult< Charger > OnSuspend( Charger *me, Action< Charger > *interruptingAction );
	virtual ActionResult< Charger >	OnResume( Charger *me, Action< Charger > *interruptingAction );

	virtual EventDesiredResult< Charger > OnInjured( Charger *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Charger > OnContact( Charger *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Charger > OnShoved( Charger *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Charger > OnCommandAttack( Charger *me, CBaseEntity *victim );
	virtual EventDesiredResult< Charger > OnCommandApproach( Charger *me, const Vector &pos, float range = 0.0f );
	virtual EventDesiredResult< Charger > OnCommandAssault( Charger *me );
	virtual EventDesiredResult< Charger > OnStuck( Charger *me );

	virtual const char *GetName( void ) const	{ return "ChargerAttack"; }

	bool ShouldChargeAtVictim( Charger *me, CTerrorPlayer *pVictim );
	bool ShouldTryToEvade();

	CTerrorPlayer *ChoosePummelVictim(  Charger *me, CTerrorPlayer *currentVictim );

	bool ShouldEvadeVictim( Charger *me, CTerrorPlayer *pVictim );

private:
	CHandle< CTerrorPlayer >	m_victim;
	DirectChasePath				m_chasePath;
	CountdownTimer				m_ForceAttackTimer;				// If this timer is elapsed, you must attack, no lurking.
	CountdownTimer				m_InhibitMeleeTimer;
	CountdownTimer				m_NextNavMeshCheckTimer;
	IntervalTimer				m_StuckJumpTimer;
};

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class ChargerReturnToNavMesh : public Action< Charger >
{
public:
	virtual ActionResult< Charger > OnStart( Charger *me, Action< Charger > *priorAction );
	virtual ActionResult< Charger > Update( Charger *me, float interval );

	virtual const char *GetName( void ) const	{ return "ChargerReturnToNavMesh"; }
};


#endif//CHARGERATTACK_H