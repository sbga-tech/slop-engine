// TerrorShared.h
// Data types and declarations for survival horror game
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef TERRORSHARED_H
#define TERRORSHARED_H

#include "cs_shareddefs.h"
#include "cs_weapon_parse.h"

#define TEAM_SURVIVOR	2
#define TEAM_ZOMBIE		3
#define TEAM_L4D1_SURVIVOR		4

#define CONTENTS_SURVIVOR	CONTENTS_TEAM1
#define CONTENTS_ZOMBIE		CONTENTS_TEAM2
#define CONTENTS_GHOST		CONTENTS_CURRENT_UP	// This is a hack to signify a ghosted PZ for collision testing

#define SURVIVOR_WALK_SPEED 85
#define SURVIVOR_FUMES_RUN_SPEED 85
#define SURVIVOR_WADE_SPEED	115
#define SURVIVOR_LIMP_RUN_SPEED	150
#define SURVIVOR_WADE_SPEED_VS	170
#define SURVIVOR_RUN_SPEED 220

// Zombies and survivors need separate clipbrushes.  Survivors get the normal playerclip, and zombies get npcclip.
#define MASK_ZOMBIESOLID				(MASK_NPCSOLID | CONTENTS_IGNORE_GHOSTS)
#define MASK_ZOMBIESOLID_BRUSHONLY		(MASK_NPCSOLID_BRUSHONLY | CONTENTS_IGNORE_GHOSTS)
#define MASK_SURVIVORSOLID				(MASK_DEFAULTPLAYERSOLID | CONTENTS_IGNORE_GHOSTS)
#define MASK_SURVIVORSOLID_BRUSHONLY	(MASK_DEFAULTPLAYERSOLID_BRUSHONLY | CONTENTS_IGNORE_GHOSTS)

// for spawning mobs instead of individual wandering zombies
#define IS_MOB_RUSH true

#define MAX_INFECTED	4

// Supplement to FL_FROZEN, which doesn't prevent client-size animation from running
#define FL_NEXTBOT_FROZEN FL_FREEZING

/**
 * Difficulty levels
 */
enum DifficultyType
{
	DIFFICULTY_EASY = 0,
	DIFFICULTY_NORMAL,
	DIFFICULTY_HARD,
	DIFFICULTY_IMPOSSIBLE,
	DIFFICULTY_MAX
};


DifficultyType GetDifficulty( void );
const char *GetDifficultyString( DifficultyType difficulty );
const char *GetDifficultyDisplayString( DifficultyType difficulty );


//--------------------------------------------------------------------------------------------------------
enum
{
	VARIANT_NORMAL = 0,
	VARIANT_BOOMER_LEAKER,
	NUM_VARIANT_TYPES,
};

enum TongueReleaseType
{
	TOUNGE_RELEASE_UNKNOWN = 0,
	TOUNGE_RELEASE_Z_SHOVED,
	TOUNGE_RELEASE_S_SHOVED,
	TOUNGE_RELEASE_Z_HURT,
	TOUNGE_RELEASE_TONGUE_HURT,
	
	TOUNGE_RELEASE_TYPE_TOTAL
};

/**
 * Upgrade flags for Survivors
 * NOTE: Keep string array in sync in TerrorShared.cpp!
 */
enum SurvivorUpgradeType
{
	UPGRADE_NONE = -1,

	UPGRADE_WEAPON_INCENDIARY_AMMO,		// Incendiary ammo until this clip is empty.
	UPGRADE_WEAPON_EXPLOSIVE_AMMO,		// Explosive ammo until this clip is empty.

	UPGRADE_WEAPON_LASER_SIGHT,			// Laser sight which makes it easier to run and gun.

	//UPGRADE_WEAPON_AMMO_CAPACITY,		// larger clip

	NUM_SURVIVOR_UPGRADES,
};

const char *UpgradeToString( SurvivorUpgradeType skill );		// given an upgrade, return it as a printable string
SurvivorUpgradeType StringToUpgrade( const char *string );		// given a string, return the upgrade enum it describes

enum CSWeaponAllowed
{
	CS_WEAPON_ALLOWED_NONE = 0,

	CS_WEAPON_ALLOWED_SMG_MP5,
	CS_WEAPON_ALLOWED_RIFLE_SG552,
	CS_WEAPON_ALLOWED_SNIPER_SCOUT,
	CS_WEAPON_ALLOWED_SNIPER_AWP
};

#ifdef GAME_DLL

class CTerrorWeapon;

struct UpgradeInfo
{
	SurvivorUpgradeType m_upgrade;
	int m_chanceShare;								// all shares are summed, then randomly selected. more shares = more chance of occurring
	bool m_isFullTeamOnly;							// only give this upgrade if the entire team reached the checkpoint
	bool (*CanHaveThisUpgrade)( CTerrorWeapon *pWeapon );
	void (*OnStart)( CTerrorWeapon *pWeapon );			// invoked when upgrade applied in non-NULL
	void (*OnRemoved)( CTerrorWeapon *pWeapon );		// invoked when upgrade is removed
	unsigned int m_mutexGroupID;					// any other upgrades with the same nonzero ID are removed when this one is applied
	bool m_bCanReplenish;							// If yes, this upgrade can be picked up again, even if you already have it. (Usually ammo upgrades)
	char *m_ResponseRulesName;
};

extern UpgradeInfo UpgradeDatabase[];
#define FULL_TEAM_ONLY true
#define UPGRADE_MUTEX_NONE	0
const UpgradeInfo *GetUpgradeInfo( SurvivorUpgradeType upgrade );

#endif // GAME_DLL


/**
 * Addon Model bits - these go in CTerrorPlayer::m_addonBits and get sent to the client
 * so it can create models hanging off players.
 */
enum TerrorAddonType
{
	TERROR_ADDON_PRIMARY = 0,
	TERROR_ADDON_PISTOL,
	TERROR_ADDON_GRENADES,
	TERROR_ADDON_FIRSTAID,
	TERROR_ADDON_PAINPILLS,
	TERROR_ADDON_TONGUE,
	TERROR_ADDON_HALF_DEFIBRILLATOR,
	TERROR_ADDON_C4_GASCAN,

	NUM_TERROR_ADDONS
};

#define NUM_TERROR_WEAPON_ADDON_SLOTS	5

/**
 * Zombie classes
 */
enum ZombieClassType
{
	ZOMBIE_NORMAL = 0,
	ZOMBIE_SMOKER,
	ZOMBIE_BOOMER,
	ZOMBIE_HUNTER,
	ZOMBIE_SPITTER,
	ZOMBIE_JOCKEY,
	ZOMBIE_CHARGER,	// HEY!!! Add your new special infected ABOVE the charger, or you'll be left out of some iterative operations!
	ZOMBIE_WITCH,			
	ZOMBIE_TANK,
	
	NUM_ZOMBIE_CLASSES
};

extern const char *UncommonGenderToString( const gender_t &gender );

// Flags for "fallen survivor" common infected -- used on both client and server
#define FALLEN_FLAGS_NONE		0x00000000
#define FALLEN_FLAGS_MOLOTOV	0x00000001
#define FALLEN_FLAGS_PIPE		0x00000002
#define FALLEN_FLAGS_PILLS		0x00000004
#define FALLEN_FLAGS_MEDKIT		0x00000008

#define MAX_FALLEN_ITEMS		4

#define CEDAGUY_FLAGS_VOMITJAR	0x00000001
#define MAX_CEDAGUY_ITEMS		1

#define RIOT_CONTROL_FLAGS_TONFA	0x00000001
#define MAX_RIOT_CONTROL_ITEMS			1

extern bool IsASurvivorTeam( int iTeam );

//--------------------------------------------------------------------------------------------------------

struct sFallenAttachment
{
	char modelName[128];
	char pocketName[128];
	char attachmentPoint[128];
	CSWeaponID weaponID;
};

extern sFallenAttachment gFallenAttachmentInfo[MAX_FALLEN_ITEMS];
extern sFallenAttachment gCEDAGuyAttachmentInfo[MAX_CEDAGUY_ITEMS];
extern sFallenAttachment gRiotControlAttachmentInfo[MAX_RIOT_CONTROL_ITEMS];

//---------------------------------------------------------
// These two constants always bracket the 'special' infected
// classes. Using these, we're slowly replacing weird 
// for... loops and large if statements that check classes.
//
// NOTE:	By Special, we mean anything that's not a common,
//			but also not a Tank or Witch. (sjb)
//---------------------------------------------------------
#define FIRST_SPECIAL_ZOMBIE	ZOMBIE_SMOKER
#define LAST_SPECIAL_ZOMBIE		ZOMBIE_CHARGER
#define NUM_SPECIAL_ZOMBIES		((LAST_SPECIAL_ZOMBIE - FIRST_SPECIAL_ZOMBIE) + 1)

#define SpecialTypeToIndex( type ) ( (type) - FIRST_SPECIAL_ZOMBIE )
#define IndexToSpecialType( i ) ( (ZombieClassType)( (i) + FIRST_SPECIAL_ZOMBIE ) )
#define IsSpecialType( type ) ( (type) >= FIRST_SPECIAL_ZOMBIE && (type) <= LAST_SPECIAL_ZOMBIE )

const char *ZombieClassLocalizedName( ZombieClassType zombieClass );
const char *ZombieClassName( ZombieClassType zombieClass );
bool IsZombieClassHumanControlable( ZombieClassType zombieClass );
ZombieClassType GetZombieClassFromName( const char *name );

// strings for zombie class names. In most cases, you DO NOT want to use these
// directly, but instead call ZombieClassName(). The only time where you would
// use these #defines is if you are concatenating strings at compile time, eg
// const char * fooname = "FOO:" ZOMBIE_NAME_TANK;
#define ZOMBIE_NAME_TANK	"TANK"
#define ZOMBIE_NAME_BOOMER	"BOOMER"
#define ZOMBIE_NAME_SMOKER	"SMOKER"
#define ZOMBIE_NAME_SPITTER	"SPITTER"
#define ZOMBIE_NAME_CHARGER	"CHARGER"
#define ZOMBIE_NAME_WITCH	"WITCH"
#define ZOMBIE_NAME_SPITTER	"SPITTER"
#define ZOMBIE_NAME_HUNTER  "HUNTER"
#define ZOMBIE_NAME_JOCKEY  "JOCKEY"
#define ZOMBIE_NAME_SPITTER "SPITTER"
#define ZOMBIE_NAME_NORMAL	"NORMAL"


/**
 * Survivor characters
 */
enum SurvivorCharacterType
{
	SURVIVOR1 = 0,
	SURVIVOR2,
	SURVIVOR3,
	SURVIVOR4,

	SURVIVOR5,
	SURVIVOR6,
	SURVIVOR7,
	SURVIVOR8,

	NUM_SURVIVOR_CHARACTERS_INCL_L4D1,

	FIRST_L4D2_SURVIVOR = SURVIVOR1,
	LAST_L4D2_SURVIVOR = SURVIVOR4,
	FIRST_L4D1_SURVIVOR = SURVIVOR5,
	NUM_SURVIVOR_CHARACTERS =  4
};

#define INVALID_SURVIVOR_CHARACTER	NUM_SURVIVOR_CHARACTERS_INCL_L4D1

#define L4D1_SURVIVORS	1
#define L4D2_SURVIVORS	2
	
// Left4dead2 Survivors.
#define SURVIVOR_GAMBLER	SURVIVOR1
#define SURVIVOR_PRODUCER	SURVIVOR2
#define SURVIVOR_COACH		SURVIVOR3
#define SURVIVOR_MECHANIC	SURVIVOR4

// "classic" L4D survivors
#define SURVIVOR_NAMVET		SURVIVOR5
#define SURVIVOR_TEENGIRL	SURVIVOR6
#define SURVIVOR_BIKER		SURVIVOR7
#define SURVIVOR_MANAGER	SURVIVOR8

// Ensure that enums match for matchmaking
#include "matchmaking/imatchframework.h"

// Different people have different notions of "still".  This lets foot movement and head movement be addressed separately.
enum StillnessType
{
	MOVEMENT_AND_VISION,
	MOVEMENT_ONLY
};

const char *SurvivorCharacterLocalizedDisplayName( SurvivorCharacterType survivorCharacter );
const char *SurvivorCharacterDisplayName( SurvivorCharacterType survivorCharacter );	// louis etc
const char *SurvivorCharacterName( SurvivorCharacterType survivorCharacter );	// manager etc
const char *GetCharacterImage( SurvivorCharacterType iCharacter );
const char *GetCharacterIncapacitatedImage( SurvivorCharacterType iCharacter );
SurvivorCharacterType GetCharacterFromModel( const char *modelPath );
SurvivorCharacterType GetCharacterFromName( const char *name );
SurvivorCharacterType ConvertToInternalCharacter( SurvivorCharacterType iCharacter );
SurvivorCharacterType ConvertToExternalCharacter( SurvivorCharacterType iCharacter );
float GetCharacterScale( SurvivorCharacterType survivorCharacter );

#ifdef GAME_DLL
class CTerrorPlayer;
Color GetClientColor( CTerrorPlayer *player );
#else
class C_TerrorPlayer;
Color GetClientColor( C_TerrorPlayer *player );
#endif

/**
 * Spawn mode state
 */
enum GhostSpawnStateType
{
	GHOST_SPAWN_VALID						= 0,
	GHOST_SPAWN_PAUSED_DEBUGGING			= 0x1,
	GHOST_SPAWN_PAUSED_IN_START_AREA		= 0x2,
	GHOST_SPAWN_PAUSED_IN_FINALE_AREA		= 0x4,
	GHOST_SPAWN_PAUSED_IN_TANK_BATTLE		= 0x8,
	GHOST_SPAWN_PAUSED_MISSION_OVER			= 0x10,
	GHOST_SPAWN_PAUSED_COOLDOWN				= 0x20,
	GHOST_SPAWN_PAUSED_FINALE_BETWEEN_WAVES = 0x40,
	GHOST_SPAWN_IN_SIGHT					= 0x80,
	GHOST_SPAWN_TOO_CLOSE					= 0x100,
	GHOST_SPAWN_RESTRICTED_AREA				= 0x200,
	GHOST_SPAWN_INSIDE_ENTITY				= 0x400,

	GHOST_SPAWN_PAUSED_MASK					= GHOST_SPAWN_PAUSED_DEBUGGING | GHOST_SPAWN_PAUSED_IN_START_AREA |
											  GHOST_SPAWN_PAUSED_IN_FINALE_AREA | GHOST_SPAWN_PAUSED_IN_TANK_BATTLE |
											  GHOST_SPAWN_PAUSED_MISSION_OVER | GHOST_SPAWN_PAUSED_COOLDOWN |
											  GHOST_SPAWN_PAUSED_FINALE_BETWEEN_WAVES,

	GHOST_SPAWN_LOCATION_MASK				= GHOST_SPAWN_IN_SIGHT | GHOST_SPAWN_TOO_CLOSE |
											  GHOST_SPAWN_RESTRICTED_AREA | GHOST_SPAWN_INSIDE_ENTITY,
};


/**
 * How PZs can wait to enter Spawn Mode
 */
enum ScrimmageType
{
	SCRIMMAGE_TIMER,
	SCRIMMAGE_LINE,
	SCRIMMAGE_SPHERE,
};


/**
 * Zombie states within classes
 */
enum ZombieClassStateType
{
	ZOMBIE_STATE_NORMAL = 0,	///< Just a zombie, nothing special
	ZOMBIE_STATE_ALERT,			///< Zombie has heard or seen something suspicious.  Voice changes, some classes freeze up.
	ZOMBIE_STATE_ENGAGED,		///< Zombie has been touched or shot at.  Full zombie powers activated for some classes.
};


/**
 * Rules about whether or not a player can change teams
 */
enum TeamSwitchRule
{
	SWITCH_ALLOWED,
	SWITCH_DENIED_EXCEEDS_LIMIT,
	SWITCH_DENIED_WAITING_FOR_PLAYERS,
	SWITCH_DENIED_TEAM_ON_TEAM_GAME,
};
#define TEAM_SWITCH_RULE_BITS 2	// num bits required to transmit max TeamSwitchRule


/**
 * Used by director, client checks reason in an event message
 */
enum ScenarioRestartReason
{
	SCENARIO_RESTART,			// basic mp_restartgame functionality
	SCENARIO_SURVIVORS_DEAD,
	SCENARIO_FINALE_WON,
	SCENARIO_WON_SHUTDOWN,
	SCENARIO_PZS_WON,
	SCENARIO_VERSUS_FLIP,
	SCENARIO_VERSUS_CHANGELEVEL,
	SCENARIO_VERSUS_LEVEL_RESTART,
	SCENARIO_VERSUS_SHUTDOWN_SERVER,
	SCENARIO_SCAVENGE_FLIP,
	SCENARIO_SCAVENGE_FLIP_TIED,
	SCENARIO_SCAVENGE_CHANGELEVEL,
	SCENARIO_SCAVENGE_MATCH_FINISHED,
	SCENARIO_SCAVENGE_SHUTDOWN_SERVER,
	SCENARIO_SURVIVAL_RESTART,
	SCENARIO_SURVIVAL_SHUTDOWN_SERVER,
	SCENARIO_SURVIVAL_SHUTDOWN_VERSUS_MATCH,
	SCENARIO_DEMO_SHUTDOWN,
	SCENARIO_REMATCH,
};

typedef enum
{
	SURVIVAL_MEDAL_NONE = -1,
	SURVIVAL_MEDAL_BRONZE = 0,
	SURVIVAL_MEDAL_SILVER,
	SURVIVAL_MEDAL_GOLD,

	SURVIVAL_MAX_MEDALS
} SurvivalMedal_t;

#define SURVIVAL_MEDAL_TIME_BRONZE	240
#define SURVIVAL_MEDAL_TIME_SILVER	420
#define SURVIVAL_MEDAL_TIME_GOLD		600

#if defined( GAME_DLL )
class CTongue;
class CTerrorPlayer;
class ClipTraceToTongue
{
public:
	// Results
	CTongue *m_tongue;
	Vector m_tonguePos;
	float m_flTongueDist;

	ClipTraceToTongue( const Vector& vecAbsStart, const Vector& vecAbsEnd );
	bool operator()( CTerrorPlayer *player );
	void ClipTongueSegment( CTongue *tongueAbility, const Vector &start, const Vector &end );

private:
	Vector m_start;
	Vector m_end;
};
#endif

//--------------------------------------------------------------------------------------------------------
class CTraceFilterNoIncapacitated : public CTraceFilterSimple
{
public:
	// It does have a base, but we'll never network anything below here..
	DECLARE_CLASS_NOBASE( CTraceFilterSimple );

	CTraceFilterNoIncapacitated( const IHandleEntity *passentity, int collisionGroup ) : CTraceFilterSimple( passentity, collisionGroup ) {}
	virtual bool ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask );
	virtual void SetPassEntity( IHandleEntity *pPassEntity ) { m_pPassEnt = pPassEntity; }

	const IHandleEntity *GetPassEntity( void ){ return m_pPassEnt;}

private:
	const IHandleEntity *m_pPassEnt;
	int m_collisionGroup;
};

//--------------------------------------------------------------------------------------------------------
class CTraceFilterSimpleListNoGhosts : public CTraceFilterSimpleList
{
public:
	// It does have a base, but we'll never network anything below here..
	DECLARE_CLASS_NOBASE( CTraceFilterSimpleList );

	CTraceFilterSimpleListNoGhosts( int collisionGroup ) : CTraceFilterSimpleList( collisionGroup ) {}
	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );
};


const Vector& GetIncapacitatedMins( void );
const Vector& GetIncapacitatedMaxs( void );

const char *GetMissionName( void );

bool IsFlimsy( CBaseEntity *entity );

extern ConVar ZombieAvoidTeammates;

// Left4Dead-specific damage flags
#define DMG_DISMEMBER				(DMG_HEADSHOT<<1)    // bullet damage sufficiently strong to wound/remove limbs
#define DMG_FORCE_INCAPACITATE		DMG_PARALYZE				//(1 << 15)
#define DMG_BLAMELESS_FRIENDLY_FIRE	DMG_PREVENT_PHYSICS_FORCE	//(1 << 11)
#define DMG_MELEE					DMG_SLOWBURN				//(1 << 21)
#define DMG_EXPLODE_ON_IMPACT		DMG_PHYSGUN					//(1 << 23)
#define DMG_FULLGIB					DMG_PLASMA					//(1 << 24)
#define DMG_STUMBLE					DMG_AIRBOAT					//(1 << 25)
#define DMG_CHAINSAW				DMG_DISSOLVE				//(1 << 26) Extra special sauce for the chainsaw
#define DMG_DO_NOT_INTERRUPT		DMG_RADIATION				//(1 << 18) Do not interrupt healing/reviving
#define DMG_CHOKE					DMG_ACID
#define DMG_SPITTER_ACID			DMG_ENERGYBEAM				


const float TongueDragParalyzeTime = 1.0f;

//--------------------------------------------------------------------------------------------------------
// Hit announcement types
enum hit_announcement_t
{
	HITANN_UNKNOWN,
	HITANN_DEATHMSG,
	HITANN_INCAP,
	HITANN_SURVIVOR_DEATHMSG,
	HITANN_DEFIBRILLATOR_USED,
	HITANN_VS_REACHED_MARKER,
	HITANN_SCAVENGE_DESTROY_GASCAN,		// "%s1 destroyed a gas can!"

	// Prioritized from least to most important

	// Infected 
	L4D_HIT_ASSIST,					//			"%s1 assisted against %s2"
	L4D_HIT_ASSIST_ATTACK,			// 			"%s1 hit %s2, assisted by %s3"
	L4D_HIT_ATTACK,					//			"%s1 hit %s2"
	L4D_HIT_PUSH_ASSIST_ATTACK,		//			"%s1 pushed %s2, assisted by %s3"
	L4D_HIT_PUSH_ATTACK,			//			"%s1 pushed %s2"
	L4D_HIT_POUNCE_ATTACK,			//			"%s1 pounced %s2 for %s3 damage"
	L4D_INCAPACITATE_ASSIST,		//			"%s1 assisted incapacitating %s2"
	L4D_INCAPACITATE,				//			"%s1 incapacitated %s2"

	// Survivor
	L4D_AWARD_SAVED,				//	"L4D_OnAwardSaved"							"%s1 saved %s2"
	L4D_AWARD_SHARED,				//	"L4D_OnAwardSharing"						"%s1 gave health to %s2"
	L4D_AWARD_SHARED_ADRENALINE,	//  "L4D_OnAwardSharingAdrenaline"				"%s1 gave adrenaline to %s2"
	L4D_AWARD_PROTECTED,			//	"L4D_OnAwardProtector"						"%s1 protected %s2"
	L4D_AWARD_RESCUED,				//	"L4D_OnAwardRescuer"						"%s1 rescued %s2"
	L4D_AWARD_MEDIC,				//	"L4D_OnAwardMedic"							"%s1 healed %s2"

	// Survival
	L4D_SURVIVAL_BRONZE,				//	"L4D_BronzeMedalEarned"
	L4D_SURVIVAL_SILVER,				//	"L4D_BronzeMedalEarned"
	L4D_SURVIVAL_GOLD,				//	"L4D_BronzeMedalEarned"
	
	HITANN_COUNT,
};

#define LAST_DEATHMSG_ANNOUNCEMENT			HITANN_SCAVENGE_DESTROY_GASCAN
#define FIRST_SURVIVOR_HIT_ANNOUNCEMENT		L4D_AWARD_SAVED

// Left4Dead2 Achievements
#define ACHIEVEMENT_L4D_HONK_A_CLOWNS_NOSE					1
#define ACHIEVEMENT_L4D_INCENDIARY_CLOWN_POSSE				2
#define ACHIEVEMENT_L4D_MELEE_A_CHARGER						3
#define ACHIEVEMENT_L4D_KILL_SPITTER_FAST					4
#define ACHIEVEMENT_L4D_SAVE_PLAYER_FROM_JOCKEY_FAST		5
#define ACHIEVEMENT_L4D_KILL_EVERY_UNCOMMON_INFECTED		6
#define ACHIEVEMENT_L4D_STASH_WHACKER						7
#define ACHIEVEMENT_L4D_KILL_SUBMERGED_MUDMEN				8
#define ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_BRIDGE			9
#define ACHIEVEMENT_L4D_COLLECT_CEDA_VIALS					10
#define ACHIEVEMENT_L4D_FINISH_CAMPAIGN_MELEE_ONLY			11
#define ACHIEVEMENT_L4D_KILL_WITH_EVERY_MELEE				12
#define ACHIEVEMENT_L4D_KILL_TANK_MELEE_ONLY				13
#define ACHIEVEMENT_L4D_KILL_INFECTED_WITH_CHAINSAW			14
#define ACHIEVEMENT_L4D_SPEED_REVIVE_WITH_ADRENALINE		15
#define ACHIEVEMENT_L4D_BILE_A_TANK							16
#define ACHIEVEMENT_L4D_RES_SURVIVORS_WITH_DEFIB			17
#define ACHIEVEMENT_L4D_DEPLOY_AMMO_UPGRADE					18
#define ACHIEVEMENT_L4D_IGNITE_INFECTED_FIRE_AMMO			19
#define ACHIEVEMENT_L4D_KILL_ZOMBIES_GRENADE_BLAST			20
#define ACHIEVEMENT_L4D_CUT_OFF_HEADS_MELEE					21
#define ACHIEVEMENT_L4D_IMPOUND_LOT_NO_ALARMS				22
#define ACHIEVEMENT_L4D_WITCH_TOWN_NO_WITCH_KILLS			23
#define ACHIEVEMENT_L4D_BRIDGE_TIMED_RUN					24
#define ACHIEVEMENT_L4D_GNOME_RESCUE						25
#define ACHIEVEMENT_L4D_STRONGMAN_GAME						26
#define ACHIEVEMENT_L4D_AIRLINE_FINALE_NO_DAMAGE			27
#define ACHIEVEMENT_L4D_BEAT_CAMPAIGNS_EXPERT_MODE			28
#define ACHIEVEMENT_L4D_SURVIVE_EXPERT_REALISM				29
#define ACHIEVEMENT_L4D_SCAVENGE_SHUT_OUT					30
#define ACHIEVEMENT_L4D_SCAVENGE_COLLECT_ALL_CANS			31
#define ACHIEVEMENT_L4D_SCAVENGE_MAKE_SURVIVOR_DROP_CAN		32
#define ACHIEVEMENT_L4D_SCAVENGE_CAN_DROP_GRIND				33
#define ACHIEVEMENT_L4D_SCAVENGE_WIN_A_GAME					34
#define ACHIEVEMENT_L4D_SCAVENGE_COLLECT_CAN_GRIND			35
#define ACHIEVEMENT_L4D_SURVIVAL_GET_MEDAL_MELEE_ONLY		36
#define ACHIEVEMENT_L4D_VS_FORM_PARTY_AND_WIN_4V4			37
#define ACHIEVEMENT_L4D_VS_CHARGER_GROUND_SMASH				38
#define ACHIEVEMENT_L4D_VS_BOWL_ENEMY_TEAM					39
#define ACHIEVEMENT_L4D_VS_SPIT_ON_SMOKERED_PLAYER			40
#define ACHIEVEMENT_L4D_VS_SPIT_ON_ENEMY_TEAM				41
#define ACHIEVEMENT_L4D_VS_JOCKEY_LONG_RIDE					42
#define ACHIEVEMENT_L4D_VS_JOCKEY_TWO_PLAYERS				43
#define ACHIEVEMENT_L4D_VS_JOCKEY_INTO_ACID					44
#define ACHIEVEMENT_L4D_VS_CHARGER_LONG_CARRY				45
#define ACHIEVEMENT_L4D_VS_LEAVE_SAFE_ROOM_DEFIB_TEAMMATE	46
#define ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_MALL			47
#define ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_ROAD			48
#define ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_SWAMP			49
#define ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_TOWN			50
#define ACHIEVEMENT_L4D_BEAT_CAMPAIGNS_ANY_MODE				51
#define ACHIEVEMENT_L4D_KILL_TEN_THOUSAND_ZOMBIES			52
#define ACHIEVEMENT_L4D_GNOME_RESCUE_ASSET					53
#define ACHIEVEMENT_L4D_WIN_10_VERSUS						54
#define ACHIEVEMENT_L4D_WIN_10_SCAVENGE						55

// DLC1 - 10 achievements, 250 gamerscore
#define ACHIEVEMENT_L4D_SURVIVE_THE_PASSING					56		//20
#define ACHIEVEMENT_L4D_VS_CHARGE_THROUGH_CHAIRS			57		//30
#define ACHIEVEMENT_L4D_KILLS_WITH_M60						58		//20
#define ACHIEVEMENT_L4D_SCAVENGE_FALLEN_SURVIVOR			59		//25
#define ACHIEVEMENT_L4D_COMPLETE_CHALLENGE_MODES			60		//30
#define ACHIEVEMENT_L4D_HEADS_WITH_GOLF_CLUB				61		//25
#define ACHIEVEMENT_L4D_HEAR_BALLAD							62		//20
#define ACHIEVEMENT_L4D_KILL_TANK_L4D1_ONLY					63		//30
#define ACHIEVEMENT_L4D_OPEN_FOOT_LOCKERS					64		//20
#define ACHIEVEMENT_L4D_SCAVENGE_PLAY_C6_FINALE				65		//30

#define ACHIEVEMENT_L4D_DLC1_FREE_HAT						66		//0
#define ACHIEVEMENT_L4D_CHALLENGE_MODE_GNOME				67		//0

#define ACHIEVEMENT_L4D_COMPLETE_THE_SACRIFICE				68		//30
#define ACHIEVEMENT_L4D_SACRIFICE_BILL						69		//30
#define ACHIEVEMENT_L4D_KILL_SPECIAL_WITH_BARREL			70		//30
#define ACHIEVEMENT_L4D_RUN_ALL_GENERATORS					71		//30
#define ACHIEVEMENT_L4D_VS_PREVENT_SACRIFICE				72		//30

#define ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_COLD_STREAM		73		//10
#define ACHIEVEMENT_L4D_ACHIEVEMENT_COMPLETE_DEAD_AIR		74		//10

#ifndef _X360
#define ACHIEVEMENT_L4D_COLLECT_HOLIDAY_GIFTS				75		// PC only
#define ACHIEVEMENT_L4D_HELP_FREE_WEEKEND_PLAYER_SURVIVE	76		// PC only
#define ACHIEVEMENT_L4D_HELP_FREE_CHRISTMAS_PLAYER_SURVIVE	77		// PC only
#endif

// gun swing timers
extern ConVar z_gun_swing_vs_cooldown;
extern ConVar z_gun_swing_vs_min_penalty;
extern ConVar z_gun_swing_vs_max_penalty;
extern ConVar z_gun_swing_vs_amt_penalty;
extern ConVar z_gun_swing_vs_restore_time;

extern ConVar z_gun_swing_coop_min_penalty;
extern ConVar z_gun_swing_coop_max_penalty;


//--------------------------------------------------------------------------------------------------------

#define HUNTER_POUNCE_DAMAGE_RANGE_MIN	300
#define HUNTER_POUNCE_DAMAGE_RANGE_MAX	1000

//--------------------------------------------------------------------------------------------------------
// Location-specific damage cutouts that reveal gross innards

#define MAX_DAMAGE_CUTOUTS 2     // max number of cutouts you can have for a single wound
#define MAX_DAMAGE_HITBOXES 5    // max number of hitboxes that can trigger a single wound
#define MAX_EXCLUDED_WOUNDS 10   // max number of wounds that a single wound can be mutually-exclusive with
#define MAX_GIBS 8			     // max number of gibs a wound can cause
#define MAX_PARTICLE_EFFECTS 8   // max number of particle effects that can be selected one for a wound

struct sDamageCutoutMatData
{
	Vector m_vCenter;
	Vector m_vLookat;
	Vector m_vUp;
	Vector m_vScale;
};

enum eWoundType
{
	WOUND_INVALID    = 0x0000000,
	WOUND_GUNSHOT    = 0x0000001,
	WOUND_EXPLOSION  = 0x0000002,
	WOUND_DISMEMBER  = 0x0000004,
	WOUND_SLASH		 = 0x0000008,
	WOUND_BLUNT		 = 0x0000010,
	WOUND_CHAINSAW   = 0x0000020,
	WOUND_DECAPITATE = 0x0000040,
	WOUND_HEADSHOT   = 0x0000080,
};

struct sDamageCutoutInfo
{
	int    m_HitBoxArray[MAX_DAMAGE_HITBOXES];
	int    m_nHitBoxes;
	char   m_ExclusionListStrings[MAX_EXCLUDED_WOUNDS][128];
	int    m_ExclusionList[MAX_EXCLUDED_WOUNDS];
	int    m_nExclusions;
	char   m_DeathThroes[128];
	int    m_Type;
	int    m_SwingStart;
	int    m_SwingEnd;
	bool   m_bBackWound;
	char   m_GibModels[MAX_GIBS][128];
	char   m_ParticleAttach[128];
	int    m_ParticleAttachHitbox;
	char   m_ParticleEffect[MAX_PARTICLE_EFFECTS][128];
	int    m_ParticleEffectChance[MAX_PARTICLE_EFFECTS];
	int    m_ParticleEffectTotalChance;
	int    m_nParticleEffects;
	int    m_nGibs;
	bool   m_bFatal;
	char   m_pszModelname[128];
	int    m_nCutouts;

	sDamageCutoutMatData m_MatData[MAX_DAMAGE_CUTOUTS];
};

extern CUtlVector<sDamageCutoutInfo> &GetDamageCutoutInfoArray( gender_t gender );
extern CUtlVector<int> &GetDamageCutoutHalfBodyWounds( gender_t gender );

enum TerrorPlayerUseAction
{
	USE_ACTION_NONE = 0,
	USE_ACTION_HEALING,
	USE_ACTION_GIVE_AMMO,
	USE_ACTION_REVIVE,
	USE_ACTION_DEFIBRILLATOR,
	USE_ACTION_RETURN_TO_LIFE,
	USE_ACTION_OPEN_UPGRADEPACK_INCENDIARY,
	USE_ACTION_OPEN_UPGRADEPACK_EXPLOSIVE,
	USE_ACTION_GAS_CAN,
	USE_ACTION_COLA_BOTTLES,
	USE_ACTION_TIMED_BUTTON,
	USE_ACTION_SCRIPT_OBJECT,


	NUM_USE_ACTIONS
};

const int kTerrorNoiseLevelLatchBits = 3;

enum EPZEndGamePanelVote
{
	kPZEndGamePanelVote_None,
	kPZEndGamePanelVote_Yes,
	kPZEndGamePanelVote_No
};

struct SEndGameVoteStats
{
	int m_numPlayers[2];
	int m_votesYes[2];
	int m_votesNo[2];
	int m_voteFinished[2];
};

#endif // TERRORSHARED_H
