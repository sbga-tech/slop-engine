//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: spitter claw
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/spitterclaw.h"

#ifdef GAME_DLL
#include "terrorgamerules.h"
#endif 

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( SpitterClaw, DT_WeaponSpitterClaw )

BEGIN_NETWORK_TABLE( CSpitterClaw, DT_WeaponSpitterClaw )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CSpitterClaw )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_spitter_claw, CSpitterClaw );
PRECACHE_WEAPON_REGISTER( weapon_spitter_claw );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CSpitterClaw )
END_DATADESC()
#endif

ConVar spitter_pz_claw_dmg("spitter_pz_claw_dmg", "4", FCVAR_CHEAT | FCVAR_REPLICATED, "Amount of damage done by a PZ spitter's regular melee attack");

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------
float CSpitterClaw::GetPlayerDamage( CTerrorPlayer *struck ) const
{
	CTerrorPlayer *pAttacker = GetPlayerOwner();
	if ( pAttacker )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			return spitter_pz_claw_dmg.GetFloat();
		}
	}

	return TheDirector->GetZombieAttackDamage( struck );
}
#endif
