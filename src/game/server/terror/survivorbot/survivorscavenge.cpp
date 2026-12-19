// SurvivorScavenge.cpp
// Finding interesting items
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "namedpoints.h"

#include "weapons/terrorgun.h"
#include "terrorammodef.h"
#include "survivorbot.h"
#include "itemweaponspawn.h"
#include "collisionutils.h"
#include "terrorgamerules.h"
#include "upgradeitems.h"
#include "director_challenge.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#undef SHOW_SCAVENGE_CANDIDATES

ConVar survivorbot_use_upgrades( "sb_use_upgrades", "1", FCVAR_CHEAT );

//----------------------------------------------------------------------------------------------
// Tallies the number of living, active human players that DO NOT possess some item in the 
// specified weapon slot.
//----------------------------------------------------------------------------------------------
class NumHumansWithoutItemInSlotScan
{
public:
	NumHumansWithoutItemInSlotScan( int slot )
	{
		m_weaponSlot = slot;
		m_nCount = 0;
	}

	bool operator() ( CTerrorPlayer *pHumanPlayer )
	{
		if( pHumanPlayer->IsBot() || pHumanPlayer->IsIncapacitated() || !pHumanPlayer->IsAlive() )
		{
			// We are only concerned with live, healthy human players. Skip this guy.
			return true;
		}

		Assert( pHumanPlayer->GetTeamNumber() == TEAM_SURVIVOR );

		if( !pHumanPlayer->Weapon_GetSlot( m_weaponSlot ) )
		{
			m_nCount++;
		}

		return true;
	}

private:
	int m_weaponSlot;

public:
	int m_nCount;
};

//----------------------------------------------------------------------------------------------
// Tallies the number of living, active human players that DO NOT possess the specified item.
//----------------------------------------------------------------------------------------------
class NumHumansWithoutItemScan
{
public:
	NumHumansWithoutItemScan( CSWeaponID weaponID )
	{
		m_weaponID = weaponID;
		m_nCount = 0;
	}

	bool operator() ( CTerrorPlayer *pHumanPlayer )
	{
		if( pHumanPlayer->IsBot() || pHumanPlayer->IsIncapacitated() || !pHumanPlayer->IsAlive() )
		{
			// We are only concerned with live, healthy human players. Skip this guy.
			return true;
		}

		Assert( pHumanPlayer->GetTeamNumber() == TEAM_SURVIVOR );

		if( !pHumanPlayer->GetTerrorWeapon( m_weaponID ) )
		{
			m_nCount++;
		}

		return true;
	}

private:
	CSWeaponID	m_weaponID;

public:
	int m_nCount;
};

//----------------------------------------------------------------------------------------------
class SaveItemsForHumansScan
{
public:
	SaveItemsForHumansScan( CTerrorPlayer *pMe, CBaseEntity *pWeaponEntity, CSWeaponID weaponID )
	{
		m_pBot = pMe;
		m_pWeapon = pWeaponEntity;
		m_weaponID = weaponID;
		m_bShouldSave = false;
	}

	bool operator() ( CTerrorPlayer *pHumanPlayer )
	{
		if( pHumanPlayer->IsBot() || pHumanPlayer->IsIncapacitated() || !pHumanPlayer->IsAlive() )
		{
			// We are only concerned with live, healthy human players. Skip this guy, but keep scanning.
			return true;
		}

		if( pHumanPlayer->GetTerrorWeapon( m_weaponID ) != NULL )
		{
			// This human has this exact item already. If this is the case for all humans, 
			// I may take this. Skip this guy, but keep scanning.
			return true;
		}

		bool bBotInSaferoom = m_pBot->IsInAnyCheckpoint();
		bool bHumanInSaferoom = pHumanPlayer->IsInAnyCheckpoint();

		if( bBotInSaferoom && !bHumanInSaferoom )
		{
			// This human has left the saferoom. So far, it's safe to take any item if this is
			// true of ALL human players. Keep scanning, but do not touch the state of ShouldSave.
			// It defaults to true.
			return true;
		}

		// Neither the bot nor the human player are in a saferoom, so we use these rules. First we deal with the case where 
		// this human doesn't have ANY item that occupies the slot that this object does. In this case, the bots don't touch the item.
		if( (m_weaponID == WEAPON_FIRST_AID_KIT||m_weaponID == WEAPON_DEFIBRILLATOR) && !pHumanPlayer->Weapon_GetSlot( WEAPON_SLOT_FIRSTAID ) )
		{
			// There's a human that has nothing at all in their first aid slot.
			// We should save this for them. Stop scanning.
#ifdef SHOW_SCAVENGE_CANDIDATES
			NDebugOverlay::Line( m_pBot->EyePosition(), m_pWeapon->GetAbsOrigin(), 255, 0, 0, false, 2.0f );
#endif
			m_bShouldSave = true;
			return false;
		}
		else if( (m_weaponID == WEAPON_PAIN_PILLS||m_weaponID == WEAPON_ADRENALINE) && !pHumanPlayer->Weapon_GetSlot( WEAPON_SLOT_PAINPILLS ) )
		{
			// There's a human that has nothing at all in their pills slot.
			// We should save this for them. Stop scanning.
#ifdef SHOW_SCAVENGE_CANDIDATES
			NDebugOverlay::Line( m_pBot->EyePosition(), m_pWeapon->GetAbsOrigin(), 255, 0, 0, false, 2.0f );
#endif
			m_bShouldSave = true;
			return false;
		}

		if( !bBotInSaferoom && !bHumanInSaferoom )
		{
			// Here we deal with the case where the bot is considering a health pack, and the human has a defibrillator, or similar case. The bot
			// must determine as best as possible that the human doesn't want the item. We do a flow comparison.
			float flHumanPlayerFlow = pHumanPlayer->GetFlowDistance();
			CNavArea *pItemArea = TheDirector->GetItemManager()->GetNavAreaForScavengeItem( m_pWeapon );
			if( pItemArea != NULL && pHumanPlayer->GetLastKnownArea() != NULL )
			{
				TerrorNavArea *pTerrorNav = dynamic_cast<TerrorNavArea*>(pItemArea);
				if( pTerrorNav != NULL )
				{
					float flItemFlow = pTerrorNav->GetFlowDistance();
					float flItemOffFlow = pTerrorNav->ComputeOffFlowFactor();
					float flHumanOffFlow = pHumanPlayer->GetLastKnownArea()->ComputeOffFlowFactor();

					if( (flItemOffFlow - flHumanOffFlow) > 360.0f )
					{
						// This item is far off the flow and robs us of the ability to determine if the player has passed it up
						// using simple flow computations. Save it, and maybe the actions of the humans on the team will allow
						// me to use a simpler rule (above) to take it.
						m_bShouldSave = true;
						return false;
					}

					if( flHumanPlayerFlow - flItemFlow > 300.0f )
					{
#ifdef SHOW_SCAVENGE_CANDIDATES
						NDebugOverlay::Line( m_pBot->EyePosition(), m_pWeapon->GetAbsOrigin(), 0, 255, 0, false, 2.0f );
#endif
						m_bShouldSave = false;
						return true;
					}
					else
					{
#ifdef SHOW_SCAVENGE_CANDIDATES
						NDebugOverlay::Line( m_pBot->EyePosition(), m_pWeapon->GetAbsOrigin(), 255, 255, 0, false, 2.0f );
#endif
					}
				}
			}
			else
			{
				// If we can't find a nav area for this item we default to saving it, in hopes that the situation of
				// the human players will change such that one of the more simple rules above will let me take the item.
				// Stop scanning.
				m_bShouldSave = true;
				return false;
			}
		}

		return true;
	}

	bool ShouldSaveWeaponForHuman()
	{
		return m_bShouldSave;
	}

private:
	CTerrorPlayer *m_pBot;
	CBaseEntity *m_pWeapon;
	CSWeaponID m_weaponID;
	bool m_bShouldSave;
};

//----------------------------------------------------------------------------------------------

struct scavengelist_t
{
	CBaseEntity *pWeapon;
	CSWeaponID weaponID;
};

//----------------------------------------------------------------------------------------------
class ScavengeScan
{
public:
	ScavengeScan( const SurvivorBot *me )
	{
		// inconsistent Source consting - *sigh*
		m_me = const_cast< SurvivorBot * >( me );
		m_item = NULL;
		m_itemRange = FLT_MAX;
		m_pMyTerrorPlayer = ToTerrorPlayer( me );
	}

	bool IsWeaponScavengable( CBaseEntity *pWeaponEntity, CSWeaponID weaponID )
	{
		if ( weaponID == WEAPON_AMMO )
			return true;

		if ( weaponID == WEAPON_UPGRADE_ITEM && survivorbot_use_upgrades.GetBool() )
			return true;

		CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID );
		if ( !pInfo )
			return false;

		if( weaponID == WEAPON_DEFIBRILLATOR || weaponID == WEAPON_UPGRADEPACK_EXPLOSIVE || weaponID == WEAPON_UPGRADEPACK_INCENDIARY )
		{
			// Bots don't scavenge these items.
			return false;
		}

		if( (CTerrorGameRules::IsScavengeMode() || CTerrorGameRules::IsSurvivalMode()) && (weaponID == WEAPON_FIRST_AID_KIT || weaponID == WEAPON_PAIN_PILLS || weaponID == WEAPON_ADRENALINE) )
		{
			return true;
		}

		switch( pInfo->iSlot )
		{
		case WEAPON_SLOT_PRIMARY:
		case WEAPON_SLOT_SECONDARY:
			// We can take weapons that don't belong to other living players.
			return pWeaponEntity->GetOwnerEntity() == NULL || !pWeaponEntity->GetOwnerEntity()->IsAlive();

		case WEAPON_SLOT_FIRSTAID:
			{
				NumHumansWithoutItemScan firstAidScan( weaponID );
				ForEachSurvivor( firstAidScan );

				return firstAidScan.m_nCount < TheDirector->GetItemManager()->GetCountOfProspectiveScavengeItem( weaponID );
			}
			break;

		case WEAPON_SLOT_PAINPILLS:
			{
				// Bots will pick up adrenaline or pills so long as the humans on the team already have a belt item, 
				// or there are enough belt items here for the humans in need to acquire one if the bot were to
				// take one for themselves.
				NumHumansWithoutItemInSlotScan slotScan( WEAPON_SLOT_PAINPILLS );
				ForEachSurvivor( slotScan );

				return slotScan.m_nCount < TheDirector->GetItemManager()->GetCountOfProspectiveScavengeItem( weaponID );
			}
			break;

		case WEAPON_SLOT_GRENADES:	// not sure why this is false, but this is how l4d was
			return false;
		}

		return false;
	}

	//----------------------------------------------------------------------------------------------
	void EnumList( scavengelist_t *pList, int listCount )
	{
		Vector playerOrigin = m_me->GetAbsOrigin();
		for ( int i = 0; i < listCount; i++ )
		{
			CBaseEntity *item = pList[i].pWeapon;

			if ( !IsWeaponScavengable( pList[i].pWeapon, pList[i].weaponID ) )
				continue;

			// Don't swap my melee weapon for a pistol unless the team has a surplus of melee weapons in use.
			if( pList[ i ].weaponID == WEAPON_PISTOL || pList[ i ].weaponID == WEAPON_PISTOL_MAGNUM )
			{
				if( m_me->OwnsWeaponOfType( WEAPONTYPE_MELEE ) && m_me->GetTeamSituation().m_nNumMeleeWeapons <= survivorbot_max_team_melee_weapons.GetInt() )
				{
					continue;
				}
			}
			
			if ( pList[i].weaponID != WEAPON_PISTOL && m_me->GetTerrorWeapon( pList[i].weaponID ) )
			{
				// Within this scope, we know we already have a weapon of this exact type. 
				// and that we're not talking about a regular pistol.
				CTerrorWeapon *pTheWeapon = ToTerrorWeapon( pList[ i ].pWeapon );

				if( pTheWeapon == NULL )
				{
					// Skip a bad weapon.
					continue;
				}

				if( !m_me->m_bPrimaryWeaponLowOnAmmo )
				{
					// Skip replacing my primary weapon if I'm not low on primary ammo.
					continue;
				}

				if( pTheWeapon->GetSlot() != WEAPON_SLOT_PRIMARY )
				{
					// We do wish to replace our primary weapon, but this is not a primary weapon.
					continue;
				}

				// Fall through to here means we accept the candidate weapon.
			}

			float range = item->GetAbsOrigin().DistTo(playerOrigin);
			if ( range > m_itemRange )
				continue;

			TerrorNavArea *lootArea = TheDirector->GetItemManager()->GetNavAreaForScavengeItem( item );
			TerrorNavArea *myArea = m_me->GetLastKnownArea();

			if ( !myArea || !lootArea )
			{
				// This shouldn't happen but we really don't want to go further if it does
				continue;
			}

			bool bAnySurvivorLeftSafeArea = TheDirector->HasAnySurvivorLeftSafeArea();
			bool bAllSurvivorsLeftSafeArea = TheDirector->HaveAllSurvivorsLeftSafeArea();

			if ( bAnySurvivorLeftSafeArea )
			{
				// don't scavenge items inside of a checkpoint once we've left (so bots don't try to get in locked checkpoints like the church)				
				if ( lootArea && lootArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && !myArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
				{
					continue;
				}

#if 0			// DISABLED this now that we have more sophisticated code to control the bots' item collection on teams with human players. (sjb:bots)
				// don't scavenge ahead of the team (the lead human may have backtracked)
				// unless we're in the FINALE or a BATTLEFIELD
				if ( !myArea->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD | TerrorNavArea::SPAWN_FINALE ) )
				{
					const SurvivorTeamSituation &team = m_me->GetTeamSituation();
					if ( team.m_leader )
					{
						TerrorNavArea *leaderArea = team.m_leader->GetLastKnownArea();
						if ( leaderArea && lootArea && lootArea->GetFlowDistance() > leaderArea->GetFlowDistance() )
						{
							// loot is ahead of the team
							continue;
						}
					}
				}
#endif
			}

			// If not everyone has left the safe/checkpoint area, don't scavenge for items outside the safe area if we're still in it.
			// Once everyone has left the checkpoint area, this no longer applies.
			if ( !bAllSurvivorsLeftSafeArea )
			{
				if ( lootArea && myArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && !lootArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
				{
					continue;
				}
			}
			else
			{
				// Everyone has left the safe area. Don't scavenge items I can't see directly.
				if( !lootArea->IsPotentiallyVisible(myArea) )
				{
					//Msg("Skipping %s because I can't see it.\n", item->GetDebugName() );
					continue;
				}
			}

			ChooseItem( item, pList[i].weaponID, range );
		}

	}
	

	//----------------------------------------------------------------------------------------------
	//
	// This item is collectible, do we actually want to collect it
	//
	void ChooseItem( CBaseEntity *item, CSWeaponID weaponID, float range )
	{
		if ( TheDirector->GetChallengeMode()->ShouldAvoidItem( weaponID ) )
		{
			return;
		}

		// Don't bother with weapons we can't use
		if ( !m_me->CanUseWeapon( weaponID ) )
		{
			return;
		}

		if ( m_me->GetIntentionInterface()->ShouldPickUp( m_me, item ) == ANSWER_NO )
		{
			// shouldn't take this right now
			return;
		}

		if ( IsPrimaryWeaponOfTier( weaponID, WEAPON_TIER_ONE ) )
		{
			if ( HasPrimaryWeaponOfTier( WEAPON_TIER_ONE ) || HasPrimaryWeaponOfTier( WEAPON_TIER_TWO ) )
			{
				if( !m_me->m_bPrimaryWeaponLowOnAmmo )
				{
					return;
				}
			}
		}
		else if ( IsPrimaryWeaponOfTier( weaponID, WEAPON_TIER_TWO ) )
		{
			if ( HasPrimaryWeaponOfTier( WEAPON_TIER_TWO ) )
			{
				// If we're playing for a human that has taken a break, don't choose
				// a different power weapon.
				// If we're not playing for a human, we have a preferred power weapon.
				if ( m_me->HasAHumanSpectator() )
				{
					return;
				}
				if ( !m_me->m_bPrimaryWeaponLowOnAmmo && !IsFavoriteWeapon( weaponID ) )
				{
					return;
				}
			}
		}
		else if ( IsGrenade( weaponID ) )
		{
			if ( HasGrenade() )
			{
				return;
			}
		}
		else if ( weaponID == WEAPON_PAIN_PILLS || weaponID == WEAPON_ADRENALINE )
		{
			if (m_me->Weapon_GetSlot( WEAPON_SLOT_PAINPILLS ) != NULL )
				return;
		}
		else if ( weaponID == WEAPON_FIRST_AID_KIT )
		{	
			// This makes bots drop defibs for health kits. We'll want to revisit this if bots start using defibs (sjb:bots)
			CTerrorWeapon *pFirstAidSlotItem = ToTerrorWeapon( m_me->Weapon_GetSlot( WEAPON_SLOT_FIRSTAID ) );
			if( pFirstAidSlotItem != NULL && pFirstAidSlotItem->GetWeaponID() == WEAPON_FIRST_AID_KIT  )
			{
				return;
			}
		}
		else if ( weaponID == WEAPON_PISTOL_MAGNUM )
		{
			// Coach and Ellis skip over the magnum (sjb)
			if( m_me->GetCharacter() == SURVIVOR_COACH || m_me->GetCharacter() == SURVIVOR_MECHANIC )
				return;
		}
		else if ( IsPistol( weaponID ) )
		{
			CTerrorGun *pGun = ToTerrorGun(m_me->Weapon_GetSlot( WEAPON_SLOT_SECONDARY ) );

			if ( pGun != NULL )
			{
				if ( pGun->IsDualWielding() || !pGun->CanBeDualWielded() )
				{
					// already have two pistols, or cannot use two pistols.
					return;
				}
			}
			// Fall through, consider this pistol.
		}
		else if ( weaponID == WEAPON_MELEE )
		{
			if( m_me->GetTeamSituation().m_nNumMeleeWeapons >= survivorbot_max_team_melee_weapons.GetInt() )
			{
				return;
			}
		}
		else if ( weaponID == WEAPON_AMMO )
		{
			// top off our primary weapon ammo, unless we're full
			CBaseCombatWeapon *pWeapon = m_me->Weapon_GetSlot( WEAPON_SLOT_PRIMARY );
			if ( pWeapon && pWeapon->UsesPrimaryAmmo() )
			{
				int maxAmmo = GetAmmoDef()->MaxCarry( pWeapon->GetPrimaryAmmoType(), m_me );
				int myAmmo = m_me->GetAmmoCount( pWeapon->GetPrimaryAmmoType() );
				
				if ( myAmmo > 0.8f * maxAmmo || maxAmmo <= 0 )
				{
					// we don't need ammo
					return;
				}
			}
			else
			{
				// no need for ammo
				return;
			}

			// the pile itself turns away weapons it cannot refill (grenade launcher, M60)
			if ( item->GetUseType( m_me ) != CBaseEntity::USE_NORMAL )
			{
				return;
			}
		}
		else if ( weaponID == WEAPON_UPGRADE_ITEM )
		{
			CBaseUpgradeItem *pUpgrade = static_cast<CBaseUpgradeItem *>(item);
			CTerrorWeapon *pMyPrimaryWeapon = ToTerrorWeapon( m_me->Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );
			if( !pUpgrade || !pMyPrimaryWeapon )
				return;

			if( pMyPrimaryWeapon->HasUpgrade( pUpgrade->GetUpgradeType() ) )
			{
				// No primary weapon or already have this upgrade.
				return;
			}

			if( pUpgrade->OneUsePerSurvivor() && pUpgrade->HasBeenUsedBySurvivor( m_me->GetCharacter() ) )
			{
				// I've had my portion of this upgrade already.
				return;
			}
		}
		else if ( weaponID == WEAPON_CHAINSAW )
		{
			// We only like chainsaws in chainsaws mode
			if ( !FStrEq( TheDirector->GetGameMode(), "mutation7" ) )
				return;
		}
		else
		{
			// we don't want it
			return;
		}

		CTerrorWeapon *pWeapon = ToTerrorWeapon( item );

		// Don't pick up any primary weapon unless it has ample ammo, UNLESS I have no primary weapon at all.
		if (pWeapon && pWeapon->GetSlot() == WEAPON_SLOT_PRIMARY && m_me->Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) != NULL )
		{
			int nAmmoInGunOnGround = pWeapon->GetExtraAmmoCount();
			int nAmmoIndex = pWeapon->GetPrimaryAmmoType();
			int nLowAmmo = GetAmmoDef()->MaxCarry( nAmmoIndex, m_me ) / 4;
			if( nAmmoInGunOnGround < nLowAmmo )
			{
				return;
			}
		}

		// Don't pick up anything I've dropped recently. 
		if ( pWeapon && pWeapon->GetDroppingPlayer() == m_me )
			return;

		// Don't pick up another player's weapon they've just dropped within a short timespan
		if ( pWeapon && ( pWeapon->GetDroppingPlayer() != NULL && pWeapon->GetDroppingPlayer() != m_me ) )
			return;

		TerrorNavArea *itemArea = (TerrorNavArea *)TheTerrorNavMesh()->GetNearestNavArea( item, GETNAVAREA_CHECK_LOS, 250.0f );
		if ( itemArea && ( itemArea->IsDamaging() || itemArea->IsBlocked( TEAM_SURVIVOR ) ) )
		{
			// bad area
			return;
		}

		// we want this, can we reach it? 
		// do this check last, as it can be expensive
		if ( m_me->IsReachable( item ) )
		{
			m_item = item;
			m_itemRange = range;
		}
	}


	//----------------------------------------------------------------------------------------------
	bool IsFavoriteWeapon( CSWeaponID weaponID )
	{
		CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID );
		if ( !pInfo )
			return false;

		bool bIsTierTwo = ( pInfo->GetWeaponTier() == WEAPON_TIER_TWO );
		CSWeaponType type = pInfo->GetWeaponType();

		switch( m_me->GetCharacter() )
		{
			case SURVIVOR_MECHANIC:
			case SURVIVOR_TEENGIRL:
				{
					if ( !bIsTierTwo )
						return false;

					// Ellis prefers tier2 shotgun in VS and survival, so he doesn't snipe PZ's so harshly
					if ( CTerrorGameRules::HasPlayerControlledZombies() || CTerrorGameRules::IsSurvivalMode() )
					{
						return ( type == WEAPONTYPE_SHOTGUN && (!HasPrimaryWeaponOfType( type ) || !HasPrimaryWeaponOfTier( WEAPON_TIER_TWO ) ) );
					}
					else
					{
						return ( type == WEAPONTYPE_SNIPER_RIFLE && !HasPrimaryWeaponOfType( type ) );
					}
				}

			case SURVIVOR_COACH:
				{
					if( bIsTierTwo )
					{
						if( type == WEAPONTYPE_SHOTGUN && (!HasPrimaryWeaponOfType( type ) || !HasPrimaryWeaponOfTier( WEAPON_TIER_TWO ) ) )
						{
							return true;
						}
					}
					else
					{
						// In tier one, Coach likes a shotgun, so long as he doesn't already have a shotgun, or any tier two gun.
						if( type == WEAPONTYPE_SHOTGUN && !HasPrimaryWeaponOfType( WEAPONTYPE_SHOTGUN ) && !HasPrimaryWeaponOfTier( WEAPON_TIER_TWO ) )
						{
							return true;
						}
					}

					return false;
				}
				break;

			case SURVIVOR_GAMBLER:
			case SURVIVOR_PRODUCER:
			case SURVIVOR_NAMVET:
			case SURVIVOR_MANAGER:
			default:
				return ( bIsTierTwo && type == WEAPONTYPE_RIFLE && (!HasPrimaryWeaponOfType( type ) || !HasPrimaryWeaponOfTier( WEAPON_TIER_TWO ) ) );

			case SURVIVOR_BIKER:
				return ( bIsTierTwo && type == WEAPONTYPE_SHOTGUN && (!HasPrimaryWeaponOfType( type ) || !HasPrimaryWeaponOfTier( WEAPON_TIER_TWO ) ) );
		}

		return false;
	}


	//----------------------------------------------------------------------------------------------
	bool IsPrimaryWeaponOfTier( CSWeaponID weaponID, TerrorWeaponTier tier ) const
	{
		// Starter weapons are tier 1, and in the primary weapon slot
		CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID  );
		if ( pInfo )
		{
			if ( pInfo->GetWeaponTier() == tier && pInfo->iSlot == WEAPON_SLOT_PRIMARY )
			{
				return true;
			}
		}

		return false;
	}	

	//----------------------------------------------------------------------------------------------
	bool HasPrimaryWeaponOfTier( TerrorWeaponTier tier ) const
	{
		// It would be in the rifle slot, and be tier 1
		CTerrorWeapon *pWeapon = ToTerrorWeapon( m_me->Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );
		if ( pWeapon )
		{
			if ( pWeapon->GetCSWpnData().GetWeaponTier() == tier )
			{
				return true;
			}
		}

		return false;	
	}

	//----------------------------------------------------------------------------------------------
	bool HasPrimaryWeaponOfType( CSWeaponType type ) const
	{
		// It would be in the rifle slot, and be tier 1
		CTerrorWeapon *pWeapon = ToTerrorWeapon( m_me->Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );
		if ( pWeapon )
		{
			if ( pWeapon->GetWeaponType() == type )
			{
				return true;
			}
		}

		return false;	
	}
	
	//----------------------------------------------------------------------------------------------
	bool IsGrenade( CSWeaponID weaponID ) const
	{
		CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID );
		if ( pInfo )
		{
			if ( pInfo->GetWeaponType() == WEAPONTYPE_GRENADE )
			{
				return true;
			}
		}

		return false;
	}


	//----------------------------------------------------------------------------------------------
	bool HasGrenade( void ) const
	{
		CTerrorWeapon *pWeapon = ToTerrorWeapon( m_me->Weapon_GetSlot( WEAPON_SLOT_GRENADES ) );
		if ( pWeapon )
		{
			return true;
		}

		return false;
	}

	//----------------------------------------------------------------------------------------------
	bool IsPistol( CSWeaponID weaponID )
	{
		CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID );
		if ( pInfo )
		{
			if ( pInfo->GetWeaponType() == WEAPONTYPE_PISTOL )
			{
				return true;
			}
		}

		return false;
	}

	SurvivorBot *m_me;
	CBaseEntity *m_item;
	float m_itemRange;
	const CTerrorPlayer *m_pMyTerrorPlayer;
};


//----------------------------------------------------------------------------------------------------------
/**
 * Return closest interesting item we might we to go collect
 */
CBaseEntity * SurvivorBot::FindScavengeItem( float maxRange ) const
{
	return Named::SurvivorBot_FindScavengeItem.Invoke( [&]() -> CBaseEntity *
	{
	CUtlVectorFixedGrowable<scavengelist_t, 64> itemList;
	Vector range(maxRange,maxRange,maxRange);
	Vector mins = GetAbsOrigin() - range;
	Vector maxs = GetAbsOrigin() + range;
	CSWeaponID tempWeaponID;

	for ( int i = 0; i < TheWeaponSpawns.Count(); i++ )
	{
		CWeaponSpawn *pSpawn = TheWeaponSpawns[i];

		if( !(pSpawn->ObjectCaps() & FCAP_IMPULSE_USE) )
		{
			continue;
		}

		if ( IsPointInBox(pSpawn->GetAbsOrigin(), mins, maxs ) )
		{
			int index = itemList.AddToTail();
			itemList[index].pWeapon = pSpawn;
			itemList[index].weaponID = tempWeaponID = pSpawn->GetWeaponID();

			if( tempWeaponID == WEAPON_FIRST_AID_KIT || tempWeaponID == WEAPON_ADRENALINE || tempWeaponID == WEAPON_PAIN_PILLS )
			{
				TheDirector->GetItemManager()->EnsureItemIsInScavengeCache( itemList[ index ].pWeapon );
			}
		}
	}
	if (1)
	{
		// get weapons
		CBaseCombatWeapon *weaponList[64];
		int listCount = CBaseCombatWeapon::GetAvailableWeaponsInBox( weaponList, ARRAYSIZE(weaponList), mins, maxs );
		itemList.EnsureCapacity( itemList.Count() + listCount );
		for ( int i = 0; i < listCount; i++ )
		{
			int index = itemList.AddToTail();
			itemList[index].pWeapon = weaponList[i];
			itemList[index].weaponID = tempWeaponID = assert_cast<CWeaponCSBase *>(weaponList[i])->GetWeaponID();

			// Force all healing items into the scavenge cache because we need to be able to get an accurate count of
			// them in order to make decisions about whether the bots can pick one up or not.
			if( tempWeaponID == WEAPON_FIRST_AID_KIT || tempWeaponID == WEAPON_ADRENALINE || tempWeaponID == WEAPON_PAIN_PILLS )
			{
				TheDirector->GetItemManager()->EnsureItemIsInScavengeCache( itemList[ index ].pWeapon );
			}
		}
	}

	if ( itemList.Count() )
	{
		ScavengeScan found( this );
		found.EnumList( itemList.Base(), itemList.Count() );
		return found.m_item;
	}
	return NULL;
	}, this, maxRange );
}



