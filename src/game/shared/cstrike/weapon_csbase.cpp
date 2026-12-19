//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Laser Rifle & Shield combo
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "in_buttons.h"
#include "takedamageinfo.h"
#include "weapon_csbase.h"
#include "ammodef.h"
#include "cs_gamerules.h"
#include "tier0/vprof.h"

#if defined( CLIENT_DLL )

	#include "clientterrorplayer.h"
	#include "vgui/isurface.h"
	#include "vgui_controls/controls.h"
	#include "c_cs_player.h"
	#include "hud_crosshair.h"
	#include "c_te_effect_dispatch.h"
	#include "c_te_legacytempents.h"
	#include "bot/shared_util.h"

#ifdef TERROR
	#include "terrorammodef.h"
	#include "hud/terrorcrosshair.h"
#endif

extern IVModelInfoClient* modelinfo;

#else

	#include "terrorplayer.h"
	#include "cs_player.h"
	#include "te_effect_dispatch.h"
	#include "keyvalues.h"
#ifdef TERROR
	#include "terrorammodef.h"
#else
	#include "ammodef.h"
#endif
	#include "terrorshared.h"
	#include "director_tactical.h"

	extern IVModelInfo* modelinfo;

ConVar TerrorAmmoMultiplier( "terror_ammo_multiplier", "2", FCVAR_CHEAT );
extern ConVar SurvivorCalmDeployDelay;

CUtlVector< CWeaponCSBase * > TheWeapons;

#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
Activity CWeaponCSBase::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
		return ( mainActivity == ACT_IDLE ) ? ACT_MELEE_SWEEP_RIFLE_IDLE : ACT_MELEE_SWEEP_RIFLE_RUN;

	case PLAYERANIMEVENT_MELEE_SHOVE:
		return ( mainActivity == ACT_IDLE ) ? ACT_MELEE_SHOVE_RIFLE_IDLE : ACT_MELEE_SHOVE_RIFLE_RUN;

	case PLAYERANIMEVENT_MELEE_STRAIGHT:
		return ( mainActivity == ACT_IDLE ) ? ACT_MELEE_STRAIGHT_RIFLE_IDLE : ACT_MELEE_STRAIGHT_RIFLE_RUN;

	case PLAYERANIMEVENT_MELEE_STOMP:
		return ( mainActivity == ACT_IDLE ) ? ACT_MELEE_STOMP_RIFLE_IDLE : ACT_MELEE_STOMP_RIFLE_WALK;

	default:
		return ACT_PRIMARYATTACK_RIFLE;
	}
}


// ----------------------------------------------------------------------------- //
// Global functions.
// ----------------------------------------------------------------------------- //

//--------------------------------------------------------------------------------------------------------
static const char * s_WeaponAliasInfo[] = 
{
	"none",		// WEAPON_NONE

	// survivor weapons
	"pistol",			// WEAPON_PISTOL
	"smg",				// WEAPON_SMG
	"pumpshotgun",		// WEAPON_PUMPSHOTGUN
	"autoshotgun",		// WEAPON_AUTOSHOTGUN
	"rifle",			// WEAPON_RIFLE
	"hunting_rifle",	// WEAPON_HUNTING_RIFLE
	"smg_silenced",		// WEAPON_SMG_SILENCED
	"shotgun_chrome",	// WEAPON_SHOTGUN_CHROME
	"rifle_desert",		// WEAPON_RIFLE_DESERT
	"sniper_military",	// WEAPON_SNIPER_MILITARY,
	"shotgun_spas",		// WEAPON_SHOTGUN_SPAS,

	"first_aid_kit",	// WEAPON_FIRST_AID_KIT
	"molotov",			// WEAPON_MOLOTOV
	"pipe_bomb",		// WEAPON_PIPE_BOMB
	"pain_pills",		// WEAPON_PAIN_PILLS
	"gascan",			// WEAPON_GASCAN
	"propanetank",		// WEAPON_PROPANETANK
	"oxygentank",		// WEAPON_OXYGENTANK

	"melee",			// WEAPON_MELEE
	"chainsaw",			// WEAPON_CHAINSAW
	"grenade_launcher",	// WEAPON_GRENADELAUNCHER

	// new items
	"ammo_pack",		// WEAPON_AMMO_PACK
	"adrenaline",		// WEAPON_ADRENALINE
	"defibrillator",	// WEAPON_DEFIBRILLATOR
	"vomitjar",			// WEAPON_VOMITJAR

	"rifle_ak47",		// WEAPON_RIFLE_AK47

	"gnome",			// WEAPON_GNOME
	"cola_bottles",		// WEAPON_COLA_BOTTLES
	"fireworkcrate",	// WEAPON_FIREWORKCRATE

	"upgradepack_incendiary",	// WEAPON_UPGRADEPACK_INCENDIARY
	"upgradepack_explosive",	// WEAPON_UPGRADEPACK_EXPLOSIVE

	"pistol_magnum",	// WEAPON_PISTOL_MAGNUM

	"smg_mp5",			// WEAPON_SMG_MP5
	"rifle_sg552",		// WEAPON_RIFLE_SG552
	"sniper_awp",		// WEAPON_SNIPER_AWP
	"sniper_scout",		// WEAPON_SNIPER_SCOUT

	"rifle_m60",				// WEAPON_M60

	// zombie weapons
	"tank_claw",		// WEAPON_TANK_CLAW
	"hunter_claw",		// WEAPON_HUNTER_CLAW
	"charger_claw",		// WEAPON_CHARGER_CLAW
	"boomer_claw",		// WEAPON_BOOMER_CLAW
	"smoker_claw",		// WEAPON_SMOKER_CLAW
	"spitter_claw",		// WEAPON_SPITTER_CLAW
	"jockey_claw",		// WEAPON_JOCKEY_CLAW

	// fake weapons
	"machinegun",		// WEAPON_MACHINEGUN
	"vomit",			// WEAPON_VOMIT
	"splat",			// WEAPON_SPLAT
	"pounce",			// WEAPON_POUNCE
	"lounge",			// WEAPON_LOUNGE
	"pull",				// WEAPON_PULL
	"choke",			// WEAPON_CHOKE
	"rock",				// WEAPON_ROCK
	"physics",			// WEAPON_PHYSICS
	"ammo",				// WEAPON_AMMO
	"upgrade_item",		// WEAPON_UPGRADE_ITEM

	NULL,		// WEAPON_NONE
};

bool IsAmmoType( int iAmmoType, const char *pAmmoName )
{
	return GetAmmoDef()->Index( pAmmoName ) == iAmmoType;
}

//--------------------------------------------------------------------------------------------------------
//
// Given an alias, return the associated weapon ID
//
int AliasToWeaponID( const char *alias )
{
	if (alias)
	{
		for( int i=0; s_WeaponAliasInfo[i] != NULL; ++i )
		{
			if (!Q_stricmp( s_WeaponAliasInfo[i], alias ))
				return i;
		}
	}

	return WEAPON_NONE;
}

//--------------------------------------------------------------------------------------------------------
//
// Given a classname, return the associated weapon ID
//
int ClassnameToWeaponID( const char *classname )
{
	if ( classname )
	{
		for( int i=0; s_WeaponAliasInfo[i] != NULL; ++i )
		{
			if ( Q_stristr( classname, s_WeaponAliasInfo[i] ) )
				return i;
		}
	}

	return WEAPON_NONE;
}

//--------------------------------------------------------------------------------------------------------
//
// Given a weapon ID, return its alias
//
const char *WeaponIDToAlias( int id )
{
	if ( (id >= WEAPON_MAX) || (id < 0) )
		return NULL;

	return s_WeaponAliasInfo[id];
}


//--------------------------------------------------------------------------------------------------------
static const char *WeaponNames[] =
{
	"weapon_none",

	"weapon_pistol",
	"weapon_smg",
	"weapon_pumpshotgun",
	"weapon_autoshotgun",
	"weapon_rifle",
	"weapon_hunting_rifle",
	"weapon_smg_silenced",
	"weapon_shotgun_chrome",
	"weapon_rifle_desert",
	"weapon_sniper_military",
	"weapon_shotgun_spas",

	"weapon_first_aid_kit",
	"weapon_molotov",
	"weapon_pipe_bomb",
	"weapon_pain_pills",
	"weapon_gascan",
	"weapon_propanetank",
	"weapon_oxygentank",

	"weapon_melee",
	"weapon_chainsaw",
	"weapon_grenade_launcher",

	"weapon_ammo_pack",
	"weapon_adrenaline",
	"weapon_defibrillator",
	"weapon_vomitjar",

	"weapon_rifle_ak47",

	"weapon_gnome",
	"weapon_cola_bottles",
	"weapon_fireworkcrate",

	"weapon_upgradepack_incendiary",
	"weapon_upgradepack_explosive",

	"weapon_pistol_magnum",

	"weapon_smg_mp5",		
	"weapon_rifle_sg552",		
	"weapon_sniper_awp",	
	"weapon_sniper_scout",

	"weapon_rifle_m60",

	"weapon_tank_claw",
	"weapon_hunter_claw",
	"weapon_charger_claw",
	"weapon_boomer_claw",
	"weapon_smoker_claw",
	"weapon_spitter_claw",
	"weapon_jockey_claw",

	// fake weapons
	"weapon_machinegun",
	"vomit",
	"splat",
	"pounce",
	"lounge",
	"pull",	
	"choke",
	"rock",	
	"physics",
	"ammo",
	"upgrade_item",

	NULL
};

ASSERT_INVARIANT( ARRAYSIZE(WeaponNames) == ARRAYSIZE(s_WeaponAliasInfo) );

const char *WeaponIDToClassname( CSWeaponID weaponID )
{
	if ( weaponID <= WEAPON_NONE || weaponID >= WEAPON_MAX )
		return "";

	return WeaponNames[weaponID];
}

//--------------------------------------------------------------------------------------------------------
static const char *WeaponSpawnNames[] =
{
	"weapon_none",

	"weapon_pistol_spawn",
	"weapon_smg_spawn",
	"weapon_pumpshotgun_spawn",
	"weapon_autoshotgun_spawn",
	"weapon_rifle_spawn",
	"weapon_hunting_rifle_spawn",
	"weapon_smg_silenced_spawn",
	"weapon_shotgun_chrome_spawn",
	"weapon_rifle_desert_spawn",
	"weapon_sniper_military_spawn",
	"weapon_shotgun_spas_spawn",

	"weapon_first_aid_kit_spawn",
	"weapon_molotov_spawn",
	"weapon_pipe_bomb_spawn",
	"weapon_pain_pills_spawn",
	"weapon_gascan_spawn",
	"weapon_propanetank_spawn",
	"weapon_oxygentank_spawn",

	"weapon_melee_spawn",
	"weapon_chainsaw_spawn",
	"weapon_grenade_launcher_spawn",

	"weapon_ammo_pack_spawn",
	"weapon_adrenaline_spawn",
	"weapon_defibrillator_spawn",
	"weapon_vomitjar_spawn",

	"weapon_rifle_ak47_spawn",

	"weapon_gnome_spawn",
	"weapon_cola_bottles_spawn",
	"weapon_fireworkcrate_spawn",

	"weapon_upgradepack_incendiary_spawn",
	"weapon_upgradepack_explosive_spawn",

	"weapon_pistol_magnum_spawn",

	"weapon_smg_mp5_spawn",		
	"weapon_rifle_sg552_spawn",		
	"weapon_sniper_awp_spawn",	
	"weapon_sniper_scout_spawn",

	"weapon_rifle_m60_spawn",

	NULL
};

//--------------------------------------------------------------------------------------------------------
//
// Given a spawn name, return the associated weapon ID
//
CSWeaponID SpawnNameToWeaponID( const char *spawnname )
{
	if ( spawnname )
	{
		for( int i=0; WeaponSpawnNames[i] != NULL; ++i )
		{
			if ( !Q_stricmp( spawnname, WeaponSpawnNames[i] ) )
				return (CSWeaponID)i;
		}
	}

	return WEAPON_NONE;
}

bool g_bWeaponHandlesInit = false;
static WEAPON_FILE_INFO_HANDLE g_WeaponHandles[WEAPON_MAX] = {0};
//--------------------------------------------------------------------------------------------------------
CCSWeaponInfo * GetWeaponInfo( CSWeaponID weaponID )
{
	if ( weaponID == WEAPON_NONE )
		return NULL;

	if ( !g_bWeaponHandlesInit )
	{
		g_bWeaponHandlesInit = true;
		for ( int i = 0; i < WEAPON_MAX; i++ )
		{
			g_WeaponHandles[i] = LookupWeaponInfoSlot( WeaponNames[ i ] );
		}
	}

	WEAPON_FILE_INFO_HANDLE hWpnInfo = g_WeaponHandles[weaponID];
#ifdef GAME_DLL
	// Conditional precaches may register scripts after the first lookup. Keep the
	// canonical slot when a late caller needs the script before the entity spawns.
	// Fake weapons have no script: a failed read leaves an unparsed slot behind, and the
	// next re-cache would hand it out as weapon data instead of the NULL callers test for.
	if ( hWpnInfo == GetInvalidWeaponInfoHandle() && weaponID < FIRST_FAKE_WEAPON && g_pGameRules )
	{
		if ( !ReadWeaponDataFromFileForSlot( filesystem, WeaponNames[weaponID], &hWpnInfo,
				g_pGameRules->GetEncryptionKey() ) )
			return NULL;
		g_WeaponHandles[weaponID] = hWpnInfo;
	}
#endif
	if ( hWpnInfo == GetInvalidWeaponInfoHandle() )
	{
#ifndef TERROR
		Assert( weaponID == WEAPON_SHIELDGUN );
#endif
		return NULL;
	}

	CCSWeaponInfo *pWeaponInfo = assert_cast< CCSWeaponInfo* >( GetFileWeaponInfoFromHandle( hWpnInfo ) );

	return pWeaponInfo;
}

#ifdef CLIENT_DLL

// TERROR:
bool CWeaponCSBase::InSameTeam( C_BaseEntity *other )
{
	return true;
}


//--------------------------------------------------------------------------------------------------------
extern CBaseEntity::UseType GetUseTypeForWeapon( CBaseEntity *pActivator, CSWeaponID weaponID, int ammoInWeapon, int extraAmmo, CSWeaponID *weaponIDToDrop, bool bUpgraded );
CBaseEntity::UseType CWeaponCSBase::GetUseType( CBaseEntity *pActivator )
{
	return GetUseTypeForWeapon( pActivator, GetWeaponID(), m_iClip1, GetExtraAmmoCount(), NULL, IsWeaponUpgraded() );
}


//--------------------------------------------------------------------------------------------------------
wchar_t * CWeaponCSBase::GetUseString( CBaseEntity *pActivator )
{
	return L"";
}

#endif


// ----------------------------------------------------------------------------- //
// CWeaponCSBase tables.
// ----------------------------------------------------------------------------- //

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponCSBase, DT_WeaponCSBase )

BEGIN_NETWORK_TABLE( CWeaponCSBase, DT_WeaponCSBase )
#ifdef CLIENT_DLL
	// TERROR:
	RecvPropInt( RECVINFO(m_iExtraPrimaryAmmo) ),
#else
	// TERROR:
	SendPropInt( SENDINFO(m_iExtraPrimaryAmmo), 0 ),

	// world weapon models have no aminations
  	SendPropExclude( "DT_AnimTimeMustBeFirst", "m_flAnimTime" ),
	SendPropExclude( "DT_BaseAnimating", "m_nSequence" ),
//	SendPropExclude( "DT_LocalActiveWeaponData", "m_flTimeWeaponIdle" ),
#endif


END_NETWORK_TABLE()

#if defined CLIENT_DLL
BEGIN_PREDICTION_DATA( CWeaponCSBase )
	DEFINE_PRED_FIELD( m_flTimeWeaponIdle, FIELD_FLOAT, FTYPEDESC_OVERRIDE | FTYPEDESC_NOERRORCHECK ),
END_PREDICTION_DATA()
#endif

LINK_ENTITY_TO_CLASS( weapon_cs_base, CWeaponCSBase );


#ifdef GAME_DLL

	BEGIN_DATADESC( CWeaponCSBase )

		// TERROR
		DEFINE_FIELD( m_iExtraPrimaryAmmo, FIELD_INTEGER ),

		//DEFINE_FUNCTION( DefaultTouch ),
		DEFINE_FUNCTION( FallThink ),

		// TERROR:
		DEFINE_THINKFUNC( RemovalThink ),

	END_DATADESC()

#endif

#ifdef CLIENT_DLL
#ifndef TERROR
	ConVar cl_crosshaircolor( "cl_crosshaircolor", "0", FCVAR_CLIENTDLL | FCVAR_ARCHIVE );
	ConVar cl_dynamiccrosshair( "cl_dynamiccrosshair", "1", FCVAR_CLIENTDLL | FCVAR_ARCHIVE );
	ConVar cl_scalecrosshair( "cl_scalecrosshair", "1", FCVAR_CLIENTDLL | FCVAR_ARCHIVE );
	ConVar cl_crosshairscale( "cl_crosshairscale", "0", FCVAR_CLIENTDLL | FCVAR_ARCHIVE );
	ConVar cl_crosshairalpha( "cl_crosshairalpha", "200", FCVAR_CLIENTDLL | FCVAR_ARCHIVE );
	ConVar cl_crosshairusealpha( "cl_crosshairusealpha", "0", FCVAR_CLIENTDLL | FCVAR_ARCHIVE );
#endif
#endif


// ----------------------------------------------------------------------------- //
// CWeaponCSBase implementation. 
// ----------------------------------------------------------------------------- //
CWeaponCSBase::CWeaponCSBase()
{
	SetPredictionEligible( true );
	m_bDelayFire = true;
	m_nextPrevOwnerTouchTime = 0.0;
	m_prevOwner = NULL;
	AddSolidFlags( FSOLID_TRIGGER ); // Nothing collides with these but it gets touches.

#ifdef CLIENT_DLL
	m_iCrosshairTextureID = 0;

	m_bInReloadAnimation = false;
#else
	m_iDefaultExtraAmmo = 0;
	TheWeapons.AddToTail( this );
#endif

#if defined( TERROR ) && !defined( CLIENT_DLL )
	m_allowPlayerTouches = false;
#endif
}


// ----------------------------------------------------------------------------- //
CWeaponCSBase::~CWeaponCSBase()
{
#ifdef GAME_DLL
	TheWeapons.FindAndRemove( this );
#endif
}


#ifndef CLIENT_DLL
bool CWeaponCSBase::KeyValue( const char *szKeyName, const char *szValue )
{
	if ( !BaseClass::KeyValue( szKeyName, szValue ) )
	{
		if ( FStrEq( szKeyName, "ammo" ) )
		{
			int bullets = atoi( szValue );
			if ( bullets < 0 )
				return false;

			m_iDefaultExtraAmmo = bullets;

			return true;
		}
	}

	return false;
}
#endif


bool CWeaponCSBase::IsPredicted() const
{ 
	return true;
}


bool CWeaponCSBase::IsPistol() const
{
	return GetCSWpnData().m_WeaponType == WEAPONTYPE_PISTOL;
}


bool CWeaponCSBase::IsAwp() const
{
	return false;
}


bool CWeaponCSBase::PlayEmptySound()
{
#ifndef TERROR
	// Can't switch to an empty rifle, and pistols are infinite ammo

	//MIKETODO: certain weapons should override this to make it empty:
	//	C4
	//	Flashbang
	//	HE Grenade
	//	Smoke grenade				

	CPASAttenuationFilter filter( this );
	filter.UsePredictionRules();

	if ( IsPistol() )
	{
		EmitSound( filter, entindex(), "Default.ClipEmpty_Pistol" );
	}
	else
	{
		EmitSound( filter, entindex(), "Default.ClipEmpty_Rifle" );
	}
#endif

	return 0;
}

CCSPlayer* CWeaponCSBase::GetPlayerOwner() const
{
	return dynamic_cast< CCSPlayer* >( GetOwner() );
}

void CWeaponCSBase::SecondaryAttack( void )
{
#ifndef CLIENT_DLL
	CCSPlayer *pPlayer = GetPlayerOwner();

	if ( !pPlayer )
		return;

	if ( pPlayer->HasShield() == false )
		 BaseClass::SecondaryAttack();
	else
	{
		pPlayer->SetShieldDrawnState( !pPlayer->IsShieldDrawn() );

		if ( pPlayer->IsShieldDrawn() )
			 SendWeaponAnim( ACT_SHIELD_UP );
		else 
			 SendWeaponAnim( ACT_SHIELD_DOWN );

		pPlayer->ResetMaxSpeed();

		m_flNextSecondaryAttack = gpGlobals->curtime + 0.4;
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.4;
	}
#endif
}

bool CWeaponCSBase::SendWeaponAnim( int iActivity )
{
#ifdef CS_SHIELD_ENABLED
	CCSPlayer *pPlayer = GetPlayerOwner();

	if ( pPlayer && pPlayer->HasShield() )
	{
		CBaseViewModel *vm = pPlayer->GetViewModel( 1 );
	
		if ( vm == NULL )
			return false;
	
		vm->SetWeaponModel( SHIELD_VIEW_MODEL, this );

		int	idealSequence = vm->SelectWeightedSequence( (Activity)iActivity );
		
		if ( idealSequence >= 0 )
		{
			vm->SendViewModelMatchingSequence( idealSequence );
		}
	} 
#endif

	return BaseClass::SendWeaponAnim( iActivity );
}


void CWeaponCSBase::ItemPostFrame()
{
	VPROF( "CWeaponCSBase::ItemPostFrame" );

	CCSPlayer *pPlayer = GetPlayerOwner();

	if ( !pPlayer )
		return;

	if ( !IsWeaponVisible() )
		return;

	UpdateShieldState();

	if ((m_bInReload) && (pPlayer->m_flNextAttack <= gpGlobals->curtime))
	{
		// complete the reload. 
		int j = MIN( GetMaxClip1() - m_iClip1, pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) );	

		// Add them to the clip
		m_iClip1 += j;
		pPlayer->RemoveAmmo( j, m_iPrimaryAmmoType );

		m_bInReload = false;
	}

	if ((pPlayer->m_nButtons & IN_ATTACK2) && (m_flNextSecondaryAttack <= gpGlobals->curtime) && HasSecondaryAttack() )
	{
		if ( m_iClip2 != -1 && !pPlayer->GetAmmoCount( GetSecondaryAmmoType() ) )
		{
			m_bFireOnEmpty = TRUE;
		}

		if ( pPlayer->HasShield() )
			CWeaponCSBase::SecondaryAttack();
		else
			SecondaryAttack();
		
		pPlayer->m_nButtons &= ~IN_ATTACK2;
	}
	else if ((pPlayer->m_nButtons & IN_ATTACK) && (m_flNextPrimaryAttack <= gpGlobals->curtime ))
	{
		if ( (m_iClip1 == 0/* && pszAmmo1()*/) || (GetMaxClip1() == -1 && !pPlayer->GetAmmoCount( GetPrimaryAmmoType() ) ) )
		{
			m_bFireOnEmpty = TRUE;
		}

		// Can't shoot during the freeze period
		// Ken: Always allow firing in single player
		//---
		if ( //CSGameRules()->PlayersAllowedToAttack() &&	// TERROR - used to be only FreezeTime check.  That is still included.
			!pPlayer->m_bIsDefusing &&
			pPlayer->State_Get() == STATE_ACTIVE && !pPlayer->IsShieldDrawn()
			)
		{
#ifndef CLIENT_DLL
			// allow the bots to react to the gunfire
			if ( GetCSWpnData().m_WeaponType != WEAPONTYPE_GRENADE )
			{
				IGameEvent * event = gameeventmanager->CreateEvent( (HasAmmo()) ? "weapon_fire" : "weapon_fire_on_empty" );
				if( event )
				{
					const char *weaponName = STRING( m_iClassname );
					if ( strncmp( weaponName, "weapon_", 7 ) == 0 )
					{
						weaponName += 7;
					}

					event->SetInt( "userid", pPlayer->GetUserID() );
					event->SetString( "weapon", weaponName );
					event->SetInt( "weaponid", GetWeaponID() );
					gameeventmanager->FireEvent( event );
				}
			}
#endif
			PrimaryAttack();
		}
		//---
	}
	else if ( pPlayer->m_nButtons & IN_RELOAD && GetMaxClip1() != WEAPON_NOCLIP && !m_bInReload && m_flNextPrimaryAttack < gpGlobals->curtime) 
	{
		// reload when reload is pressed, or if no buttons are down and weapon is empty.
		
		//MIKETODO: add code for shields...
		//if ( !FBitSet( m_iWeaponState, WPNSTATE_SHIELD_DRAWN ) )

		if ( !pPlayer->IsShieldDrawn() )
		{
#ifndef CLIENT_DLL
			// allow the bots to react to the reload
			IGameEvent * event = gameeventmanager->CreateEvent( "weapon_reload" );
			if( event )
			{
				event->SetInt( "userid", pPlayer->GetUserID() );
				event->SetBool( "manual", true );
				gameeventmanager->FireEvent( event );
			}
#endif

			Reload();	
		}
	}
	else if ( !(pPlayer->m_nButtons & (IN_ATTACK|IN_ATTACK2) ) )
	{
		// no fire buttons down

		// The following code prevents the player from tapping the firebutton repeatedly 
		// to simulate full auto and retaining the single shot accuracy of single fire
		if ( m_bDelayFire )
		{
			m_bDelayFire = false;

			if (pPlayer->m_iShotsFired > 15)
				pPlayer->m_iShotsFired = 15;
			
			m_flDecreaseShotsFired = gpGlobals->curtime + 0.4;
		}

		m_bFireOnEmpty = FALSE;

		// if it's a pistol then set the shots fired to 0 after the player releases a button
		if ( IsPistol() )
		{
			pPlayer->m_iShotsFired = 0;
		}
		else
		{
			if ( (pPlayer->m_iShotsFired > 0) && (m_flDecreaseShotsFired < gpGlobals->curtime)	)
			{
				m_flDecreaseShotsFired = gpGlobals->curtime + 0.0225;
				pPlayer->m_iShotsFired--;
			}
		}

		if ( (!IsUseable() && m_flNextPrimaryAttack < gpGlobals->curtime)
#ifdef CLIENT_DLL
		|| ( m_bInReloadAnimation )
#endif
		)
		{
			// Intentionally blank -- used to switch weapons here
		}
		else
		{
			// weapon is useable. Reload if empty and weapon has waited as long as it has to after firing
			if ( m_iClip1 == 0 && !(GetWeaponFlags() & ITEM_FLAG_NOAUTORELOAD) && m_flNextPrimaryAttack < gpGlobals->curtime )
			{
#ifndef CLIENT_DLL
				// allow the bots to react to the reload
				IGameEvent * event = gameeventmanager->CreateEvent( "weapon_reload" );
				if( event )
				{
					event->SetInt( "userid", pPlayer->GetUserID() );
					event->SetBool( "manual", false );
					gameeventmanager->FireEvent( event );
				}
#endif

				Reload();
				return;
			}
		}

		WeaponIdle( );
		return;
	}
}


float CWeaponCSBase::GetMaxSpeed() const
{
	// The weapon should have set this in its constructor.
	float flRet = GetCSWpnData().m_flMaxSpeed;
	Assert( flRet > 1 );
	return flRet;
}


const CCSWeaponInfo &CWeaponCSBase::GetCSWpnData() const
{
	const FileWeaponInfo_t *pWeaponInfo = &GetWpnData();
	const CCSWeaponInfo *pCSInfo;

	#ifdef _DEBUG
		pCSInfo = dynamic_cast< const CCSWeaponInfo* >( pWeaponInfo );
		Assert( pCSInfo );
	#else
		pCSInfo = static_cast< const CCSWeaponInfo* >( pWeaponInfo );
	#endif

	return *pCSInfo;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CWeaponCSBase::GetViewModel( int /*viewmodelindex = 0 -- this is ignored in the base class here*/ ) const
{
	CCSPlayer *pOwner = GetPlayerOwner();

	if ( pOwner == NULL )
	{
		 return BaseClass::GetViewModel();
	}
	
	if ( pOwner->HasShield() && GetCSWpnData().m_bCanUseWithShield )
		 return GetCSWpnData().m_szShieldViewModel;
	else
		 return GetWpnData().szViewModel;

	return BaseClass::GetViewModel();
}

void CWeaponCSBase::Precache( void )
{
	BaseClass::Precache();

#ifdef CS_SHIELD_ENABLED
	if ( GetCSWpnData().m_bCanUseWithShield )
	{
		 PrecacheModel( GetCSWpnData().m_szShieldViewModel );
	}
#endif

#ifndef TERROR
	// Can't switch to an empty rifle, and pistols are infinite ammo
	PrecacheScriptSound( "Default.ClipEmpty_Pistol" );
	PrecacheScriptSound( "Default.ClipEmpty_Rifle" );
#endif
	PrecacheScriptSound( "Default.Zoom" );

	PrecacheEffect( "CS_MuzzleFlash_X" );
	PrecacheEffect( "CS_MuzzleFlash" );
	PrecacheEffect( "gunshotsplash" );
}

Activity CWeaponCSBase::GetDeployActivity( void )
{
	return ACT_VM_DRAW;
}

bool CWeaponCSBase::DefaultDeploy( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt )
{
	// Msg( "deploy %s at %f\n", GetClassname(), gpGlobals->curtime );
	CTerrorPlayer *pOwner = ToTerrorPlayer( GetPlayerOwner() );
	if ( !pOwner )
	{
		return false;
	}


	pOwner->SetAnimationExtension( szAnimExt );

	SetViewModel();
	SendWeaponAnim( GetDeployActivity() );

	// Make the player play his deploy animation.
	pOwner->DoAnimationEvent( PLAYERANIMEVENT_DEPLOY );
#ifdef GAME_DLL
	pOwner->InhibitCalm( SurvivorCalmDeployDelay.GetFloat() );
#endif

	float deployDurationModifier = GetDeployDurationModifier();
	m_flPlaybackRate = 1.0f;
	Assert( IsFinite( m_flPlaybackRate ) );
	float deployDuration = SequenceDuration() * deployDurationModifier;
	pOwner->SetNextAttack( gpGlobals->curtime );	// TERROR: don't inhibit attacks - we need to melee immediately

	if( DeployResetsAttackTime() )
	{
		m_flNextPrimaryAttack	= gpGlobals->curtime + deployDuration;	// TERROR: inhibit attacks for deploy duration here
		m_flNextSecondaryAttack	= gpGlobals->curtime;
	}

	SetWeaponVisible( true );
	pOwner->SetShieldDrawnState( false );

	if ( pOwner->HasShield() == true )
		 SetWeaponModelIndex( SHIELD_WORLD_MODEL);
	else
		 SetWeaponModelIndex( szWeaponModel );

	QueueAttack( 0 );

	return true;
}

void CWeaponCSBase::UpdateShieldState( void )
{
	//empty by default.
	CCSPlayer *pOwner = GetPlayerOwner();

	if ( pOwner == NULL )
		 return;

	//ADRIANTODO
	//Make the hitbox set switches here!!!
	if ( pOwner->HasShield() == false )
	{
		
		pOwner->SetShieldDrawnState( false );
		//pOwner->SetHitBoxSet( 0 );
		return;
	}
	else
	{
		//pOwner->SetHitBoxSet( 1 );
	}
}

void CWeaponCSBase::SetWeaponModelIndex( const char *pName )
{
 	 m_iWorldModelIndex = modelinfo->GetModelIndex( pName );
}

bool CWeaponCSBase::CanDeploy( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( pPlayer->HasShield() && GetCSWpnData().m_bCanUseWithShield == false )
		 return false;

	return BaseClass::CanDeploy();
}

bool CWeaponCSBase::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

#ifndef CLIENT_DLL
	if ( pPlayer )
		pPlayer->SetFOV( pPlayer, 0 ); // reset the default FOV.
#endif

	if ( pPlayer )
		pPlayer->SetShieldDrawnState( false );

	return BaseClass::Holster( pSwitchingTo );
}

bool CWeaponCSBase::Deploy()
{
#ifdef CLIENT_DLL
	m_iAlpha =  80;
#else
	
	m_flDecreaseShotsFired = gpGlobals->curtime;

	CCSPlayer *pPlayer = GetPlayerOwner();

	if ( pPlayer )
	{
		pPlayer->m_iShotsFired = 0;
		pPlayer->m_bResumeZoom = false;
		pPlayer->m_iLastZoom = 0;
		pPlayer->SetFOV( pPlayer, 0 );
	}
#endif

	return BaseClass::Deploy();
}

#ifndef CLIENT_DLL
bool CWeaponCSBase::IsRemoveable()
{
	if ( BaseClass::IsRemoveable() == true )
	{
		if ( m_nextPrevOwnerTouchTime > gpGlobals->curtime )
		{
			return false;
		}
	}

	return BaseClass::IsRemoveable();
}
#endif

void CWeaponCSBase::Drop(const Vector &vecVelocity)
{

#ifdef CLIENT_DLL
	BaseClass::Drop(vecVelocity);
	return;
#else

	// Once somebody drops a gun, it's fair game for removal when/if
	// a game_weapon_manager does a cleanup on surplus weapons in the
	// world.
	SetRemoveable( true );

	StopAnimation();
	StopFollowingEntity( );
	SetMoveType( MOVETYPE_VPHYSICS );
	// clear follow stuff, setup for collision
	SetGravity(1.0);
	m_iState = WEAPON_NOT_CARRIED;
	RemoveEffects( EF_NODRAW );
	FallInit();
	SetGroundEntity( NULL );

	m_bInReload = false; // stop reloading 

	SetThink( NULL );
	m_nextPrevOwnerTouchTime = gpGlobals->curtime + 0.8f;
	m_prevOwner = GetPlayerOwner();

	SetTouch(&CWeaponCSBase::DefaultTouch);

	IPhysicsObject *pObj = VPhysicsGetObject();
	if ( pObj != NULL )
	{
		AngularImpulse	angImp( 200, 200, 200 );
		pObj->AddVelocity( &vecVelocity, &angImp );
	}
	else
	{
		SetAbsVelocity( vecVelocity );
	}

	SetNextThink( gpGlobals->curtime );

	SetOwnerEntity( NULL );
	SetOwner( NULL );
#endif
}

bool CWeaponCSBase::CanPlayerTouch( CCSPlayer *player )
{
	if ( !player )
		return false;

	// zombies can only pick up and use claws
	if ( GetCSWpnData().m_WeaponType != WEAPONTYPE_CLAW && player->GetTeamNumber() == TEAM_ZOMBIE )
		return false;

	if ((m_prevOwner != NULL) && (player == m_prevOwner) && (gpGlobals->curtime < m_nextPrevOwnerTouchTime))
		return false;

#if !defined( CLIENT_DLL )
	// TERROR: // For most slots, we are only allowed one type of thing.  Otherwise we don't care about SlotOccupied
	if( GetCSWpnData().iSlot == WEAPON_SLOT_PRIMARY 
		|| GetCSWpnData().iSlot == WEAPON_SLOT_SECONDARY
#ifndef TERROR
		|| GetCSWpnData().iSlot == WEAPON_SLOT_KNIFE
#endif
		|| GetCSWpnData().iSlot == WEAPON_SLOT_GRENADES
		)
	{
		if ( !ArePlayerTouchesAllowed() && player->Weapon_SlotOccupied( this ) )
			return false;
	}

	// TERROR - don't pick up weapons on the ground, but catch them in the air
	Vector vel = vec3_origin;
	IPhysicsObject *pWeaponPhys = VPhysicsGetObject();
	if( pWeaponPhys )
	{
		pWeaponPhys->GetVelocity( &vel, NULL );
	}

	if ( !ArePlayerTouchesAllowed() && ( vel.IsLengthLessThan( 1.0f ) || m_prevOwner == player ) )
		return false;
#endif

	return true;
}

// whats going on here is that if the player drops this weapon, they shouldn't take it back themselves
// for a little while.  But if they throw it at someone else, the other player should get it immediately.
void CWeaponCSBase::DefaultTouch(CBaseEntity *pOther)
{
	CCSPlayer *player = ToCSPlayer( pOther );
	if ( !player )
		return;

	if ( !CanPlayerTouch( player ) )
		return;

	BaseClass::DefaultTouch(pOther);

#ifdef GAME_DLL
	if ( GetPlayerOwner() == player )
	{
		player->Weapon_Switch( this );
		player->SpeakIfAllowed( "PlayerGivenItem", SPEECH_PRIORITY_NORMAL );
	}
#endif
}

#ifdef CLIENT_DLL

	//-----------------------------------------------------------------------------
	// Purpose: Draw the weapon's crosshair
	//-----------------------------------------------------------------------------
	void CWeaponCSBase::ResetCrosshair()
	{
		CHudTerrorCrosshair *pCrosshair = GetHudCrosshair();

		if ( !pCrosshair )
			return;

		// clear crosshair
		pCrosshair->SetCrosshairMode( CHudTerrorCrosshair::L4D_CROSSHAIR_SURVIVOR );
	}
	void CWeaponCSBase::ClearCrosshair()
	{
		CHudTerrorCrosshair *pCrosshair = GetHudCrosshair();

		if ( !pCrosshair )
			return;

		// clear crosshair
		pCrosshair->SetCrosshairMode( CHudTerrorCrosshair::L4D_CROSSHAIR_SURVIVOR );
	}
	void CWeaponCSBase::DrawCrosshair()
	{
		if ( !crosshair.GetInt() )
		{
			ClearCrosshair();
			return;
		}

		CCSPlayer* pPlayer = (CCSPlayer*)C_BasePlayer::GetLocalPlayer();
		
		if ( !pPlayer )
		{
			ClearCrosshair();
			return;
		}

		// TERROR: cant use weapons if terrified or incapacitated
		if ( !pPlayer->CanAttack() )
		{
			ClearCrosshair();
			return;
		}

		// localplayer must be owner if not in Spec mode
		Assert( (pPlayer == GetPlayerOwner()) || ( pPlayer->GetObserverMode()==OBS_MODE_IN_EYE) );

		// Draw the targeting zone around the pCrosshair
		if ( pPlayer->IsInVGuiInputMode() )
		{
			ClearCrosshair();
			return;
		}

		// TERROR:
		if ( pPlayer->IsInThirdPersonView() || IsHelpingHandExtended() )
		{
			ClearCrosshair();
			return;
		}

		CHudTerrorCrosshair *pCrosshair = GetHudCrosshair();
		if ( pCrosshair )
		{
			pCrosshair->SetCrosshairMode( CHudTerrorCrosshair::L4D_CROSSHAIR_ITEM );
		}

#ifndef TERROR
		
		if ( pPlayer->HasShield() && pPlayer->IsShieldDrawn() == true )
			 return;

		// no crosshair for sniper rifles
		// TERROR: Allow crosshairs for snipers
		//if ( GetCSWpnData().m_WeaponType == WEAPONTYPE_SNIPER_RIFLE )
		//	 return;

		int iDistance = GetCSWpnData().m_iCrosshairMinDistance; // The minimum distance the crosshair can achieve...
		
		int iDeltaDistance = GetCSWpnData().m_iCrosshairDeltaDistance; // Distance at which the crosshair shrinks at each step
		
		if ( cl_dynamiccrosshair.GetBool() )
		{
			if ( !( pPlayer->GetFlags() & FL_ONGROUND ) )
				 iDistance *= 2.0f;
			else if ( pPlayer->GetFlags() & FL_DUCKING )
				 iDistance *= 0.5f;
			else if ( pPlayer->GetAbsVelocity().Length() > 100 )
				 iDistance *= 1.5f;
		}
	
		if ( pPlayer->m_iShotsFired > m_iAmmoLastCheck )
		{
			m_flCrosshairDistance = min( 15, m_flCrosshairDistance + iDeltaDistance );
		}
		else if( m_flCrosshairDistance > iDistance )
		{
			m_flCrosshairDistance -= 0.1f + m_flCrosshairDistance * 0.013;
		}

		m_iAmmoLastCheck = pPlayer->m_iShotsFired;

		if ( m_flCrosshairDistance < iDistance )
			 m_flCrosshairDistance = iDistance;

		//scale bar size to the resolution
		int crosshairScale = cl_crosshairscale.GetInt();
		if ( crosshairScale < 1 )
		{
			if ( ScreenHeight() <= 600 )
			{
				crosshairScale = 600;
			}
			else if ( ScreenHeight() <= 768 )
			{
				crosshairScale = 768;
			}
			else
			{
				crosshairScale = 1200;
			}
		}

		float scale;
		if( cl_scalecrosshair.GetBool() == false )
		{
			scale = 1.0f;
		}
		else
		{
			scale = (float)ScreenHeight() / (float)crosshairScale;
		}

		int iCrosshairDistance = (int)ceil( m_flCrosshairDistance * scale );

		int iBarSize = XRES(5) + (iCrosshairDistance - iDistance) / 2;

		iBarSize = max( 1, (int)( (float)iBarSize * scale ) );

		int iBarThickness = max( 1, (int)floor( scale + 0.5f ) );

		int	r, g, b;

		switch ( cl_crosshaircolor.GetInt() )
		{
			case 0 :	r = 50;		g = 250;	b = 50;		break;
			case 1 :	r = 250;	g = 50;		b = 50;		break;
			case 2 :	r = 50;		g = 50;		b = 250;	break;
			case 3 :	r = 250;	g = 250;	b = 50;		break;
			case 4 :	r = 50;		g = 250;	b = 250;	break;
			default :	r = 50;		g = 250;	b = 50;		break;
		}

		// if user is using nightvision, make the crosshair red.
		if (pPlayer->m_bNightVisionOn)
		{
			r = 50;
			g = 250;
			b = 50;
		}

		int alpha = clamp( cl_crosshairalpha.GetInt(), 0, 255 );
		vgui::surface()->DrawSetColor( r, g, b, alpha );

		if ( !m_iCrosshairTextureID )
		{
			CHudTexture *pTexture = HudIcons().GetIcon( "whiteAdditive" );
			if ( pTexture )
			{
				m_iCrosshairTextureID = pTexture->textureId;
			}
		}

		if ( !cl_crosshairusealpha.GetBool() )
		{
			vgui::surface()->DrawSetColor( r, g, b, 200 );
			vgui::surface()->DrawSetTexture( m_iCrosshairTextureID );
		}

		int iHalfScreenWidth = ScreenWidth() / 2;
		int iHalfScreenHeight = ScreenHeight() / 2;

		int iLeft		= iHalfScreenWidth - ( iCrosshairDistance + iBarSize );
		int iRight		= iHalfScreenWidth + iCrosshairDistance + iBarThickness;
		int iFarLeft	= iLeft + iBarSize;
		int iFarRight	= iRight + iBarSize;

		if ( !cl_crosshairusealpha.GetBool() && !pPlayer->m_bNightVisionOn)
		{
			// Additive crosshair
			vgui::surface()->DrawTexturedRect( iLeft, iHalfScreenHeight, iFarLeft, iHalfScreenHeight + iBarThickness );
			vgui::surface()->DrawTexturedRect( iRight, iHalfScreenHeight, iFarRight, iHalfScreenHeight + iBarThickness );
		}
		else
		{
			// Alpha-blended crosshair
			vgui::surface()->DrawFilledRect( iLeft, iHalfScreenHeight, iFarLeft, iHalfScreenHeight + iBarThickness );
			vgui::surface()->DrawFilledRect( iRight, iHalfScreenHeight, iFarRight, iHalfScreenHeight + iBarThickness );
		}

		int iTop		= iHalfScreenHeight - ( iCrosshairDistance + iBarSize );
		int iBottom		= iHalfScreenHeight + iCrosshairDistance + iBarThickness;
		int iFarTop		= iTop + iBarSize;
		int iFarBottom	= iBottom + iBarSize;

		if ( !cl_crosshairusealpha.GetBool() && !pPlayer->m_bNightVisionOn)
		{
			// Additive crosshair
			vgui::surface()->DrawTexturedRect( iHalfScreenWidth, iTop, iHalfScreenWidth + iBarThickness, iFarTop );
			vgui::surface()->DrawTexturedRect( iHalfScreenWidth, iBottom, iHalfScreenWidth + iBarThickness, iFarBottom );
		}
		else
		{
			// Alpha-blended crosshair
			vgui::surface()->DrawFilledRect( iHalfScreenWidth, iTop, iHalfScreenWidth + iBarThickness, iFarTop );
			vgui::surface()->DrawFilledRect( iHalfScreenWidth, iBottom, iHalfScreenWidth + iBarThickness, iFarBottom );
		}
#endif // !TERROR
	}


	void CWeaponCSBase::OnDataChanged( DataUpdateType_t type )
	{
		BaseClass::OnDataChanged( type );

		if ( GetPredictable() && !ShouldPredict() )
			ShutdownPredictable();
	}


	bool CWeaponCSBase::ShouldPredict()
	{
		if ( C_BasePlayer::IsLocalPlayer( GetOwner() ) )
			return true;

		return BaseClass::ShouldPredict();
	}

	bool CWeaponCSBase::ShouldDrawThisOrWorldModelClone( void )
	{
		if ( IsCarriedByLocalPlayer() )
			return false; // CS players have a shadow weapon that'll draw for them in thirdperson

		//TERROR
		CTerrorPlayer *pPlayer = ToTerrorPlayer( GetPlayerOwner() );
		if( pPlayer && pPlayer->GetTeamNumber() == TEAM_ZOMBIE )
			return false;// Don't draw zombie weapons held by other people.  //TODO Remove this when we have real art for zombie weapons?  Just trying to not draw knife for now.

		if ( pPlayer && pPlayer->GetPlayerAnimState()->ShouldHideWeapon() )
			return false; // Don't draw the active weapon while the anim state says not to

		if ( pPlayer && pPlayer->GetPlayerAnimState()->IsThrowingGrenade() )
			return false; // Don't draw the a weapon while we're throwing a grenade

		if ( pPlayer && pPlayer->ShouldHideWeapon() )
			return false;

		return BaseClass::ShouldDrawThisOrWorldModelClone();
	}

	void CWeaponCSBase::ProcessMuzzleFlashEvent()
	{
		// This is handled from the player's animstate, so it can match up to the beginning of the fire animation
	}
		
	void CWeaponCSBase::EjectBrass( void )
	{
		C_BasePlayer *owner = ToBasePlayer( GetOwner() );
		if ( !owner )
			return;

		DevWarning( "CWeaponCSBase::EjectBrass failed to eject brass!\n" );
	}

	int CWeaponCSBase::GetMuzzleAttachment( void )
	{
		return LookupAttachment( "muzzle_flash" );
	}

	int CWeaponCSBase::GetShellAttachment( void )
	{
		return LookupAttachment( "muzzle_flash" );
	}
	
#else		

	//-----------------------------------------------------------------------------
	// Purpose: Get the accuracy derived from weapon and player, and return it
	//-----------------------------------------------------------------------------
	const Vector& CWeaponCSBase::GetBulletSpread()
	{
		static Vector cone = VECTOR_CONE_8DEGREES;
		return cone;
	}

	//-----------------------------------------------------------------------------
	// Purpose: Match the anim speed to the weapon speed while crouching
	//-----------------------------------------------------------------------------
	float CWeaponCSBase::GetDefaultAnimSpeed()
	{
		return 1.0;
	}

	//-----------------------------------------------------------------------------
	// Purpose: Draw the laser rifle effect
	//-----------------------------------------------------------------------------
	void CWeaponCSBase::BulletWasFired( const Vector &vecStart, const Vector &vecEnd )
	{
	}


	bool CWeaponCSBase::ShouldRemoveOnRoundRestart()
	{
		if ( GetPlayerOwner() )
			return false;
		else
			return true;
	}


	//=========================================================
	// Materialize - make a CWeaponCSBase visible and tangible
	//=========================================================
	void CWeaponCSBase::Materialize()
	{
		if ( IsEffectActive( EF_NODRAW ) )
		{
			// changing from invisible state to visible.
			RemoveEffects( EF_NODRAW );
			DoMuzzleFlash();
		}

		AddSolidFlags( FSOLID_TRIGGER );

		//SetTouch( &CWeaponCSBase::DefaultTouch );

		SetThink( NULL );

	}

	//=========================================================
	// AttemptToMaterialize - the item is trying to rematerialize,
	// should it do so now or wait longer?
	//=========================================================
	void CWeaponCSBase::AttemptToMaterialize()
	{
		float time = g_pGameRules->FlWeaponTryRespawn( this );

		if ( time == 0 )
		{
			Materialize();
			return;
		}

		SetNextThink( gpGlobals->curtime + time );
	}

	//=========================================================
	// TERROR:
	//=========================================================
	void CWeaponCSBase::FlagForRemoval( void )
	{
		if ( GetPlayerOwner() )
		{
			return;
		}

		SetNextThink( 1.0f );
		SetThink( &CWeaponCSBase::RemovalThink );
	}

	//=========================================================
	// TERROR:
	//=========================================================
	void CWeaponCSBase::RemovalThink( void )
	{
		if ( GetPlayerOwner() )
		{
			SetThink( NULL );
			return;
		}

		if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( WorldSpaceCenter(), TEAM_SURVIVOR ) )
		{
			UTIL_Remove( this );
		}
		else
		{
			SetNextThink( 1.0f );
		}
	}

	//=========================================================
	// CheckRespawn - a player is taking this weapon, should 
	// it respawn?
	//=========================================================
	void CWeaponCSBase::CheckRespawn()
	{
		//GOOSEMAN : Do not respawn weapons!
		return;
	}

		
	//=========================================================
	// Respawn- this item is already in the world, but it is
	// invisible and intangible. Make it visible and tangible.
	//=========================================================
	CBaseEntity* CWeaponCSBase::Respawn()
	{
		// make a copy of this weapon that is invisible and inaccessible to players (no touch function). The weapon spawn/respawn code
		// will decide when to make the weapon visible and touchable.
		CBaseEntity *pNewWeapon = CBaseEntity::Create( GetClassname(), g_pGameRules->VecWeaponRespawnSpot( this ), GetAbsAngles(), GetOwner() );

		if ( pNewWeapon )
		{
			pNewWeapon->AddEffects( EF_NODRAW );// invisible for now
			pNewWeapon->SetTouch( NULL );// no touch
			pNewWeapon->SetThink( &CWeaponCSBase::AttemptToMaterialize );

			UTIL_DropToFloor( this, MASK_SOLID );

			// not a typo! We want to know when the weapon the player just picked up should respawn! This new entity we created is the replacement,
			// but when it should respawn is based on conditions belonging to the weapon that was taken.
			pNewWeapon->SetNextThink( gpGlobals->curtime + g_pGameRules->FlWeaponRespawnTime( this ) );
		}
		else
		{
			Msg( "Respawn failed to create %s!\n", GetClassname() );
		}

		return pNewWeapon;
	}

	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	void CWeaponCSBase::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
	{
		CBasePlayer *pPlayer = ToBasePlayer( pActivator );

		if ( pPlayer )
		{
			pPlayer->BumpWeapon( this );	// TERROR: don't call Weapon_Equip directly
		}
	}

	bool CWeaponCSBase::Reload()
	{
		CCSPlayer *pPlayer = GetPlayerOwner();
		if ( !pPlayer )
			return false;

		pPlayer->m_iShotsFired = 0;

		bool retval = BaseClass::Reload();

#ifdef CLIENT_DLL
		if (retval)
		{
			m_bInReloadAnimation = true;
		}
#endif

		return retval;
	}

	void CWeaponCSBase::Spawn()
	{
		BaseClass::Spawn();

		// Override the bloat that our base class sets as it's a little bit bigger than we want.
		// If it's too big, you drop a weapon and its box is so big that you're still touching it
		// when it falls and you pick it up again right away.
		CollisionProp()->UseTriggerBounds( true, 0.5f );	// TERROR: shrinking the bounds

		// Set this here to allow players to shoot dropped weapons
		SetCollisionGroup( COLLISION_GROUP_WEAPON );
		
		// TERROR: Hack double ammo
		SetExtraAmmoCount( TerrorAmmoMultiplier.GetInt()*m_iDefaultExtraAmmo );	//Start with no additional ammo

		m_nextPrevOwnerTouchTime = 0.0;
		m_prevOwner = NULL;

#ifdef CLIENT_DLL
		m_bInReloadAnimation = false;
#endif
	}
	
	bool CWeaponCSBase::DefaultReload( int iClipSize1, int iClipSize2, int iActivity )
	{
		if ( BaseClass::DefaultReload( iClipSize1, iClipSize2, iActivity ) )
		{
			// TERROR
			CCSPlayer *owner = GetPlayerOwner();
			if ( owner )
			{
				owner->OnReloadStart( false, m_iClip1, false );
			}
			SendReloadEvents();
			return true;
		}
		else
		{
			return false;
		}
	}

	void CWeaponCSBase::SendReloadEvents()
	{
		return;

		CCSPlayer *pPlayer = dynamic_cast< CCSPlayer* >( GetOwner() );
		if ( !pPlayer )
			return;

		// Send a message to any clients that have this entity to play the reload.
		CPASFilter filter( pPlayer->GetAbsOrigin() );
		filter.RemoveRecipient( pPlayer );

		// ReloadEffect tells other players to look at the viewmodel reload sequence and queue up sounds from that
		UserMessageBegin( filter, "ReloadEffect" );
			WRITE_SHORT( pPlayer->entindex() );
		MessageEnd();

		// Make the player play his reload animation.
		pPlayer->DoAnimationEvent( PLAYERANIMEVENT_RELOAD );
	}

#endif


bool CWeaponCSBase::DefaultPistolReload()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if (pPlayer->GetAmmoCount( GetPrimaryAmmoType() ) <= 0)
		return true;

	if ( !DefaultReload( GetCSWpnData().iDefaultClip1, 0, ACT_VM_RELOAD ) )
		return false;

	pPlayer->m_iShotsFired = 0;

#ifdef CLIENT_DLL
	m_bInReloadAnimation = true;
#endif

	return true;
}

bool CWeaponCSBase::IsUseable()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( Clip1() <= 0 )
	{
		if ( pPlayer->GetAmmoCount( GetPrimaryAmmoType() ) <= 0 && GetMaxClip1() != -1 )			
		{
			// clip is empty (or nonexistant) and the player has no more ammo of this type. 
			return false;
		}
	}

	return true;
}


#if defined( CLIENT_DLL )

	float	g_lateralBob = 0;
	float	g_verticalBob = 0;

	static ConVar	cl_bobcycle( "cl_bobcycle","0.8", FCVAR_CHEAT );
	static ConVar	cl_bob( "cl_bob","0.002", FCVAR_CHEAT );
	static ConVar	cl_bobup( "cl_bobup","0.5", FCVAR_CHEAT );
	
	//-----------------------------------------------------------------------------
	// Purpose: 
	// Output : float
	//-----------------------------------------------------------------------------
	float CWeaponCSBase::CalcViewmodelBob( void )
	{
		static	float bobtime;
		static	float lastbobtime;
		static  float lastspeed;
		float	cycle;
		
		CBasePlayer *player = ToBasePlayer( GetOwner() );
		//Assert( player );

		//NOTENOTE: For now, let this cycle continue when in the air, because it snaps badly without it

		if ( ( !gpGlobals->frametime ) || 
			 ( player == NULL ) ||
			 ( cl_bobcycle.GetFloat() <= 0.0f ) ||
			 ( cl_bobup.GetFloat() <= 0.0f ) ||
			 ( cl_bobup.GetFloat() >= 1.0f ) )
		{
			//NOTENOTE: We don't use this return value in our case (need to restructure the calculation function setup!)
			return 0.0f;// just use old value
		}

		//Find the speed of the player
		float speed = player->GetLocalVelocity().Length2D();
		float flmaxSpeedDelta = MAX( 0, (gpGlobals->curtime - lastbobtime) * 320.0f );

		// don't allow too big speed changes
		speed = clamp( speed, lastspeed-flmaxSpeedDelta, lastspeed+flmaxSpeedDelta );
		speed = clamp( speed, -320, 320 );

		lastspeed = speed;

		//FIXME: This maximum speed value must come from the server.
		//		 MaxSpeed() is not sufficient for dealing with sprinting - jdw

		

		float bob_offset = RemapVal( speed, 0, 320, 0.0f, 1.0f );
		
		bobtime += ( gpGlobals->curtime - lastbobtime ) * bob_offset;
		lastbobtime = gpGlobals->curtime;

		//Calculate the vertical bob
		cycle = bobtime - (int)(bobtime/cl_bobcycle.GetFloat())*cl_bobcycle.GetFloat();
		cycle /= cl_bobcycle.GetFloat();

		if ( cycle < cl_bobup.GetFloat() )
		{
			cycle = M_PI * cycle / cl_bobup.GetFloat();
		}
		else
		{
			cycle = M_PI + M_PI*(cycle-cl_bobup.GetFloat())/(1.0 - cl_bobup.GetFloat());
		}
		
		g_verticalBob = speed*0.005f;
		g_verticalBob = g_verticalBob*0.3 + g_verticalBob*0.7*sin(cycle);

		g_verticalBob = clamp( g_verticalBob, -7.0f, 4.0f );

		//Calculate the lateral bob
		cycle = bobtime - (int)(bobtime/cl_bobcycle.GetFloat()*2)*cl_bobcycle.GetFloat()*2;
		cycle /= cl_bobcycle.GetFloat()*2;

		if ( cycle < cl_bobup.GetFloat() )
		{
			cycle = M_PI * cycle / cl_bobup.GetFloat();
		}
		else
		{
			cycle = M_PI + M_PI*(cycle-cl_bobup.GetFloat())/(1.0 - cl_bobup.GetFloat());
		}

		g_lateralBob = speed*0.005f;
		g_lateralBob = g_lateralBob*0.3 + g_lateralBob*0.7*sin(cycle);
		g_lateralBob = clamp( g_lateralBob, -7.0f, 4.0f );
		
		//NOTENOTE: We don't use this return value in our case (need to restructure the calculation function setup!)
		return 0.0f;

	}

	//-----------------------------------------------------------------------------
	// Purpose: 
	// Input  : &origin - 
	//			&angles - 
	//			viewmodelindex - 
	//-----------------------------------------------------------------------------
	void CWeaponCSBase::AddViewmodelBob( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles )
	{
		Vector	forward, right;
		AngleVectors( angles, &forward, &right, NULL );

		CalcViewmodelBob();

		// Apply bob, but scaled down to 40%
		VectorMA( origin, g_verticalBob * 0.4f, forward, origin );
		
		// Z bob a bit more
		origin[2] += g_verticalBob * 0.1f;
		
		// bob the angles
		angles[ ROLL ]	+= g_verticalBob * 0.5f;
		angles[ PITCH ]	-= g_verticalBob * 0.4f;

		angles[ YAW ]	-= g_lateralBob  * 0.3f;

	//	VectorMA( origin, g_lateralBob * 0.2f, right, origin );
	}

#else

	void CWeaponCSBase::AddViewmodelBob( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles )
	{

	}

	float CWeaponCSBase::CalcViewmodelBob( void )
	{
		return 0.0f;
	}

#endif

#ifndef CLIENT_DLL
bool CWeaponCSBase::PhysicsSplash( const Vector &centerPoint, const Vector &normal, float rawSpeed, float scaledSpeed )
{
	if ( rawSpeed > 20 )
	{

		float size = 4.0f;
		if ( !IsPistol() )
			size += 2.0f;

		// adjust splash size based on speed
		size += RemapValClamped( rawSpeed, 0, 400, 0, 3 );

		CEffectData	data;
 		data.m_vOrigin = centerPoint;
		data.m_vNormal = normal;
		data.m_flScale = random->RandomFloat( size, size + 1.0f );

		if ( GetWaterType() & CONTENTS_SLIME )
		{
			data.m_fFlags |= FX_WATER_IN_SLIME;
		}

		DispatchEffect( "gunshotsplash", data );

		return true;
	}

	return false;
}
#endif // !CLIENT_DLL

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pPicker - 
//-----------------------------------------------------------------------------
void CWeaponCSBase::OnPickedUp( CBaseCombatCharacter *pNewOwner )
{
#if !defined( CLIENT_DLL )
	RemoveEffects( EF_ITEM_BLINK );

	if( pNewOwner->IsPlayer() && pNewOwner->IsAlive() )
	{
		// Play the pickup sound for 1st-person observers
		CRecipientFilter filter;
		for ( int i=0; i<gpGlobals->maxClients; ++i )
		{
			CBasePlayer *player = UTIL_PlayerByIndex(i+1);
			if ( player && !player->IsAlive() && player->GetObserverMode() == OBS_MODE_IN_EYE )
			{
				filter.AddRecipient( player );
			}
		}
		if ( filter.GetRecipientCount() )
		{
			CBaseEntity::EmitSound( filter, pNewOwner->entindex(), "Player.PickupWeapon" );
		}

		// Robin: We don't want to delete weapons the player has picked up, so 
		// clear the name of the weapon. This prevents wildcards that are meant 
		// to find NPCs finding weapons dropped by the NPCs as well.
		SetName( NULL_STRING );
	}

	// Someone picked me up, so make it so that I can't be removed.
	SetRemoveable( false );
#endif
}

bool CWeaponCSBase::CanWeaponBeAbsorbedBySpawn( void ) const
{
	return ( GetSlot() == WEAPON_SLOT_PRIMARY || GetSlot() == WEAPON_SLOT_GRENADES || GetWeaponType() == WEAPONTYPE_PISTOL );
}