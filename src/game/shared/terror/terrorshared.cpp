// TerrorShared.cpp
// Data types and declarations for survival horror game
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "terrorshared.h"
#ifdef CLIENT_DLL
	#include "clientterrorplayer.h"
	#include "datacache/imdlcache.h"
	#include <vgui/ilocalize.h>
	#include "fmtstr.h"
#else
	#include "terrorplayer.h"
	#include "zombiebot/infected/infected.h"
	#include "nextbot.h"
	#include "props.h"
	#include "util.h"
#endif

#include "terrorgamerules.h"

#include <ctype.h>

#include "terrorgamerules.h"

#include "weapons/terrorweapon.h"
#include "weapons/terrorgun.h"
#include "terrorammodef.h"

#include "weapons/meleeweaponinfo.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar z_infected_damage_cutouts( "z_infected_damage_cutouts", "1", FCVAR_REPLICATED );
ConVar z_infected_tinting( "z_infected_tinting", "1", FCVAR_REPLICATED );

// Convars used to control Realism mode
ConVar sv_disable_glow_survivors( "sv_disable_glow_survivors", "0", FCVAR_REPLICATED, "Disable glows around Survivors." );
ConVar sv_disable_glow_faritems( "sv_disable_glow_faritems", "0", FCVAR_REPLICATED, "Disable glows around items that are too far away to pickup." );
#ifdef GAME_DLL
ConVar sv_gameinstructor_disable( "sv_gameinstructor_disable", "0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY, "Force all clients to disable their game instructors." );
#endif

ConVar z_gun_swing_vs_cooldown( "z_gun_swing_vs_cooldown", "1.0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar z_gun_swing_vs_min_penalty( "z_gun_swing_vs_min_penalty", "3", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar z_gun_swing_vs_max_penalty( "z_gun_swing_vs_max_penalty", "6", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar z_gun_swing_vs_amt_penalty( "z_gun_swing_vs_amt_penalty", "1.0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar z_gun_swing_vs_restore_time( "z_gun_swing_vs_restore_time", "4.0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );

ConVar z_gun_swing_coop_min_penalty( "z_gun_swing_coop_min_penalty", "5", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar z_gun_swing_coop_max_penalty( "z_gun_swing_coop_max_penalty", "8", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );

bool IsASurvivorTeam( int iTeam )
{
	return ( iTeam == TEAM_SURVIVOR || iTeam == TEAM_L4D1_SURVIVOR );
}

//----------------------------------------------------------------------------------------------------
sFallenAttachment gFallenAttachmentInfo[MAX_FALLEN_ITEMS] =
{
	{
		"models/w_models/weapons/w_eq_molotov.mdl",
		"models/infected/cim_fallen_survivor_pocket02.mdl",
		"molotov",
		WEAPON_MOLOTOV
	},
	{
		"models/w_models/Weapons/w_eq_pipebomb.mdl",
		"models/infected/cim_fallen_survivor_pocket01.mdl",
		"pipebomb",
		WEAPON_PIPE_BOMB
	},
	{
		"models/w_models/Weapons/w_eq_painpills.mdl",
		"models/infected/cim_fallen_survivor_pocket03.mdl",
		"pills",
		WEAPON_PAIN_PILLS
	},
	{
		"models/w_models/Weapons/w_eq_medkit.mdl",
		"",
		"medkit",
		WEAPON_FIRST_AID_KIT
	}
};

sFallenAttachment gCEDAGuyAttachmentInfo[MAX_CEDAGUY_ITEMS] =
{
	{
		"models/w_models/Weapons/w_eq_bile_flask.mdl",
		"",
		"grenade",
		WEAPON_VOMITJAR
	}
};

sFallenAttachment gRiotControlAttachmentInfo[MAX_RIOT_CONTROL_ITEMS] =
{
	{
		"models/weapons/melee/w_tonfa.mdl",
		"",
		"baton",
		WEAPON_MELEE
	}
};

//----------------------------------------------------------------------------------------------------
static const char *sDifficultyStrings[ DIFFICULTY_MAX ] =
{
	"Easy",
	"Normal",
	"Hard",
	"Impossible"
};

//----------------------------------------------------------------------------------------------------
const char *GetDifficultyDisplayString( DifficultyType difficulty )
{
	switch ( difficulty )
	{
	case DIFFICULTY_EASY:
		return "#L4D_DifficultyEasy";
	case DIFFICULTY_NORMAL:
		return "#L4D_DifficultyNormal";
	case DIFFICULTY_HARD:
		return "#L4D_DifficultyHard";
	case DIFFICULTY_IMPOSSIBLE:
		return "#L4D_DifficultyImpossible";
	}

	return "Unknown";
}

//----------------------------------------------------------------------------------------------------
const char *GetDifficultyString( DifficultyType difficulty )
{
	if ( difficulty >= 0 && difficulty < DIFFICULTY_MAX )
	{
		return sDifficultyStrings[ difficulty ];
	}

	return "Unknown";
}

//----------------------------------------------------------------------------------------------------
DifficultyType GetDifficultyFromString( const char *s )
{
	for ( int i = 0; i < DIFFICULTY_MAX; ++i )
	{
		if ( FStrEq( s, sDifficultyStrings[i] ) )
		{
			return static_cast< DifficultyType >( i );
		}
	}

	return DIFFICULTY_NORMAL;
}

//----------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
static DifficultyType s_difficulty = DIFFICULTY_NORMAL;
static void DifficultyChanged( IConVar *var, const char *pOldValue, float flOldValue )
{
	ConVarRef c( var );

	const char *pNewValue = c.GetString();
	DifficultyType newDifficulty = GetDifficultyFromString( pNewValue );
	DifficultyType oldDifficulty = s_difficulty;

	// Slam to normal if not configurable
	if ( newDifficulty != DIFFICULTY_NORMAL && !CTerrorGameRules::HasConfigurableDifficultySetting() )
	{
		newDifficulty = DIFFICULTY_NORMAL;
	}
	
	if ( newDifficulty == oldDifficulty )
	{
		return;
	}

	s_difficulty = newDifficulty;

	if ( gameeventmanager )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "difficulty_changed" );
		if ( event )
		{
			event->SetInt( "newDifficulty", newDifficulty );
			event->SetInt( "oldDifficulty", oldDifficulty );
			event->SetString( "strDifficulty", GetDifficultyString( newDifficulty ) );
			gameeventmanager->FireEvent( event );
		}
	}

	c.SetValue( GetDifficultyString( newDifficulty ) );
}
#endif // GAME_DLL

ConVar ZombieDifficulty( "z_difficulty", "Normal", FCVAR_REPLICATED | FCVAR_RELEASE, "Difficulty of the current game (Easy, Normal, Hard, Impossible)", false, 0.0f, false, 0.0f
#ifdef GAME_DLL
						 , DifficultyChanged 
#endif // GAME_DLL
						 );

//----------------------------------------------------------------------------------------------------
DifficultyType GetDifficulty( void )
{
#ifdef GAME_DLL
	return s_difficulty;
#else
	return GetDifficultyFromString( ZombieDifficulty.GetString() );
#endif
}

//----------------------------------------------------------------------------------------------------
const Vector& GetIncapacitatedMins( void )
{
	static Vector s_incapMins( -36, -36, 0 );
	return s_incapMins;
}


//----------------------------------------------------------------------------------------------------
const Vector& GetIncapacitatedMaxs( void )
{
	static Vector s_incapMaxs( 36, 36, 55 );
	return s_incapMaxs;
}


//----------------------------------------------------------------------------------------------------
const char *ZombieClassName( ZombieClassType zombieClass )
{
	static const char *classNames[NUM_ZOMBIE_CLASSES] =
	{
		ZOMBIE_NAME_NORMAL,
		ZOMBIE_NAME_SMOKER,
		ZOMBIE_NAME_BOOMER,
		ZOMBIE_NAME_HUNTER,
		ZOMBIE_NAME_SPITTER,
		ZOMBIE_NAME_JOCKEY,
		ZOMBIE_NAME_CHARGER,
		ZOMBIE_NAME_WITCH,
		ZOMBIE_NAME_TANK,
	};

	COMPILE_TIME_ASSERT( ARRAYSIZE(classNames) == NUM_ZOMBIE_CLASSES );

	if ( zombieClass < 0 || zombieClass >= NUM_ZOMBIE_CLASSES )
	{
		zombieClass = ZOMBIE_NORMAL;
	}

	return classNames[ zombieClass ];
}


//----------------------------------------------------------------------------------------------------
const char *ZombieClassLocalizedName( ZombieClassType zombieClass )
{
	switch( zombieClass )
	{
	case ZOMBIE_TANK:		return "#L4D_class_tank_name";
	case ZOMBIE_BOOMER:		return "#L4D_class_boomer_name";
	case ZOMBIE_SMOKER:		return "#L4D_class_smoker_name";
	case ZOMBIE_WITCH:		return "#L4D_class_witch_name";
	case ZOMBIE_HUNTER:		return "#L4D_class_hunter_name";
	case ZOMBIE_SPITTER:	return "#L4D_class_spitter_name";
	case ZOMBIE_JOCKEY:		return "#L4D_class_jockey_name";
	case ZOMBIE_CHARGER:	return "#L4D_class_charger_name";
	default:				return ZOMBIE_NAME_NORMAL;
	}
}


//----------------------------------------------------------------------------------------------------
ZombieClassType GetZombieClassFromName( const char *name )
{
	if ( !Q_stricmp( "Tank", name ) )
	{
		return ZOMBIE_TANK;
	}
	if ( !Q_stricmp( "Spitter", name ) )
	{
		return ZOMBIE_SPITTER;
	}
	if ( !Q_stricmp( "Hunter", name ) )
	{
		return ZOMBIE_HUNTER;
	}
	if ( !Q_stricmp( "Infected", name ) )
	{
		return ZOMBIE_NORMAL;
	}
	if ( !Q_stricmp( "Witch", name ) )
	{
		return ZOMBIE_WITCH;
	}
	if ( !Q_stricmp( "Boomer", name ) || !Q_stricmp( "Exploding", name ) )
	{
		return ZOMBIE_BOOMER;
	}
	if ( !Q_stricmp( "Smoker", name ) || !Q_stricmp( "Gas", name ) )
	{
		return ZOMBIE_SMOKER;
	}
	if ( !Q_stricmp( "Charger", name ) )
	{
		return ZOMBIE_CHARGER;
	}
	if ( !Q_stricmp( "Jockey", name ) )
	{
		return ZOMBIE_JOCKEY;
	}

	return NUM_ZOMBIE_CLASSES;
}


//--------------------------------------------------------------------------------------------------------
bool IsZombieClassHumanControlable( ZombieClassType zombieClass )
{
	switch( zombieClass )
	{
		case ZOMBIE_TANK:		return true;
		case ZOMBIE_BOOMER:		return true;
		case ZOMBIE_SMOKER:		return true;
		case ZOMBIE_HUNTER:		return true;
		case ZOMBIE_JOCKEY:		return true;
		case ZOMBIE_SPITTER:	return true;
		case ZOMBIE_CHARGER:	return true;
		default:				return false;
	}
}


//--------------------------------------------------------------------------------------------------------
// Whether playing L4D1 or L4D2 survivors, the the inner-workings of the code always use the
// L4D2 character, and only the visual representation of the models, skins, names, etc. are converted to
// the L4D1 characters.  It's up to the calling code to know which result it's looking for, the internal
// representation or the external representation. It's not necessary to know whether the input is internal
// or external, as long as you know which one the result should be.
//--------------------------------------------------------------------------------------------------------
SurvivorCharacterType ConvertToInternalCharacter( SurvivorCharacterType iCharacter )
{
	if ( CTerrorGameRules::FastGetSurvivorSet() == L4D1_SURVIVORS )
	{
		switch( iCharacter )
		{
			case SURVIVOR_NAMVET:		return SURVIVOR_GAMBLER;
			case SURVIVOR_TEENGIRL:		return SURVIVOR_PRODUCER;
			case SURVIVOR_MANAGER:		return SURVIVOR_COACH;
			case SURVIVOR_BIKER:		return SURVIVOR_MECHANIC;
		}
	}
	return iCharacter;
}

//--------------------------------------------------------------------------------------------------------
// See ConvertToInternalCharacter() comment above
//--------------------------------------------------------------------------------------------------------
SurvivorCharacterType ConvertToExternalCharacter( SurvivorCharacterType iCharacter )
{
	if ( CTerrorGameRules::FastGetSurvivorSet() == L4D1_SURVIVORS )
	{
		switch( iCharacter )
		{
		case SURVIVOR_GAMBLER:		return SURVIVOR_NAMVET;
		case SURVIVOR_PRODUCER:		return SURVIVOR_TEENGIRL;
		case SURVIVOR_COACH:		return SURVIVOR_MANAGER;
		case SURVIVOR_MECHANIC:		return SURVIVOR_BIKER;
		}
	}
	return iCharacter;
}


//--------------------------------------------------------------------------------------------------------
const char *SurvivorCharacterLocalizedDisplayName( SurvivorCharacterType survivorCharacter )
{
	switch( ConvertToExternalCharacter( survivorCharacter ) )
	{
	case SURVIVOR_GAMBLER:		return "#L4D360UI_Gambler";
	case SURVIVOR_PRODUCER:		return "#L4D360UI_Producer";
	case SURVIVOR_COACH:		return "#L4D360UI_Coach";
	case SURVIVOR_MECHANIC:		return "#L4D360UI_Mechanic";

	case SURVIVOR_NAMVET:		return "#L4D360UI_NamVet";
	case SURVIVOR_TEENGIRL:		return "#L4D360UI_TeenGirl";
	case SURVIVOR_BIKER:		return "#L4D360UI_Biker";
	case SURVIVOR_MANAGER:		return "#L4D360UI_Manager";

	default:					return "Survivor";
	}
}


//--------------------------------------------------------------------------------------------------------
const char *SurvivorCharacterDisplayName( SurvivorCharacterType survivorCharacter )
{
	switch( ConvertToExternalCharacter( survivorCharacter ) )
	{
	case SURVIVOR_GAMBLER:		return "Nick";
	case SURVIVOR_PRODUCER:		return "Rochelle";
	case SURVIVOR_COACH:		return "Coach";
	case SURVIVOR_MECHANIC:		return "Ellis";

	case SURVIVOR_NAMVET:		return "Bill";
	case SURVIVOR_TEENGIRL:		return "Zoey";
	case SURVIVOR_BIKER:		return "Francis";
	case SURVIVOR_MANAGER:		return "Louis";

	default:					return "Survivor";
	}
}

//--------------------------------------------------------------------------------------------------------
const char *SurvivorCharacterName( SurvivorCharacterType survivorCharacter )
{
	switch( ConvertToExternalCharacter( survivorCharacter ) )
	{
	case SURVIVOR_GAMBLER:		return "Gambler";
	case SURVIVOR_PRODUCER:		return "Producer";
	case SURVIVOR_COACH:		return "Coach";
	case SURVIVOR_MECHANIC:		return "Mechanic";

	case SURVIVOR_NAMVET:		return "NamVet";
	case SURVIVOR_TEENGIRL:		return "TeenGirl";
	case SURVIVOR_BIKER:		return "Biker";
	case SURVIVOR_MANAGER:		return "Manager";

	default:					return "Unknown";
	}
}


//----------------------------------------------------------------------------------------------------
SurvivorCharacterType GetCharacterFromName( const char *name )
{
	if ( !Q_stricmp( "Coach", name ) )
	{
		return SURVIVOR_COACH;
	}
	if ( !Q_stricmp( "Mechanic", name ) || !Q_stricmp( "Ellis", name ) )
	{
		return SURVIVOR_MECHANIC;
	}
	if ( !Q_stricmp( "Gambler", name ) || !Q_stricmp( "Nick", name ) )
	{
		return SURVIVOR_GAMBLER;
	}
	if ( !Q_stricmp( "Producer", name ) || !Q_stricmp( "Rochelle", name ) )
	{
		return SURVIVOR_PRODUCER;
	}
	if ( !Q_stricmp( "NamVet", name ) || !Q_stricmp( "Bill", name ) )
	{
		return SURVIVOR_NAMVET;
	}
	if ( !Q_stricmp( "TeenGirl", name ) || !Q_stricmp( "Zoey", name ) || !Q_stricmp( "TeenAngst", name ) )
	{
		return SURVIVOR_TEENGIRL;
	}
	if ( !Q_stricmp( "Biker", name ) || !Q_stricmp( "Francis", name ) )
	{
		return SURVIVOR_BIKER;
	}
	if ( !Q_stricmp( "Manager", name ) || !Q_stricmp( "Louis", name ) )
	{
		return SURVIVOR_MANAGER;
	}
	
	return INVALID_SURVIVOR_CHARACTER;
}

float GetCharacterScale( SurvivorCharacterType survivorCharacter )
{
	switch ( ConvertToExternalCharacter( survivorCharacter ) )
	{
		case SURVIVOR_COACH:	return 1.05f;
		case SURVIVOR_PRODUCER: return 0.888f;
		case SURVIVOR_MECHANIC: return 0.955f;

		case SURVIVOR_TEENGIRL: return 0.888f;
	}

	return 1.0f;
}

//--------------------------------------------------------------------------------------------------------
const char *GetCharacterImage( SurvivorCharacterType iCharacter )
{		
	switch( ConvertToExternalCharacter( iCharacter ) )
	{
		case SURVIVOR_GAMBLER:		return "s_panel_gambler";
		case SURVIVOR_COACH:		return "s_panel_coach";
		case SURVIVOR_MECHANIC:		return "s_panel_mechanic";
		case SURVIVOR_PRODUCER:		return "s_panel_producer";

		case SURVIVOR_NAMVET:		return "s_panel_namvet";
		case SURVIVOR_TEENGIRL:		return "s_panel_teenangst";
		case SURVIVOR_BIKER:		return "s_panel_biker";
		case SURVIVOR_MANAGER:		return "s_panel_manager";
	}

	Assert( 0 );

	return "";
}

//--------------------------------------------------------------------------------------------------------
const char *GetCharacterIncapacitatedImage( SurvivorCharacterType iCharacter )
{
	switch( ConvertToExternalCharacter( iCharacter ) )
	{
		case SURVIVOR_GAMBLER:		return "s_panel_gambler_incap";
		case SURVIVOR_COACH:		return "s_panel_coach_incap";
		case SURVIVOR_MECHANIC:		return "s_panel_mechanic_incap";
		case SURVIVOR_PRODUCER:		return "s_panel_producer_incap";

		case SURVIVOR_NAMVET:		return "s_panel_namvet_incap";
		case SURVIVOR_TEENGIRL:		return "s_panel_teenangst_incap";
		case SURVIVOR_BIKER:		return "s_panel_biker_incap";
		case SURVIVOR_MANAGER:		return "s_panel_manager_incap";
	}

	Assert( 0 );

	return "";

}


//--------------------------------------------------------------------------------------------------------
Color g_ColorSurvivor( 138, 182, 220, 255 );
Color g_ColorZombie( 209, 21, 24, 255 );

#ifdef CLIENT_DLL
// Color iteration
static void ColorChangeCallback( IConVar *var, const char *oldString, float oldFloat )
{
	ConVarRef colorVar( var->GetName() );

	// Xbox compiler needs these to be in this explicit form
	// likely due to sscanf expecting word aligned boundaries
	int r, g, b;
	sscanf( colorVar.GetString(), "%d %d %d", &r, &g, &b );

	Color *color = &g_ColorSurvivor;
	if ( FStrEq( var->GetName(), "cl_color_zombie" ) )
	{
		color = &g_ColorZombie;
	}
	(*color)[0] = r;
	(*color)[1] = g;
	(*color)[2] = b;
}
static ConVar SurvivorColor( "cl_color_survivor", "138 182 220", FCVAR_NONE, "", ColorChangeCallback );
static ConVar ZombieColor( "cl_color_zombie", "209 199 151", FCVAR_NONE, "", ColorChangeCallback );
#endif

//--------------------------------------------------------------------------------------------------------
Color GetClientColor( CTerrorPlayer *player )
{
	if ( !player || !player->IsOnASurvivorTeam() )
	{
		return g_ColorZombie;
	}

	return g_ColorSurvivor;
}


//----------------------------------------------------------------------------------------------------
bool CTraceFilterNoIncapacitated::ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
{
	if ( !CTraceFilterSimple::ShouldHitEntity( pHandleEntity, contentsMask ) )
		return false;

	CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
	if ( !pEntity->IsPlayer() )
		return true;

	CTerrorPlayer *player = ToTerrorPlayer( pEntity );
	if ( !player || !player->IsOnASurvivorTeam() )
		return true;

	if ( player->IsIncapacitatedRevivable() )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool CTraceFilterSimpleListNoGhosts::ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
{
	if ( CTraceFilterSimpleList::ShouldHitEntity( pHandleEntity, contentsMask ) )
	{
		CTerrorPlayer *player = ToTerrorPlayer( EntityFromEntityHandle( pHandleEntity ) );
		if ( player )
		{
			if ( player->IsGhost() )
				return false;
		}

		return true;
	}

	return false;
}


//----------------------------------------------------------------------------------------------------
const char *GetMissionName( void )
{
	static char missionName[MAX_MAP_NAME];

#ifdef CLIENT_DLL
	char mapName[MAX_MAP_NAME];
	V_FileBase( engine->GetLevelName(), mapName, sizeof(mapName) );
#else
	const char *mapName = STRING( gpGlobals->mapname );
#endif

	V_strncpy( missionName, mapName, sizeof(missionName) );
	int len = V_strlen( missionName );
	if ( len > 3 )
	{
		// Eat possible trailing char
		if ( V_isalpha( missionName[len-1] ) )
		{
			missionName[len-1] = '\0';
			--len;
		}

		// Eat trailing digit
		if ( V_isdigit( missionName[len-1] ) )
		{
			missionName[len-1] = '\0';
			--len;
		}
		else
		{
			Assert( false );
			V_strncpy( missionName, mapName, sizeof(missionName) );
			return missionName;
		}

		// Eat trailing digit
		if ( V_isdigit( missionName[len-1] ) )
		{
			missionName[len-1] = '\0';
			--len;
		}
		else
		{
			Assert( false );
		}
	}

	return missionName;
}

//--------------------------------------------------------------------------------------------------------
const tokenset_t< SurvivorUpgradeType > s_upgradeNames[] =
{
	{ "INCENDIARY_AMMO", UPGRADE_WEAPON_INCENDIARY_AMMO },							
	{ "EXPLOSIVE_AMMO", UPGRADE_WEAPON_EXPLOSIVE_AMMO },											
	{ "LASER_SIGHT", UPGRADE_WEAPON_LASER_SIGHT },													
	//{ "AMMO_CAPACITY", UPGRADE_WEAPON_AMMO_CAPACITY },
	{ NULL, UPGRADE_NONE }
};

//--------------------------------------------------------------------------------------------------------
/**
 * Given an upgrade, return it as a printable string
 */
const char *UpgradeToString( SurvivorUpgradeType upgrade )
{
	return s_upgradeNames->GetNameByToken( upgrade );
}

//--------------------------------------------------------------------------------------------------------
/**
 * Given a string, return the upgrade enum it describes
 */
SurvivorUpgradeType StringToUpgrade( const char *string )
{
	return s_upgradeNames->GetTokenI( string  );
}

#define MUTEX_AMMO	1

//---------------------------------------------------------
//---------------------------------------------------------

#ifdef GAME_DLL

//---------------------------------------------------------
bool CanHaveUpgradedAmmo( CTerrorWeapon *pWeapon )
{
	if( !pWeapon->UsesPrimaryAmmo() || !pWeapon->UsesClipsForAmmo1() )
	{
		return false;
	}

	return true;
}

//---------------------------------------------------------
bool CanHaveWeaponUpgrade( CTerrorWeapon *pWeapon )
{
	Assert( pWeapon->GetSlot() == WEAPON_SLOT_PRIMARY );
	Assert( pWeapon->UsesPrimaryAmmo() );

	return true;
}

//---------------------------------------------------------
void OnStartUpgradedAmmo( CTerrorWeapon *pWeapon, SurvivorUpgradeType upgrade )
{
	// Adding upgraded ammo passes checks that we use primary ammo in clips, in CanHaveUpgradedAmmo

	CBaseCombatCharacter *pOwner = pWeapon->GetOwner();
	if ( !pOwner )
		return;

	// Different behavior for this gun as it has no reserve ammo.
	// Convert all existing ammo into upgraded and be done.
	if ( pWeapon->GetWeaponID() == WEAPON_RIFLE_M60 )
	{
		pWeapon->SetUpgradedPrimaryAmmoCount( pWeapon->Clip1() );
		return;
	}

	if( pWeapon->HasUpgrade( upgrade ) )
	{
		// This weapon already has this upgrade. Top off the clip with incendiary ammo.
		int nAmmoToAdd = pWeapon->Clip1() - pWeapon->GetUpgradedPrimaryAmmoCount();
		pOwner->GiveAmmo( nAmmoToAdd, pWeapon->GetPrimaryAmmoType(), true );
		pWeapon->SetUpgradedPrimaryAmmoCount( pWeapon->GetMaxClip1() );
	}
	else
	{
		// Save their regular ammo back into the ammo pool
		// do some extra work to let us give the player more than their 'max' ammo, like a reload does
		int iAmmoIndex = pWeapon->GetPrimaryAmmoType();
		int maxAmmo = GetAmmoDef()->MaxCarry( iAmmoIndex, pOwner ) + pWeapon->GetMaxClip1();
		int playerAmmo = pOwner->GetAmmoCount( iAmmoIndex ) + pWeapon->m_iClip1;
		pOwner->SetAmmoCount( MIN( maxAmmo, playerAmmo ), iAmmoIndex );

		// now fill up their clip for free with magic bullets
		pWeapon->m_iClip1 = pWeapon->GetMaxClip1();

		// Now mark this entire clip as incendiary ammo
		pWeapon->SetUpgradedPrimaryAmmoCount( pWeapon->GetMaxClip1() );
	}
}

//---------------------------------------------------------
//---------------------------------------------------------
void OnStartIncendiaryAmmo( CTerrorWeapon *pWeapon )
{
	OnStartUpgradedAmmo( pWeapon, UPGRADE_WEAPON_INCENDIARY_AMMO );
}

//---------------------------------------------------------
//---------------------------------------------------------
void OnStartExplosiveAmmo( CTerrorWeapon *pWeapon )
{
	OnStartUpgradedAmmo( pWeapon, UPGRADE_WEAPON_EXPLOSIVE_AMMO );
}

//---------------------------------------------------------
//---------------------------------------------------------
void OnAmmoUpgradeRemoved( CTerrorWeapon *pWeapon )
{
	if ( pWeapon->GetWeaponID() == WEAPON_RIFLE_M60 )
	{
		pWeapon->m_iClip1 = pWeapon->GetUpgradedPrimaryAmmoCount();
		return;
	}

	pWeapon->m_iClip1 -= MAX( 0, pWeapon->GetUpgradedPrimaryAmmoCount() );		
	pWeapon->SetUpgradedPrimaryAmmoCount( 0 );
}

//---------------------------------------------------------
//---------------------------------------------------------
void OnStartLaserSight( CTerrorWeapon *pWeapon )
{
	CBaseCombatCharacter *pOwner = pWeapon->GetOwner();
	if ( pOwner )
	{
		pOwner->EmitSound( "Player.LaserOn" );
	}
}

// The strings are loaded from left4dead2_english.txt. Look for "Upgrade strings"
// If you add upgrades here, make sure you add the corresponding strings in the left4dead2_english.txt file.
UpgradeInfo UpgradeDatabase[] =
{
	{ UPGRADE_WEAPON_INCENDIARY_AMMO,	1, false, CanHaveUpgradedAmmo, OnStartIncendiaryAmmo,		OnAmmoUpgradeRemoved,	MUTEX_AMMO,			true, "IncendiaryAmmo" },
	{ UPGRADE_WEAPON_EXPLOSIVE_AMMO,	1, false, CanHaveUpgradedAmmo, OnStartExplosiveAmmo,		OnAmmoUpgradeRemoved,	MUTEX_AMMO,			true, "ExplosiveAmmo" },
	{ UPGRADE_WEAPON_LASER_SIGHT,		1, false, CanHaveWeaponUpgrade, OnStartLaserSight,			NULL,					UPGRADE_MUTEX_NONE, false, "LaserSight" },
	//{ UPGRADE_WEAPON_AMMO_CAPACITY,		1, false, CanHaveWeaponUpgrade, NULL,						NULL,					UPGRADE_MUTEX_NONE, false, "AmmoCapacity" },

	{ UPGRADE_NONE,						0, false, NULL },
};

const UpgradeInfo *GetUpgradeInfo( SurvivorUpgradeType upgrade )
{
	for( int i=0; i<NUM_SURVIVOR_UPGRADES; ++i )
	{
		if ( UpgradeDatabase[i].m_upgrade == upgrade )
		{
			return &UpgradeDatabase[i];
		}
	}

	return NULL;
}
#endif // GAME_DLL


#ifdef GAME_DLL
//----------------------------------------------------------------------------------------------------
/**
 * Return true if the given entity is breakable and "flimsy" - very low health and easily breakable
 */
bool IsFlimsy( CBaseEntity *entity )
{
	const float flimsyHealth = 10.0f;

	if ( entity->GetCollisionGroup() != COLLISION_GROUP_BREAKABLE_GLASS && entity->GetCollisionGroup() != COLLISION_GROUP_NONE )
		return false;

	if ( entity->m_takedamage == DAMAGE_YES && entity->GetHealth() <= flimsyHealth )
	{
		if ( FClassnameIs( entity, "func_breakable_surf" ) )
		{
			return true;
		}

		if ( FClassnameIs( entity, "func_breakable" ) )
		{
			return true;
		}

		if ( dynamic_cast< CBreakableProp * >( entity ) != NULL )
		{
			// a breakable prop of some kind with very low health - break it
			return true;
		}
	}

	return false;
}
#endif

//--------------------------------------------------------------------------------------------------------
// uniform mapping of uncommon common genders to their strings
//--------------------------------------------------------------------------------------------------------

// Returns empty string "" ***NOT NULL*** if you feed it a gender that isn't an uncommon common.
// So, to catch the case "wasn't uncommon", do 
// if ( UncommonGenderToString()[0] == 0 )
// not 
// if ( UncommonGenderToString == NULL )
const char *UncommonGenderToString( const gender_t &gender )
{
	// from enum gender_t
	/*
	GENDER_CEDA,
	GENDER_CRAWLER,
	GENDER_UNDISTRACTABLE,
	GENDER_FALLEN,
	GENDER_RIOT_CONTROL,
	GENDER_CLOWN,
	GENDER_JIMMY,
	*/
	static const char * const szUncommonNames[] =
	{
		"ceda", 
		"crawler", 
		"undistractable", 
		"fallen",
		"riot_control", 
		"clown",
		"jimmy",
		"hospital_patient",
	};

	if ( gender < GENDER_CEDA || gender > GENDER_HOSPITAL_PATIENT )
	{
		return "";
	}
	else
	{
		return szUncommonNames[gender - GENDER_CEDA];
	}
}


//--------------------------------------------------------------------------------------------------------
// Location-specific damage cutouts that reveal gross innards

//--------------------------------------------------------------------------------------------------------

static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArray;
static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArrayFemale;
static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArrayCEDA;
static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArrayRiot;
static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArrayJimmy;
static CUtlVector<sDamageCutoutInfo> gDamageCutoutInfoArrayHospitalPatient;

static CUtlVector<int> gDamageCutoutHalfBodyWounds;
static CUtlVector<int> gDamageCutoutHalfBodyWoundsFemale;
static CUtlVector<int> gDamageCutoutHalfBodyWoundsCEDA;
static CUtlVector<int> gDamageCutoutHalfBodyWoundsRiot;
static CUtlVector<int> gDamageCutoutHalfBodyWoundsJimmy;
static CUtlVector<int> gDamageCutoutHalfBodyWoundsHospitalPatient;

CUtlVector<sDamageCutoutInfo> &GetDamageCutoutInfoArray( gender_t gender )
{
	switch ( gender )
	{
		case GENDER_FEMALE:				return gDamageCutoutInfoArrayFemale;
		case GENDER_CEDA:				return gDamageCutoutInfoArrayCEDA;
		case GENDER_RIOT_CONTROL:		return gDamageCutoutInfoArrayRiot;
		case GENDER_JIMMY:				return gDamageCutoutInfoArrayJimmy;
		case GENDER_HOSPITAL_PATIENT:	return gDamageCutoutInfoArrayHospitalPatient;
		case GENDER_MALE:
		default:						return gDamageCutoutInfoArray;
	}
}

CUtlVector<int> &GetDamageCutoutHalfBodyWounds( gender_t gender )
{
	switch ( gender )
	{
		case GENDER_FEMALE:				return gDamageCutoutHalfBodyWoundsFemale;
		case GENDER_CEDA:				return gDamageCutoutHalfBodyWoundsCEDA;
		case GENDER_RIOT_CONTROL:		return gDamageCutoutHalfBodyWoundsRiot;
		case GENDER_JIMMY:				return gDamageCutoutHalfBodyWoundsJimmy;
		case GENDER_HOSPITAL_PATIENT:	return gDamageCutoutHalfBodyWoundsHospitalPatient;
		case GENDER_MALE:
		default:						return gDamageCutoutHalfBodyWounds;
	}
}

void ParseStringToVector( const char *pString, Vector &vector )
{
	char buffer[1024];
	Q_strncpy( buffer, pString, 1024 );
	
	char *pBuffer = buffer;
	char *pSpace = Q_stristr( pBuffer, " " );

	if ( pSpace )
	{
		*pSpace = '\0';
		vector.x = Q_atof( pBuffer );

		pBuffer = pSpace + 1;
		pSpace = Q_stristr( pBuffer, " " );

		if ( pSpace )
		{
			*pSpace = '\0';
			vector.y = Q_atof( pBuffer );

			pBuffer = pSpace + 1;
			vector.z = Q_atof( pBuffer );
		}
	}
}

int ParseStringToIntArray( const char *pString, int *pIntArray, int nMaxArray )
{
	int nInts = 0;

	char buffer[1024];
	Q_strncpy( buffer, pString, 1024 );

	char *pBuffer = buffer;
	char *pSpace = Q_stristr( pBuffer, " " );

	while ( pSpace && ( nInts < ( nMaxArray - 1) ) )
	{
		*pSpace = '\0';
		pIntArray[nInts++] = Q_atoi( pBuffer );

		pBuffer = pSpace + 1;
		pSpace = Q_stristr( pBuffer, " " );
	}

	if ( *pBuffer )
	{
		pIntArray[nInts++] = Q_atoi( pBuffer );
	}
	return nInts;
}

int ParseStringToExclusionArray( const char *pString, char ppStringArray[MAX_EXCLUDED_WOUNDS][128], int nMaxArray )
{
	int nStrings = 0;

	if ( Q_strlen( pString ) )
	{
		char buffer[1024];
		Q_strncpy( buffer, pString, 1024 );

		char *pBuffer = buffer;
		char *pSpace = Q_stristr( pBuffer, " " );

		while ( pSpace && ( nStrings < ( nMaxArray - 1) ) )
		{
			*pSpace = '\0';
			Q_strncpy( ppStringArray[nStrings++], pBuffer, 128 );

			pBuffer = pSpace + 1;
			pSpace = Q_stristr( pBuffer, " " );
		}

		Q_strcpy(ppStringArray[nStrings++], pBuffer);
	}

	return nStrings;
}

int ParseStringToGibArray( const char *pString, char ppStringArray[MAX_GIBS][128], int nMaxArray )
{
	int nStrings = 0;

	if ( Q_strlen( pString ) )
	{
		char buffer[1024];
		Q_strncpy( buffer, pString, 1024 );

		char *pBuffer = buffer;
		char *pSpace = Q_stristr( pBuffer, " " );

		while ( pSpace && ( nStrings < ( nMaxArray - 1) ) )
		{
			*pSpace = '\0';
			Q_snprintf( ppStringArray[nStrings++], 128, "models/infected/limbs/%s.mdl", pBuffer );

			pBuffer = pSpace + 1;
			pSpace = Q_stristr( pBuffer, " " );
		}

		Q_snprintf( ppStringArray[nStrings++], 128, "models/infected/limbs/%s.mdl", pBuffer );
	}

	return nStrings;
}

int ParseStringToEffectArray( const char *pString, char ppEffectArray[MAX_PARTICLE_EFFECTS][128], int pChanceArray[MAX_PARTICLE_EFFECTS], int nMaxArray )
{
	int nStrings = 0;

	if ( Q_strlen( pString ) )
	{
		char buffer[1024];
		Q_strncpy( buffer, pString, 1024 );

		char *pBuffer = buffer;
		char *pSpace = Q_stristr( pBuffer, " " );

		while ( pSpace && ( nStrings < ( nMaxArray - 1) ) )
		{
			*pSpace = '\0';
			Q_strncpy( ppEffectArray[nStrings], pBuffer, 128 );

			pBuffer = pSpace + 1;
			pSpace = Q_stristr( pBuffer, " " );

			if ( pSpace )
			{
				*pSpace = '\0';
				pChanceArray[nStrings] = Q_atoi( pBuffer );
			
				pBuffer = pSpace + 1;
				pSpace = Q_stristr( pBuffer, " " );
			}
			else
			{
				pChanceArray[nStrings] = Q_atoi( pBuffer );
			}

			nStrings++;
		}
	}

	return nStrings;
}

void ReadMaterialValues( KeyValues *pKeyValues, int index, sDamageCutoutInfo &newInfo )
{
	KeyValues *pMatValue;

	// center
	pMatValue = pKeyValues->FindKey( "Center", false );
	if ( pMatValue )
	{
		ParseStringToVector( pMatValue->GetString(), newInfo.m_MatData[index].m_vCenter );
	}

	// scale
	pMatValue = pKeyValues->FindKey( "Scale", false );
	if ( pMatValue )
	{
		ParseStringToVector( pMatValue->GetString(), newInfo.m_MatData[index].m_vScale );
	}

	// lookat
	pMatValue = pKeyValues->FindKey( "Lookat", false );
	if ( pMatValue )
	{
		ParseStringToVector( pMatValue->GetString(), newInfo.m_MatData[index].m_vLookat );
	}
	// up
	pMatValue = pKeyValues->FindKey( "Up", false );
	if ( pMatValue )
	{
		ParseStringToVector( pMatValue->GetString(), newInfo.m_MatData[index].m_vUp );
	}
}

int ParseStringToSwingDirection( const char *pString )
{

	if ( Q_stricmp( pString, "N" ) == 0 )	return SWING_N;
	if ( Q_stricmp( pString, "S" ) == 0 )	return SWING_S;
	if ( Q_stricmp( pString, "E" ) == 0 )	return SWING_E;
	if ( Q_stricmp( pString, "W" ) == 0 )	return SWING_W;

	if ( Q_stricmp( pString, "NW" ) == 0 ) return SWING_NW;
	if ( Q_stricmp( pString, "NE" ) == 0 ) return SWING_NE;
	if ( Q_stricmp( pString, "SW" ) == 0 ) return SWING_SW;
	if ( Q_stricmp( pString, "SE" ) == 0 ) return SWING_SE;

	return SWING_INVALID;
}

bool ReadDamageCutoutDataFromFile( CUtlVector<sDamageCutoutInfo> &damageCutoutInfoArray, CUtlVector<int> &halfBodyWoundList, IFileSystem* filesystem, const char *szCutoutDataFilename, const unsigned char *pICEKey )
{
	if ( damageCutoutInfoArray.Count() > 0 )
		return false;

	MEM_ALLOC_CREDIT();
	KeyValues *pKV = ReadEncryptedKVFile( filesystem, szCutoutDataFilename, pICEKey );
	if ( !pKV )
		return false;

	for ( int i = 0; i < 50; i++ )
	{
		char kv[256];
		Q_snprintf( kv, 256, "DamageCutout%d", i + 1 );
		KeyValues *pMainCutoutKeyValues = pKV->FindKey( kv, false );

		if ( pMainCutoutKeyValues )
		{
			sDamageCutoutInfo newInfo;
			KeyValues *pKey;
			
			// modelname
			pKey = pMainCutoutKeyValues->FindKey( "Model", false );
			if ( !pKey ) continue;
			Q_snprintf( newInfo.m_pszModelname, 128, "models/infected/%s.mdl", pKey->GetString() );

			// hitboxes
			pKey = pMainCutoutKeyValues->FindKey( "HitBoxes", false );
			if ( !pKey  ) continue;
			newInfo.m_nHitBoxes = ParseStringToIntArray( pKey->GetString(), newInfo.m_HitBoxArray, MAX_DAMAGE_HITBOXES );

			// exlusion list
			pKey = pMainCutoutKeyValues->FindKey( "ExclusionList", false );
			if ( !pKey  ) continue;
			newInfo.m_nExclusions = ParseStringToExclusionArray( pKey->GetString(), newInfo.m_ExclusionListStrings, MAX_EXCLUDED_WOUNDS );

			// any custom death throes animations
			newInfo.m_DeathThroes[0] = 0;
			pKey = pMainCutoutKeyValues->FindKey( "DeathThroes", false );
			if ( pKey  )
			{
				Q_strncpy( newInfo.m_DeathThroes, pKey->GetString(), 128 );
			}

			// type of wound
			pKey = pMainCutoutKeyValues->FindKey( "Type", false );
			if ( !pKey ) continue;
			newInfo.m_Type = WOUND_INVALID;
			if ( Q_stristr( pKey->GetString(), "gunshot" ) != 0 )
				newInfo.m_Type |= WOUND_GUNSHOT;
			if ( Q_stristr( pKey->GetString(), "explosion") != 0 )
				newInfo.m_Type |= WOUND_EXPLOSION;
			if ( Q_stristr( pKey->GetString(), "dismember") != 0 )
				newInfo.m_Type |= WOUND_DISMEMBER;
			if ( Q_stristr( pKey->GetString(), "slash") != 0 )
				newInfo.m_Type |= WOUND_SLASH;
			if ( Q_stristr( pKey->GetString(), "blunt") != 0 )
				newInfo.m_Type |= WOUND_BLUNT;
			if ( Q_stristr( pKey->GetString(), "chainsaw") != 0 )
				newInfo.m_Type |= WOUND_CHAINSAW;
			if ( Q_stristr( pKey->GetString(), "decapitate") != 0 )
				newInfo.m_Type |= WOUND_DECAPITATE;
			if ( Q_stristr( pKey->GetString(), "headshot") != 0 )
				newInfo.m_Type |= WOUND_HEADSHOT;

			// whether the wound only happens on death or not
			pKey = pMainCutoutKeyValues->FindKey( "Fatal", false );
			if ( !pKey ) continue;
			newInfo.m_bFatal = pKey->GetBool();

			// what direction the swing starts/ends, only applicable to melee wounds
			newInfo.m_SwingStart = SWING_INVALID;
			newInfo.m_SwingEnd = SWING_INVALID;
 			pKey = pMainCutoutKeyValues->FindKey( "SwingStart", false );
			if ( pKey ) 
			{
				newInfo.m_SwingStart = ParseStringToSwingDirection( pKey->GetString() );
			}
			pKey = pMainCutoutKeyValues->FindKey( "SwingEnd", false );
			if ( pKey ) 
			{
				newInfo.m_SwingEnd = ParseStringToSwingDirection( pKey->GetString() );
			}

			// Whether this is a back wound or not
			pKey = pMainCutoutKeyValues->FindKey( "Back", false );
			newInfo.m_bBackWound = pKey ? pKey->GetBool() : false;

			// gibs this wound generates
			pKey = pMainCutoutKeyValues->FindKey( "Gibs", false );
			newInfo.m_nGibs = ParseStringToGibArray( pKey->GetString(), newInfo.m_GibModels, MAX_GIBS );

			// attachment point for the particle effect
			pKey = pMainCutoutKeyValues->FindKey( "ParticleAttach", false );
			newInfo.m_ParticleAttach[0] = 0;
			if ( pKey )  // ParticleAttach is optional
			{
				Q_strncpy( newInfo.m_ParticleAttach, pKey->GetString(), 128 );
			}

			// attachment hitbox for the particle effect
			pKey = pMainCutoutKeyValues->FindKey( "ParticleAttachHitbox", false );
			newInfo.m_ParticleAttachHitbox = -1;
			if ( pKey )  // ParticleAttach is optional
			{
				newInfo.m_ParticleAttachHitbox = pKey->GetInt();
			}

			// particle effect to use when wound appears
			pKey = pMainCutoutKeyValues->FindKey( "ParticleEffect", false );
			newInfo.m_nParticleEffects = ParseStringToEffectArray( pKey->GetString(), newInfo.m_ParticleEffect, newInfo.m_ParticleEffectChance, MAX_PARTICLE_EFFECTS );
			newInfo.m_ParticleEffectTotalChance = 0;
			for ( int i = 0; i < newInfo.m_nParticleEffects; i++ )
			{
				newInfo.m_ParticleEffectTotalChance += newInfo.m_ParticleEffectChance[ i ];
			}

			// main cutout data
			pKey = pMainCutoutKeyValues->FindKey( "Primary", false );
			if ( !pKey ) continue;
			ReadMaterialValues( pKey, 0, newInfo );

			// secondary cutout data
			pKey = pMainCutoutKeyValues->FindKey( "Secondary", false );
			if ( pKey )  // "Secondary" is optional
			{
				ReadMaterialValues( pKey, 1, newInfo );
				newInfo.m_nCutouts = 2;
			}
			else
			{
				newInfo.m_nCutouts = 1;
			}

			if ( newInfo.m_Type & WOUND_EXPLOSION )
			{
				halfBodyWoundList.AddToTail( damageCutoutInfoArray.Count() );
			}

			damageCutoutInfoArray.AddToTail( newInfo );
		}
	}

	// Convert exclusion lists to indices
	for ( int i = 0; i < damageCutoutInfoArray.Count(); i++ )
	{
		for ( int j = 0; j < damageCutoutInfoArray[i].m_nExclusions; j++ )
		{
			damageCutoutInfoArray[i].m_ExclusionList[j] = -1;

			for ( int k = 0; k < damageCutoutInfoArray.Count(); k++ )
			{
				char szExcludedModelName[128];
				Q_snprintf( szExcludedModelName, 128, "models/infected/%s.mdl", damageCutoutInfoArray[i].m_ExclusionListStrings[j] );

				if ( Q_stricmp(szExcludedModelName, damageCutoutInfoArray[k].m_pszModelname ) == 0 )
				{
					damageCutoutInfoArray[i].m_ExclusionList[j] = k;
					break;
				}
			}

			if ( damageCutoutInfoArray[i].m_ExclusionList[j] == -1 )
			{
				Warning( "Unable to find cutout model for '%s' on wound exclusion list!", damageCutoutInfoArray[i].m_ExclusionListStrings[j] );
			}
		}
	}

	pKV->deleteThis();
	return true;
}

class CDamageCutoutManager : public CAutoGameSystem
{
public:
	CDamageCutoutManager() : CAutoGameSystem( "DamageCutoutManager" )
	{
	}

	virtual void LevelInitPreEntity()
	{
		ReadDamageCutoutDataFromFile(gDamageCutoutInfoArray, gDamageCutoutHalfBodyWounds, filesystem, "scripts/damagecutout", g_pGameRules->GetEncryptionKey() );
		ReadDamageCutoutDataFromFile(gDamageCutoutInfoArrayFemale, gDamageCutoutHalfBodyWoundsFemale, filesystem, "scripts/damagecutout_female", g_pGameRules->GetEncryptionKey() );
		ReadDamageCutoutDataFromFile(gDamageCutoutInfoArrayCEDA, gDamageCutoutHalfBodyWoundsCEDA, filesystem, "scripts/damagecutout_ceda", g_pGameRules->GetEncryptionKey() );
		ReadDamageCutoutDataFromFile(gDamageCutoutInfoArrayRiot, gDamageCutoutHalfBodyWoundsRiot, filesystem, "scripts/damagecutout_laughriot", g_pGameRules->GetEncryptionKey() );

#ifdef GAME_DLL

		CBaseEntity::PrecacheModel( "models/infected/cim_faceplate.mdl" );
		CBaseEntity::PrecacheModel( "models/infected/cim_riot_faceplate.mdl" );

		for ( int i = 0; i < gDamageCutoutInfoArray.Count(); i++ )
		{
			CBaseEntity::PrecacheModel( gDamageCutoutInfoArray[i].m_pszModelname );
			for ( int j = 0; j < gDamageCutoutInfoArray[i].m_nGibs; j++ )
			{
				CBaseEntity::PrecacheModel( gDamageCutoutInfoArray[i].m_GibModels[j] );
			}
		}
		for ( int i = 0; i < gDamageCutoutInfoArrayFemale.Count(); i++ )
		{
			CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayFemale[i].m_pszModelname );
			for ( int j = 0; j < gDamageCutoutInfoArrayFemale[i].m_nGibs; j++ )
			{
				CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayFemale[i].m_GibModels[j] );
			}
		}
		for ( int i = 0; i < gDamageCutoutInfoArrayCEDA.Count(); i++ )
		{
			CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayCEDA[i].m_pszModelname );
			for ( int j = 0; j < gDamageCutoutInfoArrayCEDA[i].m_nGibs; j++ )
			{
				CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayCEDA[i].m_GibModels[j] );
			}
		}
		for ( int i = 0; i < gDamageCutoutInfoArrayRiot.Count(); i++ )
		{
			CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayRiot[i].m_pszModelname );
			for ( int j = 0; j < gDamageCutoutInfoArrayRiot[i].m_nGibs; j++ )
			{
				CBaseEntity::PrecacheModel( gDamageCutoutInfoArrayRiot[i].m_GibModels[j] );
			}
		}
#endif
	}

#ifdef CLIENT_DLL
	void LevelInitPostEntity() override
	{
		if ( UTIL_IsLowViolence() || !z_infected_damage_cutouts.GetBool() )
			return;

		// The server precaches names. Build the client meshes once the model table is live, before a
		// wound or gib can force a synchronous render-queue drain in the middle of a horde.
		MDLCACHE_CRITICAL_SECTION();
		auto prepare = []( const char *name )
		{
			const int index = modelinfo->GetModelIndex( name );
			if ( index <= 0 )
				return;
			if ( const model_t *model = modelinfo->GetModel( index ) )
				mdlcache->GetHardwareData( modelinfo->GetCacheHandle( model ) );
		};
		for ( gender_t gender : { GENDER_MALE, GENDER_FEMALE, GENDER_CEDA, GENDER_RIOT_CONTROL } )
		{
			for ( const auto &wound : GetDamageCutoutInfoArray( gender ) )
			{
				prepare( wound.m_pszModelname );
				for ( int i = 0; i < wound.m_nGibs; ++i )
					prepare( wound.m_GibModels[i] );
			}
		}
	}
#endif
};

static CDamageCutoutManager s_DamageCutoutManager;

#ifdef GAME_DLL

extern ConVar DirectorNoBosses;
extern ConVar DirectorNoSpecials;
extern ConVar DirectorNoMobs;
extern ConVar DirectorReadyDuration;

extern ConVar DirectorPrivate_ZombieCommonLimit;
extern ConVar DirectorPrivate_ZombieMegaMobSize;


extern CBaseEntity *FindPickerEntity( CBasePlayer *pPlayer );

CON_COMMAND_F( z_play_activity, "Play a specific activity on the pointed-at common infected", FCVAR_CHEAT )
{
	CBaseEntity	*pEnt = FindPickerEntity( UTIL_GetCommandClient() );
	if ( pEnt == NULL) return;

	Infected *pInfected = pEnt->MyInfectedPointer();
	if ( pInfected == NULL) return;

	int nAct = pInfected->LookupActivity( args[1] );
	if ( nAct == -1 )
		return;

	int nSeq = pInfected->SelectWeightedSequence ( (Activity)nAct );
	if ( nSeq == -1 )
		return;

	pInfected->SetSequence( nSeq );
}

CON_COMMAND_F( z_kill, "Kill the pointed-at common infected", FCVAR_CHEAT )
{
	CBaseEntity	*pEnt = FindPickerEntity( UTIL_GetCommandClient() );
	if ( pEnt == NULL) return;

	Infected *pInfected = pEnt->MyInfectedPointer();
	if ( pInfected == NULL) return;

	float damage = pInfected->GetHealth() + 1.0f;
	CTakeDamageInfo info( pInfected, pInfected, damage, DMG_FULLGIB );
	pInfected->OnTakeDamage( info );
}

CON_COMMAND_F( z_wound, "Cause a specified wound on the pointed-at common infected", FCVAR_CHEAT )
{
	CBaseEntity	*pEnt = FindPickerEntity( UTIL_GetCommandClient() );
	if ( pEnt == NULL) return;

	Infected *pInfected = pEnt->MyInfectedPointer();
	if ( pInfected == NULL) return;

	int iWound = atoi(args[1]);
	if ( iWound >= -1)
	{
		pInfected->SetLimbForce( vec3_origin );
		pInfected->RequestWound( iWound );
	}
}

class NextBotWounder
{
public:
	NextBotWounder( ) {};
	bool operator() ( INextBot *bot  )
	{
		if ( bot->GetEntity()->MyInfectedPointer() != NULL )
		{
			CUtlVector<sDamageCutoutInfo> &damageInfo = GetDamageCutoutInfoArray( bot->GetEntity()->GetGender() );
			int nWound = RandomInt( 0, damageInfo.Count() - 1 );

			bot->GetEntity()->MyInfectedPointer()->RequestWound( nWound );
		}
		return true;
	}
};

class NextBotUnwounder
{
public:
	NextBotUnwounder( ) {};
	bool operator() ( INextBot *bot  )
	{
		if ( bot->GetEntity()->MyInfectedPointer() != NULL )
		{
			bot->GetEntity()->MyInfectedPointer()->RequestWound( -1 );
		}
		return true;
	}
};

CON_COMMAND_F( z_wound_all, "Cause a random wound on every common infected", FCVAR_CHEAT )
{
	NextBotWounder wounder;
	TheNextBots().ForEachBot( wounder );
}

CON_COMMAND_F( z_unwound_all, "Clears all wounds from all infected", FCVAR_CHEAT )
{
	NextBotUnwounder unwounder;
	TheNextBots().ForEachBot( unwounder );
}


#endif
