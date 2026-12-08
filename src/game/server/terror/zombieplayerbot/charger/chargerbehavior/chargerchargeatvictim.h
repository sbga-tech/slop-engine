//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef CHARGERCHARGEATVICTIM_H
#define CHARGERCHARGEATVICTIM_H

//----------------------------------------------------------------------------------------------
class ChargerChargeAtVictim : public Action< Charger >
{
public:
	ChargerChargeAtVictim( CTerrorPlayer *victim );

	virtual ActionResult< Charger > OnStart( Charger *me, Action< Charger > *priorAction );
	virtual ActionResult< Charger > Update( Charger *me, float interval );

	virtual EventDesiredResult< Charger > OnContact( Charger *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Charger > OnShoved( Charger *me, CBaseEntity *pusher );
	virtual EventDesiredResult< Charger > OnInjured( Charger *me, const CTakeDamageInfo &info );

	virtual const char *GetName( void ) const	{ return "ChargerChargeAtVictim"; }

private:
	CHandle< CTerrorPlayer > m_victim;
	Vector m_landingTarget;
	bool m_didCharge;

	CountdownTimer m_chargeTimer;						// for timing our charge attack
};

#endif//CHARGER_CHARGEATVICTIM_H