// Director.cpp
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "namedpoints.h"
#include "fmtstr.h"
#include "team.h"
#include "physobj.h"
#include "tier0/vprof.h"

#include "vscript_server.h"
#include "engine/ienginetrace.h"
#include "terror.h"
#include "playerspawn.h"
#include "terrornav.h"
#include "director.h"
#include "terrorgamerules.h"
#include "zombiemanager.h"
#include "terrorfunctorutils.h"
#include "changelevel.h"
#include "checkpoint.h"
#include "game.h"
#include "utlbuffer.h"
#include "nextbotmanager.h"
#include "nextbot.h"
#include "zombiebot/infected/infected.h"
#include "nextbotmanager.h"
#include "eventlog.h"
#include "itemweaponspawn.h"
#include "survivorposition.h"
#include "playerreport.h"
#include "weapons/firstaidkit.h"
#include "datacache/imdlcache.h"
#include "music.h"
#include "zombiebot/witch/witch.h"
#include "zombieplayerbot/tank/tank.h"
#include "terrorpanels.h"
#include "bot_util.h"
#include "shared_util.h"
#include "itemweaponspawn.h"
#include "mapinfo.h"
#include "world.h"
#include "tier0/icommandline.h"
#include "itemweaponspawn.h"
#include "weapons/painpills.h"

#include "survivorbot/survivorbot.h"
#include "ai_speechqueue.h"
#include "playercollector.h"
#include "l4d_gamestats.h"
#include "inforemarkable.h"
#include "basepropdoor.h"
#include "doors.h"
#include "escaperoute.h"
#include "logicentities.h"

#include "director_tuning_base_script_nut.h"

#include "matchmaking/imatchframework.h"
#include "matchmaking/left4dead/imatchext_l4d.h"

#include "eventqueue.h" // for director journal 

#include "director_tactical.h"
#include "director_itemmanager.h"
#include "director_music.h"
#include "director_session.h"
#include "director_scavenge.h"
#include "director_survival.h"
#include "director_versus.h"
#include "director_challenge.h"
#include "director_scriptedevents.h"

#include "rr_scriptbridge.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


/************************
* The global singleton
************************/
CDirector *TheDirector = NULL;

extern void RecreateTransitionedPlayers( KeyValues *saveData );
extern bool IsInCommentaryMode( void );

extern ConVar ZombieDifficulty;
extern ConVar ZombieSpawnRange;
extern ConVar mp_restartgame;
extern ConVar ZombieGhostGroupSpawn;
extern ConVar ZombieGhostSpawnInterval;
extern ConVar ZombieGhostOfferSpawnSafetyTime;
extern ConVar ZombieGhostOfferAcceptanceTime;
extern ConVar DirectorDebugThreatPlacement;

ConVar sv_hibernate_when_empty( "sv_hibernate_when_empty", "1", 0, "Puts the server into extremely low CPU usage mode when no clients connected" );

ConVar director_test_loop( "director_test_loop", "0", FCVAR_CHEAT, "Allow a team of nothing but bots, advance through maps and loop back to start" );
ConVar director_test_loop_rotate_maps( "director_test_loop_rotate_maps", "1", FCVAR_CHEAT, "When looping, advance to the next map when reach end of campaign" );
ConVar director_test_loop_restarts_before_rotate( "director_test_loop_restarts_before_rotate", "4", FCVAR_CHEAT, "When looping and rotating, how many times to restart before moving to next campaign" );
ConVar director_test_loop_time( "director_test_loop_time", "3", FCVAR_CHEAT, "When looping, stay in each map for at most the amount of time, in minutes, specified" );

ConVar ZombieGhostFinaleSpawnInterval( "z_ghost_finale_spawn_interval", "20", FCVAR_CHEAT, "Interval for spawning special zombies during the finale" );
ConVar ZombieGhostCheckpointSpawnInterval( "z_ghost_checkpoint_spawn_interval", "30", FCVAR_CHEAT, "Interval for spawning special zombies while survivors are in the checkpoint" );

void OnAllBotGameChanged( IConVar *var, const char *pOldValue, float flOldValue );
ConVar AllowAllBotGame( "sb_all_bot_game", "0", FCVAR_CHEAT, "Allow a server of nothing but bots", OnAllBotGameChanged );
void OnAllBotGameChanged( IConVar *var, const char *pOldValue, float flOldValue )
{
	// If we allow an all bot team, then we shouldn't hibernate when empty
	sv_hibernate_when_empty.SetValue( !AllowAllBotGame.GetBool() );
}
ConVar allow_all_bot_survivor_team( "allow_all_bot_survivor_team", "0", 0, "Allow a survivor team of nothing but bots. Human players are still required for the game to be active." );
ConVar director_allow_infected_bots( "director_allow_infected_bots", "1", 0, "Allow bots to fill empty slots on the infected team" );

ConVar ZombieBreakableDamage( "z_breakable_damage", "4", FCVAR_CHEAT );

ConVar DirectorReadyDuration( "director_ready_duration", IsX360() ? "30" : "60", FCVAR_CHEAT, "If nonzero, survivor team has this amount of time to get ready before starting out" );
ConVar DirectorReadyRadius( "director_ready_radius", "300", FCVAR_CHEAT, "The distance survivors can move from the starting weapons during the ready period" );

ConVar DirectorNoDeathCheck( "director_no_death_check", "0", FCVAR_CHEAT, "Disable survivor team death ending scenario" );
ConVar DirectorNoMobs( "director_no_mobs", "0", FCVAR_CHEAT, "Disable mob rushes" );
ConVar DirectorNoBosses( "director_no_bosses", "0", FCVAR_CHEAT, "Disable boss spawns" );
ConVar DirectorNoSpecials( "director_no_specials", "0", FCVAR_CHEAT, "Disable PZ spawns" );
ConVar DirectorSpecialSpawnDelay( "z_director_special_spawn_delay", "10", FCVAR_CHEAT );
ConVar DirectorNoSurvivorBots( "director_no_survivor_bots", "0", FCVAR_CHEAT, "Disable filling out the survivor team with bots" );
ConVar DirectorSpectateSpecials( "director_spectate_specials", "0", FCVAR_CHEAT, "Allow spectating zombies" );
ConVar DirectorForceWitch( "director_force_witch", "0", FCVAR_CHEAT );
ConVar DirectorForceTank( "director_force_tank", "0", FCVAR_CHEAT );
ConVar DirectorTankOfferDebug( "director_tank_offer_debug", "0", FCVAR_CHEAT );
ConVar DirectorTankBypassMaxFlowTravel( "director_tank_bypass_max_flow_travel", "1500", FCVAR_CHEAT );

ConVar director_always_allow_wanderers( "director_always_allow_wanderers", "0", FCVAR_CHEAT );
ConVar director_num_reserved_wanderers( "director_num_reserved_wanderers", "0", FCVAR_CHEAT );
ConVar z_wandering_density( "z_wandering_density", "0.03", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorClearedWandererRespawnChance( "cleared_wanderer_respawn_chance", "0", FCVAR_CHEAT, "Chance to replenish wanderers in cleared nav areas" );

ConVar DirectorSpecialInitialSpawnDelayMaxExtra( "director_special_initial_spawn_delay_max_extra", "180", FCVAR_CHEAT );

ConVar ZombieRoundStartReplacementTime("z_round_start_replacement_time", "30", FCVAR_CHEAT);

ConVar DirectorTankMinInterval( "director_tank_min_interval", "350", FCVAR_CHEAT );
ConVar DirectorTankMaxInterval( "director_tank_max_interval", "500", FCVAR_CHEAT );
ConVar DirectorTankCheckpointInterval( "director_tank_checkpoint_interval", "15", FCVAR_CHEAT, "Min time after leaving a checkpoint that a tank can spawn" );
ConVar DirectorTankOffer( "director_tank_force_offer", "0", FCVAR_CHEAT, "Forces the director to offer a tank" );

ConVar DirectorTankLotteryEntryTime( "director_tank_lottery_entry_time", "0.1", FCVAR_CHEAT, "Time it takes for entry into the tank lottery" );
ConVar DirectorTankLotterySelectionTime( "director_tank_lottery_selection_time", "4", FCVAR_CHEAT, "Time it takes for selection in the tank lottery" );

ConVar RescueInterval( "rescue_interval", "2.5", FCVAR_CHEAT, "Dead survivors are checked to start calling for help this often" );
ConVar RescueIgnoreDistance( "rescue_ignore_distance", "2000", FCVAR_CHEAT, "If living survivors are this far past a rescuable survivor, he stops calling for help" );
ConVar RescueFinaleIgnoreDistance( "rescue_finale_ignore_distance", "4000", FCVAR_CHEAT, "If living survivors are this far past a rescuable survivor, he stops calling for help" );
ConVar RescueMinDeadTime( "rescue_min_dead_time", "60", FCVAR_CHEAT, "Duration in seconds a survivor must be dead before being rescuable" );
ConVar RescueDistance( "rescue_distance", "4500", FCVAR_CHEAT, "Living survivors must travel this far past a dead survivor's corpse to be able to rescue him" );
ConVar RescueSpawnRange( "rescue_spawn_range", "2000", FCVAR_CHEAT, "info_survivor_rescue ents will be considered if they are this close to the leading survivor" );
ConVar RescueFinaleSpawnRange( "rescue_finale_spawn_range", "4000", FCVAR_CHEAT, "info_survivor_rescue ents will be considered if they are this close to the leading survivor" );
ConVar RescueSpawnFlow( "rescue_spawn_flow", "400", FCVAR_CHEAT, "info_survivor_rescue ents will be considered if they are no more than this far ahead in flow distance from the leading survivor" );
ConVar RescueDisabled( "sv_rescue_disabled","0", FCVAR_NONE, "If set to 1, dead survivors will never be rescue-able.");

ConVar DirectorDebug( "director_debug", "0", FCVAR_CHEAT );

ConVar DirectorIngressRange( "director_ingress_range", "3000", FCVAR_CHEAT );

// tom: increased from 60 to 120 until our load times are under control
ConVar DirectorTransitionTimeout( "director_transition_timeout", (IsX360() ? "100" : "120"), FCVAR_CHEAT, "Duration (in seconds) to wait for survivors to transition across changelevels" );

ConVar DirectorSpecialOriginalOfferLength( "director_special_original_offer_length", "30", FCVAR_CHEAT, "How long is given to the first player to accept the offer of a special zombie." );
ConVar DirectorSpecialFinaleOfferLength( "director_special_finale_offer_length", "10", FCVAR_CHEAT, "How long is given to a player to accept the offer of a special zombie during the finale." );

ConVar DirectorSurvivorMovementWindow( "director_survivor_movement_window", "10.0", FCVAR_CHEAT );

ConVar DirectorThreatClearRadius( "director_threat_clear_radius", "500", FCVAR_CHEAT, "Prevent wandering zombies within this radius of threats" );

// Versus mode
ConVar DirectorPrivate_ZombieCommonLimit( "z_common_limit", "30", FCVAR_CHEAT, "How many common infecteds we can have at once." );

ConVar DirectorPrivate_DirectorSpecialRespawnInterval( "director_special_respawn_interval", "45", FCVAR_CHEAT );

ConVar DirectorPrivate_DirectorPanicWavePauseMin( "director_panic_wave_pause_min", "5", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorPanicWavePauseMax( "director_panic_wave_pause_max", "7", FCVAR_CHEAT );

ConVar DirectorPrivate_DirectorBuildUpMinInterval( "director_build_up_min_interval", "15", FCVAR_CHEAT );

ConVar DirectorPrivate_DirectorRelaxMinInterval( "director_relax_min_interval", "30", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorRelaxMaxInterval( "director_relax_max_interval", "45", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorRelaxMaxFlowTravel( "director_relax_max_flow_travel", "3000", FCVAR_CHEAT );

ConVar DirectorPrivate_DirectorSustainPeakMinTime( "director_sustain_peak_min_time", "3", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorSustainPeakMaxTime( "director_sustain_peak_max_time", "5", FCVAR_CHEAT );

ConVar DirectorPrivate_ZombieMobSpawnMinTimeEasy( "z_mob_spawn_min_interval_easy", "120", FCVAR_CHEAT );	// 2 minutes
ConVar DirectorPrivate_ZombieMobSpawnMinTimeNormal( "z_mob_spawn_min_interval_normal", "90", FCVAR_CHEAT );	// 1.5 minutes
ConVar DirectorPrivate_ZombieMobSpawnMinTimeHard( "z_mob_spawn_min_interval_hard", "90", FCVAR_CHEAT );		// 1.5 minutes
ConVar DirectorPrivate_ZombieMobSpawnMinTimeExpert( "z_mob_spawn_min_interval_expert", "90", FCVAR_CHEAT );	// 1.5 minutes

ConVar DirectorPrivate_ZombieMobSpawnMaxTimeEasy( "z_mob_spawn_max_interval_easy", "240", FCVAR_CHEAT );		// 4 minutes
ConVar DirectorPrivate_ZombieMobSpawnMaxTimeNormal( "z_mob_spawn_max_interval_normal", "180", FCVAR_CHEAT );	// 3 minutes
ConVar DirectorPrivate_ZombieMobSpawnMaxTimeHard( "z_mob_spawn_max_interval_hard", "180", FCVAR_CHEAT );		// 3 minutes
ConVar DirectorPrivate_ZombieMobSpawnMaxTimeExpert( "z_mob_spawn_max_interval_expert", "180", FCVAR_CHEAT );	// 3 minutes

ConVar DirectorPrivate_DirectorSpecialInitialSpawnDelayMin( "director_special_initial_spawn_delay_min", "30", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorSpecialInitialSpawnDelayMax( "director_special_initial_spawn_delay_max", "60", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorZombieGhostDelayMin( "z_ghost_delay_min", "20", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorZombieGhostDelayMax( "z_ghost_delay_max", "30", FCVAR_CHEAT );

ConVar DirectorPrivate_DirectorTankRunSpawnDelay( "tank_run_spawn_delay", "15", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorSpawnBehindSurvivorsDistance( "spawn_behind_survivors_distance", "0", FCVAR_CHEAT );

ConVar DirectorPrivate_DirectorMobMinSize( "z_mob_spawn_min_size", "10", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorMobMaxSize( "z_mob_spawn_max_size", "30", FCVAR_CHEAT );
ConVar DirectorPrivate_DirectorMobRechargeRate( "z_mob_recharge_rate", "0.0025", FCVAR_CHEAT );

ConVar DirectorPrivate_ZombieMegaMobSize( "z_mega_mob_size", "50", FCVAR_CHEAT );

ConVar DirectorPrivate_DirectorZombieDontClear( "z_dont_clear", "0", FCVAR_CHEAT );

ConVar DirectorPrivate_DirectorIntensityThreshold( "director_intensity_threshold", "0.9", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar DirectorPrivate_DirectorIntensityRelaxThreshold( "director_intensity_relax_threshold", "0.9", FCVAR_CHEAT, "All survivors must be below this intensity before a Peak is allowed to switch to Relax (in addition to the normal peak timer)" );
ConVar DirectorPrivate_DirectorIntensityRelaxAllowWanderersThreshold( "director_intensity_relax_allow_wanderers_threshold", "0.3", FCVAR_CHEAT, "All survivors must be below this intensity during RELAX for wandering zombies to be spawned" );
ConVar DirectorPrivate_DirectorIntensityRelaxAllowWanderersThresholdHard( "director_intensity_relax_allow_wanderers_threshold_hard", "0.5", FCVAR_CHEAT, "All survivors must be below this intensity during RELAX for wandering zombies to be spawned" );
ConVar DirectorPrivate_DirectorIntensityRelaxAllowWanderersThresholdExpert( "director_intensity_relax_allow_wanderers_threshold_expert", "0.8", FCVAR_CHEAT, "All survivors must be below this intensity during RELAX for wandering zombies to be spawned" );

ConVar DirectorPrivate_DirectorUseFogSpawning( "z_fog_spawn", "0", FCVAR_CHEAT, "Set to 1 to use fogged areas as valid spawn areas" );

ConVar DirectorPrivate_DirectorGauntletMovementThreshold( "director_gauntlet_movement_threshold", "500.0", FCVAR_CHEAT, "If you move less than this in DirectorGauntletMovementTimer seconds, you will get an increasing break between mobs." );
ConVar DirectorPrivate_DirectorGauntletMovementTimerLength( "director_gauntlet_movement_timer_length", "10.0", FCVAR_CHEAT, "If you don't cross the movement threshold in this amount of time, you get increasing break time added between mobs." );
ConVar DirectorPrivate_DirectorGauntletMovementBonus( "director_gauntlet_movement_bonus", "5.0", FCVAR_CHEAT, "If you don't cross the movement threshold in DirectorGauntletMovementTimer seconds, you will get this much bonus time added between mobs." );
ConVar DirectorPrivate_DirectorGauntletMovementBonusMax( "director_gauntlet_movement_bonus_max", "30.0", FCVAR_CHEAT, "Maximum amount of bonus time you can accumulate from not moving." );

// cuing mob music
ConVar DirectorPrivate_DirectorMusicDynamicMobSpawnSize( "director_music_dynamic_mob_size", "25", FCVAR_CHEAT, "Spawning a mob this large can play music" );
ConVar DirectorPrivate_DirectorMusicDynamicMobStopSize( "director_music_dynamic_mobstop_size", "8", FCVAR_CHEAT, "When a mob gets to this size we think about stopping the music" );
ConVar DirectorPrivate_DirectorMusicDynamicMobScanStopSize( "director_music_dynamic_scanmobstop_size", "3", FCVAR_CHEAT, "When see less than this many of a mob, music stops" );

ConVar DirectorPrivate_DirectorSurvivorMaxIncapacitatedCount( "survivor_max_incapacitated_count", "2", FCVAR_CHEAT, "How many times you can be incapacitated instead of killed between health kits." );

extern ConVar ZombieMegaMobSpawnMinTime;
extern ConVar ZombieMegaMobSpawnMaxTime;

ConVar SurvivorSpeed( "survivor_speed", "210", FCVAR_CHEAT );

// Normal Zombie
ConVar ZombieHealth( "z_health", "50", FCVAR_CHEAT, "Zombie max health" );
extern ConVar ZombieSpeed;
ConVar DirectorPrivate_DirectorZombieDiscardRange( "z_discard_range", "2500", FCVAR_CHEAT, "Discard Zombies farther away than this" );
ConVar z_attack_incapacitated_damage( "z_attack_incapacitated_damage", "10", FCVAR_CHEAT );
ConVar z_attack_pz_it_damage( "z_attack_pz_it_damage", "20", FCVAR_CHEAT, "Damage done by infected on IT PZs" );
ConVar ZombieChance( "z_chance", "60", FCVAR_CHEAT );
ConVar ZombieFinaleChance( "z_finale_chance", "100", FCVAR_CHEAT );
ConVar ZombieShotgunBonusDamageRange( "z_shotgun_bonus_damage_range", "100", FCVAR_CHEAT, "A shotgun pellet hitting a common infected within this distance will get the z_shotgun_bonus_damage_multiplier bonus.");
ConVar ZombieShotgunBonusDamageMultiplier( "z_shotgun_bonus_damage_multiplier", "5", FCVAR_CHEAT, "The multiplier to damage from a shotgun pellet within z_shotgun_bonus_damage_range range.");

ConVar ZombieVisionRange( "z_vision_range", "500", FCVAR_CHEAT, "How far a Zombie can see." );
ConVar ZombieVisionRangeObscured( "z_vision_range_obscured", "500", FCVAR_CHEAT, "How far a Zombie can see in OBSCURED areas." );
ConVar ZombieVisionRangeObscuredAlert( "z_vision_range_obscured_alert", "750", FCVAR_CHEAT, "How far a Zombie can see in OBSCURED areas when alert." );
ConVar ZombieVisionRangeAlert( "z_vision_range_alert", "1500", FCVAR_CHEAT, "How far a Zombie can see when alert." );
ConVar ZombieVisionRangeDaylight( "z_vision_range_daylight", "2400", FCVAR_CHEAT, "How far a Zombie can see in daylight" );

// Tank
ConVar ZombieTankHealth( "z_tank_health", "4000", FCVAR_CHEAT, "Tank Zombie max health" );
ConVar ZombieTankThrowForce( "z_tank_throw_force", "800", FCVAR_CHEAT );
ConVar ZombieTankAttackInterval( "z_tank_attack_interval", "1.5", FCVAR_CHEAT );
ConVar VersusTankDamage( "vs_tank_damage", "24", FCVAR_CHEAT, "Amount of damage done by a vs tank's melee attack" );

// Boomer
extern ConVar ZombieExplodingSpeed;
ConVar ZombieExplodingHealth( "z_exploding_health", "50", FCVAR_CHEAT, "Exploding Zombie max health" );
ConVar z_boomer_limit( "z_boomer_limit", "1", FCVAR_CHEAT );

// Smoker
extern ConVar ZombieGasSpeed;
ConVar z_smoker_limit( "z_smoker_limit", "1", FCVAR_CHEAT );
ConVar ZombieGasHealth( "z_gas_health", "250", FCVAR_CHEAT, "Gas Zombie max health" );

// Witch
extern ConVar ZombieWitchSpeed;
ConVar ZombieWitchHealth( "z_witch_health", "1000", FCVAR_CHEAT, "Witch max health" );
ConVar ZombieWitchDamage( "z_witch_damage", "100", FCVAR_CHEAT );
ConVar ZombieWitchMinThreatTime( "z_witch_min_threat_time", "5", FCVAR_CHEAT );
ConVar ZombieWitchMaxThreatTime( "z_witch_max_threat_time", "7", FCVAR_CHEAT );
ConVar ZombieWitchBerserkRange( "z_witch_berserk_range", "200", FCVAR_CHEAT );

// Hunter
ConVar z_hunter_limit( "z_hunter_limit", "1", FCVAR_CHEAT );
ConVar ZombieHunterHealth( "z_hunter_health", "250", FCVAR_CHEAT, "Zombie max health" );
extern ConVar ZombieHunterSpeed;

// Spitter
ConVar z_spitter_limit( "z_spitter_limit", "1", FCVAR_CHEAT );
ConVar z_spitter_health( "z_spitter_health", "100", FCVAR_CHEAT, "Spitter zombie max health" );

// Jockey
ConVar z_jockey_limit( "z_jockey_limit", "1", FCVAR_CHEAT );
ConVar z_jockey_health( "z_jockey_health", "325", FCVAR_CHEAT, "Zombie max health" );

// Charger
ConVar z_charger_limit("z_charger_limit", "1", FCVAR_CHEAT );
ConVar z_charger_health( "z_charger_health", "600", FCVAR_CHEAT, "Charger max health" );

ConVar ZombieDoorPoundDamage( "z_door_pound_damage", "60", FCVAR_REPLICATED );
ConVar ZombieCloseTargetNoticeDistance("z_close_target_notice_distance", "60", FCVAR_CHEAT, "How far an attacking zombie will look for a nearby target on their way to their chosen victim.");

ConVar DirectorShortFinale( "director_short_finale", "0", FCVAR_CHEAT, "Short finale for testing escape vehicles" );

ConVar DirectorMinStartPlayers( "director_min_start_players", "1", 0, "Freezes players until this # of players have joined, then starts mission" );

ConVar DirectorForceBackground( "director_force_background", "0", FCVAR_CHEAT, "Forces background map population logic for testing" );

extern ConVar scavenge_round_restart_delay;
extern ConVar scavenge_round_restart_delay_tied;
extern ConVar scavenge_match_finished_delay;

extern ConVar versus_round_restarttimer;
extern ConVar versus_round_restarttimer_finale;
extern ConVar versus_winning_team_goes_last;
extern ConVar versus_level_restart_delay;

#undef L4D2_USE_AMBIENT_MOBS
#ifdef L4D2_USE_AMBIENT_MOBS// Shipping without ambient mobs (sjb)
ConVar z_ambient_mob_min_time( "z_ambient_mob_min_time", "75", FCVAR_CHEAT );
ConVar z_ambient_mob_max_time( "z_ambient_mob_max_time", "120", FCVAR_CHEAT );
ConVar z_ambient_mob_chance("z_ambient_mob_chance", "50", FCVAR_CHEAT, "Chance (out of 100) that an ambient mob will spawn when the timer is up" );
ConVar z_ambient_mob_min_size( "z_ambient_mob_min_size", "3", FCVAR_CHEAT );
ConVar z_ambient_mob_max_size( "z_ambient_mob_max_size", "9", FCVAR_CHEAT );
#endif// L4D2_USE_AMBIENT_MOBS

ConVar sv_permawipe( "sv_permawipe", "0", FCVAR_CHEAT, "If set, the campaign will restart fully if the Survivors die." );

// Defined in playerchangelevel.cpp
void RemoveTransitioningPlayerRecord( int userID );

CON_COMMAND_F( director_stop, "Shuts off all wanderers, mobs, specials, and bosses", FCVAR_CHEAT )
{
	// Listenserver host or rcon access only!
	if ( UTIL_IsCommandIssuedByServerAdmin() )
	{
		DirectorNoBosses.SetValue( 1 );
		DirectorNoSpecials.SetValue( 1 );
		DirectorNoMobs.SetValue( 1 );
		DirectorPrivate_ZombieCommonLimit.SetValue( 0 );
		DirectorPrivate_ZombieMegaMobSize.SetValue( 1 );
		DirectorReadyDuration.SetValue( 0 );
	}
}

CON_COMMAND_F( director_start, "Restores spawning of all wanderers, mobs, specials, and bosses", FCVAR_CHEAT )
{
	// Listenserver host or rcon access only!
	if ( UTIL_IsCommandIssuedByServerAdmin() )
	{
		DirectorNoBosses.Revert();
		DirectorNoSpecials.Revert();
		DirectorNoMobs.Revert();
		DirectorPrivate_ZombieCommonLimit.Revert();
		DirectorPrivate_ZombieMegaMobSize.Revert();
		DirectorNoDeathCheck.Revert();
	}
}


CON_COMMAND( director_print_player_counts, "Prints out counts of connected players and transitioning players (for debugging)" )
{
	CFmtStr str;
	CBasePlayer *player = UTIL_GetCommandClient();
	int transitioning, transitioned;
	TransitionedPlayerCount( &transitioning, &transitioned, TEAM_SURVIVOR );
	if ( player )
	{
		ClientPrint( player, HUD_PRINTTALK, str.sprintf( "%d transitioning survivors\n", (transitioning - transitioned) ) );
		ClientPrint( player, HUD_PRINTTALK, str.sprintf( "%d connected survivors\n", UTIL_HumansOnTeam( TEAM_SURVIVOR ) ) );
	}
	else
	{
		Msg( "%d transitioning survivors\n", (transitioning - transitioned) );
		Msg( "%d connected survivors\n", UTIL_HumansOnTeam( TEAM_SURVIVOR ) );
	}

	TransitionedPlayerCount( &transitioning, &transitioned, TEAM_ZOMBIE );
	if ( player )
	{
		ClientPrint( player, HUD_PRINTTALK, str.sprintf( "%d transitioning infected\n", (transitioning - transitioned) ) );
		ClientPrint( player, HUD_PRINTTALK, str.sprintf( "%d connected infected\n", UTIL_HumansOnTeam( TEAM_ZOMBIE ) ) );
	}
	else
	{
		Msg( "%d transitioning infected\n", (transitioning - transitioned) );
		Msg( "%d connected infected\n", UTIL_HumansOnTeam( TEAM_ZOMBIE ) );
	}
}

CON_COMMAND_F( multiplayerendgame, "Take all of the connected clients and take them to the end game state.", FCVAR_CHEAT )
{
	g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
		"OnEngineEndGame", "reason", "multiplayerendgame cheat" ) );
}

CON_COMMAND_F( director_begin_script, "Begin a director script", FCVAR_CHEAT )
{
	if ( args.ArgC() < 2 )
		return;
	TheDirector->BeginLocalScript( args[1] );
}

CON_COMMAND_F( director_end_script, "End a director script", FCVAR_CHEAT )
{
	TheDirector->EndLocalScript();
}

CON_COMMAND_F( director_report_scavenge_items, "Dump to the log all the scavengable items", FCVAR_CHEAT )
{
	TheDirector->GetItemManager()->ReportAllItems();
}

CON_COMMAND_F( director_force_scripted_panic_event, "Force the specified scripted panic event to happen", FCVAR_CHEAT )
{
	if ( args.ArgC() < 2 )
		return;

	TheDirector->BeginLocalScript( args[1] );
	TheDirector->OnMapInvokedPanicEvent( UTIL_GetCommandClient(), PANIC_EVENT_SCRIPTED );
}

#define DEMO_EXIT_WAIT_TIME 4

extern ConVar ZombieMobSpawnFinaleSize;

extern ConVar sv_maxspeed;

ConVar DirectorAITanks( "director_ai_tanks", "0", FCVAR_CHEAT );


bool CommonInfectedCollector::operator() ( INextBot *bot )
{
	CBaseCombatCharacter *pBCC = bot->GetEntity();
	Infected *infected = ( pBCC ) ? pBCC->MyInfectedPointer() : NULL;
	if ( infected && infected->IsA( ZOMBIE_NORMAL ) && !infected->IsMarkedForDeletion() )
	{
		if ( m_type == CICT_ALL_COMMON_INFECTED ||
			(m_type == CICT_ONLY_ATTACKERS && infected->GetBodyInterface()->IsArousal( IBody::INTENSE )) ||
			(m_type == CICT_ONLY_WANDERERS && !infected->GetBodyInterface()->IsArousal( IBody::INTENSE )))
		{
			m_commonInfectedVector.AddToTail( infected );
		}
	}
	return true;
}

//---------------------------------------------------------
//---------------------------------------------------------
void CDirectorJournal::ExecuteJournalCategory( const char *pszCategoryName )
{
	Msg("Executing Journal Category: %s\n", pszCategoryName );

	for( int i = 0 ; i < m_JournalTasks.Count() ; i++ )
	{
		if( !V_stricmp( m_JournalTasks[ i ].m_strCategoryName, pszCategoryName ) )
		{
			// Execute this task.
			variant_t emptyVariant;
			CBaseEntity *pSeek = NULL;

			do 
			{
				pSeek = gEntList.FindEntityByName( pSeek, m_JournalTasks[ i ].m_strEntityName );
				if( pSeek != NULL )
				{
					pSeek->AcceptInput( m_JournalTasks[ i ].m_strInputToFire, NULL, NULL, emptyVariant, 0 );
				}
			} while ( pSeek != NULL );

			//g_EventQueue.AddEvent( m_JournalTasks[ i ].m_strEntityName, m_JournalTasks[ i ].m_strInputToFire, emptyVariant, 1.0, NULL, NULL );

			// Remove it from the journal.
			m_JournalTasks.Remove( i );

			// Back up.
			if( i > 0 )
			{
				i--;
			}
		}
	}
}


class PlayerZombieClassSorter
{
	// This functor takes a class of zombie in constructor, and finds the best player for that class
	// based on who hasn't been it the longest.  Also returns the number of people eligible, so 
	// if the first guy says no, you can know how many people to ask.
public:
	PlayerZombieClassSorter( ZombieClassType type )
	{
		m_type = type;
		m_bestPlayer = NULL;
		m_bestScore = 0;
		m_potentialOffers = 0;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player == NULL )
			return true;
		if ( player->GetTeamNumber() != TEAM_ZOMBIE )
			return true;
		if ( player->IsBot() )
			return true;
		if ( player->IsA( m_type ) && player->IsAlive() )
			return true;// If our last life was as a hulk, we'll still qualify in IsA

		if ( DirectorAITanks.GetBool() )
			return true;

		float thisScore = player->GetTimeSinceWasClass( m_type );
		UTIL_LogPrintf( "Offer for %s: %s had score of %.1f.\n",
			ZombieClassName( m_type ),
			TheLog()->FormatPlayer( player ),
			thisScore );

		if ( m_bestPlayer == NULL  ||  thisScore > m_bestScore )
		{
			m_bestPlayer = player;
			m_bestScore = thisScore;
		}

		m_potentialOffers++;

		return true;
	}

	ZombieClassType m_type;
	CTerrorPlayer *m_bestPlayer;
	float m_bestScore;
	int m_potentialOffers;
};

//--------------------------------------------------------------------------------------------------------
bool AttackClosestSurvivor::operator() ( INextBot *bot )
{
	if ( bot->GetEntity()->GetTeamNumber() == TEAM_ZOMBIE && bot->GetEntity()->IsAlive() )
	{
		CTerrorPlayer *victim = NULL;

		if ( IsInCommentaryMode() )
		{
			//In commentary mode, try to only attack the bots if possible

			//Variant of TheDirector->GetTacticalServices()->GetClosestSurvivor() that ignores human players
			ClosestSurvivorScan closest( bot->GetEntity()->WorldSpaceCenter(), bot->GetEntity(), true, true );
			ForEachSurvivorBot( closest );
			victim = ToTerrorPlayer( closest.GetPlayer() );	
		}

		if ( victim == NULL )
		{
			victim = TheDirector->GetTacticalServices()->GetClosestSurvivor( bot->GetEntity() );
		}			

		if ( victim )
		{
			bot->OnCommandAttack( victim );
			++m_count;
		}
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
BEGIN_SCRIPTDESC_ROOT( CDirector, "The director" )
DEFINE_SCRIPTFUNC( ResetMobTimer, "Trigger a mob as soon as possible when in BUILD_UP" )
DEFINE_SCRIPTFUNC( ResetSpecialTimers, "Reset all special timers (by type and by slot) so that hopefully mobs will spawn asap" )
DEFINE_SCRIPTFUNC( PlayMegaMobWarningSounds, "Plays a horde scream sound and asks survivors to speak 'incoming horde' lines" )
DEFINE_SCRIPTFUNC( GetAveragedSurvivorSpan, "Get the distance between the lead and trailing survivors, smoothed over time" )
DEFINE_SCRIPTFUNC( GetAveragedSurvivorSpeed, "Get the rate at which the lead survivor is moving along the flow, smoothed over time" )
DEFINE_SCRIPTFUNC( GetFurthestSurvivorFlow, "Get the maximum distance along the flow that the survivors have reached" )
DEFINE_SCRIPTFUNC( HasAnySurvivorLeftSafeArea, "True when one or more survivors have left the starting safe area" )
DEFINE_SCRIPTFUNC( GetGameMode, "Get the current game mode" )
DEFINE_SCRIPTFUNC( GetGameModeBase, "Get the current base game mode" )
DEFINE_SCRIPTFUNC( GetMapName, "" )
DEFINE_SCRIPTFUNC( GetSurvivorSet, "1=L4D1 Survivors, 2=L4D2 Survivors" )
DEFINE_SCRIPTFUNC( IsL4D1Campaign, "Return true is the current campaign is originally from L4D1" )
DEFINE_SCRIPTFUNC( IsSinglePlayerGame, "Return true if game is in single player" )
DEFINE_SCRIPTFUNC( IsPlayingOnConsole, "Return true if game is running on a console (such as Xbox 360)" )
DEFINE_SCRIPTFUNC( L4D1SurvivorGiveItem, "Let the L4D1 survivors know that now is a good time to give the players an item" );
DEFINE_SCRIPTFUNC( IsAnySurvivorInCombat, "Returns true if any survivor recently dealt or took damage" );
DEFINE_SCRIPTFUNC( IsTankInPlay, "Returns true if any tanks are aggro on survivors" );
DEFINE_SCRIPTFUNC( GetHoldoutCooldownEndTime, "Get the end time of the cooldown timer" );
DEFINE_SCRIPTFUNC( SetHoldoutCooldownEndTime, "Set the end time of the cooldown timer" );
DEFINE_SCRIPTFUNC( ForceNextStage, "Push the ScriptedMode to next stage - i.e. request GNSS be called")
DEFINE_SCRIPTFUNC( ClearCachedBotQueries, "Mark all cached bot query results as invalid" )
DEFINE_SCRIPTFUNC_NAMED( ScriptGetPendingMobCount, "GetPendingMobCount", "Returns tnumber of infected waiting to spawn" );
DEFINE_SCRIPTFUNC_NAMED( ScriptGetCommonInfectedCount, "GetCommonInfectedCount", "Returns number fo infected currently spawned" );
DEFINE_SCRIPTFUNC_NAMED( ScriptUserDefinedEvent1, "UserDefinedEvent1", "generic user defined event fired from a squirrel script" );
DEFINE_SCRIPTFUNC_NAMED( ScriptUserDefinedEvent2, "UserDefinedEvent2", "generic user defined event fired from a squirrel script" );
DEFINE_SCRIPTFUNC_NAMED( ScriptUserDefinedEvent3, "UserDefinedEvent3", "generic user defined event fired from a squirrel script" );
DEFINE_SCRIPTFUNC_NAMED( ScriptUserDefinedEvent4, "UserDefinedEvent4", "generic user defined event fired from a squirrel script" );
DEFINE_SCRIPTFUNC( WarpAllSurvivorsToCheckpoint, "Warp the survivors to the next checkpoint" );
DEFINE_SCRIPTFUNC( WarpAllSurvivorsToBattlefield, "Warp the survivors to the crescendo event" );
DEFINE_SCRIPTFUNC( WarpAllSurvivorsToFinale, "Warp the survivors to the finale area" );
DEFINE_SCRIPTFUNC( AreAllSurvivorsInFinaleArea, "True when all survivors are within the finale area" );
DEFINE_SCRIPTFUNC( AreTeamsFlipped, "True when teams are flipped in Versus modes" );
DEFINE_SCRIPTFUNC( GetMapNumber, "Return the current map number" );
DEFINE_SCRIPTFUNC( IsAnySurvivorBypassingTank, "True when one or more survivors are bypassing the Tank" );
DEFINE_SCRIPTFUNC( IsAnySurvivorInExitCheckpoint, "True when one or more survivors are in the exit checkpoint" );
DEFINE_SCRIPTFUNC( IsAnySurvivorInStartArea, "True when one or more survivors are in the starting safe area" );
DEFINE_SCRIPTFUNC( IsFinale, "True when the finale has started" );
DEFINE_SCRIPTFUNC( IsFinaleEscapeInProgress, "True when the finale escape is in progress" );
DEFINE_SCRIPTFUNC( IsFinaleVehicleReady, "True when the finale vehicle is ready" );
DEFINE_SCRIPTFUNC( IsFirstMapInScenario, "True if the first map in a scenario" );
DEFINE_SCRIPTFUNC( IsPlayingIntro, "True if the intro is currently playing" );
DEFINE_SCRIPTFUNC( IsSessionStartMap, "True if the map is the start of the session" );
DEFINE_SCRIPTFUNC( GetTotalElapsedMissionTime, "Returns the total elapsed mission time" );
DEFINE_SCRIPTFUNC( IsFinaleWon, "Returns true if the finale has been won" );
DEFINE_SCRIPTFUNC( GetMissionWipes, "Returns the current number of mission wipes" );
DEFINE_SCRIPTFUNC_NAMED( ScriptAreAllSurvivorsInBattlefield, "AreAllSurvivorsInBattlefield", "Returns true if all Survivors are in the battlefield" );
DEFINE_SCRIPTFUNC_NAMED( ScriptGetClosestCharacterWhoIsIT, "GetClosestCharacterWhoIsIT", "Returns the closest character who is IT" );
DEFINE_SCRIPTFUNC_NAMED( ScriptGetClosestSurvivorOrigin, "GetClosestSurvivor", "Returns the closest Survivor to the passed origin" );
DEFINE_SCRIPTFUNC_NAMED( ScriptGetHighestFlowSurvivor, "GetHighestFlowSurvivor", "Returns the Survivor with the highest flow" );
DEFINE_SCRIPTFUNC_NAMED( ScriptGetLowestFlowSurvivor, "GetLowestFlowSurvivor", "Returns the Survivor with the lowest flow" );
DEFINE_SCRIPTFUNC_NAMED( ScriptGetRandomSurvivor, "GetRandomSurvivor", "Returns a random Survivor" );
DEFINE_SCRIPTFUNC( IsLocationFoggedToSurvivors, "Returns true if the passed location is fogged to Survivors" );
DEFINE_SCRIPTFUNC_NAMED( ScriptGetTimeSinceSpecialZombieKilled, "GetTimeSinceSpecialZombieKilled", "Returns the time since the passed zombie type was killed" );
DEFINE_SCRIPTFUNC_NAMED( ScriptRegisterForbiddenTarget, "RegisterForbiddenTarget", "Registers a target entity as forbidden" );
DEFINE_SCRIPTFUNC_NAMED( ScriptUnregisterForbiddenTarget, "UnregisterForbiddenTarget", "Unregisters a target entity as forbidden" );
DEFINE_SCRIPTFUNC_NAMED( ScriptGetClosestActivePipeBomb, "GetClosestActivePipeBomb", "Returns the closest active pipe bomb from this origin" );
END_SCRIPTDESC();

//--------------------------------------------------------------------------------------------------------
bool CDirector::m_isScenarioRestart = false;
bool CDirector::m_isTransitioning = false;


//--------------------------------------------------------------------------------------------------------
// Core pace tuning variable accessors
//--------------------------------------------------------------------------------------------------------


float CDirector::GetSpecialRespawnInterval()
{
	float respawnInterval = DirectorPrivate_DirectorSpecialRespawnInterval.GetFloat();

	if ( GetChallengeMode()->GetSpecialRespawnInterval( &respawnInterval ) )
	{
		return respawnInterval;
	}

	if ( GetSurvivalMode()->GetSpecialRespawnInterval( &respawnInterval ) )
	{
		return respawnInterval;
	}

	if ( GetVersusMode()->GetSpecialRespawnInterval( &respawnInterval ) )
	{
		return respawnInterval;
	}

	if ( GetScriptedEventManager()->GetSpecialRespawnInterval( &respawnInterval ) )
	{
		return respawnInterval;
	}

	return GetScriptValue( "SpecialRespawnInterval", respawnInterval );
}

float CDirector::GetSpecialSlotCountdownTime()
{
	float respawnInterval = GetSpecialRespawnInterval();

	if ( GetChallengeMode()->GetSpecialSlotCountdownTime( &respawnInterval ) )
	{
		return respawnInterval;
	}

	return GetScriptValue( "GetSpecialSlotCountdownTime", respawnInterval );
}

float CDirector::GetSpecialInhibitSpawnTimeRemaining( int specialType ) const
{
	if ( specialType >= FIRST_SPECIAL_ZOMBIE && specialType <= LAST_SPECIAL_ZOMBIE )
	{
		return m_inhibitSpawnTimer[ specialType ].GetRemainingTime();
	}
	return 0.f;
}

float CDirector::GetSpecialSlotTimeRemaining( int slot ) const
{
	if ( m_specialSlots.IsValidIndex( slot ) )
	{
		return m_specialSlots[ slot ].GetRemainingTime();
	}
	return 0.f;
}

bool CDirector::AreBossesProhibited() const
{
	bool gameModeResult;
	if ( GetChallengeMode()->AreBossesProhibited( &gameModeResult ) )
	{
		return gameModeResult;
	}

	if ( GetScavengeMode()->AreBossesProhibited( &gameModeResult ) )
	{
		return gameModeResult;
	}

	if ( GetVersusMode()->AreBossesProhibited( &gameModeResult ) )
	{
		return gameModeResult;
	}

	return GetScriptValue( "ProhibitBosses", DirectorNoBosses.GetBool() ) ? true : false;
}

bool CDirector::NoSurvivorBots( void ) const
{
	bool gameModeResult;
	if ( GetChallengeMode()->NoSurvivorBots( &gameModeResult ) )
	{
		return gameModeResult;
	}

	return DirectorNoSurvivorBots.GetBool();
}

float CDirector::GetIntensityRelaxAllowWanderersThreshold()
{
	// only allow wanderers if the team has cooled down a bit
	float threshold = DirectorPrivate_DirectorIntensityRelaxAllowWanderersThreshold.GetFloat();

	if ( GetDifficulty() == DIFFICULTY_IMPOSSIBLE )
	{
		threshold = DirectorPrivate_DirectorIntensityRelaxAllowWanderersThresholdExpert.GetFloat();
	}
	else if ( GetDifficulty() == DIFFICULTY_HARD )
	{
		threshold = DirectorPrivate_DirectorIntensityRelaxAllowWanderersThresholdHard.GetFloat();
	}

	if ( IsTimeOfDayBetween( TIME_MORNING, TIME_DUSK ) )
	{
		// Triple the tolerance for wanderers in daytime.(sjb)
		threshold *= 3.0;
	}

	return GetScriptValue( "IntensityRelaxAllowWanderersThreshold", threshold );
}

float CDirector::GetHoldoutCooldownEndTime( void )
{
	return GetScriptedEventManager()->GetHoldoutCooldownEndTime();
}

void CDirector::SetHoldoutCooldownEndTime( float fTime )
{
	GetScriptedEventManager()->SetHoldoutCooldownEndTime( fTime );
}

void CDirector::ForceNextStage()
{
	GetChallengeMode()->ForceNextStage();   // do we need to bulletproof this?
}

void CDirector::ClearCachedBotQueries( void )
{
	GetChallengeMode()->ClearCachedBotQueries();
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::IsTransitioningToNextMap( void ) const
{
	return m_isTransitioning && !m_isScenarioRestart;
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::IsTransitionScenarioRestart( void ) const
{
	return m_isScenarioRestart;
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::IsTransitioned( void ) const
{
	return m_wasTransitioned || m_isTransitioning;
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::IsInTransition( void ) const
{
	return m_isTransitioning || m_isTransitionPause;
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::IsCheckpointStart() const
{
	return ( m_isTransitionPause && !m_isScenarioRestart );
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::IsMissionStartMap( void ) const
{
	return m_mapNumber == 0;
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::IsSessionStartMap( void ) const
{
	return m_mapNumber == m_nSessionStartMapNumber;
}

//--------------------------------------------------------------------------------------------------------
// Return true if we are using the background map population logic
bool CDirector::IsBackgroundMap( void ) const
{
	return gpGlobals->eLoadType == MapLoad_Background || DirectorForceBackground.GetBool();
}


//--------------------------------------------------------------------------------------------------------
// Return true if we are currently playing the mission intro
bool CDirector::IsPlayingIntro( void ) const
{
	return m_bIsPlayingIntro;
}


//--------------------------------------------------------------------------------------------------------
void CDirector::OnBeginTransition( bool continuing )
{
	m_isTransitioning = true;
	m_isScenarioRestart = !continuing;
	m_previousScenarioElapsedTime += m_scenarioElapsedTime.GetElapsedTime();
	m_scenarioElapsedTime.Start();

	// Get the number of human players we should be expecting after the transition (always need at least one)
	PlayerCollector players( TEAM_ANY, PlayerCollector::ALIVE | PlayerCollector::DEAD | PlayerCollector::GHOST, NUM_ZOMBIE_CLASSES, PlayerCollector::HUMAN );
	ForEachPlayer( players );
	DirectorMinStartPlayers.SetValue( MAX( players.m_playerVector.Count(), 1 ) );

	if ( continuing )
	{
		if ( IsFirstMapInScenario() )
		{
			// start the boss timer for the second map
			m_tankTimer.Start( RandomFloat( 0.25f * DirectorTankMinInterval.GetFloat(), DirectorTankMaxInterval.GetFloat() ) );
		}

		// Save off timers etc to restore when the survivors leave the checkpoint
		m_savedMobSpawnTime = m_mobSpawnTimer.GetRemainingTime();
		m_savedTankTime = m_tankTimer.GetRemainingTime();
		m_savedTankUserID = 0;
		if ( m_acceptedOffers.Count() && m_acceptedOffers[0] != NULL && m_acceptedOffers[0]->GetTeamNumber() == TEAM_ZOMBIE )
		{
			m_savedTankUserID = m_acceptedOffers[0]->GetUserID();
		}
	}

	GetMusicBanks()->OnBeginTransition( continuing );
}

//--------------------------------------------------------------------------------------------------------
CDirector::CDirector( void ) :
m_mapPlayerAvatars( DefLessFunc( XUID ) )
{
	m_pTacticalServices = new CDirectorTacticalServices;
	m_pItemManager = new CDirectorItemManager;
	m_pMusicBanks = new CDirectorMusicBanks;
	m_pSessionManager = new CDirectorSessionManager;
	m_pScriptedEventManager = new CDirectorScriptedEventManager;
	m_pVersusMode = new CDirectorVersusMode;
	m_pSurvivalMode = new CDirectorSurvivalMode;
	m_pScavengeMode = new CDirectorScavengeMode;
	m_pChallengeMode = new CDirectorChallengeMode;

	m_bHumanSurvivorsHadConnected = false;
	m_bHumansHadConnected = false;
	m_isUpdatingTeams = false;
	m_populationData = NULL;
	m_wasTransitioned = false;
	m_isTransitionPause = false;
	m_isMapRestart = false;
	m_anyPlayersTransitioned = false;
	m_originalMapName[0] = 0;
	m_previousScenarioElapsedTime = 0.0f;
	m_savedMobSpawnTime = 0.0f;
	m_savedTankTime = 0.0f;
	m_savedTankUserID = 0;
	m_missionRunID = 0;
	m_missionWipes = 0;
	m_missionRunIDInPlay = -1;
	m_showedCredits = false;
	m_mapNumber = 0;
	m_nSessionStartMapNumber = 0;
	m_bIsPlayingIntro = false;
	m_bPlayingOuttroStats = false;
	m_bChangelevelOnRoundRestart = false;
	m_rematchVoteInProgress = false;
	m_bForceTankSpawn = false;
	m_witchCount = 0;
	m_bScriptRequestingL4D1SurvivorItemGive = false;
	m_iIntroActor = ( RandomInt( 0, 1 ) == 1 ) ? SURVIVOR_TEENGIRL : SURVIVOR_BIKER;
	m_bSetIntroActor = false;
	m_hLotteryTank = NULL;
	m_flScriptUpdateRate = 1.0f;

	m_bInSecondHalfOfRound = false;

	memset( &m_hScriptUpdateFuncs, 0, sizeof(m_hScriptUpdateFuncs) );

	if ( engine->IsCreatingReslist() || engine->IsDedicatedServerForXbox() || CommandLine()->CheckParm( "-bugbait" ) )
	{
		// no PC lobby for Xbox or during reslist creation
		DirectorMinStartPlayers.SetValue( 0 );
	}

	m_iCampaignRandomNum = RandomInt( 0, 100 );
}

void CDirector::Init()
{
	ClearTeamScores( true );
	Reset();
	ShuffleThreatRoster();

	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "player_connect_full" );
	ListenForGameEvent( "round_start_post_nav" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_disconnect" );
	ListenForGameEvent( "player_first_spawn" );
}

//--------------------------------------------------------------------------------------------------------
CDirector::~CDirector()
{
	m_populationData->deleteThis();

	delete m_pTacticalServices;
	delete m_pItemManager;
	delete m_pMusicBanks;
	delete m_pSessionManager;
	delete m_pScriptedEventManager;
	delete m_pVersusMode;
	delete m_pSurvivalMode;
	delete m_pScavengeMode;
}


//--------------------------------------------------------------------------------------------------------
const char *CDirector::GetGameMode()
{
	extern ConVar mp_gamemode;
	char const *szGameMode = mp_gamemode.GetString();
	if ( char const *szNoTeamGameMode = StringAfterPrefix( szGameMode, "team" ) )
		szGameMode = szNoTeamGameMode;
	return szGameMode;
}

//--------------------------------------------------------------------------------------------------------
const char *CDirector::GetMapName()
{
	return STRING( gpGlobals->mapname );
}

//--------------------------------------------------------------------------------------------------------
const char *CDirector::GetGameModeBase()
{
	extern ConVar mp_gamemode;
	const char *pMode = mp_gamemode.GetString();
	KeyValues *gameMode = g_pMatchExtL4D->GetGameModeInfo( pMode );
	if ( gameMode )
	{
		pMode = gameMode->GetString( "base" );
	}
	return pMode;
}

//--------------------------------------------------------------------------------------------------------
int CDirector::GetSurvivorSet()
{
	return CTerrorGameRules::GetSurvivorSet();
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::IsL4D1Campaign()
{
	return CTerrorGameRules::IsL4D1Campaign();
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::IsSinglePlayerGame()
{
	if ( IMatchSession *pIMatchSession = g_pMatchFramework->GetMatchSession() )
	{
		if ( KeyValues *pSettings = pIMatchSession->GetSessionSettings() )
		{
			char const *szNetwork = pSettings->GetString( "System/network", "" );
			if ( szNetwork && !Q_stricmp( szNetwork, "offline" ) )
				return true;
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::IsPlayingOnConsole()
{
	return IsConsole();
}

//--------------------------------------------------------------------------------------------------------
int CDirector::ScriptGetPendingMobCount() const
{
	return TheZombieManager->GetPendingMobCount();
}

//--------------------------------------------------------------------------------------------------------
int CDirector::ScriptGetCommonInfectedCount() const
{
	return GetTacticalServices()->GetCommonInfectedCount();
}

//--------------------------------------------------------------------------------------------------------
void CDirector::ScriptUserDefinedEvent1() const
{
	CInfoDirector *info_director = dynamic_cast<CInfoDirector*>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
	if ( info_director )
	{
		info_director->OnUserDefinedScriptEvent(0);
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirector::ScriptUserDefinedEvent2() const
{
	CInfoDirector *info_director = dynamic_cast<CInfoDirector*>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
	if ( info_director )
	{
		info_director->OnUserDefinedScriptEvent(1);
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirector::ScriptUserDefinedEvent3() const
{
	CInfoDirector *info_director = dynamic_cast<CInfoDirector*>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
	if ( info_director )
	{
		info_director->OnUserDefinedScriptEvent(2);
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirector::ScriptUserDefinedEvent4() const
{
	CInfoDirector *info_director = dynamic_cast<CInfoDirector*>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
	if ( info_director )
	{
		info_director->OnUserDefinedScriptEvent(3);
	}
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::ScriptAreAllSurvivorsInBattlefield() const
{
	return GetScriptedEventManager()->AreAllSurvivorsInBattlefield();
}

//--------------------------------------------------------------------------------------------------------
HSCRIPT CDirector::ScriptGetClosestCharacterWhoIsIT( HSCRIPT hActor ) const
{
	CBaseEntity *pActor = ToEnt( hActor );
	CBaseCombatCharacter *pCharacter = pActor ? pActor->MyCombatCharacterPointer() : NULL;
	return pCharacter ? ToHScript( GetTacticalServices()->GetClosestCharacterWhoIsIT( pCharacter ) ) : NULL;
}

//--------------------------------------------------------------------------------------------------------
HSCRIPT CDirector::ScriptGetClosestSurvivorOrigin( const Vector &pos, bool includeIncap, bool includeOnRescueVehicle ) const
{
	return ToHScript( GetTacticalServices()->GetClosestSurvivor( pos, includeIncap, includeOnRescueVehicle ) );
}

//--------------------------------------------------------------------------------------------------------
HSCRIPT CDirector::ScriptGetHighestFlowSurvivor() const
{
	return ToHScript( GetTacticalServices()->GetHighestFlowSurvivor() );
}

//--------------------------------------------------------------------------------------------------------
HSCRIPT CDirector::ScriptGetLowestFlowSurvivor() const
{
	return ToHScript( GetTacticalServices()->GetLowestFlowSurvivor() );
}

//--------------------------------------------------------------------------------------------------------
HSCRIPT CDirector::ScriptGetRandomSurvivor() const
{
	return ToHScript( GetTacticalServices()->GetRandomSurvivor() );
}

//--------------------------------------------------------------------------------------------------------
float CDirector::ScriptGetTimeSinceSpecialZombieKilled( int zombieClass ) const
{
	if ( zombieClass < 0 || zombieClass >= NUM_ZOMBIE_CLASSES )
		return 0.0f;
	return GetTimeSinceSpecialZombieKilled( (ZombieClassType)zombieClass );
}

//--------------------------------------------------------------------------------------------------------
void CDirector::ScriptRegisterForbiddenTarget( HSCRIPT hTarget )
{
	CBaseEntity *pTarget = ToEnt( hTarget );
	if ( pTarget )
	{
		RegisterForbiddenTarget( pTarget );
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirector::ScriptUnregisterForbiddenTarget( HSCRIPT hTarget )
{
	CBaseEntity *pTarget = ToEnt( hTarget );
	if ( pTarget )
	{
		UnregisterForbiddenTarget( pTarget );
	}
}

//--------------------------------------------------------------------------------------------------------
HSCRIPT CDirector::ScriptGetClosestActivePipeBomb( const Vector &pos ) const
{
	return ToHScript( GetClosestActivePipeBomb( pos ) );
}

//--------------------------------------------------------------------------------------------------------
// The warp_all_survivors_to_* commands (playerrespawn.cpp)
extern void WarpToCheckpoint( void );
extern void WarpToBattlefield( void );
extern void WarpToFinale( void );

void CDirector::WarpAllSurvivorsToCheckpoint() const
{
	WarpToCheckpoint();
}

void CDirector::WarpAllSurvivorsToBattlefield() const
{
	WarpToBattlefield();
}

void CDirector::WarpAllSurvivorsToFinale() const
{
	WarpToFinale();
}

//--------------------------------------------------------------------------------------------------------
void CDirector::SetScavengeItemsRemaining( int count )
{
	m_nScavengeItemsRemaining = count;
	TerrorGameRules()->SetScavengeItemsRemaining( count );
}

//--------------------------------------------------------------------------------------------------------
static const char *GetL4D1MusicPostFix( int iCampaign )
{
	switch ( iCampaign )
	{
	case 9:	return "Garage";
	case 10: return "SmallTown";
	case 11: return "Airport";
	case 12: return "Farm";
	}
	return "NoMercy";
}
//--------------------------------------------------------------------------------------------------------

void CDirector::Reset( void )
{
	GetChallengeMode()->ResetNonVirtual();
	GetItemManager()->Reset();
	GetSessionManager()->Reset();
	GetScavengeMode()->ResetNonVirtual();
	GetScriptedEventManager()->ResetNonVirtual();
	GetVersusMode()->ResetNonVirtual();
	GetSurvivalMode()->ResetNonVirtual();

	int i;

	m_hasAnySurvivorLeftSafeArea = false;
	m_haveAllSurvivorsLeftSafeArea = false;
	m_isScenarioActive = false;
	m_bHumanSurvivorsHadConnected = false;
	m_bHumansHadConnected = false;
	m_bIsPlayingIntro = false;
	m_bPlayingOuttroStats = false;
	m_bShowRoundEndScoreboard = false;
	m_rematchVoteInProgress = false;
	m_hLastPourActivator = NULL;

	m_tempoState = BUILD_UP;
	m_tempoTimer.Invalidate();
	m_escapeState = ESCAPE_NOT_STARTED;

	m_orphanTimer.Invalidate();
	m_scenarioCheckTimer.Invalidate();
	m_scenarioRestartTimer.Invalidate();
	m_scenarioExitTimer.Invalidate();

	ShuffleThreatRoster();

	m_nNumReservedWanderers = 0;

	m_survivorCountAtLastCheckpoint = 0;

	m_tankCount = 0;
	m_witchCount = 0;
	m_specialZombieCount = 0;
	m_humanZombieCount = 0;
	m_tankFrustrationEnabled = true;

	m_bAllowThreatTank = true;

	m_tankTimer.Invalidate();
	m_mobSpawnTimer.Invalidate();
	m_ambientMobSpawnTimer.Invalidate();

	m_ghostWaveTimer.Invalidate();
	UTIL_LogPrintf( "Preventing spawning\n" );

	// first mob should be large
	m_maxMobSize = GetMobMaxSize();
	m_maxMobGrowRate = 0.0f;

	m_acceptedOffers.RemoveAll();
	m_tankReservedUserID = 0;

	m_rescueTimer.Start( RescueInterval.GetFloat() );

	// reload population data
	if ( m_populationData )
	{
		m_populationData->deleteThis();
	}
	{
		MEM_ALLOC_CREDIT();
		m_populationData = new KeyValues( "Population" );
		m_populationData->LoadFromFile( filesystem, "scripts/population.txt", "GAME" );

		KeyValues *pkvMutationPopulation = new KeyValues( "MutationPopulation" );
		if ( pkvMutationPopulation->LoadFromFile( filesystem, CFmtStr( "scripts/population_%s.txt", GetGameMode() ), "GAME" ) )
		{
			for ( KeyValues *pKey = pkvMutationPopulation->GetFirstSubKey(); pKey != NULL; pKey = pKey->GetNextKey() )
			{
				KeyValues *pSearch = m_populationData->FindKey( pKey->GetName() );
				if ( pSearch )
				{
					m_populationData->RemoveSubKey( pSearch );
					pSearch->deleteThis();
				}
			}
			m_populationData->MergeFrom( pkvMutationPopulation, KeyValues::MERGE_KV_UPDATE );
		}
		pkvMutationPopulation->deleteThis();
	}

	m_iHordeEscapeCommonLimit = -1;

	m_iFlowTrackingIndex = 0;
	for ( i = 0; i < SURVIVOR_FLOW_TRACKING_GRANULARITY; i++ )
	{
		m_fMinSurvivorFlow[i] = 0.0f;
		m_fMaxSurvivorFlow[i] = 0.0f;
	}
	m_flowCalculateTimer.Invalidate();
	m_fAvgSurvivorSpan = 0.0f;
	m_fAvgSurvivorSpeed = 0.0f;
	m_fFurthestSurvivorFlowDistance = 0.0f;

	for( i=0; i<NUM_ZOMBIE_CLASSES; ++i )
	{
		m_timeSinceSpecialKilled[i].Invalidate();
	}

	for ( i = 0; i < m_specialSlots.Count(); i++ )
	{
		m_specialSlots[i].Invalidate();
	}

	TheWitches.RemoveAll();

	if ( !IsBackgroundMap() )
	{
		// delete any existing zombie bots
		NextBotDestroyer destroyer( TEAM_ZOMBIE );
		TheNextBots().ForEachBot( destroyer );
	}

	InitScripts();

	int iCampaignNum = 0;
	if ( CTerrorGameRules::IsL4D1Campaign( &iCampaignNum ) )
	{
		// Manually set world values for L4D1 maps, instead re-shipping them all
		CWorld *pWorld = GetWorldEntity();
		if ( pWorld )
		{
			int mapNumber = clamp( GetMapNumber(), 0, 1 );
			pWorld->SetStartMusicType( mapNumber );
			pWorld->SetMusicPostFix( GetL4D1MusicPostFix( iCampaignNum ) );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
class CDeactivateMovementConstraints
{
public:
	bool operator()( CBasePlayer *player )
	{
		player->DeactivateMovementConstraint();
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
void CDirector::OnTeamsReady( void )
{
	CShowViewportPanel hideZombieIntroPanel( TEAM_ZOMBIE, PANEL_ZOMBIE_INTRO, false );
	ForEachPlayer( hideZombieIntroPanel );

	CShowViewportPanel showPanel( TEAM_ANY, PANEL_READY_COUNTDOWN, false );
	ForEachTerrorPlayer( showPanel );		

	CDeactivateMovementConstraints move;
	ForEachPlayer( move );

	GetScavengeMode()->OnTeamsReadyNonVirtual();
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::AreTeamsFlipped( void ) const
{
	// This fixes the Versus-Survival bug where players could get put on the wrong team.
	if ( CTerrorGameRules::IsVersusMode() || !Q_stricmp( TheDirector->GetGameMode(), "mutation15" ) )
	{
		return GetVersusMode()->VersusModeAreTeamsFlipped();
	}
	else if ( CTerrorGameRules::IsScavengeMode() )
	{
		return GetScavengeMode()->ScavengeModeAreTeamsFlipped();
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
KeyValues *CDirector::GetPopulationData( void )
{
	return m_populationData;
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::IsInfectedModelAllowedInLowViolence( const char *modelName ) const
{
	if ( !modelName )
		return false;

	if ( FStrEq( modelName, "common_police_male01" ) )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
class FindMaxIntensity
{
public:
	FindMaxIntensity( void )
	{
		m_max = 0.0f;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if (player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR)
		{
			float i = player->GetIntensity()->GetCurrent();
			if (i > m_max)
			{
				m_max = i;
			}
		}

		return true;
	}

	float m_max;
};


//--------------------------------------------------------------------------------------------------------
/**
* Return the maximum intensity value of the Survivors
*/
float CDirector::GetMaximumIntensity( void ) const
{
	FindMaxIntensity maxIntensity;
	ForEachTerrorPlayer( maxIntensity );
	return maxIntensity.m_max;
}


//--------------------------------------------------------------------------------------------------------
/**
* Functor to delete out of bounds or otherwise unused Infected
*/
class DiscardOrphanScan
{
public:
	bool operator() ( CBaseCombatCharacter *actor )
	{
		Infected *infected = dynamic_cast< Infected * >( actor );
		if ( infected )
		{
			infected->TryToCull();
			return true;
		}

		if ( actor->IsPlayer() )
		{
			CTerrorPlayer *player = ToTerrorPlayer( actor );
			if ( player )
			{
				player->UpdateRangeCull();
			}
		}

		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
void CDirector::OnPlayerTransitioned( void )
{
	if ( m_anyPlayersTransitioned )
		return;

	m_anyPlayersTransitioned = true;

#if 0
	// OnMapLoaded is going to RestartRound() and that will always happen in conjunction with
	// transitioning so it's unneccesary to do another restart here.
	DevMsg( "Restarting round from Director after a transition\n" );
	VPROF_BUDGET( "Director::OnPlayerTransitioned", VPROF_BUDGETGROUP_NPCS );
	TerrorGameRules()->RestartRound();
#endif
}

//---------------------------------------------------------------------------------------------------------------------------
//
// Calculate the along-flow span of the survivors
//
class CalculateSurvivorSpan
{
public:
	CalculateSurvivorSpan()
	{
		m_fMinFlow = 0.0f;
		m_fMaxFlow = 0.0f;
	}

	bool operator() ( CBasePlayer *pPlayer )
	{
		if ( !pPlayer->IsAlive() || pPlayer->GetTeamNumber() != TEAM_SURVIVOR )
			return true;

		TerrorNavArea *area = (TerrorNavArea *)pPlayer->GetLastKnownArea();
		if ( !area )
			return true;

		if ( m_fMinFlow == 0.0f || area->GetFlowDistance() < m_fMinFlow )
			m_fMinFlow = area->GetFlowDistance();
		if ( m_fMaxFlow == 0.0f || area->GetFlowDistance() > m_fMaxFlow )
			m_fMaxFlow = area->GetFlowDistance();

		return true;
	}

	float GetSpan()			{ return m_fMaxFlow - m_fMinFlow; }
	float GetMinFlow()		{ return m_fMinFlow; }
	float GetMaxFlow()		{ return m_fMaxFlow; }

private:

	float m_fMinFlow;
	float m_fMaxFlow;
	float m_fSpan;
};

//---------------------------------------------------------------------------------------------------------------------------
/**
* Count the number of Survivors in the spawn area
*/
class SurvivorsInSafeArea
{
public:
	SurvivorsInSafeArea( void )
	{
		m_numInSafeArea = 0;
		m_numLeftSafeArea = 0;
	}

	bool operator() ( CBasePlayer *player )
	{
		if ( !player->IsAlive() || player->GetTeamNumber() != TEAM_SURVIVOR )
			return true;

		TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();
		if ( !area )
			return true;

		// All spawn areas are flagged with CHECKPOINT.
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			++m_numInSafeArea;
			m_safeSurvivors.AddToTail( ToTerrorPlayer( player ) );
		}
		else
		{
			++m_numLeftSafeArea;
			m_unsafeSurvivors.AddToTail( ToTerrorPlayer( player ) );
		}

		return true;
	}

	int m_numInSafeArea;
	int m_numLeftSafeArea;

	CUtlVector< CTerrorPlayer * > m_safeSurvivors;
	CUtlVector< CTerrorPlayer * > m_unsafeSurvivors;
};


//---------------------------------------------------------------------------------------------------------------------------
/**
* Run events if players have just left their spawn area
*/
class DispatchSurvivorsLeavingSpawn
{
public:
	DispatchSurvivorsLeavingSpawn( void )
	{
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( !player->IsAlive() )
			return true;

		TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();
		if ( !area )
			return true;

		// All spawn areas are flagged with CHECKPOINT.
		if ( !area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			// If this guy hasn't already been told, tell him he just left
			if ( !player->HasDoneOnLeavingCheckpoint() )
			{
				player->OnLeavingCheckpoint();
			}
		}

		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
int CDirector::GetMobSize( void ) const
{
	int mobSize = (int)GetScriptValue( "MobSpawnSize", m_maxMobSize );

	return mobSize;
}


//--------------------------------------------------------------------------------------------------------
int CDirector::GetTankLimit( void ) const
{
	int limit = -1;

	if ( GetChallengeMode()->GetTankLimit( &limit ) )
	{
		return limit;
	}

	if ( GetSurvivalMode()->GetTankLimit( &limit ) )
	{
		return limit;
	}

	return GetScriptValue( "TankLimit", limit );
}


//--------------------------------------------------------------------------------------------------------
int CDirector::GetWitchLimit( void ) const
{
	int limit = -1;

	if ( GetChallengeMode()->GetWitchLimit( &limit ) )
	{
		return limit;
	}

	return GetScriptValue( "WitchLimit", -1 );
}


//--------------------------------------------------------------------------------------------------------
CTerrorPlayer *CDirector::GetAcceptedTankOffer( float *spawnTime ) const
{
	if ( !m_acceptedOffers.Count() )
		return NULL;

	CTerrorPlayer *player = m_acceptedOffers[0];
	if ( player )
	{
		if ( spawnTime )
		{
			*spawnTime = m_acceptedRespawnTimer.GetRemainingTime();
		}
	}

	return player;
}

//--------------------------------------------------------------------------------------------------------
void CDirector::SetLotteryTank( CBaseEntity *pTankBot, bool bLockForTakeover )
{
	// Make sure we aren't already holding a tank
	ReleaseLotteryTank();

	if ( bLockForTakeover )
	{
		Tank *pTank = dynamic_cast< Tank* >( pTankBot );
		if ( pTank )
		{
			pTank->EnterStasis();
		}
	}
	
	m_hLotteryTank = pTankBot;
}

//--------------------------------------------------------------------------------------------------------
void CDirector::ReleaseLotteryTank( void )
{
	CBaseEntity *pLotteryTank = m_hLotteryTank.Get();
	if ( pLotteryTank )
	{
		Tank *pTank = dynamic_cast< Tank* >( pLotteryTank );
		if ( pTank )
		{
			pTank->LeaveStasis();
		}
		m_hLotteryTank = NULL;
	}
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::ShouldPlayBossMusic( void ) const
{
	bool bResult;
	if ( GetChallengeMode()->ShouldPlayBossMusic( &bResult ) )
	{
		return bResult;
	}
	return !IsFinale();
}

//--------------------------------------------------------------------------------------------------------
/**
* Spawn tanks that have accepted offers
*/
void CDirector::UpdateTankSpawns( void )
{
	// $$ Is there a better to check all of the zombie players? Seems like there should be some cache for this somewhere...

	if ( m_scenarioRestartTimer.HasStarted() )
	{
		return; // no sense offering a tank when the scenario is over.
	}

	// update Tank offers
	if ( AreBossesProhibited() || IsInCommentaryMode() )
	{
		ReleaseLotteryTank();
		return;
	}

	// see if we are ready to choose who to give the tank to.
	if ( m_tankLotteryEntryTimer.HasStarted() && m_tankLotteryEntryTimer.IsElapsed() )
	{
		m_tankLotteryEntryTimer.Invalidate();
		m_tankLotterySelectionTimer.Start( DirectorTankLotterySelectionTime.GetFloat() );

		// count up all the terror player points
		int numTickets = 0;
		int zombiePlayerCount = 0;
		CUtlVector<int>	playerTicketCount;

		if ( DirectorTankOfferDebug.GetBool() )
		{
			DevMsg("TANK OFFER: Looking for players\n");
		}

		for ( int i = 1; i <= gpGlobals->maxClients; ++i )
		{
			CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );

			playerTicketCount.AddToTail( 0 );

			if ( !player || !IsEntityValid( player ) || player->GetTeamNumber() != TEAM_ZOMBIE || player->IsBot() || ( player->IsAlive() && player->IsA( ZOMBIE_TANK ) ) )
				continue;

			playerTicketCount[i-1] = player->GetTankTickets();
			numTickets += playerTicketCount[i-1];
			zombiePlayerCount++;

			if ( DirectorTankOfferDebug.GetBool() )
			{
				DevMsg( "TANK OFFER: Player %s has %d tickets\n", player->GetPlayerName(), playerTicketCount[i-1] );
			}
		}

		// bail if we can't find anyone to take this tank.
		if ( zombiePlayerCount == 0 )
		{
			ReleaseLotteryTank();
			return;
		}

		m_tankReservedUserID = 0;

		if ( numTickets > 0 )
		{
			// Select the winning ticket.
			int winningTicket = RandomInt( 1, numTickets );
			if ( DirectorTankOfferDebug.GetBool() )
			{
				DevMsg( "TANK OFFER: Winning ticket = %d\n", winningTicket );
			}

			// see which player has the winner
			for ( int i = 1; i <= gpGlobals->maxClients; ++i )
			{
				winningTicket -= playerTicketCount[i-1];
				if ( winningTicket <= 0 )
				{
					m_tankReservedUserID = i;
					break;
				}
			}
		}
		else
		{
			// looks like noboby has any tickets, just randomly select from the available players.
			int winningPlayer = RandomInt( 1, zombiePlayerCount );

			if ( DirectorTankOfferDebug.GetBool() )
			{
				DevMsg( "TANK OFFER: No tickets, choosing randomly\n" );
			}

			for ( int i = 1; i <= gpGlobals->maxClients; ++i )
			{
				CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
				if ( !player || !IsEntityValid( player ) || player->GetTeamNumber() != TEAM_ZOMBIE || player->IsBot() || ( player->IsAlive() && player->IsA( ZOMBIE_TANK ) ) )
				{
					continue;
				}

				// just count down will we get our randomly selected zombie player.
				winningPlayer--;
				if ( winningPlayer <= 0 )
				{
					m_tankReservedUserID = i;
					break;
				}
			}
		}

		if ( DirectorTankOfferDebug.GetBool() )
		{
			CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( m_tankReservedUserID ) );
			DevMsg( "TANK OFFER: Winning Player = %s\n", player->GetPlayerName() );
		}
	}

	// we are actually ready to do the tank swap.
	if ( m_tankLotterySelectionTimer.HasStarted() && m_tankLotterySelectionTimer.IsElapsed() )
	{
		m_tankLotterySelectionTimer.Invalidate();

		CTerrorPlayer *pTankBot = dynamic_cast< CTerrorPlayer* >( m_hLotteryTank.Get() );
		if ( pTankBot )
		{
			ReleaseLotteryTank();
		}

		if( m_tankReservedUserID == 0 )
			return;

		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( m_tankReservedUserID ) );

		if( !player || player->GetTeamNumber() != TEAM_ZOMBIE)
			return;

		if ( pTankBot && pTankBot->GetTeamNumber() == TEAM_ZOMBIE && pTankBot->IsAlive() && pTankBot->IsA( ZOMBIE_TANK ) && pTankBot->IsBot() )
		{
			if ( !player->IsA( ZOMBIE_TANK ) && player->IsAlive() && !player->IsGhost() )
			{
				player->ReplaceWithBot();
			}
			m_iTankAttempts++;

			player->TakeOverZombieBot( pTankBot );
			m_tankReservedUserID = 0;
			return;
		}

		bool bFoundTank = false;

		// if we didn't find any bot tanks to take over, then search for player controlled tanks (this will happen in the case where a tank player gets frustrated and loses control)
		for( int i = 1; i <= gpGlobals->maxClients; ++i )
		{
			CTerrorPlayer *frustratedTank = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );

			if ( !frustratedTank || !IsEntityValid( frustratedTank ) )
				continue;

			// Tank may have gone incap from the time when we started the tank offering until now.
			// we don't want to transfer an incap tank because they are already dead.
			if ( frustratedTank->IsIncapacitated() )
				continue;

			if ( frustratedTank->GetTeamNumber() == TEAM_ZOMBIE && frustratedTank->IsAlive() && frustratedTank->IsA( ZOMBIE_TANK ) )
			{
				if ( !player->IsA( ZOMBIE_TANK ) && player->IsAlive() && !player->IsGhost() )
				{
					player->ReplaceWithBot();
				}
				m_iTankAttempts++;

				TheZombieManager->ReplaceTank( frustratedTank, player );
				m_tankReservedUserID = 0;

				bFoundTank = true;
			}
		}

		if ( !bFoundTank )
		{
			// clean up, this tank lottery was a failure
			m_tankReservedUserID = 0;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::ShouldAllowSpecialSpawns( void )
{
	ThreeState_t gameModeAllows = GetSurvivalMode()->ShouldAllowSpecialSpawnsNonVirtual();

	if ( gameModeAllows == TRS_NONE )
	{
		gameModeAllows = GetChallengeMode()->ShouldAllowSpecialSpawnsNonVirtual();
	}

	if ( gameModeAllows == TRS_TRUE )
	{
		return true;
	}
	else if ( gameModeAllows == TRS_FALSE )
	{
		return false;
	}

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
		return true;

	// If a survivor cuts and runs or it's a gauntlet finale escape, it's game on!
	if ( !IsAnySurvivorBypassingTank() && !GetScriptedEventManager()->IsGauntletFinaleEscape() && !GetShouldAllowSpecialsWithTank() )
	{
		if ( IsTempoRelaxing() || IsTankInPlay() )
		{
			// give the team a break
			return false;
		}
	}

	if ( GetScriptedEventManager()->AreAllSurvivorsInBattlefield() && !GetScriptedEventManager()->IsPanicEventActive() && !GetScriptedEventManager()->IsCustomScriptedStageActive() && !GetScriptedEventManager()->IsGauntletFinale() )
	{
		// give the team a break
		return false;
	}

	if ( AreAllSurvivorsInFinaleArea() && !GetScriptedEventManager()->IsFinale() )
	{
		// let the team set up for the finale
		return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
void CDirector::RandomizeSpecialSpawnTimers( void )
{
	float fAddToSpawnTimers = GetScriptValue( "AddToSpawnTimer", 0.0f );
	if ( fAddToSpawnTimers != 0.0f )
	{
		for ( int i = 0; i < MAX( GetMaxPlayerZombies(), 3 ) && i < m_specialSlots.Count(); i++ )
		{
			float fTimeLeft = m_specialSlots[i].GetRemainingTime();
			if (fTimeLeft < 0)
				fTimeLeft = 0;
			if (fTimeLeft < fAddToSpawnTimers)
			{
				float fNewTime = 0.0f;
				if (fAddToSpawnTimers > 0)
				{
					float fAddTime = RandomFloat(fAddToSpawnTimers/2, 3*fAddToSpawnTimers/2);
					fNewTime = fTimeLeft + fAddTime;
				}
				m_specialSlots[i].Start( fNewTime );
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
/**
* Spawn special zombies (Boomer, Smoker, etc)
*/
void CDirector::UpdateSpecialSpawns( void )
{
	if ( DirectorNoSpecials.GetBool() || IsInCommentaryMode() )
	{
		return;
	}

	if ( !HasAnySurvivorLeftSafeArea() )
	{
		// wait until team leaves
		return;
	}

	if ( GetChallengeMode()->IsChallengeModeActive() )
	{
		int iTotalSpecials = 0;
		iTotalSpecials = GetScriptValue( "TotalSpecials", iTotalSpecials );
		if (iTotalSpecials != 0)
		{
			if (TheZombieManager->GetTotalSpecialsSpawnedThisWave() >= iTotalSpecials)
			{
				return;  // we has spawned all the specials we are supposed to!
			}
		}
	}

	if ( !m_inhibitSpawnTimer[ 0 ].HasStarted() )
	{
		// randomize special zombie initial spawns
		for( int i = 0; i < NUM_SPECIAL_ZOMBIES; ++i )
		{
			m_inhibitSpawnTimer[ i ].Start( RandomFloat( GetSpecialInitialSpawnDelayMin(), GetSpecialInitialSpawnDelayMax() ) );
		}

		if ( FStrEq( STRING( gpGlobals->mapname ), "l4d_airport02_offices" ) )
		{
			// HACK: extra long potential spawn for the Smoker so he's not "always" on the fire escape
			m_inhibitSpawnTimer[ SpecialTypeToIndex( ZOMBIE_SMOKER ) ].Start( RandomFloat( GetSpecialInitialSpawnDelayMin(), DirectorSpecialInitialSpawnDelayMaxExtra.GetFloat() ) );
		}
	}

	if ( !ShouldAllowSpecialSpawns() )
		return;

	int nSlots = GetMaxPlayerZombies();
	nSlots = MAX( nSlots, 3 ); // minimum of 3 slots to match L4D1 spawn behavior when max specials < 3
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		// only need enough slots for bot specials
		nSlots = MAX( 0, nSlots - m_humanZombieCount );
	}
	if ( nSlots != m_specialSlots.Count() )
	{
		m_specialSlots.SetCountNonDestructively( nSlots );
	}

	const int retries = 5;
	Vector spawnPos;

	float respawnInterval = GetSpecialRespawnInterval();

	CUtlVectorFixed<ZombieClassType, NUM_SPECIAL_ZOMBIES> candidates;

	while ( m_specialZombieCount < GetMaxPlayerZombies() )
	{
		ZombieClassType which;
		int iSlot;

		for ( iSlot = 0; iSlot < nSlots; iSlot++ )
		{
			if ( m_specialSlots[iSlot].IsElapsed() )
			{
				break;
			}
		}

		if ( iSlot == nSlots )
		{
			break;
		}

		candidates.RemoveAll();

		for( int i = 0; i < NUM_SPECIAL_ZOMBIES; ++i )
		{
			which = (ZombieClassType)IndexToSpecialType( i );

			if ( m_inhibitSpawnTimer[ i ].IsElapsed() && GetTimeSinceSpecialZombieKilled( which ) > respawnInterval )
			{
				if ( IsClassAllowed( which ) )
				{
					candidates.AddToTail( which );
				}
				else
				{
					// can't spawn this special yet, wait a bit before trying again
					m_inhibitSpawnTimer[ i ].Start( 20.0f );
				}
			}
		}

		//if (candidates.Count() == 0)
		//	DevMsg("Have slots, but no candidates\n");

		// This heuristic just picks one at random, evenly weighted. Alternatives are different weighting
		// per class, or always choosing the least recently created [3/19/2009 tom]
		while ( candidates.Count() )
		{
			int iChosen = RandomInt( 0, candidates.Count() - 1 );
			which = candidates[ iChosen ];
			bool bFoundSpawn;
			VProfCode( bFoundSpawn = TheZombieManager->GetRandomPZSpawnPosition( which, retries, NULL, &spawnPos ) );
			if ( bFoundSpawn )
			{
				CTerrorPlayer *pSpecial;
				VProfCode( pSpecial = TheZombieManager->SpawnSpecial( which, spawnPos, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) ) );

				// It's possible for a new special to get switched to TEAM_SPECTATOR and then kicked from the game if the zombie team is full.
				// Make sure the special not only spawned but also successfully joined the zombie team before recording the slot as used.
				if ( pSpecial && pSpecial->GetTeamNumber() == TEAM_ZOMBIE )
				{
					Assert( iSlot < m_specialSlots.Count() );
					pSpecial->SetSpecialSlot( iSlot );
					m_specialSlots[iSlot].Start( 999 );
					// increase the count in case several timers elapse on the same frame
					++m_specialZombieCount;
					// Msg( "Spawning a %d in slot %d (%d specials now).\n", which, iSlot, m_specialZombieCount );
					break;
				}
			}

			// Failed
			m_inhibitSpawnTimer[ SpecialTypeToIndex( which ) ].Start( 5.0f );
			candidates.FastRemove( iChosen );
			DevMsg( "Director failed to spawn a special\n" );
			TheZombieManager->SetSpawnDirectionFilter( 0 );
		}
		if ( !candidates.Count() )
		{
			break;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CDirector::DelayNextSpecialBotSpawn( float flDelayTime )
{
	if ( m_specialSlots.Count() == 0 )
		return;

	int iMinSlot = -1;
	float flMinTime = 999.f; // default value that active slots are set to

	for ( int iSlot = 0; iSlot < m_specialSlots.Count(); iSlot++ )
	{
		float flRemainingTime = MAX( m_specialSlots[iSlot].GetRemainingTime(), 0.f );
		if ( flRemainingTime < flMinTime )
		{
			flMinTime = flRemainingTime;
			iMinSlot = iSlot;
		}
	}

	if ( iMinSlot >= 0 )
	{
		m_specialSlots[iMinSlot].Start( flMinTime + flDelayTime );
	}
}

//--------------------------------------------------------------------------------------------------------
class FinaleWaveStart
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		player->OnPZFinaleWaveStart();
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
bool CDirector::AreGhostsAllowedInFinale( void ) const
{
	return true;
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::SpecialsShouldAdvanceOnSurvivors( void ) const
{
	return	CTerrorGameRules::HasPlayerControlledZombies() || 
			GetSurvivalMode()->IsSurvivalRoundActive() || 
			GetChallengeMode()->AggresiveSpecials();
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::SpecialsShouldAssault( void ) const
{
	return	GetChallengeMode()->SpecialsShouldAssault();
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::SpecialsShouldRetreatToCover( void ) const
{
	return GetChallengeMode()->SpecialsShouldRetreatToCover();
}

//--------------------------------------------------------------------------------------------------------
extern ConVar tank_raffle_debug;
void CDirector::TryOfferingTankBot( CBaseEntity *pTank, bool bLockForTakeover )
{
	return Named::CDirector_TryOfferingTankBot.Invoke( [&]() -> void
	{
	// don't start tank lottery if the round has ended
	if ( !pTank || m_scenarioRestartTimer.HasStarted() || TheDirector->IsFinaleWon() )
		return;

	// Get the number of human zombies if there is only one we don't really need to do the normal entry into the lottery
	int numPlayerZombies = 0;
	for( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );

		if ( !player || !IsEntityValid( player ) || player->GetTeamNumber() != TEAM_ZOMBIE || player->IsBot() )
			continue;

		numPlayerZombies++;
	}

	SetLotteryTank( pTank, bLockForTakeover );

	// Start our tank offering timers.
	if ( numPlayerZombies > 1 || tank_raffle_debug.GetBool() )
	{
		m_tankLotteryEntryTimer.Start( DirectorTankLotteryEntryTime.GetFloat() );
		UTIL_LogPrintf( "Tank offer: Starting the lottery\n" );
	}
	else if( numPlayerZombies == 1 )
	{
		// we are all alone, just make our timer instantly expire.
		m_tankLotteryEntryTimer.Start( 0.01f );
		UTIL_LogPrintf( "Tank offer: Going to the only PZ\n" );
	}
	else
	{
		UTIL_LogPrintf( "Tank offer: making a bot, and giving him to nobody\n" );
		ReleaseLotteryTank();
	}

	}, this, pTank, bLockForTakeover );
}

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
/**
* Spawn mobs of enemies that rush toward the Survivors
*/
void CDirector::UpdateMobSpawns( void )
{
	if ( GetSurvivalMode()->UpdateSurvival() )
	{
		// playing survival mode
		return;
	}

	if ( !IsMobRushAllowed() )
	{
		return;
	}

	if( GetScavengeMode()->UpdateScavengeMobSpawns() )
	{
		// playing scavenge mode
		return;
	}

	if ( GetScriptedEventManager()->UpdateFinale() )
	{
		// we are in the finale
		return;
	}

	if ( !GetScriptedEventManager()->IsMobRushAllowed() )
	{
		return;
	}

	SpawnMobs();
}

//--------------------------------------------------------------------------------------------------------
void CDirector::SpawnMobs( void )
{
	// create mobs to rush the Survivors
	// if tempo is SUSTAIN_PEAK, they are still being hammered - don't add more chaos
	bool bDidSpawnMob = false;
	bool bScriptAllowSpawns = GetChallengeMode()->IsChallengeModeActive() ? GetScriptValue("NoMobSpawns", 0) == 0 : true;

	if ( bScriptAllowSpawns && !DirectorNoMobs.GetBool() && m_tempoState == BUILD_UP )
	{
		if ( m_mobSpawnTimer.HasStarted() && m_mobSpawnTimer.IsElapsed() )
		{
			// it is time to spawn a mob

			// if a boss battle is underway, skip this mob and start the timer over
			if ( !IsTankInPlay() || IsAnySurvivorBypassingTank() || GetShouldAllowMobsWithTank() )
			{			
				bDidSpawnMob = true;
				TheZombieManager->SpawnMob( TheDirector->GetMobSize() );
			}

			// reset the mob timers
			OnMobRushStart();
		}
	}

#ifdef L4D2_USE_AMBIENT_MOBS
	if ( !DirectorNoMobs.GetBool() && !bDidSpawnMob && (m_tempoState == RELAX || m_tempoState == BUILD_UP) )
	{
		if( m_ambientMobSpawnTimer.HasStarted() && m_ambientMobSpawnTimer.IsElapsed() )
		{
			if( RandomInt( 1,100 ) <= z_ambient_mob_chance.GetInt() )
			{
				TheZombieManager->SpawnAmbientMob( RandomInt( z_ambient_mob_min_size.GetInt(), z_ambient_mob_max_size.GetInt() ) );
			}

			m_ambientMobSpawnTimer.Start( RandomFloat( z_ambient_mob_min_time.GetFloat(), z_ambient_mob_max_time.GetFloat() ) );
		}
	}
#endif//L4D2_USE_AMBIENT_MOBS
}


//--------------------------------------------------------------------------------------------------------
/**
* Process post-transition restoration of state - return true if restore is in progress
*/
bool CDirector::ProcessTransitionRestoration( void )
{
	// if any human survivors are transitioning, wait for at least one before adding the survivor bots
	extern int GetSavedSurvivorBotCount( void );
	if ( GetSavedSurvivorBotCount() > 0 )
	{
		int total, already;
		TransitionedPlayerCount( &total, &already, TEAM_SURVIVOR );
		bool bShouldRestoreBots = ( total == 0 || already > 0 );
		if ( !bShouldRestoreBots && CTerrorGameRules::HasPlayerControlledZombies() )
		{
			TransitionedPlayerCount( &total, &already, TEAM_ZOMBIE );
			bShouldRestoreBots = ( total == 0 || already > 0 );
		}
		if ( bShouldRestoreBots )
		{
			extern void RestoreTransitionedSurvivorBots( void );
			RestoreTransitionedSurvivorBots();
		}
	}

	if ( IsTransitioned() && m_isTransitionPause )
	{
		int totalSurvivors, survivorsPresent, totalInfected, infectedPresent, numActiveInfected;
		TransitionedPlayerCount( &totalSurvivors, &survivorsPresent, TEAM_SURVIVOR );
		int numActiveSurvivors = GetActivePlayerCount( TEAM_SURVIVOR, ALL_PLAYERS );

		// In Versus mode, we wait for the infected too
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			TransitionedPlayerCount( &totalInfected, &infectedPresent, TEAM_ZOMBIE );
			numActiveInfected = GetActivePlayerCount( TEAM_ZOMBIE, ALL_PLAYERS );
		}
		else
		{
			totalInfected = infectedPresent = numActiveInfected = 0;
		}

		if ( (survivorsPresent == totalSurvivors && infectedPresent == totalInfected) || (numActiveSurvivors == NUM_SURVIVOR_CHARACTERS && numActiveInfected == MAX_INFECTED) )
		{
			VPROF_BUDGET( "Director::ProcessTransitionRestoration - restore", VPROF_BUDGETGROUP_NPCS );

			// Time's up, or all survivors are in.  End freeze time and continue the game.
			m_isTransitionPause = false;
			m_isScenarioActive = true;

			// recompute flow distances etc
			if ( !m_anyPlayersTransitioned )
			{
				TheTerrorNavMesh()->OnRoundRestart();
			}

			if ( !survivorsPresent )
			{
				survivorsPresent = 1;	// SBs only - fake a restored survivor so we re-add weapons
			}

			if ( IsPressDemoMode() )
			{
				FOR_EACH_TERROR_PLAYER( pPlayer )
				{
					if ( pPlayer->GetTeamNumber() == TEAM_SURVIVOR )
					{
						pPlayer->SetHealth( 100 );
					}
				}
			}
		}

		// Once a survivor has re-connected, put the bots and saved weapons back in.
		if ( survivorsPresent || infectedPresent )
		{
			VPROF_BUDGET( "Director::ProcessTransitionRestoration - recreate", VPROF_BUDGETGROUP_NPCS );

			if ( !CTerrorGameRules::HasPlayerControlledZombies() )
			{
				RestoreTransitionedEntities();
			}

			if ( GetTacticalServices()->GetRandomSurvivor() != NULL )
			{
				m_anyPlayersTransitioned = true;
			}
		}

		return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
// Checks if any dead PZs can become ghost right now and respawns them
class GhostIndividualSpawn
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		if ( !player->IsAlive() && !player->IsBot() )
		{
			if ( player->CanBecomeGhost() )
			{
				player->BecomeGhost();
			}
		}

		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
// if called with character = INVALID_SURVIVOR_CHARACTER, will randomly select one of the L4D2 characters
//--------------------------------------------------------------------------------------------------------
void CDirector::AddSurvivorBot( SurvivorCharacterType character ) const
{
	return Named::CDirector_AddSurvivorBot.Invoke( [&]() -> void
	{
	if ( NoSurvivorBots() || IsExternalArtBuild() )
	{
		return;
	}

	if ( character == INVALID_SURVIVOR_CHARACTER )
	{
		CUtlVector< SurvivorCharacterType > characters;
		for ( int i=0; i<NUM_SURVIVOR_CHARACTERS; ++i )
		{
			if ( CTerrorPlayer::GetPlayerByCharacter( SurvivorCharacterType(i) ) == NULL )
			{
				characters.AddToTail( SurvivorCharacterType(i) );
			}
		}

		if ( characters.Count() )
		{
			character = characters[ RandomInt( 0, characters.Count() - 1 ) ];
		}
	}

	if ( character == INVALID_SURVIVOR_CHARACTER )
	{
		return;
	}

	if ( character >= FIRST_L4D1_SURVIVOR && character < NUM_SURVIVOR_CHARACTERS_INCL_L4D1 )
	{
		// no duplicate survivor bots please
		if ( CTerrorPlayer::GetPlayerByCharacter( character ) )
			return;
	}

	SurvivorBot *bot = NextBotCreatePlayerBot< SurvivorBot >( SurvivorCharacterDisplayName( character ) );
	if ( bot )
	{
		int team = ( character < NUM_SURVIVOR_CHARACTERS ) ? TEAM_SURVIVOR : TEAM_L4D1_SURVIVOR;
		bot->HandleCommand_JoinTeam( team, character );
	}
	}, this, character );
}


//--------------------------------------------------------------------------------------------------------
// Possible to add L4D2 or L4D1 survivor bots here
//--------------------------------------------------------------------------------------------------------
void CDirector::AddSurvivorBot( const char *characterName ) const
{
	SurvivorCharacterType character = INVALID_SURVIVOR_CHARACTER;
	if ( characterName && *characterName )
	{
		character = GetCharacterFromName( characterName );
	}

	AddSurvivorBot( character );
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::IsHumanSpectatorValid( SurvivorBot *pBot )
{
	// If the spectator userid is valid, this bot is holding someone's place
	CBasePlayer *humanPlayer = UTIL_PlayerByUserId( pBot->GetHumanSpectatorUserID() );
	if ( humanPlayer != NULL )
	{
		DevMsg( 1, "[TAKEOVER]: %s is already spectated by %s (%d)\n", SurvivorCharacterName( pBot->GetCharacter() ), humanPlayer->GetPlayerName(), pBot->GetHumanSpectatorUserID() );
		return true;
	}
	else
	{
		DevMsg( 1, "[TAKEOVER]: %s is spectated by an invalid userid - clearing spectator id.\n", SurvivorCharacterName( pBot->GetCharacter() ) );
		RemoveTransitioningPlayerRecord( pBot->GetHumanSpectatorUserID() );
		pBot->ResetHumanSpectator();
	}
	return false;
}

//--------------------------------------------------------------------------------------------------------
// Given a new player, try to take over a particular survivor, returns true is successful
bool CDirector::TryToTakeOverCharacter( DirectorNewPlayerType_t &data, SurvivorCharacterType character )
{
	DevMsg( 1, "[TAKEOVER]: %s (%d) wants to take over character %s\n", data.player->GetPlayerName(), data.player->GetUserID(), SurvivorCharacterName( character ) );

	CTerrorPlayer *player = CTerrorPlayer::GetPlayerByCharacter( character );
	if ( player && !player->IsBot() )
	{
		DevMsg( 1, "[TAKEOVER]: %s is already posessed by %s (%d)\n", SurvivorCharacterName( character ), player->GetPlayerName(), player->GetUserID() );
		return false; // Someone else has this survivor
	}

	SurvivorBot *bot = dynamic_cast< SurvivorBot * >( player );
	if ( bot )
	{
		if ( bot->GetHumanSpectatorUserID() != 0 && IsHumanSpectatorValid( bot ) )
		{    
			return false;
		}

		NewPlayerPossessBot( data, bot );
		return true;
	}
	else if ( !IsTeamFull( TEAM_SURVIVOR, ALL_PLAYERS ) ) // If room let him choose his desired character
	{
		data.player->SetDesiredCharacter( character );
		data.player->ChangeTeam( TEAM_SURVIVOR );
		return true;
	}

	return false; // Unsuccessful
}

//--------------------------------------------------------------------------------------------------------
// Try to find a bot on the survivor team for this player
bool CDirector::NewPlayerFindAndPossessBot( DirectorNewPlayerType_t &data )
{
	DevMsg( 1, "[TAKEOVER]: %s(%d) is looking for a bot to possess.\n", data.player->GetPlayerName(), data.player->GetUserID() );

	if ( !IsTransitioned() || IsTransitionScenarioRestart() || !data.player->IsTransitioned() )
	{
		PlayerCollector collector( TEAM_SURVIVOR, PlayerCollector::DEAD | PlayerCollector::ALIVE, NUM_ZOMBIE_CLASSES, PlayerCollector::BOT );
		ForEachSurvivor( collector );

		if ( collector.m_playerVector.Count() )
		{
			SurvivorBot *bot = NULL;
			for ( int i=0; i<collector.m_playerVector.Count(); ++i )
			{
				SurvivorBot *testBot = dynamic_cast< SurvivorBot * >(collector.m_playerVector[i]);
				if ( !testBot )
					continue;

				if ( testBot->GetHumanSpectatorUserID() != 0 && IsHumanSpectatorValid( testBot ) )
					continue;

				if ( bot && bot->IsAlive() && !testBot->IsAlive() )
					continue;

				if ( bot && !bot->IsIncapacitated() && testBot->IsIncapacitated() )
					continue;

				if ( bot == NULL || testBot->GetHealth() + testBot->GetHealthBuffer() > bot->GetHealth() + bot->GetHealthBuffer() )
				{
					bot = testBot;
					continue;
				}
			}

			if ( bot )
			{
				NewPlayerPossessBot( data, bot );
				return true;
			}
		}
	}
	return false;
}

void CDirector::PlayerAvatarResetAll()
{
	// Walk over all valid data and purge it
	for ( unsigned short k = m_mapPlayerAvatars.FirstInorder();
		k != m_mapPlayerAvatars.InvalidIndex(); k = m_mapPlayerAvatars.NextInorder( k ) )
	{
		KeyValues *pData = m_mapPlayerAvatars.Element( k );
		if ( pData )
			pData->deleteThis();
	}

	// Purge the map
	m_mapPlayerAvatars.Purge();
}

void CDirector::PlayerAvatarSet( edict_t *pEntity, KeyValues *pAvatar )
{
	XUID xuid = engine->GetClientXUID( pEntity );
	if ( !xuid )
		return;

	PlayerAvatarSet( xuid, pAvatar );
}

void CDirector::PlayerAvatarSet( XUID xuid, KeyValues *pAvatar )
{
	bool bPlayerAvatarsUpdated = false;

	KeyValues *pOld = NULL;
	KeyValues *pNew = NULL;
	KeyValues::AutoDelete autodelete_pOld( pOld );

	unsigned short usIdx = m_mapPlayerAvatars.Find( xuid );
	if ( usIdx != m_mapPlayerAvatars.InvalidIndex() )
	{
		KeyValues *pData = m_mapPlayerAvatars.Element( usIdx );
		if ( pData )
		{
			pOld = pData;
			autodelete_pOld.Assign( pOld );
			pData = NULL;
		}

		if ( !pAvatar )
		{
			m_mapPlayerAvatars.RemoveAt( usIdx );
			bPlayerAvatarsUpdated = true;
		}
	}

	if ( pAvatar )
	{
		// Make a copy of the settings
		pNew = pAvatar->MakeCopy();
		m_mapPlayerAvatars.InsertOrReplace( xuid, pNew );
		bPlayerAvatarsUpdated = true;
	}

	// Let's update the player avatars
	if ( bPlayerAvatarsUpdated )
	{
		OnPlayerAvatarUpdated( xuid, pOld, pNew );
	}
}

KeyValues * CDirector::PlayerAvatarGet( edict_t *pEntity )
{
	XUID xuid = engine->GetClientXUID( pEntity );
	if ( !xuid )
		return NULL;

	unsigned short usIdx = m_mapPlayerAvatars.Find( xuid );
	if ( usIdx != m_mapPlayerAvatars.InvalidIndex() )
	{
		KeyValues *pData = m_mapPlayerAvatars.Element( usIdx );
		return pData;
	}
	return NULL;
}

void CDirector::OnPlayerAvatarUpdated( XUID xuid, KeyValues *pOld, KeyValues *pNew )
{
	DevMsg( 2, "Director::OnPlayerAvatarsUpdated for xuid %llx\n", xuid );
	KeyValuesDumpAsDevMsg( pOld, 1, 2 );
	KeyValuesDumpAsDevMsg( pNew, 1, 2 );

	/*
	if ( pNew->GetBool( "bat" ) && !GetItemManager()->IsMeleeWeaponAllowedToExist( "baseball_bat" ) )
	{
	// Server is not bat enabled, and a player joined who needs the bat
	DevMsg( 2, "Server melee bat is now enabled\n" );

	GetItemManager()->SetWeaponAllowed_Bat( true );
	}
	*/	
}

//--------------------------------------------------------------------------------------------------------
// given a l4d_avatar string, split it up into team and character
// if bad or missing values, defaults are:
// 		int team = TEAM_UNASSIGNED;
//		SurvivorCharacterType character = INVALID_SURVIVOR_CHARACTER;
//--------------------------------------------------------------------------------------------------------
void CDirector::PlayerAvatarUnpack( KeyValues *pAvatarInfo, int &team, SurvivorCharacterType &character )
{
	team = TEAM_UNASSIGNED;
	character = INVALID_SURVIVOR_CHARACTER;

	if ( !pAvatarInfo )
		return;

	// Get team name
	const char *teamName = pAvatarInfo->GetString( "team" );
	team = atoi( teamName );
	if ( team == 0 )
	{
		if ( FStrEq( teamName, "Survivor" ) )
		{
			team = TEAM_SURVIVOR;
		}
		else if ( FStrEq( teamName, "Infected" ) )
		{
			team = TEAM_ZOMBIE;
		}
		else if ( FStrEq( teamName, "Spectator" ) )
		{
			team = TEAM_SPECTATOR;
		}
	}

	// Check if they specified a particular survivor
	char const *avatarName = pAvatarInfo->GetString( "avatar" );
	if ( *avatarName )
	{
		character = GetCharacterFromName( avatarName );
	}
}

//--------------------------------------------------------------------------------------------------------
// Check and join the player to his request team and player
void CDirector::JoinNewPlayer( DirectorNewPlayerType_t &data )
{
	DevMsg( 1, "[TAKEOVER]: Joining new player %s(%d).\n", data.player->GetPlayerName(), data.player->GetUserID() );

	int iTeam = TEAM_UNASSIGNED;
	SurvivorCharacterType character = INVALID_SURVIVOR_CHARACTER;

	// Does this player have a desired team and survivor?
	KeyValues *pPlayerAvatarInfo = PlayerAvatarGet( data.player->edict() );
	PlayerAvatarUnpack( pPlayerAvatarInfo, iTeam, character );

	Assert( iTeam != TEAM_L4D1_SURVIVOR );

	// if we are in vs mode flipped round, flip the teams
	if ( AreTeamsFlipped() )
	{
		switch ( iTeam )
		{
		case TEAM_SURVIVOR:
			iTeam = TEAM_ZOMBIE;
			break;
		case TEAM_ZOMBIE:
			iTeam = TEAM_SURVIVOR;
			break;
		}
	}

	// if the team we want is full and the other isn't, set to unassigned to auto balance
	// onto a team
	if ( iTeam != TEAM_UNASSIGNED && IsTeamFull( iTeam, HUMAN_ONLY ) )
	{
		iTeam = TEAM_UNASSIGNED;
	}

	// If team was unspecified, try to balance
	if ( iTeam == TEAM_UNASSIGNED )
	{
		if ( !CTerrorGameRules::HasPlayerControlledZombies() )
		{
			iTeam = TEAM_SURVIVOR;
		}
		else
		{
			// balance teams
			int numSurvivors = GetPlayerCount( TEAM_SURVIVOR, HUMAN_ONLY );
			int numZombies = GetPlayerCount( TEAM_ZOMBIE, HUMAN_ONLY );

			if ( numSurvivors < numZombies )
			{
				iTeam = TEAM_SURVIVOR;
			} 
			else if ( numZombies < numSurvivors )
			{
				iTeam = TEAM_ZOMBIE;
			}
			else
			{
				iTeam = RandomInt( 0, 1 ) ? TEAM_SURVIVOR : TEAM_ZOMBIE;
			}
		}
	}

	DevMsg( 1, "[TAKEOVER]: New player %s(%d) is joining team %d as character %s.\n", data.player->GetPlayerName(), data.player->GetUserID(), iTeam, SurvivorCharacterName( character ) );

	switch ( iTeam )
	{
	case TEAM_SURVIVOR :

		// Is our desired character a bot and dead? See if there is an alive bot we can occupy instead
		if ( character != INVALID_SURVIVOR_CHARACTER )
		{
			CTerrorPlayer *player = CTerrorPlayer::GetPlayerByCharacter( character );
			if ( player && player->IsBot() )
			{
				DevMsg( 1, "[TAKEOVER]: %s(%d) wants to be %s, who is currently a bot.\n", data.player->GetPlayerName(), data.player->GetUserID(), SurvivorCharacterName( character ) );
				if ( !player->IsAlive() )
				{
					PlayerCollector collector( TEAM_SURVIVOR, PlayerCollector::ALIVE, NUM_ZOMBIE_CLASSES, PlayerCollector::BOT );
					ForEachSurvivor( collector );

					for ( int i=0; i<collector.m_playerVector.Count(); ++i )
					{
						SurvivorBot *bot = dynamic_cast< SurvivorBot * >(collector.m_playerVector[i]);
						if ( !bot )
							continue;

						if ( bot->GetHumanSpectatorUserID() != 0 )
							continue;

						// This bot is alive and not reserved, let's use this one instead.
						character = bot->GetCharacter();
						break;
					}
				}
			}
		}

		// Try to take over the specific bot/character
		if ( character != INVALID_SURVIVOR_CHARACTER && TryToTakeOverCharacter( data, character ) )
			return;

		// Unspecified survivor or unable to take over requested choice, try to take over a bot
		if ( NewPlayerFindAndPossessBot( data ) )
			return;

		// unable to find a bot, do we have room?
		if ( !IsTeamFull( TEAM_SURVIVOR, ALL_PLAYERS ) ) 
		{
			data.player->ChangeTeam( iTeam );
			return;
		}
		break;

	case TEAM_ZOMBIE:
		if ( !IsTeamFull( TEAM_ZOMBIE, HUMAN_ONLY ) ) // Won't have room if we are not in versus
		{
			data.player->ChangeTeam( iTeam );
			return;
		}
		break;
	}

	DevMsg( 1, "[TAKEOVER]: Failed to find a suitable team for %s(%d).\n", data.player->GetPlayerName(), data.player->GetUserID() );

	// Unable to find a suitable team for this player, you go to spectator
	data.player->ChangeTeam( TEAM_SPECTATOR );
}

//--------------------------------------------------------------------------------------------------------
// given a bot pointer and a newPlayer, take over the bot
void CDirector::NewPlayerPossessBot( DirectorNewPlayerType_t &data, SurvivorBot *bot )
{
	data.player->ChangeTeam( TEAM_SPECTATOR );
	data.player->State_Transition( STATE_OBSERVER_MODE );
	bot->SetHumanSpectator( data.player );
	data.player->SetObserverTarget( bot );
	if ( data.player->GetObserverMode() == OBS_MODE_ROAMING )
	{
		data.player->SetObserverMode( OBS_MODE_CHASE );
	}

	KeyValues *panelData = new KeyValues("data");
	panelData->SetInt( "character", bot->GetCharacter() );
	data.player->ShowViewPortPanel( PANEL_TAKEOVER_SURVIVOR_BAR, true, panelData );
	panelData->deleteThis();

	if ( CTerrorGameRules::HasPlayerControlledZombies() || !bot->IsAlive() || ( !bot->HasDoneOnLeavingCheckpoint() && !bot->IsIncapacitated() ) )
	{
		data.player->TakeOverBot();
	}
}


void CDirector::FullRestart()
{
	// All players are gone, let the server idle on the first map of the mission
	m_scenarioRestartReason = SCENARIO_RESTART;

	// Clear out all transitioned weapons/first aid/etc, since we'll be starting from scratch
	ResetTransitionedEntities();
	ResetTransitionedSurvivors();

	Restart();

	m_bInSecondHalfOfRound = false;
	GetScriptedEventManager()->ResetCustomFinaleRandomPrefix();

	GetVersusMode()->FullRestart();
	GetScavengeMode()->FullRestart();
}

//--------------------------------------------------------------------------------------------------------
class MissionAborted
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		player->OnMissionAborted();
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
class MissionLost
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		player->OnMissionLost();
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
/**
* Check for scenario restarts
*/

bool CDirector::GameModeHasRounds()
{
	return ( GetScavengeMode()->GameModeHasRoundsNonVirtual() || GetVersusMode()->GameModeHasRoundsNonVirtual() );
}

void CDirector::ExitScenario()
{
	if ( !GetVersusMode()->ExitScenarioNonVirtual() )
	{
		return;
	}
	m_scenarioRestartTimer.Invalidate();

	EndScenario( SCENARIO_WON_SHUTDOWN );
	FinishScenarioExit();
}

void CDirector::ClearTeamScores( bool bCampaign )
{
	if ( TerrorGameRules() )
	{
		TerrorGameRules()->ClearTeamScores( bCampaign );
	}
	ClearScavengeScores( bCampaign );
	GetVersusMode()->ClearTeamScoresNonVirtual( bCampaign );
}

void CDirector::ClearScavengeScores( bool bFullMatch )
{
	if ( TerrorGameRules() )
	{
		TerrorGameRules()->ClearScavengeScores( bFullMatch );
		TerrorGameRules()->ClearRoundDurations();
	}
}

bool CDirector::CheckConvarForcedRestart()
{
	if ( !mp_restartgame.GetBool() )
		return false;

	OnForcedRestart();
	mp_restartgame.SetValue( 0 );
	EndScenario( SCENARIO_RESTART );

	return true;
}

void CDirector::OnForcedRestart()
{
	m_scenarioElapsedTime.Start();
	m_previousScenarioElapsedTime = 0.0f;
	m_scenarioRestartTimer.Invalidate();
	ClearTeamScores( true );
	m_bInSecondHalfOfRound = false;
	m_bChangelevelOnRoundRestart = false;
}

void CDirector::StartRematchVote()
{
	m_rematchVoteInProgress = true;

	// Show the PZ end game panel
	CBaseEntity *pOuttro = gEntList.FindEntityByClassname( NULL, "env_outtro_stats" );
	if ( !pOuttro )
	{
		pOuttro = CBaseEntity::Create( "env_outtro_stats", vec3_origin, vec3_angle );
	}

	if ( pOuttro )
	{
		variant_t emptyVariant;
		pOuttro->AcceptInput( "PZEndGame", NULL, NULL, emptyVariant, 0 );
	}
	else
	{
		HideScoreboard();
		FinishScenarioExit();
	}
}

// Does a full reset for versus or survival to do a rematch (start the game over)
void CDirector::Rematch()
{
	m_scenarioElapsedTime.Start();
	m_previousScenarioElapsedTime = 0.0f;
	m_scenarioRestartTimer.Invalidate();
	ClearTeamScores( true );
	m_bInSecondHalfOfRound = false;
	m_bChangelevelOnRoundRestart = false;
	TerrorGameRules()->ResetRoundNumber();
	m_rematchVoteInProgress = false;

	// start the rematch
	if ( CTerrorGameRules::IsVersusMode() )
	{
		// Try to load the first map in the campaign,
		// regardless of where we started when we left the lobby
		const char *levelName = STRING(gpGlobals->mapname);

		if ( KeyValues *pFirstMap = CTerrorGameRules::GetMissionFirstMap() )
		{
			levelName = pFirstMap->GetString( "map", levelName );
		}

		TheDirector->RestartScenarioFromVote( levelName );
	}
	else
	{
		EndScenario( SCENARIO_REMATCH );
	}
}


void CDirector::RestartScenario()
{
	m_scenarioRestartTimer.Invalidate();
	Restart();
}

void CDirector::OnRestartMap()
{
	// When scavenging in coop or versus, clear the score at each round restart.
	// In scavenge, however, the scores need to persist across all rounds.
	if ( !CTerrorGameRules::IsScavengeMode() )
	{
		// clear items collected for the round
		ClearScavengeScores( false );
	}
	else
	{
		// In scavenge mode, clear the round times at the start of each full round
		if ( !InSecondHalfOfRound() && TerrorGameRules() )
		{
			TerrorGameRules()->ClearRoundDurations();
		}
	}
}

void CDirector::OnFinaleWon()
{
}

void CDirector::CheckForDeadPlayers( void )
{
	// KWD 9/16/10: This logic is needed for The Sacrifice finale when playing single-player,
	// because the escape sequence kills the player but we don't want the round to restart. This
	// logic should be safe for all cases, but I'm only checking in solo mode to reduce risk.
	if ( GetScriptedEventManager()->IsSacrificeFinale() && GetScriptedEventManager()->IsSacrificeFinaleWon() && CTerrorGameRules::IsSoloMode() )
		return;

	PlayerCounter allSurvivors( TEAM_SURVIVOR );
	ForEachPlayer( allSurvivors );

	// Don't include PZ bots when counting zombie players
	PlayerCounter allPlayerZombies( TEAM_ZOMBIE, -1, false );
	ForEachPlayer( allPlayerZombies );
	int allZombies = allPlayerZombies.GetCount();

	// At least one survivor needs to be standing to continue the game
	LiveSurvivorCounter available( LiveSurvivorCounter::SKIP_INCAPACITATED );
	ForEachPlayer( available );
	int availableSurvivors = available.GetCount();

	// Unless we're fielding an all-bot team, all humans dead/incap == game over
	if ( availableSurvivors && !IsAllBotGame() && !IsInTransition() )
	{
		// don't ignore incap for the humans - we're still in the game if there's a live bot to revive us...
		LiveSurvivorCounter livingHumanCounter( LiveSurvivorCounter::SKIP_BOTS);
		ForEachPlayer( livingHumanCounter );
		int livingHumans = livingHumanCounter.GetCount();

		// MIN ensures that if we have no standing survivors, OR no living human survivors, we're done for.
		if ( !IsAllBotSurvivorTeam() )
		{
			availableSurvivors = MIN( availableSurvivors, livingHumans );
		}

		if ( !availableSurvivors && !m_NewRoundTransitionPeriod.IsElapsed() )
		{
			// Still waiting for at least one human to connect
			return;
		}

		// If we have at least one available human player and at least one
		// player zombie, we can clear the transition timer since we now have a viable game
		if ( availableSurvivors && ( !CTerrorGameRules::HasPlayerControlledZombies() || allZombies > 0 ) && m_NewRoundTransitionPeriod.HasStarted() )
		{
			m_NewRoundTransitionPeriod.Invalidate();
		}
	}

	//In Versus mode we need both teams to have players before we consider ourselves active.
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		if ( m_NewRoundTransitionPeriod.IsElapsed() )
		{
			m_isScenarioActive = true;
		}
		else if ( IsAllBotSurvivorTeam() )
		{
			m_isScenarioActive = allPlayerZombies.GetCount() > 0;
		}
		else
		{
			m_isScenarioActive = ( allSurvivors.GetCount() > 0 && allPlayerZombies.GetCount() > 0 );
		}
	}
	else
	{
		m_isScenarioActive = ( allSurvivors.GetCount() > 0 );
	}

	bool bDevFakeScenarioValid = IsAllBotGame();
	if ( bDevFakeScenarioValid )
		m_isScenarioActive = true;

	// Check for end-scenario conditions
	m_bHumanSurvivorsHadConnected = m_bHumanSurvivorsHadConnected || ( availableSurvivors > 0 );
	m_bHumansHadConnected = m_bHumanSurvivorsHadConnected || ( allZombies > 0 );

	bool bSurvivorRequirementMet = allSurvivors.GetCount() && !availableSurvivors;
	bool bZombieRequirementMet = bDevFakeScenarioValid || !CTerrorGameRules::HasPlayerControlledZombies() || allZombies > 0;

	if ( m_isScenarioActive && ( m_bHumanSurvivorsHadConnected || IsAllBotSurvivorTeam() ) )
	{
		if ( bSurvivorRequirementMet && bZombieRequirementMet )
		{
			// Human survivors are all incapped or dead
			InitiateEndScenario();
			return;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void CDirector::SpawnAllScavengeItems( void )
{
	m_nScavengeItemsRemaining = GetScavengeMode()->SpawnAllScavengeItemsNonVirtual();
	if ( m_nScavengeItemsRemaining <= 0 )
	{
		// Count the number of scavenge item spawn in the map and make them spawn their item
		m_nScavengeItemsRemaining = 0;
		inputdata_t dummy;
		CBaseEntity *pEnt = NULL;
		while ( ( pEnt = gEntList.FindEntityByClassname( pEnt, "weapon_scavenge_item_spawn" ) ) != NULL )
		{
			CWeaponScavengeItemSpawn *pSpawn = assert_cast< CWeaponScavengeItemSpawn* >( pEnt );
			if ( pSpawn )
			{
				pSpawn->InputSpawnScavengeItem( dummy );
				++m_nScavengeItemsRemaining;
			}
		}
	}

	if ( TerrorGameRules() )
	{
		TerrorGameRules()->SetScavengeItemsRemaining( m_nScavengeItemsRemaining );

		if ( CTerrorGameRules::IsScavengeMode() )
		{
			TerrorGameRules()->SetScavengeItemsGoal( m_nScavengeItemsRemaining );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
// Count the number of transitioning players
class TransitioningPlayerCounter
{
public:
	TransitioningPlayerCounter( void )
	{
		m_count = 0;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsBot() )
			return true;

		if ( player->IsTransitioned() )
		{
			m_count++;
		}
		else if ( TheDirector->GetSessionManager()->m_fullyConnectedUserIDs.Find( player->GetUserID() ) == TheDirector->GetSessionManager()->m_fullyConnectedUserIDs.InvalidIndex() )
		{
			m_count++;
		}

		return true;
	}

	int m_count;
};

//--------------------------------------------------------------------------------------------------------
void CDirector::UpdateScenarioState( void )
{
	// Restart the scenario?
	if ( m_scenarioRestartTimer.HasStarted() )
	{
		// Survival mode
		if( m_bShowRoundEndScoreboard && m_scenarioRestartTimer.GetElapsedTime() > 1 )
		{
			if ( CTerrorGameRules::IsSurvivalMode() )
			{
				// Show the scoreboard after the new scores have been networked to the clients
				CShowViewportPanel showPanel( TEAM_ANY, PANEL_FULLSCREEN_SURVIVAL_SCORES, true );
				ForEachTerrorPlayer( showPanel );
			}
			else if ( CTerrorGameRules::IsScavengeMode() )
			{
				// Show the scoreboard after the new scores have been networked to the clients
				CShowViewportPanel showPanel( TEAM_ANY, PANEL_FULLSCREEN_SCAVENGE_SCORES, true );
				ForEachTerrorPlayer( showPanel );
			}
			else if ( TerrorGameRules()->IsChallengeModeActive() )
			{
				GetChallengeMode()->ShowRoundEndScoreboard();
			}
			m_bShowRoundEndScoreboard = false;
		}

		// Check if we should restart the scenario
		if ( m_scenarioRestartTimer.IsElapsed() )
		{
			m_scenarioRestartTimer.Invalidate();
			switch( GetScenarioRestartReason() )
			{
			case SCENARIO_VERSUS_LEVEL_RESTART:
				GetVersusMode()->RestartVersusLevelOnVote();
				break;
			case SCENARIO_VERSUS_FLIP:
			case SCENARIO_VERSUS_SHUTDOWN_SERVER:
				GetVersusMode()->RestartVsMode();
				break;

			case SCENARIO_SCAVENGE_FLIP:
			case SCENARIO_SCAVENGE_FLIP_TIED:
			case SCENARIO_SCAVENGE_SHUTDOWN_SERVER:
				GetScavengeMode()->RestartScavengeRound();
				break;

			case SCENARIO_SCAVENGE_MATCH_FINISHED:
				GetScavengeMode()->OnScavengeMatchFinished();
				break;

			case SCENARIO_SURVIVAL_RESTART:
			case SCENARIO_SURVIVAL_SHUTDOWN_VERSUS_MATCH:
				GetSurvivalMode()->RestartSurvivalRound();
				break;

			default:
				RestartScenario();
				break;
			}
		}
		return;
	}

	// If we're waiting for a rematch vote, don't update
	if ( m_rematchVoteInProgress )
	{
		return;
	}

	// Exit the scenario?
	if ( m_scenarioExitTimer.HasStarted() && m_scenarioExitTimer.IsElapsed() )
	{
		m_scenarioExitTimer.Invalidate();
		ExitScenario();
		return;
	}

	if ( CheckConvarForcedRestart() )
		return;

	if ( !m_scenarioCheckTimer.IsElapsed() )
		return;

	// Check if the scenario has ended
	m_scenarioCheckTimer.Start( 1.0f );

	GetVersusMode()->VersusUpdateScenarioState();

	// Check if the server is empty and needs to shut down
	if ( m_isScenarioActive && m_bHumansHadConnected && CTerrorGameRules::HasPlayerControlledZombies() && !IsAllBotGame() && m_NewRoundTransitionPeriod.IsElapsed() )
	{
		TransitioningPlayerCounter allTransitioners;
		ForEachTerrorPlayer( allTransitioners );
		if ( allTransitioners.m_count == 0 )
		{
			PlayerCounter allSurvivors( TEAM_SURVIVOR, -1, false );
			ForEachPlayer( allSurvivors );
			PlayerCounter allInfected( TEAM_ZOMBIE, -1, false );
			ForEachPlayer( allInfected );
			if ( ( allSurvivors.m_count == 0 && !IsAllBotSurvivorTeam() ) || allInfected.m_count == 0 )
			{
				EndScenario( CTerrorGameRules::IsVersusMode() ? SCENARIO_VERSUS_SHUTDOWN_SERVER : SCENARIO_SCAVENGE_SHUTDOWN_SERVER );
				return;
			}
		}
	}

	if ( IsFinaleWon() )
	{
		if ( GetScriptedEventManager()->IsGauntletFinale() )
		{
			EndLocalScript();
		}
		OnFinaleWon();
		return;
	}

	if ( CTerrorGameRules::IsScavengeMode() )
	{
		GetScavengeMode()->ScavengeUpdateScenarioState();
	}

	if ( !DirectorNoDeathCheck.GetBool() )
	{
		CheckForDeadPlayers();
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirector::IncrementScavengeTeamScore( int iTeam, CBaseEntity *pPourActivator )
{
	if ( CTerrorGameRules::IsScavengeMode() && !GetScavengeMode()->IsScavengeRoundActive() )
		return;

	if ( TerrorGameRules() )
	{
		TerrorGameRules()->IncrementScavengeTeamScore( iTeam );
	}
	// For now, send an output to the map so Ido can track it.
	OnIncrementTeamScore();
	GetScavengeMode()->IncrementScavengeTeamScoreNonVirtual( iTeam );

	m_hLastPourActivator = pPourActivator;
}

//--------------------------------------------------------------------------------------------------------
void CDirector::UpdateTestLoop()
{
	static float timeLastTransition = -999;
	static bool bInLoop;
	if ( director_test_loop.GetInt() == 3 )
	{
		const char *pMapRotation[] = 
		{
			"c1m1",
			"c1m2",
			"c1m3",
			"c1m4",
			"c2m1",
			"c2m2",
			"c2m3",
			"c2m4",
			"c2m5",
			"c3m1",
			"c3m2",
			"c3m3",
			"c3m4",
			"c4m1",
			"c4m2",
			"c4m3",
			"c4m4",
			"c4m5",
			"c5m1",
			"c5m2",
			"c5m3",
			"c5m4",
			"c5m5",
			"c6m1",
			"c6m2",
			"c6m3",
			"c7m1",
			"c7m2",
			"c7m3",
			"c8m1",
			"c8m2",
			"c8m3",
			"c8m4",
			"c8m5",
			"c9m1",
			"c9m2",
			"c10m1",
			"c10m2",
			"c10m3",
			"c10m4",
			"c10m5",
			"c11m1",
			"c11m2",
			"c11m3",
			"c11m4",
			"c11m5",
			"c12m1",
			"c12m2",
			"c12m3",
			"c12m4",
			"c12m5",
			"c13m1",
			"c13m2",
			"c13m3",
			"c13m4",
			"c1m1",
		};

		static int lastServerCount = -1;
		static float timeToChange = FLT_MAX;

		if ( lastServerCount != gpGlobals->serverCount )
		{
			lastServerCount = gpGlobals->serverCount;
			timeToChange = Plat_FloatTime() + 15.0;
		}

		if ( timeToChange < Plat_FloatTime() )
		{
			timeToChange = FLT_MAX;
			engine->ServerCommand( "mem_dump\n" );
			for ( int i = 0; i < ARRAYSIZE(pMapRotation) - 1; i++ )
			{	
				if ( V_strncmp( STRING(gpGlobals->mapname), pMapRotation[i], 4) == 0 )
				{
					engine->ServerCommand( CFmtStr( "changelevel %s\n", pMapRotation[i+1] ) );
				}
			}
		}
	}
	else if ( director_test_loop.GetBool() )
	{
		static char szLastMap[256] = { 0 };
		static int iNumRestarts;
		static float timeLastForcedSpectator;
		static int iSaferoomAttempts;

		if ( !bInLoop && Plat_FloatTime() - timeLastTransition > 20 )
		{
			engine->ServerCommand( "sb_all_bot_game 1\n" );
			engine->ServerCommand( "allow_all_bot_survivor_team 1\n" );
			engine->ServerCommand( "host_timescale 2.5\n" );
			engine->ServerCommand( "mem_test_every_n_seconds 30\n" );
			engine->ServerCommand( "think_limit 999\n" );
			engine->ServerCommand( "memorylog_tick 20\n" );
			engine->ServerCommand( "memorylog_mem_dump 1\n" );
			if ( director_test_loop.GetInt() > 1 )
			{
				engine->ServerCommand( "sv_logfile 0\n" );
				engine->ServerCommand( "log on\n" );
				engine->ServerCommand( "developer 2\n" );
			}
			else
			{
				engine->ServerCommand( "developer 1\n" );
			}

			timeLastForcedSpectator = -99;

			// Reset SurvivorBot behaviors to force legs to reinitiate 
			// movement since their initial behavior depends on the
			// sb_all_bot_game cvar we just changed above.
			for( int i=1; i<=gpGlobals->maxClients; ++i )
			{
				CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

				if ( player == NULL )
					continue;

				if ( FNullEnt( player->edict() ) )
					continue;

				if ( !player->IsPlayer() )
					continue;

				if ( !player->IsConnected() )
					continue;

				if ( player->GetTeamNumber() != TEAM_SURVIVOR )
					continue;

				if ( player->IsBot() )
				{
					SurvivorBot *bot = (SurvivorBot *)player;
					bot->GetIntentionInterface()->Reset();
				}
			}

			bInLoop = 1;
		}

		if ( V_strcmp( szLastMap, STRING(gpGlobals->mapname) ) != 0 )
		{
			timeLastTransition = Plat_FloatTime();
			timeLastForcedSpectator = timeLastTransition - 5;
			iSaferoomAttempts = 0;
			V_strncpy( szLastMap, STRING(gpGlobals->mapname), sizeof(szLastMap) );
		}

		if ( Plat_FloatTime() - timeLastForcedSpectator > 5 )
		{
			timeLastForcedSpectator = Plat_FloatTime();
			for( int i=1; i<=gpGlobals->maxClients; ++i )
			{
				CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

				if ( player == NULL )
					continue;

				if ( FNullEnt( player->edict() ) )
					continue;

				if ( !player->IsPlayer() )
					continue;

				if ( !player->IsConnected() )
					continue;

				if ( player->GetTeamNumber() != TEAM_SURVIVOR )
					continue;

				if ( player->IsBot() )
					continue;

				engine->ClientCommand( player->edict(), "jointeam spectator\n" );
			}
		}

		if ( Plat_FloatTime() - timeLastTransition > director_test_loop_time.GetFloat()*60.0f || m_scenarioExitTimer.HasStarted() )
		{
			timeLastTransition = Plat_FloatTime();
			timeLastForcedSpectator = FLT_MAX;
			engine->ServerCommand( "mem_dump\n" );

			struct NextMap_t
			{
				const char *pszFrom;
				const char *pszTo;
			};

			static NextMap_t loopOrder[] =
			{
				{ "c1m4_atrium",			"c2m1_highway"		},
				{ "c2m5_concert",			"c3m1_plankcountry"	},
				{ "c3m4_plantation",		"c4m1_milltown_a"	},
				{ "c4m5_milltown_escape",	"c5m1_waterfront"	},
				{ "c5m5_bridge",			"c6m1_riverbank"	},
				{ "c6m3_port",				"c7m1_docks"		},
				{ "c7m3_port",				"c8m1_apartment"	},
				{ "c8m5_rooftop",			"c9m1_alleys"		},
				{ "c9m2_lots",				"c10m1_caves"		},
				{ "c10m5_houseboat",		"c11m1_greenhouse"	},
				{ "c11m5_runway",			"c12m1_hilltop"		},
				{ "c12m5_cornfield",		"c13m1_alpinecreek"	},
				{ "c13m4_cutthroatcreek",	"c1m1_hotel"		},
			};

			bool bLastMapInCampaign = false;
			int i;
			for ( i = 0; i < ARRAYSIZE( loopOrder ); i++ )
			{
				if ( V_strcmp( loopOrder[i].pszFrom, STRING(gpGlobals->mapname) ) == 0 )
				{
					bLastMapInCampaign = true;
					break;
				}
			}

			if ( bLastMapInCampaign )
			{
				bInLoop = false;
				if ( director_test_loop_rotate_maps.GetBool() && iNumRestarts >= director_test_loop_restarts_before_rotate.GetInt() )
				{
					iNumRestarts = 0;

					const char *pszNextMap = loopOrder[0].pszTo;
					for ( i = 0; i < ARRAYSIZE( loopOrder ); i++ )
					{
						if ( V_strcmp( loopOrder[i].pszFrom, STRING(gpGlobals->mapname) ) == 0 )
						{
							pszNextMap = loopOrder[i].pszTo;
						}
					}

					engine->ServerCommand( CFmtStr( "map %s\n", pszNextMap ) );
				}
				else
				{
					iNumRestarts++;
					engine->ServerCommand( "mp_restartgame 1\n" );
				}
			}
			else
			{
				iSaferoomAttempts++;

				if ( iSaferoomAttempts > 1 )
				{
					Msg( "Survivors haven't closed the saferoom door?\n" );
					char szNextMap[5];
					V_strncpy( szNextMap, STRING( gpGlobals->mapname ), ARRAYSIZE( szNextMap ) );
					szNextMap[3]++;
					engine->ServerCommand( CFmtStr( "map %s\n", szNextMap ) );
				}
				else
				{
					engine->ServerCommand( "warp_all_survivors_to_checkpoint\n" );
				}
				V_strncpy( szLastMap, STRING(gpGlobals->mapname), sizeof(szLastMap) );
			}
		}
	}
	else if ( bInLoop )
	{
		bInLoop = false;
		timeLastTransition = -999;

		CBasePlayer *pPlayer = UTIL_GetListenServerHost();
		if ( pPlayer )
		{
			engine->ClientCommand( pPlayer->edict(), "jointeam survivor\n" );
		}
		engine->ServerCommand( "host_timescale 1\n" );
		engine->ServerCommand( "mem_test_every_n_seconds 0\n" );
		engine->ServerCommand( "sb_all_bot_game 0\n" );
		engine->ServerCommand( "allow_all_bot_survivor_team 0\n" );
		engine->ServerCommand( "sb_all_bot_game 0\n" );
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirector::CheckForSurvivorsLeavingSafeArea( void )
{
	// note when Survivors leave the initial spawn area or a checkpoint
	if ( !m_hasAnySurvivorLeftSafeArea || !m_haveAllSurvivorsLeftSafeArea )
	{
		SurvivorsInSafeArea survivors;
		ForEachPlayer( survivors );

		if ( survivors.m_numLeftSafeArea > 0 )
		{
			// a Survivor left the safe area
			if ( !m_hasAnySurvivorLeftSafeArea )
			{
				OnFirstSurvivorLeftSafeArea( survivors.m_unsafeSurvivors[0] );
			}

			if ( survivors.m_numInSafeArea == 0 && !m_haveAllSurvivorsLeftSafeArea )
			{
				m_haveAllSurvivorsLeftSafeArea = true;
				OnLastSurvivorLeftSafeArea();
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------

void CDirector::Update( void )
{
	VPROF_BUDGET( "Director::Update", "ZOMBIE" );
	MDLCACHE_CRITICAL_SECTION();

	{
		VPROF( "Director::Update - preamble");
		UpdateTestLoop();

		bool bRunUpdate = false;
		if ( GetSessionManager()->UpdateSession() )
		{
			if ( UpdateTransition() )
			{
				bRunUpdate = true;
			}
		}

		if ( DirectorDebug.GetBool() )
		{
			DrawDebug();
		}

		if( !bRunUpdate )
		{
			return;
		}

	}

	GetScriptedEventManager()->UpdateScriptedEvents();

	// terrorize the Survivors
	if ( !IsExternalArtBuild() )
	{
		VProfCode( UpdateMobSpawns() );

		// spawn specials
		if ( !CTerrorGameRules::HasPlayerControlledZombies() )
		{
			// all AI controlled specials
			VProfCode( UpdateSpecialSpawns() );
		}
		else
		{
			UpdateTankSpawns();

			// spawn human specials
			GhostIndividualSpawn spawn;
			ForEachTerrorPlayer( spawn );

			if ( !TheDirector->GetChallengeMode()->TankRun() && director_allow_infected_bots.GetBool() )
			{
				// Fill out the team with infected bots
				UpdateSpecialSpawns();
			}
		}
	}

	UpdateTempHealthDecayRate();

	// check for rescuable survivors
	VProfCode( CreateRescuableSurvivors() );

	VProfCode( GetItemManager()->UpdateItems() );
	VProfCode( GetMusicBanks()->UpdateMusic() );

	VProfCode( GetScriptedEventManager()->UpdatePanicEvents() );
	VProfCode( FadeOutQueuedEntities() );

	// keep a count of the number of special zombies active
	int oldTankCount = m_tankCount;
	m_tankCount = 0;
	m_specialZombieCount = 0;
	m_humanZombieCount = 0;
	for( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );

		if ( !player || !IsEntityValid( player ) )
			continue;

		if ( player->GetTeamNumber() == TEAM_ZOMBIE && ( player->IsAlive() || !player->IsBot() ) )
		{
			if ( player->IsA( ZOMBIE_TANK ) )
			{
				// only count ACTIVE Tanks
				INextBot *bot = player->MyNextBotPointer();
				if ( player->IsAlive() && ( !bot || !bot->GetBodyInterface()->IsArousal( IBody::NEUTRAL ) ) )
				{
					++m_tankCount;
				}
			}
			else if ( !player->IsA( ZOMBIE_WITCH ) )
			{
				++m_specialZombieCount;
			}

			if ( !player->IsBot() )
			{
				++m_humanZombieCount;
			}
		}			
	}

	// Tank became active - track where the lead survivor was
	if ( m_tankCount && !oldTankCount )
	{
		CTerrorPlayer *leader = GetTacticalServices()->GetHighestFlowSurvivor();
		m_tankFlowAnchor = ( leader ) ? leader->GetFlowDistance() : INVALID_FLOW;
	}

	if ( !IsExternalArtBuild() )
	{
		VProfCode( UpdateTempo() );
		GetVersusMode()->UpdateNonVirtual();
	}

	if ( m_haveAllSurvivorsLeftSafeArea )
	{
		// grow mob size over time

		// nothing attracts a crowd like a crowd - mob size grows exponentially
		m_maxMobGrowRate += gpGlobals->frametime * GetMobRechargeRate();		
		m_maxMobSize += gpGlobals->frametime * m_maxMobGrowRate;

		if ( m_maxMobSize > GetMobMaxSize() )
		{
			m_maxMobSize = GetMobMaxSize();
		}
	}

	// check to see if anyone needs an OnLeavingSpawn event
	DispatchSurvivorsLeavingSpawn leavingEvent;
	ForEachSurvivor( leavingEvent );

	// See if any or all survivors have left the safe area
	CheckForSurvivorsLeavingSafeArea();

	// check for scenario restarts
	VProfCode( UpdateScenarioState() );

	// track all active pipe bombs
	AuditActivePipeBombs();

	if ( m_flowCalculateTimer.HasStarted() )
	{
		if ( m_flowCalculateTimer.IsElapsed() )
		{
			// Determine the current span of survivors
			CalculateSurvivorSpan calcSurvivorSpan;
			ForEachSurvivor( calcSurvivorSpan );

			// Add it to our ring buffer of values
			m_fMinSurvivorFlow[m_iFlowTrackingIndex] = calcSurvivorSpan.GetMinFlow();
			m_fMaxSurvivorFlow[m_iFlowTrackingIndex] = calcSurvivorSpan.GetMaxFlow();
			m_iFlowTrackingIndex = (m_iFlowTrackingIndex + 1) % SURVIVOR_FLOW_TRACKING_GRANULARITY;

			// Update if we've passed past our previously maximum flow distance
			if ( calcSurvivorSpan.GetMaxFlow() > m_fFurthestSurvivorFlowDistance)
				m_fFurthestSurvivorFlowDistance = calcSurvivorSpan.GetMaxFlow();

			float m_fMinFurthestFlow = m_fMaxSurvivorFlow[0];  // of all the max-flow samples we've taken, this is the least far along
			float m_fMaxFurthestFlow = m_fMaxSurvivorFlow[0];  // of all the max-flow samples we've taken, this is the most far along

			// Determine the average span over the all the samples, and track the minimum and maximum recorded flows of the lead guy
			m_fAvgSurvivorSpan = 0.0f;
			for ( int i = 0; i < SURVIVOR_FLOW_TRACKING_GRANULARITY; i++ )
			{
				m_fAvgSurvivorSpan += m_fMaxSurvivorFlow[i] - m_fMinSurvivorFlow[i];

				if ( m_fMaxSurvivorFlow[i] < m_fMinFurthestFlow )
					m_fMinFurthestFlow = m_fMaxSurvivorFlow[i];
				if ( m_fMaxSurvivorFlow[i] > m_fMaxFurthestFlow )
					m_fMaxFurthestFlow = m_fMaxSurvivorFlow[i];
			}
			m_fAvgSurvivorSpan /= (float)SURVIVOR_FLOW_TRACKING_GRANULARITY;

			// Speed is how far the lead guy has gone over the sampled time interval
			m_fAvgSurvivorSpeed = ( m_fMaxFurthestFlow - m_fMinFurthestFlow ) / DirectorSurvivorMovementWindow.GetFloat();

			m_flowCalculateTimer.Start( DirectorSurvivorMovementWindow.GetFloat() / (float)SURVIVOR_FLOW_TRACKING_GRANULARITY );
		}
	}
	else
	{
		m_flowCalculateTimer.Start( DirectorSurvivorMovementWindow.GetFloat() / (float)SURVIVOR_FLOW_TRACKING_GRANULARITY );
	}

	VProfCode( GetScriptedEventManager()->UpdateGauntlet() );

	if ( m_ScriptUpdateTimer.HasStarted() )
	{
		if ( m_ScriptUpdateTimer.IsElapsed() )
		{
			for ( int i = CHALLENGE_SCRIPT; i >= BASE_SCRIPT; i-- )
			{
				if ( m_hScriptUpdateFuncs[i] )
				{
					VProfCode( m_Scripts[i].Call( m_hScriptUpdateFuncs[i] ) );
				}
			}
			m_ScriptUpdateTimer.Reset();
		}
	}
	else
	{
		m_ScriptUpdateTimer.Start( m_flScriptUpdateRate );  // Update the gauntlet script once a second
	}

	// cache info for respose rules
	VProfCode( m_SurvivorCachedInfoForResponseRules.Update() );

	if ( m_bSetIntroActor )
	{
		CLogicBranch *pBranch = dynamic_cast< CLogicBranch* >( gEntList.FindEntityByName( NULL, "branch_zoey" ) );
		if ( pBranch )
		{
			m_bSetIntroActor = false;
			m_iIntroActor = pBranch->GetLogicBranchState() ? SURVIVOR_TEENGIRL : SURVIVOR_BIKER;
		}
		else
		{
			m_bSetIntroActor = false;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
/**
* When tempo changes from BUILD_UP to SUSTAIN_PEAK - a Survivor is pegged
*/
void CDirector::OnTempoPeaked( void )
{
	TheTerrorNavMesh()->RemoveWanderersInActiveAreaSet();
}


//--------------------------------------------------------------------------------------------------------
static CGameString cameraFinaleWinStr( "camera_finale_win" );
static CGameString cameraFinaleStr( "camera_finale" );
static CGameString cameraFinaleLossStr( "camera_finale_loss" );

class FinaleLossSetup
{
public:
	FinaleLossSetup()
	{
		CBaseEntity *camEnt = gEntList.FindEntityByNameFast( NULL, cameraFinaleWinStr );
		if ( !camEnt )
			camEnt = gEntList.FindEntityByNameFast( NULL, cameraFinaleStr );

		if ( camEnt )
		{
			variant_t emptyVariant;
			camEnt->AcceptInput( "Enable", NULL, NULL, emptyVariant, 0 );
		}
	}

	bool operator()( CTerrorPlayer *player )
	{
		player->SetAbsVelocity( vec3_origin ); // help them not slide off
		player->EnableControl( false );

		player->ShowViewPortPanel( PANEL_SPECMENU, false );
		player->ShowViewPortPanel( PANEL_SPECGUI, false );
		player->ShowViewPortPanel( PANEL_SPAWNMODE_BAR, false );
		player->ShowViewPortPanel( "overview", false );

		CBaseEntity *camEnt = gEntList.FindEntityByNameFast( NULL, cameraFinaleLossStr );
		if ( !camEnt )
			camEnt = gEntList.FindEntityByNameFast( NULL, cameraFinaleStr );

		if ( camEnt )
		{
			player->m_Local.m_bDrawViewmodel = false;
			player->SetViewEntity( camEnt );
			player->m_Local.m_iHideHUD |= HIDEHUD_WEAPONSELECTION |
				HIDEHUD_FLASHLIGHT |
				HIDEHUD_HEALTH |
				HIDEHUD_PLAYERDEAD |
				HIDEHUD_NEEDSUIT |
				HIDEHUD_MISCSTATUS |
				HIDEHUD_CROSSHAIR |
				HIDEHUD_VEHICLE_CROSSHAIR |
				HIDEHUD_INVEHICLE;
		}

		if ( player->GetTeamNumber() == TEAM_ZOMBIE )
		{
			player->ReleaseTongueVictim();
		}

		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class MissionWonDone
{
public:
	MissionWonDone()
	{
	}
	bool operator () ( CTerrorPlayer *player )
	{
		player->GetMusic()->OnMissionWonDone();
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class DispatchPlayerReportFlush
{
public:
	DispatchPlayerReportFlush()
	{
	}
	bool operator () ( CTerrorPlayer *player )
	{
		AWARD_LOG( 1, UTIL_VarArgs("Player %d flushing Report on game end.\n", player->GetUserID() ) );
		player->OnGameOver();
		return true;
	}
};

//-----------------------------------------------------------------------------------------------------------------------------
class PrepareVersusPreChangelevel
{
public:
	PrepareVersusPreChangelevel( void )
	{
	}

	bool operator()( CTerrorPlayer *player )
	{
		player->ShowTransitionStats();
		player->AddFlag( FL_FROZEN );
		return true;
	}
};


#define SCENARIO_VICTORY_WAIT_TIME 7.0f
ConVar DirectorReportScreenDelay( "director_report_screen_delay", "10" );

void CDirector::OnEndScenario( EndScenarioGameEventInfo_t *pEventInfo )
{
	if ( GetChallengeMode()->OnEndScenarioNonVirtual( pEventInfo ) )
	{
		return;
	}
	if ( GetSurvivalMode()->OnEndScenarioNonVirtual( pEventInfo ) )
	{
		return;
	}
	switch ( pEventInfo->reason )
	{
	case SCENARIO_VERSUS_FLIP:
		{
			float flTime;
			if ( CTerrorGameRules::IsMissionFinalMap() && InSecondHalfOfRound() )
			{
				flTime = versus_round_restarttimer_finale.GetFloat();
			}
			else
			{
				flTime = versus_round_restarttimer.GetFloat();
			}

			m_scenarioRestartTimer.Start( flTime );
			pEventInfo->message = "#L4D_Scenario_Restart";
			break;
		}
	case SCENARIO_VERSUS_CHANGELEVEL:
		{
			// Move to the next map in the campaign
			if ( !CTerrorGameRules::GetMissionNextMap() )
			{
				StartRematchVote();
				break;
			}

			m_bChangelevelOnRoundRestart = true;
			PrepareVersusPreChangelevel save;
			ForEachTerrorPlayer( save );

			m_scenarioRestartTimer.Start( 4.0f );
			break;
		}
	case SCENARIO_VERSUS_LEVEL_RESTART:
		{
			// If we are NOT on the first map, then we want to trigger a transition stats loading screen
			if ( !IsFirstMapInScenario() )
			{
				PrepareVersusPreChangelevel save;
				ForEachTerrorPlayer( save );
			}
			
			m_scenarioRestartTimer.Start( versus_level_restart_delay.GetFloat() );
			break;
		}
	case SCENARIO_VERSUS_SHUTDOWN_SERVER:
	case SCENARIO_SCAVENGE_SHUTDOWN_SERVER:
		{
			PlayerCollector survivors( TEAM_ANY );
			ForEachPlayer( survivors );
			for ( int i=0; i<survivors.m_playerVector.Count(); ++i )
			{
				survivors.m_playerVector[i]->AddFlag( FL_FROZEN );
			}

			CShowViewportPanel showPanel( TEAM_ANY, PANEL_VS_SHUTTING_DOWN, true );
			ForEachTerrorPlayer( showPanel );

			m_scenarioRestartTimer.Start( 3.0 );
			break;
		}

	case SCENARIO_SCAVENGE_FLIP:
		{
			m_scenarioRestartTimer.Start( scavenge_round_restart_delay.GetFloat() );
			pEventInfo->message = "#L4D_Scenario_Restart";
			break;
		}
	case SCENARIO_SCAVENGE_FLIP_TIED:
		{
			m_scenarioRestartTimer.Start( scavenge_round_restart_delay_tied.GetFloat() );
			pEventInfo->message = "#L4D_Scenario_Restart";
			break;
		}
	case SCENARIO_SCAVENGE_CHANGELEVEL:
		{
			PrepareVersusPreChangelevel save;
			ForEachTerrorPlayer( save );

			m_scenarioRestartTimer.Start( 4.0f );
			break;
		}
	case SCENARIO_SCAVENGE_MATCH_FINISHED:
		{
			m_scenarioRestartTimer.Start( scavenge_match_finished_delay.GetFloat() );
			pEventInfo->message = "#L4D_Scenario_Restart";
			break;
		}

	case SCENARIO_REMATCH :
		{
			m_scenarioRestartTimer.Start( 1.0f );
			pEventInfo->message = "#L4D_Scenario_Restart";

			MissionAborted aborted;
			ForEachTerrorPlayer( aborted );
		}
		break;

	case SCENARIO_RESTART:
		{
			m_scenarioRestartTimer.Start( 1.0f );
			pEventInfo->message = "#L4D_Scenario_Restart";

			MissionAborted aborted;
			ForEachTerrorPlayer( aborted );

			if ( GameModeHasRounds() )
			{
				if ( !InSecondHalfOfRound() )
				{
					m_bInSecondHalfOfRound = true;
					m_bChangelevelOnRoundRestart = false;
				}
				else
				{
					m_bInSecondHalfOfRound = false;
				}
			}

			break;
		}

	case SCENARIO_DEMO_SHUTDOWN:
		{
			const color32_s clr = { 0, 0, 0, 255 };
			UTIL_ScreenFadeAll( clr, DEMO_EXIT_WAIT_TIME, 0, FFADE_OUT | FFADE_PURGE | FFADE_STAYOUT );

			m_scenarioRestartTimer.Invalidate();
			if ( !m_scenarioExitTimer.HasStarted() )
			{
				m_scenarioExitTimer.Start( DEMO_EXIT_WAIT_TIME );
			}
			break;
		}

	case SCENARIO_SURVIVORS_DEAD:
		// Start fade out
		{
			const color32_s clr = { 0,0,0,255 };
			UTIL_ScreenFadeAll( clr, SCENARIO_VICTORY_WAIT_TIME, 0, FFADE_OUT | FFADE_PURGE | FFADE_STAYOUT );
		}
		// FALL THROUGH

	case SCENARIO_PZS_WON:
		{
			if ( GetScriptedEventManager()->IsFinale() )
			{
				FinaleLossSetup setup;
				ForEachTerrorPlayer( setup );

				// Fire off a signal to the map that we've finished escaping
				CBaseEntity *trigger = gEntList.FindEntityByClassname( NULL, "trigger_finale" );
				if ( !trigger )
				{
					trigger = gEntList.FindEntityByClassname( NULL, "finale_trigger" );
				}

				if ( trigger )
				{
					variant_t emptyVariant;
					trigger->AcceptInput( "FinaleLost", NULL, NULL, emptyVariant, 0 );
				}
			}

			pEventInfo->winningTeam = TEAM_ZOMBIE;
			pEventInfo->message = "#L4D_Scenario_Survivors_Dead";

			m_previousScenarioElapsedTime += m_scenarioElapsedTime.GetElapsedTime();
			m_scenarioElapsedTime.Start();
			m_scenarioRestartTimer.Start( SCENARIO_VICTORY_WAIT_TIME );

			IGameEvent * event = gameeventmanager->CreateEvent( "mission_lost" );
			if ( event )
			{
				gameeventmanager->FireEvent( event );
			}

			AWARD_LOG( 1, "Director says game lost.\n" );
			MissionLost lost;
			ForEachTerrorPlayer( lost );

			++m_missionWipes;
			break;
		}

	case SCENARIO_WON_SHUTDOWN:
		{
			pEventInfo->winningTeam = TEAM_SURVIVOR;
			pEventInfo->message = "#L4D_Scenario_Finale_Won";
			break;
		}
	}
}

void CDirector::EndScenario( ScenarioRestartReason reason )
{
	// no sense ending the scenario twice in a row.
	if ( m_scenarioRestartTimer.HasStarted() )
		return;

	m_missionRunIDInPlay = -1;

	m_scenarioRestartReason = reason;

	EndScenarioGameEventInfo_t eventInfo( reason );

	OnEndScenario( &eventInfo );

	IGameEvent * event = gameeventmanager->CreateEvent( "round_end" );
	if ( event )
	{
		event->SetInt( "winner", eventInfo.winningTeam );
		event->SetInt( "reason", reason );
		event->SetString( "message", eventInfo.message );
		event->SetFloat( "time", eventInfo.flTime );
		gameeventmanager->FireEvent( event );
	}
}

void CDirector::InitiateEndScenario()
{
	if ( GetChallengeMode()->InitiateEndScenarioNonVirtual() )
	{
		return;
	}

	if ( GetScavengeMode()->InitiateEndScenarioNonVirtual() )
	{
		return;
	}

	if ( GetVersusMode()->InitiateEndScenarioNonVirtual() )
	{
		return;
	}

	if ( GetSurvivalMode()->InitiateEndScenarioNonVirtual() )
	{
		return;
	}

	if ( IsPressDemoMode() /* && GetMapNumber() != 0 */ ) // @TODO: Need UI support for the changelevel [8/28/2009 tom]
	{
		EndScenario( SCENARIO_DEMO_SHUTDOWN );
	}
	else
	{
		// Co-op and everyone is dead
		EndScenario( SCENARIO_SURVIVORS_DEAD );
	}
}

//-----------------------------------------------------------------------------
// Players voted to restart the mission
//-----------------------------------------------------------------------------
void CDirector::RestartScenarioFromVote( const char *pStartMapName )
{
	ClearTeamScores( true );

	// Check if the requested map is different from the current map
	char const *szCurrentMap = STRING( gpGlobals->mapname );
	if ( !pStartMapName )
		pStartMapName = szCurrentMap;

	if ( pStartMapName != szCurrentMap && Q_stricmp( pStartMapName, szCurrentMap ) )
	{
		// Clear any previous restart issues
		m_scenarioRestartReason = SCENARIO_RESTART;

		// Requested map is different from the current map, need to do a full restart
		DispatchPlayerReportFlush reportFlush;
		ForEachTerrorPlayer( reportFlush );

		UTIL_LogPrintf( "RestartScenarioFromVote - changing to map %s\n", pStartMapName );
		m_previousScenarioElapsedTime = 0.0f;
		m_scenarioElapsedTime.Start();
		Q_strncpy( m_originalMapName, pStartMapName, sizeof(m_originalMapName) );

		ClearTransitionedLandmarkName();

		// Go back to the beginning.
		OnBeginTransition( false );
		g_pGameRules->OnBeginChangeLevel( pStartMapName );
		DirectorChangelevel( pStartMapName, NULL );
	}
	else
	{
		// Restarting on the same map like survival or scavenge
		Q_strncpy( m_originalMapName, pStartMapName, sizeof( m_originalMapName ) );
		EndScenario( SCENARIO_RESTART );
	}
}

//-----------------------------------------------------------------------------
#define SCENARIO_EXIT_WAIT_TIME 2.f
void CDirector::StartScenarioExit( void )
{
	DevMsg( "Director::StartScenarioExit\n" );
	if ( !m_scenarioExitTimer.HasStarted() )
	{
		m_scenarioExitTimer.Start( SCENARIO_EXIT_WAIT_TIME );
	}
}

void CDirector::FinishScenarioExit( void )
{
	DevMsg( "Director::FinishScenarioExit\n" );
	DispatchPlayerReportFlush reportFlush;
	ForEachTerrorPlayer( reportFlush );

	GetChallengeMode()->ShutdownScriptedMode( SCRIPT_SHUTDOWN_EXIT_GAME );

	// Tell all clients to return to the lobby
	CReliableBroadcastRecipientFilter filter;
	UserMessageBegin( filter, "DisconnectToLobby" );
	MessageEnd();

	m_bPlayingOuttroStats = false;
}

//-----------------------------------------------------------------------------
CON_COMMAND_F( outtro_stats_done, "Fire an output when the outtro stats are finished", FCVAR_HIDDEN )
{
	bool bCreditsMap = FStrEq( STRING( gpGlobals->mapname ), "credits" );
	if ( !bCreditsMap && ( !CTerrorGameRules::IsGenericCooperativeMode() || !TheDirector->IsPlayingOuttroStatsCrawl() ) )
		return;

	// TODO: Start the timer when the first player reports. 
	// Track how many players have finished stats, when all players
	// have responded or the timer runs out, exit the scenario.
	MissionWonDone done;
	ForEachTerrorPlayer( done );

	TheDirector->StartScenarioExit();
}

//-----------------------------------------------------------------------------
bool CDirector::IsFirstMapInScenario( void ) const
{
	const char *levelName = STRING(gpGlobals->mapname);

	KeyValues *pFirstMap = CTerrorGameRules::GetMissionFirstMap();
	if ( pFirstMap )
	{
		return FStrEq( levelName, pFirstMap->GetString( "map", "" ) );
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
int CDirector::GetTotalElapsedMissionTime( void ) const
{
	return m_previousScenarioElapsedTime + m_scenarioElapsedTime.GetElapsedTime();
}


//--------------------------------------------------------------------------------------------------------
int CDirector::GetMissionWipes( void ) const
{
	return m_missionWipes;
}

//--------------------------------------------------------------------------------------------------------
void CDirector::DirectorChangelevel( const char *pNextMap, const char *pLandmark )
{	
	GetChallengeMode()->ShutdownScriptedMode( SCRIPT_SHUTDOWN_LEVEL_TRANSITION, pNextMap );
	engine->ChangeLevel( pNextMap, pLandmark );
}

//--------------------------------------------------------------------------------------------------------
class RestartCleanup
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		player->ClearZoomOwner();
		player->SetFOV( player, 0 );
		player->CleanupPlayerState();
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------

void CDirector::Restart( void )
{	
	// are we on the first map of the scenario, or loaded this map fresh
	bool bIsFirstMap = IsFirstMapInScenario() || !m_wasTransitioned;

	// restart the whole scenario unless the reason we're restarting is that the survivors died, in which case we just restart the current map
	// Also, Impossible difficulty *always* restarts the entire scenario
	bool bRestartScenario = ( m_scenarioRestartReason != SCENARIO_SURVIVORS_DEAD || sv_permawipe.GetBool() );

	if ( bRestartScenario )
	{
		DispatchPlayerReportFlush reportFlush;
		ForEachTerrorPlayer( reportFlush );
	}

	// stay on this map if this is the first map of the scenario, or if we're not restarting the whole scenario
	bool bStayOnThisMap = ( bIsFirstMap || !bRestartScenario || CTerrorGameRules::IsSurvivalMode() );

	HideScoreboard();
	PlayerCounter allHumans( TEAM_ANY, -1, false );
	ForEachPlayer( allHumans );
	bool bHasHumanPlayers = allHumans.m_count != 0;


	// Hide the generic message panel
	CShowViewportPanel hideInfoPanel( TEAM_ANY, PANEL_INFO_WINDOW, false );
	ForEachTerrorPlayer( hideInfoPanel );


	// Only do the versus logic (swapping teams, etc) if we actually have humans
	bool bSwapTeams = false;
	if ( bHasHumanPlayers && CTerrorGameRules::HasPlayerControlledZombies() )
	{
		bool bMoveToNextMap = false;
		bSwapTeams = true;

		if ( m_scenarioRestartReason == SCENARIO_REMATCH && !AreTeamsFlipped() )
		{
			bSwapTeams = false;
		}

		// Move to the next map once both teams have got to play
		if ( !m_bChangelevelOnRoundRestart )
		{
			bStayOnThisMap = true;
		}
		else
		{
			bMoveToNextMap = true;
		}

		if ( bMoveToNextMap == true )
		{
			if ( versus_winning_team_goes_last.GetBool() )
			{
				// we need to swap the teams, only if the winning team is now on the survivor side
				// that will result in them playing infected first in the next round

				// get the score of the current survivors and infected teams
				int iSurvivorScore = TerrorGameRules()->GetTeamScore( TerrorGameRules()->GetVersusTeamFor( TEAM_SURVIVOR ), true );
				int iInfectedScore = TerrorGameRules()->GetTeamScore( TerrorGameRules()->GetVersusTeamFor( TEAM_ZOMBIE ), true );

				// if the survivors are winning, don't swap the teams, they will play as survivors first in the next map			
				if ( iSurvivorScore > iInfectedScore )
				{
					bSwapTeams = false;
				}
			}
		}

		if ( m_scenarioRestartReason != SCENARIO_REMATCH && CTerrorGameRules::IsScavengeMode() )
		{
			// at the end of the round, the group that played first is now on the zombie team
			int iWinningTeam = TerrorGameRules()->GetWinningTeamNumber();

			// Losing team goes first, so if the survivor team lost then
			// don't swap so they'll play first in the next round.
			if ( iWinningTeam == TerrorGameRules()->GetVersusTeamFor( TEAM_ZOMBIE ) )
			{
				bSwapTeams = false;
			}
		}

		if ( bSwapTeams )
		{
			SwapTeams();
		}

		if ( bMoveToNextMap )
		{
			// Move to the next map in the campaign
			KeyValues *pNextChapterInfo = CTerrorGameRules::GetMissionNextMap();

			if ( pNextChapterInfo )
			{
				char const *nextMap = pNextChapterInfo->GetString( "map" );

				OnBeginTransition( false );
				g_pGameRules->OnBeginChangeLevel( nextMap );
				DirectorChangelevel( nextMap, NULL );
				return;
			}

			// Campaign finished. Return to lobby.
			FinishScenarioExit();
			return;
		}
	}

	// Under permawipe, we always return to the lobby as soon as everyone's dead.
	if ( sv_permawipe.GetBool() )
	{
		FinishScenarioExit();
		return;
	}

	/*
	if ( 0 && IsPressDemoMode() && m_scenarioRestartReason == SCENARIO_SURVIVORS_DEAD && GetMapNumber() == 0 )  // @TODO: Need UI support for the changelevel [8/28/2009 tom]
	{
	// Move to the next map in the campaign
	KeyValues *pNextChapterInfo = CTerrorGameRules::GetMissionNextMap();

	if ( pNextChapterInfo )
	{
	char const *nextMap = pNextChapterInfo->GetString( "map" );

	OnBeginTransition( false );
	g_pGameRules->OnBeginChangeLevel( nextMap );
	DirectorChangelevel( nextMap, NULL );
	return;
	}
	}*/	

	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		// Hide the fullscreen score panel
		CShowViewportPanel showPanel( TEAM_ANY, PANEL_FULLSCREEN_SURVIVAL_SCORES, false );
		ForEachTerrorPlayer( showPanel );

		// Make sure that we have more than 1 survivor on the team. This can happen if all but one human survivor is idle, and then
		// the last human leaves the game. The survival fails, and restarts. At the restart here, we catch the all idle and return to the lobby.
		PlayerCounter allSurvivors( TEAM_SURVIVOR, -1, false );
		ForEachPlayer( allSurvivors );
		if ( allSurvivors.GetCount() <= 0 && !IsAllBotGame() )
		{
			FinishScenarioExit();
			return;
		}
	}

	// Save off old landmark name, then clear it
	char landmarkName[MAX_MAP_NAME];
	V_strncpy( landmarkName, GetTransitionedLandmarkName(), sizeof( landmarkName ) );

	Vector landmarkPosition( vec3_origin );
	CBaseEntity *landmark = gEntList.FindEntityByName( NULL, landmarkName, NULL );
	if ( landmark )
	{
		landmarkPosition = landmark->GetAbsOrigin();
	}

	ClearTransitionedLandmarkName();

	RestartCleanup cleanup;
	ForEachTerrorPlayer( cleanup );

	char nextMap[MAX_MAP_NAME] = {0};

	if ( bStayOnThisMap )
	{
		// reset the map and start over on it without re-loading the map

		m_isMapRestart = true;

		if ( bRestartScenario )
		{
			UTIL_LogPrintf( "Staying on original map %s\n", m_originalMapName );
			m_wasTransitioned = false;
		}
		else
		{
			m_isTransitioning = true;
			m_wasTransitioned = true;			
		}

		m_isTransitionPause = true;

		GetChallengeMode()->ShutdownScriptedMode( bSwapTeams ? SCRIPT_SHUTDOWN_TEAM_SWAP : SCRIPT_SHUTDOWN_ROUND_RESTART );

		// Do not blindly run through the code path we normally would post map-load.  This causes extra work and can
		// cause subtle bugs.  Restart the round via the gamerules to reset the state of the map by deleting and
		// re-loading breakables, etc.  Then we just need to Reset the director.
		TerrorGameRules()->RestartRound();

		// FIXME: This is a redundant call, but removing it caused a bug late in L4D1 dev. 
		// Removing it again so this time we can fix the bug.
		//		Reset(); 

		m_isTransitioning = false;

		if ( !CTerrorGameRules::HasPlayerControlledZombies() )
		{
			// If we're restarting because all the survivors are dead, and this is not the first map in the campaign,
			// reload transition state so they start in the checkpoint in same state they were in when we loaded the level earlier
			if ( ( m_scenarioRestartReason == SCENARIO_SURVIVORS_DEAD ) && !bIsFirstMap )
			{
				PlayerCollector playerCollector( TEAM_SURVIVOR );
				ForEachPlayer( playerCollector );

				SetTransitionedLandmark( landmarkName, landmarkPosition );
				FOR_EACH_VEC( playerCollector.m_playerVector, iPlayer )
				{
					CTerrorPlayer *pPlayer = playerCollector.m_playerVector[iPlayer];
					// mark the player as having just transitioned into this level, so we will restore transition state for him
					pPlayer->SetTransitioned( true );
					// restore player state to be same as when we did the real map change into this level
					pPlayer->TransitionRestore();
				}

				// Restore the landmark name we used to get to this map, so GetInitialCheckpoint() is valid
				SetTransitionedLandmark( landmarkName, landmarkPosition );
				const Checkpoint *initialCheckpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
				if ( initialCheckpoint )
				{
					initialCheckpoint->RespawnSurvivors();
				}
			}

			if ( m_scenarioRestartReason == SCENARIO_PZS_WON || bIsFirstMap )
			{
				// We don't need to restore anything, the defaults will be better for the players.
				SetNeedToRestoreTransitionedEntities( false );
			}
			else
			{
				// restore weapon, health and ammo spawns that got transitioned over from the previous map
				SetNeedToRestoreTransitionedEntities( true );
			}

			RestoreTransitionedEntities();
		}

		OnRestartMap();
		GetScriptedEventManager()->OnRestartMap();
		m_isTransitionPause = false;
		m_isMapRestart = false;				
	}
	else
	{
		// Go back to the beginning.
		Q_strncpy( nextMap, m_originalMapName, sizeof(nextMap) );
		UTIL_LogPrintf( "Reloading original map %s\n", nextMap );

		OnBeginTransition( false );
		g_pGameRules->OnBeginChangeLevel( nextMap );
		DirectorChangelevel( nextMap, NULL );
	}
}

void CDirector::HideScoreboard() 
{
	GetChallengeMode()->HideScoreboardNonVirtual();
	GetVersusMode()->HideScoreboardNonVirtual();
	GetScavengeMode()->HideScoreboardNonVirtual();
}

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
class LineOfScrimmageReset
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		player->UpdateLineOfScrimmage();
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
void CDirector::RespawnPlayers( void )
{
	RespawnPlayer respawn;

	ForEachSurvivor( respawn );
	ForEachPlayerZombie( respawn );

	// Reset line of scrimmage for new PZs
	LineOfScrimmageReset scrimmageReset;
	ForEachTerrorPlayer( scrimmageReset );
}

void CDirector::ResetResponseRulesOnRoundStart( void ) RESTRICT
{
	extern void TerrorResetNoRepeatResponses();

	// reset any dialog context set "on the world"
	CBaseEntity * RESTRICT pTheWorld = CBaseEntity::Instance( INDEXENT( 0 ) );
	if ( pTheWorld )
	{
		pTheWorld->ClearAllContexts();
	}

	// reset any dialog contexts on func_orators
	for ( CBaseEntity * RESTRICT pOrator = gEntList.FindEntityByClassname( NULL, "func_orator" ) ; 
		pOrator ; 
		pOrator = gEntList.FindEntityByClassname( pOrator, "func_orator" ) )
	{
		pOrator->ClearAllContexts();
	}

	// clear the speech count for any info_remarkables
	CInfoRemarkable::tRemarkableList * RESTRICT pList = CInfoRemarkable::GetListOfAllThatIsRemarkable();
	for ( int i = pList->Head(); pList->IsValidIndex(i); i = pList->Next(i) )
	{
		CInfoRemarkable * RESTRICT remarkable = pList->Element(i);
		if ( remarkable )
		{
			remarkable->ResetCount();
		}
	}

	// reset any "norepeat" response rules so that they can be said again
	TerrorResetNoRepeatResponses();

	// clear out any pending "then" followups
	g_ResponseQueueManager.GetQueue()->Evacuate();

}

//--------------------------------------------------------------------------------------------------------
void CDirector::SwapTeams()
{
	return Named::CDirector_SwapTeams.Invoke( [&]() -> void
	{
	m_isUpdatingTeams = true;

	GetVersusMode()->SwapTeams();
	GetScavengeMode()->SwapTeams();

	// If we have survivor bots, CommitSuicide will turn the bots into spectators
	// and will turn any players spectating the bots into real players,
	// which can result in >4 survivors post swap. If we have spectating players
	// spectating bots, then take over the bot prior to counting survivors + zombies
	// to avoid this problem.
	CollectPlayersOnTeam collectSpectators( TEAM_SPECTATOR );
	ForEachPlayer( collectSpectators );
	for ( int i = 0; i < collectSpectators.m_count; ++i )
	{
		CTerrorPlayer *player = ToTerrorPlayer( collectSpectators.m_player[i] );
		if ( !player || !IsEntityValid( player ) )
			continue;
		CTerrorPlayer *pObservedTarget = ToTerrorPlayer( player->GetObserverTarget() );
		if ( !pObservedTarget || !pObservedTarget->IsBot() )
			continue;
		player->TakeOverBot();
	}

	// Swap the teams. We need to move everyone off survivor first, so that
	// players moved onto survivor team pick up the right characters.
	CollectPlayersOnTeam collectsurvivors( TEAM_SURVIVOR );
	ForEachPlayer( collectsurvivors );
	CollectPlayersOnTeam collectzombies( TEAM_ZOMBIE );
	ForEachPlayer( collectzombies );

	for( int i = 0; i < collectsurvivors.m_count; i++ )
	{
		CTerrorPlayer *player = ToTerrorPlayer( collectsurvivors.m_player[i] );
		if ( !player || !IsEntityValid( player ) )
			continue;

		player->CommitSuicide();
		if ( player->IsBot() )
		{
			Msg( "Switching Survivor Bot '%s' from team %d to SPECTATOR\n", player->GetPlayerName(), player->GetTeamNumber() );
			player->ChangeTeam( TEAM_SPECTATOR );
		}
		else
		{
			Msg( "Switching Survivor '%s' from team %d to ZOMBIE\n", player->GetPlayerName(), player->GetTeamNumber() );
			player->ChangeTeam( TEAM_ZOMBIE );
		}
		Msg( "   -> Player is now on team %d\n", player->GetTeamNumber() );
	}

	for( int i = 0; i < collectzombies.m_count; i++ )
	{
		CTerrorPlayer *player = ToTerrorPlayer( collectzombies.m_player[i] );
		if ( !player || !IsEntityValid( player ) || player->IsBot() )
			continue;

		{
			int iTeam = TEAM_UNASSIGNED;
			SurvivorCharacterType character = INVALID_SURVIVOR_CHARACTER;
			// Does this player have a desired team and survivor?
			KeyValues *pPlayerAvatarInfo = PlayerAvatarGet( player->edict() );
			PlayerAvatarUnpack( pPlayerAvatarInfo, iTeam, character );
			// If the desired character is available, take it
			// there should be no bots at this point
			if ( character != INVALID_SURVIVOR_CHARACTER && !CTerrorPlayer::GetPlayerByCharacter( character ) )
			{
				Msg( "Switching Zombie '%s' from team %d to SURVIVOR %s\n", player->GetPlayerName(), player->GetTeamNumber(), SurvivorCharacterName( character ) );
				player->SetDesiredCharacter( character );
			}
			else
			{
				Msg( "Switching Zombie '%s' from team %d to SURVIVOR\n", player->GetPlayerName(), player->GetTeamNumber() );
				player->SetDesiredCharacter( INVALID_SURVIVOR_CHARACTER );
			}
		}

		player->ChangeTeam( TEAM_SURVIVOR );
		Msg( "   -> Player is now on team %d\n", player->GetTeamNumber() );
	}

	// Fill out the survivor team with bots
	if ( !NoSurvivorBots() )
	{
		CTeam *survivors = GetGlobalTeam( TEAM_SURVIVOR );
		if ( survivors && survivors->GetNumPlayers() < NUM_SURVIVOR_CHARACTERS )
		{
			// add extra bots
			int botsToAdd = NUM_SURVIVOR_CHARACTERS - survivors->GetNumPlayers();
			for ( int i=0; i<botsToAdd; ++i )
			{
				AddSurvivorBot( INVALID_SURVIVOR_CHARACTER );
				Msg( "Adding a survivor bot to fill out Survivor team\n");
			}
		}
	}

	m_isUpdatingTeams = false;
	}, this );
}

//--------------------------------------------------------------------------------------------------------
void CDirector::OnChangeMissionVote( const char *missionName )
{
	KeyValues *pGameDetails = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	KeyValues::AutoDelete autodelete_pGameDetails( pGameDetails );

	if ( !pGameDetails )
		return;

	pGameDetails->SetString( "Game/campaign", missionName );
	pGameDetails->SetInt( "Game/chapter", 1 );

	KeyValues *pChapterInfo = g_pMatchExtL4D->GetMapInfo( pGameDetails );
	if ( !pChapterInfo )
		return;

	char const *startMap = pChapterInfo->GetString( "map" );
	if ( startMap && *startMap && engine->IsMapValid( startMap ) )
	{
		DispatchPlayerReportFlush reportFlush;
		ForEachTerrorPlayer( reportFlush );

		UTIL_LogPrintf( "change mission now vote - changing to %s (%s)\n", missionName, startMap );
		m_previousScenarioElapsedTime = 0.0f;
		m_scenarioElapsedTime.Start();
		Q_strncpy( m_originalMapName, startMap, sizeof(m_originalMapName) );

		ClearTransitionedLandmarkName();

		// CAB: Reset the scores when changing campaigns.
		ClearTeamScores( true );

		// Go back to the beginning.
		OnBeginTransition( false );
		g_pGameRules->OnBeginChangeLevel( startMap );
		DirectorChangelevel( startMap, NULL );
		return;
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirector::OnChangeChapterVote( char const *szNewBspName )
{
	if ( !engine->IsMapValid( szNewBspName ) )
		return;

	DispatchPlayerReportFlush reportFlush;
	ForEachTerrorPlayer( reportFlush );

	UTIL_LogPrintf( "change chapter now vote - changing to %s\n", szNewBspName );
	m_previousScenarioElapsedTime = 0.0f;
	m_scenarioElapsedTime.Start();
	Q_strncpy( m_originalMapName, szNewBspName, sizeof(m_originalMapName) );

	// Go back to the beginning.
	OnBeginTransition( false );
	g_pGameRules->OnBeginChangeLevel( szNewBspName );
	DirectorChangelevel( szNewBspName, NULL );
}

//--------------------------------------------------------------------------------------------------------
void CDirector::OnBeginChangeLevel( void )
{
#ifdef _DEMO
	if ( !CTerrorGameRules::GetMissionNextMap() )
	{
		// Campaign finished. Return to lobby.
		FinishScenarioExit();
		return;
	}
#endif

	m_pSessionManager->OnBeginChangeLevel();
	m_pItemManager->OnBeginChangeLevel();
}

//--------------------------------------------------------------------------------------------------------
static CBasePlayer *s_debugPlayer = NULL;
void AddDebugText( float x, float y, const char *text, int r, int g, int b, int a, float deltaT )
{
	UTIL_LogPrintf( "%3.2f: Director debug: %s.\n", gpGlobals->curtime, text );

	if ( s_debugPlayer )
	{
		UTIL_MessageText( s_debugPlayer, text );
	}
	else
	{
		NDebugOverlay::ScreenText( x, y, text, r, g, b, a, deltaT );
	}
}

void AddDebugTextLine( float x, float y, int line, const char *text, int r, int g, int b, int a, float deltaT )
{
	UTIL_LogPrintf( "%3.2f: Director debug: %s.\n", gpGlobals->curtime, text );

	if ( s_debugPlayer )
	{
		UTIL_MessageText( s_debugPlayer, text );
	}
	else
	{
		NDebugOverlay::ScreenTextLine( x, y, line, text, r, g, b, a, deltaT );
	}
}
//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( director_report, "Prints a snapshot of the director's state", FCVAR_CHEAT )
{
	s_debugPlayer = UTIL_GetCommandClient();
	if ( s_debugPlayer )
	{
		((CDirector *)TheDirector)->DrawDebug();
	}
	s_debugPlayer = NULL;
}


//--------------------------------------------------------------------------------------------------------
class DebugIntensity
{
public:
	DebugIntensity( int startingLine )
	{
		m_x = 0.01f;
		m_y = 0.0f;
		m_line = startingLine;

		AddDebugTextLine( m_x, m_y, m_line++, "SURVIVOR INTENSITY", 255, 255, 255, 255, 0.25f );

		m_firstPlayer = NULL;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->IsOnASurvivorTeam() )
		{
			float intensity = player->GetIntensity()->GetCurrent();
			const float deltaT = 0.25f;
			CFmtStr msg;

			if (intensity < 0.25f)
			{
				msg.sprintf( "  %s: %3.2f (MILD)", player->GetPlayerName(), intensity );
				AddDebugTextLine( m_x, m_y, m_line, msg, 0, 255, 0, 255, deltaT );
			}
			else if (intensity < 0.5f)
			{
				msg.sprintf( "  %s: %3.2f (MODERATE)", player->GetPlayerName(), intensity );
				AddDebugTextLine( m_x, m_y, m_line, msg, 255, 255, 0, 255, deltaT );
			}
			else if (intensity < 0.75f)
			{
				msg.sprintf( "  %s: %3.2f (HIGH)", player->GetPlayerName(), intensity );
				AddDebugTextLine( m_x, m_y, m_line, msg, 255, 128, 0, 255, deltaT );
			}
			else
			{
				msg.sprintf( "  %s: %3.2f (EXTREME)", player->GetPlayerName(), intensity );
				AddDebugTextLine( m_x, m_y, m_line, msg, 255, 0, 0, 255, deltaT );
			}

			m_line++;

			if (m_firstPlayer == NULL)
			{
				m_firstPlayer = player;
			}
		}

		return true;
	}

	float m_x, m_y;
	int m_line;
	CTerrorPlayer *m_firstPlayer;
};


void CDirector::DrawDebug( void )
{
	CFmtStr msg;
	const float deltaT = NDEBUG_PERSIST_TILL_NEXT_SERVER;

	int iLine = 6;

	iLine = GetScriptedEventManager()->DrawDebugNonVirtual( iLine );
	iLine = GetSurvivalMode()->DrawDebugNonVirtual( iLine );
	iLine = DrawDebug( iLine );

	iLine++;

	if ( !GetScriptedEventManager()->IsPanicEventActive() )
	{
		AddDebugTextLine( 0.01f, 0.0f, iLine++, "NORMAL MODE", 255, 255, 255, 255, deltaT );

		switch( m_tempoState )
		{
		case BUILD_UP:
			if (m_tempoTimer.IsElapsed())
			{
				msg.sprintf( "  tempo: BUILD_UP" );
			}
			else
			{
				msg.sprintf( "  tempo: BUILD_UP (%d seconds remaining)", (int)ceilf( m_tempoTimer.GetRemainingTime() ) );
			}
			AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
			break;

		case SUSTAIN_PEAK:
			msg.sprintf( "  tempo: SUSTAIN_PEAK (%d seconds remaining)", (int)ceilf( m_tempoTimer.GetRemainingTime() ) );
			AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
			break;

		case PEAK_FADE:
			msg.sprintf( "  tempo: PEAK_FADE (%3.2f max intensity)", GetMaximumIntensity() );
			AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
			break;

		case RELAX:
			msg.sprintf( "  tempo: RELAX (%d seconds remaining)", (int)ceilf( m_tempoTimer.GetRemainingTime() ) );
			AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
			break;
		}

		msg.sprintf( "  Total Population: %d", TheZombieManager->GetPopulationCounter() );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	}

	iLine = 24;

	// Go directly to NDebugOverlay for these because we don't want to dump to director_report
	NDebugOverlay::ScreenTextLine( 0.01f, 0.0f, iLine++, "MAP INFO", 255, 255, 255, 255, deltaT );
	msg.sprintf( "  Previous Elapsed time: %.0f", m_previousScenarioElapsedTime );
	NDebugOverlay::ScreenTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	msg.sprintf( "  Current Elapsed time: %.0f", m_scenarioElapsedTime.GetElapsedTime() );
	NDebugOverlay::ScreenTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	msg.sprintf( "  Original map was %s", m_originalMapName );
	NDebugOverlay::ScreenTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	msg.sprintf( "  Map number: %d", GetMapNumber() );
	NDebugOverlay::ScreenTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

	iLine = 30;

	AddDebugTextLine( 0.01f, 0.0f, iLine++, "COMMON INFECTED STATS", 255, 255, 255, 255, deltaT );

	if ( GetScriptedEventManager()->IsPanicEventActive() )
	{
		AddDebugTextLine( 0.01f, 0.0f, iLine++, "  Next mob size: N/A (in panic mode)", 255, 255, 0, 255, deltaT );
	}
	else
	{
		if ( m_mobSpawnTimer.HasStarted() )
		{
			msg.sprintf( "  Next mob size: %d (in %d seconds)", GetMobSize(), (int)ceilf( m_mobSpawnTimer.GetRemainingTime() ) );
			AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
		}
		else
		{
			msg.sprintf( "  Next mob size: %d", GetMobSize() );
			AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
		}
	}

	msg.sprintf( "  Population: %d (out of %d max)", GetTacticalServices()->GetCommonInfectedCount(), GetCommonInfectedLimit() );
	AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

	msg.sprintf( "  Pending count: %d", TheZombieManager->GetPendingMobCount() );
	AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

	if ( TheZombieManager->NumMobSpawnAreas() )
	{
		TerrorNavArea *mobSpawnAreas[4] = { NULL };
		for ( int i = 0; i < TheZombieManager->NumMobSpawnAreas() && i < ARRAYSIZE( mobSpawnAreas ); i++ )
		{
			mobSpawnAreas[i] = TheZombieManager->GetMobSpawnArea( i );
		}
		msg.sprintf( "  Spawn areas: #%d, #%d, #%d, #%d %s", 
			mobSpawnAreas[0] ? mobSpawnAreas[0]->GetID() : 0, 
			mobSpawnAreas[1] ? mobSpawnAreas[1]->GetID() : 0, 
			mobSpawnAreas[2] ? mobSpawnAreas[2]->GetID() : 0, 
			mobSpawnAreas[3] ? mobSpawnAreas[3]->GetID() : 0,
			( TheZombieManager->NumMobSpawnAreas() > 4 ) ? "more..." : "" );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	}
	else
	{
		AddDebugTextLine( 0.01f, 0.0f, iLine++, "No mob spawn areas", 255, 255, 0, 255, deltaT );
	}

	iLine = 36;

	iLine = GetSessionManager()->DrawDebug( iLine );

	AddDebugTextLine( 0.01f, 0.0f, iLine++, "SURVIVOR STATS", 255, 255, 255, 255, deltaT );

	if ( GetScriptedEventManager()->AreAllSurvivorsInBattlefield() )
	{
		AddDebugTextLine( 0.01f, 0.0f, iLine++, "  In a Battlefield Area", 255, 255, 0, 255, deltaT );
	}

	msg.sprintf( "  %s survivors have left the starting safe area", HasAnySurvivorLeftSafeArea() ? ( HaveAllSurvivorsLeftSafeArea() ? "All" : "Some") : "No" );
	AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

	msg.sprintf( "  %sIN COMBAT", IsAnySurvivorInCombat() ? "" : "NOT " );
	AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

	msg.sprintf( "  Flow span: %d", (int)m_fAvgSurvivorSpan );
	AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

	msg.sprintf( "  Furthest flow: %d", (int)m_fFurthestSurvivorFlowDistance );
	AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

	msg.sprintf( "  Flow/s: %d", (int)m_fAvgSurvivorSpeed );
	AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );

	iLine = 44;


	ZombieCounter counter;
	ForEachTerrorPlayer( counter );

	if ( TerrorGameRules() && TerrorGameRules()->IsChallengeModeActive() )
	{   // putting this on first line to make sure one of the other cases doesn't override us and think it knows better
		msg.sprintf( "SPECIALS (%d max) - being run by Challenge Mode", GetMaxPlayerZombies() );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 255, 255, deltaT );
	}
	else if ( !HasAnySurvivorLeftSafeArea() )
	{
		msg.sprintf( "SPECIALS (%d max) - Not spawning - all players still in safe area.", GetMaxPlayerZombies() );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 255, 255, deltaT );
	}
	else if ( IsTankInPlay() && !GetScriptedEventManager()->IsGauntletFinaleEscape() )
	{
		msg.sprintf( "SPECIALS (%d max) - Not spawning - tank in play.", GetMaxPlayerZombies() );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 255, 255, deltaT );
	}
	else if ( GetScriptedEventManager()->AreAllSurvivorsInBattlefield() && !GetScriptedEventManager()->IsPanicEventActive() && !GetScriptedEventManager()->IsCustomScriptedStageActive() && !GetScriptedEventManager()->IsGauntletFinale() )
	{
		msg.sprintf( "SPECIALS (%d max) - Not spawning - in battlefield with panic event cleared.", GetMaxPlayerZombies() );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 255, 255, deltaT );
	}
	else if ( AreAllSurvivorsInFinaleArea() && !GetScriptedEventManager()->IsFinale() )
	{
		msg.sprintf( "SPECIALS (%d max) - Not spawning - setting up for finale.", GetMaxPlayerZombies() );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 255, 255, deltaT );
	}
	else
	{
		msg.sprintf( "SPECIALS (%d max)", GetMaxPlayerZombies() );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 255, 255, deltaT );
	}

	int timeRemaining;

	int totalSpecials = 0;
	for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; i++ )
	{
		timeRemaining = MAX( 0, (int)ceilf( m_inhibitSpawnTimer[i].GetRemainingTime() ) );
		msg.sprintf( "  [%02ds] %d %sS", timeRemaining, counter.m_specialsCounts[i], ZombieClassName( IndexToSpecialType(i) ) );
		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
		totalSpecials += counter.m_specialsCounts[i];
	}

	int green = 255;
	int blue = 255;
	if ( totalSpecials > GetMaxPlayerZombies() )
	{
		green = blue = 0;
	}
	msg.sprintf( "  Total Specials %d", totalSpecials );
	AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, green, blue, 255, deltaT );


	for ( int i = 0; i < MAX( GetMaxPlayerZombies(), 3 ) && i < m_specialSlots.Count(); i++ )
	{
		timeRemaining = MAX( 0, (int)ceilf( m_specialSlots[i].GetRemainingTime() ) );
		if ( timeRemaining == 0 )
			msg.sprintf( "  Slot #%d: Slot available.", i );
		else if ( timeRemaining < 600  )
			msg.sprintf( "  Slot #%d: %d seconds remaining for respawn.", i, timeRemaining );
		else
			msg.sprintf( "  Slot #%d: Currently active.", i );

		AddDebugTextLine( 0.01f, 0.0f, iLine++, msg, 255, 255, 0, 255, deltaT );
	}

	iLine = 52 + MAX( GetMaxPlayerZombies(), 3 );

	DebugIntensity debugI(iLine);
	ForEachTerrorPlayer( debugI );

	for ( int i=0; i<m_forbiddenTargets.Count(); ++i )
	{
		CBaseEntity *target = m_forbiddenTargets[i];
		Assert( target );
		if ( !target )
		{
			continue;
		}

		NDebugOverlay::EntityBounds( target, 255, 0, 0, 10, deltaT );
		NDebugOverlay::EntityText( target->entindex(), 0, "FORBIDDEN TARGET", deltaT );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::IsFinale( void ) const
{
	return GetScriptedEventManager()->IsFinale();
}

void CDirector::OnFinaleStarted( FinaleType_t finaleType )
{
	// set up the escape vehicle
	m_escapeState = ESCAPE_NOT_STARTED;
	GetScriptedEventManager()->OnFinaleStarted( finaleType );
}

int CDirector::GetFinaleTankLimit() 
{ 
	// Only one tank allowed on Easy
	if ( GetDifficulty() == DIFFICULTY_EASY )
		return 1;

	return GetVersusMode()->GetFinaleTankLimit(); 
}


bool CDirector::ShouldReselectCustomFinale()
{
	return ( !InSecondHalfOfRound() );
}

//--------------------------------------------------------------------------------------------------------
/**
* Return true if all finale generators are DONE and all zombies are dead	
*/
bool CDirector::IsFinaleWon( void ) const
{
	if ( !GetScriptedEventManager()->IsFinale() )
	{
		return false;
	}

	// survivors win if they escape
	return m_escapeState == ESCAPE_VEHICLE_ESCAPED;
}

//--------------------------------------------------------------------------------------------------------
/**
* Return true if the rescue vehicle is escaping
*/
bool CDirector::IsFinaleEscapeInProgress( void ) const
{
	if ( !GetScriptedEventManager()->IsFinale() )
	{
		return false;
	}

	// survivors win if they escape
	return m_escapeState == ESCAPE_VEHICLE_LEAVING;
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::IsFinaleVehicleReady( void ) const
{
	return GetScriptedEventManager()->IsFinale() && m_escapeState == ESCAPE_VEHICLE_WAITING && !IsMissionOver();
}


//--------------------------------------------------------------------------------------------------------
void CDirector::OnFinaleEscapeStarted( void )
{
	IGameEvent *event = gameeventmanager->CreateEvent( "finale_vehicle_incoming" );
	if ( event )
	{
		const char *pCampaign = "";
		KeyValues *pMissionInfo = TerrorGameRules()->GetMissionInfo();
		if ( pMissionInfo )
		{
			pCampaign = pMissionInfo->GetString( "Name" );
		}

		event->SetString( "campaign", pCampaign );
		gameeventmanager->FireEvent( event );
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirector::OnFinaleEscapeVehicleReady( void )
{
	m_escapeState = ESCAPE_VEHICLE_WAITING;

	GetScriptedEventManager()->OnRescueVehicleReady();

	IGameEvent *event = gameeventmanager->CreateEvent( "finale_vehicle_ready" );
	if ( event )
	{
		const char *pCampaign = "";
		KeyValues *pMissionInfo = TerrorGameRules()->GetMissionInfo();
		if ( pMissionInfo )
		{
			pCampaign = pMissionInfo->GetString( "Name" );
		}

		event->SetString( "campaign", pCampaign );
		gameeventmanager->FireEvent( event );
	}
}

//--------------------------------------------------------------------------------------------------------
typedef CSurvivorPosition * SurvivorPositionPtr;
int PositionSort( const SurvivorPositionPtr *pos1, const SurvivorPositionPtr *pos2 )
{
	return (*pos1)->GetOrderNumber() > (*pos2)->GetOrderNumber();
}


//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void CDirector::OnForceSurvivorPositions( const CUtlVector< CTerrorPlayer * > &survivors )
{
	return Named::CDirector_OnForceSurvivorPositions.Invoke( [&]() -> void
	{
	CUtlVector< CSurvivorPosition * > forcedPositions;
	CUtlVector< CSurvivorPosition * > unforcedPositions;
	CBaseEntity *entity = NULL;
	while( (entity = gEntList.FindEntityByClassname( entity, "info_survivor_position" )) != NULL )
	{
		CSurvivorPosition *position = dynamic_cast< CSurvivorPosition * >(entity);
		if ( position )
		{
			// Check if we should put a specific survivor here
			if ( position->GetSurvivorName() )
			{
				forcedPositions.AddToTail( position );
			}
			else
			{
				unforcedPositions.AddToTail( position );
			}
		}
	}

	unforcedPositions.Sort( &PositionSort );

	int unforcedIndex = 0;
	for ( int survivorIndex = 0; survivorIndex < survivors.Count(); ++survivorIndex )
	{
		CTerrorPlayer *pSurvivor = survivors[survivorIndex];
		const char *pSurvivorName = pSurvivor->GetCharacterDisplayName();

		// Fill the forced positions first, then fall back to any open positions
		bool bPlaced = false;
		for ( int forcedIndex = 0; forcedIndex < forcedPositions.Count(); ++forcedIndex )
		{
			if ( !Q_stricmp( pSurvivorName, forcedPositions[forcedIndex]->GetSurvivorName() ) )
			{
				pSurvivor->SetPlayerPositionEntity( forcedPositions[forcedIndex] );

				// Start up any custom animation sequences for the intro
				if ( forcedPositions[forcedIndex]->GetSurvivorIntroSequence() )
				{
					int nSeq = LookupSequence( pSurvivor->GetModelPtr(), forcedPositions[forcedIndex]->GetSurvivorIntroSequence() );
					if ( nSeq != -1 )
					{
						pSurvivor->GetPlayerAnimState()->SetCustomSequence( nSeq );
						pSurvivor->SetAbsAngles( forcedPositions[forcedIndex]->GetAbsAngles() );
					}
				}
				else if ( forcedPositions[forcedIndex]->GetSurvivorConcept() )
				{
					// play this response rules concept
					pSurvivor->SpeakIfAllowed( forcedPositions[forcedIndex]->GetSurvivorConcept(), SPEECH_PRIORITY_UNINTERRUPTABLE );
				}

				bPlaced = true;
			}
		}

		if ( !bPlaced && unforcedIndex < unforcedPositions.Count() )
		{
			pSurvivor->SetPlayerPositionEntity( unforcedPositions[unforcedIndex] );
			++unforcedIndex;
		}
	}

	if ( CTerrorGameRules::IsScavengeMode() )
	{
		// Now that the players have been moved into position, warp the ghosts nearby
		PlayerCollector playerCollector( TEAM_ZOMBIE, PlayerCollector::GHOST );
		ForEachPlayer( playerCollector );

		FOR_EACH_VEC( playerCollector.m_playerVector, iPlayer )
		{
			CTerrorPlayer *pPlayer = playerCollector.m_playerVector[iPlayer];
			if ( pPlayer->IsGhost() )
			{
				pPlayer->WarpGhostToInitialPosition();
			}
		}
	}
	}, this, survivors );
}


//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void CDirector::OnReleaseSurvivorPositions( const CUtlVector< CTerrorPlayer * > &survivors )
{
	return Named::CDirector_OnReleaseSurvivorPositions.Invoke( [&]() -> void
	{
	for ( int survivorIndex = 0; survivorIndex < survivors.Count(); ++survivorIndex )
	{
		survivors[survivorIndex]->SetPlayerPositionEntity( NULL );
	}
	}, this, survivors );
}


//--------------------------------------------------------------------------------------------------------
class ClearDSP
{
public:
	ClearDSP( void)
	{
	}

	bool operator()( CTerrorPlayer *survivor )
	{
		survivor->GetMusic()->ClearDeathDSP();
		return true;
	}
};
//--------------------------------------------------------------------------------------------------------
void CDirector::OnFinaleEscapeForceSurvivorPositions( const CUtlVector< CTerrorPlayer * > &survivors )
{
	GetChallengeMode()->OnFinaleEscapeForceSurvivorPositions( survivors );

	// Need to clear any dead survivors dsp so they can hear the ending.
	ClearDSP clearDsp;
	ForEachSurvivor(clearDsp);

	// Once everyone has made it out, we force their positions for the dramatic escaping and driving/flying away
	m_escapeState = ESCAPE_VEHICLE_LEAVING;

	IGameEvent * event = gameeventmanager->CreateEvent( "finale_vehicle_leaving" );
	if ( event )
	{
		int iNumSurvivorsOnVehicle = 0;

		FOR_EACH_VEC( survivors, i)
		{
			if ( survivors[i]->IsAlive() && !survivors[i]->IsIncapacitated() )
			{
				++iNumSurvivorsOnVehicle;
			}
		}

		event->SetInt( "survivorcount", iNumSurvivorsOnVehicle );
		gameeventmanager->FireEvent( event );
	}

	// Tell gamerules the list of players that made it onto the rescue vehicle. Others will be considered dead for scoring
	TerrorGameRules()->OnFinaleEscape( survivors );

	OnForceSurvivorPositions( survivors );
}


//--------------------------------------------------------------------------------------------------------
void CDirector::OnFinaleEscapeFinished( void )
{
	if ( GetScriptedEventManager()->IsFinale() || GetChallengeMode()->IsChallengeModeActive() )
	{
		m_escapeState = ESCAPE_VEHICLE_ESCAPED;

		// Fire off a signal to the map that we've finished escaping
		CBaseEntity *trigger = gEntList.FindEntityByClassname( NULL, "trigger_finale" );
		if ( !trigger )
		{
			trigger = gEntList.FindEntityByClassname( NULL, "finale_trigger" );
		}

		if ( trigger )
		{
			variant_t emptyVariant;
			trigger->AcceptInput( "FinaleWon", NULL, NULL, emptyVariant, 0 );
		}

		// Notify everyone of the win
		IGameEvent * event = gameeventmanager->CreateEvent( "finale_win" );
		if ( event )
		{
			event->SetString( "map_name", STRING( gpGlobals->mapname ) );
			event->SetInt( "difficulty", GetDifficulty() );
			gameeventmanager->FireEvent( event );
		}

		AWARD_LOG( 1, "Director says game WON.\n" );
		MissionWon won;
		ForEachTerrorPlayer( won );

		if ( !ShouldShowCredits() || !GetVersusMode()->ShouldShowCreditsNonVirtual() )
		{
			StartScenarioExit();
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirector::OnFinalePause( void )
{
	if ( GetScriptedEventManager()->IsFinale() )
	{
		UTIL_LogPrintf( "%3.2f: Director::OnFinalePause\n", gpGlobals->curtime );

		// Fire off a signal to the map that we're between stages
		CBaseEntity *trigger = gEntList.FindEntityByClassname( NULL, "trigger_finale" );
		if ( !trigger )
		{
			trigger = gEntList.FindEntityByClassname( NULL, "finale_trigger" );
		}

		if ( trigger )
		{
			variant_t emptyVariant;
			trigger->AcceptInput( "FinalePause", NULL, NULL, emptyVariant, 0 );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
* is there a Tank thumping around and has a survivor cut and run?
*/
bool CDirector::IsAnySurvivorBypassingTank( void ) const
{
	if ( !IsTankInPlay() )
		return false;

	CTerrorPlayer *leader = GetTacticalServices()->GetHighestFlowSurvivor();

	if ( leader && m_tankFlowAnchor != INVALID_FLOW && ( leader->GetFlowDistance() > m_tankFlowAnchor + DirectorTankBypassMaxFlowTravel.GetFloat() ) )
	{
		return true;
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
/**
* Return true if a new mob rush can be started
*/
bool CDirector::IsMobRushAllowed( void ) const
{
	return (GetScriptedEventManager()->IsFinale() || !IsTempoRelaxing()) && !IsInCommentaryMode();
}


//--------------------------------------------------------------------------------------------------------
/**
* Return true if wandering zombies can spawn right now
*/
bool CDirector::AreWanderersAllowed( void ) const
{
	bool gameModeResult;
	if ( GetScavengeMode()->AreWanderersAllowed( &gameModeResult ) )
	{
		return gameModeResult;
	}

	if( GetScriptValue( "AlwaysAllowWanderers", director_always_allow_wanderers.GetBool() ) )
	{
		return true;
	}

	// If survivors are fleeing the tank, game on!
	if ( IsTankInPlay() && IsAnySurvivorBypassingTank() )
		return true;

	if ( IsTempoRelaxing() )
	{
		// only allow wanderers if the team has cooled down a bit
		float threshold = const_cast<CDirector *>(this)->GetIntensityRelaxAllowWanderersThreshold();
		return ( GetMaximumIntensity() < threshold );
	}

	// wanderers always allowed during non-relax periods
	return true;
}


//--------------------------------------------------------------------------------------------------------
int CDirector::GetNumReservedWanderers( void ) const
{
	return m_nNumReservedWanderers;
}


//--------------------------------------------------------------------------------------------------------
int CDirector::GetDesiredNumReservedWanderers( void ) const
{
	return (int)GetScriptValue( "NumReservedWanderers", director_num_reserved_wanderers.GetInt() );
}


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when a new mob rush is started
*/
void CDirector::OnMobRushStart( void )
{
	return Named::CDirector_OnMobRushStart.Invoke( [&]() -> void
	{
	// mob just spawned, drop mob size down to minimum
	m_maxMobSize = GetMobMinSize();
	m_maxMobGrowRate = 0.0f;

	// reset mob timer (IT mobs count as mobs)
	float fl = RandomFloat( GetMobSpawnMinInterval(), GetMobSpawnMaxInterval() );
	m_mobSpawnTimer.Start( fl );

#ifdef L4D2_USE_AMBIENT_MOBS
	// Reset the ambient mob timer, too
	m_ambientMobSpawnTimer.Start( RandomFloat( z_ambient_mob_min_time.GetFloat(), z_ambient_mob_max_time.GetFloat() ) );
#endif//L4D2_USE_AMBIENT_MOBS
	}, this );
}


//--------------------------------------------------------------------------------------------------------
/**
* Return maximum allowed number of specials
*/
int CDirector::GetMaxPlayerZombies( void ) const
{
	int gameModeMax;
	if ( GetChallengeMode()->GetMaxPlayerZombies( &gameModeMax ) )
	{
		return gameModeMax;
	}
	if ( GetSurvivalMode()->GetMaxPlayerZombies( &gameModeMax ) )
	{
		return gameModeMax;
	}
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		return ZombieMaxPlayerZombies.GetInt();
	}

	const int mapCount = 5;
	static int limits[DIFFICULTY_MAX][mapCount] =
	{
		{ 1, 1, 1, 2, 2 },
		{ 1, 2, 2, 3, 3 },
		{ 1, 2, 3, 3, 3 },
		{ 3, 3, 3, 3, 3 },
	};

	int mapNumber = GetMapArcValue();
	gameModeMax = limits[GetDifficulty()][clamp( mapNumber, 0, mapCount-1 )];

	// Let the script override
	gameModeMax = GetScriptValue( "MaxSpecials", gameModeMax );

	return gameModeMax;
}

//--------------------------------------------------------------------------------------------------------
/**
* Return time since this kind of special zombie was last killed by a Survivor
*/
float CDirector::GetTimeSinceSpecialZombieKilled( ZombieClassType zombieClass ) const
{
	return m_timeSinceSpecialKilled[ zombieClass ].GetElapsedTime();
}


//--------------------------------------------------------------------------------------------------------
/**
* Return true if a zombie of given class can be spawned
*/
int CDirector::GetBaseSpecialLimit( ZombieClassType zombieClass ) const
{
	int gameModeLimit;
	if ( GetChallengeMode()->GetBaseSpecialLimit( zombieClass, &gameModeLimit ) )
	{
		return gameModeLimit;
	}

	if ( GetSurvivalMode()->GetBaseSpecialLimit( zombieClass, &gameModeLimit ) )
	{
		return gameModeLimit;
	}

	static ConVar *specialLimitConVars[] = 
	{
		&z_smoker_limit,
		&z_boomer_limit,
		&z_hunter_limit,
		&z_spitter_limit,
		&z_jockey_limit,
		&z_charger_limit,
	};

	COMPILE_TIME_ASSERT( ARRAYSIZE(specialLimitConVars) == NUM_SPECIAL_ZOMBIES );

	return specialLimitConVars[SpecialTypeToIndex( zombieClass )]->GetInt();
}

//--------------------------------------------------------------------------------------------------------
int CDirector::GetDominatorLimit( void ) const
{
	// Default is two dominators
	return GetScriptValue( "DominatorLimit", 2 );
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::IsClassAllowed( ZombieClassType zombieClass ) const
{
	if ( zombieClass == ZOMBIE_NORMAL )
	{
		// the common horde is always allowed
		return true;
	}

	// Respect boss prohibition
	if ( ( zombieClass == ZOMBIE_TANK || zombieClass == ZOMBIE_WITCH ) && AreBossesProhibited() )
	{
		return false;
	}

	if ( CTerrorGameRules::IsSurvivalMode() && zombieClass == ZOMBIE_WITCH )
	{
		return false;
	}

	if ( IsSpecialType( zombieClass ) )
	{
		static char *specialLimitScriptEntries[] = 
		{
			"SmokerLimit",
			"BoomerLimit",
			"HunterLimit",
			"SpitterLimit",
			"JockeyLimit",
			"ChargerLimit",
		};
		static char *specialTotalScriptEntries[] = 
		{
			"TotalSmokers",
			"TotalBoomers",
			"TotalHunters",
			"TotalSpitters",
			"TotalJockeys",
			"TotalChargers",
		};

		COMPILE_TIME_ASSERT( ARRAYSIZE(specialLimitScriptEntries) == NUM_SPECIAL_ZOMBIES );

		int iClass = SpecialTypeToIndex( zombieClass );
		int iLimit = GetBaseSpecialLimit( zombieClass );

		// Let the script override
		iLimit = GetScriptValue( specialLimitScriptEntries[iClass], iLimit );

		if ( !iLimit )
		{
			return false;
		}

		if ( GetChallengeMode()->IsChallengeModeActive() )
		{
			int iTotal = 0;
			iTotal = GetScriptValue( specialTotalScriptEntries[iClass], iTotal);
			if ( iTotal && TheZombieManager->GetSpecialsSpawnedThisWave(iClass) >= iTotal )
			{
				return false;
			}
		}

		// count current population of each zombie class
		ZombieCounter counter;
		ForEachTerrorPlayer( counter );

		// Protect against 4 dominators
		static bool isDominator[] =
		{
			true,
			false,
			true,
			false,
			true,
			true,
		};
		COMPILE_TIME_ASSERT( ARRAYSIZE(isDominator) == NUM_SPECIAL_ZOMBIES );

		if ( isDominator[iClass] )
		{
			int numDominators = 0;
			for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; i++ )
			{
				if ( isDominator[i] && counter.m_specialsCounts[i] > 0 )
				{
					numDominators++;
				}
			}

			if ( numDominators > GetDominatorLimit() )
			{
				return false;
			}
		}

		return ( counter.m_specialsCounts[iClass] < iLimit );
	}

	if ( GetScriptedEventManager()->IsFinale() || GetSurvivalMode()->IsSurvivalRoundActive() )
	{
		// everything else is ok	
		return true;
	}

	// check context
	switch( zombieClass )
	{
	case ZOMBIE_TANK:
		{
			// ignore "relax" periods - otherwise Tank will always appear in the same places
			if ( !m_tankTimer.HasStarted() || !m_tankTimer.IsElapsed() )
			{
				return false;
			}
			int iTankLimit = GetTankLimit();
			if ( iTankLimit == -1 )
			{
				iTankLimit = 1;
			}
			return !IsInCommentaryMode() && (m_tankCount < iTankLimit);
			break;
		}

	case ZOMBIE_WITCH:
		{
			if ( GetScriptedEventManager()->IsFinale() || IsInCommentaryMode() )
			{
				return false;
			}
			break;
		}
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::AllowSurvivorRescue( void ) const
{
	return GetChallengeMode()->AllowSurvivorRescue( CTerrorGameRules::AllowSurvivorRescue() );
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::AllowWitchesInCheckpoints( void ) const
{
	return CTerrorGameRules::IsSurvivalMode() || CTerrorGameRules::IsScavengeMode() || GetChallengeMode()->AllowWitchesInCheckpoints();
}

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
// return a list of entities to not shoot
const CUtlVector< CBaseEntity * > &CDirector::GetForbiddenTargets( void ) const
{
	return m_forbiddenTargets;
}


//--------------------------------------------------------------------------------------------------------
void CDirector::RegisterForbiddenTarget( CBaseEntity *prop )
{
	if ( m_forbiddenTargets.HasElement( prop ) )
	{
		Assert( false );
		return;
	}

	m_forbiddenTargets.AddToTail( prop );
}


//--------------------------------------------------------------------------------------------------------
void CDirector::UnregisterForbiddenTarget( CBaseEntity *prop )
{
	if ( !m_forbiddenTargets.HasElement( prop ) )
	{
		return;
	}

	m_forbiddenTargets.FindAndFastRemove( prop );
}


//--------------------------------------------------------------------------------------------------------
void CDirector::OnRoundStart( void )
{
	// Increment the round number before any other round setup happens
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		if ( !InSecondHalfOfRound() )
		{
			TerrorGameRules()->IncrementRoundNumber();
		}
	}

	Reset();

	bool isCheckpointStart = ( m_isTransitionPause && !m_isScenarioRestart );

	if ( !isCheckpointStart )
	{
		// This is a real new game, not a transition
		m_missionRunID++;
		AWARD_LOG( 1, UTIL_VarArgs( "Director says this is now mission run %d.\n", m_missionRunID ) );
		m_missionWipes = 0;
	}

	// respawn and heal survivors
	RespawnPlayers();
	ResetResponseRulesOnRoundStart();

	// determine earliest mob rush time
	float initRelaxTime = RandomFloat( -30.0f, 30.0f );
	if ( initRelaxTime > 0.0f )
	{
		m_tempoState = RELAX;
		m_tempoTimer.Start( initRelaxTime );
	}
	else
	{
		m_tempoState = BUILD_UP;
		m_tempoTimer.Invalidate();
	}

	m_tankCount = 0;
	m_specialZombieCount = 0;
	m_humanZombieCount = 0;

	sv_maxspeed.SetValue( 1000.0f );

	for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; i++ )
	{
		m_inhibitSpawnTimer[ i ].Invalidate();
	}

	GetMusicBanks()->OnRoundStart();
	GetChallengeMode()->OnRoundStartNonVirtual();
	GetScriptedEventManager()->OnRoundStartNonVirtual();
	GetVersusMode()->OnRoundStartNonVirtual();

	CTerrorPlayer::OnRoundStart();

	if ( !GetSessionManager()->IsTeamFrozen() )
	{
		GetSessionManager()->OnGameplayStart();
	}

}

//--------------------------------------------------------------------------------------------------------
void CDirector::OnMapLoaded( void )
{
	GetSessionManager()->OnMapLoaded();
	GetItemManager()->OnMapLoaded();

	TheNavMesh->OnServerActivate();
	TheNextBots().OnMapLoaded();
	TheZombieManager->ServerActivate();

	m_wasTransitioned = m_isTransitioning;
	m_isTransitioning = false;
	m_showedCredits = false;

	ShuffleThreatRoster();

	int i;
	for( i=0; i<NUM_ZOMBIE_CLASSES; ++i )
	{
		m_timeSinceSpecialKilled[i].Invalidate();
	}

	if ( KeyValues *pChapterInfo = CTerrorGameRules::GetMissionCurrentMap() )
	{
		m_mapNumber = pChapterInfo->GetInt( "chapter", 1 ) - 1; // Chapters are 1-based, we need 0-based
	}
	else
	{
		m_mapNumber = 0;
	}

	if ( !m_wasTransitioned )
	{
		Q_strncpy( m_originalMapName, STRING(gpGlobals->mapname), sizeof(m_originalMapName) );
	}

	if ( !m_wasTransitioned || IsTransitionScenarioRestart() )
	{
		m_nSessionStartMapNumber = m_mapNumber;
	}

	m_scenarioElapsedTime.Start();

	m_anyPlayersTransitioned = false;
	if ( IsTransitioned() )
	{
		m_isTransitionPause = true;
	}
	else
	{
		m_previousScenarioElapsedTime = 0.0f;
		m_isTransitionPause = false;
	}

	m_bInSecondHalfOfRound = false;
	m_bChangelevelOnRoundRestart = false;

	TerrorGameRules()->RestartRound();

	// This already gets called in RestartRound. Numerous potential side-effects, leaving this here as a breadcrumb just in case.
	//	Reset();

	// Clear campaign team scores if we are starting a new campaign
	bool bResetScores = false;
	if ( !m_wasTransitioned )
	{
		bResetScores = true;
	}
	ClearTeamScores( bResetScores );

	m_NewRoundTransitionPeriod.Start( DirectorTransitionTimeout.GetFloat() ); // A minute!

	GetVersusMode()->OnMapLoadedNonVirtual();
	GetSurvivalMode()->OnMapLoadedNonVirtual();
	GetScavengeMode()->OnMapLoadedNonVirtual();

	m_iInfectedFirstSlot = RandomInt( FIRST_SPECIAL_ZOMBIE, LAST_SPECIAL_ZOMBIE );

	// Only works in coop - the transition variables are always true in versus
	if ( CTerrorGameRules::IsGenericCooperativeMode() && !IsTransitioned() )
	{
		// calc a new random int for this attempt
		m_iCampaignRandomNum = RandomInt( 0, 100 );
	}
}

//--------------------------------------------------------------------------------------------------------
class IngressScan
{
public:
	IngressScan( TerrorNavAreaVector *areas, const Vector &origin, float minRange, float maxRange )
	{
		m_areas = areas;
		m_origin = origin;
		m_minRange = minRange;
		m_maxRange = maxRange;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if (area->GetAttributes() & (NAV_MESH_JUMP | NAV_MESH_CROUCH))
		{
			// don't use jump or crouch areas
			return true;
		}

		if (area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ))
		{
			// don't use checkpoint areas
			return true;
		}

		if (area->HasAttributes( TerrorNavArea::NAV_TANK_ONLY | TerrorNavArea::NAV_MOB_ONLY ))
		{
			// these areas may be inside of walls - don't use
			return true;
		}

		// verify range
		Vector to = area->GetCenter() - m_origin;
		if (to.IsLengthLessThan( m_minRange ))
			return true;

		if (to.IsLengthGreaterThan( m_maxRange ))
			return true;

		// if area is not visible to any survivor, it is an ingress area
		if ( !area->IsPotentiallyVisibleToSurvivorTeam() )
		{
			// this area can't be seen by the team
			m_areas->AddToTail( area );

			// stop further search outwards from here
			//return false;
		}

		return true;
	}

	TerrorNavAreaVector *m_areas;
	Vector m_origin;
	float m_minRange;
	float m_maxRange;
};


//--------------------------------------------------------------------------------------------------------

int CDirector::GetCommonInfectedLimit()
{
	int limit = DirectorPrivate_ZombieCommonLimit.GetInt();
	if ( limit == 0 )
	{
		return 0;
	}

	if ( GetChallengeMode()->GetCommonInfectedLimit( &limit ) )
	{
		return limit;
	}

	if ( GetScriptedEventManager()->GetScriptedEventStage() == CDirectorScriptedEventManager::FINALE_HORDE_ESCAPE )
	{
		if ( m_iHordeEscapeCommonLimit != -1 )
		{
			return m_iHordeEscapeCommonLimit;
		}
	}

	if ( GetScriptedEventManager()->IsGauntletFinale() )
	{
		FOR_EACH_TERROR_PLAYER( pPlayer )
		{
			if ( pPlayer->IsIT() && pPlayer->IsAlive() && pPlayer->GetTeamNumber() == TEAM_SURVIVOR )
			{
				return limit;
			}
		}
	}

	if ( GetScriptedEventManager()->IsCustomFinale() )
	{
		FOR_EACH_TERROR_PLAYER( pPlayer )
		{
			// If a player is IT, preferentially use the BileMobSize over the CommonLimt
			if ( pPlayer->IsIT() && pPlayer->IsAlive() )
			{
				int iCommonLimit = GetScriptValue( "CommonLimit", limit );
				return GetScriptValue( "BileMobSize", iCommonLimit );
			}
		}
	}

	return GetScriptValue( "CommonLimit", limit );
}

float CDirector::GetWanderingZombieDensityModifier( void ) const
{
	float flDensityModifier = z_wandering_density.GetFloat(); 

	if ( GetChallengeMode()->GetWanderingZombieDensityModifier( &flDensityModifier ) )
	{
		return flDensityModifier;
	}

	if ( GetVersusMode()->GetWanderingZombieDensityModifier( &flDensityModifier ) )
	{
		return flDensityModifier;
	}

	return GetScriptValue( "WanderingZombieDensityModifier", flDensityModifier );
}

void SetHordeEscapeCommonInfectedLimit( int iLimit );

//--------------------------------------------------------------------------------------------------------
/**
* Find areas where mobs can start their rush.
* Begin searching from given position.
*/
const TerrorNavAreaVector &CDirector::FindIngressAreas( const Vector &here, float minRange, float maxRange )
{
	m_ingressAreas.RemoveAll();

	CNavArea *area = TheNavMesh->GetNearestNavArea( here );
	if (area)
	{
		IngressScan scan( &m_ingressAreas, here, minRange, maxRange );
		SearchSurroundingAreas( area, here, scan, maxRange, INCLUDE_INCOMING_CONNECTIONS );

		/*
		if (DirectorDebug.GetBool())
		{
		FOR_EACH_VEC( m_ingressAreas, it )
		{
		CNavArea *area = m_ingressAreas[ it ];
		area->Draw();
		}
		}
		*/
	}

	return m_ingressAreas;
}


//--------------------------------------------------------------------------------------------------------
class SendMessageToAll
{
public:
	SendMessageToAll( const char *msg )
	{
		m_msg = msg;
	}

	bool operator() ( CBasePlayer *player )
	{
		ClientPrint( player, HUD_PRINTCENTER, m_msg );
		ClientPrint( player, HUD_PRINTTALK, m_msg );

		return true;
	}

	const char *m_msg;
};


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when the survivors reach a checkpoint
*/
void CDirector::OnCheckpointReached( void )
{
	int count = UTIL_HumansOnTeam( TEAM_SURVIVOR );


	m_survivorCountAtLastCheckpoint = count;
}


//--------------------------------------------------------------------------------------------------------
class ZombieSpawnNotification
{
	CTerrorPlayer *m_spawningPlayer;
public:
	ZombieSpawnNotification( CTerrorPlayer *spawningPlayer )
	{
		m_spawningPlayer = spawningPlayer;
	}

	bool operator()( CTerrorPlayer *player )
	{
		player->OnZombieSpawned( m_spawningPlayer );
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when a zombie is added to the environment
*/
void CDirector::OnZombieAdded( CTerrorPlayer *player )
{
	if ( player->GetTeamNumber() != TEAM_ZOMBIE )
		return;

	if ( player->IsA( ZOMBIE_TANK ) )
	{
		// restart Tank timer
		m_tankTimer.Start( RandomFloat( DirectorTankMinInterval.GetFloat(), DirectorTankMaxInterval.GetFloat() ) );

		ZombieSpawnNotification notification( player );
		ForEachTerrorPlayer( notification );
	}
}


//--------------------------------------------------------------------------------------------------------
class ZombieDeathNotification
{
	CTerrorPlayer *m_dyingPlayer;
public:
	ZombieDeathNotification( CTerrorPlayer *dyingPlayer )
	{
		m_dyingPlayer = dyingPlayer;
	}

	bool operator()( CTerrorPlayer *player )
	{
		player->OnZombieDied( m_dyingPlayer );
		return true;
	}
};


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CTraceFilterPhysics : public CTraceFilterEntitiesOnly
{
public:
	// It does have a base, but we'll never network anything below here..
	DECLARE_CLASS_NOBASE( CTraceFilterPhysics );

	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		// Don't test if the game code tells us we should ignore this collision...
		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		if ( !pEntity )
			return false;

		return dynamic_cast< CPhysicsProp * >( pEntity ) != NULL;
	}
};


//-----------------------------------------------------------------------------
// Little debugger tool to report which prop we're looking at
//-----------------------------------------------------------------------------
void Cmd_FadeCrosshair_f( const CCommand &args )
{
	CBasePlayer *pMe = UTIL_GetCommandClient();
	if ( !pMe )
		return;

	Vector vecEndPoint;
	Vector vecStartPoint = pMe->EyePosition();
	pMe->EyeVectors( &vecEndPoint );
	vecEndPoint *= COORD_EXTENT * 1.74F;
	vecEndPoint += vecStartPoint;

	Ray_t ray;
	ray.Init( vecStartPoint, vecEndPoint );

	trace_t tr;
	CTraceFilterPhysics traceFilter;
	enginetrace->TraceRay( ray, MASK_ALL, &traceFilter, &tr );

	if ( tr.m_pEnt )
	{
		TheDirector->FadeOutOnAllTanksDead( tr.m_pEnt );
		TheDirector->QueueEntitiesToFadeOut();
	}
}

static ConCommand fade_crosshair( "fade_crosshair", Cmd_FadeCrosshair_f, "Fades the prop being looked at", FCVAR_CHEAT );


static ConVar sv_tankpropfade( "sv_tankpropfade", "1", FCVAR_CHEAT );
void CDirector::FadeOutOnAllTanksDead( CBaseEntity *pBaseEntity )
{
	if ( !sv_tankpropfade.GetBool() )
		return;

	int i = m_hFadeOutOnTankDeath.AddToTail( );
	m_hFadeOutOnTankDeath[i].Set( pBaseEntity );
}

void CDirector::QueueEntitiesToFadeOut( )
{
	int nCount = m_hFadeOutOnTankDeath.Count( );
	for ( int i = 0; i < nCount; ++i )
	{
		bool bFound = false;
		for ( int j = 0; j < m_hFadeOutNow.Count(); ++j )
		{
			bFound = m_hFadeOutNow[j].m_hEntity == m_hFadeOutOnTankDeath[i];
			if ( bFound )
				break;
		}
		if ( bFound )
			continue;

		FadeOutAfterDelay( m_hFadeOutOnTankDeath[i], RandomFloat( 10.0f, 15.0f ), 40.0f );
	}
	m_hFadeOutOnTankDeath.RemoveAll();
}

void CDirector::FadeOutAfterDelay( CBaseEntity *pBaseEntity, float flMinDelay, float flMaxDelay )
{
	if ( !sv_tankpropfade.GetBool() )
		return;

	// If the entity is already in the list a tank must still be bashing this prop,
	// so we'll keep it in play by pushing out its fade timer.
	int i = -1;	
	for ( int j = 0; j < m_hFadeOutNow.Count(); j++ )
	{
		if ( m_hFadeOutNow[j].m_hEntity.Get() == pBaseEntity )
		{
			i = j;
			break;
		}
	}

	if ( i == -1 )
	{
		i = m_hFadeOutNow.AddToTail();
	}

	m_hFadeOutNow[i].m_hEntity = pBaseEntity;
	m_hFadeOutNow[i].m_flFadeStartTime = gpGlobals->curtime + flMinDelay;
	m_hFadeOutNow[i].m_flFadeTimeout = gpGlobals->curtime + flMaxDelay;
}

//-----------------------------------------------------------------------------
// sets the "don't autokick me" flag on a player
//-----------------------------------------------------------------------------
class TestDistance
{
public:
	TestDistance( const Vector &vecCenter, float flRadius )
	{
		m_vecCenter = vecCenter;
		m_flRadiusSq = flRadius * flRadius;
	}

	bool operator()( CBasePlayer *player )
	{
		if ( player->IsBot() )
			return true;
		return ( m_vecCenter.DistToSqr( player->WorldSpaceCenter() ) >= m_flRadiusSq );
	}

private:
	Vector	m_vecCenter;
	float	m_flRadiusSq;
};

class TestInViewCone
{
public:
	TestInViewCone( const Vector &vecCenter, float flRadius )
	{
		m_vecCenter = vecCenter;
		m_flRadiusSq = flRadius * flRadius;
	}

	bool operator()( CBasePlayer *pPlayer )
	{
		if ( pPlayer->IsBot() )
			return true;

		const Vector &vecOrigin = pPlayer->EyePosition();
		const Vector &vecDirection = pPlayer->EyeDirection3D();

		Vector vecClosestPoint;
		CalcClosestPointOnLine( m_vecCenter, vecOrigin, vecOrigin + vecDirection, vecClosestPoint );
		if ( vecClosestPoint.DistToSqr( vecOrigin ) < m_flRadiusSq )
			return false;

		float flCosHalfAngle = cos( 0.5f * pPlayer->GetFOV() * M_PI / 180.0f );
		return !PointWithinViewAngle( vecOrigin, vecClosestPoint, vecDirection, flCosHalfAngle );
	}

private:
	Vector	m_vecCenter;
	float	m_flRadiusSq;
};


static ConVar fade_immediately( "fade_immediately", "0", FCVAR_CHEAT );

void CDirector::FadeOutQueuedEntities()
{
	bool bFadeImmediately = fade_immediately.GetBool();

	int nCount = m_hFadeOutNow.Count();
	for ( int i = nCount-1; i >= 0; --i )
	{
		CBaseEntity *pEnt = m_hFadeOutNow[i].m_hEntity.Get();
		if ( !pEnt )
		{
			m_hFadeOutNow.FastRemove( i );
			continue;
		}

		if ( bFadeImmediately || ( gpGlobals->curtime > m_hFadeOutNow[i].m_flFadeTimeout ) )
		{
			pEnt->SUB_StartFadeOutInstant();
			m_hFadeOutNow.FastRemove( i );
			continue;
		}

		if ( gpGlobals->curtime < m_hFadeOutNow[i].m_flFadeStartTime )
			continue;

		// If it's not in the viewcone of any of the players, eliminate it
		TestInViewCone testViewCone( pEnt->WorldSpaceCenter(), pEnt->BoundingRadius() );
		if ( ForEachPlayer( testViewCone ) )
		{
			UTIL_Remove( pEnt );
			m_hFadeOutNow.FastRemove( i );
			continue;
		}

		// Look for players near the entity in question.
		// If all are far enough away, then fade out.
		TestDistance test( pEnt->WorldSpaceCenter(), pEnt->BoundingRadius() + 384.0f );
		if ( !ForEachPlayer( test ) )
			continue;

		pEnt->SUB_StartFadeOutInstant();
		m_hFadeOutNow.FastRemove( i );
	}

	fade_immediately.SetValue( false );
}


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when a zombie is removed from the environment
*/
void CDirector::OnZombieRemoved( CTerrorPlayer *player )
{
	if ( player && player->GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( player->IsA( ZOMBIE_TANK ) && m_tankCount )
		{
			--m_tankCount;
			DevMsg( "Tank Count = %d\n", m_tankCount );

			ZombieDeathNotification notification( player );
			ForEachTerrorPlayer( notification );

			if ( m_tankCount == 0 )
			{
				QueueEntitiesToFadeOut();
			}
		}

		// note time of death
		if ( !player->IsBeingCulled() && ( player->GetClass() >= 0 || player->GetClass() < NUM_ZOMBIE_CLASSES ) )
		{
			m_timeSinceSpecialKilled[ player->GetClass() ].Start();
		}

		if ( player->GetSpecialSlot() >= 0 )
		{
			if ( player->GetSpecialSlot() < m_specialSlots.Count() )
			{
//				Msg("Clearing slot %d. %s\n", player->GetSpecialSlot(), player->IsBeingCulled() ? "CULLED!" : "" );
				m_specialSlots[player->GetSpecialSlot()].Start( GetSpecialSlotCountdownTime() );
			}
			player->SetSpecialSlot( -1 );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when a Survivor is added to the environment
*/
void CDirector::OnSurvivorAdded( CTerrorPlayer *zombie )
{
	// someone just spawned in - reset the team count
	m_survivorCountAtLastCheckpoint = UTIL_HumansOnTeam( TEAM_SURVIVOR, IS_ALIVE );

	if (DirectorDebug.GetBool())
	{
		CBasePlayer *player = UTIL_PlayerByIndex( 1 );
		if ( player )
		{
			ClientPrint( player, HUD_PRINTTALK, UTIL_VarArgs( "SurvivorTeamCount = %d", m_survivorCountAtLastCheckpoint ) );
		}
	}

	/* 
	// Well we don't need this anymore 

	CTeam *survivors = GetGlobalTeam( TEAM_SURVIVOR );
	if ( survivors && survivors->GetNumPlayers() == 1  )
	{
	if ( !m_showedCredits && FStrEq( m_originalMapName, STRING( gpGlobals->mapname ) ) )
	{
	CBaseEntity *credits = gEntList.FindEntityByClassname( NULL, "env_credits" );
	if ( !credits )
	{
	credits = CreateEntityByName( "env_credits" );
	if ( credits )
	{
	variant_t emptyVariant;
	credits->AcceptInput( "Start", NULL, NULL, emptyVariant, 0 );
	m_showedCredits = true;
	}
	}
	}
	}
	*/
}


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when player dies
*/
void CDirector::OnPlayerDeath( CTerrorPlayer *player )
{
	if ( player->GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( HasAnySurvivorLeftSafeArea() )
		{
			// Restart Ghost wave when a PZ dies (don't wait until he wants to go ghost)
			if ( m_ghostWaveTimer.HasStarted() )
			{
				if ( m_ghostWaveTimer.IsElapsed() )
				{
					if ( !TheDirector->GetScriptedEventManager()->IsFinale() && m_tankCount == 0 )
					{
						m_ghostWaveTimer.Start( ZombieGhostSpawnInterval.GetFloat() );
					}
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
/**
* Invoked when a player disconnects from the server
*/
void CDirector::OnPlayerDisconnected( CTerrorPlayer *gone )
{
	GetSessionManager()->OnPlayerDisconnected( gone );
	if ( gone->IsAlive() )
	{
		if ( gone->GetTeamNumber() == TEAM_ZOMBIE )
		{
			OnZombieRemoved( gone );
		}
	}

	// let other players know
	PlayerCollector group( TEAM_ANY, PlayerCollector::ALIVE | PlayerCollector::DEAD | PlayerCollector::GHOST );
	ForEachTerrorPlayer( group );

	for( int i=0; i<group.m_playerVector.Count(); ++i )
	{
		group.m_playerVector[ i ]->OnPlayerDisconnected( gone );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when a player changes teams
*/
void CDirector::OnTeamChanged( CTerrorPlayer *player, int oldTeam )
{
	if ( player && player->GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( HasAnySurvivorLeftSafeArea() )
		{
			TryOfferingTankFromLastMap();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when the server is shutting down
*/
void CDirector::OnServerShutdown( void )
{
	GetSessionManager()->OnServerShutdown();
	ResetTransitionedEntities();
	ResetTransitionedSurvivors();
	m_isTransitioning = m_wasTransitioned = false;
	m_isScenarioRestart = false;
	ClearTeamScores( true );
	Reset();
	m_previousScenarioElapsedTime = 0.0f;
	m_scenarioElapsedTime.Reset();
	m_savedMobSpawnTime = m_savedTankTime = 0.0f;
	m_savedTankUserID = 0;
	m_originalMapName[0] = '\0';

	if ( engine->IsDedicatedServer() )
		return;

	// Since we're a listenserver, save some config info for the next time we start up
	KeyValues *data = new KeyValues( "ServerConfig" );

	// load the config data
	if (data)
	{
		data->LoadFromFile( filesystem, "ServerConfig.vdf", "MOD" );
		data->SetString( ZombieDifficulty.GetName(), ZombieDifficulty.GetString() );
		data->SaveToFile( filesystem, "ServerConfig.vdf", "MOD" );
		data->deleteThis();
	}

	GetMusicBanks()->OnServerShutdown();
}

//--------------------------------------------------------------------------------------------------------
/**
* Invoked when the TerrorNavMesh initializes flow distances
*/
void CDirector::OnFlowDistancesInitialized( TerrorNavArea *zeroFlowArea )
{

}


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when the TerrorNavMesh recomputes flow distances during gameplay
*/
void CDirector::OnFlowDistancesRecomputed( TerrorNavArea *zeroFlowArea )
{
}

//---------------------------------------------------------------------------------------------------------------------------
/**
* Count the number of Survivors in the saferoom or rescue vehicle
* (don't hang on to this, it's ephemeral)
* This may seem like a roundabout algorithm but it's the one 
* IsAnySurvivorInExitCheckpoint() uses.
*/
class SurvivorsInSafeExitArea
{
public:
	SurvivorsInSafeExitArea( void )
		: initialcheckpoint( TheTerrorNavMesh()->GetInitialCheckpoint() )
	{
		m_numInSafeArea = 0;
		m_numOutSafeArea = 0;
	}

	bool operator() ( CBasePlayer *player )
	{
		CTerrorPlayer *pTPlayer = ToTerrorPlayer( player );
		if ( !pTPlayer || !pTPlayer->IsAlive() || pTPlayer->GetTeamNumber() != TEAM_SURVIVOR || pTPlayer->IsIncapacitated() )
			return true;

		TerrorNavArea *area = (TerrorNavArea *)player->GetLastKnownArea();
		if ( !area )
			return true;

		// exit areas are flagged with one or more of SPAWN_RESCUE_VEHICLE, EMPTY, or CHECKPOINT.
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE | TerrorNavArea::SPAWN_EMPTY | TerrorNavArea::SPAWN_CHECKPOINT ) &&
			( !initialcheckpoint || !initialcheckpoint->ContainsArea(area) ) )
		{
			++m_numInSafeArea;
		}
		else
		{
			++m_numOutSafeArea;
		}

		return true;
	}

	const Checkpoint *initialcheckpoint;

	int m_numInSafeArea;
	int m_numOutSafeArea;
};

//--------------------------------------------------------------------------------------------------------
void CDirector::FireGameEvent( IGameEvent *gameEvent )
{
	GetVersusMode()->FireGameEventNonVirtual( gameEvent );
	GetSessionManager()->FireGameEvent( gameEvent );
	GetItemManager()->FireGameEvent( gameEvent );
	if ( FStrEq( gameEvent->GetName(), "player_death" ) )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByUserId( gameEvent->GetInt( "userid" ) ) );

		if (player)
		{
			OnPlayerDeath( player );
		}
	}
	else if ( FStrEq( gameEvent->GetName(), "player_disconnect" ) )
	{
		// Remove stale avatar information for that player
		XUID xuid = gameEvent->GetUint64( "xuid" );
		PlayerAvatarSet( xuid, NULL );
	}
	else if ( FStrEq( gameEvent->GetName(), "player_first_spawn" ) )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByUserId( gameEvent->GetInt( "userid" ) ) );
		NOTE_UNUSED( player );

#ifdef ENABLE_FILE_CONSISTENCY
		if ( player && !player->IsBot() )
		{
			engine->ClientCommand( player->edict(), "cl_consistencycheck" );	
		}
#endif
	}
}

//--------------------------------------------------------------------------------------------------------
/**
* Try to restart the tank countdown from the last map
*/
void CDirector::TryOfferingTankFromLastMap( void )
{
	if ( !m_savedTankUserID )
		return;

	CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByUserId( m_savedTankUserID ) );
	if ( !player )
		return;

	m_savedTankUserID = 0;

	if ( IsTankInPlay() )
		return;

	float offerTime = DirectorSpecialOriginalOfferLength.GetFloat();

	if ( m_acceptedOffers.Find( player ) != m_acceptedOffers.InvalidIndex() )
		return;	// don't accept someone twice

	m_tankTimer.Start( RandomFloat( DirectorTankMinInterval.GetFloat(), DirectorTankMaxInterval.GetFloat() ) );

	UTIL_LogPrintf( "Offer for %s: %s re-accepted the offer after transition.  Spawning in %d seconds.\n",
		ZombieClassName( ZOMBIE_TANK ),
		TheLog()->FormatPlayer( player ),
		(int)offerTime );

	m_acceptedOffers.AddToTail( player );
	m_acceptedRespawnTimer.Start( offerTime );	// try to spawn in immediately
	player->EmitPrivateSound( "Event.NewAvailableZombie" );
}


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when a Witch infected is added to the environment
*/
void CDirector::OnWitchAdded( Infected *witch )
{
	++m_witchCount;
}


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when a Witch infected is removed from the environment
*/
void CDirector::OnWitchRemoved( Infected *witch )
{
	--m_witchCount;
}


//--------------------------------------------------------------------------------------------------------
ZombieClassType CDirector::GetThreatType( void )
{
	ZombieClassType threat = m_threatRoster[ m_threatRosterIndex ];
	ZombieClassType disallowedThreat = (ZombieClassType)GetScriptValue( "DisallowThreatType", ZOMBIE_NORMAL );

	//!!!HACKHACK @HACK
	while( threat == ZOMBIE_TANK || threat == disallowedThreat )
	{
		if( !m_bAllowThreatTank || RandomInt(1,100) > 75 || threat == disallowedThreat )
		{
			// Can't have a tank, we already had one this level.
			// -or- we flipped a coin and we should choose something else.
			// -or- the chosen threat isn't allowed.
			// In the case of the coin toss, yes, it does mean we may get no
			// tank on that level.
			m_threatRosterIndex++;

			if( m_threatRosterIndex >= NUM_THREAT_TYPES )
			{
				ShuffleThreatRoster();
			}

			threat = m_threatRoster[ m_threatRosterIndex ];
		}
		else
		{
			break;
		}
	}

	return threat;
}


//--------------------------------------------------------------------------------------------------------
/**
* The given "threat" area just entered the active area set - put something dangerous in it!
*/
bool CDirector::OnThreatEncountered( TerrorNavArea *area )
{
	// no bosses if disabled by script, or debugging convar is set, or in non-finale part of commentary
	if ( AreBossesProhibited() || IsInCommentaryMode() || DirectorNoSpecials.GetBool() )
	{
		return false;
	}

	if ( GetVersusMode()->IsOverridingThreats() )
	{
		return false;
	}

	if ( IsFinale() || CTerrorGameRules::IsSurvivalMode() )
	{
		return false;
	}

	if ( GetChallengeMode()->IgnoreNavThreatAreas() )
	{
		return false;
	}

	if ( !area || area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
	{
		// skip threats in these areas
		return false;
	}

	ZombieClassType threat = GetThreatType();

	bool didSpawn = false;

	if ( DirectorForceWitch.GetBool() )
	{
		threat = ZOMBIE_WITCH;
	}
	else if ( DirectorForceTank.GetBool() )
	{
		threat = ZOMBIE_TANK;
	}

	// if survivors can see the spawn area, we'll need to push it back.
	if ( threat == ZOMBIE_WITCH || threat == ZOMBIE_TANK )
	{
		float hullWidth = ( threat == ZOMBIE_WITCH ? 26.0f : 32.0f );
		float hullHeight = ( threat == ZOMBIE_WITCH ? 68.0f : 72.0f );

		TerrorNavArea* curArea = area;
		bool bCurAreaValid = true;

		int nTries = 0;
		while( nTries++ < 100 ) // give up eventually, fall back to original area, spawn in view of survivors.
		{
			if ( bCurAreaValid )
			{
				Vector spot = curArea->GetCenter();
				CDirectorTacticalServices *pTacticalServices = TheDirector->GetTacticalServices();
				if ( !pTacticalServices->IsSpawnLocationVisibleToTeam( spot, TEAM_SURVIVOR, VMT_DISREGARD_FOV | VMT_DISREGARD_LIGHT, curArea, hullWidth, hullHeight ) )
				{
					// not visible, use it.
					area = curArea;
					break;
				}
			}

			curArea = curArea->GetNextEscapeStep();
			bCurAreaValid = true;

			if ( !curArea || 
				curArea == TheTerrorNavMesh()->GetGoalArea() 
				|| CZombieBorder::IsBehindZombieBorder( curArea->GetCenter() ) )
			{
				// end of the line. Couldn't find anything better. Use the original spawn area and spawn in view of survivors.
				bCurAreaValid = false;
				break;
			}

			if( curArea->HasSpawnAttributes( TerrorNavArea::SPAWN_NOTHREAT ) || 
				curArea->GetSizeX() < 24.0f || 
				curArea->GetSizeY() < 24.0f )
			{
				// invalid spawn location, keep going.
				bCurAreaValid = false;
			}
		}

		// we will try for a bit longer to find a hidden spot to spawn using the zombie manager.
		if ( !bCurAreaValid )
		{
			if ( ZombieDebug.GetBool() )
			{
				Msg( "Tank/Witch threat spawn: No non-visible valid areas between threat area and goal area! Choosing random area.\n" );
			}

			for ( int i = 0; i < 5; ++i )
			{
				Vector vPos;
				if ( !TheZombieManager->GetRandomPZSpawnPosition( ZOMBIE_TANK, 5, NULL, &vPos ) )
					continue;

				// validate the random position
				TerrorNavArea* randomArea = (TerrorNavArea*)TheNavMesh->GetNavArea( vPos );
				if ( randomArea && 
					!randomArea->HasSpawnAttributes( 
					TerrorNavArea::SPAWN_NOTHREAT | 
					TerrorNavArea::SPAWN_PLAYER_START | 
					TerrorNavArea::SPAWN_CHECKPOINT | 
					TerrorNavArea::SPAWN_EMPTY | 
					TerrorNavArea::SPAWN_RESCUE_CLOSET ) &&
					!CZombieBorder::IsBehindZombieBorder( randomArea->GetCenter() )
					)
				{
					// valid area
					area = randomArea;
					break;
				}
			}
		}
	}

	// when spawning the threat, try to use the center of the nav area first, because that's the spot that's been tested for visibility.

	if ( threat == ZOMBIE_WITCH )
	{
		didSpawn = TheZombieManager->SpawnWitch( area, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ), true ) ? true : false;

		if ( didSpawn )
		{
			// clear out wanderers around witch
			RemoveWanderersScan clear;
			SearchSurroundingAreas( area, area->GetCenter(), clear, DirectorThreatClearRadius.GetFloat() );
		}
	}
	// we only offer one tank at a time when there are PZs
	else if ( threat == ZOMBIE_TANK && ( m_tankCount == 0 || !CTerrorGameRules::HasPlayerControlledZombies() ) )
	{
		CTerrorPlayer *pTank = TheZombieManager->SpawnTank( area, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ), true );
		if ( !pTank )
		{
			const int maxTankSpawnPosRetry = 10;
			Vector tankSpawnPos;
			if ( TheZombieManager->GetRandomPZSpawnPosition( ZOMBIE_TANK, maxTankSpawnPosRetry, NULL, &tankSpawnPos ) )
			{
				pTank = TheZombieManager->SpawnTank( tankSpawnPos, QAngle( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f ) );
			}
		}

		didSpawn = ( pTank != NULL );
		if ( didSpawn )
		{
			// @HACK This is an overwatch hack until we redo threat areas (sjb)
			m_bAllowThreatTank = false;
			TryOfferingTankBot( pTank );
		}
	}
	else
	{
		// a gap - no boss
		didSpawn = true;
	}

	// only advance to the next threat if we actually spawned this one
	if ( didSpawn )
	{
		++m_threatRosterIndex;

		if ( m_threatRosterIndex >= NUM_THREAT_TYPES )
		{
			// reset for next time
			ShuffleThreatRoster( threat );
		}
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
/**
* Randomize set of threats.
*/
void CDirector::ShuffleThreatRoster( ZombieClassType lastThreat )
{
	if ( GetVersusMode()->IsOverridingThreats() )
	{
		return;
	}
	m_threatRoster[0] = ZOMBIE_WITCH;
	m_threatRoster[1] = ZOMBIE_TANK;		
	m_threatRoster[2] = NUM_ZOMBIE_CLASSES;	// ie: no boss

	for( int i=NUM_THREAT_TYPES-1; i>0; --i )
	{
		int which = RandomInt( 0, i );

		ZombieClassType swap = m_threatRoster[i];
		m_threatRoster[i] = m_threatRoster[which];
		m_threatRoster[which] = swap;
	}

	// ensure we don't get two Tanks in a row
	if ( m_threatRoster[0] == ZOMBIE_TANK && lastThreat == ZOMBIE_TANK )
	{
		int which = RandomInt( 1, NUM_THREAT_TYPES-1 );

		m_threatRoster[0] = m_threatRoster[which];
		m_threatRoster[which] = lastThreat;
	}	

	m_threatRosterIndex = 0;

	if ( DirectorDebugThreatPlacement.GetBool() )
	{
		for( int t=0; t<NUM_THREAT_TYPES; ++t )
		{
			DevMsg( "Threat[%d] = %s\n", t, ZombieClassName( m_threatRoster[t] ) );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
/**
* Instantaneous check if any survivors are in the initial checkpoint or start area.
*/
bool CDirector::IsAnySurvivorInStartArea( void ) const
{
	LowestFlowDistance flowDistance;
	ForEachSurvivor( flowDistance );

	return flowDistance.m_flow == 0;
}


//--------------------------------------------------------------------------------------------------------
class SafeAreaCheck
{
public:
	SafeAreaCheck( bool exitOnly ) : m_inSafeArea( false ), m_exitOnly( exitOnly )
	{
	}

	bool operator()( CTerrorPlayer *survivor )
	{
		if ( survivor->IsAlive() )
		{
			TerrorNavArea *area = (TerrorNavArea*)survivor->GetLastKnownArea();
			if ( area )
			{
				if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT | TerrorNavArea::SPAWN_PLAYER_START ) )
				{
					if ( m_exitOnly )
					{
						const Checkpoint *checkpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
						if ( checkpoint )
						{
							if ( checkpoint->ContainsArea( area ) )
							{
								return true;
							}
						}
					}

					m_inSafeArea = true;
					return false; // can stop our scan now
				}
			}
		}

		return true;
	}

	bool m_inSafeArea;
	bool m_exitOnly;
};


//--------------------------------------------------------------------------------------------------------
/**
* Instantaneous check if any survivors are in the exit checkpoint.
*/
bool CDirector::IsAnySurvivorInExitCheckpoint( void ) const
{
	SafeAreaCheck safeAreaCheck( true );
	ForEachSurvivor( safeAreaCheck );

	return safeAreaCheck.m_inSafeArea;
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::HasAnySurvivorLeftSafeArea( void )
{
	return m_hasAnySurvivorLeftSafeArea;
}


//--------------------------------------------------------------------------------------------------------
/**
* One guy left the safe area
*/
void CDirector::OnFirstSurvivorLeftSafeArea( CTerrorPlayer *player )
{
	return Named::CDirector_OnFirstSurvivorLeftSafeArea.Invoke( [&]() -> void
	{
	if ( GetScavengeMode()->OnFirstSurvivorLeftSafeAreaNonVirtual( player ) )
	{
		return;
	}
	GetSessionManager()->OnFirstSurvivorLeftSafeArea( player );
	m_hasAnySurvivorLeftSafeArea = true;

	// start the spawn timers
	if ( IsTransitioned() && !IsTransitionScenarioRestart() )
	{
		// need a minimum time before mob can spawn after Survivors leave checkpoint otherwise
		// it feels very contrived - as if the mob was just waiting for them
		const float minMobTimeAfterCheckpoint = 30.0f;
		if ( m_savedMobSpawnTime < minMobTimeAfterCheckpoint )
		{
			m_savedMobSpawnTime = minMobTimeAfterCheckpoint;
		}

		m_mobSpawnTimer.Start( m_savedMobSpawnTime );

		CBaseEntity *finaleTrigger = gEntList.FindEntityByClassname( NULL, "trigger_finale" );
		if ( finaleTrigger )
		{
			m_tankTimer.Invalidate();	// no tanks in finale map outside of the finale
		}
		else
		{
			m_tankTimer.Start( MAX( DirectorTankCheckpointInterval.GetFloat(), m_savedTankTime ) );	// enforce a minimum hulk delay after a checkpoint
		}

		TryOfferingTankFromLastMap();
	}
	else
	{
		MEM_ALLOC_CREDIT();
		const float startFactor = 0.25f;
		m_mobSpawnTimer.Start( RandomFloat( startFactor * GetMobSpawnMinInterval(), GetMobSpawnMaxInterval() ) );

		IGameEvent *event = gameeventmanager->CreateEvent( "player_left_start_area" );
		if ( event )
		{
			PlayerCounter counter( TEAM_SURVIVOR );
			ForEachSurvivor( counter );

			event->SetInt( "userid", (player) ? player->GetUserID() : 0 );
			event->SetInt( "playercount", counter.GetCount() );
			gameeventmanager->FireEvent( event );
		}

		if ( player )
		{
			player->FireChallengeModeExplanationEvents();
		}
	}

#ifdef L4D2_USE_AMBIENT_MOBS
	// We don't need to save this timer across transitions. Just restart it. (sjb)
	m_ambientMobSpawnTimer.Start( RandomFloat( z_ambient_mob_min_time.GetFloat(), z_ambient_mob_max_time.GetFloat() ) );
#endif//L4D2_USE_AMBIENT_MOBS

	// allow PZ's to spawn right away
	m_ghostWaveTimer.Start( DirectorSpecialSpawnDelay.GetFloat() );
	UTIL_LogPrintf( "Allowing spawning - %s left safe area\n", TheLog()->FormatPlayer( player ) );
	DevMsg( "Allowing spawning - %s left safe area\n", TheLog()->FormatPlayer( player ) );

	CShowViewportPanel hideZombieIntroPanel( TEAM_ZOMBIE, PANEL_ZOMBIE_INTRO, false );
	ForEachPlayer( hideZombieIntroPanel );

	CDeactivateMovementConstraints move;
	ForEachPlayer( move );

	if ( CTerrorGameRules::IsVersusMode() )
	{
		GetVersusMode()->OnVersusRoundStarted();
	}
	}, this, player );
}

//--------------------------------------------------------------------------------------------------------
/**
* No-one is left in the safe area
*/
class DispatchPlayerMissionStarted
{
public:
	DispatchPlayerMissionStarted()
	{
	}
	bool operator () ( CTerrorPlayer *player )
	{
		ThePlayerReporter->OnMissionStarted( player );
		return true;
	}
};

void CDirector::OnLastSurvivorLeftSafeArea( void )
{
	if ( !IsTransitioned() || IsTransitionScenarioRestart() )
	{
		//If this is a start of a new game, rather than the start of the second map, then do some one time things.

		// This game has now really begun.
		m_missionRunIDInPlay = m_missionRunID;

		AWARD_LOG( 1, UTIL_VarArgs("Players being told by Director that mission %d has started.\n", m_missionRunIDInPlay ) );
		DispatchPlayerMissionStarted missionStarted;
		ForEachSurvivor( missionStarted );
	}

}

//--------------------------------------------------------------------------------------------------------
/**
* Return amount of damage from a basic zombie strike against players
*/
float CDirector::GetHunterAttackDamage( void ) const
{
	float damage = 1.0f;
	switch ( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		damage *= 10;
		break;
	case DIFFICULTY_NORMAL:
		damage *= 10;
		break;
	case DIFFICULTY_HARD:
		damage *= 20;
		break;
	case DIFFICULTY_IMPOSSIBLE:
		damage *= 40;
		break;
	}
	return MAX( 1.0f, damage );	// at least 1 damage
}

//--------------------------------------------------------------------------------------------------------
/**
* Return amount of damage from a basic zombie strike against players
*/
float CDirector::GetZombieAttackDamage( CTerrorPlayer *target ) const
{
	if ( target && target->IsIncapacitated() )
	{
		return z_attack_incapacitated_damage.GetFloat();
	}

	if ( target && target->GetTeamNumber() == TEAM_ZOMBIE && target->IsIT() )
	{
		return z_attack_pz_it_damage.GetFloat();
	}

	float damage = GetBaseCommonAttackDamage();
	switch ( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		// 1 point per hit
		break;
	case DIFFICULTY_NORMAL:
		damage *= 2;
		break;
	case DIFFICULTY_HARD:
		damage *= 5;
		break;
	case DIFFICULTY_IMPOSSIBLE:
		damage *= 20;
		break;
	}
	return MAX( 1.0f, damage );	// at least 1 damage
}

//--------------------------------------------------------------------------------------------------------
/**
* Return base damage from a basic zombie strike against players
*/
float CDirector::GetBaseCommonAttackDamage( void ) const
{
	float flDamage = 1.f;
	GetChallengeMode()->GetBaseCommonAttackDamage( &flDamage );

	return flDamage;
}

//--------------------------------------------------------------------------------------------------------
/**
* Return amount of damage from a basic zombie strike against breakables
*/
float CDirector::GetZombieBreakableDamage( void ) const
{
	return ZombieBreakableDamage.GetFloat();
}


//--------------------------------------------------------------------------------------------------------
/**
* Return amount of damage from a Tank to the given entity
*/
float CDirector::GetTankDamage( CBaseEntity *entity ) const
{
	CTerrorPlayer *struckPlayer = ToTerrorPlayer( entity );
	if ( struckPlayer )
	{
		if ( struckPlayer->IsOnASurvivorTeam() && CTerrorGameRules::HasPlayerControlledZombies() )
		{
			float flVersusModifier = GetScriptValue( "TankHitDamageModifierVersus", 1.f );
			return VersusTankDamage.GetFloat() * flVersusModifier;
		}

		// Hulks deal massive damage to incapacitated survivors
		if ( struckPlayer->IsOnASurvivorTeam() && struckPlayer->IsIncapacitatedOnGround() )
		{
			switch ( GetDifficulty() )
			{
			case DIFFICULTY_EASY:
			case DIFFICULTY_NORMAL:
			case DIFFICULTY_HARD:
				return 75.0f;	// 4 hits vs 300hp incaps

			case DIFFICULTY_IMPOSSIBLE:
				return 150.0f;	// 2 hits vs 300hp incaps
			}
		}
		else if ( struckPlayer->GetTeamNumber() == TEAM_ZOMBIE )
		{
			return 250.0f;	// 1 hit vs boss infected
		}

		float flCoopModifier = GetScriptValue( "TankHitDamageModifierCoop", 1.f );

		switch ( GetDifficulty() )
		{
		case DIFFICULTY_EASY:
			// 5 hits from max health
			return 24.0f * flCoopModifier;

		case DIFFICULTY_NORMAL:
			// 5 hits from max health
			return 24.0f * flCoopModifier;

		case DIFFICULTY_HARD:
			// 4 hits from max health
			return 33.0f * flCoopModifier;

		case DIFFICULTY_IMPOSSIBLE:
			// 1 hit == dead
			return 100.0f * flCoopModifier;
		}
	}

	if ( entity && entity->MyCombatCharacterPointer() )
	{
		return ZombieWitchHealth.GetFloat();
	}

	return 999.9f;	// massive damage to normal breakables
}


//--------------------------------------------------------------------------------------------------------
/**
* Return max Hulk health
*/
float CDirector::GetTankHealth( void ) const
{
	// normal difficulty
	float difficultyFactor = 1.0f;

	switch ( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		difficultyFactor = 0.75f;
		break;

	case DIFFICULTY_HARD:
	case DIFFICULTY_IMPOSSIBLE:
		difficultyFactor = 2.0f;
		break;
	}

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		difficultyFactor = 1.5f;
	}

	float flBaseTankHealth = GetScriptValue( "ZombieTankHealth", ZombieTankHealth.GetFloat() );
	return difficultyFactor * flBaseTankHealth;
}


//--------------------------------------------------------------------------------------------------------
class FinaleRescuableSurvivor
{
public:
	FinaleRescuableSurvivor( bool skipDeathDuration )
	{
		m_skipDeathDuration = skipDeathDuration;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() || player->GetTeamNumber() != TEAM_SURVIVOR )
		{
			return true;
		}

		if ( !m_skipDeathDuration )
		{
			// a survivor can be dead long enough, or died far enough behind to pass
			float playerDeadDuration = player->GetDeadDuration();
			if ( !player->HasSpawned( TEAM_SURVIVOR ) )
			{
				playerDeadDuration = MAX( playerDeadDuration, RescueMinDeadTime.GetFloat() );
			}

			if ( playerDeadDuration < RescueMinDeadTime.GetFloat() )
			{
				return true;
			}
		}

		CSurvivorRescue *rescue = NULL;
		while ( (rescue = dynamic_cast< CSurvivorRescue * >(gEntList.FindEntityByClassname( rescue, "info_survivor_rescue" )) ) != NULL )
		{
			if ( rescue->GetSurvivor() == player )
			{
				return true;
			}
		}

		m_survivors.AddToTail( player );
		return true;
	}

	CUtlVector< CTerrorPlayer * > m_survivors;
	bool m_skipDeathDuration;
};


//--------------------------------------------------------------------------------------------------------
class BestRescuableSurvivor
{
public:
	BestRescuableSurvivor( CUtlVector< CTerrorPlayer * > &survivorsCallingForRescue )
	{
		m_survivor = NULL;
		m_survivorsCallingForRescue = survivorsCallingForRescue;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() || player->GetTeamNumber() != TEAM_SURVIVOR )
		{
			return true;
		}

		if ( m_survivorsCallingForRescue.HasElement( player ) )
		{
			return true;
		}

		// a survivor can be dead long enough, or died far enough behind to pass
		float playerDeadDuration = player->GetDeadDuration();
		if ( !player->HasSpawned( TEAM_SURVIVOR ) )
		{
			// If nobody else, take a survivor who just joined
			playerDeadDuration = FLT_MAX;
		}

		if ( playerDeadDuration < RescueMinDeadTime.GetFloat() )
		{
			return true;
		}

		if ( m_survivor && !m_survivor->IsBot() && player->IsBot() )
		{
			// Bots are never preferred over humans
			return true;
		}

		// eligible survivor, so take the longest dead one
		if ( !m_survivor || m_survivor->GetDeadDuration() < player->GetDeadDuration() )
		{
			m_survivor = player;
		}

		return true;
	}

	CTerrorPlayer *GetSurvivor( void ) const
	{
		return m_survivor;
	}

private:
	CTerrorPlayer *m_survivor;
	CUtlVector< CTerrorPlayer * > m_survivorsCallingForRescue;
};


//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void CDirector::CreateRescuableSurvivors( void )
{
	return Named::CDirector_CreateRescuableSurvivors.Invoke( [&]() -> void
	{
	if ( RescueDisabled.GetBool() )
		return;

	if ( !m_rescueTimer.IsElapsed() )
		return;

	if ( !HasAnySurvivorLeftSafeArea() )
		return;

	// rescue closets are only in coop mode
	if ( !AllowSurvivorRescue() )
		return;

	m_rescueTimer.Start( RescueInterval.GetFloat() );

	bool survivorsInFinaleArea = AreAllSurvivorsInFinaleArea();
	bool survivorsInBattlefield = GetScriptedEventManager()->AreAllSurvivorsInBattlefield();

	// validate active rescue spots
	int i;
	for ( i=m_rescuableSurvivors.Count()-1; i>=0; --i )
	{
		CSurvivorRescue *rescueSpot = m_rescuableSurvivors[i];
		if ( rescueSpot == NULL || GetScriptedEventManager()->IsFinale() || !rescueSpot->IsCallingForHelp() || !rescueSpot->GetSurvivor() )
		{
			if ( rescueSpot != NULL )
			{
				if ( GetScriptedEventManager()->IsFinale() )
				{
					// Finale's starting - just rescue survivors already calling for rescue - don't penalize them for inattentive teammates
					inputdata_t inputdata;
					inputdata.pActivator = NULL;
					rescueSpot->InputRescue( inputdata );
				}
				else
				{
					rescueSpot->CallForHelp( NULL );
				}
			}
			m_rescuableSurvivors.FastRemove( i );
		}
		else
		{
			TerrorNavArea *rescueArea = rescueSpot->GetRescueNavArea();
			const float searchBloat = 500.0f; // search past the spawn range a little to handle survivors standing in large areas
			bool isAbandoned = !rescueArea;
			float ignoreDistance = 0.0f;
			if ( rescueArea )
			{
				ignoreDistance = (rescueArea->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD | TerrorNavArea::SPAWN_FINALE )) ? RescueFinaleIgnoreDistance.GetFloat() : RescueIgnoreDistance.GetFloat();
				isAbandoned = rescueSpot->GetDistanceToNearestSurvivor( ignoreDistance + searchBloat ) < 0;
			}
			if ( isAbandoned )
			{
				DevMsg( "rescue spot %d(%s) stops calling for help with nearest survivor at least %.1f path units away\n",
					rescueSpot->entindex(), rescueSpot->GetDebugName(), ignoreDistance );

				AWARD_LOG( 2, UTIL_VarArgs("-LeftBehind- survivors are too far from rescue spot %d(%s)\n", rescueSpot->entindex(), rescueSpot->GetDebugName() ) );
				IGameEvent * event = gameeventmanager->CreateEvent( "survivor_rescue_abandoned" );
				if ( event )
				{
					// An event mainly used to punish the team for running past the rescue spot without stopping.
					gameeventmanager->FireEvent( event );
				}

				rescueSpot->CallForHelp( NULL );
				m_rescuableSurvivors.FastRemove( i );
			}
		}
	}

	if ( GetScriptedEventManager()->IsFinale() || GetScriptedEventManager()->IsBattlefieldPanicEventActive() )
	{
		return;
	}

	if ( survivorsInFinaleArea || survivorsInBattlefield )
	{
		FinaleRescuableSurvivor potentialRescuees( survivorsInFinaleArea );
		ForEachTerrorPlayer( potentialRescuees );
		if ( potentialRescuees.m_survivors.Count() > 0 )
		{
			// look for an info_survivor_rescue close to the survivors
			TryToStartSurvivorRescue( true, potentialRescuees.m_survivors[0] );
		}

		return;
	}

	// check if there are any eligible survivors and info_survivor_rescues
	HighestFlowDistance maxFlow( TEAM_SURVIVOR, HighestFlowDistance::IGNORE_NONE, TerrorNavArea::INCREASING_AWAY_FROM_START );
	ForEachTerrorPlayer( maxFlow );

	if ( maxFlow.m_player )
	{
		CUtlVector< CTerrorPlayer * > survivorsCallingForRescue;
		for ( int i=0; i<m_rescuableSurvivors.Count(); ++i )
		{
			CTerrorPlayer *survivor = m_rescuableSurvivors[i]->GetSurvivor();
			if ( !survivor )
				continue;

			survivorsCallingForRescue.AddToTail( survivor );
		}

		// Look for a rescuable human
		BestRescuableSurvivor survivorToRescue( survivorsCallingForRescue );
		ForEachTerrorPlayer( survivorToRescue );

		if ( survivorToRescue.GetSurvivor() )
		{
			// Look for an info_survivor_rescue within RescueSpawnRange of any living survivor
			TryToStartSurvivorRescue( false, survivorToRescue.GetSurvivor() );
		}
	}
	}, this );
}


//--------------------------------------------------------------------------------------------------------
void CDirector::TryToStartSurvivorRescue( bool isInFinaleOrBattlefield, CTerrorPlayer *survivorToRescue )
{
	// Look for an info_survivor_rescue within RescueSpawnRange of any living survivor
	CSurvivorRescue *bestRescue = NULL;
	const float rescueSpawnRange = (isInFinaleOrBattlefield) ? RescueFinaleSpawnRange.GetFloat() : RescueSpawnRange.GetFloat();
	const float searchBloat = 500.0f; // search past the spawn range a little to handle survivors standing in large areas
	float bestRescueDistance = FLT_MAX;
	CSurvivorRescue *rescue = NULL;
	while ( (rescue = (CSurvivorRescue *)gEntList.FindEntityByClassname( rescue, "info_survivor_rescue" )) != NULL )
	{
		if ( !rescue->IsCallingForHelp() )
		{
			if ( !isInFinaleOrBattlefield && rescue->GetRescueCount() != 0 )  // one rescue per spot in normal play
				continue;

			TerrorNavArea *rescueArea = rescue->GetRescueNavArea();
			if ( isInFinaleOrBattlefield )
			{
				if ( !rescueArea || !rescueArea->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD | TerrorNavArea::SPAWN_FINALE ) )
					continue;	// don't start calling outside the finale when survivors area inside
			}

			// Don't consider rescue closets with humans hiding inside or with the insides visible to survivors
			if ( rescue->IsLiveSurvivorInside() || (!rescue->IsBehindClosedDoor() && GetTacticalServices()->IsVisibleToTeam( rescue->WorldSpaceCenter(), TEAM_SURVIVOR, VMT_NO_MODIFIERS, 0.0f, rescueArea, rescue )) )
				continue;

			if ( bestRescue && rescue->GetRescueCount() > bestRescue->GetRescueCount() )
				continue;

			if ( bestRescue && !rescue->IsBehindClosedDoor() && bestRescue->IsBehindClosedDoor() )
				continue;

			float distance = rescue->GetDistanceToNearestSurvivor( rescueSpawnRange + searchBloat );
			if ( distance < 0 || distance > rescueSpawnRange )
				continue;

			if ( bestRescue && !bestRescue->IsBehindClosedDoor() && rescue->IsBehindClosedDoor() )
			{
				bestRescueDistance = distance;
				bestRescue = rescue;
			}
			else if ( bestRescue && bestRescue->GetRescueCount() > rescue->GetRescueCount() )
			{
				bestRescueDistance = distance;
				bestRescue = rescue;
			}
			else if ( !bestRescue || distance < bestRescueDistance )
			{
				bestRescueDistance = distance;
				bestRescue = rescue;
			}
		}
	}

	if ( bestRescue )
	{
		// If no survivor is inside the rescue closet, and a door is open, close the door so we can rescue somebody next time we check.
		// If a survivor can see the door, it won't close, and won't be able to rescue from it.
		if ( bestRescue->CloseDoors() )
		{
			DevMsg( "rescue spot %d(%s) closes door to start calling for help with nearest survivor %.1f path units away\n",
				bestRescue->entindex(), bestRescue->GetDebugName(), bestRescueDistance );
			return;
		}

		DevMsg( "rescue spot %d(%s) starts calling for help for %s with nearest survivor %.1f path units away\n",
			bestRescue->entindex(), bestRescue->GetDebugName(), survivorToRescue->GetPlayerName(), bestRescueDistance );
		m_rescuableSurvivors.AddToTail( bestRescue );
		bestRescue->CallForHelp( survivorToRescue );

		// Check again quickly to try to get all dead survivors calling for rescue before the near survivor
		// gets to the closet and opens the door
		m_rescueTimer.Start( 0.1f );
	}
}



SurvivorResponseCachedInfo::SurvivorResponseCachedInfo()
: m_survivorsInsideSafeRoom(0), m_survivorsOutsideSafeRoom(0)
{
	memset( m_SurvToSurvDistances, 0,  NUM_SURVIVOR_CHARACTERS * NUM_SURVIVOR_CHARACTERS * sizeof(float) );
}

namespace 
{
	// grab pointers to all survivors
	class FindAllSurvivors
	{
	public:
		CTerrorPlayer *m_players[NUM_SURVIVOR_CHARACTERS];

		FindAllSurvivors( void )
		{
			for (int i = 0 ; i < NUM_SURVIVOR_CHARACTERS ; ++i )
			{
				m_players[i] = NULL;
			}
		}

		bool operator()( CTerrorPlayer *player )
		{
			if ( player->GetTeamNumber() == TEAM_SURVIVOR )
			{
				SurvivorCharacterType which = player->GetCharacter();
				AssertMsg1( m_players[which] == NULL, "Found two players of survivor type %s!", SurvivorCharacterName(which)  );
				m_players[which] = player;
			}

			return true;
		}
	};

	// one-off union so I can have an infinite below (did you know there is no syntax for +inf ?!)
	union toinfinity // positive infinity
	{
		int i; float f;
		toinfinity() : i(0x7f800000) {};
	};

	static const toinfinity s_infinity;
};


void SurvivorResponseCachedInfo::Update( void ) RESTRICT
{
	// the RESTRICT is necessary to keep it from choking on the 
	// tri-symmetric assignments below (eg namvet->manager = manager->namvet)
	// if it writes and then reloads from memory great evil will result

	// if you need a faster version of this function, check the revision history;
	// an older rev has a version of this function that trades space for speed.

	VPROF("SurvivorResponseCachedInfo::Update");
	// compute distances between all survivors. Could do SIMD style but SSE lacks the horizontal dot 
	// and I doubt it is worth the trouble to go vertical.

	COMPILE_TIME_ASSERT( ( NUM_SURVIVOR_CHARACTERS == 4 ) ); // hand designed for four survivors

	// get the survivor pointers via the awful functor syntax
	FindAllSurvivors survivors;
	ForEachTerrorPlayer(survivors);

	// get the positions of the survivors. survivors which do not exist
	// are assumed to dwell in infinity. (this should be a can't happen
	// because even dead survivors exist)
	Vector survivorPositions[NUM_SURVIVOR_CHARACTERS];
	const Vector vinfinity( s_infinity.f, s_infinity.f, s_infinity.f );
	for ( int i = 0 ; i < NUM_SURVIVOR_CHARACTERS ; ++i )
	{
		survivorPositions[i] = survivors.m_players[i] ? survivors.m_players[i]->GetAbsOrigin() : vinfinity;
	}

	for (int from = 0 ; from < NUM_SURVIVOR_CHARACTERS; ++from )
	{
		m_SurvToSurvDistances[from][from] = 0;
		for (int to = from+1 ; to < NUM_SURVIVOR_CHARACTERS ; ++to )
		{
			Vector diff = survivorPositions[from] - survivorPositions[to];
			m_SurvToSurvDistances[from][to] = m_SurvToSurvDistances[to][from] = diff.Length();
		}
	}

	SurvivorsInSafeExitArea safe;
	ForEachTerrorPlayer(safe);
	m_survivorsInsideSafeRoom  = safe.m_numInSafeArea;
	m_survivorsOutsideSafeRoom = safe.m_numOutSafeArea;
}

SurvivorCharacterType SurvivorResponseCachedInfo::GetClosestSurvivorTo( const SurvivorCharacterType surv )
{
	// since we know that the distances are all positive, and because these
	// values are already in memory, we can use the int comparator rather
	// than fcmp; this saves some pipeline stalls. 
	COMPILE_TIME_ASSERT( sizeof(int) == sizeof(float) );

	const int * RESTRICT pDistances = reinterpret_cast<const int *>(&m_SurvToSurvDistances[surv][0]);
	int smallestDist = 0x7FFFFFFF; 
	int nearestChar = surv;
	for ( int i = 0 ; i < NUM_SURVIVOR_CHARACTERS ; ++i )
	{
		if ( i == surv ) 
			continue;

		int diff = smallestDist - *( pDistances+i );
		// diff >= 0 if cur dist is smaller than the previously smallest dist
		smallestDist = isel( diff, *( pDistances+i ), smallestDist );
		nearestChar  = isel( diff, i, nearestChar );
	}

	AssertMsg1( smallestDist < 0x7FFFFFFF, "Failed to find a closest survivor to %s!\n", SurvivorCharacterName(surv)  );
	return (SurvivorCharacterType)(nearestChar);
}


//--------------------------------------------------------------------------------------------------------
class ClosestITActorScan
{
public:
	ClosestITActorScan( const Vector &spot, const CBaseCombatCharacter *ignore = NULL )
	{
		m_spot = spot;
		m_close = NULL;
		m_closeRangeSq = 99999999.9f;
		m_ignore = ignore;
	}

	bool operator() ( CBaseCombatCharacter *pActor )
	{
		if ( pActor == m_ignore )
			return true;

		if ( pActor->IsAlive() && pActor->IsIT() )
		{
			Vector to = pActor->WorldSpaceCenter() - m_spot;
			float rangeSq = to.LengthSqr();
			if ( rangeSq < m_closeRangeSq )
			{
				m_closeRangeSq = rangeSq;
				m_close = pActor;
			}
		}
		return true;
	}

	CBaseCombatCharacter *GetActor( void ) const
	{
		return m_close;
	}

	Vector m_spot;
	CBaseCombatCharacter *m_close;
	float m_closeRangeSq;
	const CBaseCombatCharacter *m_ignore;
};


//-----------------------------------------------------------------------------------------------------------------------------
class SurvivorBotPlaceholderCount
{
	int m_count;
public:
	SurvivorBotPlaceholderCount()
	{
		m_count = 0;
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( player->GetTeamNumber() == TEAM_SURVIVOR && player->IsBot() )
		{
			SurvivorBot *bot = dynamic_cast< SurvivorBot * >(player);
			if ( bot )
			{
				int humanSpectatorUserID = bot->GetHumanSpectatorUserID();
				if ( humanSpectatorUserID > 0 )
				{
					CTerrorPlayer *humanPlayer = ToTerrorPlayer( UTIL_PlayerByUserId( humanSpectatorUserID ) );
					if ( !humanPlayer )
					{
						++m_count;
					}
				}
			}
		}

		return true;
	}

	int Count( void ) const
	{
		return m_count;
	}
};


//-----------------------------------------------------------------------------------------------------------------------------
// returns the number of players on the team that are in the game or transitioning
int CDirector::GetPlayerCount( int teamNumber, PlayerCountType playerType ) const
{
	int transitioning, transitioned;
	TransitionedPlayerCount( &transitioning, &transitioned, teamNumber );
	int total = (transitioning - transitioned);

	if ( playerType == HUMAN_ONLY )
	{
		total += UTIL_HumansOnTeam( teamNumber );
	}
	else
	{
		total += GetGlobalTeam( teamNumber )->GetNumPlayers();

		if ( teamNumber == TEAM_SURVIVOR )
		{
			// remove any placeholder sbs, since their humans are already counted in the TransitionedPlayerCount call above
			SurvivorBotPlaceholderCount placeholders;
			ForEachTerrorPlayer( placeholders );

			total -= placeholders.Count();
		}
	}

	return total;
}


//-----------------------------------------------------------------------------------------------------------------------------
// returns the number of players on the team that are actually in the game
int CDirector::GetActivePlayerCount( int teamNumber, PlayerCountType playerType ) const
{
	if ( playerType == HUMAN_ONLY )
	{
		return UTIL_HumansOnTeam( teamNumber );
	}

	int total = GetGlobalTeam( teamNumber )->GetNumPlayers();

	if ( teamNumber == TEAM_SURVIVOR )
	{
		// remove any placeholder sbs, since they aren't really active
		SurvivorBotPlaceholderCount placeholders;
		ForEachTerrorPlayer( placeholders );

		total -= placeholders.Count();
	}

	return total;
}


//-----------------------------------------------------------------------------------------------------------------------------
bool CDirector::IsTeamFull( int teamNumber, PlayerCountType playerType ) const
{
	return Named::CDirector_IsTeamFull.Invoke( [&]() -> bool
	{
	int numPlayers = GetPlayerCount( teamNumber, playerType );

	switch ( teamNumber )
	{
	case TEAM_SURVIVOR:
		return ( numPlayers >= ZombieSurvivorLimit.GetInt() );
		break;
	case TEAM_ZOMBIE:
		if ( playerType == ALL_PLAYERS_PLUS_TANK )
		{
			return ( numPlayers >= GetMaxPlayerZombies() + 1 );
		}

		if ( playerType == HUMAN_ONLY && !CTerrorGameRules::HasPlayerControlledZombies() )
		{
			return true;
		}

		return ( numPlayers >= GetMaxPlayerZombies() );
	}
	return false;
	}, this, teamNumber, playerType );
}


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when given player has moved into a new nav area
*/
void CDirector::DiscardOrphanInfected()
{
	if ( !GetScriptedEventManager()->IsFinale() || GetVersusMode()->ShouldDiscardOrphanInfectedInFinale() )
	{
		DiscardOrphanScan discardOrphans;
		ForEachActor( discardOrphans );
	}
}

void CDirector::OnPlayerNavAreaChanged( CTerrorPlayer *player, CNavArea *enteredArea, CNavArea *leftArea )
{
	if ( player && player->IsAlive() )
	{
		// cull Infected that are out of the AAS
		if ( m_orphanTimer.IsElapsed() )
		{
			// throttle maximum rate this occurs
			m_orphanTimer.Start( 2.0f );

			DiscardOrphanInfected();
		}

		TheZombieManager->OnPlayerNavAreaChanged( player, enteredArea, leftArea );
	}
}


//--------------------------------------------------------------------------------------------------------
void CDirector::OnNavAreaRemoved( TerrorNavArea *area )
{
	// Either we're unloading a nav mesh, or one is being edited.  Either way, just blow our data away to be safe...
	m_ingressAreas.RemoveAll();
}

//--------------------------------------------------------------------------------------------------------
/**
* Return true if it is allowed to have an all-bot game (automated testing, etc.)
*/
bool CDirector::IsAllBotGame( void ) const
{
	return AllowAllBotGame.GetBool();
}

//--------------------------------------------------------------------------------------------------------
/**
* Return true if it is allowed to have an all-bot survivor team
*/
bool CDirector::IsAllBotSurvivorTeam( void ) const
{
	return allow_all_bot_survivor_team.GetBool();
}

//--------------------------------------------------------------------------------------------------------
/**
* Return the index of the map in the linear solo mode map sequence (0-N)
*/
int CDirector::GetMapNumber( void ) const
{
	return m_mapNumber;
}

int CDirector::GetMapArcValue( void ) const
{
	int result = GetMapNumber();
	// @HACKHACK: Sort this out: where to place maps in 4 map campaign in difficulty arc [7/16/2009 tom]
	char campaignTag = m_originalMapName[0];
	char mapTag = m_originalMapName[1];
	if ( campaignTag == 'c' && ( mapTag == '1' || mapTag == '3' ) )
	{
		result++;
	}
	else if ( IsPressDemoMode() && campaignTag == 'c' && mapTag == '5' )
	{
		char mapNumTag = m_originalMapName[3];
		result = (mapNumTag - '0') - 1;
	}
	return result;
}

//--------------------------------------------------------------------------------------------------------
int CDirector::GetAdditionalInfectedFlags( void ) const
{
	return GetChallengeMode()->GetAdditionalInfectedFlags();
}

//--------------------------------------------------------------------------------------------------------
class SetHealthBufferFunc
{
public:
	bool operator() ( CTerrorPlayer *player )
	{
		player->SetHealthBuffer( player->GetHealthBuffer() );
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
void CDirector::UpdateTempHealthDecayRate( void )
{
	float flCurrentDecayRate = PainPillsDecayRate.GetFloat();
	float flNewDecayRate = GetScriptValue( "TempHealthDecayRate", flCurrentDecayRate );

	if ( flNewDecayRate != flCurrentDecayRate )
	{
		// Health buffer is calculated from a base amount, start time and decay rate. If we change the
		// decay rate then we also need to reinitialize both the start time and amount so we don't have a discontinuity.
		SetHealthBufferFunc setBuffer;
		ForEachTerrorPlayer( setBuffer );

		// Need to update the cvar because it's replicated to the client for health hud display
		PainPillsDecayRate.SetValue( flNewDecayRate );
	}
}

//--------------------------------------------------------------------------------------------------------
/**
* Return minimum interval in seconds between mob spawns
*/
float CDirector::GetMobSpawnMinInterval( void ) const
{
	float scriptVal = -1.0f;
	if ( ( scriptVal = GetScriptValue( "MobSpawnMinTime", scriptVal ) ) != -1.0f )
	{
		return scriptVal;
	}
	switch( GetDifficulty() )
	{
	default:
	case DIFFICULTY_EASY:		
		return DirectorPrivate_ZombieMobSpawnMinTimeEasy.GetFloat();
	case DIFFICULTY_NORMAL:		
		return DirectorPrivate_ZombieMobSpawnMinTimeNormal.GetFloat();
	case DIFFICULTY_HARD:		
		return DirectorPrivate_ZombieMobSpawnMinTimeHard.GetFloat();
	case DIFFICULTY_IMPOSSIBLE:	
		return DirectorPrivate_ZombieMobSpawnMinTimeExpert.GetFloat();
	}
}


//--------------------------------------------------------------------------------------------------------
/**
* Return maximum interval in seconds between mob spawns
*/
float CDirector::GetMobSpawnMaxInterval( void ) const
{
	float scriptVal = -1.0f;
	if ( ( scriptVal = GetScriptValue( "MobSpawnMaxTime", scriptVal ) ) != -1.0f )
	{
		return scriptVal;
	}
	switch( GetDifficulty() )
	{
	default:
	case DIFFICULTY_EASY:		
		return DirectorPrivate_ZombieMobSpawnMaxTimeEasy.GetFloat();
	case DIFFICULTY_NORMAL:		
		return DirectorPrivate_ZombieMobSpawnMaxTimeNormal.GetFloat();
	case DIFFICULTY_HARD:		
		return DirectorPrivate_ZombieMobSpawnMaxTimeHard.GetFloat();
	case DIFFICULTY_IMPOSSIBLE:	
		return DirectorPrivate_ZombieMobSpawnMaxTimeExpert.GetFloat();
	}
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::AreAllSurvivorsInFinaleArea( void ) const
{
	SurvivorsInFinaleScan inFinaleArea;
	return ForEachTerrorPlayer( inFinaleArea );
}


//--------------------------------------------------------------------------------------------------------
int CDirector::GetMegaMobSize()
{
	int result = DirectorPrivate_ZombieMegaMobSize.GetInt();
	if ( result <= 1 )
	{
		return result;
	}
	return GetScriptValue( "MegaMobSize", result );
}


//--------------------------------------------------------------------------------------------------------
int CDirector::GetMaxPendingMobCount()
{
	return GetScriptValue( "MobMaxPending", 0 );
}


//--------------------------------------------------------------------------------------------------------
float CDirector::GetPanicWavePauseMin()
{
	float result = DirectorPrivate_DirectorPanicWavePauseMin.GetFloat();
	return GetScriptValue( "PanicWavePauseMin", result );
}


//--------------------------------------------------------------------------------------------------------
float CDirector::GetPanicWavePauseMax()
{
	float result = DirectorPrivate_DirectorPanicWavePauseMax.GetFloat();
	return GetScriptValue( "PanicWavePauseMax", result );
}


//--------------------------------------------------------------------------------------------------------
bool CDirector::ShouldPausePanicWhenRelaxing()
{
	return GetScriptValue( "PausePanicWhenRelaxing", 0 ) ? true : false;
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::ShouldLockTempo()
{
	int result = ( ( GetScriptedEventManager()->IsFinale() || GetSurvivalMode()->IsSurvivalRoundActive() || GetScriptedEventManager()->IsBattlefieldPanicEventActive() ||GetVersusMode()->ShouldLockTempoNonVirtual() || GetScavengeMode()->ShouldLockTempoNonVirtual() ) );
	return ( GetScriptValue( "LockTempo", result ) != 0 );
}



//--------------------------------------------------------------------------------------------------------
CInfoDirector::CInfoDirector()
{
}

CInfoDirector::~CInfoDirector()
{
}

void CInfoDirector::InputPanicEvent( inputdata_t &inputdata )
{
	TheDirector->OnMapInvokedPanicEvent( ToBasePlayer( inputdata.pActivator ) );
}
void CInfoDirector::InputScriptedPanicEvent( inputdata_t &inputdata )
{
	TheDirector->BeginLocalScript( inputdata.value.String() );
	TheDirector->OnMapInvokedPanicEvent( ToBasePlayer( inputdata.pActivator ), PANIC_EVENT_SCRIPTED );
}
void CInfoDirector::InputForcePanicEvent( inputdata_t &inputdata )
{
	TheDirector->OnMapInvokedPanicEvent( ToBasePlayer( inputdata.pActivator ), PANIC_EVENT_GENERIC_ALWAYS_ALLOW );
}
void CInfoDirector::InputEndCustomScriptedStage( inputdata_t &inputdata )
{
	TheDirector->GetScriptedEventManager()->EndCustomScriptedStage();
}

void CInfoDirector::InputForceSurvivorPositions( inputdata_t &inputdata )
{
	SurvivorCollector team;
	ForEachSurvivor( team );
	TheDirector->OnForceSurvivorPositions( team.m_survivor );
}

void CInfoDirector::InputReleaseSurvivorPositions( inputdata_t &inputdata )
{
	SurvivorCollector team;
	ForEachSurvivor( team );
	TheDirector->OnReleaseSurvivorPositions( team.m_survivor );
}

void CInfoDirector::InputStartIntro( inputdata_t &inputdata )
{
	TheDirector->OnStartIntro();
}

void CInfoDirector::InputFinishIntro( inputdata_t &inputdata )
{
	TheDirector->OnFinishIntro();
}

void CInfoDirector::InputFireConceptToAny( inputdata_t &inputdata )
{
	QueueSpeak( inputdata.value.String(), kDRT_ANY, inputdata.pActivator );
}

void CInfoDirector::InputIncrementTeamScore( inputdata_t &inputdata )
{
	const int iTeam = inputdata.value.Int();
	TheDirector->IncrementScavengeTeamScore( iTeam );
}

void CInfoDirector::InputBeginScript( inputdata_t &data )
{
	TheDirector->BeginLocalScript( data.value.String() );
}

void CInfoDirector::InputEndScript( inputdata_t &data )
{
	TheDirector->EndLocalScript();
}

void CInfoDirector::InputOpenJournalForWrite( inputdata_t &data )
{
	TheDirector->AccessJournal()->OpenCategoryForWrite( data.value.String() );
}
void CInfoDirector::InputWriteToJournal( inputdata_t &data )
{
	TheDirector->AccessJournal()->WriteToJournal( data.value.String() );
}
void CInfoDirector::InputExecuteJournalCategory( inputdata_t &data )
{
	TheDirector->AccessJournal()->ExecuteJournalCategory( data.value.String() );
}

void CInfoDirector::InputEnableTankFrustration( inputdata_t &inputdata )
{
	TheDirector->SetTankFrustrationEnabled(true);
}

void CInfoDirector::InputDisableTankFrustration( inputdata_t &inputdata )
{
	TheDirector->SetTankFrustrationEnabled(false);
}

void CInfoDirector::OnGameplayStart()
{
	m_OnGameplayStart.FireOutput( NULL, this );
}

void CInfoDirector::OnPanicEventFinished()
{
	m_OnPanicEventFinished.FireOutput( NULL, this );
}

void CInfoDirector::OnCustomPanicStageFinished()
{
	m_OnCustomPanicStageFinished.FireOutput( NULL, this );
}

void CInfoDirector::OnTeamScored()
{
	m_OnTeamScored.FireOutput( NULL, this );
}

void CInfoDirector::OnScavengeRoundStart()
{
	m_OnScavengeRoundStart.FireOutput( NULL, this );
}

void CInfoDirector::OnScavengeOvertimeStart()
{
	m_OnScavengeOvertimeStart.FireOutput( NULL, this );
}

void CInfoDirector::OnScavengeOvertimeCancel()
{
	m_OnScavengeOvertimeCancel.FireOutput( NULL, this );
}

void CInfoDirector::OnScavengeTimerExpired()
{
	m_OnScavengeTimerExpired.FireOutput( NULL, this );
}

void CInfoDirector::OnScavengeIntensityChanged( int nIntensityLevel )
{
	m_OnScavengeIntensityChanged.Set( nIntensityLevel, NULL, this );
}


//--------------------------------------------------------------------------------------------------------
// NOTE: nEventNumber is 0-based, while the labels for these start at 1 in the fgd
void CInfoDirector::OnUserDefinedScriptEvent( int nEventNumber )
{
	if ( nEventNumber >= 0 && nEventNumber < MAX_USER_DEFINED_SCRIPT_EVENTS )
	{
		m_OnOnUserDefinedScriptEvent[nEventNumber].FireOutput( this, this );
	}
}


//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( info_director, CInfoDirector );


//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CInfoDirector )
DEFINE_INPUTFUNC( FIELD_VOID, "PanicEvent", InputPanicEvent ),
DEFINE_INPUTFUNC( FIELD_STRING, "ScriptedPanicEvent", InputScriptedPanicEvent ),
DEFINE_INPUTFUNC( FIELD_VOID, "ForcePanicEvent", InputForcePanicEvent ),
DEFINE_INPUTFUNC( FIELD_VOID, "EndCustomScriptedStage", InputEndCustomScriptedStage ),
DEFINE_INPUTFUNC( FIELD_VOID, "ForceSurvivorPositions", InputForceSurvivorPositions ),
DEFINE_INPUTFUNC( FIELD_VOID, "ReleaseSurvivorPositions", InputReleaseSurvivorPositions ),
DEFINE_INPUTFUNC( FIELD_VOID, "StartIntro", InputStartIntro ),
DEFINE_INPUTFUNC( FIELD_VOID, "FinishIntro", InputFinishIntro ),
DEFINE_INPUTFUNC( FIELD_STRING, "FireConceptToAny", InputFireConceptToAny ),
DEFINE_INPUTFUNC( FIELD_INTEGER, "IncrementTeamScore", InputIncrementTeamScore ),
DEFINE_INPUTFUNC( FIELD_STRING, "BeginScript", InputBeginScript ),
DEFINE_INPUTFUNC( FIELD_VOID, "EndScript", InputEndScript ),
DEFINE_INPUTFUNC( FIELD_STRING, "CreateNewJournal", InputOpenJournalForWrite ),
DEFINE_INPUTFUNC( FIELD_STRING, "WriteToJournal", InputWriteToJournal ),
DEFINE_INPUTFUNC( FIELD_STRING, "ExecuteJournal", InputExecuteJournalCategory ),
DEFINE_INPUTFUNC( FIELD_VOID, "EnableTankFrustration", InputEnableTankFrustration ),
DEFINE_INPUTFUNC( FIELD_VOID, "DisableTankFrustration", InputDisableTankFrustration ),
DEFINE_OUTPUT( m_OnGameplayStart, "OnGameplayStart" ),
DEFINE_OUTPUT( m_OnPanicEventFinished, "OnPanicEventFinished" ),
DEFINE_OUTPUT( m_OnCustomPanicStageFinished, "OnCustomPanicStageFinished" ),
DEFINE_OUTPUT( m_OnTeamScored, "OnTeamScored" ),

DEFINE_OUTPUT( m_OnScavengeRoundStart, "OnScavengeRoundStart" ),
DEFINE_OUTPUT( m_OnScavengeOvertimeStart, "OnScavengeOvertimeStart" ),
DEFINE_OUTPUT( m_OnScavengeOvertimeCancel, "OnScavengeOvertimeCancel" ),
DEFINE_OUTPUT( m_OnScavengeTimerExpired, "OnScavengeTimerExpired" ),
DEFINE_OUTPUT( m_OnScavengeIntensityChanged, "OnScavengeIntensityChanged" ),

DEFINE_OUTPUT( m_OnOnUserDefinedScriptEvent[0], "OnUserDefinedScriptEvent1" ),
DEFINE_OUTPUT( m_OnOnUserDefinedScriptEvent[1], "OnUserDefinedScriptEvent2" ),
DEFINE_OUTPUT( m_OnOnUserDefinedScriptEvent[2], "OnUserDefinedScriptEvent3" ),
DEFINE_OUTPUT( m_OnOnUserDefinedScriptEvent[3], "OnUserDefinedScriptEvent4" ),

END_DATADESC()

//--------------------------------------------------------------------------------------------------------
void CDirector::OnGameplayStart( void )
{
	SpawnAllScavengeItems();

	CInfoDirector *trigger = dynamic_cast<CInfoDirector *>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
	if ( trigger )
	{
		trigger->OnGameplayStart();
	}

	GetScavengeMode()->OnGameplayStart();
	GetSurvivalMode()->OnGameplayStart();
	GetChallengeMode()->OnGameplayStart();
}

//--------------------------------------------------------------------------------------------------------
bool CDirector::OnMapInvokedPanicEvent( CBasePlayer *pPlayerActivator, panic_event_reason_t reason )
{
	ThreeState_t gameModeOverride;

	gameModeOverride = GetSurvivalMode()->OnMapInvokedPanicEventNonVirtual( pPlayerActivator, reason );
	if ( gameModeOverride != TRS_NONE )
	{
		return ( gameModeOverride == TRS_TRUE );
	}

	return GetScriptedEventManager()->OnMapInvokedPanicEventNonVirtual( pPlayerActivator, reason );
}

//--------------------------------------------------------------------------------------------------------
void CDirector::OnCustomPanicStageFinished( void )
{
	CInfoDirector *trigger = dynamic_cast<CInfoDirector *>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
	if ( trigger )
	{
		trigger->OnCustomPanicStageFinished();
	}
}

//--------------------------------------------------------------------------------------------------------
void CDirector::OnStartIntro( void )
{
	TerrorGameRules()->SetInIntro( true );
	m_bIsPlayingIntro = true;

	GetScavengeMode()->OnStartIntro();

	CBaseEntity *pBranch = gEntList.FindEntityByName( NULL, "branch_zoey" );
	if ( pBranch )
	{
		m_iIntroActor = INVALID_SURVIVOR_CHARACTER;
		m_bSetIntroActor = true;
	}
}

class PlayerShowMOTDAfterIntro
{
public:
	PlayerShowMOTDAfterIntro( void )
	{

	}

	bool operator() ( CBasePlayer *player )
	{
		if ( player->IsBot() )
			return true;

		CTerrorPlayer *pTerrorPlayer = dynamic_cast<CTerrorPlayer *>(player);

		if( pTerrorPlayer )
		{
			if ( pTerrorPlayer->WantsMOTD() )
			{
				pTerrorPlayer->ShowHostDetails();
			}
		}

		return true;
	}
};

class PlayerStopCustomSequence
{
public:
	PlayerStopCustomSequence() {}

	bool operator() ( CBasePlayer *player )
	{

		CTerrorPlayer *pTerrorPlayer = dynamic_cast<CTerrorPlayer *>(player);
		if( pTerrorPlayer )
		{
			pTerrorPlayer->GetPlayerAnimState()->CancelCustomSequence();
		}

		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void CDirector::OnFinishIntro( void )
{
	return Named::CDirector_OnFinishIntro.Invoke( [&]() -> void
	{
	TerrorGameRules()->SetInIntro( false );
	m_bIsPlayingIntro = false;

	if ( !InSecondHalfOfRound() )
	{
		PlayerShowMOTDAfterIntro allplayers;
		ForEachPlayer( allplayers );
	}

	PlayerStopCustomSequence stopCustomSequence;
	ForEachSurvivor( stopCustomSequence );

	GetScavengeMode()->OnFinishIntro();
	}, this );
}

//--------------------------------------------------------------------------------------------------------
void CDirector::OnIncrementTeamScore( void )
{
	// For now, send an output to the map so Ido can track it.
	CInfoDirector *trigger = dynamic_cast<CInfoDirector *>( gEntList.FindEntityByClassname( NULL, "info_director" ) );
	if ( trigger )
	{
		trigger->OnTeamScored();
	}
}


//--------------------------------------------------------------------------------------------------------
void CDirector::AuditActivePipeBombs( void )
{
	if ( !m_pipeBombUpdateTimer.IsElapsed() )
	{
		return;
	}

	m_pipeBombUpdateTimer.Start( 1.0f );

	m_activePipeBombVector.RemoveAll();

	CBaseEntity *bomb;
	for( bomb = gEntList.FindEntityByClassname( NULL, "pipe_bomb_projectile" );
		bomb;
		bomb = gEntList.FindEntityByClassname( bomb, "pipe_bomb_projectile" ) )
	{
		m_activePipeBombVector.AddToTail( bomb );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
* Return active (beeping) pipe bomb closest to the given position
*/
CBaseEntity *CDirector::GetClosestActivePipeBomb( const Vector &pos ) const
{
	CBaseEntity *closeBomb = NULL;
	float closeRangeSq = FLT_MAX;

	FOR_EACH_VEC( m_activePipeBombVector, it )
	{
		CBaseEntity *bomb = m_activePipeBombVector[ it ];

		if ( bomb )
		{
			float rangeSq = ( bomb->GetAbsOrigin() - pos ).LengthSqr();

			if ( rangeSq < closeRangeSq )
			{
				closeRangeSq = rangeSq;
				closeBomb = bomb;
			}
		}
	}

	return closeBomb;
}


//----------------------------------------------------------------------------------------------------------
class VantagePointScan
{
public:
	VantagePointScan( TerrorNavArea *lookAtArea, float maxRangeToLookAtArea )
	{
		m_lookAtArea = lookAtArea;
		m_maxRangeToLookAtArea = maxRangeToLookAtArea;
		m_vantageArea = NULL;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if ( area->IsCompletelyVisible( m_lookAtArea ) )
		{
			if ( m_maxRangeToLookAtArea < 0.0f || ( area->GetCenter() - m_lookAtArea->GetCenter() ).IsLengthLessThan( m_maxRangeToLookAtArea ) )
			{
				if ( m_vantageArea )
				{
					if ( m_vantageArea->GetCostSoFar() > area->GetCostSoFar() )
					{
						// we can reach this vantage point faster
						m_vantageArea = area;
					}
				}
				else
				{
					m_vantageArea = area;
				}
			}
		}

		const float farPastRange = 500.0f;
		if ( m_vantageArea && area->GetCostSoFar() - m_vantageArea->GetCostSoFar() > farPastRange )
		{
			// we're searching far past a known good vantage area, stop
			return false;
		}

		return true;
	}

	TerrorNavArea *m_lookAtArea;
	float m_maxRangeToLookAtArea;
	TerrorNavArea *m_vantageArea;
};


//----------------------------------------------------------------------------------------------------------
// return true if survivors are allowed to win the current map and transition to next
bool CDirector::SurvivorsCanLevelChange( void )
{
	return GetVersusMode()->SurvivorsCanLevelChange();
}


bool MissionWon::operator()( CTerrorPlayer *player )
{
	player->OnMissionWon();
	return true;
}

//----------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------
class AreNoSurvivorsInCombat
{
public:
	bool operator() ( CTerrorPlayer *survivor )
	{
		return !survivor->IsInCombat();
	}
};

/**
* Return true if CTerrorPlayer::IsInCombat() is true for any Survivor
*/
bool CDirector::IsAnySurvivorInCombat( void ) const
{
	AreNoSurvivorsInCombat idleTest;
	return !ForEachSurvivor( idleTest );
}

//-----------------------------------------------------------------------------

static const char *ppszScriptNames[ CDirector::NUM_SCRIPT_LEVELS ] = 
{
	"DirectorScript",
	"MapScript",
	"LocalScript",
	"ChallengeScript",
};

void CDirector::InitChallengeScope( void )
{
	if ( m_Scripts[0].GetVM() )
	{
		TermScriptLevel( CHALLENGE_SCRIPT );
		m_Scripts[CHALLENGE_SCRIPT].Init( ppszScriptNames[CHALLENGE_SCRIPT], m_Scripts[MAP_SCRIPT] );
	}
	else
	{
		m_Scripts[CHALLENGE_SCRIPT].Nullify();
		m_hScriptUpdateFuncs[CHALLENGE_SCRIPT] = NULL;
	}
}

void ScriptCollectGarbage()
{
	if ( IsDebug() || developer.GetInt() )
	{
		static int counter;
		g_pScriptVM->CollectGarbage( CFmtStr( "OrphanedData_%d", ++counter ), true );
	}
	else
	{
		g_pScriptVM->CollectGarbage();
	}
}

bool CDirector::InitScripts()
{
	int i;
	m_ScriptUpdateTimer.Invalidate();
	if ( m_Scripts[0].GetVM() )
	{
		TermScripts();

		for ( i = 0; i <= LOCAL_SCRIPT; i++ )
		{
			if ( !m_Scripts[i].IsInitialized() )
			{
				if ( i == BASE_SCRIPT )
				{
					m_Scripts[i].Init( ppszScriptNames[i] );
				}
				else
				{
					m_Scripts[i].Init( ppszScriptNames[i], m_Scripts[i - 1] );
				}
			}
		}

		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::NO_PREFERENCE, "SPAWN_NO_PREFERENCE" );
		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::ANYWHERE, "SPAWN_ANYWHERE" );
		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::BEHIND_SURVIVORS, "SPAWN_BEHIND_SURVIVORS" );
		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::NEAR_IT_VICTIM, "SPAWN_NEAR_IT_VICTIM" );
		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::SPECIALS_IN_FRONT_OF_SURVIVORS, "SPAWN_SPECIALS_IN_FRONT_OF_SURVIVORS" );
		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::SPECIALS_ANYWHERE, "SPAWN_SPECIALS_ANYWHERE" );
		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::FAR_AWAY_FROM_SURVIVORS, "SPAWN_FAR_AWAY_FROM_SURVIVORS" );
		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::ABOVE_SURVIVORS, "SPAWN_ABOVE_SURVIVORS" );
		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::IN_FRONT_OF_SURVIVORS, "SPAWN_IN_FRONT_OF_SURVIVORS" );
		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::VERSUS_FINALE_DISTANCE, "SPAWN_VERSUS_FINALE_DISTANCE" );
		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::LARGE_VOLUME, "SPAWN_LARGE_VOLUME" );
		VScriptAddEnumToScope_( m_Scripts[0], ZombieManager::NEAR_POSITION, "SPAWN_NEAR_POSITION" );

		VScriptAddEnumToScope( m_Scripts[0], ZOMBIE_WITCH );
		VScriptAddEnumToScope( m_Scripts[0], ZOMBIE_TANK );

		GetScriptedEventManager()->InitScriptsNonVirtual();
		GetChallengeMode()->InitScriptsNonVirtual();

		RunScript( "director_base", BASE_SCRIPT );

		// Give spawned entities a chance to register their game event callbacks
		CBaseEntity *pEntity = gEntList.FirstEnt();
		while ( pEntity )
		{
			if ( pEntity->m_ScriptScope.IsInitialized() )
			{
				CollectGameEventCallbacksInScope( pEntity->GetScriptScope() );
			}
			pEntity = gEntList.NextEnt( pEntity );
		}

		return true;
	}
	else
	{
		for ( i = 0; i < NUM_SCRIPT_LEVELS; i++ )
		{
			m_Scripts[i].Nullify();
			m_hScriptUpdateFuncs[i] = NULL;
		}
		m_ScriptOptionsTable.Nullify();
	}
	return false;
}

//-----------------------------------------------------------------------------
void CDirector::TermScriptLevel( int scriptLevel )
{
	if ( scriptLevel < BASE_SCRIPT || scriptLevel >= NUM_SCRIPT_LEVELS )
		return;

	if ( scriptLevel == CHALLENGE_SCRIPT )
	{
		GetChallengeMode()->TermScripts();
	}

	m_Scripts[scriptLevel].Term();
	if ( m_hScriptUpdateFuncs[scriptLevel] )
	{
		g_pScriptVM->ReleaseFunction( m_hScriptUpdateFuncs[scriptLevel] );
		m_hScriptUpdateFuncs[scriptLevel] = NULL;
	}
}

//-----------------------------------------------------------------------------

void CDirector::TermScripts()
{
	ScriptCollectGarbage();
	int i;
	ClearScriptGameEventListeners();
	if ( m_Scripts[0].GetVM() )
	{
		if ( m_Scripts[0].IsInitialized() )
		{
			for ( i = 0; i < NUM_SCRIPT_LEVELS; i++ )
			{
				TermScriptLevel( i );
			}
			m_ScriptOptionsTable.Term();
		}
	}
	else
	{
		for ( i = 0; i < NUM_SCRIPT_LEVELS; i++ )
		{
			m_Scripts[i].Nullify();
			m_hScriptUpdateFuncs[i] = NULL;
		}
		m_ScriptOptionsTable.Nullify();
	}
	ScriptCollectGarbage();
}

//-----------------------------------------------------------------------------

void CDirector::RunScript( const char *pszScriptList, ScriptLevels_t level )
{
	UTIL_LogPrintf( "CDirector::RunScript, %s, level: %d\n", pszScriptList, level );

	if ( !m_Scripts[0].IsInitialized() )
	{
		InitScripts();
	}

	char szScriptList[1024];
	V_strncpy( szScriptList, pszScriptList, ARRAYSIZE(szScriptList) - 1 );
	char *pszScript;
	char *pszScan = szScriptList;

	for (;;)
	{
		while ( *pszScan && V_isspace( *pszScan ) )
		{
			pszScan++;
		}

		if ( !*pszScan )
		{
			break;
		}

		pszScript = pszScan;

		while ( *pszScan && ( V_isalnum( *pszScan ) || *pszScan == '_' ) )
		{
			pszScan++;
		}

		if ( pszScript == pszScan )
		{
			DevWarning( "Bad character in script list (%s)\n", pszScriptList );
			break;
		}

		char saved = *pszScan;
		*pszScan = 0;

		VScriptServerRunScript( pszScript, m_Scripts[level], true );

		if ( saved == '.' )
		{
			DevWarning( "File extension found in script list (%s)\nScript names should not contain extensions.\n", pszScriptList );
			saved = ' ';
		}

		*pszScan = saved;
	}

	PostRunScript();
}

//-----------------------------------------------------------------------------

bool CDirector::RunSingleScript( const char *pszScript, ScriptLevels_t level )
{
	UTIL_LogPrintf( "CDirector::RunSingleScript, %s, level: %d\n", pszScript, level );

	if ( !m_Scripts[0].IsInitialized() )
	{
		InitScripts();
	}

	bool bResult = VScriptServerRunScript( pszScript, m_Scripts[level], true );

	PostRunScript();

	return bResult;
}

//-----------------------------------------------------------------------------

void CDirector::BeginLocalScript( const char *pszScriptList )
{
	EndLocalScript();
	RunScript( pszScriptList, LOCAL_SCRIPT );
}

void CDirector::PostRunScript()
{
	m_ScriptOptionsTable.Term();

	ScriptVariant_t directorOptionsTable;
	HSCRIPT hScriptOptionsTable;

	if (m_Scripts[BASE_SCRIPT].Call( "GetDirectorOptions", &directorOptionsTable ) == SCRIPT_DONE)
		if ( directorOptionsTable.AssignTo( &hScriptOptionsTable ) )
			m_ScriptOptionsTable.Init( hScriptOptionsTable );

	int i;
	for ( i = 0; i < NUM_SCRIPT_LEVELS; i++ )
	{
		if ( m_hScriptUpdateFuncs[i] )
		{
			g_pScriptVM->ReleaseFunction( m_hScriptUpdateFuncs[i] );
		}
		m_hScriptUpdateFuncs[i] = m_Scripts[i].LookupFunction( "Update", true );
		CollectGameEventCallbacksInScope( m_Scripts[i] );
	}
}

void CDirector::EndLocalScript()
{
	if ( m_Scripts[LOCAL_SCRIPT].IsInitialized() && m_ScriptOptionsTable.GetVM() )
	{
		m_Scripts[LOCAL_SCRIPT].Term();
		if ( m_Scripts[MAP_SCRIPT].ValueExists( ppszScriptNames[LOCAL_SCRIPT] ) )
		{
			Warning( "Failed to correctly clean up local script" );
			m_Scripts[MAP_SCRIPT].ClearValue( ppszScriptNames[LOCAL_SCRIPT] );
		}
		m_Scripts[LOCAL_SCRIPT].Init( ppszScriptNames[LOCAL_SCRIPT], m_Scripts[MAP_SCRIPT] );

		m_ScriptOptionsTable.Term();

		PostRunScript();
	}
}

float CDirector::GetScriptValue( const char *pszName, float value )
{
	return Named::CDirector_GetScriptValueFloat.Invoke( [&]() -> float
	{
	// @OPTIMIZE: This is certainly a future optimization concern. Probably will handle within the ivscript framework. [2/12/2009 tom]
	if ( m_ScriptOptionsTable.IsInitialized() && m_ScriptOptionsTable.GetVM() )
	{
		ScriptVariant_t variantValue;
		if ( m_ScriptOptionsTable.GetValue( pszName, &variantValue ) )
		{
			if ( variantValue.AssignTo( &value ) )
			{
				Assert( !(variantValue.GetFlags() & SV_FREE) );
			}
			else
			{
				// No need to release if assign worked, as it therefore must be a scalar type
				m_ScriptOptionsTable.ReleaseValue( variantValue );
			}
		}
	}
	return value;
	}, this, pszName, value );
}

int CDirector::GetScriptValue( const char *pszName, int value )
{
	return Named::CDirector_GetScriptValueInt.Invoke( [&]() -> int
	{
	// @OPTIMIZE: This is certainly a future optimization concern. Probably will handle within the ivscript framework. [2/12/2009 tom]
	if ( m_ScriptOptionsTable.IsInitialized() && m_ScriptOptionsTable.GetVM() )
	{
		ScriptVariant_t variantValue;
		if ( m_ScriptOptionsTable.GetValue( pszName, &variantValue ) )
		{
			if ( variantValue.AssignTo( &value ) )
			{
				Assert( !(variantValue.GetFlags() & SV_FREE) );
			}
			else
			{
				// No need to release if assign worked, as it therefore must be a scalar type
				m_ScriptOptionsTable.ReleaseValue( variantValue );
			}
		}
	}
	return value;
	}, this, pszName, value );
}

Vector CDirector::GetScriptValue( const char *pszName, Vector value )
{
	return Named::CDirector_GetScriptValueVector.Invoke( [&]() -> Vector
	{
	if ( m_ScriptOptionsTable.IsInitialized() && m_ScriptOptionsTable.GetVM() )
	{
		ScriptVariant_t variantValue;
		if ( m_ScriptOptionsTable.GetValue( pszName, &variantValue ) )
		{
			if ( !variantValue.AssignTo( &value ) )
			{
				m_ScriptOptionsTable.ReleaseValue( variantValue );
			}
		}
	}
	return value;
	}, this, pszName, value );
}

const char *CDirector::GetScriptValue( const char *pszName, const char *pDefault, char *pBuffer, int nBufferBytes )
{
	return Named::CDirector_GetScriptValueString.Invoke( [&]() -> const char *
	{
	// @OPTIMIZE: This is certainly a future optimization concern. Probably will handle within the ivscript framework. [2/12/2009 tom]
	const char *pResult = pDefault;
	if ( m_ScriptOptionsTable.IsInitialized() && m_ScriptOptionsTable.GetVM() )
	{
		ScriptVariant_t variantValue;
		if ( m_ScriptOptionsTable.GetValue( pszName, &variantValue ) )
		{
			Q_strncpy( pBuffer, variantValue, nBufferBytes );
			m_ScriptOptionsTable.ReleaseValue( variantValue );
			pResult = pBuffer;
		}
	}
	return pResult;
	}, this, pszName, pDefault, pBuffer, nBufferBytes );
}

CScriptScope *CDirector::GetScriptScope( ScriptLevels_t level )
{
	if ( level > 0 && level < NUM_SCRIPT_LEVELS )
	{
		return &m_Scripts[ level ];
	}
	return NULL;
}

void CDirector::ResetMobTimer()
{ 
	m_mobSpawnTimer.Start( 0 );
}

void CDirector::ResetSpecialTimers()
{
	for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; i++)
		m_inhibitSpawnTimer[ i ].Start(0);
	for ( int i = 0; i < GetNumSpecialSlots(); i++)
		m_specialSlots[ i ].Start(0);
}

void CDirector::PlayMegaMobWarningSounds() 
{
	GetScriptedEventManager()->PlayMegaMobWarningSounds();
}

// Script letting us know that now is a good time for the survivors to hand out an item
void CDirector::L4D1SurvivorGiveItem()
{
	m_bScriptRequestingL4D1SurvivorItemGive = true;
}

// bots can poll here to see if the script wants them to give out an item. If it is, return true which assigns them the task of giving it out
bool CDirector::L4D1SurvivorClaimItemGiveIfSet( void )
{
	if ( m_bScriptRequestingL4D1SurvivorItemGive )
	{
		m_bScriptRequestingL4D1SurvivorItemGive = false;
		return true;
	}

	return false;
}

//---------------------------------------------------------
//---------------------------------------------------------
bool CDirector::IsLocationFoggedToSurvivors( const Vector &vecLocation ) const
{
	if( !GetScriptValue( "ZombieSpawnInFog", DirectorPrivate_DirectorUseFogSpawning.GetBool() ) )
	{
		// Unless this is explicity enabled, behave as Left4Dead always has.
		return false;
	}

	float flFogDistSqr;

	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( FNullEnt( player->edict() ) )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if( !player->IsConnected() )
			continue;

		if( !player->IsOnASurvivorTeam() )
			continue;

		fogparams_t fog;
		player->GetFogParams( &fog );
		flFogDistSqr = fog.farz;
		flFogDistSqr = Square( flFogDistSqr );

		if( player->GetAbsOrigin().DistToSqr( vecLocation ) < flFogDistSqr )
			return false;
	}

	return true;
}

void CDirector::UpdateTempo()
{
	// once you hit the finale or survival, or in vs, it's BUILD_UP all the way
	if ( ShouldLockTempo() )
	{
		m_tempoState = BUILD_UP;
	}
	else
	{
		//
		// Manage the tempo of the drama and intensity of the experience
		//
		switch( m_tempoState )
		{
		case BUILD_UP:
			{
				if ( m_tempoTimer.IsElapsed() )
				{
					// monitor intensity and adjust pacing as needed
					if ( GetMaximumIntensity() >= GetIntensityThreshold() )
					{
						// reached peak intensity - sustain for a time
						UTIL_LogPrintf( "------------------------------ Director state change BUILD_UP -> SUSTAIN_PEAK\n" );
						m_tempoState = SUSTAIN_PEAK;
						m_tempoTimer.Start( RandomFloat( GetSustainPeakMinTime(), GetSustainPeakMaxTime() ) );

						OnTempoPeaked();
					}
				}
				break;
			}

		case SUSTAIN_PEAK:
			{
				// stay at peak for a set amount of time
				if ( m_tempoTimer.IsElapsed() )
				{
					UTIL_LogPrintf( "------------------------------ Director state change SUSTAIN_PEAK -> PEAK_FADE\n" );
					m_tempoState = PEAK_FADE;

					CTerrorPlayer *leader = GetTacticalServices()->GetHighestFlowSurvivor();
					m_relaxFlowAnchor = ( leader ) ? leader->GetFlowDistance() : INVALID_FLOW;
				}

				break;
			}

		case PEAK_FADE:
			{
				// We can't start the relax timer until the peak has played itself out and we've calmed down a bit.
				// Otherwise, fighting off the last group of peak zombies will eat up our relaxing time.
				// Also, we need to wait until the current wave finishes spawning.
				// PeakFade is still "IsTempoRelaxing()"
				CTerrorPlayer *leader = GetTacticalServices()->GetHighestFlowSurvivor();

				if ( ( !IsTankInPlay() && GetMaximumIntensity() < GetIntensityRelaxThreshold() ) || ( leader && m_relaxFlowAnchor != INVALID_FLOW && leader->GetFlowDistance() > m_relaxFlowAnchor + GetRelaxMaxFlowTravel() ) )
				{
					UTIL_LogPrintf( "------------------------------ Director state change PEAK_FADE -> RELAX\n" );
					m_tempoState = RELAX;
					m_tempoTimer.Start( RandomFloat( GetRelaxMinInterval(), GetRelaxMaxInterval() ) );

					m_relaxFlowAnchor = ( leader ) ? leader->GetFlowDistance() : INVALID_FLOW;

					CL4D_GameStats.Event_DirectorRelaxed();
				}
				break;
			}

		case RELAX:
			{
				CTerrorPlayer *leader = GetTacticalServices()->GetHighestFlowSurvivor();

				// We get to relax for a time, unless we've run too far ahead
				if ( m_tempoTimer.IsElapsed() || ( leader && m_relaxFlowAnchor != INVALID_FLOW && ( leader->GetFlowDistance() > m_relaxFlowAnchor + GetRelaxMaxFlowTravel() ) ) )
				{
					// time to build up tension again
					UTIL_LogPrintf( "------------------------------ Director state change RELAX -> BUILD_UP\n" );
					m_tempoState = BUILD_UP;
					m_tempoTimer.Start( GetBuildUpMinInterval() );
				}
				break;
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
float CDirector::GetTimeUntilNextGhostWave( float deadTime )
{
	if ( !HasAnySurvivorLeftSafeArea() )
		return DirectorSpecialSpawnDelay.GetFloat();

	int maxDelay = -1.0f; // paused by default

	if ( m_ghostWaveTimer.HasStarted() )
	{
		if ( m_ghostWaveTimer.IsElapsed() )
		{
			if ( GetScriptedEventManager()->IsFinale() )
			{
				m_ghostWaveTimer.Start( ZombieGhostFinaleSpawnInterval.GetFloat() );
			}
			else if ( m_tankCount == 0 )
			{
				m_ghostWaveTimer.Start( ZombieGhostSpawnInterval.GetFloat() );
			}
		}

		maxDelay = MAX( 1, m_ghostWaveTimer.GetRemainingTime() );
	}

	if ( ZombieGhostGroupSpawn.GetBool() && deadTime > 0.0f )
	{
		const int LongestWait = ZombieGhostSpawnInterval.GetInt() - (int)deadTime;
		if ( maxDelay > LongestWait )
		{
			maxDelay = LongestWait;
			m_ghostWaveTimer.Start( maxDelay );	// Re-start the timer with the shorter duration
			//Warning( "Shortening PZ wave time to %d\n", maxDelay );
		}
	}

	return maxDelay;
}

bool CDirector::UpdateTransition()
{
	// if the map just transitioned and we are in the process of restoring the state of the world, wait
	if ( ProcessTransitionRestoration() )
	{
		if ( !m_hasAnySurvivorLeftSafeArea )
		{
			// check for scenario restarts
			UpdateScenarioState();

			// Note when Survivors leave the initial spawn area or a checkpoint.
			// If a survivor leaves the checkpoint while another is loading (or has crashed/disconnected
			// while loading), this starts the game, lets the placeholder SB follow along, and allows
			// mobs, specials, etc for the survivor(s) making their way through the map.
			CheckForSurvivorsLeavingSafeArea();
			return false;
		}
	}
	return true;
}

DirectorHealthkitConversionMode_t CDirector::GetHealthkitConversionMode( float *pPercentageIfFixed ) 
{ 
	DirectorHealthkitConversionMode_t mode = GetVersusMode()->GetHealthkitConversionMode( pPercentageIfFixed ); 
	if ( mode != DHCM_DEFAULT )
	{
		return mode;
	}
	return DHCM_DYNAMIC_CONVERSION; 
}

void CDirector::OnInfectedKilled( const CBaseCombatCharacter* pInfected, const CTakeDamageInfo& info )
{
	GetChallengeMode()->OnInfectedKilled( pInfected, info );
}

//=========================================================
//=========================================================
class CLogicDirectorQuery : public CPointEntity
{
public:
	DECLARE_CLASS( CLogicDirectorQuery, CPointEntity );

	virtual void	Spawn();
	void QueryThink( void );

	void			InputHowAngry( inputdata_t &inputdata );
	COutputInt		m_OutAnger;
	COutputEvent	m_On20SecondsToMob;
	COutputEvent	m_On60SecondsToMob;

	DECLARE_DATADESC();

private:
	int		m_nMinRemapVal;
	int		m_nMaxRemapVal;
	int		m_nNoise;
	bool	m_bDidFire20SecondsToMob;
	bool	m_bDidFire60SecondsToMob;
};

LINK_ENTITY_TO_CLASS( logic_director_query, CLogicDirectorQuery );

BEGIN_DATADESC( CLogicDirectorQuery )
DEFINE_KEYFIELD( m_nMinRemapVal, FIELD_INTEGER, "minAngerRange" ),
DEFINE_KEYFIELD( m_nMaxRemapVal, FIELD_INTEGER, "maxAngerRange" ),
DEFINE_KEYFIELD( m_nNoise, FIELD_INTEGER, "noise" ),
DEFINE_INPUTFUNC( FIELD_VOID, "HowAngry", InputHowAngry ),
DEFINE_OUTPUT( m_OutAnger, "OutAnger" ),
DEFINE_OUTPUT( m_On20SecondsToMob, "On20SecondsToMob" ),
DEFINE_OUTPUT( m_On60SecondsToMob, "On60SecondsToMob" ),
DEFINE_THINKFUNC( QueryThink ),
END_DATADESC()

//---------------------------------------------------------
//---------------------------------------------------------
void CLogicDirectorQuery::Spawn()
{
	BaseClass::Spawn();
	m_bDidFire20SecondsToMob = false;
	m_bDidFire60SecondsToMob = false;
	SetThink( &CLogicDirectorQuery::QueryThink );
	SetNextThink( 0.1f );
}

//---------------------------------------------------------
//---------------------------------------------------------
void CLogicDirectorQuery::QueryThink()
{
	float flTimeToMob = TheDirector->GetTimeUntilNextMob();
	if( m_bDidFire20SecondsToMob )
	{
		if( flTimeToMob > 20.0f )
		{
			m_bDidFire20SecondsToMob = false;
		}
	}
	else
	{
		if( flTimeToMob <= 20.0f )
		{
			m_On20SecondsToMob.FireOutput( this, this );
			m_bDidFire20SecondsToMob = true;
		}
	}

	if( m_bDidFire60SecondsToMob )
	{
		if( flTimeToMob > 60.0f )
		{
			m_bDidFire60SecondsToMob = false;
		}
	}
	else
	{
		if( flTimeToMob <= 60.0f )
		{
			m_On60SecondsToMob.FireOutput( this, this );
			m_bDidFire60SecondsToMob = true;
		}
	}

	SetNextThink( 0.2f );
}

//---------------------------------------------------------
//---------------------------------------------------------
void CLogicDirectorQuery::InputHowAngry( inputdata_t &inputdata )
{
	float flAverageHealth = 0.0f;

	if( TerrorGameRules()->IsVersusMode() || CTerrorGameRules::IsScavengeMode() )
	{
		m_OutAnger.Set( m_nMinRemapVal, inputdata.pActivator, this );
		return;
	}

	for( int i = 1 ; i <= gpGlobals->maxClients ; ++i )
	{
		CTerrorPlayer *pPlayer = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( pPlayer == NULL )
			continue;

		if ( FNullEnt( pPlayer->edict() ) )
			continue;

		if ( !pPlayer->IsPlayer() )
			continue;

		if( !pPlayer->IsConnected() )
			continue;

		if( !pPlayer->IsAlive() )
			continue;

		if( pPlayer->GetTeamNumber() != TEAM_SURVIVOR )
			continue;

		// Do not add incapacitated players, since they could have up to 300 health right now.
		// Only count temp health towards the average when the player is up and moving.
		if( pPlayer->IsIncapacitated() )
			continue;

		flAverageHealth += pPlayer->GetHealth();
	}

	// Always average by 4, so that when one player is dead, the average is more greatly affected.
	flAverageHealth /= 4.0f;

	// Get us to a 1-50 scale
	flAverageHealth = RemapValClamped( flAverageHealth, 0, 100, 1, 50 );

	int flNoiseAddedValue = flAverageHealth;

	// Now, check for noise.
	int nRandomPercent = RandomInt(1,100);

	if( nRandomPercent <= m_nNoise )
	{
		// Introduce random noise.
		float flRemappedPercent = RemapValClamped( nRandomPercent, 1, 100, 0.0f, 1.0f );
		flNoiseAddedValue =  50 * flRemappedPercent;
	}
	// else, fall through with the 'pure' value.

	float flAnger = RemapVal( flNoiseAddedValue, 1, 50, m_nMinRemapVal, m_nMaxRemapVal );

	int anger = ((int)flAnger);

	float fraction = flAnger - anger;

	if( fraction >= 0.5f && anger < m_nMaxRemapVal )
	{
		anger += 1;
	}

	Msg("TRUE Anger: %3.2f  Processed Anger: %3d  Out Anger: %3d\n", flAverageHealth, flNoiseAddedValue, anger );
	m_OutAnger.Set( anger, inputdata.pActivator, this );
}

#ifdef L4D2_USE_AMBIENT_MOBS
void CMD_ForceAmbientMob( const CCommand &args )
{
	TheZombieManager->SpawnAmbientMob( RandomInt( z_ambient_mob_min_size.GetInt(), z_ambient_mob_max_size.GetInt() ) );
}
ConCommand director_force_ambient_mob( "director_force_ambient_mob", CMD_ForceAmbientMob, "Forces and ambient mob, for testing purposes.", FCVAR_CHEAT );
#endif//L4D2_USE_AMBIENT_MOBS
