//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef CHARGEREVADE_H
#define CHARGEREVADE_H

#include "../charger.h"
#include "zombiebot/infected/infected.h"

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class ChargerEvade : public Action< Charger >
{
public:
	ChargerEvade();
	virtual ~ChargerEvade() { }

	virtual ActionResult< Charger > OnStart( Charger *me, Action< Charger > *priorAction );
	virtual ActionResult< Charger > Update( Charger *me, float interval );

	virtual EventDesiredResult< Charger > OnInjured( Charger *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Charger > OnContact( Charger *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Charger > OnShoved( Charger *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Charger > OnCommandAttack( Charger *me, CBaseEntity *victim );
	virtual EventDesiredResult< Charger > OnCommandApproach( Charger *me, const Vector &pos, float range = 0.0f );
	virtual const char *GetName( void ) const	{ return "ChargerEvade"; }

private:
	TerrorNavArea	*m_goalArea;
	PathFollower	m_evadePath;
};


#endif//CHARGEREVADE_H