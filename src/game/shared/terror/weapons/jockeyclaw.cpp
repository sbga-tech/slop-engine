//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: jockey claw
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/jockeyclaw.h"

#ifdef GAME_DLL
#include "terrorgamerules.h"
#endif 

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( JockeyClaw, DT_WeaponJockeyClaw )

BEGIN_NETWORK_TABLE( CJockeyClaw, DT_WeaponJockeyClaw )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CJockeyClaw )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_jockey_claw, CJockeyClaw );
PRECACHE_WEAPON_REGISTER( weapon_jockey_claw );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CJockeyClaw )
END_DATADESC()
#endif

ConVar jockey_pz_claw_dmg("jockey_pz_claw_dmg", "4", FCVAR_CHEAT | FCVAR_REPLICATED, "Amount of damage done by a PZ jockey's regular melee attack");

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------
float CJockeyClaw::GetPlayerDamage( CTerrorPlayer *struck ) const
{
	CTerrorPlayer *pAttacker = GetPlayerOwner();
	if ( pAttacker )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			return jockey_pz_claw_dmg.GetFloat();
		}
	}

	return TheDirector->GetZombieAttackDamage( struck );
}
#endif

//--------------------------------------------------------------------------------------------------
void CJockeyClaw::TrySwing( float attackInterval, float swingDuration, float range )
{
	CTerrorPlayer *me = GetPlayerOwner();
	if( me == NULL )
		return;

	if ( me->IsJockeyAttacker() )
	{
		return;
	}

	BaseClass::TrySwing( attackInterval, swingDuration, range );
}
