//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
//
// $NoKeywords: $
//=====================================================================================//
#include "cbase.h"
#include "weapons/chargerclaw.h"

#if !defined( CLIENT_DLL )
#include "terrorgamerules.h"
#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( ChargerClaw, DT_WeaponChargerClaw )

BEGIN_NETWORK_TABLE( CChargerClaw, DT_WeaponChargerClaw )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CChargerClaw )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_charger_claw, CChargerClaw );
PRECACHE_WEAPON_REGISTER( weapon_charger_claw );

#ifndef CLIENT_DLL
	BEGIN_DATADESC( CChargerClaw )
	END_DATADESC()
#endif

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------
float CChargerClaw::GetPlayerDamage( CTerrorPlayer *struck ) const
{
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		return 10.0f;
	}
	else
	{
		switch ( GetDifficulty() )
		{
		case DIFFICULTY_EASY:
			return 5.0f;

		case DIFFICULTY_NORMAL:
			return 10.0f;

		case DIFFICULTY_HARD:
			return 15.0f;

		case DIFFICULTY_IMPOSSIBLE:
			return 20.0f;
		}
	}

	Assert( 0 );
	return 100.0f;
}
#endif