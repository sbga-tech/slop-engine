// ZombieManager.cpp
// The ZombieManager updates all Zombies
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "namedpoints.h"

#include "zombiemanager.h"

#include "tier0/vprof.h"
#include "team.h"
#include "cs_gamerules.h"
#include "bot_util.h"

#include "nav_pathfind.h"

#include "director.h"
#include "terror.h"
#include "terrornav.h"
#include "functorutils.h"
#include "terrorfunctorutils.h"
#include "terrorgamerules.h"
#include "escaperoute.h"
#include "checkpoint.h"
#include "l4d_gamestats.h"

#include "zombiebot/infected/infected.h"
#include "zombieplayerbot/tank/tank.h"
#include "zombieplayerbot/boomer/boomer.h"
#include "zombieplayerbot/smoker/smoker.h"
#include "zombieplayerbot/hunter/hunter.h"
#include "zombieplayerbot/spitter/spitter.h"
#include "zombieplayerbot/jockey/jockey.h"
#include "zombieplayerbot/charger/charger.h"

#include "director_scriptedevents.h"
#include "director_survival.h"
#include "director_scavenge.h"
#include "director_challenge.h"

#include "datacache/imdlcache.h"
#include "playercollector.h"

#include "eventqueue.h"

#include "coordsize.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


// TODO: Need a way to ask the bot system things without actually being a bot
extern ConVar NavFlowMaxSurvivorDropHeight;
extern ConVar NavFlowMaxSurvivorClimbHeight;

ConVar ZombieDebug( "z_debug", "0", FCVAR_CHEAT );
ConVar ZombieDebugSpawnableAreas( "z_debug_spawnable_areas", "0", FCVAR_CHEAT, "Draws areas mobs can spawn from in green (normal) or blue (marked as OBSCURED in the nav)" );
ConVar ZombieDebugSpawnSet( "z_debug_spawn_set", "-1", FCVAR_CHEAT, "0=Anywhere, 1=Behind, 2=IT, 3=Specials in front, 4=Specials anywhere, 5=Far Away, 6=Above" );
ConVar ZombieDebugEscapeRoute( "z_debug_escape_route", "0", FCVAR_CHEAT, "If nonzero, display information when escape route fails" );

ConVar ZombieSpawnMobsFromSelectedSet( "z_spawn_mobs_from_selected_set", "0", FCVAR_CHEAT, "Spawn subsequent mobs from the currently selected set via the nav mesh editor" );
extern ConVar DirectorNoSpecials;

ConVar ZombieDebugMobSpawn( "z_debug_mob_spawn", "0", FCVAR_CHEAT );
ConVar ZombieMobPopulationDensity( "z_mob_population_density", "0.0064", FCVAR_CHEAT, "Density of mob spawns, per square inch (0.0064 = 4 per 1x1 nav area)" );
#define MOB_SPAWN_COLOR Color( 255, 128, 0, 255 )

ConVar ZombieSpawnMobsBehindChance( "z_spawn_mobs_behind_chance", "75", FCVAR_CHEAT, "Percentage chance that a mob will spawn behind the Survivor team" );
ConVar ZombieSpawnConstDistance("z_spawn_const_distance", "-1", FCVAR_CHEAT, "If positive, it's the distance from the player where z_spawn spawns a character (as opposed to raycasting to the nearest obstacle)");

ConVar ZombieSpawnRange( "z_spawn_range", "1500", FCVAR_CHEAT );

ConVar ZombieDensityRegionLength( "z_density_region_length", "1500", FCVAR_CHEAT );

ConVar ZombieNavDebug( "z_nav_debug", "0", FCVAR_CHEAT );
ConVar ZombieShowFlowDistance( "z_show_flow_distance", "0", FCVAR_CHEAT );
ConVar ZombieSafeSpawnRange( "z_safe_spawn_range", "250", FCVAR_CHEAT, "Minimum range for spawning special zombies" );

ConVar ZombieBackgroundLimit( "z_background_limit", "20", FCVAR_CHEAT, "How many common infected are on the background map at once." );

ConVar ZombieMobMinNotifyCount( "z_mob_min_notify_count", "10", FCVAR_CHEAT, "Mobs at least this large trigger 'mob' events" );

ConVar ZombiePlayerZombieMinDeadTime( "z_player_zombie_min_dead_time", "2", FCVAR_CHEAT, "The minimum time a PC zombie must be dead before being eligible to respawn" );
ConVar ZombiePlayerZombieDebug( "z_player_zombie_debug", "0", FCVAR_CHEAT );
extern ConVar ZombieMaxPlayerZombies;

ConVar ZombieScoutMobSpawnRange( "z_scout_mob_spawn_range", "3000", FCVAR_CHEAT );
ConVar ZombieMobSacrificeTimeout( "z_mob_sacrifice_timeout", "5", FCVAR_CHEAT );

ConVar ZombieCooldownSpawnSafetyRange( "z_cooldown_spawn_safety_range", "1000", FCVAR_CHEAT );
ConVar ZombieSpawnSafetyRange( "z_spawn_safety_range", "550", FCVAR_CHEAT );

ConVar ZombieFinaleSpawnSafetyRange( "z_finale_spawn_safety_range", "300", FCVAR_CHEAT ); // This value was reduced post ship so PZs don't spawn so far away, but was a problem for tanks in finales.
ConVar ZombieFinaleTankSpawnSafetyRange( "z_finale_spawn_tank_safety_range", "600", FCVAR_CHEAT ); // Tanks need more room to spawn because players don't get to find safe places manually. 


ConVar ZombieSpecialSpawnInterval( "z_special_spawn_interval", "45", FCVAR_CHEAT, "Interval for spawning special zombies" );
ConVar ZombieGhostSpawnInterval( "z_ghost_spawn_interval", "60", FCVAR_CHEAT, "Interval for spawning special zombies" );

ConVar ZombieMegaMobSpawnMinTime( "z_mega_mob_spawn_min_interval", "420", FCVAR_CHEAT );	// 7 minutes
ConVar ZombieMegaMobSpawnMaxTime( "z_mega_mob_spawn_max_interval", "900", FCVAR_CHEAT );	// 15 minutes

ConVar ZombieMobSpawnFinaleSize( "z_mob_spawn_finale_size", "20", FCVAR_CHEAT );

ConVar ZombieSkirmishSpawnMinTime( "z_skirmish_spawn_min_interval", "45", FCVAR_CHEAT );
ConVar ZombieSkirmishSpawnMaxTime( "z_skirmish_spawn_max_interval", "90", FCVAR_CHEAT );
ConVar ZombieSkirmishSpawnMinSize( "z_skirmish_spawn_min_size", "1", FCVAR_CHEAT );
ConVar ZombieSkirmishSpawnMaxSize( "z_skirmish_spawn_max_size", "4", FCVAR_CHEAT );

ConVar ZombieNoticeItRange( "z_notice_it_range", "1500", FCVAR_CHEAT );

ConVar DirectorThreatMinSeparation( "director_threat_min_separation", "5000", FCVAR_CHEAT );
ConVar DirectorThreatMaxSeparation( "director_threat_max_separation", "5000", FCVAR_CHEAT );
ConVar DirectorThreatRadius( "director_threat_radius", "1000", FCVAR_CHEAT );
ConVar DirectorDebugThreatPlacement( "director_debug_threat_placement", "0", FCVAR_CHEAT );
ConVar DirectorMaxThreatAreas( "director_max_threat_areas", "4", FCVAR_CHEAT );

ConVar vs_threat_radius( "vs_threat_radius", "200", FCVAR_CHEAT, "Distance from the escape route for placing threats" );
ConVar vs_threat_initial_distance_min( "vs_threat_initial_distance_min", "3000", FCVAR_CHEAT, "Min distance of starting threat area in vs mode" );
ConVar vs_threat_initial_distance_max( "vs_threat_initial_distance_max", "8000", FCVAR_CHEAT, "Max distance of starting threat area in vs mode" );
ConVar vs_threat_initial_distance_first_map_min( "vs_threat_initial_distance_first_map_min", "8000", FCVAR_CHEAT, "Min distance of starting threat area in vs mode on the first map" );
ConVar vs_threat_initial_distance_first_map_max( "vs_threat_initial_distance_first_map_max", "12000", FCVAR_CHEAT, "Max distance of starting threat area in vs mode on the first map" );

ConVar ZombieSpawnHeight( "z_spawn_height", "12", FCVAR_CHEAT, "Height above ground z_spawn places new infected" );
ConVar ZombieDebugTankSpawn( "z_debug_tank_spawn", "1", FCVAR_CHEAT, "When console spawning a tank automatically give it to a player." );

ConVar ZombiePreventBurrowing( "z_prevent_burrowing", "1", FCVAR_CHEAT, "Use extra tracelines to prevent burrowing zombies" );

ConVar z_spawn_health( "z_spawn_health", "0", FCVAR_CHEAT, "If non-0, health given to a zombie spawned with z_spawn" );

ConVar scavenge_wanderer_respawn_chance( "scavenge_wanderer_respawn_chance", "3", FCVAR_CHEAT, "Percent chance that a new wanderer will spawn in a cleared nav area." );

ConVar z_large_volume_mob_too_far_xy( "z_large_volume_mob_too_far_xy", "1600", FCVAR_CHEAT );
ConVar z_large_volume_mob_too_far_z( "z_large_volume_mob_too_far_z", "128", FCVAR_CHEAT );

ConVar z_fallen_max_count( "z_fallen_max_count", "1", FCVAR_CHEAT );
ConVar z_fallen_kill_suppress_time( "z_fallen_kill_suppress_time", "300", FCVAR_CHEAT );

const bool z_jimmy_time = false;
const int z_jimmy_cycle = 15;
const float z_jimmy_min_spawn_time = 60.0f;
const float z_jimmy_max_spawn_time = 240.0f;

void CC_ResetPopulationCounter( void )
{
	TheZombieManager->ResetPopulationCounter();
}
ConCommand ZombieResetPopulationCounter( "z_reset_population_counter", CC_ResetPopulationCounter, "For debugging", FCVAR_CHEAT );

static bool s_IgnoreSpawnLOS = false;	// hack to let relocating work
static bool s_ManualSpawn = false;		// hack to let z_spawn work

void EnableManualSpawnOverride( void )
{
	s_ManualSpawn = true;
}

void DisableManualSpawnOverride( void )
{
	s_ManualSpawn = false;
}

//--------------------------------------------------------------------------------------------------------------
class SpawnablePZScan
{
public:
	enum SpawnType
	{
		SPAWN_HUMANS,
		SPAWN_BOTS,
		SPAWN_ALL,
	};

	SpawnablePZScan( SpawnType spawnType, ZombieClassType zombieType )
	{
		m_pz = NULL;
		m_spawnType = spawnType;
		m_zombieType = zombieType;
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( (player->IsAlive() && !player->IsGhost()) || player->GetTeamNumber() != TEAM_ZOMBIE )
			return true;

		// wait for death anims to finish
		if ( player->IsDead() && player->State_Get() == STATE_DEATH_ANIM )
			return true;

		if ( m_spawnType == SPAWN_HUMANS && player->IsBot() )
			return true;

		if ( m_spawnType == SPAWN_BOTS && !player->IsBot() )
			return true;

		if ( !player->CanBeA( m_zombieType ) )
			return true;

		// safety to prevent picking players before they're done ragdolling
		if ( player->GetDeathTime() > gpGlobals->curtime + 1.0f )
			return true;

		m_pz = player;
		return false;
	}

	CTerrorPlayer *GetSpawnablePZ( void )
	{
		if ( m_pz )
		{
			// transition out of ghost, just in case
			m_pz->State_Transition( STATE_OBSERVER_MODE );
			return m_pz;
		}

		if ( m_spawnType == SPAWN_HUMANS )
			return NULL;

		BossZombiePlayerBot *bot = NULL;
		/* This was a NextBotCreatePlayerBot< ZombiePlayerBot >( "ZombiePlayerBot" );
		 * Do we want this or will it break the new map placement of bots?
		switch ( m_zombieType )
		{
		case ZOMBIE_HUNTER:
			bot = NextBotCreatePlayerBot< Hunter >( "Hunter" );
			break;
		case ZOMBIE_SMOKER:
			bot = NextBotCreatePlayerBot< Smoker >( "Smoker" );
			break;
		case ZOMBIE_BOOMER:
			bot = NextBotCreatePlayerBot< Boomer >( "Boomer" );
			break;
		case ZOMBIE_TANK:
			bot = NextBotCreatePlayerBot< Tank >( "Tank" );
			break;
		}
		*/
		if ( bot )
		{
			bot->HandleCommand_JoinTeam( TEAM_ZOMBIE );
			bot->State_Transition( STATE_OBSERVER_MODE );
		}

		return bot;
	}

private:
	CTerrorPlayer *m_pz;
	SpawnType m_spawnType;
	ZombieClassType m_zombieType;
};

extern ConVar tank_raffle_debug;

static bool g_bSpawnAtConstPos = false;
static Vector g_vConstSpawnPos;
CON_COMMAND_F( z_spawn_const_pos, "z_spawn will spawn new zombies at the x y z coordinates specified. Pass no arguments to disable.", FCVAR_CHEAT )
{
	CBasePlayer *pPlayer = ToBasePlayer( UTIL_GetCommandClient() ); 
	if ( !pPlayer )
		return;

	const int nNumArgs = args.ArgC();

	//Disable if no arguments
	if ( nNumArgs <= 1 )
	{
		ClientPrint( pPlayer, HUD_PRINTCONSOLE, "Constant z_spawn position disabled.\n" );
		g_bSpawnAtConstPos = false;
		return;
	}

	g_bSpawnAtConstPos = true;

	//Init with default values
	g_vConstSpawnPos = Vector( 0.0f, 0.0f, 0.0f );

	//Get x, y, and z
	g_vConstSpawnPos.x = atof( args[ 1 ] );

	if ( nNumArgs > 2 )
	{
		g_vConstSpawnPos.y = atof( args[ 2 ] );
	}

	if ( nNumArgs > 3 )
	{
		g_vConstSpawnPos.z = atof( args[ 3 ] );
	}
	
	ClientPrint( pPlayer, HUD_PRINTCONSOLE, UTIL_VarArgs( "Constant z_spawn position set to %f, %f, %f.\n", g_vConstSpawnPos.x, g_vConstSpawnPos.y, g_vConstSpawnPos.z ) );
}

static bool g_bSpawnAtConstAng = false;
static float g_flConstSpawnAng;
CON_COMMAND_F( z_spawn_const_ang, "z_spawn will spawn new zombies at the yaw angle specified. Pass no arguments to disable.", FCVAR_CHEAT )
{
	CBasePlayer *pPlayer = ToBasePlayer( UTIL_GetCommandClient() ); 
	if ( !pPlayer )
		return;

	const int nNumArgs = args.ArgC();

	//Disable if no arguments
	if ( nNumArgs <= 1 )
	{
		ClientPrint( pPlayer, HUD_PRINTCONSOLE, "Constant z_spawn angle disabled.\n" );
		g_bSpawnAtConstAng = false;
		return;
	}

	g_bSpawnAtConstAng = true;

	//Get yaw angle
	g_flConstSpawnAng = atof( args[ 1 ] );

	ClientPrint( pPlayer, HUD_PRINTCONSOLE, UTIL_VarArgs( "Constant z_spawn angle set to %f.\n", g_flConstSpawnAng ) );
}

CBaseEntity *g_pLastZSpawnedEnt = NULL;

static bool ZSpawnCore( int iZType, Vector vSpawnAt, QAngle qSpawnAng, int nPreWound, bool bAuto, bool bRagdoll, bool bArea )
{
	Vector spawnOffset = Vector( 0, 0, ZombieSpawnHeight.GetFloat() );
	trace_t tr;
	bool bSpawned = false;

	if ( iZType == ZSPAWN_MOB )   // mobs are a special path - and ignore position... maybe should know that up a level?
	{
		TheZombieManager->SpawnMob( TheDirector->GetCommonInfectedLimit() );
		return true;
	}

	// check that there is room to put a zombie here
	UTIL_TraceHull( vSpawnAt, vSpawnAt, 
		VEC_HULL_MIN, 
		VEC_HULL_MAX, 
		MASK_ZOMBIESOLID, NULL, COLLISION_GROUP_NONE, &tr );

	TerrorNavArea *area = static_cast< TerrorNavArea * >( TheNavMesh->GetNearestNavArea( vSpawnAt ) );
	if ( tr.startsolid || tr.fraction < 1.0f )
	{
		if ( area )
		{
			vSpawnAt = area->FindRandomSpot() + spawnOffset;
		}
	}

	if ( iZType == ZOMBIE_WITCH || iZType == ZSPAWN_WITCHBRIDE )
	{
		if ( bRagdoll )
		{
			Warning("ragdoll flag is not implemented\n");
		}

		EnableManualSpawnOverride();
		if ( iZType == ZOMBIE_WITCH )
			bSpawned = TheZombieManager->SpawnWitch( vSpawnAt, qSpawnAng ) != NULL;
		else
			bSpawned = TheZombieManager->SpawnWitchBride( vSpawnAt, qSpawnAng ) != NULL;
		DisableManualSpawnOverride();
		return bSpawned;
	}

	if ( iZType == ZOMBIE_TANK || IsSpecialType( iZType ) )
	{
		if ( bRagdoll )
		{
			Warning("ragdoll flag is not implemented");
		}

		SpawnablePZScan scan( SpawnablePZScan::SPAWN_HUMANS, (ZombieClassType)iZType );
		ForEachTerrorPlayer( scan );
		CTerrorPlayer *humanPZ = scan.GetSpawnablePZ();
		if ( humanPZ && ( ZombieDebugTankSpawn.GetBool() || iZType != ZOMBIE_TANK ) && !tank_raffle_debug.GetBool() )
		{
			humanPZ->State_Transition( STATE_ACTIVE );

			humanPZ->SetAbsOrigin( vSpawnAt );
			humanPZ->SetAbsAngles( qSpawnAng );

			// the NextBot player Spawn uses this to get the position to place the spawned entity
			TheZombieManager->SetZombieSpawnPos( humanPZ->GetAbsOrigin() );

			g_ZombieClass = (ZombieClassType)iZType;
			humanPZ->MarkForRelocation();		// used to indicate that we shouldn't calculate what our zombieclass should be in ::Spawn
			humanPZ->SetRelocationHealth( -1 );	// we want to recalc what our health should be
			humanPZ->SetRelocationAbilityTime( -1 );
			humanPZ->Spawn();
			if ( z_spawn_health.GetInt() > 0 )
			{
				humanPZ->SetHealth( z_spawn_health.GetInt() );
			}
			humanPZ->Teleport( &vSpawnAt, &qSpawnAng, &vec3_origin );

			TheZombieManager->ClearZombieSpawnPos();

			return true;
		}

		EnableManualSpawnOverride();

		if ( iZType == ZOMBIE_TANK )
		{
			CTerrorPlayer *pTank = NULL;
			if ( area && bArea )
			{
				pTank = TheZombieManager->SpawnTank( area, qSpawnAng );
			}
			else
			{
				pTank = TheZombieManager->SpawnTank( vSpawnAt, qSpawnAng );
			}
			TheDirector->TryOfferingTankBot( pTank );
			bSpawned = pTank != NULL;
		}
		else
		{

			if ( area && bArea )
			{
				bSpawned = TheZombieManager->SpawnSpecial( (ZombieClassType)iZType, area, qSpawnAng ) != NULL;
			}
			else
			{
				bSpawned = TheZombieManager->SpawnSpecial( (ZombieClassType)iZType, vSpawnAt, qSpawnAng ) != NULL;
			}
		}

		DisableManualSpawnOverride();
		return bSpawned;
	}

	// spawn a common zombie
	EnableManualSpawnOverride();
	CBaseCombatCharacter *pCombatCharacter = TheZombieManager->SpawnCommonZombie( area, vSpawnAt, ZombieManager::DIRECTIVE_NONE );
	if ( pCombatCharacter )
	{
		DisableManualSpawnOverride();

		if( nPreWound >= 0 )
		{
			if( Infected *pInfected = pCombatCharacter->MyInfectedPointer() )
			{
				pInfected->SetLimbForce( vec3_origin );
				pInfected->RequestWound( nPreWound );
			}
		}

		if (bRagdoll)
		{
			CTakeDamageInfo info(pCombatCharacter,pCombatCharacter,10000,DMG_CRUSH);
			Vector forceVector(0,0,1);
			pCombatCharacter->BecomeRagdoll(info, forceVector);
		}

		return true;
	}

	// Failing that, spawn in a random spot in the closest nav area
	area = static_cast< TerrorNavArea * >( TheNavMesh->GetNearestNavArea( vSpawnAt ) );
	if ( area )
	{
		vSpawnAt = area->FindRandomSpot() + spawnOffset;
		bSpawned = TheZombieManager->SpawnCommonZombie( area, vSpawnAt, ZombieManager::DIRECTIVE_NONE ) != NULL;
	}

	DisableManualSpawnOverride();
	return bSpawned;
}

static bool ParseHelperTypeCheck( ScriptVariant_t vVal, VariantDataType_t eFt, const char *pKeyName )
{
	if ( vVal.GetType() == eFt )
		return true;
	Warning("Wrong field type (%s) for <%s> in HUD Table", VariantFieldTypeName( vVal.GetType() ), pKeyName );
	return false;
}

extern void SpawnBackgroundZombies( int spawnCount, bool inPlainSight );

// call from script to 
bool Script_ZSpawn( HSCRIPT hZSpawnTable )
{
	ScriptVariant_t vData;
	Vector vAt;
	QAngle qAng;
	int iZType = -1;
	bool bFound;

	bFound = false;
	if ( g_pScriptVM->GetValue( hZSpawnTable, "type", &vData) )
	{
		if ( ParseHelperTypeCheck( vData, FIELD_INTEGER, "type") )
		{
			iZType = vData;
			bFound = true;
		}
	}
	if (!bFound)
	{
		Msg("ScriptWarning: Can't ZSpawn without a type\n");
		return false;
	}

	bFound = false;
	if ( g_pScriptVM->GetValue( hZSpawnTable, "pos", &vData) )
	{
		if ( ParseHelperTypeCheck( vData, FIELD_VECTOR, "pos") )
		{
			vAt = vData;
			bFound = true;
		}
	}
	else // if ( g_pScriptVM->GetValue(hZSpawnTable, "auto_pos", &vData) )
	{
		if (iZType == ZOMBIE_NORMAL)
		{
			SpawnBackgroundZombies( 1, false );
			return true;
		}
		else if (iZType <= ZOMBIE_NORMAL || iZType >= NUM_ZOMBIE_CLASSES)
		{
			Warning( "Can't auto_pos for type %d\n", iZType);
			return false;
		}
		else if ( (bool)vData )
		{
			const int retries = 5;
			if ( !TheZombieManager->GetRandomPZSpawnPosition( (ZombieClassType)iZType, retries, NULL, &vAt ) )
			{
				Warning( "Couldn't find a spawn pos for type %d in %d tries\n", iZType, retries );
				return false;
			}
			bFound = true;
		}
	}

	if (!bFound)
	{   // should allow spawn by name of entity to spawn at, too

		Msg("ScriptWarning: Can't ZSpawn without a position\n");
		return false;
	}

	if ( g_pScriptVM->GetValue( hZSpawnTable, "ang", &vData) )
	{
		if ( ParseHelperTypeCheck( vData, FIELD_QANGLE, "ang") )
			qAng = vData;
	}
	else 
		qAng = QAngle(0,0,0);

	return ZSpawnCore( iZType, vAt, qAng, -1, false, false, false );
}

//--------------------------------------------------------------------------------------------------------------
CON_COMMAND_F( z_spawn, "<tank|boomer|smoker|witch|hunter|spitter|jockey|charger|mob|common> <auto> <ragdoll> <area>.  Spawns the specified zombie(s) under your cursor, or out in the world/in the targetted nav area if auto or area is specified.", FCVAR_CHEAT )
{
	if ( IsExternalArtBuild() )
	{
		return;
	}
	CBasePlayer *commandIssuer = UTIL_GetCommandClient();
	if( commandIssuer == NULL )
	{
		return;
	}

	Vector spawnOffset = Vector( 0, 0, ZombieSpawnHeight.GetFloat() );

	trace_t tr;
	Vector forward;
	commandIssuer->EyeVectors( &forward );

	float flMaxForwardTrace = 10000;
	UTIL_TraceLine( commandIssuer->EyePosition(), commandIssuer->EyePosition() + forward * flMaxForwardTrace, MASK_ZOMBIESOLID, commandIssuer, COLLISION_GROUP_NONE, &tr );

	if(ZombieSpawnConstDistance.GetFloat() >= 0)
	{
		// pretend that the trace ended somewhere else
		tr.endpos = commandIssuer->EyePosition() + forward * ZombieSpawnConstDistance.GetFloat();
		tr.fraction = ZombieSpawnConstDistance.GetFloat() / flMaxForwardTrace;
	}

	if ( tr.fraction != 1.0 )
	{
		QAngle spawnAngles = QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f );
		Vector spawnPos( tr.endpos + spawnOffset );
		const char *zombieName = "Common";
		int zombieType = ZOMBIE_NORMAL;
		int nPreWound = -1;

		if ( args.ArgC() >= 2 )
		{
			zombieName = args[1];
			
			if ( FStrEq( "mob", zombieName ) )
			{
				zombieType = ZSPAWN_MOB;
				ZSpawnCore( ZSPAWN_MOB, spawnPos, spawnAngles, nPreWound, false, false, false );
				return;
			}

			zombieType = GetZombieClassFromName( zombieName );

			if( args.ArgC() >= 4 && FStrEq( args[2], "wound" ) )
			{
				nPreWound = atoi( args[3] );
			}
		}

		bool isAutoSpawn = false, isRagdoll = false;
		bool isAreaSpawn = false;
		for(int i = 2; i < args.ArgC(); ++i)
		{
			isAutoSpawn = isAutoSpawn || (0==strcmpi(args.Arg(i),"auto"));
			isRagdoll   = isRagdoll || (0==strcmpi(args.Arg(i),"ragdoll"));
			isAreaSpawn = isAreaSpawn || (0==strcmpi(args.Arg(i),"area"));
		}

		if( g_bSpawnAtConstPos )
		{
			spawnPos = g_vConstSpawnPos;
		}

		if( g_bSpawnAtConstAng )
		{
			spawnAngles = QAngle( 0.0f, g_flConstSpawnAng, 0.0f );
		}

#if 0
		// what is up with this!!!
		if ( isAutoSpawn )
		{
			const int retries = 5;
			if ( !TheZombieManager->GetRandomPZSpawnPosition( (ZombieClassType) zombieType, retries, NULL, &spawnPos ) )
			{
				Warning( "Couldn't find a %s Spawn position in %d tries\n", zombieName, retries );
				return;
			}
		}
#endif

		if ( FStrEq( zombieName, "witch_bride" ) )
			zombieType = ZSPAWN_WITCHBRIDE;

		ZSpawnCore( zombieType, spawnPos, spawnAngles, nPreWound, isAutoSpawn, isRagdoll, isAreaSpawn );
	}
}


//--------------------------------------------------------------------------------------------------------------
CON_COMMAND_F( z_spawn_old, "[OLD VERSION] <tank|boomer|smoker|witch|hunter|spitter|jockey|charger|mob|common> <auto> <ragdoll> <area>.  Spawns the specified zombie(s) under your cursor, or out in the world/in the targetted nav area if auto or area is specified.", FCVAR_CHEAT )
{
	if ( IsExternalArtBuild() )
	{
		return;
	}
	CBasePlayer *commandIssuer = UTIL_GetCommandClient();
	if( commandIssuer == NULL )
	{
		return;
	}

	Vector spawnOffset = Vector( 0, 0, ZombieSpawnHeight.GetFloat() );

	trace_t tr;
	Vector forward;
	commandIssuer->EyeVectors( &forward );

	float flMaxForwardTrace = 10000;
	UTIL_TraceLine( commandIssuer->EyePosition(), commandIssuer->EyePosition() + forward * flMaxForwardTrace, MASK_ZOMBIESOLID, commandIssuer, COLLISION_GROUP_NONE, &tr );

	if(ZombieSpawnConstDistance.GetFloat() >= 0)
	{
		// pretend that the trace ended somewhere else
		tr.endpos = commandIssuer->EyePosition() + forward * ZombieSpawnConstDistance.GetFloat();
		tr.fraction = ZombieSpawnConstDistance.GetFloat() / flMaxForwardTrace;
	}

	if ( tr.fraction != 1.0 )
	{
		int nPreWound = -1;

		ZombieClassType zombieType = ZOMBIE_NORMAL;
		const char *zombieName = "Common";
		if ( args.ArgC() >= 2 )
		{
			zombieName = args[1];

			if ( FStrEq( "mob", zombieName ) )
			{
				TheZombieManager->SpawnMob( TheDirector->GetCommonInfectedLimit() );
				return;
			}

			zombieType = GetZombieClassFromName( zombieName );

			if( args.ArgC() >= 4 && FStrEq( args[2], "wound" ) )
			{
				nPreWound = atoi( args[3] );
			}
		}

		bool isAutoSpawn = false, isRagdoll = false;
		bool isAreaSpawn = false;
		for(int i = 2; i < args.ArgC(); ++i)
		{
			isAutoSpawn = isAutoSpawn || (0==strcmpi(args.Arg(i),"auto"));
			isRagdoll   = isRagdoll || (0==strcmpi(args.Arg(i),"ragdoll"));
			isAreaSpawn = isAreaSpawn || (0==strcmpi(args.Arg(i),"area"));
		}

		Vector spawnPos( tr.endpos + spawnOffset );
		QAngle spawnAngles = QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f );

		if( g_bSpawnAtConstPos )
		{
			spawnPos = g_vConstSpawnPos;
		}

		if( g_bSpawnAtConstAng )
		{
			spawnAngles = QAngle( 0.0f, g_flConstSpawnAng, 0.0f );
		}

		if ( isAutoSpawn )
		{
			const int retries = 5;
			if ( !TheZombieManager->GetRandomPZSpawnPosition( zombieType, retries, NULL, &spawnPos ) )
			{
				Warning( "Couldn't find a %s Spawn position in %d tries\n", zombieName, retries );
				return;
			}
		}

		// check that there is room to put a zombie here
		UTIL_TraceHull( spawnPos, spawnPos, 
			VEC_HULL_MIN, 
			VEC_HULL_MAX, 
			MASK_ZOMBIESOLID, NULL, COLLISION_GROUP_NONE, &tr );

		TerrorNavArea *area = static_cast< TerrorNavArea * >( TheNavMesh->GetNearestNavArea( spawnPos ) );
		if ( tr.startsolid || tr.fraction < 1.0f )
		{
			if ( area )
			{
				spawnPos = area->FindRandomSpot() + spawnOffset;
			}
		}

		if ( zombieType == ZOMBIE_WITCH )
		{
			if ( isRagdoll )
			{
				Warning("ragdoll flag is not implemented\n");
			}

			s_ManualSpawn = true;
			TheZombieManager->SpawnWitch( spawnPos, spawnAngles );
			s_ManualSpawn = false;
			return;
		}

		if ( FStrEq( zombieName, "witch_bride" ) )
		{
			s_ManualSpawn = true;
			TheZombieManager->SpawnWitchBride( spawnPos, spawnAngles );
			s_ManualSpawn = false;
			return;
		}

		if ( zombieType == ZOMBIE_TANK || IsSpecialType( zombieType ) )
		{
			if ( isRagdoll )
			{
				Warning("ragdoll flag is not implemented");
			}

			SpawnablePZScan scan( SpawnablePZScan::SPAWN_HUMANS, zombieType );
			ForEachTerrorPlayer( scan );
			CTerrorPlayer *humanPZ = scan.GetSpawnablePZ();
			if ( humanPZ && ( ZombieDebugTankSpawn.GetBool() || zombieType != ZOMBIE_TANK ) && !tank_raffle_debug.GetBool() )
			{
				humanPZ->State_Transition( STATE_ACTIVE );

				humanPZ->SetAbsOrigin( spawnPos );
				humanPZ->SetAbsAngles( spawnAngles );

				// the NextBot player Spawn uses this to get the position to place the spawned entity
				TheZombieManager->SetZombieSpawnPos( humanPZ->GetAbsOrigin() );

				g_ZombieClass = zombieType;
				humanPZ->MarkForRelocation();		// used to indicate that we shouldn't calculate what our zombieclass should be in ::Spawn
				humanPZ->SetRelocationHealth( -1 );	// we want to recalc what our health should be
				humanPZ->SetRelocationAbilityTime( -1 );
				humanPZ->Spawn();
				if ( z_spawn_health.GetInt() > 0 )
				{
					humanPZ->SetHealth( z_spawn_health.GetInt() );
				}
				humanPZ->Teleport( &spawnPos, &spawnAngles, &vec3_origin );

				TheZombieManager->ClearZombieSpawnPos();

				return;
			}

			s_ManualSpawn = true;

			if ( zombieType == ZOMBIE_TANK )
			{
				CTerrorPlayer *pTank = NULL;
				if ( area && isAreaSpawn )
				{
					pTank = TheZombieManager->SpawnTank( area, spawnAngles );
				}
				else
				{
					pTank = TheZombieManager->SpawnTank( spawnPos, spawnAngles );
				}
				TheDirector->TryOfferingTankBot( pTank );
			}
			else
			{

				if ( area && isAreaSpawn )
				{
					TheZombieManager->SpawnSpecial( zombieType, area, spawnAngles );
				}
				else
				{
					TheZombieManager->SpawnSpecial( zombieType, spawnPos, spawnAngles );
				}
			}

			s_ManualSpawn = false;
			return;
		}

		// spawn a common zombie
		s_ManualSpawn = true;
		CBaseCombatCharacter *pCombatCharacter = TheZombieManager->SpawnCommonZombie( area, spawnPos, ZombieManager::DIRECTIVE_NONE );
		if ( pCombatCharacter )
		{
			s_ManualSpawn = false;

			if( nPreWound >= 0 )
			{
				if( Infected *pInfected = pCombatCharacter->MyInfectedPointer() )
				{
					pInfected->SetLimbForce( vec3_origin );
					pInfected->RequestWound( nPreWound );
				}
			}

			if(isRagdoll)
			{
				CTakeDamageInfo info(pCombatCharacter,pCombatCharacter,10000,DMG_CRUSH);
				Vector forceVector(0,0,1);
				pCombatCharacter->BecomeRagdoll(info, forceVector);
			}

			return;
		}

		// Failing that, spawn in a random spot in the closest nav area
		area = static_cast< TerrorNavArea * >( TheNavMesh->GetNearestNavArea( spawnPos ) );
		if ( area )
		{
			spawnPos = area->FindRandomSpot() + spawnOffset;
			TheZombieManager->SpawnCommonZombie( area, spawnPos, ZombieManager::DIRECTIVE_NONE );
		}

		s_ManualSpawn = false;
	}
}

// nasty globals to pass info to Spawn()
bool g_IsZombieSpawnMobRush = false;
ZombieClassType g_ZombieClass = ZOMBIE_NORMAL;

ZombieManager *TheZombieManager = NULL;

//-------------------------------------------------------------------------------------------------
void InstallBotControl( void )
{
	if ( TheZombieManager != NULL )
		delete TheZombieManager;

	TheZombieManager = new ZombieManager;
}


//-------------------------------------------------------------------------------------------------
void RemoveBotControl( void )
{
	if ( TheZombieManager != NULL )
		delete TheZombieManager;

	TheZombieManager = NULL;
}


//-------------------------------------------------------------------------------------------------
ZombieManager::ZombieManager( void )
{
	ResetPopulationCounter();
}


//-------------------------------------------------------------------------------------------------
ZombieManager::~ZombieManager()
{
}


//-------------------------------------------------------------------------------------------------
/**
 * Invoked when a map has just been loaded
 */
void ZombieManager::ServerActivate( void )
{
	ClearZombieSpawnPos();
	g_IsZombieSpawnMobRush = false;
	m_isReplacingTank = false;
	m_isSpawningAllowed = true;
	m_bNavAttributesChanged = false;


	m_megaMobDelayTimer.Invalidate();
	m_isMobPending = false;
	m_causeOfMob = NULL;
	
	for( int i=0; i<NUM_LOCATION_TYPES; ++i )
	{
		m_spawnSet[ i ].RemoveAll();
		m_spawnSetTimer[ i ].Invalidate();
	}

	m_pendingMobTimer.Invalidate();
	m_pendingMobCount = 0;
	m_mobSpawnAreaTimer.Invalidate();
	m_mobSpawnAreas.RemoveAll();
	m_recentMobSpawnAreas.RemoveAll();

	m_nPendingAmbientMobCount = 0;
	m_ambientMobTimer.Invalidate();
	m_pAmbientMobSpawnArea = NULL;

	ResetPopulationCounter();
	CollateNavAreas();

	m_commonInfectedSpawnDirective = DIRECTIVE_NONE;
	
	m_iFallenSurvivorCount = 0;
	m_FallenSurvivorSuppressTimer.Invalidate();

	m_iSpawnDirectionFilter = 0xff;
	m_iSpecialsSpawned = 0;

	m_preferredMobPosition = vec3_origin;
	m_preferredMobPositionRange = 1000.f;
}


//-------------------------------------------------------------------------------------------------
//
// Invoked when a new round begins
//
void ZombieManager::RestartRound( void )
{
	ClearZombieSpawnPos();
	g_IsZombieSpawnMobRush = false;
	m_isReplacingTank = false;
	m_isSpawningAllowed = true;

	m_isMobPending = false;
	m_causeOfMob = NULL;

	m_pendingMobTimer.Invalidate();
	m_pendingMobCount = 0;

	m_ambientMobTimer.Invalidate();
	m_nPendingAmbientMobCount = 0;
	m_pAmbientMobSpawnArea = NULL;

	m_bJimmySpawned = false;

	ResetPopulationCounter();

	m_megaMobDelayTimer.Invalidate();

	for( int i=0; i<NUM_LOCATION_TYPES; ++i )
	{
		m_spawnSet[ i ].RemoveAll();
		m_spawnSetTimer[ i ].Invalidate();
	}

	m_iFallenSurvivorCount = 0;
	m_FallenSurvivorSuppressTimer.Invalidate();

	m_iSpawnDirectionFilter = 0xff;
}


//--------------------------------------------------------------------------------------------------------
void ZombieManager::OnChangelevelStart( void )
{
	m_isSpawningAllowed = false;
}

//--------------------------------------------------------------------------------------------------------
void ZombieManager::CollateNavAreas( void )
{
	// collect all FINALE and BATTLEFIELD areas for use during the finale
	m_finaleSpawnSet.RemoveAll();
	m_battlefieldSpawnSet.RemoveAll();
	m_positionalSpawnSet.RemoveAll();      // we wont fill this in until later, but need to clear since changing base areas here

	// setup direction information here as well - next step get this info from a map entity
	Vector vOrigin = Vector(0,0,0);
	Vector vOrient = Vector(1,0,0);

	CBaseEntity *pCompass = gEntList.FindEntityByName( NULL, "Compass" );
	if (pCompass)
	{
		vOrigin = pCompass->GetAbsOrigin();
		AngleVectors( pCompass->GetAbsAngles(), &vOrient );
//		Msg("Picking up %f %f %f and %f %f %f from Compass\n", vOrigin.x, vOrigin.y, vOrigin.z, vOrient.x, vOrient.y, vOrient.z );
	}

	float compass_north = atan2f( vOrient.x, vOrient.y );
//	Msg( "Compass North is %f\n", compass_north );

	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) &&
			!area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE | TerrorNavArea::SPAWN_RESCUE_CLOSET ) )
		{
			m_finaleSpawnSet.AddToTail( area );
		}

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD ) &&
			!area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE | TerrorNavArea::SPAWN_RESCUE_CLOSET ) )
		{
			m_battlefieldSpawnSet.AddToTail( area );
		}

		// Store direction info in each nav area, so we can filter spawns later
		Vector delta = area->GetCenter() - vOrigin;
		float ang = atan2f( delta.x, delta.y ) + M_PI / 8.0f; // add pi to make us 0-2pi, then pi/8 to center arcs
		ang = ang - compass_north + 2 * M_PI;
		int direction_code = (int) (ang / ( 2 * M_PI / 8.0f ) );   // break into 8ths of the circle
		direction_code %= 8;
//		Msg(" dir %d from %f (vec %f %f %f)\n", direction_code, ang, delta.x, delta.y, delta.z );
		area->SetSpawnAttributes( direction_code << 24 );  // @TODO: change this 24 to a _SHIFT constant
	}
//	Msg( " Collated all NavAreas " );
}

class CollectPositionalAreas
{
public:
	CollectPositionalAreas( NavAreaVector *pCollectVec )
	{
		m_pCollectVec = pCollectVec;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >( baseArea );

		m_pCollectVec->AddToTail( area );
		return true;
	}

private:
	NavAreaVector* m_pCollectVec;
};

// @TODO: support a "is visible" flag or something so you can try to avoid spawning in sight?
void ZombieManager::AddToPositionalSpawnSet( bool bClear, const Vector & vCenter, float fRad )
{
	if (bClear)
		m_positionalSpawnSet.RemoveAll();
	CollectPositionalAreas collector( &m_positionalSpawnSet );
	TheNavMesh->ForAllAreasInRadius( collector, vCenter, fRad );
	//	DevMsg("Note: CreatePositional ended up with %d areas from rad %f at %f %f %f\n", m_positionalSpawnSet.Count(), fRad, vCenter.x, vCenter.y, vCenter.z );
}

//--------------------------------------------------------------------------------------------------------
void ZombieManager::OnNavAttributesChanged( void )
{
	CollateNavAreas();
}

//-------------------------------------------------------------------------------------------------
/**
 * attempt to relocate a human tank that has frustrated out.  Returns true if the PZ has been successfully replaced.
 */
bool ZombieManager::ReplaceTank( CTerrorPlayer *oldTank, CTerrorPlayer *replacementTank )
{
	return Named::ZombieManager_ReplaceTank.Invoke( [&]() -> bool
	{
	if ( !oldTank->IsAlive() || !oldTank->IsA( ZOMBIE_TANK ) || !replacementTank)
		return false;

	Vector origin = oldTank->GetAbsOrigin();
	bool crouch = oldTank->IsDucked();
	int health = oldTank->GetHealth();

	oldTank->CullZombie();

	// spawn in the previously-dead zombie
	g_ZombieClass = ZOMBIE_TANK;
	m_isReplacingTank = true;
	SetZombieSpawnPos( origin );

	// respawn the zombie
	replacementTank->State_Transition( STATE_ACTIVE );
	replacementTank->Spawn();

	ClearZombieSpawnPos();

	replacementTank->SetHealth( health );
	m_isReplacingTank = false;

	// replacement should duck if we were
	if ( crouch )
	{
		replacementTank->m_Local.m_bDucked = true;
		replacementTank->m_Local.m_bDucking = false;
		replacementTank->AddFlag( FL_DUCKING );
		replacementTank->SetCollisionBounds( VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
	}

	oldTank->SetObserverTarget( replacementTank );

	return true;
	}, this, oldTank, replacementTank );
}


//-------------------------------------------------------------------------------------------------
/**
 * attempt to relocate a PZ that is too far from the survivors.  Returns true if the PZ has been successfully relocated.
 */
bool ZombieManager::RelocateZombie( CTerrorPlayer *zombie )
{
	if ( !zombie->IsAlive() || zombie->IsA( ZOMBIE_TANK ) || zombie->GetTeamNumber() != TEAM_ZOMBIE )
		return false;

	const NavAreaVector &spawnSet = CollectSpawnAreas( SPECIALS_IN_FRONT_OF_SURVIVORS, zombie->GetClass() );

	if (spawnSet.Count())
	{
		int which = RandomInt( 0, spawnSet.Count()-1 );
		TerrorNavArea *area = (TerrorNavArea *)spawnSet[ which ];

		// spawn in the air a bit to handle slopes better
		Vector pos = area->FindRandomSpot() + Vector( 0, 0, 5.0f );

		// check that there is room to put a zombie here
		if ( !CanZombieSpawnHere( pos, area, zombie->GetClass(), false, zombie ) )
		{
			if (ZombieDebug.GetBool())
			{
				Msg( "RelocateOrCullZombie: Spot blocked (%.0f, %.0f, %.0f) for a %s%s\n",
					pos.x, pos.y, pos.z,
					"(mob) ",
					ZombieClassName( zombie->GetClass() ) );
			}
			return false;	
		}

		// PC zombies spawn facing the nearest visible survivor (or nearest survivor, if none are visible)
		QAngle angles = zombie->GetAbsAngles();
		ClosestPlayerScan scan( pos, TEAM_SURVIVOR );
		ForEachPlayer( scan );

		CBasePlayer *target = scan.GetPlayer();
		if ( target )
		{
			VectorAngles( target->GetAbsOrigin() - pos, angles );
		}

		zombie->Teleport( &pos, &angles, &vec3_origin );
		zombie->m_Local.m_vecPunchAngle = vec3_angle;
		TerrorGameRules()->OnPlayerTeleported( zombie );

		IGameEvent *event = gameeventmanager->CreateEvent( "relocated" );
		if( event )
		{
			event->SetInt( "userid", zombie->GetUserID() );
			gameeventmanager->FireEvent( event );
		}
		return true;
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
/**
 * Returns a random position for PZ spawning.
 */
bool ZombieManager::GetRandomPZSpawnPosition( ZombieClassType zombieClass, int numTries, CTerrorPlayer *zombie, Vector *pos ) const
{
	return Named::ZombieManager_GetRandomPZSpawnPosition.Invoke( [&]() -> bool
	{
	if ( !pos )
		return false;
				    
	MobLocationType location;

	if ( ( TheDirector->IsFinale() || TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() || TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive() ) && 
		 !( zombieClass == ZOMBIE_TANK && TheDirector->GetScriptedEventManager()->IsGauntletFinale() ) )
	{
		location = SPECIALS_ANYWHERE;
	}
	else
	{
		location = SPECIALS_IN_FRONT_OF_SURVIVORS;
	}

	if ( TheDirector->GetScriptedEventManager()->IsGauntletFinaleEscape() )
	{
		location = SPECIALS_ANYWHERE;
	}

	if ( CTerrorGameRules::IsVersusMode() && TheDirector->IsFinale() )
	{
		if ( !TheDirector->GetScriptedEventManager()->IsGauntletFinale() )
		{
			location = VERSUS_FINALE_DISTANCE;
		}
		else
		{
			location = SPECIALS_IN_FRONT_OF_SURVIVORS;
		}
	}

	if ( zombieClass == ZOMBIE_SMOKER )
	{
		// smokers like to be high above it all
		location = ABOVE_SURVIVORS;
	}

	if ( zombieClass == ZOMBIE_CHARGER )
	{
		// Sneaky chargers sometimes come from behind.
		if( RandomInt( 1,100 ) <= 10 )
		{
			location = BEHIND_SURVIVORS;
		}
	}

	MobLocationType preferredLocation = GetPreferredSpecialDirection();
	if ( preferredLocation != NO_PREFERENCE )
	{
		location = preferredLocation;
	}

	const NavAreaVector *spawnSet = &CollectSpawnAreas( location, zombieClass );
	if ( !spawnSet->Count() )
	{
		spawnSet = &CollectSpawnAreas( SPECIALS_ANYWHERE, zombieClass );
	}

	// If this is a gauntlet finale, try exhaustively to place this tank forward.
	bool bMustSpawnTankForward = false;
	if( TheDirector->GetScriptedEventManager()->IsGauntletFinale() && zombieClass == ZOMBIE_TANK && !TheDirector->GetChallengeMode()->TankRun() )
	{
		bMustSpawnTankForward = true;
		numTries += 5;// A few more tries.
	}
									    
	if ( spawnSet->Count() )
	{
		for( int i=0; i<numTries; ++i )
		{
			if ( i > 2*numTries/3 && !bMustSpawnTankForward )
			{
				// for the last third of the tries, fall back to looking anywhere
				spawnSet = &CollectSpawnAreas( SPECIALS_ANYWHERE, zombieClass );
				if ( !spawnSet->Count() )
					break;
			}
							    
			int which = RandomInt( 0, spawnSet->Count()-1 );
			TerrorNavArea *spawnArea = (TerrorNavArea *)(*spawnSet)[ which ];
			*pos = spawnArea->FindRandomSpot();
			if ( CanZombieSpawnHere( *pos, spawnArea, zombieClass, true, zombie ) )
			{
				return true;
			}

			// If it's sloped, go up a step hight and try again
			if ( !spawnArea->HasAttributes( NAV_MESH_MOSTLY_FLAT ) )
			{
				pos->z += StepHeight;

				if ( CanZombieSpawnHere( *pos, spawnArea, zombieClass, true, zombie ) )
				{
					return true;
				}
			}
		}
	}

	if (ZombieDebug.GetBool())
	{
		Msg( "ZombieManager::GetRandomPZSpawnPosition failed! type: %s spawn set count: %d tries: %d location requirement: %d\n", ZombieClassName( zombieClass ), spawnSet->Count(), numTries, location );
	}

	return false;
	}, this, zombieClass, numTries, zombie, pos );
}


//--------------------------------------------------------------------------------------------------------
// play some mob spawn music
class MobSpawnMusic
{
public:
	MobSpawnMusic ( int size, int location )
	{
		m_mobSize = size;
		m_locationType = location;
	}
	bool operator() ( CTerrorPlayer *survivor )
	{
		if( !CTerrorGameRules::HasPlayerControlledZombies() && survivor->GetTeamNumber() != TEAM_SURVIVOR )
			return true;

		if ( survivor->GetMusic() )
		{
			survivor->GetMusic()->OnMobSpawn(m_mobSize, m_locationType);
		}
		return true;
	}
	int m_mobSize;
	int m_locationType;
};

//-------------------------------------------------------------------------------------------------
/**
 * Spawn a mob to rush the Survivors
 */
void ZombieManager::SpawnMob( int count )
{
	return Named::ZombieManager_SpawnMob.Invoke( [&]() -> void
	{
	if ( IsExternalArtBuild() )
	{
		return;
	}

	UTIL_LogPrintf( "%3.2f: (MOB) SpawnMob requested of size %d.\n", gpGlobals->curtime, count );

	m_pendingMobCount += count;

	int maxPending = TheDirector->GetMaxPendingMobCount();
	if ( maxPending > 0 )
	{
		m_pendingMobCount = MIN( m_pendingMobCount, maxPending );
	}

	UTIL_LogPrintf( "%3.2f: (MOB) SpawnMob pending count is now %d.\n", gpGlobals->curtime, m_pendingMobCount );

	if ( m_pendingMobCount >= ZombieMobMinNotifyCount.GetInt() )
	{
		// invoke OnMobSpawned() for players
		MobAlert alert( MobAlert::MOB_NORMAL );
		ForEachTerrorPlayer( alert );

	}

	// In general, it is scarier to spawn the mob behind the Survivors,
	// since wanderers are typically cleared out as the team moves through
	// thus leaving wanderers ahead and the mob behind.
	// However, every now and then let the mob come from anywhere.

	// Any Vscript overrides have precedence (sjb)
	m_pendingMobLocation = GetPreferredMobDirection();

	if ( m_pendingMobLocation == NEAR_POSITION )
	{
		m_preferredMobPosition = GetPreferredMobPosition();
		m_preferredMobPositionRange = GetPreferredMobPositionRange();
	}

	// NO_PREFERENCE means that the vscript didn't specify the direction, so the director
	// just does what it would normally do when picking a mob direction.
	if( m_pendingMobLocation == NO_PREFERENCE )
	{
		if ( TheDirector->GetScriptedEventManager()->IsGauntletFinale() && !TheDirector->GetScriptedEventManager()->IsGauntletFinaleEscape() )
		{
			m_pendingMobLocation = IN_FRONT_OF_SURVIVORS;
		}
		else
		{
			if ( RandomFloat( 0.0f, 100.0f ) < ZombieSpawnMobsBehindChance.GetFloat() )
			{
				m_pendingMobLocation = BEHIND_SURVIVORS;
			}
			else
			{
				m_pendingMobLocation = ANYWHERE;
			}
		}
	}

	// choose a new place for this mob to spawn
	m_mobSpawnAreas.RemoveAll();
	m_recentMobSpawnAreas.RemoveAll();

	MobSpawnMusic music(m_pendingMobCount, m_pendingMobLocation);
	ForEachTerrorPlayer(music);

	CL4D_GameStats.Event_MobSpawned();
	}, this, count );
}


//-------------------------------------------------------------------------------------------------
/**
 * Spawn a mob to attack the IT victim
 */
void ZombieManager::SpawnITMob( int count )
{
	return Named::ZombieManager_SpawnITMob.Invoke( [&]() -> void
	{
	UTIL_LogPrintf( "%3.2f: (MOB) SpawnITMob requested of size %d.\n", gpGlobals->curtime, count );

	if ( m_pendingMobCount < count )
	{
		// top off pending mob - if there are already enough, they will be redirected
		m_pendingMobCount = count;
	}

	UTIL_LogPrintf( "%3.2f: (MOB) SpawnITMob will make %d.\n", gpGlobals->curtime, m_pendingMobCount );

	m_pendingMobLocation = NEAR_IT_VICTIM;

	// choose a new place for this mob to spawn
	m_mobSpawnAreas.RemoveAll();
	m_recentMobSpawnAreas.RemoveAll();
	}, this, count );
}

 
//-------------------------------------------------------------------------------------------------
/**
 * Spawn a giant mob
 */
void ZombieManager::SpawnMegaMob( void )
{
	// wait a moment before sending the mob
	m_megaMobDelayTimer.Start( RandomFloat( 2.0f, 4.0f ) );
}


//--------------------------------------------------------------------------------------------------------
class AmbientMobSpawned
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		player->GetMusic()->OnAmbientMobSpawn();
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
// Create a small-ish mob somewhere nearby, but not threatening to the players. On a rooftop, the other
// end of an alley, etc. These Infected are designed to run to a specific destination and remove themselves.
// This feature is very tolerant of failure. If it can't do something that it wants to do, it just tries
// again some other time, no big deal.
//--------------------------------------------------------------------------------------------------------
void ZombieManager::SpawnAmbientMob( int count )
{
	if( !CTerrorGameRules::IsGenericCooperativeMode() )
	{
		// Only useful in coop.
		return;
	}
	if( TheDirector->IsFinale() || TheDirector->GetScriptedEventManager()->IsGauntletFinale() )
	{
		// Can't do this now. Try later.
		return;
	}

	// Don't add to the mob size or we could get a massive mob if the past few attempts to build an ambient
	// mob have failed and left residual counts.
	m_nPendingAmbientMobCount = count;
}

//--------------------------------------------------------------------------------------------------------
void ZombieManager::GiveUpOnAmbientMob()
{
	// Ambient mobs are considered a flourish and therefore give up if some set of circumstances
	// prevent us from properly spawning them. They don't make any effort to recover, they just
	// try again later.
	m_nPendingAmbientMobCount = 0;
	m_pAmbientMobSpawnArea = NULL;
}

//--------------------------------------------------------------------------------------------------------
bool ZombieManager::FindValidSpawnPosition( const TerrorNavArea *area, int numRetries, Vector *spawnPosition, bool bTryCenterFirst )
{
	for ( int i=0; i<numRetries; ++i )
	{
		Vector pos;
		if( i == 0 && bTryCenterFirst )
		{
			pos = area->GetCenter();
			pos.z += 10.0f;
		}
		else
		{
			pos = area->FindRandomSpot();
		}

		if ( EntityPlacementTest( NULL, pos, *spawnPosition, false, MASK_ZOMBIESOLID, NULL, DIST_EPSILON ) )
		{
			return true;
		}
	}

	return false;
}


//---------------------------------------------------------------------------------------------------------------------------
CBaseCombatCharacter *ZombieManager::SpawnWitch( const TerrorNavArea *area, const QAngle &angles, bool bTryCenterFirst )
{
	Vector pos;
	const int NumRetries = 10;
	if ( !FindValidSpawnPosition( area, NumRetries, &pos, bTryCenterFirst ) )
	{
		Warning( "Failed to find a witch spawn position in area %d\n", area->GetID() );
		return NULL;
	}

	return SpawnWitch( pos, angles );
}


//---------------------------------------------------------------------------------------------------------------------------
CBaseCombatCharacter *ZombieManager::SpawnWitch( const Vector &input_pos, const QAngle &input_angles )
{
	auto runOriginal = [&]( const Vector &pos, const QAngle &angles ) -> CBaseCombatCharacter *
	{
	int witchLimit = TheDirector->GetWitchLimit();
	if ( witchLimit >= 0 && TheDirector->GetWitchCount() >= witchLimit )
		return NULL;

	Infected *witch = (Infected *)CreateEntityByName( "witch" );
	if ( witch == NULL )
	{
		return NULL;
	}

	witch->SetAbsOrigin( pos );
	witch->SetAbsAngles( angles );
	DispatchSpawn( witch );

	CL4D_GameStats.Event_SpawnZombie( ZOMBIE_WITCH, 1 );

	return witch;
	};
	if ( Named::ZombieManager_SpawnWitch.m_Listener )
	{
		Vector pos = input_pos;
		QAngle angles = input_angles;
		return Named::ZombieManager_SpawnWitch.Invoke( [&]() { return runOriginal( pos, angles ); },
			this, pos, angles );
	}
	return runOriginal( input_pos, input_angles );
}


//---------------------------------------------------------------------------------------------------------------------------
CBaseCombatCharacter *ZombieManager::SpawnWitchBride( const Vector &input_pos, const QAngle &input_angles )
{
	auto runOriginal = [&]( const Vector &pos, const QAngle &angles ) -> CBaseCombatCharacter *
	{
	int witchLimit = TheDirector->GetWitchLimit();
	if ( witchLimit == 0 )
		return NULL;

	Infected *witch = (Infected *)CreateEntityByName( "witch" );
	if ( witch == NULL )
	{
		return NULL;
	}

	witch->SetAbsOrigin( pos );
	witch->SetAbsAngles( angles );
	witch->AddInfectedFlags( INFECTED_FLAG_WITCH_BRIDE );
	DispatchSpawn( witch );

	return witch;
	};
	if ( Named::ZombieManager_SpawnWitchBride.m_Listener )
	{
		Vector pos = input_pos;
		QAngle angles = input_angles;
		return Named::ZombieManager_SpawnWitchBride.Invoke( [&]() { return runOriginal( pos, angles ); },
			this, pos, angles );
	}
	return runOriginal( input_pos, input_angles );
}


//---------------------------------------------------------------------------------------------------------------------------
CTerrorPlayer *ZombieManager::SpawnTank( const TerrorNavArea *area, const QAngle &angles, bool bTryCenterFirst )
{
	Vector pos;
	const int NumRetries = 10;
	if ( !FindValidSpawnPosition( area, NumRetries, &pos, bTryCenterFirst ) )
	{
		Warning( "Failed to find a tank spawn position in area %d\n", area->GetID() );
		return NULL;
	}

	return SpawnTank( pos, angles );
}


//---------------------------------------------------------------------------------------------------------------------------
CTerrorPlayer *ZombieManager::SpawnTank( const Vector &input_pos, const QAngle &input_angles )
{
	auto runOriginal = [&]( const Vector &pos, const QAngle &angles ) -> CTerrorPlayer *
	{
	if ( IsExternalArtBuild() )
	{
		return NULL;
	}

	int tankLimit = TheDirector->GetTankLimit();
	if ( tankLimit >= 0 && TheDirector->GetTankCount() >= tankLimit )
		return NULL;

	Tank *tank = NextBotCreatePlayerBot< Tank >( "Tank" );
	if ( tank == NULL )
	{
		return NULL;
	}

	tank->HandleCommand_JoinTeam( TEAM_ZOMBIE, INVALID_SURVIVOR_CHARACTER, true );
	tank->State_Transition( STATE_ACTIVE );

	tank->SetAbsOrigin( pos );
	tank->SetAbsAngles( angles );

	// the NextBot player Spawn uses this to get the position to place the spawned entity
	SetZombieSpawnPos( tank->GetAbsOrigin() );

	tank->Spawn();

	ClearZombieSpawnPos();

	CL4D_GameStats.Event_SpawnZombie( ZOMBIE_TANK, 1 );

	TheDirector->ResetTankPZAttempts();

	return tank;
	};
	if ( Named::ZombieManager_SpawnTank.m_Listener )
	{
		Vector pos = input_pos;
		QAngle angles = input_angles;
		return Named::ZombieManager_SpawnTank.Invoke( [&]() { return runOriginal( pos, angles ); },
			this, pos, angles );
	}
	return runOriginal( input_pos, input_angles );
}

//---------------------------------------------------------------------------------------------------------------------------
CTerrorPlayer *ZombieManager::SpawnSpecial( ZombieClassType type, const TerrorNavArea *area,
	const QAngle &input_angles )
{
	auto runOriginal = [&]( const QAngle &angles ) -> CTerrorPlayer *
	{
	Vector pos;
	const int NumRetries = 10;
	if ( !FindValidSpawnPosition( area, NumRetries, &pos ) )
	{
		return NULL;
	}

	return SpawnSpecial( type, pos, angles );
	};
	if ( Named::ZombieManager_SpawnSpecial_Clone.m_Listener )
	{
		QAngle angles = input_angles;
		return Named::ZombieManager_SpawnSpecial_Clone.Invoke( [&]() { return runOriginal( angles ); },
			this, type, area, angles );
	}
	return runOriginal( input_angles );
}

#define INSTANTIATE_NEXTBOT_CREATEPLAYERBOT( type )		\
static CTerrorPlayer *CreateNextBot##type( const char *pName )	\
{														\
	return NextBotCreatePlayerBot<type>( pName );		\
}

INSTANTIATE_NEXTBOT_CREATEPLAYERBOT( Smoker );
INSTANTIATE_NEXTBOT_CREATEPLAYERBOT( Boomer );
INSTANTIATE_NEXTBOT_CREATEPLAYERBOT( Hunter );
INSTANTIATE_NEXTBOT_CREATEPLAYERBOT( Spitter );
INSTANTIATE_NEXTBOT_CREATEPLAYERBOT( Jockey );
INSTANTIATE_NEXTBOT_CREATEPLAYERBOT( Charger );

//---------------------------------------------------------------------------------------------------------------------------
CTerrorPlayer *ZombieManager::SpawnSpecial( ZombieClassType type, const Vector &input_pos, const QAngle &input_angles )
{
	auto runOriginal = [&]( const Vector &pos, const QAngle &angles ) -> CTerrorPlayer *
	{
	if ( IsExternalArtBuild() )
	{
		return NULL;
	}

	typedef CTerrorPlayer * (*SpecialCreateFunc_t)( const char *);
	struct SpecialFactoryEntry_t
	{
		SpecialCreateFunc_t pfnCreate;
		const char *pszName;
	};

	static SpecialFactoryEntry_t specialCreateFuncs[] = 
	{
		// Order matters, must match ZombieClassType
		{ CreateNextBotSmoker, "Smoker" },
		{ CreateNextBotBoomer, "Boomer" },
		{ CreateNextBotHunter, "Hunter" },
		{ CreateNextBotSpitter, "Spitter" },
		{ CreateNextBotJockey, "Jockey" },
		{ CreateNextBotCharger, "Charger" },
	};

	COMPILE_TIME_ASSERT( ARRAYSIZE( specialCreateFuncs) == NUM_SPECIAL_ZOMBIES );
	Assert( IsSpecialType( type ) );

	if ( !IsSpecialType( type ) )
	{
		return NULL;
	}

	SpecialFactoryEntry_t *pFactoryEntry = &specialCreateFuncs[ SpecialTypeToIndex( type ) ];
	CTerrorPlayer *pSpecial = (*pFactoryEntry->pfnCreate)( pFactoryEntry->pszName );
	if ( pSpecial == NULL )
	{
		return NULL;
	}

	pSpecial->HandleCommand_JoinTeam( TEAM_ZOMBIE );
	pSpecial->State_Transition( STATE_ACTIVE );

	pSpecial->SetAbsOrigin( pos );
	pSpecial->SetAbsAngles( angles );

	// the NextBot player Spawn uses this to get the position to place the spawned entity
	SetZombieSpawnPos( pSpecial->GetAbsOrigin() );

	DispatchSpawn( pSpecial );

	ClearZombieSpawnPos();

	CL4D_GameStats.Event_SpawnZombie( type, 1 );

	m_iSpecialsSpawned++;
	m_iSpecialsSpawnedThisWave++;
	m_iSpecialIndexsSpawnedThisWave[ (int)SpecialTypeToIndex( type ) ]++;

	return pSpecial;
	};
	if ( Named::ZombieManager_SpawnSpecial.m_Listener )
	{
		Vector pos = input_pos;
		QAngle angles = input_angles;
		return Named::ZombieManager_SpawnSpecial.Invoke( [&]() { return runOriginal( pos, angles ); },
			this, type, pos, angles );
	}
	return runOriginal( input_pos, input_angles );
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Find the flow distance of the player who was most recently tagged IT
 */
class MostRecentITFlowDistance
{
public:
	MostRecentITFlowDistance( void )
	{
		m_flow = 999999999.9f;
		m_timeLeft = 0.0f;
		m_isIT = false;
	}

	bool operator() ( CBasePlayer *basePlayer )
	{
		CTerrorPlayer *player = ToTerrorPlayer( basePlayer );
		
		if ( !player || !player->IsAlive() || player->GetTeamNumber() != TEAM_SURVIVOR )
			return true;

		if ( !player->IsIT() || player->GetTimeLeftAsIT() < m_timeLeft )
			return true;

		TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();
		if ( !area || area->GetFlowDistance() < 0.0f )
			return true;

		m_flow = area->GetFlowDistance();
		m_timeLeft = player->GetTimeLeftAsIT();
		m_isIT = true;

		return true;
	}

	bool m_isIT;
	float m_flow;
	float m_timeLeft;
};


//-------------------------------------------------------------------------------------------------
ZombieManager::MobLocationType ZombieManager::GetPreferredMobDirection( void ) const
{
	int nScriptValue = TheDirector->GetScriptValue( "PreferredMobDirection", NO_PREFERENCE );
	return (MobLocationType)nScriptValue;
}

//-------------------------------------------------------------------------------------------------
Vector ZombieManager::GetPreferredMobPosition( void ) const
{
	Vector nScriptValue = TheDirector->GetScriptValue( "PreferredMobPosition", m_preferredMobPosition );
	return nScriptValue;
}

//-------------------------------------------------------------------------------------------------
float ZombieManager::GetPreferredMobPositionRange( void ) const
{
	float nScriptValue = TheDirector->GetScriptValue( "PreferredMobPositionRange", m_preferredMobPositionRange );
	return nScriptValue;
}

ZombieManager::MobLocationType ZombieManager::GetPreferredSpecialDirection( void ) const
{
	int nScriptValue = TheDirector->GetScriptValue( "PreferredSpecialDirection", NO_PREFERENCE );
	return (MobLocationType)nScriptValue;
}


//-------------------------------------------------------------------------------------------------
float ZombieManager::GetZombieSpawnRange( void ) const
{
	return TheDirector->GetScriptValue( "ZombieSpawnRange", ZombieSpawnRange.GetFloat() );
}

//-------------------------------------------------------------------------------------------------
/**
 * Collect list of potential spawn areas.
 * NOTE: This is used for mobs and PZ's.  Wanderers use the Active Area Set, computed in CTerrorPlayer
 */
const NavAreaVector &ZombieManager::CollectSpawnAreas( MobLocationType location, ZombieClassType zombieType ) const
{
	VPROF_BUDGET( "ZombieManager::CollectSpawnAreas", "ZOMBIE" );

	// throttle how often this is done - if this was just computed
	// recently, the spawnSet should still be useful
	if ( !m_spawnSetTimer[ location ].IsElapsed() )
	{
		return m_spawnSet[ location ];
	}

	NavAreaVector *spawnSet = &m_spawnSet[ location ];

	const float collectionInterval = 2.0f;
	m_spawnSetTimer[ location ].Start( collectionInterval );

	float limitDistance = -1.0f;
	bool isDebugSpawnSet = false;

	isDebugSpawnSet = ZombieDebugSpawnSet.GetInt() == location;
	bool bTankRunMutation = TheDirector->GetChallengeMode()->TankRun();

	switch( location )
	{
		case IN_FRONT_OF_SURVIVORS:
		case SPECIALS_IN_FRONT_OF_SURVIVORS:
		{
			HighestFlowDistance flow( TEAM_SURVIVOR, ( location == SPECIALS_IN_FRONT_OF_SURVIVORS ) ? HighestFlowDistance::IGNORE_INCAPACITATED : HighestFlowDistance::IGNORE_NONE );
			ForEachTerrorPlayer( flow );
			limitDistance = flow.m_flow;
			break;
		}
		
		case BEHIND_SURVIVORS:
		{
			if ( bTankRunMutation )
			{
				// Don't let teams exploit by leaving one straggler behind
				HighestFlowDistance flow( TEAM_SURVIVOR, HighestFlowDistance::IGNORE_INCAPACITATED );
				ForEachTerrorPlayer( flow );
				limitDistance = flow.m_flow;
			}
			else
			{
				LowestFlowDistance flow( TEAM_SURVIVOR );
				ForEachTerrorPlayer( flow );
				limitDistance = flow.m_flow;
			}

			limitDistance = MAX( ( limitDistance - TheDirector->GetSpawnBehindSurvivorsDistance() ), 0 );
			break;
		}

		case NEAR_IT_VICTIM:
		{
			MostRecentITFlowDistance flow;
			ForEachSurvivor( flow );
			limitDistance = flow.m_flow;
			break;
		}

		case ABOVE_SURVIVORS:
		{
			// find highest survivor
			PlayerCollector survivors( TEAM_SURVIVOR );
			ForEachPlayer( survivors );

			limitDistance = -99999999.9f;

			FOR_EACH_VEC( survivors.m_playerVector, it )
			{
				CTerrorPlayer *survivor = survivors.m_playerVector[ it ];
				if ( survivor->GetAbsOrigin().z > limitDistance )
				{
					limitDistance = survivor->GetAbsOrigin().z;
				}
			}

			break;
		}
	}

	if ( isDebugSpawnSet )
	{
		TheTerrorNavMesh()->ClearSelectedSet();
	}

	spawnSet->RemoveAll();
	TerrorNavArea::MakeNewTerrorMarker();

	// if we are in the finale, collect from the set of FINALE nav areas
	if ( TheDirector->IsFinale() && !TheDirector->GetScriptedEventManager()->IsGauntletFinale() && !TheDirector->GetScriptedEventManager()->IsCustomPanicFinale() )
	{
		if ( location == LARGE_VOLUME )
		{
			AccumulateSpawnAreaCollection( m_finaleSpawnSet, LARGE_VOLUME, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true );
			if ( spawnSet->Count() == 0 )
			{
				TerrorNavArea::MakeNewTerrorMarker();
				AccumulateSpawnAreaCollection( m_finaleSpawnSet, ANYWHERE, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true );
			}
		}
		else if ( CTerrorGameRules::IsVersusMode() )
		{
			AccumulateSpawnAreaCollection( m_finaleSpawnSet, VERSUS_FINALE_DISTANCE, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true );
		}
		else
		{
			AccumulateSpawnAreaCollection( m_finaleSpawnSet, ANYWHERE, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true );
		}
	}
	else if ( TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive() && !TheDirector->GetScriptedEventManager()->IsGauntletFinale() )
	{
		AccumulateSpawnAreaCollection( m_battlefieldSpawnSet, ANYWHERE, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true );
	}
	else if ( TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() )
	{
		// Get spawn area based on the type of survival arena
		CDirectorSurvivalMode::SurvivalTriggerType type = TheDirector->GetSurvivalMode()->GetSurvivalTriggerType();
		if ( type == CDirectorSurvivalMode::SURVIVAL_TRIGGER_FINALE )
		{
			AccumulateSpawnAreaCollection( m_finaleSpawnSet, ANYWHERE, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true );
		}
		else if ( type == CDirectorSurvivalMode::SURVIVAL_TRIGGER_BATTLEFIELD )
		{
			AccumulateSpawnAreaCollection( m_battlefieldSpawnSet, ANYWHERE, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true );
		}
		
		if ( !spawnSet->Count() )
		{
			// collect the active area set from each living Survivor
			TerrorNavArea::MakeNewTerrorMarker();
			AccumulateSurvivorActiveSet( ANYWHERE, zombieType, limitDistance, spawnSet, isDebugSpawnSet );
		}
	}
	else if ( TheDirector->GetScavengeMode()->IsScavengeRoundActive() )
	{
		if ( TheDirector->AreAllSurvivorsInFinaleArea() )
		{
			AccumulateSpawnAreaCollection( m_finaleSpawnSet, location, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true );
		}
		else if ( TheDirector->GetScriptedEventManager()->AreAllSurvivorsInBattlefield() )
		{
			AccumulateSpawnAreaCollection( m_battlefieldSpawnSet, location, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true );
		}

		if ( spawnSet->Count() == 0 )
		{
			TerrorNavArea::MakeNewTerrorMarker();
			AccumulateSurvivorActiveSet( ANYWHERE, zombieType, limitDistance, spawnSet, isDebugSpawnSet );
		}
	}
	else if ( TheDirector->GetChallengeMode()->IsChallengeModeActive() )
	{
		switch ( TheDirector->GetChallengeMode()->GetSpawnSetRule() )
		{
		case SCRIPTED_SPAWN_FINALE:
			AccumulateSpawnAreaCollection( m_finaleSpawnSet, LARGE_VOLUME, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true );
			if ( spawnSet->Count() == 0 )
			{
				TerrorNavArea::MakeNewTerrorMarker();
				AccumulateSpawnAreaCollection( m_finaleSpawnSet, ANYWHERE, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true );
			}
			break;
		case SCRIPTED_SPAWN_BATTLEFIELD:
			AccumulateSpawnAreaCollection( m_battlefieldSpawnSet, ANYWHERE, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true ); 
			break;
		case SCRIPTED_SPAWN_POSITIONAL:
			AccumulateSpawnAreaCollection( m_positionalSpawnSet, ANYWHERE, zombieType, limitDistance, spawnSet, isDebugSpawnSet, true ); 
			break;
		case SCRIPTED_SPAWN_SURVIVORS:
			AccumulateSurvivorActiveSet( location, zombieType, limitDistance, spawnSet, isDebugSpawnSet );
			break;
		default:
			Warning( "Unsupported ScriptedMode Spawn Rule\n" );
			break;
		}
	}
	else
	{	// collect the active area set from each living Survivor
		AccumulateSurvivorActiveSet( location, zombieType, limitDistance, spawnSet, isDebugSpawnSet );
	}

	return *spawnSet;
}


//-------------------------------------------------------------------------------------------------
bool ZombieManager::IsMobWaitingToSpawn( void ) const
{
	int limit = TheDirector->GetCommonInfectedLimit();
	return ( m_pendingMobCount >  limit - TheDirector->GetTacticalServices()->GetCommonInfectedCount() );
}


//-------------------------------------------------------------------------------------------------
// Given a start area, find an adjacent area that hasn't been used for spawning recently
TerrorNavArea *ZombieManager::ChooseAdjacentMobSpawnArea( TerrorNavArea *startArea )
{
	const NavAreaVector &spawnSet = ZombieSpawnMobsFromSelectedSet.GetBool() ? TheNavMesh->GetSelectedSet() : CollectSpawnAreas( m_pendingMobLocation, ZOMBIE_NORMAL );

	TerrorNavArea *bestArea = NULL;
	float bestDistSqr = FLT_MAX;
	for ( int i=0; i<spawnSet.Count(); ++i )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(spawnSet[i]);
		if ( area == startArea )
			continue;

		if ( m_recentMobSpawnAreas.HasElement( area ) )
			continue;

		float distSqr = area->GetCenter().DistToSqr( startArea->GetCenter() );
		if ( distSqr < bestDistSqr )
		{
			bestDistSqr = distSqr;
			bestArea = area;
		}
	}

	if ( bestArea )
	{
		const int MaxMobSpawnAreaHistory = 10;
		if ( m_recentMobSpawnAreas.Count() >= MaxMobSpawnAreaHistory )
		{
			m_recentMobSpawnAreas.Remove( 0 );
		}

		m_recentMobSpawnAreas.AddToTail( bestArea );
		if ( ZombieDebugMobSpawn.GetInt() > 1 )
		{
			TheNavMesh->AddToSelectedSet( bestArea );
		}
	}

	return bestArea;
}


//-------------------------------------------------------------------------------------------------
void ZombieManager::ChooseMobSpawnAreas( void )
{
	int i, j;
	const NavAreaVector &spawnSet = ZombieSpawnMobsFromSelectedSet.GetBool() ? TheNavMesh->GetSelectedSet() : CollectSpawnAreas( m_pendingMobLocation, ZOMBIE_NORMAL );

	m_recentMobSpawnAreas.RemoveAll();
	if ( ZombieDebugMobSpawn.GetInt() > 1 )
	{
		TheNavMesh->ClearSelectedSet();
	}

	if ( spawnSet.Count() )
	{
		CUtlVectorFixedGrowable<float, 128> areaWeights;
		areaWeights.EnsureCount( spawnSet.Count() );
		// This picks a spawn area, and uses summed areas to favor larger areas
		float totalWeight = 0;

		SurvivorCollector team;
		if ( m_pendingMobLocation == LARGE_VOLUME )
		{
			ForEachSurvivor( team );
		}

		if ( m_pendingMobLocation != LARGE_VOLUME || !team.m_survivor.Count() )
		{
			for ( i = 0; i < spawnSet.Count(); ++i )
			{
				CNavArea *area = spawnSet[i];
				float areaWeight = area->GetSizeX() * area->GetSizeY();
				totalWeight += areaWeight;
				areaWeights[i] = areaWeight;
			}
		}
		else
		{
			SurvivorCollector team;
			ForEachSurvivor( team );
			CUtlVectorFixedGrowable< CTerrorPlayer *, 4> isolatedPlayers;

			for ( i = 0; i < team.m_survivor.Count(); i++ )
			{
				CTerrorPlayer *pClosest = TheDirector->GetTacticalServices()->GetClosestSurvivor( team.m_survivor[i] );
				if ( pClosest )
				{
					float distXYSq = ( pClosest->GetAbsOrigin().AsVector2D() - team.m_survivor[i]->GetAbsOrigin().AsVector2D() ).LengthSqr();
					float distZ = fabsf( pClosest->GetAbsOrigin().z - team.m_survivor[i]->GetAbsOrigin().z );
					if ( distXYSq > Square( 1000.f) || distZ > 120.f )
					{
						isolatedPlayers.AddToTail( team.m_survivor[i] );
					}
				}
				else
				{
					isolatedPlayers.AddToTail( team.m_survivor[i] );
				}
			}

			for ( i = 0; i < spawnSet.Count(); ++i )
			{
				CNavArea *area = spawnSet[i];
				float areaWeight = area->GetSizeX() * area->GetSizeY();

				// Apply bonus for being close to a survivor, extra if close to an isolated survivor
				float minDistance = FLT_MAX, distance = 0;
				float maxHeight = FLT_MIN;
				CTerrorPlayer *pClosestSurvivor = NULL;
				for ( j = 0; j < team.m_survivor.Count(); j++ )
				{
					if ( team.m_survivor[j]->GetAbsOrigin().z > maxHeight )
					{
						maxHeight = team.m_survivor[j]->GetAbsOrigin().z;
					}
					distance = ( area->GetCenter() - team.m_survivor[j]->GetAbsOrigin() ).Length();
					if ( distance < minDistance )
					{
						minDistance = distance;
						pClosestSurvivor = team.m_survivor[j];
					}
				}

				float multiplier = RemapVal( clamp( minDistance, .1f, 1600.f ), 0.f, 1600.f, 5.f, 1.f );

				if ( isolatedPlayers.Find( pClosestSurvivor ) != -1 )
				{
					multiplier *= 5.f;
				}

				if ( fabsf( area->GetCenter().z - maxHeight ) < 120 )
				{
					multiplier *= 5.f;
				}

				areaWeight *= multiplier;
				areaWeights[i] = areaWeight;
				totalWeight += areaWeight;
			}
		}

		// pick a random area from the set for the mob to emanate from
		m_mobSpawnAreas.RemoveAll();

		int numAreasToChoose = ( m_pendingMobLocation != LARGE_VOLUME ) ? 2 : 4;

		for ( int iCurArea = 0; iCurArea < numAreasToChoose; iCurArea++)
		{
			float targetArea = RandomFloat( 0.0f, totalWeight );
			float currentArea = 0;

			for ( i = 0; i < spawnSet.Count(); ++i )
			{
				TerrorNavArea *area = static_cast< TerrorNavArea * >(spawnSet[i]);
				bool bAlreadyPicked = false;
				for ( j = 0; j < m_mobSpawnAreas.Count(); j++ )
				{
					if ( m_mobSpawnAreas[j].pArea == area )
					{
						bAlreadyPicked = true;
						break;
					}
				}
				if ( bAlreadyPicked )
				{
					continue;
				}
				currentArea += areaWeights[i];
				if ( currentArea >= targetArea )
				{
					int iNewArea = m_mobSpawnAreas.AddToTail();
					m_mobSpawnAreas[iNewArea].pArea = area;
					m_mobSpawnAreas[iNewArea].nRemainingPopulation = ( area->GetSizeX() * area->GetSizeY() ) * ZombieMobPopulationDensity.GetFloat();
					m_recentMobSpawnAreas.AddToTail( area );
					if ( ZombieDebugMobSpawn.GetInt() )
					{
						if ( ZombieDebugMobSpawn.GetInt() > 1 )
							TheNavMesh->AddToSelectedSet( area );
						ConColorMsg( MOB_SPAWN_COLOR, "ChooseMobSpawnAreas: m_mobSpawnAreas[%d].pArea %d has %d population\n", iNewArea, area->GetID(), m_mobSpawnAreas[iNewArea].nRemainingPopulation );
					}
					totalWeight -= areaWeights[i];	// remove m_mobSpawnAreas[i].pArea's surface area from the total, so we can pick the alternate from the remaining areas
					break;
				}
			}
		}
	}
	else if ( m_pendingMobLocation != ANYWHERE )
	{
		if ( !( ( !TheDirector->IsFinale() && TheDirector->AreAllSurvivorsInFinaleArea() ) || TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() ) )
		{
#ifndef _DEMO
			DevMsg( "(MOB) %3.2f: MOB SPAWN ERROR: Empty spawn area set, switching to ANYWHERE\n", gpGlobals->curtime );
			UTIL_LogPrintf( "(MOB) %3.2f: MOB SPAWN ERROR: Empty spawn area set, switching to ANYWHERE\n", gpGlobals->curtime );
#endif
		}
		m_pendingMobLocation = ANYWHERE;

		// retry
		m_mobSpawnAreas.RemoveAll();
	}
	else
	{
		if ( !( ( !TheDirector->IsFinale() && TheDirector->AreAllSurvivorsInFinaleArea() ) || TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() ) )
		{
#ifndef _DEMO
			DevMsg( "(MOB) %3.2f: MOB SPAWN ERROR: ANYWHERE = Empty spawn area set\n", gpGlobals->curtime );
			UTIL_LogPrintf( "(MOB) %3.2f: MOB SPAWN ERROR: ANYWHERE = Empty spawn area set\n", gpGlobals->curtime );
#endif
		}

		// retry
		m_mobSpawnAreas.RemoveAll();
	}
}


//-------------------------------------------------------------------------------------------------
//
// Called each frame
//
void ZombieManager::StartFrame( void )
{
	if ( IsExternalArtBuild() )
	{
		return;
	}

	VPROF_BUDGET( "ZombieManager::StartFrame", "ZOMBIE" );

	if ( m_bNavAttributesChanged )
	{
		OnNavAttributesChanged();
		m_bNavAttributesChanged = false;
	}

	if ( ZombieDebug.GetBool() )
	{
		// TODO: remove this when host_thread_mode 1 stops breaking NDEBUG_PERSIST_TILL_NEXT_SERVER overlays
		if ( !TheNavMesh->IsGenerating() )
		{
			static ConVarRef host_thread_mode( "host_thread_mode" );
			host_thread_mode.SetValue( 0 );
		}
	}

	// if a mega mob is on its way, spawn it
	if ( m_megaMobDelayTimer.HasStarted() && m_megaMobDelayTimer.IsElapsed() )
	{
		// emit the mega mob
		SpawnMob( TheDirector->GetMegaMobSize() );

		m_megaMobDelayTimer.Invalidate();
	}

	if ( ZombieDebugMobSpawn.GetInt() > 1 && !nav_edit.GetBool() )
	{
		for ( int i = 0; i < m_mobSpawnAreas.Count(); i++ )
		{
			m_mobSpawnAreas[i].pArea->DrawFilled( 255, 255, 0, 255, 99999.0f );
		}
	}

	//
	// Update mobs of common Infected
	//
	int limit = TheDirector->GetCommonInfectedLimit();


	// Only deal with ambient mobs if no 'real' mob zombies want to spawn.
	if ( m_pendingMobCount < 1 && m_nPendingAmbientMobCount > 0 && TheDirector->GetTacticalServices()->GetCommonInfectedCount() < limit )
	{
		if( m_pAmbientMobSpawnArea == NULL )
		{
			// We need to set up the spawn area and the destination for this ambient mob so that 
			// the infected that spawn after will move towards it.

			// Pick a random survivor.
			CTerrorPlayer *pRandomSurvivor = TheDirector->GetTacticalServices()->GetRandomSurvivor();

			if( pRandomSurvivor )
			{
				// Find the nearest ambient mob starting point.
				CBaseEntity *pStart = gEntList.FindEntityByClassnameNearest( "info_ambient_mob_start", pRandomSurvivor->GetAbsOrigin(), MAX_COORD_FLOAT );

				if( pStart )
				{
					m_pAmbientMobSpawnArea = dynamic_cast<TerrorNavArea*>( TheNavMesh->GetNearestNavArea( pStart ) );
					if( !m_pAmbientMobSpawnArea || m_pAmbientMobSpawnArea->IsPotentiallyVisibleToSurvivorTeam() )
					{
						GiveUpOnAmbientMob();
					}
					else
					{
						AmbientMobSpawned ambientMobMusic;
						ForEachSurvivor( ambientMobMusic );
					}
				}
				else
				{
					GiveUpOnAmbientMob();
				}
			}
			else
			{
				GiveUpOnAmbientMob();
			}
		}
		
		// This is not an else because we DO want to run it on the same frame as the code above if we
		// entered with a null pointer for our spawn area.
		if( m_pAmbientMobSpawnArea != NULL )
		{
			if ( SpawnCommonZombie( m_pAmbientMobSpawnArea, m_pAmbientMobSpawnArea->FindRandomSpot(), ZombieManager::DIRECTIVE_AMBIENT_MOB ) )
			{
				m_nPendingAmbientMobCount--;

				if( m_nPendingAmbientMobCount < 1 )
				{
					m_pAmbientMobSpawnArea = NULL;
				}
			}
		}
	}

	if ( m_pendingMobCount > 0 && TheDirector->GetTacticalServices()->GetCommonInfectedCount() < limit )
	{
		if ( m_mobSpawnAreaTimer.IsElapsed() || m_mobSpawnAreas.Count() == 0 )
		{
			// having a single output area for a mob helps to create a "battle front" of zombies for the team to fight
			m_mobSpawnAreaTimer.Start( RandomFloat( 5.0f, ( m_pendingMobLocation != LARGE_VOLUME) ? 15.0f : 7.5f ) );

			ChooseMobSpawnAreas();
		}

		if ( m_mobSpawnAreas.Count() )
		{
			// spawn several at once to get mob 'out' faster, and to capitalize on momentary availability of spawnable nav areas
			int simultaneousSpawnCount = 2 * m_mobSpawnAreas.Count();
			if ( simultaneousSpawnCount < 4 )
			{
				simultaneousSpawnCount = 4;
			}
			int numToSpawn = MIN( simultaneousSpawnCount, m_pendingMobCount );
			for ( int i = 0; i < numToSpawn; ++i )
			{
				int iSpawnArea = i % m_mobSpawnAreas.Count();
				TerrorNavArea *spawnArea = m_mobSpawnAreas[iSpawnArea].pArea;
				if ( !spawnArea )
					break;
				const Vector spot = spawnArea->FindRandomSpot();

				// have to do actual line of sight check since potential vis has range limit
				if ( TheDirector->GetTacticalServices()->IsVisibleToTeam( spot, TEAM_SURVIVOR, 0, 0, spawnArea ) ||
					TheDirector->GetTacticalServices()->IsVisibleToTeam( spot + Vector( 0, 0, 68.0f ), TEAM_SURVIVOR, 0, 0, spawnArea ) )
				{
					// some or all of the mob spawn area is visible - decrease the time before we choose a new area
					m_mobSpawnAreaTimer.Start( m_mobSpawnAreaTimer.GetRemainingTime() - 5.0f );
				}
				else
				{
					CBaseCombatCharacter *pNewZombie = SpawnCommonZombie( spawnArea, spot, ZombieManager::DIRECTIVE_MOB_RUSH );
					if ( pNewZombie != NULL )
					{
						--m_pendingMobCount;

						// Mark this zombie as having been spawned as part of a mob. This way, we can check later to determine
						// whether this zombie started as a wanderer or was spawned specifically as part of a mob.
						pNewZombie->MyInfectedPointer()->AddInfectedFlags( INFECTED_FLAG_MOB_MEMBER );

						--m_mobSpawnAreas[iSpawnArea].nRemainingPopulation;
						if ( ZombieDebugMobSpawn.GetInt() )
						{
							ConColorMsg( MOB_SPAWN_COLOR, "Mob zombie spawned in spawn area %d - %d left\n", iSpawnArea, m_mobSpawnAreas[iSpawnArea].nRemainingPopulation );
						}
						if ( m_mobSpawnAreas[iSpawnArea].nRemainingPopulation <= 0 )
						{
							m_mobSpawnAreas[iSpawnArea].pArea = ChooseAdjacentMobSpawnArea( m_mobSpawnAreas[iSpawnArea].pArea );
							if ( m_mobSpawnAreas[iSpawnArea].pArea )
							{
								m_mobSpawnAreas[iSpawnArea].nRemainingPopulation = m_mobSpawnAreas[iSpawnArea].pArea->GetSizeX() * m_mobSpawnAreas[iSpawnArea].pArea->GetSizeY() * ZombieMobPopulationDensity.GetFloat();
								if ( ZombieDebugMobSpawn.GetInt() )
								{
									ConColorMsg( MOB_SPAWN_COLOR, "ChooseAdjacentMobSpawnArea: m_mobSpawnAreas[%d].pArea %d has %d population\n", iSpawnArea, m_mobSpawnAreas[iSpawnArea].pArea->GetID(), m_mobSpawnAreas[iSpawnArea].nRemainingPopulation );
								}
							}
						}
						UTIL_LogPrintf( "%3.2f: (MOB) Mob zombie spawned, %d remain.\n", gpGlobals->curtime, m_pendingMobCount );
					}
					else
					{
						// potentially a bad spawn area - decrease the time before we choose another
						m_mobSpawnAreaTimer.Start( m_mobSpawnAreaTimer.GetRemainingTime() - 5.0f );
					}
				}
			}
		}

		if ( m_pendingMobCount == 0 )
		{
			UTIL_LogPrintf( "%3.2f: (MOB) Pending mob done.\n", gpGlobals->curtime );
		}
	}

	if ( ZombieDebugSpawnableAreas.GetBool() )
	{
		DebugSpawnAreas();
	}

	TheTerrorNavMesh()->MaintainWanderingPopulation();
}


//--------------------------------------------------------------------------------------------------------
void ZombieManager::DebugSpawnAreas( void )
{
	if ( TheNavMesh->IsGenerating() || nav_edit.GetBool() )
		return;

	CollectSpawnAreas( ANYWHERE, NUM_ZOMBIE_CLASSES );	// throttled, safe to spam per-frame

	for ( int i=0; i<m_spawnSet[ANYWHERE].Count(); ++i )
	{
		TerrorNavArea *area = (TerrorNavArea *)m_spawnSet[ANYWHERE][i];
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_OBSCURED ) )
		{
			area->DrawFilled( 0, 0, 128, 64, NDEBUG_PERSIST_TILL_NEXT_SERVER, true );
			area->DrawFilled( 0, 0, 255, 64, NDEBUG_PERSIST_TILL_NEXT_SERVER, false );
		}
		else
		{
			area->DrawFilled( 0, 128, 0, 64, NDEBUG_PERSIST_TILL_NEXT_SERVER, true );
			area->DrawFilled( 0, 255, 0, 64, NDEBUG_PERSIST_TILL_NEXT_SERVER, false );
		}
	}
}


//-------------------------------------------------------------------------------------------------
/**
 * Keep this in sync with SurvivorBotPathCost where possible.
 * The main issue here is that we have no Actor to ask about max jump height and so on, so
 * we have to hard code values and make assumptions.  Eventually it would be useful to
 * be able to get properties for a class of Actors without having to actually instantiate
 * an Actor.
 */
class MainPathCost
{
public:
	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length )
	{
		if ( fromArea == NULL )
		{
			// first area in path, no cost
			return 0.0f;
		}
		else
		{
			if ( ((TerrorNavArea *)area)->HasAttributes( TerrorNavArea::NAV_TANK_ONLY | TerrorNavArea::NAV_MOB_ONLY ) )
			{
				// don't go through special walls
				return -1.0f;
			}

			// compute distance traveled along path so far
			float dist;

			if ( ladder )
			{
				// only traverse ladders that survivors can use
				if ( !ladder->IsUsableByTeam( TEAM_SURVIVOR ) )
					return -1;

				const float ladderCost = 100.0f;
				dist = ladderCost * ladder->m_length;
			}
			else
			{
				Assert( length < 0.0 || fabs( (area->GetCenter() - fromArea->GetCenter()).Length() - length ) < .1 );
				dist = ( length > 0.0f ) ? length : (area->GetCenter() - fromArea->GetCenter()).Length();

				if ( elevator == NULL )
				{
					float deltaZ = fromArea->GetZDeltaAtEdgeToArea( *area );
					
					if ( deltaZ > NavFlowMaxSurvivorClimbHeight.GetFloat() )
					{
						// too high to jump
						return -1.0f;
					}
					else if ( -deltaZ > NavFlowMaxSurvivorDropHeight.GetFloat() )
					{
						// too far down to drop
						return -1.0f;
					}

					const float stepHeight = 18.0f;
					if ( deltaZ > stepHeight )
					{
						// jumping costs time
						dist *= 2.0f;
					}
					else if ( deltaZ < -stepHeight )
					{
						const float farFall = 100.0f;
						const float fall = -deltaZ;
						const float farFallCost = 2.0f;

						// potentially far fall
						dist *= 1.0f + ( farFallCost - 1.0f ) * ( fall - stepHeight )/( farFall - stepHeight );
					}
				}

				// avoid the dark
				const float maxDarkCost = 3.0f;
				const float darkLevel = 0.4f;

				float light = area->GetAverageLightIntensity();
				if ( light < darkLevel )
				{
					dist *= 1.0f + ( maxDarkCost - 1.0f ) * ( darkLevel - light ) / darkLevel;
				}
			}

			float cost = dist + fromArea->GetCostSoFar();

			return cost;
		}
	}
};


//-------------------------------------------------------------------------------------------------
void ZombieManager::BuildEscapeRoute( TerrorNavArea *zeroFlowArea ) const
{
	static CGameString escapeRouteStr( "escape_route" );
	CEscapeRoute *escapeRoute = (CEscapeRoute *)gEntList.FindEntityByClassnameFast( NULL, escapeRouteStr );
	if ( !escapeRoute )
	{
		escapeRoute = (CEscapeRoute *)CBaseEntity::Create( "escape_route", vec3_origin, vec3_angle );
	}

	escapeRoute->ResetPath();

	TerrorNavArea *endArea = TheTerrorNavMesh()->GetGoalArea();
	if ( !zeroFlowArea || !endArea )
	{
		if ( zeroFlowArea )
		{
			Warning( "ERROR: BuildEscapeRoute failed. The end area was NULL. zeroFlowArea = #%p\n", zeroFlowArea );

			if ( ZombieDebugEscapeRoute.GetBool() )
				TheNavMesh->AddToSelectedSet( zeroFlowArea );
		}
		else if ( endArea )
		{
			Warning( "ERROR: BuildEscapeRoute failed. The start area was NULL. endArea = #%p\n", endArea );
	
			if ( ZombieDebugEscapeRoute.GetBool() )
				TheNavMesh->AddToSelectedSet( endArea );
		}
		else
		{
			Warning( "ERROR: BuildEscapeRoute failed. The start and end area were both NULL\n" );
		}

		return;
	}


	if ( ZombieDebugEscapeRoute.GetBool() )
	{
		g_DebugPathfindCounter = 1;
	}

	// build path from spawn area to checkpoint
	MainPathCost cost;
	if ( NavAreaBuildPath( zeroFlowArea, endArea, NULL, NULL, cost, NULL, 0.0f, TEAM_SURVIVOR, IGNORE_NAV_BLOCKERS ) == false )
	{
		Warning( "ERROR: BuildEscapeRoute failed. No path from start to end. zeroFlowArea = #%d, endArea = #%d.\n", zeroFlowArea->GetID(), endArea->GetID() );

		if ( ZombieDebugEscapeRoute.GetBool() )
		{
			TheNavMesh->AddToSelectedSet( zeroFlowArea );
			TheNavMesh->AddToSelectedSet( endArea );
		}
	}

	enum { MAX_FLOW_PATH_LENGTH = 1024 };
	TerrorNavArea *path[ MAX_FLOW_PATH_LENGTH ];
	int pathLength = 0;

	TerrorNavArea *area;

	for( area = endArea; area; area = (TerrorNavArea *)area->GetParent() )
	{
		path[ pathLength++ ] = area;
		escapeRoute->AddArea( area );

		if ( ZombieDebugEscapeRoute.GetBool() )
		{
			TheNavMesh->AddToSelectedSet( area );
		}

		if ( pathLength >= MAX_FLOW_PATH_LENGTH )
		{
			Warning( "ERROR: BuildEscapeRoute failed. Distance to end of map is too far. Infected population incomplete. zeroFlowArea = #%d, endArea = #%d.\n", zeroFlowArea->GetID(), endArea->GetID() );

			if ( ZombieDebugEscapeRoute.GetBool() )
			{
				TheNavMesh->AddToSelectedSet( zeroFlowArea );
				TheNavMesh->AddToSelectedSet( endArea );
			}
			break;
		}
	}

	escapeRoute->FinishPath();
}


//-------------------------------------------------------------------------------------------------
/**
 * Invoked when the TerrorNavMesh recomputes flow distances during gameplay.
 */
void ZombieManager::OnFlowDistancesRecomputed( TerrorNavArea *zeroFlowArea )
{
	DevMsg( "%3.2f: OnFlowDistancesRecomputed()\n", gpGlobals->curtime );

	BuildEscapeRoute( zeroFlowArea );
}

//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when given player has moved into a new nav area
 */
void ZombieManager::OnPlayerNavAreaChanged( CTerrorPlayer *player, CNavArea *enteredArea, CNavArea *leftArea )
{
	// do nothing
}


//--------------------------------------------------------------------------------------------------------
void ZombieManager::OnNavAreaVacated( TerrorNavArea *area )
{
	// Re-generate wandering population during scavenge mode or scripted modes.
	int respawnChance = 0;
	if ( TheDirector->GetChallengeMode()->IsChallengeModeActive() )
	{
		respawnChance = TheDirector->GetClearedWandererRespawnChance();
	}
	else if ( TheDirector->GetScavengeMode()->IsScavengeRoundActive() )
	{
		respawnChance = scavenge_wanderer_respawn_chance.GetInt();
	}

	if ( respawnChance > 0 && area->GetSpawnCount() == 0 && area->IsValidForWanderingPopulation() )
	{
		if ( RandomInt( 0, 100 ) <= respawnChance )
		{
			area->AddSpawnCount( 1 );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void ZombieManager::OnNavAreaRemoved( TerrorNavArea *area )
{
	// Either we're unloading a nav mesh, or one is being edited.  Either way, just blow our data away to be safe...
	m_mobSpawnAreas.RemoveAll();
	m_finaleSpawnSet.RemoveAll();
	m_battlefieldSpawnSet.RemoveAll();
	for ( int i=0; i<NUM_LOCATION_TYPES; ++i )
	{
		m_spawnSet[i].RemoveAll();
	}
}


//-------------------------------------------------------------------------------------------------
bool ZombieManager::IsSpaceForZombieHere( const Vector &spot ) const
{
	trace_t trace;
	UTIL_TraceHull( spot, spot, 
					VEC_HULL_MIN, 
					VEC_HULL_MAX, 
					MASK_ZOMBIESOLID, NULL, COLLISION_GROUP_NONE, &trace );

	return ( !trace.startsolid && trace.fraction >= 1.0f );
}


//-------------------------------------------------------------------------------------------------
/**
 * Invoked when the TerrorNavMesh initializes flow distances.
 * Define zombie population throughout the map.
 */
void ZombieManager::OnFlowDistancesInitialized( TerrorNavArea *zeroFlowArea )
{
	DevMsg( "%3.2f: OnFlowDistancesInitialized()\n", gpGlobals->curtime );

	// find an area at the end of the map
	TerrorNavArea *endArea = TheTerrorNavMesh()->GetGoalArea();
	if ( endArea == NULL )
	{
		Warning( "ERROR: OnFlowDistancesInitialized failed. The end area was NULL\n" );
		return;
	}

	// clear all threats and wanderers
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

		area->RemoveSpawnAttributes( TerrorNavArea::SPAWN_THREAT );
		area->ClearSpawnCount();
	}

	// build path from spawn area to checkpoint
	BuildEscapeRoute( zeroFlowArea );

	if ( zeroFlowArea && endArea )
	{

		// store off escape route so SearchSurroundingAreas doesn't mess it up
		CUtlVector< TerrorNavArea * > escapeRoute;

		TerrorNavArea *area;
		for( area = endArea; area; area = (TerrorNavArea *)area->GetParent() )
		{
			escapeRoute.AddToHead( area );			
		}

		//*******************************************************
		//*******************************************************
		// Begin threat placement
		//*******************************************************
		//*******************************************************
		float flTotalEscapeRouteLength = 0.0f;

		//-------------------------------------		
		// the first threat must be out of the initial active area set to prevent threats from spawning while Survivors are still in the checkpoint.
		// Compute this 'intitial threat separation value' 
		//-------------------------------------		
		float threatSeparation = 2.0f * GetZombieSpawnRange() + RandomFloat( 0.0f, 1.0f ) * DirectorThreatMaxSeparation.GetFloat();

		//-------------------------------------		
		// For subsequent threat areas, the spacing is determined by these values
		//-------------------------------------		
		float flMinThreatSeparation = DirectorThreatMinSeparation.GetFloat();
		float flMaxThreatSeparation = DirectorThreatMaxSeparation.GetFloat();

		//-------------------------------------		
		// walk the escape route and compute total dist of the escape route.
		//-------------------------------------		
		for( int i = 1 ; i < escapeRoute.Count() ; i++ )
		{
			area = escapeRoute[ i ];
			TerrorNavArea *parent = escapeRoute[ i-1 ];
			flTotalEscapeRouteLength += ( area->GetCenter() - parent->GetCenter() ).Length();
		}

		//-------------------------------------		
		// Using the size of the escape route and the average threat spacing, compute how many
		// threat areas will be placed in this map.
		//-------------------------------------
		int nMaxThreatAreas = DirectorMaxThreatAreas.GetInt();
		float flAverageThreatSeparation = (flMinThreatSeparation+flMaxThreatSeparation) / 2.0f;
		int nThisMapThreatCount = ((int)flTotalEscapeRouteLength / flAverageThreatSeparation );

		if( nThisMapThreatCount > nMaxThreatAreas )
		{
			// This is a larger map that would generate more than the allowed number of threat areas.
			// Recompute the spacing of the threats so that this larger map doesn't get front-loaded. 
			flAverageThreatSeparation = flTotalEscapeRouteLength / nMaxThreatAreas;

			// Reassign the spacing values
			flMinThreatSeparation = flAverageThreatSeparation;
			flMaxThreatSeparation = flAverageThreatSeparation;
		}
		else
		{
			// A smaller map that will produce fewer than the maximum number of threat areas. This is fine.
			nMaxThreatAreas = nThisMapThreatCount;
		}

		if ( CTerrorGameRules::IsVersusMode() )
		{
			// Special values for Versus mode.
			if ( TheDirector->GetMapArcValue() == 0 )
			{
				threatSeparation = RandomFloat( vs_threat_initial_distance_first_map_min.GetFloat(), vs_threat_initial_distance_first_map_max.GetFloat() );
			}
			else
			{
				threatSeparation = RandomFloat( vs_threat_initial_distance_min.GetFloat(), vs_threat_initial_distance_max.GetFloat() );
			}
		}
		else
		{
			// If in COOP mode, randomize the threat spacing a bit by shrinking the min and growing the max.
			flMinThreatSeparation *= RandomFloat( 0.8f, 1.0f );
			flMaxThreatSeparation *= RandomFloat( 1.0f, 1.2f );
		}

		//-------------------------------------		
		// Create a vector to hold all of the nav areas that have been accepted for conversion to threat.
		//-------------------------------------		
		CUtlVector<TerrorNavArea *> acceptedThreatAreas;

		//-------------------------------------		
		// Starting at the beginning of the escape route, move through the areas until we have accumulated the 
		// desired threat separation distance and try to plant a threat area here.
		//-------------------------------------		
		int nThreatAreasPlaced = 0;

		for( int i = 1 ; i < escapeRoute.Count() ; i++ )
		{
			TerrorNavArea *pArea = escapeRoute[ i ];
			TerrorNavArea *pParentArea = escapeRoute[ i-1 ];

			float flLength = ( pArea->GetCenter() - pParentArea->GetCenter() ).Length();

			threatSeparation -= flLength;

			if( threatSeparation <= 0.0f )
			{
				// We've covered enough ground that it's time to place another threat area, so
				// collect all the areas within 20 feet, then search these candidate spaces 
				// for a suitable space to convert into a threat area.
				NavAreaCollector collector;
				collector.m_area.EnsureCapacity(256);
				SearchSurroundingAreas( pArea, pArea->GetCenter(), collector, 240.0f );
				
				// Shuffle
				for( int j = 0 ; j < collector.m_area.Count() ; j++ )
				{
					int nRandom = RandomInt( 0, collector.m_area.Count() - 1 );
					CNavArea *pSwap = collector.m_area[ j ];
					collector.m_area[ j ] = collector.m_area[ nRandom ];
					collector.m_area[ nRandom ] = pSwap;
				}

				for( int j = 0 ; j < collector.m_area.Count() ; j++ )
				{
					TerrorNavArea *pCandidateArea = dynamic_cast<TerrorNavArea *>(collector.m_area[ j ] );

					if( pCandidateArea->HasSpawnAttributes( TerrorNavArea::SPAWN_NOTHREAT ) )
					{
						// This area is not allowed to be a threat area.
						continue;
					}
					if( pCandidateArea->GetSizeX() < 24.0f || pCandidateArea->GetSizeY() < 24.0f )
					{
						// This area is too small.
						continue;
					}

					acceptedThreatAreas.AddToTail( pCandidateArea );
					nThreatAreasPlaced++;

					// Now compute a new ThreatSeparation value for the next threat area.
					threatSeparation = RandomFloat( flMinThreatSeparation, flMaxThreatSeparation );
					break;
				}
			}

			if( nThreatAreasPlaced == nMaxThreatAreas )
			{
				break;
			}
		}

		//-------------------------------------		
		// Take the list of accepted threat areas and give them the proper markup.
		//-------------------------------------		
		for ( int i = 0; i < acceptedThreatAreas.Count(); i++ )
		{
			acceptedThreatAreas[i]->SetSpawnAttributes( TerrorNavArea::SPAWN_THREAT );

			if ( DirectorDebugThreatPlacement.GetBool() )
				NDebugOverlay::VertArrow( area->GetCenter() + Vector( 0, 0, 1000 ), area->GetCenter(), 20.0f, 0, 255, 0, 255, true, 9999.9f );
		}

		if ( DirectorDebugThreatPlacement.GetBool() )
		{
			DevMsg("Escape route length is %f\n", flTotalEscapeRouteLength );
		}
		//*******************************************************
		//*******************************************************
		// End threat placement
		//*******************************************************
		//*******************************************************

		// fill the world with wandering zombies
		int totalPopulation = 0;

		float flDensityModifier = TheDirector->GetWanderingZombieDensityModifier();

		totalPopulation = (int)( flDensityModifier * flTotalEscapeRouteLength + 0.5f );
		
		int failCount = 0; // Prevent an infinite loop
		int popCount = totalPopulation;
		while( popCount > 0 && failCount < 1000 )
		{
			TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ RandomInt( 0, TheNavAreas.Count()-1 ) ];
			if ( area->IsValidForWanderingPopulation() )
			{
				area->AddSpawnCount( 1 );
				--popCount;
				failCount = 0;
			}
			else
			{
				++failCount;
			}
		}

		if ( DirectorDebugThreatPlacement.GetBool() ) 
		{
			DevMsg( "Total wandering zombie population = %d wanderers\n", totalPopulation );
		}
	}
	else
	{
		Warning( "ERROR: OnFlowDistancesInitialized failed. The start and/or end area was NULL\n" );
	}

	if ( !TheDirector->IsBackgroundMap() )
	{
		// 
		// Create initial population.
		// Population is updated when a player moves from one nav area to another after this.
		//
		TheTerrorNavMesh()->MaintainWanderingPopulation( true );
	}
}


//-------------------------------------------------------------------------------------------------
//
// Invoked when finale is started
//
void ZombieManager::OnFinaleStart( void )
{
	// reset all spawn sets so they use the finale set
	for( int i=0; i<NUM_LOCATION_TYPES; ++i )
	{
		m_spawnSet[ i ].RemoveAll();
		m_spawnSetTimer[ i ].Invalidate();
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return true if given spot is unobstructed
 */
bool ZombieManager::CanZombieSpawnHere( const Vector &spot, TerrorNavArea *area, ZombieClassType zombieClass, bool isMobRush, CBaseCombatCharacter *characterToIgnore ) const
{
	if ( TheDirector->IsInTransition() )
		return false;

	// HACK to allow relocating hulks in tight quarters
	if ( zombieClass == ZOMBIE_TANK && s_IgnoreSpawnLOS )
		return true;

	// Specials are not allowed to spawn in nav areas marked as crouch (they cannot traverse it)
	if ( zombieClass != ZOMBIE_NORMAL )
	{
		if ( area->HasAttributes( NAV_MESH_CROUCH ) )
			return false;
	}

	int iMask = MASK_ZOMBIESOLID;

	if ( characterToIgnore && characterToIgnore->IsPlayer() )
	{
		CTerrorPlayer *pPZPlayer = ToTerrorPlayer( characterToIgnore );

		if ( pPZPlayer )
		{
			iMask = pPZPlayer->PlayerSolidMask( false );
		}
	}

	// check that there is room to put a zombie here
	trace_t trace;
	UTIL_TraceHull( spot, spot, 
		VEC_HULL_MIN, 
		VEC_HULL_MAX, 
		iMask, characterToIgnore, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );

	if ( trace.startsolid || trace.fraction < 1.0f )
	{
		if ( ZombieDebug.GetBool() && TheDirector->GetCommonInfectedLimit() > 0 )
		{
			Msg( "CanZombieSpawnHere: Spot blocked (%.0f, %.0f, %.0f) for a %s%s\n",
				spot.x, spot.y, spot.z,
				isMobRush?"(mob) ":"",
				ZombieClassName( zombieClass ) );
		}
		return false;
	}

	if ( !area )
	{
		area = (TerrorNavArea *)TheTerrorNavMesh()->GetNavArea( spot );
	}

	bool bTankRunMutation = TheDirector->GetChallengeMode()->TankRun();

	if ( !s_ManualSpawn )
	{
		if ( area )
		{
			if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && !TheDirector->HasAnySurvivorLeftSafeArea() )
			{
				// don't spawn in the start checkpoint
				return false;
			}

			if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_PLAYER_START ) && !bTankRunMutation )
			{
				return false;
			}

			if ( area->IsBlocked( TEAM_ZOMBIE ) )
			{
				return false;
			}

			if ( CZombieBorder::IsBehindZombieBorder( area->GetCenter() ) )
			{
				return false;
			}
		}

		if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_OBSCURED ) )
		{
			// area is dark/hard to see - only check range
			float range;
			CTerrorPlayer *player = (CTerrorPlayer *)UTIL_GetClosestPlayer( spot, TEAM_SURVIVOR, &range );
			if ( player && range < NavObscureRange.GetFloat() )
			{
				// player too close to spawn here - don't clear, though
				return false;
			}
		}
		else if ( !bTankRunMutation )
		{
			// can a survivor see us?
			CDirectorTacticalServices *pTacticalServices = TheDirector->GetTacticalServices();
			if ( pTacticalServices->IsVisibleToTeam( spot + Vector( 0, 0, 0.8f * HumanHeight ), TEAM_SURVIVOR, VMT_DISREGARD_FOV | VMT_DISREGARD_LIGHT, 0, area ) ||
				 pTacticalServices->IsVisibleToTeam( spot + Vector( 0, 0, HalfHumanHeight ), TEAM_SURVIVOR, VMT_DISREGARD_FOV | VMT_DISREGARD_LIGHT, 0, area ) ||
				 pTacticalServices->IsVisibleToTeam( spot + Vector( 0, 0, 1.0f ), TEAM_SURVIVOR, VMT_DISREGARD_FOV | VMT_DISREGARD_LIGHT, 0, area ) )
			{
				if( !TheDirector->IsLocationFoggedToSurvivors( spot ) )
				{
					// clear the nav area we are spawning from
					if ( area )
					{
						area->MarkAreaCleared();
					}
					return false;
				}
			}
		}
	}

	// set spawn data
	g_IsZombieSpawnMobRush = isMobRush;

	if ( zombieClass == NUM_ZOMBIE_CLASSES )
		return false;

	// spawn specific class
	g_ZombieClass = zombieClass;

	// safety check - don't spawn specials very near survivors
	if ( zombieClass != ZOMBIE_NORMAL && !s_IgnoreSpawnLOS && !s_ManualSpawn )
	{
		float minRange = ZombieSpawnSafetyRange.GetFloat();
		ClosestPlayerScan scan( spot, TEAM_SURVIVOR );
		ForEachPlayer( scan );

		CBasePlayer *close = scan.GetPlayer();
		if ( !close )
		{
			// Everyone's dead...
			return false;
		}

		// give us a little bonus distance based on our vertical difference.
		minRange -= fabs( close->GetAbsOrigin().z - spot.z );

		if ( close && ( ( close->GetAbsOrigin() - spot).IsLengthLessThan( minRange ) ) )
		{
			// too near for a special
			return false;
		}
	}

	// Pointlessness check - don't spawn witches in -1 flow distance areas (unless we're in the finale)
	if ( g_ZombieClass == ZOMBIE_WITCH && !s_ManualSpawn )
	{
		if ( area->GetFlowDistance() < 0 && !TheDirector->IsFinale() )
		{
			g_ZombieClass = ZOMBIE_NORMAL;
			Warning( "Witch converted to a normal Infected!\n" );
		}
	}

	return true;
}


//-------------------------------------------------------------------------------------------------
/**
 * Functor to find the best Infected to sacrifice for a new spawn.
 */
class FindBestSacrificeCandidate
{
public:
	FindBestSacrificeCandidate( bool isMobRush )
	{
		m_isMobRush = isMobRush;
		m_bestChoice = NULL;
		m_bestScore = 0.0f;

		// find the lowest flow distance of the Survivor team
		LowestFlowDistance lowestFlow( TEAM_SURVIVOR );
		ForEachTerrorPlayer( lowestFlow );

		m_lowestFlow = lowestFlow.m_flow;
	}

	bool operator() ( INextBot *player )
	{
		if ( player == NULL )
			return true;
		if ( player->GetEntity() == NULL )
			return true;
		if ( !player->GetEntity()->IsAlive() )
			return true;
		if ( player->GetEntity()->IsMarkedForDeletion() )
			return true;

		Infected *infected = dynamic_cast< Infected * >( player );
		if ( infected == NULL )
			return true;

		// Don't cull zombies who are staggering around dying, or are in the process of ragdolling.
		if ( infected->m_lifeState == LIFE_DYING )
			return true;
			
		if ( !infected->IsSacrificeFor( ZOMBIE_NORMAL ) )
		{
			// this infected will not sacrifice for a common 
			return true;
		}
	
		IBody *body = infected->GetBodyInterface();		
		bool isRushing = ( body && body->IsArousal( IBody::INTENSE ) );

		// If attacking, we are excused from culling for a while so mob member two doesn't try to sacrifice number one.
		if ( infected->GetAliveDuration() < ZombieMobSacrificeTimeout.GetFloat() && isRushing )
			return true;

		// make sure no Survivor can see this sacrifice candidate
		if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( infected, TEAM_SURVIVOR, 0, 0, infected->GetLastKnownArea() ) )
		{
			float survivorRangeScore;
			CBasePlayer *close = UTIL_GetClosestPlayer( infected->GetAbsOrigin(), TEAM_SURVIVOR, &survivorRangeScore );
			if ( close == NULL )
			{
				return true;
			}
			
			// scale 'range score' to be in the same domain as 'duration since last seen'
			survivorRangeScore *= 0.05f;
		
			//
			// Build score to prefer sacrificing infected in this order:
			// 1) longest out of the active set, farthest behind the last Survivor, seen or not
			// 2) least recently seen Infected (not including those never seen)
			// 3) farthest away never-seen (only mobs can steal these)
			//
			float score = 0.0f;
			const float minSawTime = 3.0f;
			
			if ( !infected->IsInActiveSet() && 
				 m_lowestFlow > infected->GetFlowDistance() )
			{
				// we are out of the active set and behind the Survivors
				if ( infected->HasBeenSeenBySurvivors() )
				{
					// wait a minimum time since last saw before re-using
					if ( infected->GetTimeSinceVisibleToSurvivor() < minSawTime )
					{
						return true;
					}

					// prefer to steal infected behind the group, out of the set
					const float leftBehindFactor = 10.0f;
					score = leftBehindFactor * ( infected->GetTimeSinceVisibleToSurvivor() + survivorRangeScore );
				}
				else
				{
					// this infected was passed by and never seen - prefer him
					const float leftBehindUnseenFactor = 1000.0f;
					score = leftBehindUnseenFactor * survivorRangeScore;
				}
			}
			else if ( infected->HasBeenSeenBySurvivors() )
			{
				// we are in the active set, or ahead of it
				
				// wait a minimum time since last saw before re-using
				if ( infected->GetTimeSinceVisibleToSurvivor() < minSawTime )
				{
					return true;
				}

				score = infected->GetTimeSinceVisibleToSurvivor();
			}
			else
			{
				// don't steal Infected that have not yet been seen and are in the active
				// set or ahead of the Survivor group
				return true;
			}

			if ( score > m_bestScore )
			{			
				m_bestChoice = player;
				m_bestScore = score;
			}
		}

		return true;
	}

	INextBot *m_bestChoice;
	float m_bestScore;

	bool m_isMobRush;				// if true, we are culling to find a spot for a mob rusher
	float m_lowestFlow;
};


//--------------------------------------------------------------------------------------------
/**
 * Trace filter that skips all Infected
 */
class TraceFilterIgnoreInfected : public CTraceFilterSimple
{
public:
	TraceFilterIgnoreInfected( const IHandleEntity *passentity, int collisionGroup )
		: CTraceFilterSimple( passentity, collisionGroup )
	{
	}

	virtual bool ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask )
	{
		if ( CTraceFilterSimple::ShouldHitEntity( pServerEntity, contentsMask ) )
		{
			CBaseEntity *entity = EntityFromEntityHandle( pServerEntity );
			return ( entity->MyInfectedPointer() == NULL );
		}
		return false;
	}
};


//-------------------------------------------------------------------------------------------------
/**
 * Create a common infected at the given spot.
 */
CBaseCombatCharacter *ZombieManager::SpawnCommonZombie( TerrorNavArea *spawnArea, const Vector &spotDesired, CommonInfectedSpawnDirective spawnDirective )
{
	if ( !m_isSpawningAllowed )
		return NULL;

	// check that there is room to put a zombie here (large physics props may have moved, etc)
	// explicitly ignore other Infected - our collision will resolve our positions
	trace_t trace;
	Vector spot;

	// TODO: We need a way to ask the zombie we're about to spawn how big it is (zombies are 26x26x68)
	const float halfSize = 15.0f;
	const float standHeight = 70.0f;
	Vector mins( -halfSize, -halfSize, 0.0f );
	Vector maxs( halfSize, halfSize, standHeight );

	TraceFilterIgnoreInfected filter( NULL, COLLISION_GROUP_PLAYER_MOVEMENT );

	UTIL_TraceHull( spotDesired, spotDesired, mins, maxs, MASK_ZOMBIESOLID, &filter, &trace );

	if ( trace.startsolid || trace.fraction < 1.0f )
	{
		static Vector vStepHeight( 0, 0, StepHeight );
		UTIL_TraceHull( spotDesired + vStepHeight, spotDesired, mins, maxs, MASK_ZOMBIESOLID, &filter, &trace );

		if ( trace.startsolid || trace.fraction == 0.0f )
		{
			if ( ZombieDebug.GetBool() )
			{
				Msg( "%3.2f: SpawnCommonZombie: Spot blocked (%.0f, %.0f, %.0f)\n", gpGlobals->curtime, spot.x, spot.y, spot.z );
				NDebugOverlay::Cross3D( spot, 5.0f, 255, 255, 0, true, 120.0f );
				NDebugOverlay::Text( spot, "Blkd", false, 15.0f );
			}
			return NULL;
		}
		spot = trace.endpos;
	}
	else
	{
		spot = spotDesired;
	}

	if ( ZombiePreventBurrowing.GetBool() )
	{
		// Test for spawns under displacement surfaces.
		// This happens if a nav area is underneath a displacement surface, and is a pain because the space
		// underneath a displacement is not 'solid'.
		Vector start = spot;
		Vector end = start + Vector( 0, 0, 500.0f );
		UTIL_TraceHull( spot, end, mins, maxs, MASK_ZOMBIESOLID_BRUSHONLY, &filter, &trace );

		if ( trace.fraction > 0 )
		{
			end = start;
			start = trace.endpos;
			UTIL_TraceHull( start, end, mins, maxs, MASK_ZOMBIESOLID_BRUSHONLY, &filter, &trace );
			if ( trace.fraction < 1 && trace.IsDispSurface() )
			{
				int areaID = (spawnArea) ? spawnArea->GetID() : -1;
				Warning( "Zombie tried to spawn under displacement in nav area %d, setpos %.1f %.1f %.1f\n",
					areaID, spot.x, spot.y, spot.z );
				return NULL;
			}
		}
	}

	// create the zombie
	Infected *bot = (Infected *)CreateEntityByName( "infected" );
	if ( bot )
	{
		m_commonInfectedSpawnDirective = spawnDirective;
		bot->SetAbsOrigin( spot );
		bot->SetAbsAngles( QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) );
		if( g_bSpawnAtConstAng )
		{
			bot->SetAbsAngles( QAngle( 0.0f, g_flConstSpawnAng, 0.0f ) );
		}
		DispatchSpawn( bot );

		// update once to allow NextBot system to initialize
		bot->Update();
		
		// Now go do whatever I was spawned to do.
		switch( spawnDirective )
		{
		case DIRECTIVE_MOB_RUSH:
			bot->AttackSurvivorTeam();
			break;

		case DIRECTIVE_AMBIENT_MOB:
			bot->RunAmbientMob();
			break;

		case DIRECTIVE_NONE:
		default:
			if( TheDirector->GetNumReservedWanderers() <= TheDirector->GetDesiredNumReservedWanderers() )
			{
				// Set my status as reserved
				bot->SetReservedWandererStatus( true );
			}
			else
			{
				bot->SetReservedWandererStatus( false );
			}
			break;
		}

		++m_populationCounter;

	
		CL4D_GameStats.Event_SpawnZombie( ZOMBIE_NORMAL, 1 );
		m_commonInfectedSpawnDirective = DIRECTIVE_NONE;
		return bot;
	}

	return NULL;
}


//-------------------------------------------------------------------------------------------------
/**
 * Add each usable area in "currentSet" to "spawnSet"
 * NOTE: SPAWN_EMPTY areas are always usable by mobs and PZs.
 */
void ZombieManager::AccumulateSpawnAreaCollection( const NavAreaVector &currentSet, MobLocationType location, ZombieClassType zombieType, float limitDistance, NavAreaVector *spawnSet, bool isDebugSpawnSet, bool bUseZombieBorders ) const
{
	VPROF_BUDGET( "ZombieManager::AccumulateSpawnAreaCollection", "ZOMBIE" );

	//-------------------------------------------------------------------------
	// @HACKHACK: Disallow spawn inside port-a-potty in c4m5 [11/3/2009 tom]
	int iRejectArea = -1;
	if ( CTerrorGameRules::IsVersusMode() && TheDirector->IsFinale() ) 
	{
		const char *pszMapName = STRING( gpGlobals->mapname );
		if ( pszMapName[0] == 'c' && pszMapName[1] == '4' && pszMapName[2] == 'm'  && pszMapName[3] == '5' )
		{
			iRejectArea = 486375;
		}
	}
	//-------------------------------------------------------------------------

	float farRangeSq = 0.0f;

	SurvivorCollector team;
	float surroundTooFarXYSq = 0;
	float surroundTooFarZ = 0;

	if ( location == LARGE_VOLUME )
	{
		if ( TheDirector->GetShouldConstrainLargeVolumeSpawn() )
		{
			surroundTooFarXYSq = Square( z_large_volume_mob_too_far_xy.GetFloat() );
			surroundTooFarZ = z_large_volume_mob_too_far_z.GetFloat();
		}
		else
		{
			surroundTooFarZ = surroundTooFarXYSq = FLT_MAX;
		}
		ForEachSurvivor( team );
	}

	// Tank run mutation has more lenient spawning rules
	bool bTankRunMutation = TheDirector->GetChallengeMode()->TankRun();

	// ignore cleared status for special zombies and during finales, survival, and battlefields
	bool bIgnoreClearedFlag = ( location != SPECIALS_IN_FRONT_OF_SURVIVORS && 
								location != SPECIALS_ANYWHERE && 
								location != NEAR_POSITION && 
								!bTankRunMutation && 
								!TheDirector->IsFinale() && 
								!TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() && 
								!TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive() ) ||
							  ( TheDirector->GetShouldIgnoreClearStateForSpawn() );

	FOR_EACH_VEC( currentSet, sit )
	{
		TerrorNavArea *area = (TerrorNavArea*)currentSet[ sit ];

		if ( area->IsTerrorMarked() )
		{
			// already used this area
			continue;
		}

		area->TerrorMark();

		if ( area->GetAttributes() & (NAV_MESH_JUMP | NAV_MESH_CROUCH) )
		{
			// don't use jump or crouch areas
			continue;
		}

		if ( area->HasAttributes( TerrorNavArea::NAV_TANK_ONLY | TerrorNavArea::NAV_MOB_ONLY ) )
		{
			// these areas may be inside of walls - don't use
			continue;
		}

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_PLAYER_START ) && !bTankRunMutation )
		{
			continue;
		}

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE | TerrorNavArea::SPAWN_RESCUE_CLOSET ) )
		{
			// off limit areas
			continue;
		}

		if (m_iSpawnDirectionFilter != 0 && m_iSpawnDirectionFilter != 0xff)
		{
			int direction = ( area->GetSpawnAttributes() & TerrorNavArea::SPAWN_DIRECTION_INFO ) >> 24;
			if ( ( m_iSpawnDirectionFilter & (1 << direction ) ) == 0 )
			{
				continue;   // we don't match the direction filter
			}
		}


		//-------------------------------------------------------------------------
		// @HACKHACK: Disallow spawn inside port-a-potty in c4m5 [11/3/2009 tom]
		if ( iRejectArea >= 0 && area->GetID() == (unsigned)iRejectArea )
		{
			continue;
		}
		//-------------------------------------------------------------------------

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_NO_MOBS ) && !bTankRunMutation )
		{
			if ( CTerrorGameRules::HasPlayerControlledZombies())
			{
				// allow everyone except mobs and tanks to spawn in no_mob areas
				if ( (zombieType == ZOMBIE_NORMAL || zombieType == ZOMBIE_TANK) )
					continue;
			}
			else
			{
				// keep old behavior in coop mode
				if ( !( location == ABOVE_SURVIVORS || location == SPECIALS_IN_FRONT_OF_SURVIVORS || location == SPECIALS_ANYWHERE ) )
					continue;
			}
		}

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && (area->GetFlowDistance() < TheTerrorNavMesh()->GetMaxNonCheckpointFlowDistance()) && !bTankRunMutation )
		{
			// don't spawn in starting checkpoint
			continue;
		}

		if ( area->IsBlocked( TEAM_ZOMBIE ) )
		{
			// off limits
			continue;
		}

		if ( bUseZombieBorders && CZombieBorder::IsBehindZombieBorder( area->GetCenter() ) )
			continue;

		// it mobs or scavenge mode mobs can come from anywhere
		if ( location != NEAR_IT_VICTIM && !CTerrorGameRules::IsScavengeMode() && TheDirector->GetChallengeMode()->EnforceFinaleSpawnRules() )
		{
			if ( !TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() )
			{
				bool bIsFinale = TheDirector->IsFinale() && !TheDirector->GetScriptedEventManager()->IsCustomPanicFinale();

				if ( !bIsFinale && area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
				{
					// don't use finale areas if the finale hasn't yet started
					continue;
				}

				if ( bIsFinale && !area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
				{
					// ONLY only use finale areas if the finale has started
					continue;
				}
			}
			else
			{
				if ( TheDirector->GetSurvivalMode()->GetSurvivalTriggerType() == CDirectorSurvivalMode::SURVIVAL_TRIGGER_FINALE && !area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
				{
					// Survival rounds in finale areas should only use finale spawn areas
					continue;
				}
			}
		}

		// ignore cleared status for special zombies and during finales, survival, and battlefields
		if ( !bIgnoreClearedFlag )
		{
			if ( !area->IsSpawningAllowed() )
			{
				// don't use areas Survivors have recently cleared
				continue;
			}
		}

		{
		VPROF( "ZombieManager::AccumulateSpawnAreaCollection -- visibility" );
		if ( !bTankRunMutation && area->IsCompletelyVisibleToSurvivorTeam() )
		{
			// don't use areas that are likely in line of sight UNLESS they are in fog
			if( !TheDirector->IsLocationFoggedToSurvivors( area->GetCenter() ) )
			{
				// Completely visible and not fogged.
				continue;
			}
		}
		}

		switch( location )
		{
			case IN_FRONT_OF_SURVIVORS:
			case SPECIALS_IN_FRONT_OF_SURVIVORS:
			{
				// only use areas in front of the survivors
				if ( !area->IsFlowValid() || area->GetFlowDistance() < limitDistance )
				{
					continue;
				}
				break;
			}

			case BEHIND_SURVIVORS:
			{
				// only use areas behind the survivors
				if ( area->GetFlowDistance() > limitDistance )
				{
					continue;
				}
				break;
			}

			case ABOVE_SURVIVORS:
			{
				// only use areas above all survivors
				const float aboveRange = 100.0f;
				if ( area->GetCenter().z < limitDistance + aboveRange )
				{
					continue;
				}
				break;
			}

			case NEAR_IT_VICTIM:
			{
				// only use areas within a band near the IT victim
				const float behindFlow = 1000.0f;
				const float aheadFlow = 2000.0f;
				if ( area->GetFlowDistance() > limitDistance + aheadFlow ||
					area->GetFlowDistance() < limitDistance - behindFlow )
				{
					continue;
				}
				break;
			}

			case NEAR_POSITION:
				{
					// only use areas near the position
					const float rangeSquared = m_preferredMobPositionRange * m_preferredMobPositionRange;
					if ( area->GetCenter().DistToSqr( m_preferredMobPosition ) > rangeSquared )
					{
						continue;
					}
					break;
				}

			case LARGE_VOLUME:
			{
				bool bTooFar = true;
				for ( int i = 0; i < team.m_survivor.Count(); i++ )
				{
					const Vector &survivorOrigin = team.m_survivor[i]->GetAbsOrigin();
					const Vector &areaOrigin = area->GetCenter();
					float distSq = ( survivorOrigin.AsVector2D() - areaOrigin.AsVector2D() ).LengthSqr();
					if ( distSq < surroundTooFarXYSq )
					{
						float distZ = fabsf( survivorOrigin.z - areaOrigin.z );
						if ( distZ < surroundTooFarZ )
						{
							bTooFar = false;
							break;
						}
					}
				}
				if ( bTooFar )
				{
					continue;
				}
				break;
			}
		}

		//
		// A valid spawn area. Add it to the set
		//
		spawnSet->AddToTail( area );

		if ( location == FAR_AWAY_FROM_SURVIVORS || location == VERSUS_FINALE_DISTANCE )
		{
			CTerrorPlayer *survivor = TheDirector->GetTacticalServices()->GetClosestSurvivor( area->GetCenter() );
			if ( survivor )
			{
				float rangeSq = ( survivor->GetAbsOrigin() - area->GetCenter() ).LengthSqr();
				if ( rangeSq > farRangeSq )
				{
					farRangeSq = rangeSq;
				}
			}
		}
		else if ( isDebugSpawnSet )
		{
			TheTerrorNavMesh()->AddToSelectedSet( area );
		}
	}

	if ( location == FAR_AWAY_FROM_SURVIVORS || location == VERSUS_FINALE_DISTANCE )
	{
		// remove the closest of the collected areas
		float tooCloseRangeSq = 0;
		float tooFarRangeSq = 0;

		if ( location == VERSUS_FINALE_DISTANCE )
		{
			float flSafteyRange = ( zombieType == ZOMBIE_TANK ) ? ZombieFinaleTankSpawnSafetyRange.GetFloat() : ZombieFinaleSpawnSafetyRange.GetFloat();
			float flClose = flSafteyRange;
			float flFar = flSafteyRange * 2;

			tooFarRangeSq = flFar * flFar;
			tooCloseRangeSq = flClose * flClose;
		}
		else
		{
			float tooCloseRangeSq = 0.25f * sqrt( farRangeSq );
			tooCloseRangeSq *= tooCloseRangeSq;
		}

		// this is hacky - we're using internal knowledge of FastRemove to 
		// know that the vector isnt invalidated if we walk it backwards
		// while we delete
		for( int i=spawnSet->Size()-1; i>=0; --i )
		{
			CNavArea *testArea = spawnSet->Element( i );

			CTerrorPlayer *survivor = TheDirector->GetTacticalServices()->GetClosestSurvivor( testArea->GetCenter() );
			if ( survivor )
			{
				float rangeSq = ( survivor->GetAbsOrigin() - testArea->GetCenter() ).LengthSqr();

				if ( rangeSq < tooCloseRangeSq || ( location == VERSUS_FINALE_DISTANCE && rangeSq > tooFarRangeSq ) )
				{
					// this area is too close to the Survivors to use
					spawnSet->FastRemove( i );
				}
				else if ( isDebugSpawnSet )
				{
					TheTerrorNavMesh()->AddToSelectedSet( testArea );
				}
			}			
		}
	}
}


//-------------------------------------------------------------------------------------------------
void ZombieManager::AccumulateSurvivorActiveSet( MobLocationType location, ZombieClassType zombieType, float limitDistance, NavAreaVector *spawnSet, bool isDebugSpawnSet ) const
{
	// collect the active area set from each living Survivor
	SurvivorCollector team;
	ForEachSurvivor( team );

	for( int i = 0; i < team.m_survivor.Count(); ++i )
	{
		AccumulateSpawnAreaCollection( team.m_survivor[i]->GetActiveAreaSet(), location, zombieType, limitDistance, spawnSet, isDebugSpawnSet, false );
	}
}


//-------------------------------------------------------------------------------------------------
void ZombieManager::StartJimmyTimer()
{
	m_jimmyTimer.Start( RandomFloat( z_jimmy_min_spawn_time, z_jimmy_max_spawn_time ) );
}

//-------------------------------------------------------------------------------------------------
void ZombieManager::OnFallenSurvivorSpawned( void )
{
	m_iFallenSurvivorCount++;
}

//-------------------------------------------------------------------------------------------------
void ZombieManager::OnFallenSurvivorRemoved( bool bKilled )
{
	Assert( m_iFallenSurvivorCount > 0 );

	if ( bKilled )
	{
		// set the suppression timer
		m_FallenSurvivorSuppressTimer.Start( z_fallen_kill_suppress_time.GetFloat() );
	}

	m_iFallenSurvivorCount--;
}

//-------------------------------------------------------------------------------------------------
bool ZombieManager::IsFallenSurvivorAllowed() const
{
	if ( m_iFallenSurvivorCount > z_fallen_max_count.GetInt() )
		return false;

	if ( m_FallenSurvivorSuppressTimer.GetRemainingRatio() > 0.0f )
		return false;

	return true;
}
