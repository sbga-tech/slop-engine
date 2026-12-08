// BoomerClaw.cpp
// Definition of player zombie Claws for Terror, Boomer style
// Copyright (c) 2006, Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/boomerclaw.h"

#ifdef GAME_DLL
	#include "terrorgamerules.h"
#endif 

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( BoomerClaw, DT_WeaponBoomerClaw )

BEGIN_NETWORK_TABLE( CBoomerClaw, DT_WeaponBoomerClaw )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CBoomerClaw )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_boomer_claw, CBoomerClaw );
PRECACHE_WEAPON_REGISTER( weapon_boomer_claw );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CBoomerClaw )
END_DATADESC()
#endif

ConVar boomer_pz_claw_dmg("boomer_pz_claw_dmg", "4", FCVAR_CHEAT | FCVAR_REPLICATED, "Amount of damage done by a PZ boomer's regular melee attack");

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------
float CBoomerClaw::GetPlayerDamage( CTerrorPlayer *struck ) const
{
	CTerrorPlayer *pAttacker = GetPlayerOwner();
	if ( pAttacker )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			return boomer_pz_claw_dmg.GetFloat();
		}
	}

	return TheDirector->GetZombieAttackDamage( struck );
}
#endif
