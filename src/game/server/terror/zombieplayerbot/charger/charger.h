//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: The "Charging" special infected that knocks survivors down.
//
// $NoKeywords: $
//=====================================================================================//
#pragma once
#ifndef CHARGER_H
#define CHARGER_H


#include "chargerintention.h"
#include "chargerlocomotion.h"
#include "zombiebot/zombiebotvision.h"
#include "../bosszombieplayerbot.h"
#include "nextbotplayerbody.h"

//--------------------------------------------------------------------------------------------------
class Charger : public BossZombiePlayerBot
{
public:
	DECLARE_CLASS( Charger, BossZombiePlayerBot );
	DECLARE_DATADESC();
	DECLARE_NETWORKCLASS();

	Charger( void );
	virtual ~Charger();

	virtual void Spawn( void );
	virtual void Precache();
	virtual const char *GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const;

	virtual bool CanBeA( ZombieClassType type ) const;
	static CBasePlayer *AllocatePlayerEntity( edict_t *edict, const char *playerName );

	virtual int OnTakeDamage( const CTakeDamageInfo &info );

	virtual bool CanBeShoved( CBaseEntity *pAttacker ) const;

	bool IsChargeBlocked( const Vector &vecSrc, const Vector &vecDest );

public:
	// begin INextBot ------------------------------------------------------------------------------------------------------------------
	virtual Charger *					GetEntity( void ) const					{ return const_cast< Charger * >( this ); }

	virtual ChargerLocomotion	*GetLocomotionInterface( void ) const	{ return m_locomotor; }
	virtual PlayerBody			*GetBodyInterface( void ) const			{ return m_body; }
	virtual ChargerIntention	*GetIntentionInterface( void ) const 	{ return m_intention; }
	virtual ZombieBotVision		*GetVisionInterface( void ) const		{ return m_vision; }

public:
	void TryToAmbush( bool bTry )	{ m_bTryToAmbush = bTry; }
	bool IsTryingToAmbush() const	{ return m_bTryToAmbush; }

protected:
	PlayerBody *m_body;
	ChargerIntention *m_intention;
	ChargerLocomotion *m_locomotor;
	ZombieBotVision *m_vision;
	bool m_bTryToAmbush;
	CUtlVector<EHANDLE>m_ListChargeBlockers;
};


//--------------------------------------------------------------------------------------------------------
inline bool Charger::CanBeA( ZombieClassType type ) const
{
	return type == ZOMBIE_CHARGER;
}







#endif//CHARGER_H