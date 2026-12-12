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
