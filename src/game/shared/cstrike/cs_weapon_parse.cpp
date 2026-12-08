//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include <keyvalues.h>
#include "cs_weapon_parse.h"
#include "cs_shareddefs.h"
#include "weapon_csbase.h"
#include "icvar.h"
#include "cs_gamerules.h"
#include "cs_blackmarket.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
const tokenset_t< CSWeaponType > s_weaponTypeInfo[] =
{
	{ "pistol", WEAPONTYPE_PISTOL },	
	{ "smg", WEAPONTYPE_SUBMACHINEGUN },											
	{ "rifle", WEAPONTYPE_RIFLE },													
	{ "shotgun", WEAPONTYPE_SHOTGUN },																			
	{ "sniper_rifle", WEAPONTYPE_SNIPER_RIFLE },	
	{ "machinegun", WEAPONTYPE_MACHINEGUN },																		
	{ "grenade", WEAPONTYPE_GRENADE },												
	{ "healing", WEAPONTYPE_HEALING },							
	{ "reviving", WEAPONTYPE_REVIVING },							
	{ "melee", WEAPONTYPE_MELEE },						
	{ "chainsaw", WEAPONTYPE_CHAINSAW },								
	{ "grenade_launcher", WEAPONTYPE_GRENADE_LAUNCHER },
	{ "carried_prop", WEAPONTYPE_CARRIED_PROP },
	{ "claw", WEAPONTYPE_CLAW },
	{ "upgradepack", WEAPONTYPE_UPGRADEPACK },
	{ NULL, WEAPONTYPE_UNKNOWN }
};

//--------------------------------------------------------------------------------------------------------
CSWeaponType WeaponTypeFromWeaponID( CSWeaponID weaponID )
{
	const char *weaponStr = WeaponIDToAlias( weaponID );

	char wpnName[128];
	Q_snprintf( wpnName, sizeof( wpnName ), "weapon_%s", weaponStr );
	WEAPON_FILE_INFO_HANDLE	hWpnInfo = LookupWeaponInfoSlot( wpnName );
	if ( hWpnInfo != GetInvalidWeaponInfoHandle() )
	{
		CCSWeaponInfo *pWeaponInfo = dynamic_cast< CCSWeaponInfo* >( GetFileWeaponInfoFromHandle( hWpnInfo ) );
		if ( pWeaponInfo )
		{
			return pWeaponInfo->m_WeaponType;
		}
	}

	return WEAPONTYPE_UNKNOWN;
}


//--------------------------------------------------------------------------------------------------------
void ParseVector( KeyValues *keyValues, const char *keyName, Vector& vec )
{
	vec.x = vec.y = vec.z = 0.0f;

	if ( !keyValues || !keyName )
		return;

	const char *vecString = keyValues->GetString( keyName, "0 0 0" );
	if ( vecString && *vecString )
	{
		float x, y, z;
		if ( 3 == sscanf( vecString, "%f %f %f", &x, &y, &z ) )
		{
			vec.x = x;
			vec.y = y;
			vec.z = z;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void ParseAngles( KeyValues *keyValues, const char *keyName, QAngle& ang )
{
	ang.x = ang.y = ang.z = 0.0f;

	if ( !keyValues || !keyName )
		return;

	const char *vecString = keyValues->GetString( keyName, "0 0 0" );
	if ( vecString && *vecString )
	{
		float x, y, z;
		if ( 3 == sscanf( vecString, "%f %f %f", &x, &y, &z ) )
		{
			ang.x = x;
			ang.y = y;
			ang.z = z;
		}
	}
}



#ifndef TERROR
FileWeaponInfo_t* CreateWeaponInfo()
{
	return new CCSWeaponInfo;
}
#endif



CCSWeaponInfo::CCSWeaponInfo()
{
	m_flMaxSpeed = 1; // This should always be set in the script.
	m_szAddonModel[0] = 0;
	m_szAddonAttachment[0] = 0;

	m_WrongTeamMsg[0] = 0;	
	m_szAnimExtension[0] = 0;
	m_szShieldViewModel[0] = 0;

	m_szResponseRulesName[0] = 0;
	m_szDisplayName[0] = 0;
	m_szDisplayNameAllCaps[0] = 0;

	m_szMuzzleFlashEffectName_1stPerson[0] = 0;
	m_szMuzzleFlashEffectName_3rdPerson[0] = 0;
	m_szEjectBrassEffectName[0] = 0;
}

void CCSWeaponInfo::Precache( void ) const
{
#ifdef GAME_DLL
	if ( *m_szAddonModel )
		CBaseEntity::PrecacheModel( m_szAddonModel );

	if ( *m_szMuzzleFlashEffectName_1stPerson )
		PrecacheParticleSystem( m_szMuzzleFlashEffectName_1stPerson );

	if ( *m_szMuzzleFlashEffectName_3rdPerson )
		PrecacheParticleSystem( m_szMuzzleFlashEffectName_3rdPerson );

	if ( *m_szEjectBrassEffectName )
		PrecacheParticleSystem( m_szEjectBrassEffectName );
#endif
}

int	CCSWeaponInfo::GetWeaponPrice( void )
{
	return m_iWeaponPrice;
}

int	CCSWeaponInfo::GetDefaultPrice( void )
{
	return m_iDefaultPrice;
}

int	CCSWeaponInfo::GetPrevousPrice( void )
{
	return m_iPreviousPrice;
}


void CCSWeaponInfo::Parse( KeyValues *pKeyValuesData, const char *szWeaponName )
{
	BaseClass::Parse( pKeyValuesData, szWeaponName );

	m_flMaxSpeed = (float)pKeyValuesData->GetInt( "MaxPlayerSpeed", 1 );

	m_iDefaultPrice = m_iWeaponPrice = pKeyValuesData->GetInt( "WeaponPrice", -1 );
	if ( m_iWeaponPrice == -1 )
	{
		// This weapon should have the price in its script.
	}

#ifndef TERROR
	if ( CSGameRules()->IsBlackMarket() )
	{
		int iWeaponID = ClassnameToWeaponID( szWeaponName );

		m_iDefaultPrice = m_iWeaponPrice;
		m_iPreviousPrice = CSGameRules()->GetBlackMarketPreviousPriceForWeapon( iWeaponID );
		m_iWeaponPrice = CSGameRules()->GetBlackMarketPriceForWeapon( iWeaponID );
	}
#endif
		
	m_flArmorRatio				= pKeyValuesData->GetFloat( "WeaponArmorRatio", 1 );
	m_iCrosshairMinDistance		= pKeyValuesData->GetInt( "CrosshairMinDistance", 4 );
	m_iCrosshairDeltaDistance	= pKeyValuesData->GetInt( "CrosshairDeltaDistance", 3 );
	m_bCanUseWithShield			= !!pKeyValuesData->GetInt( "CanEquipWithShield", false );
	m_flMuzzleScale				= pKeyValuesData->GetFloat( "MuzzleFlashScale", 1 );

	m_iPenetration		= pKeyValuesData->GetInt( "Penetration", 1 );
	m_iDamage			= pKeyValuesData->GetInt( "Damage", 42 ); // Douglas Adams 1952 - 2001
	m_flRange			= pKeyValuesData->GetFloat( "Range", 8192.0f );
	m_flRangeModifier	= pKeyValuesData->GetFloat( "RangeModifier", 0.98f );
	m_iBullets			= pKeyValuesData->GetInt( "Bullets", 1 );
	m_flCycleTime		= pKeyValuesData->GetFloat( "CycleTime", 0.15 );
	m_bAccuracyQuadratic= pKeyValuesData->GetBool( "AccuracyQuadratic", false );
	m_flAccuracyDivisor	= pKeyValuesData->GetFloat( "AccuracyDivisor", -1 ); // -1 = off
	m_flAccuracyOffset	= pKeyValuesData->GetFloat( "AccuracyOffset", 0 );
	m_flMaxInaccuracy	= pKeyValuesData->GetFloat( "MaxInaccuracy", 0 );
	m_flNoiseFactor		= pKeyValuesData->GetFloat( "NoiseFactor", 135 );

	m_flTimeToIdleAfterFire	= pKeyValuesData->GetFloat( "TimeToIdle", 2 );
	m_flIdleInterval	= pKeyValuesData->GetFloat( "IdleInterval", 20 );

	// Figure out what team can have this weapon.
	m_iTeam = TEAM_UNASSIGNED;
	const char *pTeam = pKeyValuesData->GetString( "Team", "" );
	if ( !Q_stricmp( pTeam, "Survivor" ) )
	{
		m_iTeam = TEAM_SURVIVOR;
	}
	else if ( !Q_stricmp( pTeam, "Zombie" ) )
	{
		m_iTeam = TEAM_ZOMBIE;
	}
	Assert( m_iTeam != TEAM_UNASSIGNED );

	
	const char *pWrongTeamMsg = pKeyValuesData->GetString( "WrongTeamMsg", "" );
	Q_strncpy( m_WrongTeamMsg, pWrongTeamMsg, sizeof( m_WrongTeamMsg ) );

	const char *pShieldViewModel = pKeyValuesData->GetString( "shieldviewmodel", "" );
	Q_strncpy( m_szShieldViewModel, pShieldViewModel, sizeof( m_szShieldViewModel ) );
	
	const char *pAnimEx = pKeyValuesData->GetString( "PlayerAnimationExtension", "m4" );
	Q_strncpy( m_szAnimExtension, pAnimEx, sizeof( m_szAnimExtension ) );

	// Default is 2000.
	m_flBotAudibleRange = pKeyValuesData->GetFloat( "BotAudibleRange", 2000.0f );
	
	const char *pTypeString = pKeyValuesData->GetString( "WeaponType", "" );
	m_WeaponType = s_weaponTypeInfo->GetTokenI( pTypeString );
	Assert( m_WeaponType != WEAPONTYPE_UNKNOWN );

	// Read the addon model.
	Q_strncpy( m_szAddonModel, pKeyValuesData->GetString( "AddonModel" ), sizeof( m_szAddonModel ) );
	Q_strncpy( m_szAddonAttachment, pKeyValuesData->GetString( "AddonAttachment" ), sizeof( m_szAddonAttachment ) );

#ifndef CLIENT_DLL
	// Enforce consistency for the weapon here, since that way we don't need to save off the model bounds
	// for all time.
#ifdef TERROR
	// We aren't using an ICEKey, and we're not encrypting the weapon text files.  Ensuring CRCs are the same
	// on the server and all clients is enough.
	engine->ForceExactFile( UTIL_VarArgs("scripts/%s.txt", szWeaponName ) );
#else
	engine->ForceExactFile( UTIL_VarArgs("scripts/%s.ctx", szWeaponName ) );
#endif

	// Left4Dead is Co-op, so we don't need this check:
#ifndef TERROR
	// Model bounds are rounded to the nearest integer, then extended by 1
	engine->ForceModelBounds( szWorldModel, Vector( -15, -12, -18 ), Vector( 44, 16, 19 ) );

	if ( m_szAddonModel[0] )
	{
		// TERROR: larger bounds for addons
		engine->ForceModelBounds( szWorldModel, Vector( -15, -12, -18 ), Vector( 44, 16, 19 ) );
	}
#endif
#endif // !CLIENT_DLL

	// 'level' of the weapon
	m_WeaponTier = ( TerrorWeaponTier )pKeyValuesData->GetInt( "Tier", 0 );

	// named used when passing weapon name to the response rules system
	Q_strncpy( m_szResponseRulesName, pKeyValuesData->GetString( "ResponseRulesName" ), sizeof( m_szResponseRulesName ) );	

	// particle muzzle flash effect to play when fired
	Q_strncpy( m_szMuzzleFlashEffectName_1stPerson, pKeyValuesData->GetString( "MuzzleFlashEffect_1stPerson" ), sizeof( m_szMuzzleFlashEffectName_1stPerson ) );
	Q_strncpy( m_szMuzzleFlashEffectName_3rdPerson, pKeyValuesData->GetString( "MuzzleFlashEffect_3rdPerson" ), sizeof( m_szMuzzleFlashEffectName_3rdPerson ) );

	// particle effect for the shell casing to eject when we fire bullets
	Q_strncpy( m_szEjectBrassEffectName, pKeyValuesData->GetString( "EjectBrassEffect" ), sizeof( m_szEjectBrassEffectName ) );

	// used in the music system when this weapon fires
	m_flMusicDynamicSpeed = pKeyValuesData->GetFloat( "MusicDynamicSpeed", 0.0f );

	Q_strncpy( m_szDisplayName, pKeyValuesData->GetString( "DisplayName" ), sizeof( m_szDisplayName ) );
	Q_strncpy( m_szDisplayNameAllCaps, pKeyValuesData->GetString( "DisplayNameAllCaps" ), sizeof( m_szDisplayNameAllCaps ) );

	m_bNewInL4D2 = pKeyValuesData->GetBool( "NewInL4D2", false );
	m_bCSWeapon = pKeyValuesData->GetBool( "CSWeapon", false );
}