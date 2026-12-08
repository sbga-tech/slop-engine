//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef MAPINFO_H
#define MAPINFO_H
#ifdef _WIN32
#pragma once
#endif


#include "baseentity.h"

//--------------------------------------------------------------------------------------------------------
class CMapInfo : public CPointEntity
{
public :

	DECLARE_DATADESC();
	DECLARE_CLASS( CMapInfo, CPointEntity );
	
	CMapInfo();
	virtual ~CMapInfo();

	bool KeyValue( const char *szKeyName, const char *szValue );
	void Spawn();

	float GetPainPillDensity( void ) const;
	float GetMolotovDensity( void ) const;
	float GetAmmoDensity( void ) const;
	float GetPipeBombDensity( void ) const;
	float GetPistolDensity( void ) const;
	float GetGasCanDensity( void ) const;
	float GetPropaneTankDensity( void ) const;
	float GetOxygenTankDensity( void ) const;
	float GetMeleeWeaponDensity( void ) const;
	float GetAdrenalineDensity( void ) const;
	float GetDefibrillatorDensity( void ) const;
	float GetVomitJarDensity( void ) const;
	float GetUpgradePackDensity( void ) const;
	float GetSuperWeaponDensity( void ) const;	// shared chainsaws and grenade launchers	
	float GetConfigurableWeaponDensity( void ) const;
	bool ShouldCullConfigurableWeapons( void ) const;
	float GetConfigurableWeaponClusterRange( void ) const;
	float GetMagnumDensity( void ) const;
	bool ShouldCullMagnums( void ) const;

	float GetItemClusterRange( void ) const;
	int GetFinaleItemClusterCount( void ) const;

	

	void InputUpdateCvars( inputdata_t &unused );

	virtual bool IsVersusInfo() const { return false; }

public:
	float m_painPillDensity;
	float m_molotovDensity;
	float m_ammoDensity;
	float m_pipeBombDensity;
	float m_pistolDensity;
	float m_gasCanDensity;
	float m_propaneTankDensity;
	float m_oxygenTankDensity;
	float m_meleeWeaponDensity;
	float m_adrenalineDensity;
	float m_defibrillatorDensity;
	float m_vomitJarDensity;
	float m_upgradepackDensity;
	float m_superWeaponDensity;
	float m_configurableWeaponDensity;
	float m_configurableWeaponClusterRange;
	float m_magnumDensity;

	float m_itemClusterRange;
	int m_finaleItemClusterCount;

};

class CMapInfoVersus : public CMapInfo
{
public:

	DECLARE_CLASS( CMapInfoVersus, CMapInfo );

	CMapInfoVersus();
	virtual ~CMapInfoVersus();

	void Spawn();

	virtual bool IsVersusInfo() const { return true; }
};

//--------------------------------------------------------------------------------------------------------
CMapInfo *GetMapInfo( void );


#endif // MAPINFO_H
