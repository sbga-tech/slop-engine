// HunterClaw.cpp
// Definition of player zombie Claws for Terror, Hunter style
// Author: Graham Smallwood, Sept 2006
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/hunterclaw.h"

#if !defined( CLIENT_DLL )
	#include "terrorgamerules.h"
#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( HunterClaw, DT_WeaponHunterClaw )

BEGIN_NETWORK_TABLE( CHunterClaw, DT_WeaponHunterClaw )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CHunterClaw )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_hunter_claw, CHunterClaw );
PRECACHE_WEAPON_REGISTER( weapon_hunter_claw );

#ifndef CLIENT_DLL
	BEGIN_DATADESC( CHunterClaw )
	END_DATADESC()
#endif

ConVar hunter_pz_claw_dmg("hunter_pz_claw_dmg", "6", FCVAR_CHEAT | FCVAR_REPLICATED, "Amount of damage done by a PZ hunter's regular melee attack");


//--------------------------------------------------------------------------------------------------
void CHunterClaw::Spawn( void )
{
	Precache();

	m_surpressLungeShoveAnim.Invalidate();

	m_iClip1 = -1;
	BaseClass::Spawn();
}

//--------------------------------------------------------------------------------------------------
void CHunterClaw::OnLungedPlayer( void )
{
#ifdef GAME_DLL
	if ( GetPlayerOwner() && (GetPlayerOwner()->IsAttemptingToPounce() || GetPlayerOwner()->GetPounceVictim()) )
		return;
#endif
	if ( m_surpressLungeShoveAnim.IsElapsed() )
	{
		m_surpressLungeShoveAnim.Start( 1.0f );	// don't keep restarting the shove anim if we hit multiple players
		SendWeaponAnim( ACT_VM_LUNGE_PUSH );
	}
}


//--------------------------------------------------------------------------------------------------
void CHunterClaw::TrySwing( float attackInterval, float swingDuration, float range )
{
	CTerrorPlayer *me = GetPlayerOwner();
	if( me == NULL )
		return;

	if ( me->GetPounceVictim() != NULL )
	{
		return;
	}

	BaseClass::TrySwing( attackInterval, swingDuration, range );
}


//--------------------------------------------------------------------------------------------------
void CHunterClaw::OnStunned( float duration )
{
}


//--------------------------------------------------------------------------------------------------
void CHunterClaw::OnOwnerTakeDamage( const CTakeDamageInfo &info )
{
}

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------
float CHunterClaw::GetPlayerDamage( CTerrorPlayer *struck ) const
{
	CTerrorPlayer *pAttacker = GetPlayerOwner();
	if ( pAttacker )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			return hunter_pz_claw_dmg.GetFloat();
		}
		else
		{
			return TheDirector->GetHunterAttackDamage();
		}
	}

	return TheDirector->GetZombieAttackDamage( struck );
}
#endif
