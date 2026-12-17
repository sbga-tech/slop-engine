// SharedMusic.h
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef SHAREDMUSIC_H
#define SHAREDMUSIC_H

#include "const.h"

//--------------------------------------------------------------------------------------------------------
enum MusicPriorityType
{
	LOW = 1,
	MEDIUM,
	HIGH,
	CRITICAL,

	MUSIC_PRIORITY_COUNT
};

//--------------------------------------------------------------------------------------------------------
enum MusicParameterType
{
	NO_INTENSITY_TRACK		= 0x01,		///< intensity track is silenced while this music is active
	INTENSITY_CEILING		= 0x02,		///< if intensity rises above given level, stop this track
	INTENSITY_FLOOR			= 0x04,		///< if intensity sinks below given level, stop this track
	AFTER_DEATH				= 0x08,		///< can play after death
	AFTER_MISSION_END		= 0x10,		///< can play after the mission is over

	MUSIC_PARAMETER_MAX
};

//--------------------------------------------------------------------------------------------------------
enum CheckpointType
{
	NOT_IN_CHECKPOINT = 0,
	START_CHECKPOINT,
	MID_CHECKPOINT,
	FINALE_CHECKPOINT,
	SURVIVAL,
};

//--------------------------------------------------------------------------------------------------------
enum MusicCmdType
{
	MUSIC_PLAY = 0,
	MUSIC_PLAYPOS,
	MUSIC_STOP,
	MUSIC_STOPTRACK,
	MUSIC_CMD,

	MUSIC_CMD_ENCODE_BITS = 3, // number of bits to use for encoding above
};

// char currentCheckPointCue[64];

//--------------------------------------------------------------------------------------------------------
extern void MusicMsg( char *format, ... );
extern const char *FormatMusicParameters( int parameters, float priority );


// extern void SetCurrentCheckPointCue(const char *sound);


//-------------------------------------------------------------------------------------------------------------
// definitions for networking to client
//

// The entity index is encoded as index + 1, leaving zero for no entity.
constexpr int MUSIC_ENTITY_INDEX_BITS = MAX_EDICT_BITS + 1;

#define MUSIC_COMBAT_MOB_RULES_CLIP "Event.ZombatMobbed"
#define MUSIC_COMBAT_MOB_RULES_TRACK "zombatMobbed"
#define MUSIC_AMBIENT_TRACK "ambient"

enum MusicCueIndex
{
	MUSIC_CPOINT1				= 0,
	MUSIC_CPOINT2				= 1,
	MUSIC_CPOINT3				= 2,
	MUSIC_TEMP       			= 3,  // MUSIC_LANDREVEAL
	MUSIC_TANK  				= 4,
	MUSIC_DOWNBEATEN			= 5,
	MUSIC_BLEEDOUT				= 6,
	MUSIC_LEDGETWOHANDS			= 7,
	MUSIC_LEDGEONEHAND			= 8,
	MUSIC_LEDGEFINGERS			= 9,
	MUSIC_LEDGEBLEEDOUT			= 10,
	MUSIC_LEDGEFALL				= 11,
	MUSIC_PLAYERDEATH			= 12,
	MUSIC_FINSTART				= 13,
	MUSIC_FINWAVE2				= 14,
	MUSIC_FINWAVE3				= 15,
	MUSIC_FINWAVE4				= 16,
	MUSIC_FINTANK1				= 17,
	MUSIC_FINTANK2				= 18,
	MUSIC_FINFINAL				= 19,
	MUSIC_FINESCAPE				= 20,
	MUSIC_MISSIONWON			= 21,
	MUSIC_MISSIONLOST			= 22,
	MUSIC_BOOMERHIT				= 23,
	MUSIC_TONGUEPULL			= 24,
	MUSIC_TONGUECHOKE			= 25,
	MUSIC_LUNGED				= 26,
	MUSIC_POUNCED				= 27,
	MUSIC_WITCHGETTINGMAD		= 28,
	MUSIC_WITCHATTACKING		= 29,
	MUSIC_WITCHKILLED	    	= 30,
	MUSIC_MOBNEAR				= 31,
	MUSIC_MOBFAR				= 32,
	MUSIC_ITMOB             	= 33,
	MUSIC_LARGEREVEAL        	= 34,
	MUSIC_DISTURBINGATMO      	= 35,
	MUSIC_TANKKILLED        	= 36,
	MUSIC_SILENTMOMENT        	= 37,

	MUSIC_CUEINDEXMAX
};

	
static const char *musicCueList[ MUSIC_CUEINDEXMAX ] =
{
	"Event.MissionStart0",         // 0
	"Event.InCheckpoint",          // 1
	"Event.InFinaleCheckpoint",    // 2
	"",                            // 3 NOT IMPLEMENTED
	"Event.BossApproaching",       // 4
	"Event.DownAndBeaten",         // 5
	"Event.BleedingOut",           // 6
	"Event.LedgeHangTwoHands",     // 7
	"Event.LedgeHangOneHand",      // 8
	"Event.LedgeHangFingers",      // 9
	"Event.LedgeHangAboutToFall",  // 10
	"Event.LedgeHangFalling",      // 11
	"Event.SurvivorDeath",         // 12
	"Event.FinaleStart",           // 13
	"Event.FinaleWave2",           // 14
	"Event.FinaleWave3",           // 15
	"Event.FinaleWave4",           // 16
	"Event.TankMidpoint",          // 17
	"Event.TankBrothers",          // 18
	"Event.FinalBattle",           // 19
	"Event.FinaleEscapeStart",     // 20
	"Event.ScenarioWin",           // 21
	"Event.ScenarioLose",          // 22
	"Event.VomitInTheFace",        // 23
	"Event.SmokerPull",            // 24 NOT IMPLEMENTED
	"Event.SmokerChoke",           // 25
	"Event.HunterLunge",           // 26 NOT IMPLEMENTED
	"Event.HunterPounce",          // 27
	"Event.WitchMad",              // 28
	"Event.WitchAttack",           // 29
	"Event.TaikoDrumsEnd",         // 30 witch killed temp
	"Event.MobApproachingNear",    // 31
	"Event.MobApproachingFar",     // 32
	"Event.ITMobApproaching",      // 33
	"Event.LargeAreaRevealed",     // 34
	"Event.DisturbingAtmosphere",  // 35 temp until can figure out these pieces
	"Event.TaikoDrumsEnd",         // 36 tank killed temp
	"Event.MomentOfSilence",       // 37 temp until can figure out these pieces
};



// #define MUSIC_CPOINT1				(1<<0)	// All middle check points
// #define MUSIC_CPOINT2				(1<<1)	// Finale checkpoint 
// #define MUSIC_CPOINT3				(1<<2)	// Finale checkpoint 
// #define MUSIC_LANDREVEAL			(1<<3)	// Finale checkpoint
// #define MUSIC_TANK  				(1<<4)	// Finale checkpoint
// #define MUSIC_DOWNBEATEN			(1<<5)	// Finale checkpoint
// #define MUSIC_BLEEDOUT				(1<<6)	// Finale checkpoint
// #define MUSIC_LEDGETWOHANDS			(1<<7)	// Finale checkpoint
// #define MUSIC_LEDGEONEHAND			(1<<8)	// Finale checkpoint
// #define MUSIC_LEDGEFINGERS			(1<<9)	// Finale checkpoint
// #define MUSIC_LEDGEBLEEDOUT			(1<<10)	// Finale checkpoint
// #define MUSIC_LEDGEFALL				(1<<11)	// Finale checkpoint
// #define MUSIC_PLAYERDEATH			(1<<12)	// Finale checkpoint
// #define MUSIC_FINSTART				(1<<13)	// Finale checkpoint
// #define MUSIC_FINWAVE2				(1<<14)	// Finale checkpoint
// #define MUSIC_FINWAVE3				(1<<15)	// Finale checkpoint
// #define MUSIC_FINWAVE4				(1<<16)	// Finale checkpoint
// #define MUSIC_FINTANK1				(1<<17)	// Finale checkpoint
// #define MUSIC_FINTANK2				(1<<18)	// Finale checkpoint
// #define MUSIC_FINFINAL				(1<<19)	// Finale checkpoint
// #define MUSIC_FINESCAPE				(1<<20)	// Finale checkpoint
// #define MUSIC_MISSIONWON			(1<<21)	// Finale checkpoint
// #define MUSIC_MISSIONLOST			(1<<22)	// Finale checkpoint
// #define MUSIC_BOOMERHIT				(1<<23)	// Finale checkpoint
// #define MUSIC_TONGUEPULL			(1<<24)	// Finale checkpoint
// #define MUSIC_TONGUECHOKE			(1<<25)	// Finale checkpoint
// #define MUSIC_LUNGED				(1<<26)	// Finale checkpoint
// #define MUSIC_POUNCED				(1<<27)	// Finale checkpoint
// #define MUSIC_WITCHGETTINGMAD		(1<<28)	// Finale checkpoint
// #define MUSIC_WITCHATTACKING		(1<<29)	// Finale checkpoint
// #define MUSIC_MOBNEAR				(1<<30)	// Finale checkpoint
// #define MUSIC_MOBFAR				(1<<31)	// Finale checkpoint

// #define MUSIC2_ITMOB            	(1<<0)	// All middle check points
// #define MUSIC2_LARGEREVEAL      	(1<<1)	// Finale checkpoint 
// #define MUSIC2_	(1<<2)	// Finale checkpoint 
// #define MUSIC2_	(1<<3)	// Finale checkpoint
// #define MUSIC2_	(1<<4)	// Finale checkpoint
// #define MUSIC2_	(1<<5)	// Finale checkpoint
// #define MUSIC2_	(1<<6)	// Finale checkpoint
// #define MUSIC2_ (1<<7)	// Finale checkpoint
// #define MUSIC2_	(1<<8)	// Finale checkpoint
// #define MUSIC2_	(1<<9)	// Finale checkpoint
// #define MUSIC2_	(1<<10)	// Finale checkpoint
// #define MUSIC2_ (1<<11)	// Finale checkpoint
// #define MUSIC2_	(1<<12)	// Finale checkpoint
// #define MUSIC2_	(1<<13)	// Finale checkpoint
// #define MUSIC2_	(1<<14)	// Finale checkpoint
// #define MUSIC2_	(1<<15)	// Finale checkpoint
// #define MUSIC2_	(1<<16)	// Finale checkpoint
// #define MUSIC2_	(1<<17)	// Finale checkpoint
// #define MUSIC2_	(1<<18)	// Finale checkpoint
// #define MUSIC2_	(1<<19)	// Finale checkpoint
// #define MUSIC2_	(1<<20)	// Finale checkpoint
// #define MUSIC2_	(1<<21)	// Finale checkpoint
// #define MUSIC2_	(1<<22)	// Finale checkpoint
// #define MUSIC2_	(1<<23)	// Finale checkpoint
// #define MUSIC2_	(1<<24)	// Finale checkpoint
// #define MUSIC2_	(1<<25)	// Finale checkpoint
// #define MUSIC2_	(1<<26)	// Finale checkpoint
// #define MUSIC2_	(1<<27)	// Finale checkpoint
// #define MUSIC2_	(1<<28)	// Finale checkpoint
// #define MUSIC2_	(1<<29)	// Finale checkpoint
// #define MUSIC2_	(1<<30)	// Finale checkpoint
// #define MUSIC2_	(1<<31)	// Finale checkpoint





#endif // SHAREDMUSIC_H

