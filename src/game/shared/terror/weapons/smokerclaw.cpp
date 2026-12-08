// SmokerClaw.cpp
// Definition of player zombie Claws for Terror, Smoker style
// Copyright (c) 2006, Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/smokerclaw.h"

#ifdef GAME_DLL
	#include "terrorgamerules.h"
#endif // GAME_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( SmokerClaw, DT_WeaponSmokerClaw )

BEGIN_NETWORK_TABLE( CSmokerClaw, DT_WeaponSmokerClaw )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CSmokerClaw )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_smoker_claw, CSmokerClaw );
PRECACHE_WEAPON_REGISTER( weapon_smoker_claw );

#ifndef CLIENT_DLL
	BEGIN_DATADESC( CSmokerClaw )
	END_DATADESC()
#endif

ConVar smoker_pz_claw_dmg("smoker_pz_claw_dmg", "4", FCVAR_CHEAT | FCVAR_REPLICATED, "Amount of damage done by a PZ smoker's regular melee attack");

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------
float CSmokerClaw::GetPlayerDamage( CTerrorPlayer *struck ) const
{
	CTerrorPlayer *pAttacker = GetPlayerOwner();
	if ( pAttacker )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			return smoker_pz_claw_dmg.GetFloat();
		}
	}

	return TheDirector->GetZombieAttackDamage( struck );
}
#endif
