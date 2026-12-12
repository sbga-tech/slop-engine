// director_itemmanager.cpp

#include "cbase.h"
#include "namedpoints.h"

#include "terrorplayer.h"
#include "director_itemmanager.h"

#include "physobj.h"
#include "terrorgamerules.h"
#include "weapons/terrorweapon.h"
#include "itemweaponspawn.h"
#include "mapinfo.h"
#include "l4d_gamestats.h"
#include "director_tactical.h"
#include "director_challenge.h"
#include "playerspawn.h"
#include "prophealthcabinet.h"
#include "checkpoint.h"

#include "tier0/vcrmode.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar director_debug_scavenge_items( "director_debug_scavenge_items", "0", FCVAR_CHEAT );
ConVar DirectorConvertPills( "director_convert_pills", "1", FCVAR_CHEAT );
ConVar director_convert_pills_to_defib_health( "director_convert_pills_to_defib_health", "25", FCVAR_CHEAT );
ConVar DirectorConvertPillsCriticalHealth( "director_convert_pills_critical_health", "50", FCVAR_CHEAT );
ConVar DirectorMustCreateAllScavengeItems( "director_must_create_all_scavenge_items", "0", FCVAR_CHEAT );
ConVar director_item_cluster_range( "director_item_cluster_range", "50", FCVAR_CHEAT, "Scavenge items of the same kind that are this close to each other are considered a single 'cluster' for population purposes" );
ConVar director_weapon_cluster_range( "director_weapon_cluster_range", "100", FCVAR_CHEAT, "Scavenge weapons within this range are selected to be of the same tier, and not contain duplicate types" );

ConVar director_finale_item_cluster_count( "director_finale_item_cluster_count", "3", FCVAR_CHEAT, "How many clusters of items will be populated in the finale" );
ConVar director_item_placement_method( "director_item_placement_method", "1", FCVAR_CHEAT, "Which scavenge item placement method to use (0 = old, 1 = new)" );
ConVar director_item_placement_spew( "director_item_placement_spew", "0", FCVAR_CHEAT, "Whether director item placement should spew a bunch of stats about what it did." );
ConVar director_per_map_weapon_upgrade_chance( "director_per_map_weapon_upgrade_chance", "0.25", FCVAR_CHEAT );
ConVar director_debug_revisit( "director_debug_revisit", "0", FCVAR_CHEAT );

//void SpawnGamestopBonus( void );


#define NUM_RESTORABLE_ITEMS 17
const char RestorableItems[NUM_RESTORABLE_ITEMS][128] = 
{
	"weapon_pain_pills_spawn",
	"weapon_first_aid_kit_spawn",
	"weapon_molotov_spawn",
	"weapon_pipe_bomb_spawn",
	"weapon_pistol_spawn",
	"weapon_pistol_magnum_spawn",
	"weapon_ammo_spawn",
	"upgrade_laser_sight",
	"weapon_adrenaline_spawn",
	"weapon_defibrillator_spawn",
	"weapon_vomitjar_spawn",
	"weapon_gascan_spawn",
	"weapon_upgradepack_incendiary_spawn",
	"weapon_upgradepack_explosive_spawn",
	"weapon_grenade_launcher_spawn",
	"weapon_chainsaw_spawn",
	"weapon_rifle_m60_spawn"
};

#define NUM_RESTORABLE_MODELS 4
const char RestorableModels[NUM_RESTORABLE_MODELS][128] = 
{
	"models/props_junk/gascan001a.mdl",
	"models/props_equipment/oxygentank01.mdl",
	"models/props_junk/propanecanister001a.mdl",
	"models/props_junk/gnome.mdl"
};

CDirectorItemManager::CDirectorItemManager() : m_scavengeCache( DefLessFunc( EHANDLE ) )
{
	//m_bGamestopBatShouldSpawn = false;
}

//--------------------------------------------------------------------------------------------------------

void CDirectorItemManager::FindExistingItems( const char *name, ItemRestoreInfo *pItemRestoreInfo, ItemRestoreInfo_t nItemRestoreType )
{
	pItemRestoreInfo->name = name;
	bool bIsPhysProp = ( nItemRestoreType == ITEM_RESTORE_INFO_MODEL );
	pItemRestoreInfo->itemType = nItemRestoreType;

	CBaseEntity *item = gEntList.FindEntityByClassname( NULL, bIsPhysProp ? "prop_physics" : name );
	while ( item )
	{
		// If we're on a physics prop, model name must match
		if ( !item->IsMarkedForDeletion() && ( !bIsPhysProp || FStrEq( name, item->GetModelName().ToCStr() ) ) )
		{
			ItemRestoreInfoInstance instance;

			instance.pos = item->GetAbsOrigin();
			instance.angle = item->GetAbsAngles();
			instance.itemCount = 1;
			
			CWeaponSpawn *pSpawn = dynamic_cast< CWeaponSpawn * >( item );
			if ( pSpawn )
			{
				instance.itemCount = pSpawn->GetItemCount();
				
				if ( pItemRestoreInfo->itemType == ITEM_RESTORE_INFO_WEAPON )
				{
					instance.weaponID = pSpawn->GetWeaponID();
				}
			}

			if ( pItemRestoreInfo->itemType == ITEM_RESTORE_INFO_MELEE )
			{
				CWeaponMeleeSpawn *pSpawn = dynamic_cast< CWeaponMeleeSpawn * >( item );
				if ( pSpawn )
				{
					instance.meleeWeaponInfo = pSpawn->GetMeleeWeaponInfoHandle();
					instance.itemCount = pSpawn->GetItemCount();
					instance.spawnFlags = pSpawn->GetSpawnFlags();
				}
			}

			pItemRestoreInfo->instances.AddToTail( instance );
		}

		item = gEntList.FindEntityByClassname( item, bIsPhysProp ? "prop_physics" : name );
	}
}

void CDirectorItemManager::OnMapLoaded( void )
{
	if ( CTerrorGameRules::IsVersusMode() || !TheDirector->IsTransitioned() )
	{
		// Clear the state 
		m_mapRevisitInfo.RemoveAll();

		if ( director_debug_revisit.GetBool() )
		{
			DevMsg( "REVISIT: Clearing all revisit record\n" );
		}
	}

	// Only change our setting at level start, so players joining and setting this mid round
	// don't cause a spawn without precache, eg on a versus flip
	// m_bGamestopBatShouldSpawn = IsMeleeWeaponAllowedToExist( "baseball_bat" );
}

void CDirectorItemManager::OnBeginChangeLevel( void )
{
	// Is the current map a revisit_original - somewhere we'll be returning to later in the campaign
	KeyValues *pMapInfo = CTerrorGameRules::GetMissionCurrentMap();
	if ( !pMapInfo )
		return;

	if ( pMapInfo->GetBool( "revisitable" ) )
	{
		SaveRevisitableItemState();
	}
}

bool CDirectorItemManager::ShouldRecreateEntityOnCleanupMap( const char *pClassname )
{
	// no for restorable items, they will be restored by the revisiting code

	if ( FStrEq( pClassname, "weapon_spawn" ) || FStrEq( pClassname, "weapon_melee_spawn" ) || FStrEq( pClassname, "weapon_item_spawn" ) )
	{
		return false;
	}
	
	for ( int i = 0; i < NUM_RESTORABLE_ITEMS; i++ )
	{
		if ( FStrEq( pClassname, RestorableItems[i] ) )
		{
			return false;
		}
	}

	return true;
}

bool CDirectorItemManager::ShouldTransitionPhysicsProp( CPhysicsProp *pProp )
{
	if ( !pProp )
		return false;

	for ( int i = 0; i < NUM_RESTORABLE_MODELS; i++ )
	{
		if ( FStrEq( STRING( pProp->GetModelName() ), RestorableModels[i] ) )
		{
			return true;
		}
	}
	return false;
}

void CDirectorItemManager::SaveRevisitableItemState( void )
{
	RevisitPopulationInfo newRevisitInfo;
	Q_strncpy( newRevisitInfo.mapName, gpGlobals->mapname.ToCStr(), 128 );

	bool bDebugRevisit = director_debug_revisit.GetBool();

	if ( bDebugRevisit )
		DevMsg( "REVISIT: Saving revisitable state\n" );

	for ( int i = 0; i < NUM_RESTORABLE_ITEMS; i++ )
	{
		ItemRestoreInfo newItemRestoreInfo;
		FindExistingItems( RestorableItems[i], &newItemRestoreInfo, ITEM_RESTORE_INFO_DEFAULT );
		newRevisitInfo.restoreItems.AddToTail( newItemRestoreInfo );

		if ( bDebugRevisit )
			DevMsg( "REVISIT: Saving %d instances of item %s\n", newItemRestoreInfo.instances.Count(), newItemRestoreInfo.name );
	}

	for ( int i = 0; i < NUM_RESTORABLE_MODELS; i++ )
	{
		ItemRestoreInfo newItemRestoreInfo;
		FindExistingItems( RestorableModels[i], &newItemRestoreInfo, ITEM_RESTORE_INFO_MODEL );
		newRevisitInfo.restoreItems.AddToTail( newItemRestoreInfo );

		if ( bDebugRevisit )
			DevMsg( "REVISIT: Saving %d instances of prop_physics ( %s )\n", newItemRestoreInfo.instances.Count(), newItemRestoreInfo.name );
	}

	{
		ItemRestoreInfo newItemRestoreInfo;
		FindExistingItems( "weapon_spawn", &newItemRestoreInfo, ITEM_RESTORE_INFO_WEAPON );	// save weaponID
		newRevisitInfo.restoreItems.AddToTail( newItemRestoreInfo );

		if ( bDebugRevisit )
			DevMsg( "REVISIT: Saving %d instances of weapon_spawn\n", newItemRestoreInfo.instances.Count() );
	}

	{
		ItemRestoreInfo newItemRestoreInfo;
		FindExistingItems( "weapon_melee_spawn", &newItemRestoreInfo, ITEM_RESTORE_INFO_MELEE );	// save melee info handle
		newRevisitInfo.restoreItems.AddToTail( newItemRestoreInfo );

		if ( bDebugRevisit )
			DevMsg( "REVISIT: Saving %d instances of weapon_melee_spawn\n", newItemRestoreInfo.instances.Count() );
	}

	if ( bDebugRevisit )
		DevMsg( "REVISIT: Save complete, %d items saved\n", newRevisitInfo.restoreItems.Count() );

	m_mapRevisitInfo.AddToHead( newRevisitInfo );
}

template < typename T >
void CDirectorItemManager::DrawItems( const char *itemName, EntityPopulationInfo< T > *popInfo )
{
	int i;

	for( i=0; i<popInfo->encounters.Count(); ++i )
	{
		ItemLocationInfo *first = popInfo->encounters[i];

		// walk circular list of items in this encounter
		ItemLocationInfo *item = first;
		do
		{
			NDebugOverlay::Text( item->pos, itemName, false, NDEBUG_PERSIST_TILL_NEXT_SERVER );
			NDebugOverlay::Axis( item->pos, item->angle, 5.0f, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );

			if ( item->nextInCluster )
			{
				NDebugOverlay::Line( item->pos, item->nextInCluster->pos, 255, 255, 0, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
			}

			if ( item->entity != NULL )
			{
				NDebugOverlay::VertArrow( item->pos + Vector( 0, 0, 25 ), item->pos, 5.0f, 255, 100, 0, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
			}

			item = item->nextInCluster;
		}
		while( item != NULL && item != first );
	}


	for( i=0; i<m_finaleEncounters.Count(); ++i )
	{
		ItemLocationInfo *first = m_finaleEncounters[i];

		// walk circular list of items in this encounter
		ItemLocationInfo *item = first;
		do
		{
			NDebugOverlay::Text( item->pos, itemName, false, NDEBUG_PERSIST_TILL_NEXT_SERVER );
			NDebugOverlay::Axis( item->pos, item->angle, 5.0f, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );

			if ( item->nextInCluster )
			{
				NDebugOverlay::Line( item->pos, item->nextInCluster->pos, 255, 0, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
			}

			if ( item->entity != NULL )
			{
				NDebugOverlay::VertArrow( item->pos + Vector( 0, 0, 25 ), item->pos, 5.0f, 0, 255, 255, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
			}

			item = item->nextInCluster;
		}
		while( item != NULL && item != first );
	}
}


void CDirectorItemManager::FireGameEvent( IGameEvent *gameEvent )
{
	if ( FStrEq( gameEvent->GetName(), "round_start_post_nav" ) )
	{
		SpawnWeapons();			// weapon_spawn_configurable entities should select what weapon to spawn

		// at this point, all of the entities have been restored and the flow has been computed
		CollectAllItemLocations();
		PopulateWorldWithItems();

		if ( CTerrorGameRules::IsVersusMode() )
		{
			// If the current map is not in the revisit struct, save it
			if ( !GetMapRevisitPopulationInfo( gpGlobals->mapname.ToCStr() ) )
			{
				// Force prop_health_cabinets to decide so their items get into the save state
				CBaseEntity* ent = NULL; 

				while ( ( ent = gEntList.FindEntityByClassname( ent, "prop_health_cabinet" ) ) != NULL )
				{
					CPropHealthCabinet *pCabinet = dynamic_cast< CPropHealthCabinet * >( ent );
					if ( pCabinet )
					{
						pCabinet->SpawnItems();
					}
				}

				// Save our state
				SaveRevisitableItemState();
			}
		}

		/*
		if ( m_bGamestopBatShouldSpawn )
		{
			SpawnGamestopBonus();
		}
		*/		
	}
}

void CDirectorItemManager::RegisterWeaponSpawn( CWeaponSpawnConfigurable *pSpawner )
{
	if ( !pSpawner || pSpawner->IsMarkedForDeletion() )
		return;

	CHandle< CWeaponSpawnConfigurable > h;
	h = pSpawner;

	Assert( m_weaponSpawns.Find( h ) == m_weaponSpawns.InvalidIndex() );
	m_weaponSpawns.AddToTail( h );
}

static int WeaponSpawnSort( EntityLocationInfo< CHandle< CWeaponSpawnConfigurable > > const *location1,
						  EntityLocationInfo< CHandle< CWeaponSpawnConfigurable > > const *location2 )
{
	CWeaponSpawnConfigurable *pSpawn1 = location1->entity;
	CWeaponSpawnConfigurable *pSpawn2 = location2->entity;

	WeaponSpawnPriority priority1 = ( pSpawn1 ) ? pSpawn1->GetSpawnPriority() : WEAPON_SPAWN_ORDER_LOW_PRIORITY;
	WeaponSpawnPriority priority2 = ( pSpawn2 ) ? pSpawn2->GetSpawnPriority() : WEAPON_SPAWN_ORDER_LOW_PRIORITY;

	return priority1 < priority2;
}

void CDirectorItemManager::SpawnWeapons( void )
{
	KeyValues *pMapInfo = CTerrorGameRules::GetMissionCurrentMap();
	if ( pMapInfo )
	{
		const char *pszRevisitSource = NULL;

		// If a revisit exists for the current map, use it
		if ( CTerrorGameRules::IsVersusMode() )
		{
			if ( TheDirector->InSecondHalfOfRound() )
			{
				pszRevisitSource = gpGlobals->mapname.ToCStr();
			}
		}
		else
		{
			pszRevisitSource = pMapInfo->GetString( "revisit_source", NULL );
		}

		if ( pszRevisitSource && GetMapRevisitPopulationInfo( pszRevisitSource ) )
		{
			if ( director_debug_revisit.GetBool() )
			{
				DevMsg( "REVISIT: revisit source found, deleting all weapon_spawn entities\n" );
			}

			// delete all the weapon spawns, revisit info will place them
			int iCount = m_weaponSpawns.Count();
			for ( int i=0; i<iCount; i++ )
			{
				CWeaponSpawnConfigurable *pWeaponSpawn = m_weaponSpawns.Element(i);
				if ( pWeaponSpawn )
				{
					UTIL_Remove( pWeaponSpawn );
				}
			}

			m_weaponSpawns.RemoveAll();
			return;
		}
	}	

	// CWeaponSpawnConfigurables that aren't "Spawn Without Director" / "SF_ITEM_MUST_EXIST"
	m_configurableWeaponInfo.itemName = "weapon_spawn";
	m_configurableWeaponInfo.isPropPhysics = false;
	m_configurableWeaponInfo.bShouldCluster = true;
	m_configurableWeaponInfo.encounters.RemoveAll();
	m_configurableWeaponInfo.items.RemoveAll();


	// collect all the CWeaponSpawnConfigurable entities
	WeaponPopulationInfo weaponPopulation;

	weaponPopulation.itemName = "weapon_spawn";
	weaponPopulation.isPropPhysics = false;
	weaponPopulation.bShouldCluster = true;
	weaponPopulation.items.RemoveAll();
	
	int iCount = m_weaponSpawns.Count();
	for ( int i=0; i<iCount; i++ )
	{
		CWeaponSpawnConfigurable *pWeaponSpawn = m_weaponSpawns.Element(i);
		if ( pWeaponSpawn && !pWeaponSpawn->IsMarkedForDeletion() )
		{
			WeaponLocationInfo info;
			info.pos = pWeaponSpawn->GetAbsOrigin();
			info.angle = pWeaponSpawn->GetAbsAngles();
			info.nextInCluster = NULL;
			info.entity = pWeaponSpawn;

			weaponPopulation.items.AddToTail( info );

			if ( !pWeaponSpawn->ShouldSpawnWithoutDirector() && !pWeaponSpawn->HasSpawnFlags( SF_ITEM_MUST_EXIST ) )
			{
				ItemLocationInfo itemInfo;
				itemInfo.pos = pWeaponSpawn->GetAbsOrigin();
				itemInfo.angle = pWeaponSpawn->GetAbsAngles();
				itemInfo.nextInCluster = NULL;
				itemInfo.entity = pWeaponSpawn;

				m_configurableWeaponInfo.items.AddToTail( itemInfo );
			}
		}
	}

	m_weaponSpawns.RemoveAll();
	
	// sort them by their spawn priority
	weaponPopulation.items.Sort( WeaponSpawnSort ); 

	float clusterRange = director_weapon_cluster_range.GetFloat();

	if (CMapInfo *mapInfo = GetMapInfo())
	{
		clusterRange = mapInfo->GetConfigurableWeaponClusterRange();
	}


	CollateEncounters( &weaponPopulation, false, clusterRange );
	CollateEncounters( &m_configurableWeaponInfo, false, clusterRange );
	

	// now iterate the items in weaponPopulation and select weapons, they are in priority order
	iCount = weaponPopulation.items.Count();
	for ( int i=0; i<iCount; i++ )
	{
		WeaponLocationInfo *pLocation = &weaponPopulation.items.Element(i);
		if ( pLocation )
		{
			CWeaponSpawnConfigurable *pWeaponSpawn = pLocation->entity;
			if ( pWeaponSpawn )
			{
				pWeaponSpawn->MakeWeaponSelection( pLocation );
			}
		}
	}
}

void CDirectorItemManager::UpdateItems()
{
	if ( director_debug_scavenge_items.GetBool() )
	{
		DrawItems( "PILLS", &m_painPillInfo );
		DrawItems( "MOLOTOV", &m_molotovInfo );
		DrawItems( "AMMO", &m_ammoInfo );
		DrawItems( "PIPE BOMB", &m_pipeBombInfo );
		DrawItems( "PISTOL", &m_pistolInfo );
		DrawItems( "MAGNUM", &m_magnumInfo );
		DrawItems( "GAS CAN", &m_gasCanInfo );
		DrawItems( "O2 TANK", &m_oxygenTankInfo );
		DrawItems( "PROPANE TANK", &m_propaneTankInfo );
		DrawItems( "MELEE WEAPON", &m_meleeWeaponInfo );
		DrawItems( "ADRENALINE", &m_adrenalineInfo );
		DrawItems( "DEFIBRILLATOR", &m_defibrillatorInfo );
		DrawItems( "VOMIT JAR", &m_vomitJarInfo );
		DrawItems( "UPGRADE", &m_upgradeInfo );
		DrawItems( "UPGRADEPACK", &m_upgradepackInfo );
		DrawItems( "CHAINSAW", &m_chainsawInfo );
		DrawItems( "GRENADE LAUNCHER", &m_grenadeLauncherInfo );
		DrawItems( "M60", &m_M60Info );
		DrawItems( "WEAPONSPAWN", &m_configurableWeaponInfo );
	}

	if ( DirectorConvertPills.GetBool() && GetDifficulty() != DIFFICULTY_IMPOSSIBLE && !CTerrorGameRules::HasPlayerControlledZombies() && TheDirector->GetChallengeMode()->AllowPillConversion() && m_pillConversionTimer.HasStarted() && m_pillConversionTimer.IsElapsed() )
	{
		float percentage;
		DirectorHealthkitConversionMode_t mode = GetOuter()->GetHealthkitConversionMode( &percentage );
		if ( mode == DHCM_DYNAMIC_CONVERSION )
		{
			DynamicConvertPillsToKits();
			m_pillConversionTimer.Start( 5.0f );
		}
		// versus conversion is done earlier now
	}
}
void CDirectorItemManager::Reset( void )
{
	m_scavengeCache.RemoveAll();
	m_healingItemVector.RemoveAll();
	m_hasCollectedHealingItems = false;
	m_pillConversionTimer.Start( 5.0f ); // delay pill collection until the map spawns them all

	m_bL4D1SurvivorCanGiveSuperWeapon = true;
	m_bL4D1SurvivorCanGiveDefib = true;
}

//--------------------------------------------------------------------------------------------------------
// Invoked when a survivor opens a health cabinet
void CDirectorItemManager::OnHealthCabinetOpened( CBaseEntity *cabinet )
{
	Extent cabinetExtent;
	cabinet->CollisionProp()->WorldSpaceSurroundingBounds( &cabinetExtent.lo, &cabinetExtent.hi );

	for( int i = m_healingItemVectorIndex; i < m_healingItemVector.Count(); ++i )
	{
		HealingItemInfo &info = m_healingItemVector[ i ];
		CBaseEntity *item = info.entity.Get();

		// skip already-converted pills
		if ( !item )
			continue;

		Extent itemExtent;
		item->CollisionProp()->WorldSpaceSurroundingBounds( &itemExtent.lo, &itemExtent.hi );

		// Mark item inside the open cabinet as visible - it can no longer be converted
		if ( cabinetExtent.IsOverlapping( itemExtent ) )
		{
			info.entity = NULL;

			DevMsg( "Pills inside opening cabinet visible to team at ( %3.2f, %3.2f, %3.2f )\n", 
				item->WorldSpaceCenter().x, 
				item->WorldSpaceCenter().y, 
				item->WorldSpaceCenter().z ); 
		}
	}
}

//--------------------------------------------------------------------------------------------------------
int CDirectorItemManager::CompareFlow( const HealingItemInfo *a, const HealingItemInfo *b )
{
	if ( a->flowDistance < b->flowDistance )
	{
		return -1;
	}
	else if ( a->flowDistance > b->flowDistance )
	{
		return 1;
	}
	
	return 0;
}


//--------------------------------------------------------------------------------------------------------
CUtlVector<CDirectorItemManager::HealingItemInfo> &CDirectorItemManager::CollectHealingItems( void )
{
	if ( m_hasCollectedHealingItems )
	{
		return m_healingItemVector;
	}

	HealingItemInfo info;

	MDLCACHE_CRITICAL_SECTION();

	int iCount = TheWeaponSpawns.Count();
	for ( int i=0; i<iCount; ++i )
	{
		CWeaponSpawn *pWeaponSpawn = TheWeaponSpawns.Element(i);
		if ( pWeaponSpawn && !pWeaponSpawn->IsMarkedForDeletion() )
		{
			CSWeaponID weaponID = pWeaponSpawn->GetWeaponID();
			CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID );
			if ( pInfo && pInfo->GetWeaponType() == WEAPONTYPE_HEALING )	// currently pills, first aid and adrenaline
			{
				TerrorNavArea *pNavArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( pWeaponSpawn->GetAbsOrigin() );
				if ( pNavArea )
				{
					info.entity = pWeaponSpawn;
					info.flowDistance = pNavArea->GetFlowDistance();

					m_healingItemVector.AddToTail( info );
				}
			}
		}
	}
	
	// sort the items by flow
	m_healingItemVector.Sort( CompareFlow );

	m_hasCollectedHealingItems = true;
	m_healingItemVectorIndex = 0;

	return m_healingItemVector;
}

//--------------------------------------------------------------------------------------------------------
class HealthAudit
{
public:
	HealthAudit( void )
	{
		m_kitsNeeded = 0;
		m_bDefibrillatorNeeded = false;
		m_bTeamHasADefibrillator = false;
	}
	
	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() )
		{
			// store if anyone already has a defibrillator
			if ( player->GetCSWeapon( WEAPON_DEFIBRILLATOR ) )
			{
				m_bTeamHasADefibrillator = true;
			}

			// If any player is on third strike, they may need a defib
			if ( player->IsOnThirdStrike() )
			{
				m_bDefibrillatorNeeded = true;
			}

			if ( player->GetHealth() < DirectorConvertPillsCriticalHealth.GetFloat() )
			{
				// player needs a kit
				if ( !player->GetTerrorWeapon( WEAPON_FIRST_AID_KIT ) )
				{
					// player doesn't have a kit - we need one more
					++m_kitsNeeded;
				}
			}
			else
			{
				// player is healthy
				if ( player->GetTerrorWeapon( WEAPON_FIRST_AID_KIT ) )
				{
					// player has an extra kit he could share
					--m_kitsNeeded;
				}
			}
		}
		
		return true;
	}

	int GetKitsNeeded( void ) const
	{
		return m_kitsNeeded;
	}

	bool IsDefibrillatorNeeded( void ) const
	{
		return ( m_bDefibrillatorNeeded && !m_bTeamHasADefibrillator );
	}

	int m_kitsNeeded;
	bool m_bDefibrillatorNeeded;
	bool m_bTeamHasADefibrillator;
};

//--------------------------------------------------------------------------------------------------------
/**
 * Convert pills to first aid kits as needed
 */
void CDirectorItemManager::DynamicConvertPillsToKits( void )
{
	CollectHealingItems();

	// check the health of the team and see how many kits are needed
	HealthAudit audit;
	ForEachSurvivor( audit );
	
	int kitsNeeded = audit.GetKitsNeeded();
	bool bDefibrillatorNeeded = audit.IsDefibrillatorNeeded();

	//
	// Even if no kits are needed, we still need to 
	// check visibility to upcoming pills so we don't
	// convert them once they have been seen.
	//	
	CTerrorPlayer *leader = GetTacticalServices()->GetHighestFlowSurvivor();
	if ( leader )
	{
		TerrorNavArea *leaderArea = static_cast< TerrorNavArea * >( leader->GetLastKnownArea() );
		if ( leaderArea )
		{	
			for( int i = m_healingItemVectorIndex; i < m_healingItemVector.Count(); ++i )
			{
				HealingItemInfo &info = m_healingItemVector[ i ];

				const float flowTolerance = 500.0f;
				const float lookaheadRange = 2000.0f;
				if ( info.flowDistance <= leaderArea->GetFlowDistance() - flowTolerance )
				{
					// we've passed these by
					++m_healingItemVectorIndex;
					continue;
				}
				else if ( info.flowDistance > leaderArea->GetFlowDistance() + lookaheadRange )
				{
					// too far ahead - stop checking
					return;
				}

				CWeaponSpawn *item = (CWeaponSpawn *)info.entity.Get();

				if ( item == NULL )
				{
					continue;
				}

				if ( item->GetWeaponID() == WEAPON_DEFIBRILLATOR )
				{
					// mark that we don't need to convert an upcoming item to defib, also, don't convert this defib to a first aid kit
					bDefibrillatorNeeded = false;
					continue;
				}
				
				if ( item->GetWeaponID() == WEAPON_FIRST_AID_KIT )
				{
					// there is a kit ahead of the team available for the taking
					--kitsNeeded;
					continue;
				}

				// the next item is an existing set of pills - check visibility
				const float maxRange = 1000.0f;
				if ( GetTacticalServices()->IsVisibleToTeam( item->WorldSpaceCenter(), TEAM_SURVIVOR, VMT_NO_MODIFIERS, maxRange, NULL, item ) )
				{
					// the survivors can see these pills - they can no longer be converted
					info.entity = NULL;
					
					DevMsg( "Pills visible to team at ( %3.2f, %3.2f, %3.2f )\n", 
						item->WorldSpaceCenter().x, 
						item->WorldSpaceCenter().y, 
						item->WorldSpaceCenter().z ); 

					continue;
				}

				if ( kitsNeeded > 0 )
				{
					// found pills that are not visible to team - convert to health kit
					CWeaponSpawn *kit = dynamic_cast< CWeaponSpawn * >( CreateEntityByName( "weapon_first_aid_kit_spawn" ) );
					if ( kit )
					{
						kit->SetAbsOrigin( item->GetAbsOrigin() );
						kit->SetAbsAngles( item->GetAbsAngles() );
						kit->AddSpawnFlags( SF_PHYSBOX_MOTIONDISABLED );
						kit->SetItemCount( 1 );
						DispatchSpawn( kit );
						
						UTIL_Remove( item );
						
						// update info
						info.entity = kit;
						
						--kitsNeeded;
						CL4D_GameStats.Event_ConvertedPills();
						
						DevMsg( "Converted Pain Pills to First Aid Kit at ( %3.2f, %3.2f, %3.2f )\n", 
									kit->GetAbsOrigin().x, 
									kit->GetAbsOrigin().y, 
									kit->GetAbsOrigin().z ); 
					}
				}
				else if ( bDefibrillatorNeeded )
				{
					// found pills that are not visible to team - convert to a defibrillator
					CWeaponSpawn *pWeaponSpawn = dynamic_cast< CWeaponSpawn * >( CreateEntityByName( "weapon_defibrillator_spawn" ) );
					if ( pWeaponSpawn )
					{
						pWeaponSpawn->SetAbsOrigin( item->GetAbsOrigin() );
						pWeaponSpawn->SetAbsAngles( item->GetAbsAngles() );
						pWeaponSpawn->AddSpawnFlags( SF_PHYSBOX_MOTIONDISABLED );
						pWeaponSpawn->SetItemCount( 1 );
						DispatchSpawn( pWeaponSpawn );

						UTIL_Remove( item );

						// update info
						info.entity = pWeaponSpawn;

						bDefibrillatorNeeded = false;

						CL4D_GameStats.Event_ConvertedHealthItemToDefibrillator();

						DevMsg( "Converted healing item to Defibrillator at ( %3.2f, %3.2f, %3.2f )\n", 
							pWeaponSpawn->GetAbsOrigin().x, 
							pWeaponSpawn->GetAbsOrigin().y, 
							pWeaponSpawn->GetAbsOrigin().z ); 
					}
				}
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------

void CDirectorItemManager::FixedConvertPillsToKits( float percentage )
{
	CUtlVector<CDirectorItemManager::HealingItemInfo> &healingItemVector = CollectHealingItems();

	if ( healingItemVector.Count() > 0 )
	{			
		// count how many pain pills we have in non-checkpoints
		int iPills = 0;
		for( int i = 0; i < healingItemVector.Count(); ++i )
		{
			CWeaponSpawn *item = (CWeaponSpawn *)healingItemVector[ i ].entity.Get();

			if ( !item || item->GetWeaponID() != WEAPON_PAIN_PILLS )
				continue;

			if ( TheTerrorNavMesh()->GetCheckpoint( item->GetAbsOrigin() ) )
				continue;

			iPills++;
		}

		// convert X% of the pills to kits
		int iToConvert = clamp( percentage * iPills, 0, iPills );

		// shuffle the healingItemVector
		int count = healingItemVector.Count();
		for( int i=count-1; i>=0; --i )
		{
			int r = RandomInt( i, count-1 );

			HealingItemInfo tmp = healingItemVector.Element( i );
			healingItemVector.Element( i ) = healingItemVector.Element( r );
			healingItemVector.Element( r ) = tmp;
		}

		// convert the first iToConvert pills we find into healthkits
		for ( int i=0;i<count && iToConvert>0;i++ )
		{
			CWeaponSpawn *pItemSpawn = (CWeaponSpawn *)healingItemVector.Element(i).entity.Get();
			if ( !pItemSpawn )
				continue;

			if ( pItemSpawn->GetWeaponID() != WEAPON_PAIN_PILLS )
				continue;

			if ( TheTerrorNavMesh()->GetCheckpoint( pItemSpawn->GetAbsOrigin() ) )
				continue;

			// convert to health kit
			CWeaponSpawn *pFirstAidSpawn = dynamic_cast< CWeaponSpawn * >( CreateEntityByName( "weapon_first_aid_kit_spawn" ) );
			if ( pFirstAidSpawn )
			{
				pFirstAidSpawn->SetAbsOrigin( pItemSpawn->GetAbsOrigin() );
				pFirstAidSpawn->SetAbsAngles( pItemSpawn->GetAbsAngles() );
				pFirstAidSpawn->AddSpawnFlags( SF_PHYSBOX_MOTIONDISABLED );
				pFirstAidSpawn->SetItemCount( 1 );
				DispatchSpawn( pFirstAidSpawn );

				UTIL_Remove( pItemSpawn );

				// update info
				healingItemVector[ i ].entity = pFirstAidSpawn;

				CL4D_GameStats.Event_ConvertedPills();

				DevMsg( "Vs mode converted Pain Pills to First Aid Kit at ( %3.2f, %3.2f, %3.2f )\n", 
					pFirstAidSpawn->GetAbsOrigin().x, 
					pFirstAidSpawn->GetAbsOrigin().y, 
					pFirstAidSpawn->GetAbsOrigin().z ); 

				iToConvert--;
			}
		}		
	}
}

//--------------------------------------------------------------------------------------------------------
/**
 * Collect all of the designer-placed entity locations
 */
template < typename T >
void CDirectorItemManager::CollectItemLocations( const char *itemName, EntityPopulationInfo< T > *popInfo, bool mustExistInFinale /* = false */, bool bShouldCluster /* = true */ )
{
	popInfo->itemName = itemName;
	popInfo->isPropPhysics = false;

	popInfo->bShouldCluster = bShouldCluster;

	popInfo->items.RemoveAll();

	CBaseEntity *item = gEntList.FindEntityByClassname( NULL, itemName );

	while ( item )
	{
		if ( !item->IsMarkedForDeletion() )
		{
			bool bAddToPopulation = true;

			// add all items to the population in scavenge and survival modes, so they can ultimately be deleted
			if ( !CTerrorGameRules::IsScavengeMode() && !CTerrorGameRules::IsSurvivalMode() )
			{
				// only include transient items in our population
				// NOTE: If we include non CWeaponSpawn items, this spawn flag may be invalid...
				if ( item->HasSpawnFlags( SF_ITEM_MUST_EXIST ) )
				{
					bAddToPopulation = false;
				}
				else
				{
					// do not mess with items in checkpoints
					TerrorNavArea *area = (TerrorNavArea *)TheTerrorNavMesh()->GetNearestNavArea( item->GetAbsOrigin(), false, 500.0f, true );
					if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT | TerrorNavArea::SPAWN_PLAYER_START ) )
					{
						bAddToPopulation = false;
					}
				}
			}

			if ( bAddToPopulation )
			{
				ItemLocationInfo info;
				info.pos = item->GetAbsOrigin();
				info.angle = item->GetAbsAngles();
				info.nextInCluster = NULL;

				// keep this entity - it will be removed if unwanted during the actual population pass
				info.entity = item;

				popInfo->items.AddToTail( info );
			}
		}

		item = gEntList.FindEntityByClassname( item, itemName );
	}

	CollateEncounters( popInfo, mustExistInFinale, director_item_cluster_range.GetFloat(), &m_finaleEncounters );


	if (director_debug_scavenge_items.GetBool())
	{
		Msg("Collected %d total %s items in %d encounters \n", popInfo->items.Count(), itemName, popInfo->encounters.Count() );
	}

}



//--------------------------------------------------------------------------------------------------------
template< typename T >
void CDirectorItemManager::CollectPropPhysicsLocations( const char *itemName, EntityPopulationInfo< T > *popInfo )
{
	popInfo->itemName = itemName;
	popInfo->isPropPhysics = true;
	popInfo->bShouldCluster = true;

	popInfo->items.RemoveAll();

	CBaseEntity *item = gEntList.FindEntityByClassname( NULL, "prop_physics" );
	while ( item )
	{
		if ( !item->IsMarkedForDeletion() )
		{
			const char *propName = item->GetModelName().ToCStr();

			if ( FStrEq( itemName, propName ) )
			{
				ItemLocationInfo info;
				info.pos = item->GetAbsOrigin();
				info.angle = item->GetAbsAngles();
				info.nextInCluster = NULL;

				// keep this entity - it will be removed if unwanted during the actual population pass
				info.entity = item;

				popInfo->items.AddToTail( info );
			}
		}

		item = gEntList.FindEntityByClassname( item, "prop_physics" );
	}

	CollateEncounters( popInfo, false, director_item_cluster_range.GetFloat(), &m_finaleEncounters );

	if (director_debug_scavenge_items.GetBool())
	{
		Msg("Collected %d total %s items in %d encounters \n", popInfo->items.Count(), itemName, popInfo->encounters.Count() );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Merge nearby clusters of item locations into a list of individual "encounters"
 */
template < typename T >
void CDirectorItemManager::CollateEncounters( EntityPopulationInfo< T > *popInfo, bool mustExistInFinale, float flClusterRange, CUtlVector< EntityLocationInfo< T > * > *finalePopInfo /* = NULL */ )
{
	// link clusters of like items
	popInfo->encounters.RemoveAll();

	int i, j;
	EntityLocationInfo< T > *head = NULL, *thisItem = NULL, *priorItem = NULL;
	for( i=0; i<popInfo->items.Count(); ++i )
	{
		head = &popInfo->items[ i ];

		if ( !popInfo->bShouldCluster )
		{
			// Don't cluster upgrades, upgrade packs or ammo, return them to population info.
			popInfo->encounters.AddToTail( head );
			continue;
		}

		if ( head->nextInCluster )
		{
			// this item has already been included in a cluster
			continue;
		}

		// unique item encounter

		// If we specify a finale population struct and we are in a finale nav, then all items will either go into that population
		// or be left out of item culling
		// weapons do not specify a finale population, and therefore always go into the passed popInfo.

		// is this encounter in the finale?
		TerrorNavArea *area = (TerrorNavArea *)TheTerrorNavMesh()->GetNearestNavArea( head->pos, false, 500.0f, true );
		if ( finalePopInfo && area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
		{
			// a finale encounter
			if ( !mustExistInFinale )
			{
				finalePopInfo->AddToTail( head );
			}
		}
		else
		{
			// a normal encounter
			popInfo->encounters.AddToTail( head );
		}

		priorItem = head;

		for( j=i+1; j<popInfo->items.Count(); ++j )
		{
			thisItem = &popInfo->items[ j ];

			if ( thisItem->nextInCluster )
			{
				// this item has already been included in a cluster
				continue;
			}

			if ( ( head->pos - thisItem->pos ).IsLengthLessThan( flClusterRange ) )
			{
				// close together - make them a cluster
				priorItem->nextInCluster = thisItem;
				thisItem->nextInCluster = head;

				priorItem = thisItem;
			}
		}
	}


}


//--------------------------------------------------------------------------------------------------------
void CDirectorItemManager::CollectAllItemLocations( void )
{
	m_finaleEncounters.RemoveAll();

	// true for all game modes except scavenge and survival
	const bool mustExistInFinale = !( CTerrorGameRules::IsScavengeMode() || CTerrorGameRules::IsSurvivalMode() );

	// These items can be added to m_finaleEncounters
	CollectItemLocations( "weapon_molotov_spawn", &m_molotovInfo );
	CollectItemLocations( "weapon_pipe_bomb_spawn", &m_pipeBombInfo );
	CollectItemLocations( "weapon_vomitjar_spawn", &m_vomitJarInfo );

	// These items cannot be added to m_finaleEncounters
	CollectItemLocations( "weapon_pain_pills_spawn", &m_painPillInfo, mustExistInFinale );
	CollectItemLocations( "weapon_pistol_spawn", &m_pistolInfo, mustExistInFinale );
	CollectItemLocations( "weapon_pistol_magnum_spawn", &m_magnumInfo, mustExistInFinale );
	CollectItemLocations( "weapon_melee_spawn", &m_meleeWeaponInfo, mustExistInFinale );
	CollectItemLocations( "weapon_adrenaline_spawn", &m_adrenalineInfo, mustExistInFinale );
	CollectItemLocations( "weapon_defibrillator_spawn", &m_defibrillatorInfo, mustExistInFinale );

	// don't cluster these types
	CollectItemLocations( "weapon_ammo_spawn", &m_ammoInfo, false, false );
	CollectItemLocations( "weapon_upgradepack_*", &m_upgradepackInfo, false, false );
	CollectItemLocations( "upgrade_*", &m_upgradeInfo, false, false );
	CollectItemLocations( "weapon_chainsaw_spawn", &m_chainsawInfo, false, false );
	CollectItemLocations( "weapon_grenade_launcher_spawn", &m_grenadeLauncherInfo, false, false );
	CollectItemLocations( "weapon_rifle_m60_spawn", &m_M60Info, false, false );

	CollectPropPhysicsLocations( "models/props_junk/gascan001a.mdl", &m_gasCanInfo );
	CollectPropPhysicsLocations( "models/props_equipment/oxygentank01.mdl", &m_oxygenTankInfo );
	CollectPropPhysicsLocations( "models/props_junk/propanecanister001a.mdl", &m_propaneTankInfo );
}


void CMD_SolveItemDensity( const CCommand &args )
{
	if ( args.ArgC() < 2 )
	{
		Msg("USAGE: director_solve_item_density <number of items desired in map>\n");
		return;
	}

	float flItemCount = V_atof(args[ 1 ]);

	// Now compute the map density that the level designer would have to set 
	// in order to allow this many of one type of item in this map. Use the same
	// method used to cull items.
	// compute total walkable area in this map
	float totalWalkableArea = 0.0f;
	FOR_EACH_VEC( TheNavAreas, nit )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ nit ];

		if ( area->GetFlowDistance() < 0.0f )
		{
			// not reachable by the Survivors
			continue;
		}

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
		{
			// finale areas have their own item population
			continue;
		}

		totalWalkableArea += area->GetSizeX() * area->GetSizeY();
	}

	// Convert from sq inches to sq 100 yards (density values are more sane to work with that way)
	totalWalkableArea /= (3600*3600);

	Msg("Map covers %6.4f square 100 yards\n", totalWalkableArea );
	Msg("Set your map density for this item to %4.3f\n", (flItemCount / totalWalkableArea) * 1.1f );// Add ten percent for fudge
}
ConCommand director_solve_item_density( "director_solve_item_density", CMD_SolveItemDensity, "Pass the number of items you'd want in this map and this spits out the map density value", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
// Distribute the items along the flow. The method used is this:
//
// Divide the total level flow dist by the number of items we're going to place and this gives us
// an average distance across which to distribute the items. This distance is then randomly reduced
// or increased to break up patterns. We then place one random item, and go about placing successive items
// by moving forward or backwards along the flow by the average distance and trying to populate the items
// that are near that location.
//--------------------------------------------------------------------------------------------------------

#define FAILS_UNTIL_ALLOW_FAR_PLACEMENT 10
#define FAILS_UNTIL_LOOSEN_STANDARDS 50
#define GIVE_UP_FAIL_FACTOR 100

template< typename T >
void CDirectorItemManager::PopulateItemsAlongFlow( CUtlVector< EntityLocationInfo< T > * > *encounters, int desiredCount )
{
	float flTotalFlowDist = TheTerrorNavMesh()->GetMaxNonCheckpointFlowDistance();

	int nItemsPlaced = 0;
	if( encounters->Count() == 0 )
	{
		// Nothing to give out!
		return;
	}
	else if( desiredCount > encounters->Count() )
	{
		desiredCount = encounters->Count();
	}

	if ( director_item_placement_method.GetInt() == 1 )
	{
		if ( director_item_placement_spew.GetBool() )
			Msg( "Starting requested placement of %d items\n", desiredCount );

		// Scan for the first potential location along the flow as well as the last
		float fFirstDist = 999999999.0f;
		float fLastDist = 0.0f;
		for ( int i = 0; i < encounters->Count(); i++ )
		{
			ItemLocationInfo *pPotentialItem = encounters->Element( i );
			TerrorNavArea *pPotentialItemArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( pPotentialItem->pos );
			if ( pPotentialItemArea )
			{
				float fDist = pPotentialItemArea->GetFlowDistance();
				if ( fDist > 0.0f )
				{
					if ( fDist < fFirstDist ) fFirstDist = fDist;
					if ( fDist > fLastDist ) fLastDist = fDist;
				}

			}
		}

		flTotalFlowDist = fLastDist - fFirstDist;
		if ( director_item_placement_spew.GetBool() )
			Msg( " first potential item at %2.2f, last at %2.2f, total dist is %2.2f, desired spacing is %2.2f.\n", fFirstDist, fLastDist, flTotalFlowDist, flTotalFlowDist / desiredCount );

		float fStartTime = Plat_FloatTime();

		// Start with nothing placed
		CUtlVector< ItemLocationInfo * > toBePlacedEncounters;
		toBePlacedEncounters = *encounters;
		encounters->RemoveAll();

		// Throw invalid nodes here so we don't keep trying to use them
		CUtlVector< ItemLocationInfo * > invalidEncounters;

		// Make sure the first item is valid
		while ( TheNavMesh->GetNearestNavArea( toBePlacedEncounters.Element( 0 )->pos ) == NULL || ((TerrorNavArea *)TheNavMesh->GetNearestNavArea( toBePlacedEncounters.Element( 0 )->pos ))->GetFlowDistance() < 0.0f )
		{
			invalidEncounters.AddToTail( toBePlacedEncounters.Element( 0 ) );
			toBePlacedEncounters.Remove( 0 );

			if ( toBePlacedEncounters.Count() == 0 )
				return;
		}
		
		// Place the first item in the (shuffled) to-be-placed list
		encounters->AddToTail( toBePlacedEncounters.Element( 0 ) );
		nItemsPlaced++;
		toBePlacedEncounters.Remove( 0 );

		// Initialize how much leeway we have in finding a location that's "evenly spaced" throughout the flow.
		// This will increase whenever we fail to find a valid location to place any objects
		float fDistanceSlopFactor = 0.5f;

		int nSuccessiveFails = 0;
		int nTotalAttempts = 0;
		while ( nItemsPlaced < desiredCount && ( toBePlacedEncounters.Count() > 0 ) )
		{
			nTotalAttempts++;

			// Determine our min/max distances from existing items (don't allow min dist to go negative)
			float fMinDist = ( flTotalFlowDist / desiredCount ) * RandomFloat( 1.0f - MIN(1.0f, fDistanceSlopFactor), 1.0f );
			float fMaxDist = ( flTotalFlowDist / desiredCount ) * RandomFloat( 1.0f, 1.0f + fDistanceSlopFactor );

			// Pick a random encounter to try to place
			int iCandidateItemIndex = RandomInt( 0, toBePlacedEncounters.Count() - 1 );
			ItemLocationInfo *pCandidateItem = toBePlacedEncounters.Element( iCandidateItemIndex );
			TerrorNavArea *pCandidateItemArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( pCandidateItem->pos );

			// Sequester if it's not valid
			if ( pCandidateItemArea == NULL || pCandidateItemArea->GetFlowDistance() < 0.0f )
			{
				invalidEncounters.AddToTail( pCandidateItem );
				toBePlacedEncounters.Remove( iCandidateItemIndex );
				continue;
			}

			float fCandidateItemDist = pCandidateItemArea->GetFlowDistance();

			// See if any existing items disqualify it.  A new item cannot be too close to any existing items,
			// but must also be sufficiently close to at least one existing node.
			bool bItemTooClose = false;
			bool bItemCloseEnoughToExisting = false;
			for ( int i = 0; i < encounters->Count(); i++ )
			{
				ItemLocationInfo *pExistingItem = encounters->Element( i );
				TerrorNavArea *pExistingItemArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( pExistingItem->pos );
				float fExistingItemDist = pExistingItemArea->GetFlowDistance();

				float fDist = fabs( fCandidateItemDist - fExistingItemDist );
				if ( fDist < fMinDist )
				{
					bItemTooClose = true;
					break;
				}

				if ( fDist < fMaxDist )
				{
					bItemCloseEnoughToExisting = true;
				}
			}

			if ( !bItemTooClose )
			{
				// Allow too-far locations if we've failed a few times in a row
				if ( bItemCloseEnoughToExisting || ( nSuccessiveFails > FAILS_UNTIL_ALLOW_FAR_PLACEMENT ) )   
				{
					encounters->AddToTail( pCandidateItem );
					toBePlacedEncounters.Remove( iCandidateItemIndex );
					nItemsPlaced++;
					nSuccessiveFails = 0;

					continue;
				}
			}

			// If we're here, the candidate has been deemed unfit
			nSuccessiveFails++;

			// Just like in life, if we've failed many times in a row, loosen our standards
			if ( nSuccessiveFails > FAILS_UNTIL_LOOSEN_STANDARDS )
			{
				nSuccessiveFails = 0;
				fDistanceSlopFactor += 0.1f;
			}

			// If we've just done too many attempts, fall back to random placement
			if ( nTotalAttempts > ( desiredCount * GIVE_UP_FAIL_FACTOR ) )
			{
				if ( director_item_placement_spew.GetBool() )
					Msg( " aborting after %d attempts. Had already placed %d items.\n", desiredCount * GIVE_UP_FAIL_FACTOR, encounters->Count() );

				while ( ( encounters->Count() < desiredCount ) && ( toBePlacedEncounters.Count() > 0 ) )
				{
					encounters->AddToTail( toBePlacedEncounters.Element( 0 ) );
					toBePlacedEncounters.Remove( 0 );
					nItemsPlaced++;
				}
			}
		}

		float fEndTime = Plat_FloatTime();

		// Do final report
		if ( director_item_placement_spew.GetBool() )
		{
			Msg( "Placement finished. Requested %d, placed %d of %d potential items.\n", desiredCount, encounters->Count(), encounters->Count() + invalidEncounters.Count() + toBePlacedEncounters.Count() );
			Msg( " %d items were on invalid NavMesh.\n", invalidEncounters.Count() );
			Msg( " %2.2f seconds spent on placement.\n", fEndTime - fStartTime );
		}

		// Delete any leftover items in the to-be-placed list
		for( int i = 0 ; i < toBePlacedEncounters.Count() ; i++ )
		{
			// walk circular list of items in this encounter
			ItemLocationInfo *first = toBePlacedEncounters.Element( i );
			ItemLocationInfo *item = first;
			do
			{
				if ( item->entity != NULL )
				{
					UTIL_Remove( item->entity );
					item->entity = NULL;
				}
				item = item->nextInCluster;
			}
			while( item != NULL && item != first );
		}	
	}
	else
	{
		float fStartTime = Plat_FloatTime();

		// Move all of the items into a temp vector
		CUtlVector< ItemLocationInfo * >tempEncounters;
		tempEncounters = *encounters;
		encounters->RemoveAll();

		// Now pop and place the first item from the tempEncounters list.
		// the list was shuffled before being passed to this function.
		encounters->AddToTail( tempEncounters.Element( 0 ) );
		nItemsPlaced++;
		tempEncounters.Remove( 0 );

	/* DISABLED FOR PLAYTEST
		float flDesiredDistOffFlow = 250.0f;
		float flMaxDistOffFlow = 2000.0f;
		float flDistOffFlowStep = 64.0f;
	*/
		int nActualIterations = 0;
		int nMaxIterations = Square( tempEncounters.Count() );

		while( nItemsPlaced < desiredCount )
		{
			// Keep going until everything is placed, we run out of potential items, or we have to give up.
			if( nActualIterations++ == nMaxIterations )
			{
	/* DISABLED FOR PLAYTEST
				// We have finished a complete term. Move farther from the flow and try again.
				if( flDesiredDistOffFlow < flMaxDistOffFlow )
				{
					flDesiredDistOffFlow += flDistOffFlowStep;
					nActualIterations = 0;
				}
				else
	*/
				{
					// We have given up. Just move items to the accepted list until we are done.
					for( int i = nItemsPlaced ; i < desiredCount ; i++ )
					{
						encounters->AddToTail( tempEncounters.Element( 0 ) );
						tempEncounters.Remove( 0 );
					}
					break;
				}
			}

			// Fudge the distances a bit for each iteration
			float flMinDistSqr = Square( (flTotalFlowDist/desiredCount) * RandomFloat( 0.5f, 1.0f ) );
			float flMaxDistSqr = Square( (flTotalFlowDist/desiredCount) * RandomFloat( 1.0f, 1.5f ) );

			for( int i = 0 ; i < tempEncounters.Count() ; i++ )
			{
				// Assume we're going to reject this item, unless proven wrong
				bool bAcceptItem = false;

				ItemLocationInfo *pCandidateItem = tempEncounters.Element( i );
				TerrorNavArea *pCandidateItemArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( pCandidateItem->pos );
				if( !pCandidateItemArea )
				{
					// This shouldn't happen, but be graceful if it does. Skip
					continue;
				}

				for( int j = 0 ; j < encounters->Count() ; j++ )
				{
					ItemLocationInfo *pPlacedItem = encounters->Element( j );

					// Get the flow distance between these two items.
					TerrorNavArea *pPlacedItemArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( pPlacedItem->pos );

					if( !pPlacedItemArea )
						continue;

					float flDistSqr = Square( pPlacedItemArea->GetFlowDistance() - pCandidateItemArea->GetFlowDistance() );

					if( flDistSqr >= flMinDistSqr && flDistSqr <= flMaxDistSqr )
					{
	/* DISABLED FOR PLAYTEST
						// This item qualifies for the distance check. Now make sure it's within our desired
						// distance of the flow.
						float flOffFlowFactor = pCandidateItemArea->ComputeOffFlowFactor();
						if( flOffFlowFactor <= flDesiredDistOffFlow && flOffFlowFactor > (flDesiredDistOffFlow - flDistOffFlowStep) )
	*/
						{
							// Accept this item and early out
							bAcceptItem = true;
							break;
						}
					}
				}

				if( !bAcceptItem )
				{
					continue;
				}

				// We can place the item, so move it to 'encounters' which contains
				// the list of items we wish to keep.
				encounters->AddToTail( tempEncounters.Element( i ) );
				tempEncounters.Remove( i );
				nItemsPlaced++;
				break;
			}
		}

		float fEndTime = Plat_FloatTime();

		// Do final report
		if ( director_item_placement_spew.GetBool() )
		{
			Msg( "Placement finished. Requested %d, placed %d of %d potential items.\n", desiredCount, encounters->Count(), encounters->Count() + tempEncounters.Count() );
			Msg( " %2.2f seconds spent on placement.\n", fEndTime - fStartTime );
		}

		// Delete the contents of the tempEncounters vector. None of these items are to be placed.
		for( int i = 0 ; i < tempEncounters.Count() ; i++ )
		{
			ItemLocationInfo *first = tempEncounters.Element( i );

			// walk circular list of items in this encounter
			ItemLocationInfo *item = first;
			do
			{
				if ( item->entity != NULL )
				{
					UTIL_Remove( item->entity );
					item->entity = NULL;
				}

				item = item->nextInCluster;
			}
			while( item != NULL && item != first );
		}	
	}

	if ( director_item_placement_spew.GetBool() && ( encounters->Count() > 1 ) ) 
	{
		float totalItemDist = 0.0f;
		float minItemDist = 99999999.9f;
		float maxItemDist = 0.0f;

		int iCurrentEncounter = 0;
		TerrorNavArea *pCurrentItemArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( encounters->Element( iCurrentEncounter )->pos );
		for ( int i=0; i < encounters->Count(); i++ )
		{
			TerrorNavArea *pItemArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( encounters->Element( i )->pos );
			if ( pItemArea->GetFlowDistance() < pCurrentItemArea->GetFlowDistance() )
			{
				iCurrentEncounter = i;
				pCurrentItemArea = pItemArea;
			}
		}

		Msg( "First encounter: %d, %2.2f\n", iCurrentEncounter, pCurrentItemArea->GetFlowDistance() );

		do 
		{
			float fCurMinDist = 9999999999.9f;
			int iCurNextEncounter = -1;
			TerrorNavArea *pCurNextItemArea = NULL;
			for ( int i=0; i < encounters->Count(); i++ )
			{
				if ( iCurrentEncounter == i) continue;

				TerrorNavArea *pItemArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( encounters->Element( i )->pos );
				float fFlowDistDelta = pItemArea->GetFlowDistance() - pCurrentItemArea->GetFlowDistance();
				if ( fFlowDistDelta > 0.0f && fFlowDistDelta < fCurMinDist )
				{
					fCurMinDist = fFlowDistDelta;
					iCurNextEncounter = i;
					pCurNextItemArea = pItemArea;
				}
			}

			if ( pCurNextItemArea  == NULL ) break;

			iCurrentEncounter = iCurNextEncounter;
			pCurrentItemArea = pCurNextItemArea;

			Msg( " next encounter: %d %2.2f\n", iCurrentEncounter, pCurrentItemArea->GetFlowDistance() );

			totalItemDist += fCurMinDist;
			if ( fCurMinDist < minItemDist ) minItemDist = fCurMinDist;
			if ( fCurMinDist > maxItemDist ) maxItemDist = fCurMinDist;

		} while ( true );

		Msg( "Avg dist: %2.2f, min: %2.2f, max: %2.2f\n", totalItemDist / ( encounters->Count() - 1 ), minItemDist, maxItemDist );
	}
}

//--------------------------------------------------------------------------------------------------------
/**
 * Shuffle the encounters, and populate the first 'desiredCount' of them.
 * Because all of the scavenge items were re-created when the map loaded/restarted,
 * all we need to do is delete the unwanted ones.
 * returns the number of items that were allowed to live.
 */
template< typename T >
int CDirectorItemManager::PopulateItems( CUtlVector< EntityLocationInfo< T > * > *encounters, int desiredCount, CDirectorItemManager::population_method_t populationMethod )
{
	if ( director_debug_scavenge_items.GetBool() && encounters->Count() )
	{
		ItemLocationInfo *first = encounters->Element( 0 );
		Msg( "Attempting to populate %s %d items out of a possible %d \n", 
			first->entity.Get() ? first->entity.Get()->GetClassname() : "UNKNOWN", desiredCount, encounters->Count() );
	}

	int i;
	int count = encounters->Count();

	if ( count == 0 )
		return 0;

	if ( DirectorMustCreateAllScavengeItems.GetBool() )
		return count;

	// In survival and scavenge mode, the level designers will populate a custom set of items
	if ( CTerrorGameRules::IsSurvivalMode() || CTerrorGameRules::IsScavengeMode() )
	{
		desiredCount = 0;
	}

	if ( desiredCount <= 0 )
	{
		desiredCount = 0;

		// delete all the items
		for( i=count-1; i>=0; --i )
		{
			ItemLocationInfo *first = encounters->Element( i );

			// walk circular list of items in this encounter
			ItemLocationInfo *item = first;
			do
			{
				if ( item->entity != NULL )
				{
					UTIL_Remove( item->entity );
					item->entity = NULL;
				}

				item = item->nextInCluster;
			}
			while( item != NULL && item != first );
		}

		return 0;
	}	

	// Shuffle the list for methods that desire it.
	switch( populationMethod )
	{
	case POPULATION_METHOD_RANDOM:
	case POPULATION_METHOD_DISTRIBUTE:
		{
			// Knuth-shuffle the entire set of item encounters
			for( i=0; i<count-1; ++i )
			{
				int r = RandomInt( i, count-1 );

				ItemLocationInfo *tmp = encounters->Element( i );
				encounters->Element( i ) = encounters->Element( r );
				encounters->Element( r ) = tmp;
			}
		}
		break;
	}

	switch( populationMethod )
	{
	case POPULATION_METHOD_DISTRIBUTE:
		{
			PopulateItemsAlongFlow( encounters, desiredCount );
		}
		break;

	case POPULATION_METHOD_RANDOM:
	default:
		{
			if ( count < desiredCount )
			{
				desiredCount = count;
			}

			// keep the first 'desiredCount' encounters, and delete the rest
			for( i=desiredCount; i<count; ++i )
			{
				ItemLocationInfo *first = encounters->Element( i );

				// walk circular list of items in this encounter
				ItemLocationInfo *item = first;
				do
				{
					if ( item->entity != NULL )
					{
						UTIL_Remove( item->entity );
						item->entity = NULL;
					}

					item = item->nextInCluster;
				}
				while( item != NULL && item != first );
			}
		}
		break;
	}

	int iItemsToSpawn = 0;

	// count how many of these encounters still contain a valid entity
	count = encounters->Count();
	for( i=0; i<count; ++i )
	{
		ItemLocationInfo *item = encounters->Element( i );
		if ( item && item->entity && !item->entity->IsMarkedForDeletion() )
		{
			iItemsToSpawn++;
		}
	}

	return iItemsToSpawn;
}

//--------------------------------------------------------------------------------------------------------
//
// Remove all the populated items
//
void CDirectorItemManager::RemoveAllItems()
{
	for ( int i = 0; i < NUM_RESTORABLE_ITEMS; i++ )
	{
		CBaseEntity *item = gEntList.FindEntityByClassname( NULL, RestorableItems[i] );
		while ( item )
		{
			CBaseEntity *nextItem = gEntList.FindEntityByClassname( item, RestorableItems[i] );
			UTIL_Remove( item );

			item = nextItem;
		}
	}
	for ( int i = 0; i < NUM_RESTORABLE_MODELS; i++ )
	{
		CBaseEntity *item = gEntList.FindEntityByClassname( NULL, "prop_physics" );
		while ( item )
		{
			CBaseEntity *nextItem = gEntList.FindEntityByClassname( item, "prop_physics" );

			if ( FStrEq( RestorableModels[i], item->GetModelName().ToCStr() ) )
				UTIL_Remove( item );

			item = nextItem;
		}
	}
 
	// Not in RestorableItems because it needs special code when inserting into the revisit code.
	// delete these separately
	CBaseEntity *item = gEntList.FindEntityByClassname( NULL, "weapon_melee_spawn" );
	while ( item )
	{
		CBaseEntity *nextItem = gEntList.FindEntityByClassname( item, "weapon_melee_spawn" );
		UTIL_Remove( item );

		item = nextItem;
	}

	gEntList.CleanupDeleteList();
}

void CDirectorItemManager::ReportAllItems()
{
	Msg( "\nREPORTING ALL SCAVENGE ITEMS\n" );
	for ( int i = 0; i < NUM_RESTORABLE_ITEMS; i++ )
	{
		CBaseEntity *item = gEntList.FindEntityByClassname( NULL, RestorableItems[i] );
		while ( item )
		{
			CBaseEntity *nextItem = gEntList.FindEntityByClassname( item,  RestorableItems[i]);
		
			if ( !item->IsMarkedForDeletion() )
			{
				Msg( "%s - %2.2f %2.2f %2.2f\n", RestorableItems[i], item->GetAbsOrigin().x, item->GetAbsOrigin().y, item->GetAbsOrigin().z );
			}

			item = nextItem;
		}
	}
	for ( int i = 0; i < NUM_RESTORABLE_MODELS; i++ )
	{
		CBaseEntity *item = gEntList.FindEntityByClassname( NULL, "prop_physics" );
		while ( item )
		{
			CBaseEntity *nextItem = gEntList.FindEntityByClassname( item, "prop_physics" );

			const char *propName = item->GetModelName().ToCStr();
			if ( FStrEq( propName, RestorableModels[i] ) )
			{
				if ( !item->IsMarkedForDeletion() )
				{
					Msg( "%s - %2.2f %2.2f %2.2f\n", RestorableModels[i], item->GetAbsOrigin().x, item->GetAbsOrigin().y, item->GetAbsOrigin().z );
				} 
			}

			item = nextItem;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
//
// Find the revisitation info for a particular map, if it exists
//
CDirectorItemManager::RevisitPopulationInfo *CDirectorItemManager::GetMapRevisitPopulationInfo( const char *pMapName )
{
	for ( int i = 0; i < m_mapRevisitInfo.Count(); i++ )
	{
		if ( Q_strnicmp(m_mapRevisitInfo[i].mapName, pMapName, 128) == 0 )
		{
			return &m_mapRevisitInfo[i];
		}
	}

	return NULL;
}

//--------------------------------------------------------------------------------------------------------
/**
 * Distribute scavenge items in the environment
 */
void CDirectorItemManager::PopulateWorldWithItems( void )
{
	// compute total walkable area in this map
	float totalWalkableArea = 0.0f;
	FOR_EACH_VEC( TheNavAreas, nit )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ nit ];

		if ( area->GetFlowDistance() < 0.0f )
		{
			// not reachable by the Survivors
			continue;
		}

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
		{
			// finale areas have their own item population
			continue;
		}

		totalWalkableArea += area->GetSizeX() * area->GetSizeY();
	}

	// Convert from sq inches to sq 100 yards (density values are more sane to work with that way)
	totalWalkableArea /= 3600*3600;

	if ( director_debug_scavenge_items.GetBool() )
	{
		DevMsg( "Total walkable area = %f sq 100 yards\n", totalWalkableArea );
	}

	CMapInfo *mapInfo = GetMapInfo();
	Assert( mapInfo );
	if ( !mapInfo )
		return;

	CDirectorItemManager::RevisitPopulationInfo *pRevisitInfo = NULL;

	KeyValues *pMapInfo = CTerrorGameRules::GetMissionCurrentMap();
	if ( pMapInfo )
	{
		const char *pszRevisitSource = NULL;
		
		if ( CTerrorGameRules::IsVersusMode() )
		{
			if ( TheDirector->InSecondHalfOfRound() )
			{
				pszRevisitSource = gpGlobals->mapname.ToCStr();
			}
		}
		else
		{
			pszRevisitSource = pMapInfo->GetString( "revisit_source", NULL );
		}

		if ( pszRevisitSource && GetMapRevisitPopulationInfo( pszRevisitSource ) )
		{
			pRevisitInfo = GetMapRevisitPopulationInfo( pszRevisitSource );
		}
	}
	
	if ( pRevisitInfo )
	{
		if ( director_debug_revisit.GetBool() )
		{
			DevMsg( "REVISIT: revisit source found, removing all items\n" );
		}

		RemoveAllItems();

		int nEquippableItems = 0;

		for ( int i = 0; i < pRevisitInfo->restoreItems.Count(); i++ )
		{
			ItemRestoreInfo *pItemRestoreInfo = &pRevisitInfo->restoreItems[i];

			for ( int j = 0; j < pItemRestoreInfo->instances.Count(); j++ )
			{
				ItemRestoreInfoInstance instance = pItemRestoreInfo->instances.Element( j );

				if ( pItemRestoreInfo->itemType == ITEM_RESTORE_INFO_MODEL )
				{
					if ( director_debug_revisit.GetBool() )
					{
						DevMsg( "REVISIT: restoring prop_physics ( %s )\n", pItemRestoreInfo->name );
					}

					CBaseEntity *pNewEnt = CreateEntityByName( "prop_physics" );
					if ( pNewEnt )
					{
						pNewEnt->SetModel( pItemRestoreInfo->name );
						pNewEnt->SetAbsOrigin( instance.pos );
						pNewEnt->SetAbsAngles( instance.angle );

						DispatchSpawn( pNewEnt );
					}						
				}
				else
				{
					CWeaponSpawn *pWeapon = dynamic_cast< CWeaponSpawn * >( CreateEntityByName( pItemRestoreInfo->name ) );
					Assert( pWeapon );
					if ( pWeapon )
					{
						if ( director_debug_revisit.GetBool() )
						{
							DevMsg( "REVISIT: restoring %s\n", pItemRestoreInfo->name );
						}

						pWeapon->SetAbsOrigin( instance.pos );
						pWeapon->SetAbsAngles( instance.angle );
						pWeapon->AddSpawnFlags( SF_PHYSBOX_MOTIONDISABLED );
						pWeapon->SetItemCount( instance.itemCount );
						
						if ( pItemRestoreInfo->itemType == ITEM_RESTORE_INFO_WEAPON )
						{
							pWeapon->SetWeaponID( instance.weaponID );

							if ( director_debug_revisit.GetBool() )
							{
								DevMsg( "REVISIT: ( weaponid = %d )\n", instance.weaponID );
							}

							// playtested with transitioned weapons being 5 stacks
							if ( CTerrorGameRules::IsGenericCooperativeMode() )
							{
								pWeapon->SetItemCount( 5 );
							}
						}
						else if ( pItemRestoreInfo->itemType == ITEM_RESTORE_INFO_MELEE )
						{
							CWeaponMeleeSpawn *pMeleeSpawn = dynamic_cast< CWeaponMeleeSpawn * >( pWeapon );
							if ( pMeleeSpawn )
							{
								if ( director_debug_revisit.GetBool() )
								{
									DevMsg( "REVISIT: ( melee info handle = %d )\n", instance.meleeWeaponInfo );
								}

								pMeleeSpawn->SetMeleeWeaponInfoHandle( instance.meleeWeaponInfo );
								pMeleeSpawn->AddSpawnFlags( instance.spawnFlags );			// could be done for all weapon spawns - restricting to melee weapons this close to shipping
							}
						}

						CSWeaponID weaponID = pWeapon->GetWeaponID();
						switch( weaponID )
						{
						case WEAPON_DEFIBRILLATOR:
						case WEAPON_PAIN_PILLS:
						case WEAPON_ADRENALINE:
						case WEAPON_MOLOTOV:
						case WEAPON_PIPE_BOMB:
						case WEAPON_VOMITJAR:
							nEquippableItems++;
							break;
						default:
							break;
						}

						DispatchSpawn( pWeapon );
					}					
				}
			}
		}

		m_healingItemVector.RemoveAll(); 
		m_hasCollectedHealingItems = true;
		m_healingItemVectorIndex = 0;

		CollectHealingItems();
		CollectAllItemLocations();
		CL4D_GameStats.TotalEquippableItemsSpawned( nEquippableItems );
	}
	else
	{
		int iEquippableItemsSpawned = 0;

		if ( totalWalkableArea <= 0 )
			totalWalkableArea = 1;

		// Special case handling for versus modes
		int iDefibCount = mapInfo->GetDefibrillatorDensity() * totalWalkableArea;
		if ( CTerrorGameRules::IsVersusMode() || CTerrorGameRules::IsScavengeMode() )
		{
			// only allow one defib max in versus modes
			iDefibCount = MIN( iDefibCount, 1 );
		}
		iEquippableItemsSpawned += PopulateItems( &m_defibrillatorInfo.encounters, iDefibCount, POPULATION_METHOD_DISTRIBUTE );

		iEquippableItemsSpawned += PopulateItems( &m_painPillInfo.encounters, mapInfo->GetPainPillDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );
		iEquippableItemsSpawned += PopulateItems( &m_molotovInfo.encounters, mapInfo->GetMolotovDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );
		iEquippableItemsSpawned += PopulateItems( &m_pipeBombInfo.encounters, mapInfo->GetPipeBombDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );
		iEquippableItemsSpawned += PopulateItems( &m_adrenalineInfo.encounters, mapInfo->GetAdrenalineDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );
		iEquippableItemsSpawned += PopulateItems( &m_vomitJarInfo.encounters, mapInfo->GetVomitJarDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );

		PopulateItems( &m_meleeWeaponInfo.encounters, mapInfo->GetMeleeWeaponDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );
		PopulateItems( &m_ammoInfo.encounters, mapInfo->GetAmmoDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );
		PopulateItems( &m_pistolInfo.encounters, mapInfo->GetPistolDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );		
		PopulateItems( &m_gasCanInfo.encounters, mapInfo->GetGasCanDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );
		PopulateItems( &m_propaneTankInfo.encounters, mapInfo->GetPropaneTankDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );
		PopulateItems( &m_oxygenTankInfo.encounters, mapInfo->GetOxygenTankDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );
		PopulateItems( &m_upgradepackInfo.encounters, mapInfo->GetUpgradePackDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );

		if ( mapInfo->ShouldCullConfigurableWeapons() )
		{
			PopulateItems( &m_configurableWeaponInfo.encounters, mapInfo->GetConfigurableWeaponDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );
		}

		if ( mapInfo->ShouldCullMagnums() )
		{
			PopulateItems( &m_magnumInfo.encounters, mapInfo->GetMagnumDensity() * totalWalkableArea, POPULATION_METHOD_DISTRIBUTE );
		}

		float flSuperWeapons = mapInfo->GetSuperWeaponDensity() * totalWalkableArea;
		int iSuperWeaponsToSpawn = (int)flSuperWeapons;

		if ( flSuperWeapons > 0 && flSuperWeapons < 1.0 )
		{
			// value is probability of 1
			if ( random->RandomFloat() < flSuperWeapons )
			{
				iSuperWeaponsToSpawn = 1;
			}
		}

		SuperWeaponCount_t superWeaponCounts[NUM_SUPERWEAPONS];

		superWeaponCounts[SUPERWEAPON_CHAINSAW].count = 0;
		superWeaponCounts[SUPERWEAPON_CHAINSAW].maxSpawns = m_chainsawInfo.encounters.Count();

		superWeaponCounts[SUPERWEAPON_GRENADE_LAUNCHER].count = 0;
		superWeaponCounts[SUPERWEAPON_GRENADE_LAUNCHER].maxSpawns = m_grenadeLauncherInfo.encounters.Count();

		superWeaponCounts[SUPERWEAPON_M60].count = 0;
		superWeaponCounts[SUPERWEAPON_M60].maxSpawns = m_M60Info.encounters.Count();

		int iNumSuperWeaponSpawns = 0;
		for( int i=0;i<NUM_SUPERWEAPONS;i++ ) 
		{
			iNumSuperWeaponSpawns += superWeaponCounts[i].maxSpawns;
		}

		// Don't try to distribute more weapons than there are spawns, the loop will not end
		iSuperWeaponsToSpawn = MIN( iSuperWeaponsToSpawn, iNumSuperWeaponSpawns );

		int iWeapon = random->RandomInt( 0, NUM_SUPERWEAPONS-1 );

		// Round robin distribute the super weapons, not exceeding the max spawns available to that weapon
		while ( iSuperWeaponsToSpawn > 0 )
		{
			if ( superWeaponCounts[iWeapon].count < superWeaponCounts[iWeapon].maxSpawns )
			{
				superWeaponCounts[iWeapon].count++;
				--iSuperWeaponsToSpawn;
			}

			iWeapon = ++iWeapon % NUM_SUPERWEAPONS;
		}

		PopulateItems( &m_chainsawInfo.encounters, superWeaponCounts[SUPERWEAPON_CHAINSAW].count, POPULATION_METHOD_RANDOM );
		PopulateItems( &m_grenadeLauncherInfo.encounters, superWeaponCounts[SUPERWEAPON_GRENADE_LAUNCHER].count, POPULATION_METHOD_RANDOM );
		PopulateItems( &m_M60Info.encounters, superWeaponCounts[SUPERWEAPON_M60].count, POPULATION_METHOD_RANDOM );		

		// Max 1 weapon upgrade per map
		int iWeaponUpgradeCount = ( director_per_map_weapon_upgrade_chance.GetFloat() > random->RandomFloat( 0.0f, 1.0f ) ) ? 1 : 0;
		PopulateItems( &m_upgradeInfo.encounters, iWeaponUpgradeCount );

		// create the finale item clusters
		iEquippableItemsSpawned += PopulateItems( &m_finaleEncounters, mapInfo->GetFinaleItemClusterCount() );

		// Don't want to walk a circular list, then walking a nested circular list to get the number of items
		CL4D_GameStats.TotalEquippableItemsSpawned(	iEquippableItemsSpawned );

		if ( CTerrorGameRules::IsScavengeMode() || CTerrorGameRules::IsSurvivalMode() )
		{
			// Rid the world of all weapon_spawn and first_aid spawn entities so level designers can create custom layouts for these game modes
			CBaseEntity *weapon = gEntList.FindEntityByClassname( NULL, "weapon_spawn" );
			while ( weapon )
			{
				UTIL_Remove( weapon );
				weapon = gEntList.FindEntityByClassname( weapon, "weapon_spawn" );
			}

			// Rid the world of all weapon_spawn entities so level designers can create custom layouts for these game modes
			CBaseEntity *kit = gEntList.FindEntityByClassname( NULL, "weapon_first_aid_kit_spawn" );
			while ( kit )
			{
				UTIL_Remove( kit );
				kit = gEntList.FindEntityByClassname( kit, "weapon_first_aid_kit_spawn" );
			}
		}

		if ( !CTerrorGameRules::HasPlayerControlledZombies() && TheDirector->GetChallengeMode()->AllowPillConversion() )
		{
			// Convert pills to healthkits at the start if we're in fixed conversion mode
			float percentage;
			DirectorHealthkitConversionMode_t mode = GetOuter()->GetHealthkitConversionMode( &percentage );
			if ( mode == DHCM_FIXED_CONVERSION )
			{
				FixedConvertPillsToKits( percentage );
				m_pillConversionTimer.Invalidate();
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
// Using the item manager's scavenge item cache, get the nav area for this item. (sjb:bots)
// Lets us speed up a bunch of repeated checks against stationary objects.
//--------------------------------------------------------------------------------------------------------
TerrorNavArea *CDirectorItemManager::GetNavAreaForScavengeItem( CBaseEntity *pItem )
{
	int index = m_scavengeCache.Find( pItem );

	// Find it in the cache. . .
	if( index != m_scavengeCache.InvalidIndex() )
	{
		scavenge_cache_entry_t &cachedItem = m_scavengeCache[ index ];
		cachedItem.timeLastHit = gpGlobals->curtime;
		return cachedItem.navArea;
	}

	// . . .or build the cache entry
	// Each time a new item is added to the cache, we first look for old or NULL items to expire. 
	CScavengeItemCache::IndexType_t i = m_scavengeCache.FirstInorder();

	while( i != m_scavengeCache.InvalidIndex() )
	{
		scavenge_cache_entry_t &pCacheEntry = m_scavengeCache[ i ];
		CScavengeItemCache::IndexType_t next = m_scavengeCache.NextInorder( i );

		if( gpGlobals->curtime - pCacheEntry.timeLastHit > 10.0f || m_scavengeCache.Key( i ).Get() == NULL )
		{
			m_scavengeCache.RemoveAt( i );
		}

		i = next;
	}

	scavenge_cache_entry_t newEntry;
	newEntry.timeLastHit = gpGlobals->curtime;

	// Pulled this piece of code directly from survivorscavenge.cpp. This is the method used to look up the 
	// nav area of a scavenge item when it was done on-the-fly each time. Including this comment:
	// must check LOS for those tucked away items that are closer to the rooftop mesh above them than the floor below them
	const float nearAreaRange = 500.0f;
	TerrorNavArea *pArea = (TerrorNavArea *)TheTerrorNavMesh()->GetNearestNavArea( pItem->WorldSpaceCenter(), false, nearAreaRange, true );
	newEntry.navArea = pArea;
	m_scavengeCache.Insert( pItem, newEntry );

	return pArea;
}

//-------------------------------------------------
// If the specified item is in the Scavenge Cache, 
// remove it. Returns true if item was located 
// and removed, false if not located.
//-------------------------------------------------
bool CDirectorItemManager::RemoveItemFromScavengeCache( CBaseEntity *pItem )
{
	EHANDLE hSearch( pItem );
	CScavengeItemCache::IndexType_t cachedItemIndex = m_scavengeCache.Find( hSearch );

	if( cachedItemIndex != m_scavengeCache.InvalidIndex() )
	{
		m_scavengeCache.RemoveAt( cachedItemIndex );
		return true;
	}

	return false;
}


//-------------------------------------------------
// Given a type of item, report an approximated 
// count of how many are around the local area.
//-------------------------------------------------
int CDirectorItemManager::GetCountOfProspectiveScavengeItem( CSWeaponID weaponID )
{
	int count = 0;

	// If no bot has hit the cache for this item in this much time, we no longer
	// consider it a prospective item. We've passed it up, or someone has taken it.
	CScavengeItemCache::IndexType_t i = m_scavengeCache.FirstInorder();
	while( i != m_scavengeCache.InvalidIndex() )
	{
		EHANDLE hItem = m_scavengeCache.Key( i );

		if( hItem != NULL )
		{
			CWeaponSpawn *pWeaponSpawn = dynamic_cast<CWeaponSpawn*>( hItem.Get() );

			if( pWeaponSpawn )
			{
				// Is it a weapon spawn? (most likely case)
				if( pWeaponSpawn->GetWeaponID() == weaponID )
				{
					count++;
				}
			}
			else
			{
				// Not a spawn. A loose weapon?
				CTerrorWeapon *pTerrorWeapon = ToTerrorWeapon( hItem );
				if( pTerrorWeapon && pTerrorWeapon->GetWeaponID() == weaponID )
				{
					count++;
				}
			}
		}

		i = m_scavengeCache.NextInorder( i );
	}

	return count;
}

/*
void CDirectorItemManager::SetWeaponAllowed_Bat( bool bAllowed )
{
	m_bWeaponAllowed_Bat = bAllowed;
}
*/

void CDirectorItemManager::SetWeaponAllowed_CSWeapon( bool bAllowed, CSWeaponAllowed weapon /*= CS_WEAPON_ALLOWED_NONE */ )
{
	m_bWeaponAllowed_CSWeapons = bAllowed;

	if ( m_bWeaponAllowed_CSWeapons )
	{
		m_CSWeaponAllowed = weapon;
	}
	else
	{
		m_CSWeaponAllowed = CS_WEAPON_ALLOWED_NONE;
	}
}

bool CDirectorItemManager::AreCSWeaponsAllowed( void )
{
	return Named::CDirectorItemManager_AreCSWeaponsAllowed.Invoke( [&]() -> bool
	{
	// Allow campaigns to not load cs weapons ever
	KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo();
	if ( pMissionInfo )
	{
		if ( pMissionInfo->GetBool( "no_cs_weapons", false ) )
		{
			return false;
		}
	}

	return m_bWeaponAllowed_CSWeapons && m_CSWeaponAllowed != CS_WEAPON_ALLOWED_NONE;
	}, this );
}

bool CDirectorItemManager::IsWeaponAllowedToExist( CSWeaponID weaponID )
{
	if ( engine->IsCreatingXboxReslist() )
		return true;

	switch( weaponID )
	{
	case WEAPON_SMG_MP5:
		return ( AreCSWeaponsAllowed() && m_CSWeaponAllowed == CS_WEAPON_ALLOWED_SMG_MP5 );
	case WEAPON_RIFLE_SG552:
		return ( AreCSWeaponsAllowed() && m_CSWeaponAllowed == CS_WEAPON_ALLOWED_RIFLE_SG552 );
	case WEAPON_SNIPER_SCOUT:
		return ( AreCSWeaponsAllowed() && m_CSWeaponAllowed == CS_WEAPON_ALLOWED_SNIPER_SCOUT );
	case WEAPON_SNIPER_AWP:
		return ( AreCSWeaponsAllowed() && m_CSWeaponAllowed == CS_WEAPON_ALLOWED_SNIPER_AWP );

		// These weapons are replaced by cs guns - ask if the cs gun is spawning
	case WEAPON_SMG:
		if ( IsX360() )
			return !IsWeaponAllowedToExist( WEAPON_SMG_MP5 );
		break;
	case WEAPON_HUNTING_RIFLE:
		if ( IsX360() )
			return !IsWeaponAllowedToExist( WEAPON_SNIPER_SCOUT ) && !IsWeaponAllowedToExist( WEAPON_SNIPER_AWP );
		break;
	case WEAPON_RIFLE:
		if ( IsX360() )
			return !IsWeaponAllowedToExist( WEAPON_RIFLE_SG552 );
		break;

	case WEAPON_COLA_BOTTLES:
		if ( IsX360() || engine->IsCreatingXboxReslist() )
		{
			KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo();
			if ( pMissionInfo )
			{
				return pMissionInfo->GetBool( "allow_cola", false );
			}
		}
		break;

	default:
		break;
	}

	return true;
}

bool CDirectorItemManager::IsMeleeWeaponAllowedToExist( const char *pszMeleeName )
{
	if ( engine->IsCreatingXboxReslist() )
		return true;

	/*
	if ( !m_bWeaponAllowed_Bat && !Q_strncmp( pszMeleeName, "baseball_bat", 12 ) )
	{
		return false;
	}
	*/	

	// Allow knife if we are german gun enabled and we actually selected to spawn one
	if ( !Q_strncmp( pszMeleeName, "knife", 5  ) && ( !AreCSWeaponsAllowed() || m_CSWeaponAllowed == CS_WEAPON_ALLOWED_NONE ) )
	{
		return false;
	}

	return true;
}

bool CDirectorItemManager::L4D1SurvivorCanGiveItem( CSWeaponID weapon )
{
	if ( weapon == WEAPON_CHAINSAW || weapon == WEAPON_RIFLE_M60 || weapon == WEAPON_GRENADE_LAUNCHER )
	{
		return m_bL4D1SurvivorCanGiveSuperWeapon;
	}

	if ( weapon == WEAPON_DEFIBRILLATOR )
	{
		return m_bL4D1SurvivorCanGiveDefib;
	}

	return true;
}

void CDirectorItemManager::L4D1SurvivorMarkWeaponAsGiven( CSWeaponID weapon )
{
	if ( weapon == WEAPON_CHAINSAW || weapon == WEAPON_RIFLE_M60 || weapon == WEAPON_GRENADE_LAUNCHER )
	{
		m_bL4D1SurvivorCanGiveSuperWeapon = false;
	}

	if ( weapon == WEAPON_DEFIBRILLATOR )
	{
		m_bL4D1SurvivorCanGiveDefib = false;
	}
}

/*
//-------------------------------------------
//Purpose: Creates the Gamestop bonus bats
//-------------------------------------------
void SpawnGamestopBonus( void )
{
	CWeaponMeleeSpawn *pMelee = (CWeaponMeleeSpawn *)CreateEntityByName( "weapon_melee_spawn" );	

	if ( pMelee )
	{
		pMelee->SetMeleeWeaponTypeString( AllocPooledString( "baseball_bat" ) );
		pMelee->SetModel( "models/weapons/melee/w_bat.mdl" );
		pMelee->AddSpawnFlags( SF_ITEM_START_CONSTRAINED );
		pMelee->Spawn();
		pMelee->SetItemCount( 5 );

		Vector vStartPosition = vec3_origin;

		GetPlayerSpawnPosition( INVALID_SURVIVOR_CHARACTER, &vStartPosition );

		if ( vStartPosition == vec3_origin )
			return;

		bool bUseClosestPoint = false;

		CBaseEntity *pSearchEntity = gEntList.FindEntityByClassnameNearest( "weapon_melee_spawn", vStartPosition, 600 );

		if ( !pSearchEntity )
		{
			pSearchEntity = gEntList.FindEntityByClassnameNearest( "weapon_ammo_spawn", vStartPosition, 600 );
			bUseClosestPoint = true;
		}

		if ( !pSearchEntity )
		{
			pSearchEntity = gEntList.FindEntityByClassnameNearest( "weapon_first_aid_kit_spawn", vStartPosition, 600 );
		}

		if ( pSearchEntity )
		{
			vStartPosition = pSearchEntity->WorldSpaceCenter();
		}

		Vector vClosest;

		if ( vStartPosition != vec3_origin )
		{
			if ( bUseClosestPoint == true )
			{
				TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( vStartPosition, GETNAVAREA_CHECK_GROUND | GETNAVAREA_CHECK_LOS );

				if ( area == NULL )
					return;

				NavAreaCollector collector;
				SearchSurroundingAreas( area, area->GetCenter(), collector, 1000 );

				collector.m_area.AddToHead( area );

				int i;
				for ( i = 0; i < collector.m_area.Count(); ++i )
				{
					TerrorNavArea *pNavArea = (TerrorNavArea*)collector.m_area[i];

					if( pNavArea == NULL )
						continue;

					if ( pNavArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) == false )
						continue;

					Vector vTempClosest;
					pNavArea->GetClosestPointOnArea( vStartPosition, &vTempClosest );

					trace_t trace;
					UTIL_TraceHull( vTempClosest + Vector( 0, 0, 1 ), vTempClosest + Vector( 0, 0, 1 ), -Vector( 8, 8, 0 ),  Vector( 8, 8, 72 ), MASK_SOLID, NULL, COLLISION_GROUP_NONE, &trace );

					if ( trace.fraction == 1 && trace.allsolid != 1 && (trace.startsolid != 1) && trace.m_pEnt == NULL )
					{
						vClosest = vTempClosest;
						break;
					}
				}

				if ( i == collector.m_area.Count() )
				{
					vClosest = vStartPosition;
				}
			}
			else
			{
				vClosest = vStartPosition;
			}

			vClosest = vClosest + Vector( 0, 0, 32 );
			QAngle angle = RandomAngle( -180, 180 );

			pMelee->Teleport( &vClosest, &angle, &vec3_origin );
		}
	}
}
*/


//--------------------------------------------------------------------------------------------------------
void CDirectorItemManager::WriteScavengeItemsToLog( FileHandle_t logFile,  const char *itemName, ItemPopulationInfo *popInfo, float32 density, float32 area )
{
	CUtlVector<ItemLocationInfo*> itemsSpawned;
	CUtlVector<ItemLocationInfo*> itemsRemoved;

	for( int i=0; i<popInfo->items.Count(); ++i )
	{
		ItemLocationInfo &item = popInfo->items[i];

		if ( item.entity == NULL )
		{
			if ( !itemsRemoved.HasElement(&item) )
				itemsRemoved.AddToTail(&item);
		}
		else
		{
			// item was spawned
			if ( !itemsSpawned.HasElement(&item) )
				itemsSpawned.AddToTail(&item);
		}
	}

	const int numSpawned = itemsSpawned.Count();
	const int numRemoved = itemsRemoved.Count();
	const int numTotal = numSpawned + numRemoved;
	const int numDesired = (int) (density * area);

	filesystem->FPrintf( logFile, "%-20s: %3d out of %3d, desired %3d based on density %3.3f\n", 
		itemName, numSpawned, numTotal, numDesired, density );
}

//--------------------------------------------------------------------------------------------------------
float CDirectorItemManager::CalculateScavengeWalkableArea() const
{
	// compute total walkable area in this map
	float totalWalkableArea = 0.0f;
	FOR_EACH_VEC( TheNavAreas, nit )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ nit ];

		if ( area->GetFlowDistance() < 0.0f )
		{
			// not reachable by the Survivors
			continue;
		}

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
		{
			// finale areas have their own item population
			continue;
		}

		totalWalkableArea += area->GetSizeX() * area->GetSizeY();
	}

	// Convert from sq inches to sq 100 yards (density values are more sane to work with that way)
	totalWalkableArea /= 3600*3600;

	return totalWalkableArea;
}

//--------------------------------------------------------------------------------------------------------
const char * CDirectorItemManager::GetScavengeItemDebugName( CBaseEntity * pEntity ) const
{
	if ( NULL == pEntity )
	{
		return "UNKNOWN";	
	}

	if ( FClassnameIs(pEntity,"prop_physics") )
	{
		const char * szModelName = STRING(pEntity->GetModelName());	
		if ( 0 == V_stricmp(szModelName, "models/props_junk/gascan001a.mdl") )
			return "GAS CAN";
		if ( 0 == V_stricmp(szModelName, "models/props_equipment/oxygentank01.mdl") )
			return "OXYGEN TANK";
		if ( 0 == V_stricmp(szModelName, "models/props_junk/propanecanister001a.mdl") )
			return "PROPANE CANISTER";
	}

	return pEntity->GetClassname();
}


//--------------------------------------------------------------------------------------------------------
int CDirectorItemManager::SortItemLocationInfoByFlowDistance( const ItemLocationInfo * pItem1, const ItemLocationInfo * pItem2 )
{
	float flDist1 = -1.0f;
	float flDist2 = -1.0f;

	TerrorNavArea *pArea1 = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( pItem1->entity->GetAbsOrigin() );
	TerrorNavArea *pArea2 = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( pItem2->entity->GetAbsOrigin() );

	if ( pArea1 == pArea2 )
		return 0;

	if ( pArea1 )
		flDist1 = pArea1->GetFlowDistance();

	if ( pArea2 )
		flDist2 = pArea2->GetFlowDistance();

	if ( flDist1 < flDist2 )
		return -1;

	if ( flDist1 > flDist2 )
		return 1;

	return 0;
}


//--------------------------------------------------------------------------------------------------------
void CDirectorItemManager::LogScavengeItems(const char * logFileName)
{
	ConVarRef ref_logsdir( "sv_logsdir" );

	FileHandle_t logFile = filesystem->Open( logFileName, "a", "LOGDIR" );

	if ( FILESYSTEM_INVALID_HANDLE == logFile )
	{
		Warning("Unable to log scavenge items to %s\n", logFileName);
		return;
	}

	tm today;
	VCRHook_LocalTime( &today );

	filesystem->FPrintf( logFile, "\n===============================================================================\n\n" );
	filesystem->FPrintf( logFile, "%02i/%02i/%04i - %02i:%02i:%02i\n",
		today.tm_mon+1, today.tm_mday, 1900 + today.tm_year,
		today.tm_hour, today.tm_min, today.tm_sec );
	filesystem->FPrintf( logFile, "Logging scavenge items for %s ver %d\n", STRING(gpGlobals->mapname), gpGlobals->mapversion );

	ConVarRef mp_gamemode( "mp_gamemode" );
	ConVarRef ZombieDifficulty( "z_difficulty" );

	filesystem->FPrintf( logFile, "Game Mode: %s\n", mp_gamemode.GetString() );
	filesystem->FPrintf( logFile, "Difficulty: %s\n", ZombieDifficulty.GetString() );
	if ( TerrorGameRules()->IsVersusMode() )
	{
		if ( TerrorGameRules()->InSecondHalfOfRound() )
			filesystem->FPrintf( logFile, "Game is in the second half of versus mode\n" );

		if ( TheDirector->AreTeamsFlipped() )
			filesystem->FPrintf( logFile, "Versus Teams are flipped\n" );
	}

	for ( int t = TEAM_SURVIVOR; t <= TEAM_ZOMBIE; t++ )
	{
		for( int i=1; i<=gpGlobals->maxClients; ++i )
		{
			CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

			if ( player == NULL )
				continue;

			if ( FNullEnt( player->edict() ) )
				continue;

			if ( !player->IsPlayer() )
				continue;

			if( !player->IsConnected() )
				continue;

			if ( player->IsBot() )
				continue;

			if ( player->GetTeamNumber() != t )
				continue;

			filesystem->FPrintf( logFile, "[%s] Player %-2d: %s\n",
				t == TEAM_SURVIVOR ? "SURVIVOR" : "ZOMBIE  ",
				i, 
				player->GetPlayerName() );
		}
	}

	const float scavengeArea = CalculateScavengeWalkableArea();

	filesystem->FPrintf( logFile, "\nTotal scavenge area = %f sq 100 yards\n", scavengeArea );

	const CMapInfo *mapInfo = GetMapInfo();

	filesystem->FPrintf( logFile, "\n" );


	WriteScavengeItemsToLog( logFile, "Pain Pills", &m_painPillInfo, mapInfo->GetPainPillDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Molotov", &m_molotovInfo, mapInfo->GetMolotovDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Ammo", &m_ammoInfo, mapInfo->GetAmmoDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Pipe Bombs", &m_pipeBombInfo, mapInfo->GetPipeBombDensity(), scavengeArea );

	WriteScavengeItemsToLog( logFile, "Pistols", &m_pistolInfo, mapInfo->GetPistolDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Magnums", &m_magnumInfo, mapInfo->GetMagnumDensity(), scavengeArea );

	WriteScavengeItemsToLog( logFile, "Gas Cans", &m_gasCanInfo, mapInfo->GetGasCanDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Propane Tanks", &m_propaneTankInfo, mapInfo->GetPropaneTankDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Oxygen Tanks", &m_oxygenTankInfo, mapInfo->GetOxygenTankDensity(), scavengeArea );

	WriteScavengeItemsToLog( logFile, "Melee Weapons", &m_meleeWeaponInfo, mapInfo->GetMeleeWeaponDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Adrenaline", &m_adrenalineInfo, mapInfo->GetAdrenalineDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Defibs", &m_defibrillatorInfo, mapInfo->GetDefibrillatorDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Vomit Jars", &m_vomitJarInfo, mapInfo->GetVomitJarDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Upgrades", &m_upgradeInfo, mapInfo->GetUpgradePackDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Upgrade Packs", &m_upgradepackInfo, mapInfo->GetUpgradePackDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Chainsaws", &m_chainsawInfo, mapInfo->GetSuperWeaponDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "Grenade Launchers", &m_grenadeLauncherInfo, mapInfo->GetSuperWeaponDensity(), scavengeArea );
	WriteScavengeItemsToLog( logFile, "M60s", &m_M60Info, mapInfo->GetSuperWeaponDensity(), scavengeArea );

	WriteScavengeItemsToLog( logFile, "Configurable Weapon", &m_configurableWeaponInfo, mapInfo->GetConfigurableWeaponDensity(), scavengeArea );


	/*
	filesystem->FPrintf( logFile, "\nHealing Item List: %d elements\n", m_healingItemVector.Count() );
	filesystem->FPrintf( logFile, "Current Index: %d \n", m_healingItemVectorIndex );

	for ( int i = 0; i < m_healingItemVector.Count(); i++ )
	{
		const HealingItemInfo &item_info = m_healingItemVector[ i ];

		filesystem->FPrintf( logFile, "[%-2d] %s %s %s %-6.3f, %-6u\n", 
			i, 
			item_info.isKit ? "is kit,   " : 
			"is pills, ", 
			item_info.wasKit ? "was kit,   " : 
			"was pills, ", 
			item_info.entity.Get() ? "valid, " : 
			"null,  ",
			item_info.flowDistance,
			item_info.navFlags
			);
	}
	*/


	CUtlVector< ItemLocationInfo > spawnedItemList;
	AddSpawnedItemsToList( &m_painPillInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_molotovInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_ammoInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_pipeBombInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_pistolInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_magnumInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_gasCanInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_propaneTankInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_oxygenTankInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_meleeWeaponInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_adrenalineInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_defibrillatorInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_vomitJarInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_upgradeInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_upgradepackInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_chainsawInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_grenadeLauncherInfo, spawnedItemList );
	AddSpawnedItemsToList( &m_M60Info, spawnedItemList );
	AddSpawnedItemsToList( &m_configurableWeaponInfo, spawnedItemList );


	spawnedItemList.Sort( &SortItemLocationInfoByFlowDistance );
	filesystem->FPrintf( logFile, "\nPrinting placement info for %d active scavenge items\n", spawnedItemList.Count() );
	for ( int i = 0; i < spawnedItemList.Count(); i++ )
	{
		const ItemLocationInfo &item = spawnedItemList[i];
		const TerrorNavArea *navArea = (TerrorNavArea*)TheNavMesh->GetNearestNavArea( item.entity->GetAbsOrigin() );
		//filesystem->FPrintf( logFile, "%-16s %-6.1f\n", GetScavengeItemDebugName(item.entity), navArea ? navArea->GetFlowDistance() : -1.0f );
		filesystem->FPrintf( logFile, "%-54s %-6.1f\n", STRING(item.entity->GetModelName()), navArea ? navArea->GetFlowDistance() : -1.0f );
	}


	filesystem->FPrintf( logFile, "\nPrinting Finale items:\n" );
	for ( int i = 0; i < m_finaleEncounters.Count(); i++ )
	{
		const ItemLocationInfo* item = m_finaleEncounters[i];
		if ( NULL == item->entity )
			continue;
		const TerrorNavArea *navArea = (TerrorNavArea*)TheNavMesh->GetNearestNavArea( item->entity->GetAbsOrigin() );
		filesystem->FPrintf( logFile, "%-16s %-6.1f\n", GetScavengeItemDebugName(item->entity), navArea ? navArea->GetFlowDistance() : -1.0f );
	}

	filesystem->FPrintf( logFile, "\nPrinting survivor items:\n" );
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( FNullEnt( player->edict() ) )
			continue;

		if ( player->GetTeamNumber() != TEAM_SURVIVOR )
			continue;

		filesystem->FPrintf( logFile, "[%d] %s: ",
			i, player->GetPlayerName() );

		for ( int w = 0; w < player->WeaponCount(); w++ )
		{
			if ( CBaseCombatWeapon * weapon = player->GetWeapon(w) )
			{
				if ( weapon->GetEntityName() != NULL_STRING )
					filesystem->FPrintf( logFile, "%s %s, ", weapon->GetClassname(), STRING(weapon->GetEntityName()) );
				else
					filesystem->FPrintf( logFile, "%s, ", weapon->GetClassname() );
			}
		}

		filesystem->FPrintf( logFile, "\n" );
	}


	// Get a list of ALL items
	CUtlVector< CBaseEntity* > itemList;
	for ( CBaseEntity * pEnt = gEntList.FirstEnt(); pEnt != NULL; pEnt = gEntList.NextEnt(pEnt) )
	{
		if ( CBaseCombatWeapon* pWeapon = dynamic_cast<CBaseCombatWeapon*>(pEnt) )
		{
			itemList.AddToTail(pWeapon);
		}
		else if ( CItem* pItem = dynamic_cast<CItem*>(pEnt) )
		{
			itemList.AddToTail(pItem);
		}	
	}

	filesystem->FPrintf( logFile, "\nPrinting ALL checkpoint items (including non-scavenge):\n" );
	for ( int c=0; c<TheTerrorNavMesh()->GetCheckpointCount(); ++c )
	{
		TheNavMesh->ClearSelectedSet();
		if ( const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint(c) )
		{
			if ( TerrorNavArea *areaCheck = checkpoint->GetLargestArea() )
			{
				filesystem->FPrintf( logFile, "Checkpoint %d %s \n", areaCheck->GetID(), areaCheck->HasSpawnAttributes(TerrorNavArea::SPAWN_PLAYER_START) || areaCheck->GetFlowDistance() < 1000.0f ? "start" : "finish" );

				FloodSelectCollector collector( areaCheck, TerrorNavArea::SPAWN_CHECKPOINT, TerrorNavArea::SPAWN_INVALID_ATTRIBUTE );
				SearchSurroundingAreas( areaCheck, areaCheck->GetCenter(), collector, -1, INCLUDE_BLOCKED_AREAS | INCLUDE_INCOMING_CONNECTIONS );
				TheNavMesh->AddToSelectedSet(areaCheck);
				for ( int a = 0; a < TheNavMesh->GetSelecteSetSize(); a++ )
				{
					TerrorNavArea * area = assert_cast<TerrorNavArea*>( TheNavMesh->GetSelectedSet()[a] );
					for ( int i = 0; i < itemList.Count();  )
					{
						CBaseEntity * item = itemList[i];

						if ( item && (!dynamic_cast<CBaseCombatWeapon*>(item) || !dynamic_cast<CBaseCombatWeapon*>(item)->GetOwner()) )
						{
							const float flDistSqr = 100 * 100;
							if ( area->Contains(item->GetAbsOrigin()) || area->GetDistanceSquaredToPoint(item->GetAbsOrigin()) < flDistSqr )
							{
								if ( item->GetEntityName() != NULL_STRING )
									filesystem->FPrintf( logFile, "%s %s (%f,%f,%f) \n", item->GetClassname(), STRING(item->GetEntityName()), item->GetAbsOrigin().x, item->GetAbsOrigin().y, item->GetAbsOrigin().z);
								else
									filesystem->FPrintf( logFile, "%s (%f,%f,%f)\n", item->GetClassname(), item->GetAbsOrigin().x, item->GetAbsOrigin().y, item->GetAbsOrigin().z );

								itemList.Remove(i);
								continue;
							}
						}

						i++;
					}
				}
			}
		}
	}


	filesystem->Close( logFile );
	logFile = FILESYSTEM_INVALID_HANDLE;

	Msg("Logged scavenge item info to %s\n", logFileName);
}

//--------------------------------------------------------------------------------------------------------
void CDirectorItemManager::AddSpawnedItemsToList( ItemPopulationInfo *popInfo, CUtlVector< ItemLocationInfo > &spawnedItemList )
{
	for( int i=0; i<popInfo->items.Count(); ++i )
	{
		const ItemLocationInfo &item = popInfo->items[i];

		if ( item.entity != NULL )
		{
			spawnedItemList.AddToTail( item );
		}
	}
}


CON_COMMAND_F( director_log_scavenge_items, "Writes out a log of the scavenge items on this map (for debugging)", FCVAR_DEVELOPMENTONLY )
{
	CTerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_GetCommandClient() );
	if ( !pPlayer )
		return;

	if ( 2 == args.ArgC() )
	{
		TheDirector->GetItemManager()->LogScavengeItems( args.ArgS() );
	}
	else
	{
		TheDirector->GetItemManager()->LogScavengeItems( "scavenge_items.log" );
	}
}
