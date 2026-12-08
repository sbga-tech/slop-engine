//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: All of the entities that are the world representation of the upgrade items
//
// $NoKeywords: $
//=====================================================================================//
#include "cbase.h"
#include "team.h"
#include "terrorshared.h"		// for upgrade system. !!!fixme - remove this include after we move the upgrade system.
#include "terrorplayer.h"
#include "upgradeitems.h"
#include "cvisibilitymonitor.h"
#include "triggers.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// How close survivors have to get to an upgrade item to have the instructor lesson appear
#define UPGRADE_VISIBILITY_RANGE	360

//-----------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST(CBaseUpgradeItem, DT_BaseUpgradeItem)
	SendPropInt	( SENDINFO(m_iUsedBySurvivorsMask), 4, SPROP_UNSIGNED ),
END_SEND_TABLE()

//---------------------------------------------------------
//---------------------------------------------------------
void CBaseUpgradeItem::Precache()
{
	PrecacheModel( GetWeaponModel() );
}

//---------------------------------------------------------
//---------------------------------------------------------
void CBaseUpgradeItem::Spawn()
{
	m_itemCount = 4;	// don't delete us for not having a count

	// Add this to the visibility monitor
	VisibilityMonitor_AddEntity( this, UPGRADE_VISIBILITY_RANGE, &CWeaponSpawn::WeaponSpawnVisibilityMonitorCallback, &CTerrorPlayer::UpgradedFilter );

	BaseClass::Spawn();
	SetModel( GetWeaponModel() );

	m_iUsedBySurvivorsMask = 0;
}

//---------------------------------------------------------
void CBaseUpgradeItem::Use( CBaseEntity *activator, CBaseEntity *caller, USE_TYPE useType, float value )
{
	CTerrorPlayer *pPlayer = ToTerrorPlayer( activator );

	if( !pPlayer || !pPlayer->IsOnASurvivorTeam() )
		return;

	SurvivorCharacterType character = pPlayer->GetCharacter();

	// We can only be used once per survivor
	if ( HasBeenUsedBySurvivor( character ) )
	{
		// event so they can show an instructor message
		IGameEvent *event = gameeventmanager->CreateEvent( "upgrade_item_already_used" );
		if( event )
		{
			event->SetInt( "userid", pPlayer->GetUserID() );
			event->SetString( "upgradeclass", GetClassname() );
			gameeventmanager->FireEvent( event );
		}

		return;
	}

	// Do any work that's required before we give the player this upgrade.
	bool bAdded = pPlayer->AddUpgrade( GetUpgradeType() );

	if ( bAdded )
	{
		// Notification for achievements. (Can't be done inside AddUpgrade because we need the upgrade's entindex.
		IGameEvent *event = gameeventmanager->CreateEvent( "upgrade_pack_added" );
		if( event )
		{
			event->SetInt( "upgradeid", entindex() );
			event->SetInt( "userid", pPlayer->GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}

	if ( bAdded && OneUsePerSurvivor() )
	{
		MarkAsUsedBySurvivor( character );
		m_itemCount--;

		if ( m_itemCount == 0 )
		{
			VisibilityMonitor_RemoveEntity( this );
			UTIL_Remove( this );
		}
	}
}

//---------------------------------------------------------
void CBaseUpgradeItem::MarkAsUsedBySurvivor( SurvivorCharacterType character )
{
	if ( !OneUsePerSurvivor() )
		return;

	if ( character >= FIRST_L4D2_SURVIVOR && character < NUM_SURVIVOR_CHARACTERS )
	{
		m_iUsedBySurvivorsMask |= (1<<(int)character);
	}
}

//---------------------------------------------------------
bool CBaseUpgradeItem::HasBeenUsedBySurvivor( SurvivorCharacterType character ) const
{
	if ( !OneUsePerSurvivor() )
		return false;

	if ( character >= FIRST_L4D2_SURVIVOR && character < NUM_SURVIVOR_CHARACTERS )
	{
		return ( m_iUsedBySurvivorsMask & (1<<(int)character) ) > 0;
	}
	else
	{
		Assert( 0 );
		return false;
	}
}

//----------------------------------------------------------------------------
CBaseEntity::UseType CBaseUpgradeItem::GetUseType( CBaseEntity *pActivator )
{
	// Only players who have never picked this up before may be used
	CTerrorPlayer *pPlayer = ToTerrorPlayer( pActivator );
	if ( pPlayer && HasBeenUsedBySurvivor( pPlayer->GetCharacter() ) )
		return USE_DUPLICATE;

	// Call the base class
	return BaseClass::GetUseType( pActivator );
}

//=========================================================
//=========================================================
class CUpgradeAmmoIncendiary : public CBaseUpgradeItem
{
	virtual const char			*GetWeaponModel( void ) const	{ return "models/props/terror/incendiary_ammo.mdl"; }
	virtual SurvivorUpgradeType	GetUpgradeType()				{ return UPGRADE_WEAPON_INCENDIARY_AMMO; }
};

LINK_ENTITY_TO_CLASS( upgrade_ammo_incendiary, CUpgradeAmmoIncendiary );
PRECACHE_WEAPON_REGISTER( upgrade_ammo_incendiary );

//=========================================================
//=========================================================
class CUpgradeAmmoExplosive : public CBaseUpgradeItem
{
	virtual const char			*GetWeaponModel( void ) const	{ return "models/props/terror/exploding_ammo.mdl"; }
	virtual SurvivorUpgradeType	GetUpgradeType()				{ return UPGRADE_WEAPON_EXPLOSIVE_AMMO; }
};

LINK_ENTITY_TO_CLASS( upgrade_ammo_explosive, CUpgradeAmmoExplosive );
PRECACHE_WEAPON_REGISTER( upgrade_ammo_explosive );

//=========================================================
//=========================================================
class CUpgradeLaserSight : public CBaseUpgradeItem
{
	virtual const char			*GetWeaponModel( void ) const	{ return "models/w_models/Weapons/w_laser_sights.mdl"; }
	virtual SurvivorUpgradeType	GetUpgradeType()				{ return UPGRADE_WEAPON_LASER_SIGHT; }
	virtual bool OneUsePerSurvivor( void ) const { return false; }
	virtual const char *GetResponseRulesWeaponName( void ) const { return "LaserSights"; }
};

LINK_ENTITY_TO_CLASS( upgrade_laser_sight, CUpgradeLaserSight );
PRECACHE_WEAPON_REGISTER( upgrade_laser_sight );

/*
//=========================================================
//=========================================================
class CUpgradeAmmoCapacity : public CBaseUpgradeItem
{
	virtual const char			*GetWeaponModel( void ) const	{ return "models/w_models/Weapons/w_laser_sights.mdl"; }
	virtual SurvivorUpgradeType	GetUpgradeType()				{ return UPGRADE_WEAPON_AMMO_CAPACITY; }
	virtual bool OneUsePerSurvivor( void ) const { return false; }
};

LINK_ENTITY_TO_CLASS( upgrade_ammo_capacity, CUpgradeAmmoCapacity );
PRECACHE_WEAPON_REGISTER( upgrade_ammo_capacity );*/


class CTriggerWeaponUpgrade : public CBaseTrigger
{
	DECLARE_CLASS( CTriggerWeaponUpgrade, CBaseTrigger );
public:

	virtual void Spawn( void );
	void UpgradeTouch( CBaseEntity *pOther );

	virtual SurvivorUpgradeType	GetUpgradeType() { return UPGRADE_NONE; }
};

void CTriggerWeaponUpgrade::Spawn( void )
{
	BaseClass::Spawn();
	InitTrigger();
	SetTouch( &CTriggerWeaponUpgrade::UpgradeTouch );
}

void CTriggerWeaponUpgrade::UpgradeTouch( CBaseEntity *pOther )
{
	if ( !pOther || !pOther->IsPlayer() || !IsASurvivorTeam( pOther->GetTeamNumber() ) )
		return;

	SurvivorUpgradeType upgrade = GetUpgradeType();

	if ( upgrade != UPGRADE_NONE )
	{
		CTerrorPlayer *pPlayer = ToTerrorPlayer( pOther );
		if ( pPlayer )
		{
			pPlayer->AddUpgrade( upgrade );
		}
	}
}


class CTriggerUpgradeLaserSight : public CTriggerWeaponUpgrade
{
	virtual SurvivorUpgradeType	GetUpgradeType() { return UPGRADE_WEAPON_LASER_SIGHT; }
};
LINK_ENTITY_TO_CLASS( trigger_upgrade_laser_sight, CTriggerUpgradeLaserSight );
