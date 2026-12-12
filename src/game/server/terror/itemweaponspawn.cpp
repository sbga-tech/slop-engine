// ItemWeaponSpawn.cpp
// A usable entity that can spawn multiple copies of an item
// Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "namedpoints.h"
#include "itemweaponspawn.h"
#include "cs_player.h"
#include "terrorammodef.h"
#include "bot_util.h"
#include "terrorshared.h"
#include "changelevel.h"
#include "terrorplayer.h"
#include "weapons/terrorgun.h"
#include "director.h"
#include "cvisibilitymonitor.h"
#include "prophealthcabinet.h"
#include "terrorgamerules.h"
#include "weapons/meleeweaponinfo.h"
#include "weapons/terrormeleeweapon.h"
#include "bot/shared_util.h"
#include "terrorfunctorutils.h"
#include "weapons/carriedprop.h"
#include "director_itemmanager.h"
#include "director_challenge.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

class CWeaponMeleeSpawn;

#define WEAPON_VISIBILITY_RANGE 400.0f

//-----------------------------------------------------------------------------
CUtlVector< CWeaponSpawn * > TheWeaponSpawns;


// CAB: Fix for grenade launcher crashing DS's when playing mutation14 (M60). The mission file
// allows the grenade launcher to spawn, but the mutation nut file excludes it. Checking to see
// if model is precached should cover any other future issues.
bool SpawnOnlyIfPrecached( const CCSWeaponInfo* pInfo )
{
	if ( !pInfo )
		return false;

	const char *pszWeaponName = *pInfo->m_szAddonModel ?  pInfo->m_szAddonModel : pInfo->szWorldModel;
	return engine->IsModelPrecached( pszWeaponName );
}

bool SpawnOnlyIfPrecached( CSWeaponID requestedID )
{
	return SpawnOnlyIfPrecached( GetWeaponInfo( requestedID ) );
}

//-----------------------------------------------------------------------------
CWeaponSpawn::CWeaponSpawn( void )
{
	TheWeaponSpawns.AddToTail( this );
	m_weaponID = WEAPON_NONE;
	m_bConverted = false;
}


//-----------------------------------------------------------------------------
CWeaponSpawn::~CWeaponSpawn()
{
	TheWeaponSpawns.FindAndRemove( this );
}

//-----------------------------------------------------------------------------
void CWeaponSpawn::UpdateOnRemove( void )
{
	BaseClass::UpdateOnRemove();
}

//-----------------------------------------------------------------------------
void CWeaponSpawn::Spawn( void )
{
	if ( !HasSpawnFlags( SF_ITEM_PICKUP_INFINITE ) && ((!ShouldSpawnInPressDemoMode() && IsPressDemoMode()) || !TheDirector->GetChallengeMode()->AllowWeaponSpawn( GetWeaponID() )) )
	{
		// remove any prop_dynamics with the same model, they get used to set up always-on glows for ammo piles, ugh
		if ( GetWeaponID() == WEAPON_AMMO )
		{
			string_t model = GetModelName();
			static CGameString classname( "prop_dynamic" );
			CBaseEntity *pEnt = NULL;
			while ( ( pEnt = gEntList.FindEntityByClassnameFast( pEnt, classname ) ) != NULL )
			{
				string_t model2 = pEnt->GetModelName();
				if ( IDENT_STRINGS( model, model2 ) )
				{
					UTIL_Remove( pEnt );
				}
			}
		}

		UTIL_Remove( this );
		return;
	}

	if ( ModifyWeaponSpawns() )
		return;

	SetGlobalFadeScale( 0.0f );
	if ( IsPrecacheAllowed() )
	{
		Precache();
	}
	SetModel( GetWeaponModel() );
	SetViewOffset( WorldSpaceCenter() - GetAbsOrigin() );	// set the view offset to the center so visibility checks work better

	m_weaponID = GetWeaponID();	// semi-hack to transmit the weapon ID to the client (for target ID strings, etc)

	CCSWeaponInfo *pInfo = GetWeaponInfo( (CSWeaponID)m_weaponID.m_Value );
	if ( pInfo && ( pInfo->GetWeaponType() == WEAPONTYPE_HEALING || pInfo->GetWeaponType() == WEAPONTYPE_REVIVING || pInfo->GetWeaponType() == WEAPONTYPE_UPGRADEPACK ) )
	{
		m_itemCount = 1;
	}

	// Constrained has the opposite meaning of what we use it for here, so swap for BaseClass and swap back
	bool wasConstrained = HasSpawnFlags( SF_ITEM_START_CONSTRAINED );
	if ( wasConstrained )
	{
		RemoveSpawnFlags( SF_ITEM_START_CONSTRAINED );
	}
	else
	{
		AddSpawnFlags( SF_ITEM_START_CONSTRAINED );
	}
	BaseClass::Spawn();
	if ( wasConstrained )
	{
		AddSpawnFlags( SF_ITEM_START_CONSTRAINED );
	}
	else
	{
		RemoveSpawnFlags( SF_ITEM_START_CONSTRAINED );
	}

	if ( !HasSpawnFlags( SF_ITEM_START_CONSTRAINED ) )
	{
		// make motionless unless specified
		SetMoveType( MOVETYPE_NONE );
	}

	if ( m_itemCount <= 0 )
	{
		const CTerrorWeaponInfo *info = CTerrorWeaponInfo::GetWeaponInfo( (CSWeaponID)(m_weaponID.Get()) );
		if ( info && (info->iSlot == WEAPON_SLOT_PRIMARY || info->iSlot == WEAPON_SLOT_GRENADES) )
		{
			AddEffects( EF_NODRAW );
		}
		else
		{
			UTIL_Remove( this );
		}
	}

	if ( m_itemCount > 0 )
	{
		// Add this to the visibility monitor, using the player's dual-wielding filter as an evaluator.
		VisibilityMonitor_AddEntity( this, WEAPON_VISIBILITY_RANGE, &CWeaponSpawn::WeaponSpawnVisibilityMonitorCallback, &CTerrorPlayer::DualWieldingFilter );
	}

	m_initialItemCount = m_itemCount;
	m_takedamage = DAMAGE_NO;

	m_flFlowDistance = 0;

	AddEffects( EF_NOSHADOW );	

}

bool CWeaponSpawn::ModifyWeaponSpawns( void )
{
	if ( m_bConverted || GetWeaponID() == WEAPON_NONE )
		return false;

	// Don't muck with infinite spawn items
	if ( HasSpawnFlags( SF_ITEM_PICKUP_INFINITE ) )
		return false;

	CSWeaponID iWeaponID = GetWeaponID();
	const char *pSpawnName = NULL;

	if ( CTerrorGameRules::IsScavengeMode() )
	{
		// force upgrade tier1 weapons to tier2
		CSWeaponID iUpgradeWeaponID = GetTierUpgradeWeaponID();
		if ( iUpgradeWeaponID != WEAPON_NONE )
		{
			iWeaponID = iUpgradeWeaponID;
			pSpawnName = GetTierUpgradeWeaponSpawnerName();
		}
	}

	// Give challenge modes a chance to modify this weapon
	char szResult[MAX_CLASS_NAME_LEN];
	if ( TheDirector->GetChallengeMode()->ConvertWeaponSpawn( iWeaponID, szResult, sizeof( szResult ) ) )
	{
		pSpawnName = szResult;
	}

	if( pSpawnName != NULL )
	{
		CBaseEntity *pNewEntity = CreateEntityByName( pSpawnName );
		if( pNewEntity )
		{
			pNewEntity->SetAbsOrigin( GetAbsOrigin() );
			pNewEntity->SetAbsAngles( GetAbsAngles() );
			pNewEntity->SetName( GetEntityName() );

			pNewEntity->AddSpawnFlags( GetSpawnFlags() );
			pNewEntity->AddEffects( GetEffects() );

			CWeaponSpawn *pWeaponSpawn = dynamic_cast<CWeaponSpawn *>( pNewEntity );
			if( pWeaponSpawn != NULL )
			{
				// Bump zero item counts to one when converting (health items start at zero)
				int newCount = GetItemCount() ? GetItemCount() : 1;
				pWeaponSpawn->SetItemCount( newCount );
				pWeaponSpawn->SetConverted( true );
			}

			pNewEntity->Precache();
			DispatchSpawn( pNewEntity );

			UTIL_Remove( this );
			return true;
		}
	}

	return false;
}

//-----------------------------------------------------------------------------
int	CWeaponSpawn::ObjectCaps( void )
{
	if ( IsEffectActive( EF_NODRAW ) )
		return FCAP_WCEDIT_POSITION;

	return FCAP_ACROSS_TRANSITION | FCAP_IMPULSE_USE | FCAP_WCEDIT_POSITION | FCAP_USE_IN_RADIUS;
}


//-----------------------------------------------------------------------------
bool CWeaponSpawn::AbsorbWeapon( CWeaponCSBase *weapon )
{
	if ( !weapon )
		return false;

	bool bAcceptsAnyWeapon = ( HasSpawnFlags( SF_ITEM_ABSORB_ALL_WEAPONS ) && weapon->GetSlot() != WEAPON_SLOT_GRENADES );

	if ( !bAcceptsAnyWeapon && weapon->IsWeaponUpgraded() )
		return false;

	if ( weapon->GetSlot() == WEAPON_SLOT_GRENADES )
	{
		if ( m_initialItemCount == m_itemCount )
		{
			return false; // don't over-fill grenades (they're often placed in groups)
		}
	}

	if ( !m_itemCount )
	{
		// Add this to the visibility monitor, using the player's dual-wielding filter as an evaluator.
		VisibilityMonitor_AddEntity( this, WEAPON_VISIBILITY_RANGE, &CWeaponSpawn::WeaponSpawnVisibilityMonitorCallback, &CTerrorPlayer::DualWieldingFilter );
		RemoveEffects( EF_NODRAW );
	}

	++m_itemCount;

	TheDirector->GetItemManager()->RemoveItemFromScavengeCache( weapon );

	UTIL_Remove( weapon );

	return true;
}


//-----------------------------------------------------------------------------
void CWeaponSpawn::Precache( void )
{
	PrecacheTransitionedWeaponSpawnModels();
	const char *pszModel = GetWeaponModel();
	if ( *pszModel )
	{
		PrecacheModel( pszModel );
	}
	BaseClass::Precache();
}


//----------------------------------------------------------------------------
CBaseEntity::UseType CWeaponSpawn::GetUseType( CBaseEntity *pActivator )
{
	if ( !pActivator || !pActivator->IsPlayer() )
		return USE_DUPLICATE;

	CSWeaponID weaponID = (CSWeaponID)m_weaponID.Get();
	int maxAmmo = -1;
	CCSWeaponInfo *info = GetWeaponInfo( weaponID );
	if ( info && GetAmmoDef() )
	{
		maxAmmo = GetAmmoDef()->MaxCarry( info->iAmmoType, pActivator->MyCombatCharacterPointer() );
	}
	return GetUseTypeForWeapon( pActivator, weaponID, -1, maxAmmo, NULL, false );
}

UsePriorityType CWeaponSpawn::GetUsePriority( CBaseEntity *pActivator )
{
	if ( IsEffectActive( EF_NODRAW ) )
	{
		return USE_PRIORITY_LOW;
	}

	return USE_PRIORITY_NORMAL;
}


//-----------------------------------------------------------------------------
void CWeaponSpawn::Use( CBaseEntity *activator, CBaseEntity *caller, USE_TYPE useType, float value )
{
	MEM_ALLOC_CREDIT();
	CTerrorPlayer *player = ToTerrorPlayer( activator );

	if ( player )
	{
		CSWeaponID weaponID = GetWeaponID();

		CCSWeaponInfo *pWeaponInfo = GetWeaponInfo( weaponID );
		if ( !pWeaponInfo )
			return;

		if ( !player->CanUseWeapon( weaponID ) )
			return;

		bool giveWeapon = true;

		const char *weaponClassname = WeaponIDToClassname( GetWeaponID() );

		CTerrorWeapon *pWeapon = player->GetTerrorWeapon( weaponID );
		if ( pWeapon )
		{
			// Something evil going on here - relying on the fact that WeaponIDToClassname returns a different string than
			// the actual class name to detect something? Maybe dual pistols.
			int currentAmmo = player->GetAmmoCount( pWeaponInfo->iAmmoType );
			if ( !FStrEq( weaponClassname, pWeapon->GetClassname() ) )
			{
				currentAmmo = 0;
			}

			bool hasFullClip = pWeapon->m_iClip1 <= 0 || pWeapon->m_iClip1 < pWeapon->GetMaxClip1();

			// player already has this weapon
			CTerrorGun *gun = ToTerrorGun( pWeapon );
			if ( gun && gun->CanBeDualWielded() )
			{
				if ( !gun->IsDualWielding() )
				{
					if ( !gun->EquipSecondWeapon() )
						return;

					player->OnWeaponPickedUp( gun );
					giveWeapon = false;
				}
				else
				{
					if ( currentAmmo >= GetAmmoDef()->MaxCarry(pWeaponInfo->iAmmoType, player) )
					{
						// we're dual-wielding, and full up.  nothing to do.
						return;
					}

					player->GiveAmmo( GetAmmoDef()->MaxCarry(pWeaponInfo->iAmmoType, player), pWeaponInfo->iAmmoType );
					return;
				}
			}
			else if ( gun )
			{
				// rifle etc.
				if ( FStrEq( weaponClassname, pWeapon->GetClassname() ) )
				{
					// If we're full up, don't bother.
					if ( currentAmmo >= GetAmmoDef()->MaxCarry(pWeaponInfo->iAmmoType, player) && !hasFullClip )
					{
						return;
					}
				}
			}
			else if ( !ShouldAllowDuplicatePickup( pWeapon ) )
			{
				// not allowed to pick up the same weapon / object
				return;
			}	
		}

		if ( giveWeapon )
		{
			CBaseEntity *pEnt;
			if ( ( pEnt = GiveItem( player, weaponClassname ) ) == NULL )
				return;		



			// Bots reach through cabinets to use pills/kits directly.  Tell the cabinet to open in that case.
			if ( player->IsBot() )
			{
				if ( pWeaponInfo->GetWeaponType() == WEAPONTYPE_HEALING || pWeaponInfo->GetWeaponType() == WEAPONTYPE_REVIVING )
				{
					Vector mins, maxs;
					CollisionProp()->WorldSpaceAABB( &mins, &maxs );
					CBaseEntity *cabinet = gEntList.FindEntityByClassnameWithin( NULL, "prop_health_cabinet", mins, maxs );
					if ( cabinet )
					{
						cabinet->Use( player, player, USE_TOGGLE, 0.0f );
					}
				}
			}
		}

		// For the game instructor, indicate that this spawner dispensed an item.
		IGameEvent * event = gameeventmanager->CreateEvent( "spawner_give_item" );
		if ( event )
		{
			const char *weaponName = weaponClassname;
			event->SetInt( "userid", player->GetUserID() );
			event->SetString( "item", weaponName );
			event->SetInt( "spawner", entindex() );
			gameeventmanager->FireEvent( event );
		}

		player->GiveAmmo( GetAmmoDef()->MaxCarry(pWeaponInfo->iAmmoType, player), pWeaponInfo->iAmmoType );

		if ( m_itemCount )
		{
			const CTerrorWeaponInfo *info = CTerrorWeaponInfo::GetWeaponInfo( (CSWeaponID)(m_weaponID.Get()) );

			if ( ShouldPickupDecrementCount( info ) )
			{
				--m_itemCount;
			}

			if ( m_itemCount == 0 )
			{
				if ( info && (info->iSlot == WEAPON_SLOT_PRIMARY || info->iSlot == WEAPON_SLOT_GRENADES) )
				{
					AddEffects( EF_NODRAW );
				}
				else
				{
					UTIL_Remove( this );
				}

				TheDirector->GetItemManager()->RemoveItemFromScavengeCache( this );
				VisibilityMonitor_RemoveEntity( this );
			}
		}
	}
}

bool CWeaponSpawn::ShouldPickupDecrementCount( const CTerrorWeaponInfo *pInfo ) const
{
	// historically we did not exhaust weapon piles in versus, my guess is so that we didn't have to 
	// manage the counts across team flips in left 4 dead 1. This can go away if we're sure that all 
	// the weapon spawns have sensible counts
	if ( CTerrorGameRules::IsVersusMode() && pInfo && pInfo->iSlot == WEAPON_SLOT_PRIMARY )
	{
		return false;
	}

	if ( HasSpawnFlags( SF_ITEM_PICKUP_INFINITE ) )
		return false;

	return true;
}

bool CWeaponSpawn::ShouldAllowDuplicatePickup( CTerrorWeapon *pPlayersWeapon )
{
	CSWeaponID weaponID = GetWeaponID();


	CCSWeaponInfo *pWeaponInfo = GetWeaponInfo( weaponID );
	if ( !pWeaponInfo )
		return false;

	// Always allowed to swap for a new chainsaw
	if ( weaponID == WEAPON_CHAINSAW )
		return true;

	if ( pWeaponInfo->GetWeaponType() == WEAPONTYPE_CARRIED_PROP )
		return true;

	const char *weaponClassname = WeaponIDToClassname( GetWeaponID() );

	return !FStrEq( weaponClassname, pPlayersWeapon->GetClassname() );
}

CBaseEntity *CWeaponSpawn::GiveItem( CTerrorPlayer *pPlayer, const char *weaponClassname )
{
	return Named::CWeaponSpawn_GiveItem.Invoke( [&]() -> CBaseEntity *
	{
	return pPlayer->GiveNamedItem( weaponClassname );
	}, this, pPlayer, weaponClassname );
}

const char *CWeaponSpawn::GetWeaponModel( void ) const
{
	CSWeaponID weaponID = GetWeaponID();
	if ( weaponID == WEAPON_NONE )
		return "";

	CTerrorWeaponInfo *pInfo = CTerrorWeaponInfo::GetWeaponInfo( weaponID );
	if ( pInfo )
	{
		return pInfo->GetWorldModel();
	}
	
	return "";
}

const char *CWeaponSpawn::GetResponseRulesWeaponName( void ) const
{
	// get pInfo, get the response rules name
	CSWeaponID weaponID = GetWeaponID();
	if ( weaponID == WEAPON_NONE )
		return "";

	CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID );
	if ( pInfo )
	{
		return pInfo->GetResponseRulesName();
	}

	return "";
}

bool CWeaponSpawn::WeaponSpawnVisibilityMonitorCallback( CBaseEntity *pVisibleEntity, CBasePlayer *pViewingPlayer )
{
	MEM_ALLOC_CREDIT();
	CWeaponSpawn *pSpawn = dynamic_cast< CWeaponSpawn * >( pVisibleEntity );

	IGameEvent * event = gameeventmanager->CreateEvent( "weapon_spawn_visible" );
	if ( event && pSpawn )
	{
		event->SetInt( "userid", pViewingPlayer->GetUserID() );
		event->SetInt( "subject", pVisibleEntity->entindex() );

		event->SetString( "weaponname", pSpawn->GetSpawnedWeaponName() );
		event->SetString( "subtype", pSpawn->GetSpawnedWeaponName_Subtype() );

		gameeventmanager->FireEvent( event );
	}

	return false; // don't generate the generic event.
}

const char *CWeaponSpawn::GetSpawnedWeaponName( void ) const
{
	// get pInfo, get the response rules name
	CSWeaponID weaponID = GetWeaponID();
	if ( weaponID == WEAPON_NONE )
		return "";
	
	return WeaponIDToAlias( weaponID );
}

const char *CWeaponSpawn::GetSpawnedWeaponName_Subtype( void ) const
{
	return "";
}




//-----------------------------------------------------------------------------
BEGIN_DATADESC( CWeaponSpawn )

	DEFINE_FIELD( m_weaponID, FIELD_INTEGER ),

	DEFINE_KEYFIELD( m_itemCount, FIELD_INTEGER, "count" ),

END_DATADESC()

//-----------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST(CWeaponSpawn, DT_WeaponSpawn)
	//--------------------------------------------------------------------------------------------------------
	// TERROR: datatable reduction
	SendPropExclude( "DT_BaseAnimating", "m_flPoseParameter" ),
	SendPropExclude( "DT_BaseAnimating", "m_flPlaybackRate" ),	
	SendPropExclude( "DT_BaseAnimating", "m_nSequence" ),
	SendPropExclude( "DT_BaseAnimating", "m_nNewSequenceParity" ),
	SendPropExclude( "DT_BaseAnimating", "m_nResetEventsParity" ),
	SendPropExclude( "DT_BaseAnimating", "m_nMuzzleFlashParity" ),
	//SendPropExclude( "DT_BaseEntity", "m_angRotation" ),
	SendPropExclude( "DT_BaseAnimatingOverlay", "overlay_vars" ),
	SendPropExclude( "DT_BaseFlex", "m_flexWeight" ),
	SendPropExclude( "DT_BaseFlex", "m_blinktoggle" ),

	SendPropExclude( "DT_ServerAnimationData" , "m_flCycle" ),	
	SendPropExclude( "DT_AnimTimeMustBeFirst" , "m_flAnimTime" ),
	//--------------------------------------------------------------------------------------------------------

	SendPropInt	( SENDINFO(m_weaponID), 8, 0 ),
END_SEND_TABLE()

//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------

void CWeaponSpawnConfigurable::Spawn( void )
{
	// Initial spawn, this will be WEAPON_NONE. on transition, we'll be set up with our correct weapon id.
	if ( m_weaponID == WEAPON_NONE )
	{
		CalculateSpawnCriteria();

		if ( !m_bSpawnWithoutDirector )
			TheDirector->GetItemManager()->RegisterWeaponSpawn( this );
	}

	// If they wish to avoid the proximity and type checks, just spawn now without gathering that criteria
	if ( m_bSpawnWithoutDirector )
	{
		MakeWeaponSelection( NULL );
	}

	BaseClass::Spawn();
}

void CWeaponSpawnConfigurable::CalculateSpawnCriteria( void )
{
	m_requestedWeaponID = WEAPON_NONE;
	m_requestedTier = WEAPON_TIER_UNDEFINED;
	m_requestedType = WEAPONTYPE_UNKNOWN;
	m_iRequestedSlot = -1;

	// pick our weapon
	const char *pszSelection = STRING( m_iszWeaponToSpawn );

	if ( !pszSelection || !Q_strlen(pszSelection) )
	{
		UTIL_Remove( this );
		return;
	}

	if ( !Q_strncmp( pszSelection, "any_", 4 ) )
	{
		// "any_pistol"
		// "any_primary"
		// "any_smg"
		// "any_rifle"
		// "any_sniper_rifle"

		// split to get the type - "pistol", "primary" or weapon type
		const char *pszType = pszSelection + 4;

		if ( !Q_strcmp( pszType, "pistol" ) )
		{
			m_iRequestedSlot = WEAPON_SLOT_SECONDARY;
			m_requestedType = WEAPONTYPE_PISTOL;
		}
		else if ( !Q_strcmp( pszType, "primary" ) )
		{
			m_iRequestedSlot = WEAPON_SLOT_PRIMARY;
		}
		else
		{
			// try to match pszType to a CSWeaponType enum
			m_requestedType = s_weaponTypeInfo->GetTokenI( pszType );
		}
	}
	else if ( !Q_strncmp( pszSelection, "tier", 4 ) )
	{
		// "tier1_any"
		// "tier2_any"		
		// "tier1_shotgun"
		// "tier2_shotgun"

		char szWeaponType[32];
		int tempTier = 0;
		if ( 2 == sscanf( pszSelection, "tier%d_%s", &tempTier, szWeaponType ) )
		{
			if ( tempTier >= 0 && tempTier <= 2 )
			{
				m_requestedTier = (TerrorWeaponTier)tempTier;
			}

			m_requestedType = s_weaponTypeInfo->GetTokenI( szWeaponType );
		}
	}
	else
	{
		// "any"
		// "weapon_*"

		// does it match a weapon name directly?
		for ( int i = 1; i < WEAPON_MAX; i++ )
		{
			const char *pszWeaponName = WeaponIDToClassname( (CSWeaponID)i );
			if ( pszWeaponName && !Q_strcmp( pszWeaponName, pszSelection ) )
			{
				m_requestedWeaponID = (CSWeaponID)i;
			}
		}
	}

	// calculate selection order priority
	WeaponSpawnPriority spawnPriority = WEAPON_SPAWN_ORDER_LOW_PRIORITY;

	if ( m_requestedWeaponID != WEAPON_NONE )
	{
		spawnPriority = WEAPON_SPAWN_ORDER_SPECIFIC_WEAPON;
	}
	else if ( m_requestedTier != WEAPON_TIER_UNDEFINED && m_requestedType != WEAPONTYPE_UNKNOWN )
	{
		spawnPriority = WEAPON_SPAWN_ORDER_SPECIFIC_TIER_AND_TYPE;
	}
	else if ( m_requestedTier != WEAPON_TIER_UNDEFINED )
	{
		spawnPriority = WEAPON_SPAWN_ORDER_SPECIFIC_TIER;
	}
	else if ( m_requestedType != WEAPONTYPE_UNKNOWN )
	{
		spawnPriority = WEAPON_SPAWN_ORDER_SPECIFIC_TYPE;
	}

	SetSpawnPriority( spawnPriority );
}

bool CWeaponSpawnConfigurable::IsWeaponAllowedToSpawn( CCSWeaponInfo *pInfo )
{
	if ( !pInfo )
		return false;

	if ( pInfo->GetWeaponType() == WEAPONTYPE_MELEE )	// in the primary slot, but not eligible
		return false;

	// CAB: Fix for grenade launcher crashing DS's when playing mutation14 (M60). Now we check to
	// see if the model has been precached and only allow spawning if it has been 
	return SpawnOnlyIfPrecached( pInfo );
}

TerrorWeaponTier CWeaponSpawnConfigurable::GetWeaponTier( void )
{
	if ( m_weaponID == WEAPON_NONE )
	{
		return WEAPON_TIER_UNDEFINED;
	}

	CCSWeaponInfo *pInfo = GetWeaponInfo( GetWeaponID() );
	if ( !pInfo )
	{
		return WEAPON_TIER_UNDEFINED;
	}

	return pInfo->GetWeaponTier();
}

void CWeaponSpawnConfigurable::MakeWeaponSelection( WeaponLocationInfo *pLocation )
{
	CSWeaponID chosenWeaponID = WEAPON_NONE;

	if ( m_requestedWeaponID != WEAPON_NONE )
	{
		if ( !SpawnOnlyIfPrecached( m_requestedWeaponID ) )
			return;

		chosenWeaponID = m_requestedWeaponID;
	}
	else
	{
		// Gather some criteria from other weapon spawns in our weapon location

		// banned weapon ids
		// required tier

		TerrorWeaponTier locationTier = WEAPON_TIER_UNDEFINED;
		CUtlVector< CSWeaponID > bannedWeaponIDs;	

		if ( pLocation )
		{
			// walk circular list of items in this encounter
			WeaponLocationInfo *first = pLocation;
			WeaponLocationInfo *item = first;
			do
			{
				CWeaponSpawnConfigurable *pSpawner = item->entity;

				if ( pSpawner != NULL )
				{
					CSWeaponID weaponID = pSpawner->GetWeaponID();

					// Converted weapon spawns (via mutations) don't affect location or grouping info
					if ( weaponID != WEAPON_NONE && !pSpawner->m_bConverted )
					{
						TerrorWeaponTier tier = pSpawner->GetWeaponTier();
						if ( locationTier == WEAPON_TIER_UNDEFINED && tier != WEAPON_TIER_UNDEFINED )
						{
							locationTier = tier;
						}

						if ( bannedWeaponIDs.Find( weaponID ) == bannedWeaponIDs.InvalidIndex() )
						{
							bannedWeaponIDs.AddToTail( weaponID );
						}
					}				
				}

				item = item->nextInCluster;
			}
			while( item != NULL && item != first );
		}		

		// populate the list of potential weapons that we could spawn
		CUtlVector< int > eligibleWeapons;

		for ( int i = 1; i < WEAPON_MAX; i++ )
		{
			CSWeaponID weaponID = (CSWeaponID)i;

			// global restrictions like cs guns, promo weapons
			if ( !TheDirector->GetItemManager()->IsWeaponAllowedToExist( weaponID ) )
				continue;

			if ( !TheDirector->GetChallengeMode()->AllowWeaponSpawn( weaponID ) )
				continue;

			CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID );
			if ( pInfo )
			{
				// we only spawn pistols and primary weapons
				if ( pInfo->iSlot != WEAPON_SLOT_PRIMARY && pInfo->iSlot != WEAPON_SLOT_SECONDARY )
					continue;

				// no super weapons at all
				if ( weaponID == WEAPON_GRENADE_LAUNCHER || weaponID == WEAPON_CHAINSAW || weaponID == WEAPON_RIFLE_M60 )
					continue;

				// ignore zombie weapons
				if ( pInfo->m_iTeam != TEAM_SURVIVOR )
					continue;

				// if we care about the slot, it must match
				if ( m_iRequestedSlot != -1 && pInfo->iSlot != m_iRequestedSlot )
					continue;			

				// if we care about tier, it must match
				if ( m_requestedTier != WEAPON_TIER_UNDEFINED && m_requestedTier != pInfo->GetWeaponTier() )
					continue;

				// other weapons in this location have already picked a tier, we must abide by it
				if ( locationTier != WEAPON_TIER_UNDEFINED && pInfo->GetWeaponTier() != locationTier )
					continue;

				// if we care about type, it must match
				if ( m_requestedType != WEAPONTYPE_UNKNOWN && m_requestedType != pInfo->GetWeaponType() )
					continue;

				if ( !IsWeaponAllowedToSpawn( pInfo ) )
					continue;

				if ( bannedWeaponIDs.Find( (CSWeaponID)i ) != bannedWeaponIDs.InvalidIndex() )
					continue;

				eligibleWeapons.AddToTail( i );			
			}
		}

		int iCount = eligibleWeapons.Count();

		if ( iCount > 0 )
		{
			chosenWeaponID = (CSWeaponID)eligibleWeapons.Element( RandomInt( 0, iCount-1 ) );
		}
	}

	// Give challenge modes a chance to modify this weapon
	char szResult[MAX_CLASS_NAME_LEN];
	if ( TheDirector->GetChallengeMode()->ConvertWeaponSpawn( chosenWeaponID, szResult, sizeof( szResult ) ) )
	{
		chosenWeaponID = SpawnNameToWeaponID( szResult );
		if ( chosenWeaponID == WEAPON_NONE )
		{
			chosenWeaponID = (CSWeaponID)ClassnameToWeaponID( szResult );
		}
		SetConverted( true );
	}

	SetWeaponID( chosenWeaponID );

	if ( m_weaponID == WEAPON_NONE )
	{
		UTIL_Remove( this );
	}
	else
	{
		// Set our model, count etc
		SetModel( GetWeaponModel() );
		SetViewOffset( WorldSpaceCenter() - GetAbsOrigin() );	// set the view offset to the center so visibility checks work better

		// Add this to the visibility monitor, using the player's dual-wielding filter as an evaluator.
		VisibilityMonitor_AddEntity( this, WEAPON_VISIBILITY_RANGE, &CWeaponSpawn::WeaponSpawnVisibilityMonitorCallback, &CTerrorPlayer::DualWieldingFilter );

		CreateItemVPhysicsObject();
	}	
}

/*
void CWeaponSpawnConfigurable::SetWeaponID( CSWeaponID weaponID )
{
	m_weaponID = weaponID;

	if ( m_weaponID != WEAPON_NONE )
	{
		// Set our model, count etc
		SetModel( GetWeaponModel() );
		SetViewOffset( WorldSpaceCenter() - GetAbsOrigin() );	// set the view offset to the center so visibility checks work better

		// Add this to the visibility monitor, using the player's dual-wielding filter as an evaluator.
		VisibilityMonitor_AddEntity( this, WEAPON_VISIBILITY_RANGE, &CWeaponSpawn::WeaponSpawnVisibilityMonitorCallback, &CTerrorPlayer::DualWieldingFilter );

		CreateItemVPhysicsObject();
	}
}*/

void CWeaponSpawnConfigurable::SetWeaponID( CSWeaponID weaponID )
{
	BaseClass::SetWeaponID( weaponID );

	if ( m_weaponID == WEAPON_GRENADE_LAUNCHER || m_weaponID == WEAPON_RIFLE_M60 )
	{
		m_itemCount = 1;
	}
}


CSWeaponID CWeaponSpawnConfigurable::GetWeaponID( void ) const
{
	return (CSWeaponID)( m_weaponID.m_Value );
}

bool CWeaponSpawnConfigurable::ShouldPickupDecrementCount( const CTerrorWeaponInfo *pInfo ) const
{
	// work around for an old rule that weapon spawns never decrement in versus - we always want to decrement super weapon spawns
	if ( m_weaponID == WEAPON_GRENADE_LAUNCHER || m_weaponID == WEAPON_RIFLE_M60 )
		return true;

	return BaseClass::ShouldPickupDecrementCount( pInfo );
}

BEGIN_DATADESC( CWeaponSpawnConfigurable )

	DEFINE_KEYFIELD( m_iszWeaponToSpawn, FIELD_STRING, "weapon_selection" ),
	DEFINE_KEYFIELD( m_bSpawnWithoutDirector, FIELD_BOOLEAN, "spawn_without_director" ),

END_DATADESC()

LINK_ENTITY_TO_CLASS( weapon_spawn, CWeaponSpawnConfigurable );

//-----------------------------------------------------------------------------
#define WEAPON_TOSTRING(x) #x
#define DECLARE_WEAPON_SPAWN( classname, weaponID )	DECLARE_WEAPON_SPAWN_BASE( classname, weaponID, classname, WEAPON_NONE, true )
#define DECLARE_WEAPON_SPAWN_NO_PRESS_DEMO( classname, weaponID )	DECLARE_WEAPON_SPAWN_BASE( classname, weaponID, classname, WEAPON_NONE, false )
#define DECLARE_WEAPON_SPAWN_UPGRADEABLE( classname, weaponID, upgradeClassname, upgradeWeaponID ) DECLARE_WEAPON_SPAWN_BASE( classname, weaponID, upgradeClassname, upgradeWeaponID, true )

#define DECLARE_WEAPON_SPAWN_BASE( classname, weaponID, upgradeClassname, upgradeWeaponID, spawnInPressDemo ) \
class CWeapon##classname##Spawn : public CWeaponSpawn\
{\
public:\
	DECLARE_CLASS( CWeapon##classname##Spawn, CWeaponSpawn );\
	virtual CSWeaponID GetWeaponID( void ) const { return weaponID; }\
	virtual CSWeaponID GetTierUpgradeWeaponID( void ) const { return upgradeWeaponID; }\
	virtual const char *GetTierUpgradeWeaponSpawnerName( void ) const { return WEAPON_TOSTRING( weapon_##upgradeClassname##_spawn ); }\
	virtual bool ShouldSpawnInPressDemoMode( void ) const { return spawnInPressDemo; }\
};\
\
LINK_ENTITY_TO_CLASS( weapon_##classname##_spawn, CWeapon##classname##Spawn );


//-----------------------------------------------------------------------------
// Terror Guns
DECLARE_WEAPON_SPAWN( pistol,			WEAPON_PISTOL );
DECLARE_WEAPON_SPAWN( autoshotgun,		WEAPON_AUTOSHOTGUN );
DECLARE_WEAPON_SPAWN( rifle,			WEAPON_RIFLE );
DECLARE_WEAPON_SPAWN( hunting_rifle,	WEAPON_HUNTING_RIFLE );
DECLARE_WEAPON_SPAWN( rifle_desert,		WEAPON_RIFLE_DESERT );
DECLARE_WEAPON_SPAWN( rifle_ak47,		WEAPON_RIFLE_AK47 );
DECLARE_WEAPON_SPAWN( sniper_military,	WEAPON_SNIPER_MILITARY );
DECLARE_WEAPON_SPAWN( shotgun_spas,		WEAPON_SHOTGUN_SPAS );
DECLARE_WEAPON_SPAWN( pistol_magnum,	WEAPON_PISTOL_MAGNUM );

DECLARE_WEAPON_SPAWN_UPGRADEABLE( smg,				WEAPON_SMG,				rifle,			WEAPON_RIFLE );
DECLARE_WEAPON_SPAWN_UPGRADEABLE( pumpshotgun,		WEAPON_PUMPSHOTGUN,		autoshotgun,	WEAPON_AUTOSHOTGUN );
DECLARE_WEAPON_SPAWN_UPGRADEABLE( smg_silenced,		WEAPON_SMG_SILENCED,	rifle_desert,	WEAPON_RIFLE_DESERT );
DECLARE_WEAPON_SPAWN_UPGRADEABLE( shotgun_chrome,	WEAPON_SHOTGUN_CHROME,	shotgun_spas,	WEAPON_SHOTGUN_SPAS );

//-----------------------------------------------------------------------------
// Grenades
DECLARE_WEAPON_SPAWN( pipe_bomb, WEAPON_PIPE_BOMB );
DECLARE_WEAPON_SPAWN( molotov, WEAPON_MOLOTOV );
DECLARE_WEAPON_SPAWN( vomitjar, WEAPON_VOMITJAR );

//-----------------------------------------------------------------------------
// HEGrenade -> Pipe Bomb
class CWeaponHEGrenadeSpawn : public CWeaponSpawn
{
public:
	DECLARE_CLASS( CWeaponHEGrenadeSpawn, CWeaponSpawn );
	virtual const char * GetWeaponModel( void ) const { return "models/w_models/weapons/w_eq_pipebomb.mdl"; }
	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_PIPE_BOMB; }
};

LINK_ENTITY_TO_CLASS( weapon_hegrenade_spawn, CWeaponHEGrenadeSpawn );

//-----------------------------------------------------------------------------
// Specials
DECLARE_WEAPON_SPAWN( first_aid_kit, WEAPON_FIRST_AID_KIT );
DECLARE_WEAPON_SPAWN( pain_pills, WEAPON_PAIN_PILLS );

//DECLARE_WEAPON_SPAWN_NO_PRESS_DEMO( ammo_pack, WEAPON_AMMO_PACK );
DECLARE_WEAPON_SPAWN( adrenaline, WEAPON_ADRENALINE );
DECLARE_WEAPON_SPAWN( defibrillator, WEAPON_DEFIBRILLATOR );
DECLARE_WEAPON_SPAWN( gascan, WEAPON_GASCAN );
DECLARE_WEAPON_SPAWN( upgradepack_incendiary, WEAPON_UPGRADEPACK_INCENDIARY );
DECLARE_WEAPON_SPAWN( upgradepack_explosive, WEAPON_UPGRADEPACK_EXPLOSIVE );

BEGIN_DATADESC( CWeaponMeleeSpawn )
DEFINE_KEYFIELD( m_iszMeleeWeapon, FIELD_STRING, "melee_weapon" ),
END_DATADESC()

CWeaponMeleeSpawn::CWeaponMeleeSpawn()
{
	m_hMeleeWeaponInfo = g_MeleeWeaponInfoStore.GetInvalidHandle();
}

void CWeaponMeleeSpawn::Spawn( void )
{
	// How do we pass an item count to this weapon spawner if it was spawned with a multispawner?
	if ( m_itemCount == 0 )
	{
		m_itemCount = 1;
	}

	if ( m_hMeleeWeaponInfo == g_MeleeWeaponInfoStore.GetInvalidHandle() )
	{
		MakeWeaponSelection();
	}

	BaseClass::Spawn();
}

const char *CWeaponMeleeSpawn::GetWeaponString( void )
{
	return STRING(m_iszMeleeWeapon);
}

void CWeaponMeleeSpawn::SetMeleeWeaponTypeString( string_t iszMeleeWeapon )
{
	m_iszMeleeWeapon = iszMeleeWeapon;
	MakeWeaponSelection();
}

// From our settings, decide which melee weapon we represent
void CWeaponMeleeSpawn::MakeWeaponSelection( void )
{
	m_hMeleeWeaponInfo = g_MeleeWeaponInfoStore.GetInvalidHandle();
	const char *pszMeleeWeaponType = GetWeaponString();

	if ( !Q_stricmp( pszMeleeWeaponType, "any" ) )
	{
		// randomly pick any melee weapon
		m_hMeleeWeaponInfo = g_MeleeWeaponInfoStore.GetRandomMeleeWeapon();
	}
	else
	{
		// This can be a comma delimited string of potential choices
		CUtlStringList vecWeapons;
		char szToken[256];
		const char *pStr = nexttoken(szToken, pszMeleeWeaponType, ',');
		while ( szToken[0] != 0 )
		{
			if ( g_MeleeWeaponInfoStore.GetInfoHandle( szToken ) != g_MeleeWeaponInfoStore.GetInvalidHandle() )
			{
				vecWeapons.AddToTail( CloneString(szToken) );
			}
			else
			{
				Warning( "weapon_melee_spawn specifying an invalid melee weapon ( for this campaign? ) : %s\n", szToken );
			}

			pStr = nexttoken(szToken, pStr, ',');
		}

		if ( vecWeapons.Count() <= 0 )
		{
			Warning( "weapon_melee_spawn failed to spawn a melee weapon - using string '%s'\n", pszMeleeWeaponType );
			UTIL_Remove( this );
			return;
		}

		// if we found any, randomly choose between them
		int iSelection = RandomInt( 0, vecWeapons.Count()-1 );
		m_hMeleeWeaponInfo = g_MeleeWeaponInfoStore.GetInfoHandle( vecWeapons.Element(iSelection) );
	}

	if ( m_hMeleeWeaponInfo == g_MeleeWeaponInfoStore.GetInvalidHandle() )
	{
		Assert( 0 );
		Warning( "weapon_melee_spawn trying to spawn an invalid melee weapon type - using string '%s'\n", pszMeleeWeaponType );
		UTIL_Remove( this );
	}
}

const char *CWeaponMeleeSpawn::GetWeaponModel( void ) const
{
	CMeleeWeaponInfo *pInfo = g_MeleeWeaponInfoStore.GetMeleeWeaponInfo( m_hMeleeWeaponInfo );
	if ( pInfo )
	{
		return pInfo->m_szWorldModel;
	}

	return "models/props_junk/gascan001a.mdl";
}

CBaseEntity *CWeaponMeleeSpawn::GiveItem( CTerrorPlayer *pPlayer, const char *pszWeaponClassname )
{
	if ( pPlayer->CanUseWeapon( WEAPON_MELEE ) )
	{
		CMeleeWeaponInfo *pInfo = g_MeleeWeaponInfoStore.GetMeleeWeaponInfo( m_hMeleeWeaponInfo );
		if ( pInfo )
		{
			return pPlayer->GiveNamedItem( pInfo->GetWeaponName() );
		}
	}
	return NULL;
}

const char *CWeaponMeleeSpawn::GetResponseRulesWeaponName( void ) const
{
	CMeleeWeaponInfo *pInfo = g_MeleeWeaponInfoStore.GetMeleeWeaponInfo( m_hMeleeWeaponInfo );
	if ( pInfo )
	{
		return pInfo->GetWeaponName();
	}

	return "";
}

const char *CWeaponMeleeSpawn::GetSpawnedWeaponName_Subtype( void ) const
{
	return GetResponseRulesWeaponName();
}

bool CWeaponMeleeSpawn::ShouldAllowDuplicatePickup( CTerrorWeapon *pPlayersWeapon )
{
	// If we get here, current weapon is a melee weapon, and pPlayersWeapon is a melee weapon
	// only allow duplicate pickup if they are of different types.

	CTerrorMeleeWeapon *pPlayersMeleeWeapon = ToTerrorMeleeWeapon( pPlayersWeapon );
	if ( !pPlayersMeleeWeapon )
		return false;

	return !FStrEq( pPlayersMeleeWeapon->GetResponseRulesWeaponName(), GetResponseRulesWeaponName() );
}

LINK_ENTITY_TO_CLASS( weapon_melee_spawn, CWeaponMeleeSpawn );

//-----------------------------------------------------------------------------
// Chainsaw
class CWeaponChainsawSpawn : public CWeaponSpawn
{
public:
	DECLARE_CLASS( CWeaponChainsawSpawn, CWeaponSpawn );
	DECLARE_DATADESC();

	virtual void Spawn( void );

	virtual bool ShouldSpawnInPressDemoMode( void ) const { return true; }

	virtual const char *GetWeaponModel( void ) const;
	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_CHAINSAW; }
	virtual CBaseEntity *GiveItem( CTerrorPlayer *pPlayer, const char *pszWeaponName );

	// IResponseRulesWeaponSource
	virtual const char *GetResponseRulesWeaponName( void ) const;
};

BEGIN_DATADESC( CWeaponChainsawSpawn )
END_DATADESC()

void CWeaponChainsawSpawn::Spawn( void )
{
	m_itemCount = 1;
	BaseClass::Spawn();
}

const char *CWeaponChainsawSpawn::GetWeaponModel( void ) const
{
	WEAPON_FILE_INFO_HANDLE	hWpnInfo = LookupWeaponInfoSlot( "weapon_chainsaw" );
	if ( hWpnInfo != GetInvalidWeaponInfoHandle() )
	{
		CCSWeaponInfo *pWeaponInfo = dynamic_cast< CCSWeaponInfo* >( GetFileWeaponInfoFromHandle( hWpnInfo ) );
		if ( pWeaponInfo )
		{
			return pWeaponInfo->szWorldModel;
		}
	}
	return NULL;
}

CBaseEntity *CWeaponChainsawSpawn::GiveItem( CTerrorPlayer *pPlayer, const char *pszWeaponClassname )
{
	if ( pPlayer->CanUseWeapon( GetWeaponID() ) )
	{
		return pPlayer->GiveNamedItem( pszWeaponClassname );
	}
	return NULL;
}

const char *CWeaponChainsawSpawn::GetResponseRulesWeaponName( void ) const
{
	return "Chainsaw";
}

LINK_ENTITY_TO_CLASS( weapon_chainsaw_spawn, CWeaponChainsawSpawn );


//-----------------------------------------------------------------------------
// Grenade Launcher
class CWeaponGrenade_LauncherSpawn : public CWeaponSpawn
{
public:
	DECLARE_CLASS( CWeaponGrenade_LauncherSpawn, CWeaponSpawn );
	DECLARE_DATADESC();

	virtual void Spawn( void );

	virtual CBaseEntity *GiveItem( CTerrorPlayer *pPlayer, const char *pszWeaponClassname );

	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_GRENADE_LAUNCHER; }
};

BEGIN_DATADESC( CWeaponGrenade_LauncherSpawn )
END_DATADESC()

void CWeaponGrenade_LauncherSpawn::Spawn( void )
{
	BaseClass::Spawn();
	m_itemCount = 1;
}

CBaseEntity *CWeaponGrenade_LauncherSpawn::GiveItem( CTerrorPlayer *pPlayer, const char *pszWeaponClassname )
{
	CBaseEntity *pEnt = pPlayer->GiveNamedItem( pszWeaponClassname );

	// always remove us when 
	AddEffects( EF_NODRAW );
	m_itemCount = 0;

	return pEnt;
}

LINK_ENTITY_TO_CLASS( weapon_grenade_launcher_spawn, CWeaponGrenade_LauncherSpawn );

//-----------------------------------------------------------------------------
// M60 Spawn
class CWeaponRifle_M60Spawn : public CWeaponSpawn
{
public:
	DECLARE_CLASS( CWeaponRifle_M60Spawn, CWeaponSpawn );
	DECLARE_DATADESC();

	virtual void Spawn( void );

	virtual CBaseEntity *GiveItem( CTerrorPlayer *pPlayer, const char *pszWeaponClassname );

	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_RIFLE_M60; }
};

BEGIN_DATADESC( CWeaponRifle_M60Spawn )
END_DATADESC()

void CWeaponRifle_M60Spawn::Spawn( void )
{
	BaseClass::Spawn();
	m_itemCount = 1;
}

CBaseEntity *CWeaponRifle_M60Spawn::GiveItem( CTerrorPlayer *pPlayer, const char *pszWeaponClassname )
{
	CBaseEntity *pEnt = pPlayer->GiveNamedItem( pszWeaponClassname );

	// always remove us when used 
	AddEffects( EF_NODRAW );
	m_itemCount = 0;

	return pEnt;
}

LINK_ENTITY_TO_CLASS( weapon_rifle_m60_spawn, CWeaponRifle_M60Spawn );

//-----------------------------------------------------------------------------
// Ammo spawn is an infinite-use item that replenishes primary and secondary ammo.
// It derives from CWeaponSpawn because that's the most similar code to reuse.
// It is called weapon_ammo_spawn so it is close to the other weapon_*_spawn entities
// in the hammer dropdown.
class CWeaponAmmoSpawn : public CWeaponSpawn
{
public:
	DECLARE_CLASS( CWeaponAmmoSpawn, CWeaponSpawn );
	DECLARE_SERVERCLASS();

	virtual const char * GetWeaponModel( void ) const
	{
		char *szModel = (char *)STRING( GetModelName() );
		if ( !szModel || !*szModel )
		{
			szModel = "models/props/terror/ammo_stack.mdl";
		}

		return szModel;
	}

	virtual CSWeaponID GetWeaponID( void ) const { return WEAPON_AMMO; }

	virtual void Spawn( void )
	{
		// must have nonzero item count to exist
		m_itemCount = 1;
		m_weaponID = WEAPON_AMMO;
		
		BaseClass::Spawn();
	}

	virtual void Precache( void )
	{
		engine->PrecacheModel("models/props/terror/ammo_stack.mdl");
		BaseClass::Precache();
	}
	
	virtual void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
	{
		CTerrorPlayer *pPlayer = ToTerrorPlayer( pActivator );

		if ( pPlayer )
		{
			bool gaveAmmo = false;

			CTerrorWeapon *pWeapon = ToTerrorWeapon( pPlayer->Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );

			if ( pWeapon && ( pWeapon->GetWeaponID() == WEAPON_GRENADE_LAUNCHER || pWeapon->GetWeaponID() == WEAPON_RIFLE_M60 ) )	// L4D3 - make this a weapon property
			{
				IGameEvent *event = gameeventmanager->CreateEvent( "ammo_pile_weapon_cant_use_ammo" );
				if( event )
				{
					event->SetInt( "userid", pPlayer->GetUserID() );
					gameeventmanager->FireEvent( event );
				}
				return;
			}

			if ( pWeapon && pWeapon->UsesPrimaryAmmo() )
			{		
				int ammoIndex = pWeapon->GetPrimaryAmmoType();
				if ( GetAmmoDef()->GetAmmoOfIndex( ammoIndex ) )
				{
					int iMaxCarry = GetAmmoDef()->MaxCarry( ammoIndex, pPlayer );

					int iMaxClip = pWeapon->GetMaxClip1();
					int iRealMax = iMaxCarry + iMaxClip;

					// Give a bit more than max ammo, allow them to have max + clip size
					int iCurrentAmmo = pPlayer->GetAmmoCount( ammoIndex );
					int iCurrentClip = pWeapon->Clip1();

					// if they have a clip full up upgrades, then those bullets do not count
					if ( pWeapon->GetUpgradedPrimaryAmmoCount() > 0 )
					{
						iCurrentClip -= pWeapon->GetUpgradedPrimaryAmmoCount();
					}

					if ( ( iCurrentAmmo + iCurrentClip ) < iRealMax )
					{
						pPlayer->SetAmmoCount( iRealMax - iCurrentClip, ammoIndex );
						gaveAmmo = true;
					}
				}
			}

			if ( gaveAmmo )
			{
				pPlayer->OnAmmoPickedUp();
			}
		}
	}

	const char *GetResponseRulesWeaponName( void ) const
	{
		return "Ammo";
	}

	DECLARE_DATADESC();
};

BEGIN_DATADESC( CWeaponAmmoSpawn )
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST(CWeaponAmmoSpawn, DT_WeaponAmmoSpawn)
END_SEND_TABLE()

LINK_ENTITY_TO_CLASS( weapon_ammo_spawn, CWeaponAmmoSpawn );
PRECACHE_REGISTER( weapon_ammo_spawn );


//-----------------------------------------------------------------------------
// Scavenge item spawner for scavenge mode
//-----------------------------------------------------------------------------
BEGIN_DATADESC( CWeaponScavengeItemSpawn )
DEFINE_KEYFIELD( m_iGlowState, FIELD_INTEGER, "glowstate" ),
DEFINE_INPUTFUNC( FIELD_VOID, "SpawnItem", InputSpawnScavengeItem ),
DEFINE_INPUTFUNC( FIELD_VOID, "TurnGlowsOn", InputTurnGlowsOn ),
DEFINE_INPUTFUNC( FIELD_VOID, "TurnGlowsOff", InputTurnGlowsOff ),
DEFINE_OUTPUT( m_OnItemPickedUp, "OnItemPickedUp" ),
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST(CWeaponScavengeItemSpawn, DT_ScavengeItemSpawn)
END_SEND_TABLE()

ConVar scavenge_item_respawn_delay( "scavenge_item_respawn_delay", "20", FCVAR_CHEAT, "After being destroyed, time until a scavenge item will respawn" );

//-----------------------------------------------------------------------------
CWeaponScavengeItemSpawn::CWeaponScavengeItemSpawn()
{
	m_iGlowState = GLOWSTATE_ON;
}

//-----------------------------------------------------------------------------
void CWeaponScavengeItemSpawn::Spawn( void )
{
	// must have nonzero item count to exist
	m_itemCount = 1;
	m_weaponID = WEAPON_GASCAN;

	BaseClass::Spawn();

	AddEffects( EF_NODRAW );
}

//-----------------------------------------------------------------------------
const char *CWeaponScavengeItemSpawn::GetResponseRulesWeaponName( void ) const
{
	return "GasCan";
}

//-----------------------------------------------------------------------------
void CWeaponScavengeItemSpawn::InputSpawnScavengeItem(  inputdata_t &data  )
{
	CSWeaponID weaponID = GetWeaponID();

	CCSWeaponInfo *pWeaponInfo = GetWeaponInfo( weaponID );
	if ( !pWeaponInfo )
		return;

	const char *weaponClassname = WeaponIDToClassname( weaponID );

	CBaseEntity *pNewEntity = CreateEntityByName( weaponClassname );
	m_hSpawnedEntity = pNewEntity;

	if( !pNewEntity )
	{
		Msg("Failed to spawn item by class %s\n", weaponClassname );
		UTIL_Remove( this );
		return;
	}

	pNewEntity->SetAbsOrigin( GetAbsOrigin() );
	pNewEntity->SetAbsAngles( GetAbsAngles() );
	pNewEntity->Precache();

	// @HACK !!!HACK (sjb)
	pNewEntity->SetAbsOrigin( pNewEntity->GetAbsOrigin() + Vector( 0, 0, 12.0f ) );

	DispatchSpawn( pNewEntity );

	// Activate the glow on this prop
	pNewEntity->GlowProp()->SetGlowState( m_iGlowState );
	pNewEntity->GlowProp()->SetGlowRange( 0 );
	pNewEntity->GlowProp()->SetGlowColorOverride( Color( 255, 255, 255 ) );

	CCarriedProp *pProp = assert_cast< CCarriedProp* >( pNewEntity );
	if ( pProp )
	{
		pProp->SetSpawner( this );
	}

	// Now that the object has finished spawning, move it upwards until it is resting
	// properly on the bottom of its collision prop. 
	CCollisionProperty *pCollisionProp = pNewEntity->CollisionProp();
	Vector vecMins, vecMaxs;
	pCollisionProp->WorldSpaceTriggerBounds( &vecMins, &vecMaxs );

	float flDifference = pNewEntity->GetAbsOrigin().z - vecMins.z;

	if( flDifference > 0 )
	{
		pNewEntity->SetAbsOrigin( pNewEntity->GetAbsOrigin() + Vector( 0, 0, flDifference ) );
	}
}

//-----------------------------------------------------------------------------
void CWeaponScavengeItemSpawn::InputTurnGlowsOn(  inputdata_t &data  )
{
	UpdateGlowState( GLOWSTATE_ON );
}

//-----------------------------------------------------------------------------
void CWeaponScavengeItemSpawn::InputTurnGlowsOff(  inputdata_t &data  )
{
	UpdateGlowState( GLOWSTATE_OFF );
}

//-----------------------------------------------------------------------------
void CWeaponScavengeItemSpawn::UpdateGlowState( int iNewGlowState )
{
	m_iGlowState = iNewGlowState;
	if ( m_hSpawnedEntity )
	{
		m_hSpawnedEntity->GlowProp()->SetGlowState( m_iGlowState );
	}
}

LINK_ENTITY_TO_CLASS( weapon_scavenge_item_spawn, CWeaponScavengeItemSpawn );

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
class CMultiSpawner : public CPointEntity
{
public:

	DECLARE_CLASS( CMultiSpawner, CPointEntity );
	DECLARE_DATADESC();

	CMultiSpawner()
	{
		m_iszMeleeWeapon = NULL_STRING;
	};

	bool KeyValue( const char *szKeyName, const char *szValue );
	void Precache();
	void Spawn();

	const char *SelectRandomUpgradeItem();

private:
	// A vector of valid choices of objects this spawner may create.
	CUtlVector< const char * >m_ValidChoices;
	string_t				m_iszMeleeWeapon;
};

LINK_ENTITY_TO_CLASS( weapon_item_spawn, CMultiSpawner );

BEGIN_DATADESC( CMultiSpawner )
	DEFINE_KEYFIELD( m_iszMeleeWeapon, FIELD_STRING, "melee_weapon" ),
END_DATADESC()

#define SF_MULTI_SPAWNER_ENABLE_PHYSICS		0x00000001
#define SF_MULTI_SPAWNER_MUST_EXIST			0x00000002
#define SF_MULTI_SPAWNER_DELME				0x00008000
#define SF_MULTI_SPAWNER_ALREADY_PROCESSED	0x00010000

// The order of this array must match the entries in the fgd
const char *pszItemNames[] =
{
	"weapon_melee_spawn",
	"weapon_ammo_spawn",
	"weapon_first_aid_kit_spawn",
	"weapon_molotov_spawn",
	"weapon_pain_pills_spawn",
	"weapon_pipe_bomb_spawn",
	"models/props_equipment/oxygentank01.mdl",		// medical oxygen cylinder
	"models/props_junk/propanecanister001a.mdl",	// BBQ Propane tank
	"models/props_junk/gascan001a.mdl",				// Red gasoline can
	NULL,											// weapon upgrade - laser sight for now
	NULL,											// placeholder for invalid item - ammo pack
	"weapon_adrenaline_spawn",
	"weapon_defibrillator_spawn",
	"weapon_vomitjar_spawn",
	NULL,
	NULL,
	"weapon_chainsaw_spawn",
	"weapon_grenade_launcher_spawn",
	"weapon_rifle_m60_spawn"
};

//---------------------------------------------------------
//---------------------------------------------------------
bool CMultiSpawner::KeyValue( const char *szKeyName, const char *szValue )
{
	const char *pszItem = "item";

	if( !memcmp( pszItem, szKeyName, 4 ) && atoi(szValue) != 0 )
	{
		// This is an item, add it to the vector.
		// Go past the word "item" and pick up the number.
		int nItemNumber = atoi( szKeyName + 4 );

		// Make sure atoi didn't choke based on some messed up level data.
		Assert( nItemNumber != 0 );
		if( nItemNumber == 0 )
		{
			return true;
		}

		if( nItemNumber > ARRAYSIZE( pszItemNames ) )
		{
			// Someone has an FGD that has more items than we support in code
			// Don't let that create a bad pointer for us.
			return true;
		}

		// Skip intentionally NULL entries for deprecated items
		if ( !pszItemNames[nItemNumber] )
			return true;

		if( ARRAYSIZE(pszItemNames) <= nItemNumber )
		{
			// Don't crash.
			return true;
		}

		m_ValidChoices.AddToTail( pszItemNames[ nItemNumber ] );
		return true;
	}

	return BaseClass::KeyValue( szKeyName, szValue );
}

//---------------------------------------------------------
//---------------------------------------------------------
void CMultiSpawner::Precache()
{

}

//---------------------------------------------------------
//---------------------------------------------------------
void CMultiSpawner::Spawn()
{
#if 0 //MOTHBALL - Level designers say that they don't want this functionality anymore. (sjb)
	if( GetEntityName() != NULL_STRING && !HasSpawnFlags( SF_MULTI_SPAWNER_DELME ) && !HasSpawnFlags( SF_MULTI_SPAWNER_ALREADY_PROCESSED ) )
	{
		// I am named, so collect all the spawners with the same name.
		CUtlVector<CBaseEntity *>OtherSpawners;

		CBaseEntity *pEnt = gEntList.FirstEnt();

		while( pEnt != NULL )
		{
			if( pEnt->GetEntityName() == GetEntityName() )
			{
				Assert( pEnt->GetClassname() == GetClassname() );
				// Any entities we capture and process in this loop get marked.
				pEnt->AddSpawnFlags( SF_MULTI_SPAWNER_ALREADY_PROCESSED );
				OtherSpawners.AddToTail( pEnt );
			}

			pEnt = gEntList.NextEnt( pEnt );
		}

		// Randomly select elements to mark for deletion until we have only one
		// left in the vector. This is the instance that will remain.
		while( OtherSpawners.Count() > 1 )
		{
			int index = RandomInt( 0, OtherSpawners.Count() - 1 );
			OtherSpawners.Element( index )->AddSpawnFlags( SF_MULTI_SPAWNER_DELME );
			OtherSpawners.Remove( index );
		}
	}
#endif // MOTHBALL

	if( HasSpawnFlags( SF_MULTI_SPAWNER_DELME ) )
	{
		// The grouping code has selected me for removal.
		UTIL_Remove( this );
		return;
	}

	Precache();
	BaseClass::Spawn(); 

	// Move to the ground.
	trace_t trace;
	UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() - Vector( 0, 0, 120.0f ), MASK_SHOT, this, COLLISION_GROUP_NONE, &trace );

	if( !trace.startsolid )
	{
		SetAbsOrigin( trace.endpos );
	}

	if( V_strlen( STRING( m_iszMeleeWeapon ) ) > 0 )
	{
		//!!!HACK
		// Slot 0 in the array is reserved for the melee weapon.
		m_ValidChoices.AddToTail( pszItemNames[ 0 ] );
	}

	if ( m_ValidChoices.Count() <= 0 )
	{
		// no items selected
		UTIL_Remove( this );
		return;
	}

	const char *pszOriginalChosenItem = m_ValidChoices.Element( RandomInt(0,m_ValidChoices.Count()-1) );

	Assert(pszOriginalChosenItem != NULL);
	if( pszOriginalChosenItem == NULL )
	{
		UTIL_Remove( this );
		return;
	}

	char szItemClassname[255];
	memset( szItemClassname, 0, 255 );

	if( !memcmp( pszOriginalChosenItem, "models/", 7 ) )
	{
		// Kind of hacky. If the item name starts with "models/", assume it's a physics prop
		// and spawn a physics prop. Down the line, we'll use the item name for the model name
		V_strcpy( szItemClassname, "prop_physics" );
	}
	else
	{
		// No special case, just directly copy the item classname.
		V_strcpy( szItemClassname, pszOriginalChosenItem );
	}

	CBaseEntity *pNewEntity = CreateEntityByName( szItemClassname );

	if( !pNewEntity )
	{
		Msg("Failed to spawn item by class %s\n", szItemClassname );
		UTIL_Remove( this );
		return;
	}

	pNewEntity->SetAbsOrigin( GetAbsOrigin() );
	pNewEntity->SetAbsAngles( GetAbsAngles() );

	if( pNewEntity->ClassMatches( "prop_physics" ) )
	{
		// Set the physics prop model
		pNewEntity->SetModel( pszOriginalChosenItem );

		// @HACK !!!HACK (sjb)
		pNewEntity->SetAbsOrigin( pNewEntity->GetAbsOrigin() + Vector( 0, 0, 12.0f ) );
	}
	else if( pNewEntity->ClassMatches("weapon_melee_spawn") )
	{
		// Set the melee weapon type
		CWeaponMeleeSpawn *pSpawn = dynamic_cast< CWeaponMeleeSpawn * >( pNewEntity );
		if ( pSpawn )
		{
			pSpawn->SetMeleeWeaponTypeString( m_iszMeleeWeapon );
			pSpawn->SetLocalAngles( GetLocalAngles() - QAngle(0,0,90) );
		}	
	}

	CWeaponSpawn *pWeaponSpawn = dynamic_cast<CWeaponSpawn *>(pNewEntity);
	if( pWeaponSpawn != NULL )
	{
		if( HasSpawnFlags( SF_MULTI_SPAWNER_MUST_EXIST ) )
		{
			pWeaponSpawn->AddSpawnFlags( SF_ITEM_MUST_EXIST );
		}
		if( HasSpawnFlags(SF_ITEM_START_CONSTRAINED) )
		{
			pWeaponSpawn->AddSpawnFlags( SF_ITEM_START_CONSTRAINED );
		}
		if( HasSpawnFlags( SF_ITEM_PICKUP_INFINITE ) )
		{
			pWeaponSpawn->AddSpawnFlags( SF_ITEM_PICKUP_INFINITE );
		}

		pWeaponSpawn->SetItemCount( 1 );
	}

	pNewEntity->Precache();
	DispatchSpawn( pNewEntity );

	// Now that the object has finished spawning, move it upwards until it in s resting
	// properly on the bottom of its collision prop. 
	CCollisionProperty *pCollisionProp = pNewEntity->CollisionProp();
	Vector vecMins, vecMaxs;
	pCollisionProp->WorldSpaceTriggerBounds( &vecMins, &vecMaxs );

	pNewEntity->SetCollisionGroup( COLLISION_GROUP_WEAPON );
	
	float flDifference = pNewEntity->GetAbsOrigin().z - vecMins.z;

	if( flDifference > 0 )
	{
		pNewEntity->SetAbsOrigin( pNewEntity->GetAbsOrigin() + Vector( 0, 0, flDifference ) );
	}

	UTIL_Remove( this );
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
class CUpgradeSpawner : public CPointEntity
{
public:

	DECLARE_CLASS( CUpgradeSpawner, CPointEntity );
	DECLARE_DATADESC();

	CUpgradeSpawner()	{}

	void Spawn();

private:
	// A vector of valid choices of objects this spawner may create.
	CUtlVector< const char * >m_ValidChoices;

	bool m_bLaserSight;
	bool m_bUpgradePackIncendiary;
	bool m_bUpgradePackExplosive;
};

LINK_ENTITY_TO_CLASS( upgrade_spawn, CUpgradeSpawner );

//-----------------------------------------------------------------------------
BEGIN_DATADESC( CUpgradeSpawner )

	DEFINE_KEYFIELD( m_bLaserSight, FIELD_BOOLEAN, "laser_sight" ),
	DEFINE_KEYFIELD( m_bUpgradePackIncendiary, FIELD_BOOLEAN, "upgradepack_incendiary" ),
	DEFINE_KEYFIELD( m_bUpgradePackExplosive, FIELD_BOOLEAN, "upgradepack_explosive" ),

END_DATADESC()


void CUpgradeSpawner::Spawn( void )
{
	if ( m_bLaserSight )
	{
		m_ValidChoices.AddToTail( "upgrade_laser_sight" );
	}

	if ( m_bUpgradePackIncendiary )
	{
		m_ValidChoices.AddToTail( "weapon_upgradepack_incendiary_spawn" );
	}

	// Don't allow explosive ammo in versus or scavenge modes
	if ( m_bUpgradePackExplosive && !( CTerrorGameRules::IsVersusMode() || CTerrorGameRules::IsScavengeMode() ) )
	{
		m_ValidChoices.AddToTail( "weapon_upgradepack_explosive_spawn" );
	}

	if ( m_ValidChoices.Count() <= 0 )
	{
		// no items selected
		UTIL_Remove( this );
		return;
	}

	BaseClass::Spawn(); 

	// Move to the ground.
	trace_t trace;
	UTIL_TraceLine( GetAbsOrigin(), GetAbsOrigin() - Vector( 0, 0, 120.0f ), MASK_SHOT, this, COLLISION_GROUP_NONE, &trace );

	if( !trace.startsolid )
	{
		SetAbsOrigin( trace.endpos );
	}

	const char *pszUpgradeToSpawn = m_ValidChoices.Element( RandomInt(0,m_ValidChoices.Count()-1) );

	Assert(pszUpgradeToSpawn != NULL);
	if( pszUpgradeToSpawn == NULL )
	{
		UTIL_Remove( this );
		return;
	}

	CBaseEntity *pNewEntity = CreateEntityByName( pszUpgradeToSpawn );

	if( !pNewEntity )
	{
		Msg("Failed to spawn item by class %s\n", pszUpgradeToSpawn );
		UTIL_Remove( this );
		return;
	}

	pNewEntity->SetAbsOrigin( GetAbsOrigin() );
	pNewEntity->SetAbsAngles( GetAbsAngles() );

	if( HasSpawnFlags( SF_MULTI_SPAWNER_MUST_EXIST ) )
	{
		pNewEntity->AddSpawnFlags( SF_ITEM_MUST_EXIST );
	}
	if( HasSpawnFlags(SF_ITEM_START_CONSTRAINED) )
	{
		pNewEntity->AddSpawnFlags( SF_ITEM_START_CONSTRAINED );
	}

	pNewEntity->Precache();
	DispatchSpawn( pNewEntity );

	// Now that the object has finished spawning, move it upwards until it in s resting
	// properly on the bottom of its collision prop. 
	CCollisionProperty *pCollisionProp = pNewEntity->CollisionProp();
	Vector vecMins, vecMaxs;
	pCollisionProp->WorldSpaceTriggerBounds( &vecMins, &vecMaxs );

	float flDifference = pNewEntity->GetAbsOrigin().z - vecMins.z;

	if( flDifference > 0 )
	{
		pNewEntity->SetAbsOrigin( pNewEntity->GetAbsOrigin() + Vector( 0, 0, flDifference ) );
	}

	UTIL_Remove( this );
}
