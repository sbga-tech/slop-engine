//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Special infected what spits wads of evil at the Survivors.
//
// $NoKeywords: $
//=====================================================================================//
#pragma once
#ifndef SPITTER_H
#define SPITTER_H


#include "spitterintention.h"
#include "spitterlocomotion.h"
#include "zombiebot/zombiebotvision.h"
#include "../bosszombieplayerbot.h"
#include "nextbotplayerbody.h"

//--------------------------------------------------------------------------------------------------
class Spitter : public BossZombiePlayerBot
{
public:
	DECLARE_CLASS( Spitter, BossZombiePlayerBot );
	DECLARE_DATADESC();
	DECLARE_NETWORKCLASS();

	Spitter( void );
	virtual ~Spitter();

	virtual void Spawn( void );
	virtual void Precache();

	virtual bool CanBeA( ZombieClassType type ) const;
	static CBasePlayer *AllocatePlayerEntity( edict_t *edict, const char *playerName );

public:
	// begin INextBot ------------------------------------------------------------------------------------------------------------------
	virtual Spitter *					GetEntity( void ) const					{ return const_cast< Spitter * >( this ); }

	virtual SpitterLocomotion	*GetLocomotionInterface( void ) const	{ return m_pLocomotor; }
	virtual PlayerBody			*GetBodyInterface( void ) const			{ return m_pBody; }
	virtual SpitterIntention	*GetIntentionInterface( void ) const 	{ return m_pIntention; }
	virtual ZombieBotVision		*GetVisionInterface( void ) const		{ return m_pVision; }

	void		SetSpitTarget( CBaseEntity *pTarget )	{ m_hSpitTarget = pTarget; }
	CBaseEntity *GetSpitTarget()						{ return m_hSpitTarget; }

public:

protected:
	PlayerBody			*m_pBody;
	SpitterIntention	*m_pIntention;
	SpitterLocomotion	*m_pLocomotor;
	ZombieBotVision		*m_pVision;

	EHANDLE				m_hSpitTarget;
};


//--------------------------------------------------------------------------------------------------------
inline bool Spitter::CanBeA( ZombieClassType type ) const
{
	return type == ZOMBIE_SPITTER;
}

#endif//SPITTER_H