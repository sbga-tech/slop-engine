//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "mapinfo.h"
#include "terror/terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar DirectorScavengeItemOverride( "director_scavenge_item_override", "0", FCVAR_CHEAT, "Override map-specified item densities with cvar values for tuning" );
extern ConVar DirectorDebugScavengeItems;
extern ConVar director_finale_item_cluster_count;
extern ConVar director_item_cluster_range;

ConVar DirectorPainPillDensity( "director_pain_pill_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar DirectorMolotovDensity( "director_molotov_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar DirectorAmmoDensity( "director_ammo_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar DirectorPipeBombDensity( "director_pipe_bomb_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar DirectorPistolDensity( "director_pistol_density", "4", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar DirectorGasCanDensity( "director_gas_can_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar DirectorOxygenTankDensity( "director_oxygen_tank_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar DirectorPropaneTankDensity( "director_propane_tank_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar director_melee_weapon_density( "director_melee_weapon_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar director_adrenaline_density( "director_adrenaline_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar director_defibrillator_density( "director_defibrillator_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar director_vomitjar_density( "director_vomitjar_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar director_upgradepack_density( "director_upgradepack_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar director_super_weapon_density( "director_super_weapon_density", "6.48", FCVAR_CHEAT, "Items per 100 yards square" );
ConVar director_configurable_weapon_spawn_density( "director_configurable_weapon_spawn_density", "-1.0", FCVAR_CHEAT, "Items per 100 yards square (-1 to spawn all)" );
ConVar director_magnum_spawn_density( "director_magnum_spawn_density", "-1.0", FCVAR_CHEAT, "Items per 100 yards square (-1 to spawn all)" );
extern ConVar director_weapon_cluster_range;

//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( info_map_parameters, CMapInfo );
BEGIN_DATADESC( CMapInfo )
	DEFINE_INPUTFUNC( FIELD_VOID, "UpdateCvars", InputUpdateCvars ),
END_DATADESC()

LINK_ENTITY_TO_CLASS( info_map_parameters_versus, CMapInfoVersus );

//--------------------------------------------------------------------------------------------------------
CMapInfo *g_pMapInfo = NULL;
CMapInfoVersus *g_pMapInfoVersus = NULL;

//--------------------------------------------------------------------------------------------------------
CMapInfo *GetMapInfo( void )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		if ( g_pMapInfoVersus )
			return g_pMapInfoVersus;
		else if ( g_pMapInfo )
			return g_pMapInfo;

		CBaseEntity::Create( "info_map_parameters_versus", vec3_origin, vec3_angle );
		return g_pMapInfoVersus;
	}
	else
	{
		if ( g_pMapInfo )
			return g_pMapInfo;

		CBaseEntity::Create( "info_map_parameters", vec3_origin, vec3_angle );
		return g_pMapInfo;
	}
}


//--------------------------------------------------------------------------------------------------------
CMapInfo::CMapInfo()
{
	// Establish defaults in case a map has a partially-specified entity from an old fgd file (poor man's versioning)
	m_painPillDensity = DirectorPainPillDensity.GetFloat();
	m_molotovDensity = DirectorMolotovDensity.GetFloat();
	m_ammoDensity = DirectorAmmoDensity.GetFloat();
	m_pipeBombDensity = DirectorPipeBombDensity.GetFloat();
	m_pistolDensity = DirectorPistolDensity.GetFloat();
	m_gasCanDensity = DirectorGasCanDensity.GetFloat();
	m_propaneTankDensity = DirectorPropaneTankDensity.GetFloat();
	m_oxygenTankDensity = DirectorOxygenTankDensity.GetFloat();
	m_adrenalineDensity = director_adrenaline_density.GetFloat();
	m_defibrillatorDensity = director_defibrillator_density.GetFloat();
	m_meleeWeaponDensity = director_melee_weapon_density.GetFloat();
	m_vomitJarDensity = director_vomitjar_density.GetFloat();
	m_upgradepackDensity = director_upgradepack_density.GetFloat();
	m_superWeaponDensity = director_super_weapon_density.GetFloat();
	m_configurableWeaponDensity = director_configurable_weapon_spawn_density.GetFloat();
	m_configurableWeaponClusterRange = director_weapon_cluster_range.GetFloat();
	m_magnumDensity = director_magnum_spawn_density.GetFloat();

	m_itemClusterRange = director_item_cluster_range.GetFloat();
	m_finaleItemClusterCount = director_finale_item_cluster_count.GetInt();
}

CMapInfoVersus::CMapInfoVersus()
{
}

//--------------------------------------------------------------------------------------------------------
void CMapInfo::InputUpdateCvars( inputdata_t &unused )
{
	DirectorScavengeItemOverride.SetValue( 1 );

	DirectorPainPillDensity.SetValue( m_painPillDensity );
	DirectorMolotovDensity.SetValue( m_molotovDensity );
	DirectorAmmoDensity.SetValue( m_ammoDensity );
	DirectorPipeBombDensity.SetValue( m_pipeBombDensity );
	DirectorPistolDensity.SetValue( m_pistolDensity );
	DirectorGasCanDensity.SetValue( m_gasCanDensity );
	DirectorPropaneTankDensity.SetValue( m_propaneTankDensity );
	DirectorOxygenTankDensity.SetValue( m_oxygenTankDensity );
	director_melee_weapon_density.SetValue( m_meleeWeaponDensity );
	director_adrenaline_density.SetValue( m_adrenalineDensity );
	director_defibrillator_density.SetValue( m_defibrillatorDensity );
	director_vomitjar_density.SetValue( m_vomitJarDensity );
	director_upgradepack_density.SetValue( m_upgradepackDensity );
	director_super_weapon_density.SetValue( m_superWeaponDensity );
	director_configurable_weapon_spawn_density.SetValue( m_configurableWeaponDensity );
	director_weapon_cluster_range.SetValue( m_configurableWeaponClusterRange );
	director_magnum_spawn_density.SetValue( m_magnumDensity );

	director_item_cluster_range.SetValue( m_itemClusterRange );
	director_finale_item_cluster_count.SetValue( m_finaleItemClusterCount );
}


//--------------------------------------------------------------------------------------------------------
CMapInfo::~CMapInfo()
{
	if ( g_pMapInfo == this )
		g_pMapInfo = NULL;
}

CMapInfoVersus::~CMapInfoVersus()
{
	if ( g_pMapInfoVersus == this )
		g_pMapInfoVersus = NULL;
}

//--------------------------------------------------------------------------------------------------------
void CMapInfo::Spawn( void )
{ 
	SetMoveType( MOVETYPE_NONE );
	SetSolid( SOLID_NONE );
	AddEffects( EF_NODRAW );

	if ( !IsVersusInfo() )
	{
		if ( g_pMapInfo )
		{
			// Should only be one of these.
			Warning( "Warning: Multiple info_map_parameters entities in map!\n" );
		}
		else
		{
			g_pMapInfo = this;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CMapInfoVersus::Spawn( void )
{ 
	BaseClass::Spawn();

	if ( g_pMapInfoVersus )
	{
		// Should only be one of these.
		Warning( "Warning: Multiple info_map_parameters_versus entities in map!\n" );
	}
	else
	{
		g_pMapInfoVersus = this;
	}
}

//--------------------------------------------------------------------------------------------------------
bool CMapInfo::KeyValue( const char *szKeyName, const char *szValue )
{
	// Only override defaults for variables that are specified in the entity (poor man's versioning)
	if ( FStrEq( szKeyName, "PainPillDensity") )
	{
		m_painPillDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "MolotovDensity") )
	{
		m_molotovDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "AmmoDensity" ) )
	{
		m_ammoDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "PipeBombDensity") )
	{
		m_pipeBombDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "PistolDensity") )
	{
		m_pistolDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "GasCanDensity") )
	{
		m_gasCanDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "PropaneTankDensity") )
	{
		m_propaneTankDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "OxygenTankDensity") )
	{
		m_oxygenTankDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "MeleeWeaponDensity") )
	{
		m_meleeWeaponDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "AdrenalineDensity") )
	{
		m_adrenalineDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "DefibrillatorDensity" ) )
	{
		m_defibrillatorDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "VomitJarDensity" ) )
	{
		m_vomitJarDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "UpgradepackDensity" ) )
	{
		m_upgradepackDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "ChainsawDensity" ) )
	{
		m_superWeaponDensity = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "ConfigurableWeaponDensity" ) )
	{
		m_configurableWeaponDensity = atof(szValue);
		return true;
	}	
	else if ( FStrEq( szKeyName, "ConfigurableWeaponClusterRange" ) )
	{
		m_configurableWeaponClusterRange = atof(szValue);
		return true;
	}		
	else if ( FStrEq( szKeyName, "MagnumDensity" ) )
	{
		m_magnumDensity = atof(szValue);
		return true;
	}		
	else if ( FStrEq( szKeyName, "ItemClusterRange") )
	{
		m_itemClusterRange = atof(szValue);
		return true;
	}
	else if ( FStrEq( szKeyName, "FinaleItemClusterCount") )
	{
		m_finaleItemClusterCount = atof(szValue);
		return true;
	}

	return BaseClass::KeyValue( szKeyName, szValue );
}


//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetPainPillDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? DirectorPainPillDensity.GetFloat() : m_painPillDensity;
}


//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetMolotovDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? DirectorMolotovDensity.GetFloat() : m_molotovDensity;
}

//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetAmmoDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? DirectorAmmoDensity.GetFloat() : m_ammoDensity;
}

//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetPipeBombDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? DirectorPipeBombDensity.GetFloat() : m_pipeBombDensity;
}


//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetPistolDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? DirectorPistolDensity.GetFloat() : m_pistolDensity;
}


//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetGasCanDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? DirectorGasCanDensity.GetFloat() : m_gasCanDensity;
}


//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetPropaneTankDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? DirectorPropaneTankDensity.GetFloat() : m_propaneTankDensity;
}


//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetOxygenTankDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? DirectorOxygenTankDensity.GetFloat() : m_oxygenTankDensity;
}


//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetMeleeWeaponDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? director_melee_weapon_density.GetFloat() : m_meleeWeaponDensity;
}

//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetAdrenalineDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? director_adrenaline_density.GetFloat() : m_adrenalineDensity;
}

//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetDefibrillatorDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? director_defibrillator_density.GetFloat() : m_defibrillatorDensity;
}

//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetVomitJarDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? director_vomitjar_density.GetFloat() : m_vomitJarDensity;
}

//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetUpgradePackDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? director_upgradepack_density.GetFloat() : m_upgradepackDensity;
}

//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetSuperWeaponDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? director_super_weapon_density.GetFloat() : m_superWeaponDensity;
}

//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetConfigurableWeaponDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? director_configurable_weapon_spawn_density.GetFloat() : m_configurableWeaponDensity;
}

//--------------------------------------------------------------------------------------------------------
bool CMapInfo::ShouldCullConfigurableWeapons( void ) const
{
	return GetConfigurableWeaponDensity() >= 0;
}

//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetConfigurableWeaponClusterRange( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? director_weapon_cluster_range.GetFloat() : m_configurableWeaponClusterRange;
}

//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetMagnumDensity( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? director_magnum_spawn_density.GetFloat() : m_magnumDensity;
}

//--------------------------------------------------------------------------------------------------------
bool CMapInfo::ShouldCullMagnums( void ) const
{
	return GetMagnumDensity() >= 0;
}

//--------------------------------------------------------------------------------------------------------
float CMapInfo::GetItemClusterRange( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? director_item_cluster_range.GetFloat() : m_itemClusterRange;
}

//--------------------------------------------------------------------------------------------------------
int CMapInfo::GetFinaleItemClusterCount( void ) const
{
	return DirectorScavengeItemOverride.GetBool() ? director_finale_item_cluster_count.GetInt() : m_finaleItemClusterCount;
}
