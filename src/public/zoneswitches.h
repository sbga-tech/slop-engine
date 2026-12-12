// Server-thread gameplay options. The server owns these; extension handles own the active overrides.
#pragma once

#define ZONE_SWITCHES_VERSION "ZoneSwitches001"

struct CShotPattern
{
	bool center;
	int innerCount;
	float innerRadius;
	float innerDegrees;
};

struct CZoneSwitches
{
	bool AlwaysRequestBileMob;
	bool CombatBeltPass;
	bool FixedGiveRange;
	bool SurvivorLaddersOnly;
	bool SkipDismountDeploy;
	bool SkipMountHolster;
	bool KeepLadderGrip;
	bool LadderDeploy;
	bool ManualClawAim;
	bool SkipNullCommand;
	bool SkipRockProximity;
	bool GroundPassSelf;
	bool PathPassSelf;
	bool GroundSpitMask;
	bool PathSpitMask;
	bool DetonationMask;
	bool DeathSpitDepth;
	bool StaticPellets;
	bool FirstSpawn;
	bool BreakFinaleBrush;
	bool BreakFinaleProp;
	bool FistPassOwner;
	bool NoPropLift;
	bool NoPropPush;
	bool PropMassLimit;
	bool GetupFraction;
	bool AutomaticGetup;
	bool TongueIgnoreSelf;
	bool TongueLosPassEntity;
	bool TongueTravelPassSelf;

	// Read plugin-owned tuning only while its corresponding switch is active.
	float ( *ReadDeathSpitDepth )();
	float ( *ReadPropMassLimit )();
	float ( *ReadGetupFraction )();
	CShotPattern ( *ReadShotPattern )();
	int ( *EncodeAddress )( void * );
};

extern CZoneSwitches g_Zone;

// Game-thread data for plugins using GameConfGetAddress rather than patch handles.
// Byte arrays model the plugins' save/restore protocol; they are never executed.
#define ZONE_SERVER_DATA_VERSION "ZoneServerData001"
#define ZONE_ENGINE_DATA_VERSION "ZoneEngineData001"

struct CZoneServerData
{
	unsigned char SaferoomCheck[5] = { 0xe8 };
	unsigned char StandingBotCheck = 0x74;
	unsigned char Dominators[6] = { 1, 0, 1, 0, 1, 1 };
	unsigned char Messages[24] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };

	bool TickInCheckpoint() const
	{
		return SaferoomCheck[0] == 0x31 && SaferoomCheck[1] == 0xc0 && SaferoomCheck[2] == 0x0f &&
			SaferoomCheck[3] == 0x1f && SaferoomCheck[4] == 0;
	}
	bool AllowStandingBots() const { return StandingBotCheck == 0xeb; }
	bool ShowMessage( int id ) const { return Messages[id - 1] != 0; }
};

struct CZoneEngineData
{
	unsigned char ClientInfo[3] = { 0x8a, 0x4f, 0x5c };
	unsigned char SolidList = 1;
	unsigned char ServerSound = 1;

	bool IgnoreClientHLTV() const { return ClientInfo[0] == 0xb1 && ClientInfo[1] == 0 && ClientInfo[2] == 0x90; }
};

extern CZoneServerData g_ZoneServer;
extern CZoneEngineData g_ZoneEngine;
