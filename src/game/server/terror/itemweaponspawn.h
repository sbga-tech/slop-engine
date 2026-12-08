// ItemWeaponSpawn.h
// A usable entity that can spawn multiple copies of an item
// Copyright 2005 Turtle Rock Studios, Inc.

#ifndef ITEM_WEAPON_SPAWN_H
#define ITEM_WEAPON_SPAWN_H

#include "items.h"
#include "weapon_csbase.h"
#include "director_itemmanager.h"

class CTerrorWeaponInfo;

//-----------------------------------------------------------------------------
class CWeaponSpawn : public CItem, public IResponseRulesWeaponSource
{
public:
	DECLARE_CLASS( CWeaponSpawn, CItem );
	DECLARE_SERVERCLASS();

	CWeaponSpawn( void );
	~CWeaponSpawn();

	virtual void UpdateOnRemove( void );

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	virtual UsePriorityType GetUsePriority( CBaseEntity *pActivator );
	virtual UseType GetUseType( CBaseEntity *pActivator );
	virtual int	ObjectCaps( void );
	// unhook this to avoid cost
	virtual void Touch(CBaseEntity *pOther) {}

	virtual bool ShouldSpawnInPressDemoMode( void ) const { return true; }
	virtual bool ShouldPickupDecrementCount( const CTerrorWeaponInfo *pInfo ) const;

	virtual bool HasBloatedCollision( void ) const { return true; } // set this to avoid costly trigger checks vs. model - use bbox
	virtual bool MyTouch( CBasePlayer *pBasePlayer ) { return false; }	// no touches

	DECLARE_DATADESC();

	virtual const char * GetWeaponModel( void ) const;
	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_NONE; }
	virtual CSWeaponID GetTierUpgradeWeaponID( void ) const { return WEAPON_NONE; }
	virtual const char *GetTierUpgradeWeaponSpawnerName( void ) const { return NULL; }

	// Used on level transition restore
	virtual void SetWeaponID( CSWeaponID weaponID ) { m_weaponID = weaponID; }

	virtual CBaseEntity *GiveItem( CTerrorPlayer *pPlayer, const char *pszWeaponName );

	bool AbsorbWeapon( CWeaponCSBase *weapon );
	bool ModifyWeaponSpawns( void );

	void SetItemCount( int count );
	int GetItemCount( void ) { return m_itemCount; }
	void SetConverted( bool converted ) { m_bConverted = converted; }

	// IResponseRulesWeaponSource
	virtual const char *GetResponseRulesWeaponName( void ) const;

	virtual bool ShouldAllowDuplicatePickup( CTerrorWeapon *pPlayersWeapon );

	static bool WeaponSpawnVisibilityMonitorCallback( CBaseEntity *pVisibleEntity, CBasePlayer *pViewingPlayer );

	virtual const char *GetSpawnedWeaponName( void ) const;				// eg, "rifle", "sniper_military", "melee"
	virtual const char *GetSpawnedWeaponName_Subtype( void ) const;		// eg, "fireaxe", "katana"

protected:
	friend class SavedWeaponSpawn;	// for transitions

	int m_itemCount;
	int m_initialItemCount;
	CNetworkVar( int, m_weaponID );

	float m_flFlowDistance;
	bool m_bConverted;

	static float s_flLowestFlowToAllowWeaponDeletion;
};


inline void CWeaponSpawn::SetItemCount( int count )
{
	m_itemCount = count;
}

// CWeaponSpawnConfigurable spawns its weapon in a specific order to avoid spawning the same weapons next to each other
// or crossing tiers
enum WeaponSpawnPriority
{
	WEAPON_SPAWN_ORDER_LOW_PRIORITY = 0,
	WEAPON_SPAWN_ORDER_SPECIFIC_TYPE,
	WEAPON_SPAWN_ORDER_SPECIFIC_TIER,
	WEAPON_SPAWN_ORDER_SPECIFIC_TIER_AND_TYPE,
	WEAPON_SPAWN_ORDER_SPECIFIC_WEAPON,
};

class CWeaponSpawnConfigurable : public CWeaponSpawn
{
public:
	DECLARE_CLASS( CWeaponSpawnConfigurable, CWeaponSpawn );
	DECLARE_DATADESC();

	virtual void Spawn( void );
	void MakeWeaponSelection( WeaponLocationInfo *pLocation );	// from our potential set of weapons that we can spawn, choose one

	void CalculateSpawnCriteria( void );

	void SetWeaponID( CSWeaponID weaponID );
	virtual CSWeaponID GetWeaponID( void ) const;

	WeaponSpawnPriority GetSpawnPriority() { return m_spawnPriority; }

	virtual bool ShouldPickupDecrementCount( const CTerrorWeaponInfo *pInfo ) const;

	bool ShouldSpawnWithoutDirector() const { return m_bSpawnWithoutDirector; }

protected:
	bool IsWeaponAllowedToSpawn( CCSWeaponInfo *pInfo );
	void SetSpawnPriority( WeaponSpawnPriority spawnPriority ) { m_spawnPriority = spawnPriority; }

	TerrorWeaponTier GetWeaponTier( void );

private:
	string_t m_iszWeaponToSpawn;

	// spawn criteria
	CSWeaponID m_requestedWeaponID;
	TerrorWeaponTier m_requestedTier;
	CSWeaponType m_requestedType;
	int m_iRequestedSlot;

	WeaponSpawnPriority m_spawnPriority;

	bool m_bSpawnWithoutDirector;
};


//-----------------------------------------------------------------------------
class CWeaponScavengeItemSpawn : public CWeaponSpawn
{
public:
	DECLARE_CLASS( CWeaponScavengeItemSpawn, CWeaponSpawn );
	DECLARE_SERVERCLASS();

	CWeaponScavengeItemSpawn();

	virtual const char * GetWeaponModel( void ) const { return ""; }
	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_GASCAN; }

	virtual void Spawn( void );

	const char *GetResponseRulesWeaponName( void ) const;
	void UpdateGlowState( int iNewGlowState );

	void InputSpawnScavengeItem(  inputdata_t &data  );
	void InputTurnGlowsOn(  inputdata_t &data  );
	void InputTurnGlowsOff(  inputdata_t &data  );

	int m_iGlowState;
	EHANDLE m_hSpawnedEntity;
	COutputEvent m_OnItemPickedUp;

	DECLARE_DATADESC();
};

//-----------------------------------------------------------------------------
class CWeaponMeleeSpawn : public CWeaponSpawn
{
public:
	DECLARE_CLASS( CWeaponMeleeSpawn, CWeaponSpawn );
	DECLARE_DATADESC();

	CWeaponMeleeSpawn();

	virtual void Spawn( void );
	virtual const char *GetWeaponModel( void ) const;
	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_MELEE; }
	virtual CBaseEntity *GiveItem( CTerrorPlayer *pPlayer, const char *pszWeaponName );

	virtual const char *GetWeaponString( void );

	void SetMeleeWeaponTypeString( string_t iszMeleeWeapon );

	void MakeWeaponSelection( void );

	// IResponseRulesWeaponSource
	virtual const char *GetResponseRulesWeaponName( void ) const;

	virtual bool ShouldAllowDuplicatePickup( CTerrorWeapon *pPlayersWeapon );

	virtual const char *GetSpawnedWeaponName_Subtype( void ) const;

	MELEE_WEAPON_INFO_HANDLE GetMeleeWeaponInfoHandle( void ) { return m_hMeleeWeaponInfo; }
	void SetMeleeWeaponInfoHandle( MELEE_WEAPON_INFO_HANDLE hInfo ) { m_hMeleeWeaponInfo = hInfo; }

private:
	MELEE_WEAPON_INFO_HANDLE m_hMeleeWeaponInfo;	// what type of melee weapon will spawn here?
	string_t m_iszMeleeWeapon;
};

//-----------------------------------------------------------------------------
extern CUtlVector< CWeaponSpawn * > TheWeaponSpawns;

#endif // ITEM_WEAPON_SPAWN_H
