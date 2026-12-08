// director_itemmanager.h

#ifndef DIRECTOR_ITEMMANAGER_H
#define DIRECTOR_ITEMMANAGER_H

#include "director.h"
#include "weapons/meleeweaponinfo.h"

//=============================================================================
// Because the survivor bot code beats the crap out of GetNearestNavArea(), the
// director item manager now keeps a cache of items and their nav areas.
//=============================================================================
struct scavenge_cache_entry_t
{
	TerrorNavArea	*navArea;		// Pointer to the nearest nav area
	float			timeLastHit;	// Keeps track of the last time anyone hit this entry, so we can cull.
};

template< class T >
struct EntityLocationInfo
{
	Vector pos;
	QAngle angle;
	EntityLocationInfo *nextInCluster;					// if non-NULL, this points to the next item in this cluster (CIRCULAR LIST)
	T entity;						// if non-NULL, the entity created for this location
};

template< class T >
struct EntityPopulationInfo
{
	const char *itemName;
	bool isPropPhysics;
	CUtlVector< EntityLocationInfo< T > * > encounters;		// pointers to individuals or first-of-clusters of items that are to be spawned together
	CUtlVector< EntityLocationInfo< T > > items;				// each individual item
	bool bShouldCluster;								// if false, exclude these items from being grouped into clusters when populating the world
};

typedef EntityLocationInfo< CHandle< CBaseEntity > > ItemLocationInfo;
typedef EntityPopulationInfo< CHandle< CBaseEntity > > ItemPopulationInfo;

class CPhysicsProp;
class CWeaponSpawnConfigurable;
typedef EntityLocationInfo< CHandle< CWeaponSpawnConfigurable > > WeaponLocationInfo;
typedef EntityPopulationInfo< CHandle< CWeaponSpawnConfigurable > > WeaponPopulationInfo;

typedef CUtlMap<EHANDLE, scavenge_cache_entry_t, unsigned char> CScavengeItemCache;

typedef enum
{
	ITEM_RESTORE_INFO_DEFAULT = 0,
	ITEM_RESTORE_INFO_MODEL,
	ITEM_RESTORE_INFO_WEAPON,
	ITEM_RESTORE_INFO_MELEE
} ItemRestoreInfo_t;


class CDirectorItemManager : public CDirectorComponent
{
	DECLARE_CLASS( CDirectorItemManager, CDirectorComponent )
public:
	CDirectorItemManager();

	// These population methods indicate how the director should distribute the items that the designers have placed.
	// Default behavior is to collect all items of a type, shuffle them, and then delete items from the list until
	// we have the list reduced to the number that need to be placed. 
	enum population_method_t
	{
		POPULATION_METHOD_RANDOM = 0,			// This is the L4D default
		POPULATION_METHOD_DISTRIBUTE,			// Distribute the items along the flow.
	};

	virtual void Reset( void );
	virtual void OnBeginChangeLevel( void );
	virtual void OnMapLoaded( void );

	void SaveRevisitableItemState( void );

	void OnHealthCabinetOpened( CBaseEntity *cabinet );					// invoked when a survivor opens a health cabinet
	void PopulateWorldWithItems( void );						// distribute scavenge items in the environment
	void ReportAllItems();

	void UpdateItems();

	void FireGameEvent( IGameEvent *gameEvent );

	void RegisterWeaponSpawn( CWeaponSpawnConfigurable *pSpawner );

	void EnsureItemIsInScavengeCache( CBaseEntity *pItem )	{ GetNavAreaForScavengeItem( pItem ); }
	TerrorNavArea *GetNavAreaForScavengeItem( CBaseEntity *pItem );
	bool RemoveItemFromScavengeCache( CBaseEntity *pItem );
	int GetCountOfProspectiveScavengeItem( CSWeaponID weaponID );

	bool ShouldRecreateEntityOnCleanupMap( const char *pClassname );
	bool ShouldTransitionPhysicsProp( CPhysicsProp *pProp );

	// Restricted weapons
	bool AreCSWeaponsAllowed( void );
	bool IsWeaponAllowedToExist( CSWeaponID weaponID );
	bool IsMeleeWeaponAllowedToExist( const char *pszMeleeName );
	//void SetWeaponAllowed_Bat( bool bAllowed );
	void SetWeaponAllowed_CSWeapon( bool bAllowed, CSWeaponAllowed weapon = CS_WEAPON_ALLOWED_NONE );

	bool L4D1SurvivorCanGiveItem( CSWeaponID weapon );
	void L4D1SurvivorMarkWeaponAsGiven( CSWeaponID weapon );

	// spawned item logging for designers
	void WriteScavengeItemsToLog( FileHandle_t logFile,  const char *itemName, ItemPopulationInfo *popInfo, float32 density, float32 area );
	void LogScavengeItems(const char * logFileName);
	void AddSpawnedItemsToList( ItemPopulationInfo *popInfo, CUtlVector< ItemLocationInfo > &spawnedItemList );
	float CalculateScavengeWalkableArea() const;
	const char * GetScavengeItemDebugName( CBaseEntity * pEntity ) const;
	static int SortItemLocationInfoByFlowDistance( const ItemLocationInfo * pItem1, const ItemLocationInfo * pItem2 );

private:
	void DynamicConvertPillsToKits( void );						// Convert pills to first aid kits as needed
	void FixedConvertPillsToKits( float percentage );			// Convert pills to first aid kits once

	struct HealingItemInfo
	{
		EHANDLE entity;
		float flowDistance;
	};
	CUtlVector<HealingItemInfo> &CollectHealingItems( void );
	CountdownTimer m_pillConversionTimer;
	
	CUtlVector< HealingItemInfo > m_healingItemVector;		// set of all pain pills and first aid kits, sorted by flow distance
	int m_healingItemVectorIndex;
	static int CompareFlow( const HealingItemInfo *a, const HealingItemInfo *b );
	bool m_hasCollectedHealingItems;

	enum
	{
		SUPERWEAPON_CHAINSAW = 0,
		SUPERWEAPON_GRENADE_LAUNCHER,
		SUPERWEAPON_M60,

		NUM_SUPERWEAPONS
	};

	typedef struct {
		int		count;
		int		maxSpawns;
	} SuperWeaponCount_t;

	struct ItemRestoreInfoInstance
	{
		Vector pos;
		QAngle angle;

		union
		{
			CSWeaponID weaponID;
			MELEE_WEAPON_INFO_HANDLE meleeWeaponInfo;
		};

		int itemCount;
		int spawnFlags;
	};

	struct ItemRestoreInfo
	{
		ItemRestoreInfo() {}
		ItemRestoreInfo( ItemRestoreInfo const &other )
		{
			name = other.name;
			itemType = other.itemType;

			instances.CopyArray( other.instances.Base(), other.instances.Count() );
		}

		const char *name;
		ItemRestoreInfo_t itemType;
		CUtlVector< ItemRestoreInfoInstance > instances;
	};

	struct RevisitPopulationInfo
	{
		RevisitPopulationInfo() {}
		RevisitPopulationInfo( RevisitPopulationInfo const &other )
		{
			Q_strncpy(mapName, other.mapName, 128);
			restoreItems.CopyArray( other.restoreItems.Base(), other.restoreItems.Count() );
		}

		char mapName[128];
		CUtlVector< ItemRestoreInfo > restoreItems;
	};

	ItemPopulationInfo m_painPillInfo;
	ItemPopulationInfo m_molotovInfo;
	ItemPopulationInfo m_ammoInfo;
	ItemPopulationInfo m_pipeBombInfo;
	ItemPopulationInfo m_pistolInfo;
	ItemPopulationInfo m_magnumInfo;
	ItemPopulationInfo m_gasCanInfo;
	ItemPopulationInfo m_propaneTankInfo;
	ItemPopulationInfo m_oxygenTankInfo;
	ItemPopulationInfo m_meleeWeaponInfo;
	ItemPopulationInfo m_adrenalineInfo;
	ItemPopulationInfo m_defibrillatorInfo;
	ItemPopulationInfo m_vomitJarInfo;
	ItemPopulationInfo m_upgradeInfo;		// Laser sights, future weapon upgrades
	ItemPopulationInfo m_upgradepackInfo;	// Incendiary and Explosive
	ItemPopulationInfo m_chainsawInfo;
	ItemPopulationInfo m_grenadeLauncherInfo;
	ItemPopulationInfo m_M60Info;
	ItemPopulationInfo m_configurableWeaponInfo;
	

	CUtlVector< RevisitPopulationInfo > m_mapRevisitInfo;

	RevisitPopulationInfo *GetMapRevisitPopulationInfo(const char *pMapName);

	void FindExistingItems( const char *name, ItemRestoreInfo *pItemRestoreInfo, ItemRestoreInfo_t nItemRestoreType );
	void RemoveAllItems();

	CUtlVector< ItemLocationInfo * > m_finaleEncounters;	// pointers to individuals or first-of-clusters of items that are to be spawned together in the finale

	void CollectAllItemLocations( void );

	template< typename T >
	void CollectItemLocations( const char *itemName, EntityPopulationInfo< T > *info, bool mustExistInFinale = false, bool bCluster = true );

	template< typename T >
	void CollectPropPhysicsLocations( const char *itemName, EntityPopulationInfo< T > *info );

	template< typename T >
	void CollateEncounters( EntityPopulationInfo< T > *info, bool mustExistInFinale, float flClusterRange, CUtlVector< EntityLocationInfo< T > * > *finaleInfo = NULL );

	template< typename T >
	int PopulateItems( CUtlVector< EntityLocationInfo< T > * > *encounters, int desiredCount, population_method_t = POPULATION_METHOD_RANDOM );

	template< typename T >
	void PopulateItemsAlongFlow( CUtlVector< EntityLocationInfo< T > * > *encounters, int desiredCount );

	template< typename T >
	void DrawItems( const char *itemName, EntityPopulationInfo< T > *info );

	void SpawnWeapons( void );

	CUtlVector< CHandle< CWeaponSpawnConfigurable > > m_weaponSpawns;
	CScavengeItemCache m_scavengeCache;

	//bool m_bGamestopBatShouldSpawn;
	//bool m_bWeaponAllowed_Bat;

	bool m_bWeaponAllowed_CSWeapons;
	CSWeaponAllowed m_CSWeaponAllowed;

	bool m_bL4D1SurvivorCanGiveSuperWeapon;
	bool m_bL4D1SurvivorCanGiveDefib;

	// ---------------------------------------------------------------------------------
};

#endif // DIRECTOR_ITEMMANAGER_H
