// SurvivorBot.cpp
// An AI controlled Survivor based on the NextBot technology
// Author: Michael Booth, November 2005
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "namedpoints.h"
#include "func_break.h"

#include "cs_player.h"
#include "cs_gamerules.h"
#include "nav_mesh.h"

#include "checkpoint.h"
#include "nextbot.h"
#include "survivorbot.h"
#include "guardian.h"

#include "director_itemmanager.h"

#include "weapons/terrorweapon.h"
#include "terror/terrorfunctorutils.h"
#include "in_buttons.h"
#include "effects/inferno.h"
#include "terrorpanels.h"
#include "terrorgamerules.h"

#include "survivorbot/survivorbehavior/combatbehavior/survivorengagetheenemy.h"
#include "survivorbot/survivorbehavior/survivorgivepillstofriend.h"
#include "survivorbot/survivorbehavior/survivorhealself.h"
#include "survivorbot/survivorbehavior/survivorhealfriend.h"
#include "survivorbot/survivorbehavior/survivorcollectobject.h"
#include "survivorbehavior/combatbehavior/survivorliberatebesiegedfriend.h"
#include "survivorbot/survivorbehavior/survivorrevivefriend.h"
#include "survivorbot/survivorbehavior/survivorapproachminigun.h"

#include "zombiebot/infected/infected.h"
#include "zombiebot/witch/witch.h"

#include "abilities/baseability.h"

#include "director_scriptedevents.h"
#include "director_scavenge.h"

#include "terrorammodef.h"

#include "weapons/mountedgunserver.h"

#include "director_challenge.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

LINK_ENTITY_TO_CLASS( survivor_bot, SurvivorBot );

BEGIN_DATADESC( SurvivorBot )
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( SurvivorBot, DT_SurvivorBot )
	// Exclude local data, since we'll never need it, and it gets sent once when entering PVS initially(!)
	SendPropExclude( "DT_BaseCombatCharacter", "bcc_localdata" ),
	SendPropExclude( "DT_CSPlayer", "cslocaldata" ),
	SendPropExclude( "DT_TerrorPlayer", "terrorlocaldata" ),
	
	SendPropExclude( "DT_LocalPlayerExclusive", "m_nTickBase" ),	// Excluding this here helps with index bit packing.
																	// The local player wants tickbase way early in the list
																	// but we don't care about it and if it's high in our list,
																	// we'll waste index bits skipping past it all the time.
	SendPropInt( SENDINFO( m_humanSpectatorUserID ) ),
	SendPropInt( SENDINFO( m_humanSpectatorEntIndex ) ),
END_SEND_TABLE()


// instantiate useful repliers
SurvivorBotUseOnReply g_SurvivorBotUseOnReply;
SurvivorBotMeleeOnReply g_SurvivorBotMeleeOnReply;
SurvivorBotAttackOnReply g_SurvivorBotAttackOnReply;

ConVar SurvivorBotMinAttentionNoticeTime( "sb_min_attention_notice_time", "0.5", FCVAR_CHEAT, "If someone looks at me longer than this, I'll notice" );

ConVar SurvivorBotMaxScavengeSeparation( "sb_max_scavenge_separation", "750", FCVAR_CHEAT, "SurvivorBots won't scavenge items farther away from the group than this" );

ConVar SurvivorBotShowThreatAreas( "sb_show_threat_areas", "0", FCVAR_CHEAT );

ConVar SurvivorBotFollowStressFactor( "sb_follow_stress_factor", "0.5", FCVAR_CHEAT );

ConVar SurvivorBotUseButtonRange( "sb_use_button_range", "1000", FCVAR_CHEAT );

ConVar SurvivorBotNarrowCorridorWidth( "sb_narrow_corridor_width", "100", FCVAR_CHEAT );

ConVar SurvivorBotSkill( "sb_skill", "survivor" );
ConVar SurvivorBotFriendlyFire( "sb_friendlyfire", "0", FCVAR_CHEAT );
ConVar SurvivorBotMove( "sb_move", "1", FCVAR_CHEAT, "Stop all SurvivorBots from moving" );
ConVar SurvivorBotDontBash( "sb_dont_bash", "0", FCVAR_CHEAT, "Force SurvivorBots to not bash" );
ConVar SurvivorBotReplacementInterval( "sb_replacement_interval", "0", FCVAR_CHEAT, "Force SurvivorBots to be replaced after this many seconds for stress testing" );
ConVar SurvivorBotUnstick( "sb_unstick", "1", FCVAR_CHEAT );
extern ConVar NextBotPlayerWalk;

ConVar SurvivorBotTempHealthConsiderFactor( "sb_temp_health_consider_factor", "0.5", FCVAR_NONE, "Temporary health is multiplied by this when SurvivorBots consider who needs healing" );
ConVar SurvivorBotToughnessBuffer( "sb_toughness_buffer", "15", FCVAR_NONE, "How much more SurvivorBots must be hurt to conider themselves equally valid as a healing target" );

ConVar SurvivorBotTransition( "sb_transition", "1", FCVAR_NONE, "If true, survivor bots will be used as placeholders for survivors who are still changing levels" );

//
//	Perf Crawling Bot
//		we assume that there can be one bot that does perf-crawling.
//		during perf-crawling the bot will walk a certain distance and stop there.
//		then the bot will rotate around.
//		at each view direction the bot will pause for a certain time.
//		then the bot will proceed to the next scan point
//
static void PerfCrawlReset( IConVar *var, const char *pOldValue, float flOldValue );

ConVar SurvivorBotPerfDump( "sb_perf_dump", "0", FCVAR_REPLICATED | FCVAR_CHEAT, "If true, low perf places will be dumped" );
ConVar SurvivorBotPerfDumpBots( "sb_perf_dump_bots", "", FCVAR_REPLICATED | FCVAR_CHEAT, "Which bots to use for dumping: namvet, girl, biker, manager" );
ConVar SurvivorBotPerfCrawl( "sb_perf_crawl", "0", FCVAR_REPLICATED | FCVAR_CHEAT, "If true, survivor bot will be doing a perf-crawl walk through the map", PerfCrawlReset );
ConVar SurvivorBotPerfCrawlDist( "sb_perf_crawl_dist", "128", FCVAR_CHEAT, "Distance between perf-crawl snapshots in the map" );
ConVar SurvivorBotPerfCrawlAng( "sb_perf_crawl_ang", "5", FCVAR_CHEAT, "Rotation angles at perf-crawl snapshots in the map" );
ConVar SurvivorBotPerfCrawlTime( "sb_perf_crawl_time", "1.0", FCVAR_CHEAT, "How much time is spent at each perf-crawl spot/ang in the map" );

ConVar SurvivorBotFriendImmobilizedReactionTimeNormal( "sb_friend_immobilized_reaction_time_normal", "2.0", FCVAR_CHEAT, "How quickly a SurvivorBot realizes a friend has been Pounced or Tongued" );
ConVar SurvivorBotFriendImmobilizedReactionTimeHard( "sb_friend_immobilized_reaction_time_hard", "1.0", FCVAR_CHEAT, "How quickly a SurvivorBot realizes a friend has been Pounced or Tongued" );
ConVar SurvivorBotFriendImmobilizedReactionTimeExpert( "sb_friend_immobilized_reaction_time_expert", "0.5", FCVAR_CHEAT, "How quickly a SurvivorBot realizes a friend has been Pounced or Tongued" );
ConVar SurvivorBotFriendImmobilizedReactionTimeVS( "sb_friend_immobilized_reaction_time_vs", "0.5", FCVAR_CHEAT, "How quickly a SurvivorBot realizes a friend has been Pounced or Tongued" );

ConVar survivorbot_escort( "sb_escort", "0", FCVAR_CHEAT );
ConVar survivorbot_max_team_melee_weapons("sb_max_team_melee_weapons", "0", FCVAR_CHEAT, "The total number of melee weapons allowed on the team. 0 = bots never use melee" );


enum PerfCrawlState_t
{
	PERFCRAWL_WALKING = 0,	// bot is just following its AI and walking around
	PERFCRAWL_SNAPSHOT = 1,	// bot is taking a perf snapshot
};

static Vector s_PerfCrawl_posLastPos = Vector( 0, 0, 0 );
static float  s_PerfCrawl_flLastTime = 0.0f;
static int    s_PerfCrawl_nLastAng = 0;
static PerfCrawlState_t s_PerfCrawl_eState = PERFCRAWL_WALKING;

static void PerfCrawlReset( IConVar *var, const char *pOldValue, float flOldValue )
{
	s_PerfCrawl_posLastPos = Vector( 0, 0, 0 );
	s_PerfCrawl_flLastTime = gpGlobals->curtime;
	s_PerfCrawl_nLastAng = 0;
	s_PerfCrawl_eState = PERFCRAWL_WALKING;
}


extern ConVar SurvivorBotSeparationRange;
extern ConVar SurvivorBotSeparationDangerMinRange;
extern ConVar ZombieExplodingOuterRadius;
extern ConVar SurvivorBotDebugTeamMovement;
extern ConVar DirectorNoSurvivorBots;
extern ConVar SurvivorBotNeighborRange;
void RemoveTransitioningPlayerRecord( int userID );


//-----------------------------------------------------------------------------------------------------
void CC_AddSurvivorBot( const CCommand &args )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	DirectorNoSurvivorBots.SetValue( 0 );
	if ( args.ArgC() > 1 )
	{
		TheDirector->AddSurvivorBot( args[1] );
	}
	else
	{
		TheDirector->AddSurvivorBot( NULL );
	}
}
static ConCommand SurvivorBotAdd( "sb_add", CC_AddSurvivorBot, "Add a Survivor Bot.", FCVAR_GAMEDLL );


//-----------------------------------------------------------------------------------------------------
void CC_SurvivorBotForceMaxIntensity( const CCommand &args )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	SurvivorBot *bot = dynamic_cast< SurvivorBot * >( TheNextBots().GetSelected() );
	if ( bot )
	{
		bot->GetIntensity()->Increase( Intensity::EXTREME );
		bot->GetIntensity()->Increase( Intensity::EXTREME );
		bot->GetIntensity()->Increase( Intensity::EXTREME );
		bot->GetIntensity()->Increase( Intensity::EXTREME );
		bot->GetIntensity()->Increase( Intensity::EXTREME );
	}
}
static ConCommand SurvivorBotForceMaxIntensity( "sb_force_max_intensity", CC_SurvivorBotForceMaxIntensity, "Force intensity of selected SurvivorBot to maximum level.", FCVAR_CHEAT | FCVAR_GAMEDLL );


ConVar SurvivorBotCrouch( "sb_crouch", "0", FCVAR_CHEAT, "Forces survivor bots to crouch" );
ConVar SurvivorBotStop( "sb_stop", "0", FCVAR_CHEAT, "Forces survivor bots to stand still" );
ConVar SurvivorBotFlashlight( "sb_flashlight", "0", FCVAR_CHEAT, "Forces survivor bots to use flashlights (-1 to force off)" );
ConVar SurvivorBotOpenFire( "sb_open_fire", "0", FCVAR_CHEAT, "Forces survivor bots to fire continuously" );

ConVar SurvivorBotThreatExposureStop( "sb_threat_exposure_stop", "200000", FCVAR_CHEAT );
ConVar SurvivorBotThreatExposureWalk( "sb_threat_exposure_walk", "50000", FCVAR_CHEAT );


//-----------------------------------------------------------------------------------------------------
class SurvivorBotDebugMove
{
	Vector m_target;

public:
	SurvivorBotDebugMove( const Vector &target )
	{
		m_target = target;
	}

	bool operator()( INextBot *bot )
	{
		SurvivorBot *survivorBot = dynamic_cast< SurvivorBot * >(bot);
		if ( !survivorBot || !survivorBot->IsAlive() )
		{
			return true;
		}

		survivorBot->DebugMoveToTarget( m_target );
		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
void CommandSurvivorBotMoveToCursor( void )
{
	CBasePlayer *player = UTIL_GetListenServerHost();
	if (player)
	{
		Vector forward;
		player->EyeVectors( &forward );

		trace_t result;
		UTIL_TraceLine( player->EyePosition(), player->EyePosition() + 999999.9f * forward, MASK_SURVIVORSOLID, player, COLLISION_GROUP_NONE, &result );
		if (result.DidHit())
		{
			SurvivorBotDebugMove debugMove( result.endpos );
			TheNextBots().ForEachBot( debugMove );
		}
	}
}
static ConCommand SurvivorBotMoveToCursor( "sb_move_to_cursor", CommandSurvivorBotMoveToCursor, "Sends survivor bots to cursor target", FCVAR_GAMEDLL );



//--------------------------------------------------------------------------------------------------------
static const char *randomWeaponNames[] = 
{
	"weapon_autoshotgun",
	"weapon_rifle",
	"weapon_smg",
	"weapon_hunting_rifle",
	"weapon_pumpshotgun",
	NULL
};


//--------------------------------------------------------------------------------------------------------
class GiveScan
{
public:
	GiveScan( void )
	{
		m_count = 0;
		for( const char **c = randomWeaponNames; *c != NULL; ++c )
		{
			++m_count;
		}
	}
	
	bool operator() ( CTerrorPlayer *player )
	{
		INextBot *bot = dynamic_cast< INextBot * >( player );
		
		if ( bot )
		{
			int which = RandomInt( 0, m_count-1 );	
			CBaseEntity *weapon = player->GiveNamedItem( randomWeaponNames[ which ] );
			if ( weapon )
			{
				player->SetActiveWeapon( (CBaseCombatWeapon *)weapon );
			}
		}
				
		return true;
	}
	
	int m_count;
};

//--------------------------------------------------------------------------------------------------------
static void giveRandomWeapon( const CCommand &args )
{
	GiveScan give;
	ForEachSurvivor( give );
}
static ConCommand give( "sb_give_random_weapon", giveRandomWeapon, "Give a random weapon to each Survivor bot", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
class GiveItemScan
{
public:
	GiveItemScan( const char *itemName )
	{
		m_itemName = itemName;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		INextBot *bot = dynamic_cast< INextBot * >( player );

		if ( bot )
		{
			player->GiveNamedItem( m_itemName );
		}

		return true;
	}

	const char *m_itemName;
};

//--------------------------------------------------------------------------------------------------------
int GiveAutocomplete( const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] );
static void giveSpecificItem( const CCommand &args )
{
	if ( args.ArgC() != 2 )
		return;

	GiveItemScan give( args[1] );
	ForEachSurvivor( give );
}
static ConCommand giveItem( "sb_give", giveSpecificItem, "Give an item to each Survivor bot", FCVAR_CHEAT, GiveAutocomplete );



//-----------------------------------------------------------------------------------------------------
/**
 * Allocate a survivor bot and bind it to the edict
 * @todo Abstract this to a more general "PlayerBot".
 */
CBasePlayer *SurvivorBot::AllocatePlayerEntity( edict_t *edict, const char *playerName )
{
	CBasePlayer::s_PlayerEdict = edict;
	return static_cast< CBasePlayer * >( CreateEntityByName( "survivor_bot" ) );
}


//-----------------------------------------------------------------------------------------------------
SurvivorBot::SurvivorBot( void ) : m_situation( this )
{
	m_locomotor = new SurvivorLocomotion( this );
	m_body = new SurvivorBody( this );
	m_intention = new SurvivorIntention( this );
	m_vision = new SurvivorVision( this );

	m_threatAreaVector.RemoveAll();
	m_vocalizeHistoryIndex = 0;
	m_vocalizeHistoryCount = 0;

	m_humanSpectatorUserID = 0;
	m_humanSpectatorEntIndex = 0;
	m_loadingProgress = 0;
	m_isHumanSpectatorLoading = false;
	Q_strncpy( m_loadingPlayerName.GetForModify(), "", MAX_PLAYER_NAME_LENGTH );
	m_loadingPlayerNeedsUpgrade = false;
	m_connectedToServerTimer.Start();

	m_lowFrequencyBehaviorTimer.Start( RandomFloat( 1.0f, 1.5f ) );

	INextBot::Reset();
}


//-----------------------------------------------------------------------------------------------------
SurvivorBot::~SurvivorBot()
{
	if ( m_locomotor )
	{
		delete m_locomotor;
		m_locomotor = NULL;
	}

	if ( m_body )
	{
		delete m_body;
		m_body = NULL;
	}

	if ( m_intention )
	{
		delete m_intention;
		m_intention = NULL;
	}

	if ( m_vision )
	{
		delete m_vision;
		m_vision = NULL;
	}
}


//-----------------------------------------------------------------------------------------------------
void SurvivorBot::InitialSpawn( void )
{
	BaseClass::InitialSpawn();
}


//-----------------------------------------------------------------------------------------------------
void SurvivorBot::Spawn( void )
{
	BaseClass::Spawn();
	
	m_state = IDLE;
	
	m_debugMoveToTarget.Init();
	m_escapePath.Invalidate();
	m_threatAreaVector.RemoveAll();
	m_lookAroundTimer.Invalidate();
	m_clearingExposedAreaTimer.Invalidate();
	m_inhibitFlashlightTimer.Invalidate();

	m_situation.Reset();

	m_farAheadArea = NULL;
	m_farBehindArea = NULL;

	m_isReadyToTaunt = false;
	m_isInNarrowCorridor = false;
	m_isReadyToLeaveCheckpoint = false;

	m_vocalizeConcept = NULL;
	m_vocalizeTimer.Invalidate();
	m_vocalizePriority = SAY_BORING;
	m_vocalizeSubject = NULL;

	// initialize reachability cache
	int i;
	for( i=0; i<REACHABILITY_CACHE_SIZE; ++i )
	{
		m_isReachableCache[i].m_timestamp = -1.0f;
	}

	m_vocalizeHistoryIndex = 0;
	m_vocalizeHistoryCount = 0;

	if ( !WasSpawnedAtCheckpoint() )
	{
		// was rescued
		Say( "SurvivorBotRescued", SAY_IMPORTANT, RandomFloat( 1.0f, 2.0f ) );
	}

	for( i=0; i<NUM_SURVIVOR_CHARACTERS_INCL_L4D1; ++i )
	{
		m_favorTimer[i].Invalidate();
	}

	m_looker = NULL;
	m_lookerTimer.Invalidate();
	m_needsMindWipe = false;
	m_inTeamFOVTimer.Invalidate();
}


//--------------------------------------------------------------------------------------------------------
void SurvivorBot::OnTeamChanged( int oldTeam )
{
	BaseClass::OnTeamChanged( oldTeam );

	int newTeam = GetTeamNumber();

	bool bValidOldTeam = ( IsASurvivorTeam( oldTeam ) || oldTeam == TEAM_UNASSIGNED );
	bool bValidNewTeam = ( IsASurvivorTeam( newTeam ) || newTeam == TEAM_UNASSIGNED );
	if ( bValidOldTeam && !bValidNewTeam )
	{
		// We've been moved from the survivor team.  Bail.
		engine->ServerCommand( UTIL_VarArgs( "kickid %d survivor bot left the survivor team\n", GetUserID() ) );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when a player disconnects from the server
 */
void SurvivorBot::OnPlayerDisconnected( CTerrorPlayer *gone )
{
	// invalidate team data
	m_situation.Reset();
}


//--------------------------------------------------------------------------------------------------------
void SurvivorBot::DebugMoveToTarget( const Vector &target )
{
	m_debugMoveToTarget = target;
}


//-----------------------------------------------------------------------------------------------------
class HighestFlowAreaScan
{
public:
	HighestFlowAreaScan( SurvivorBot *me )
	{
		m_me = me;
		m_maxFlowArea = NULL;
		m_maxFlow = 0.0f;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if ( !m_me->GetLocomotionInterface()->IsAreaTraversable( area ) )
		{
			// can't search through here
			return false;
		}

		if ( area->GetFlowDistance() > m_maxFlow )
		{
			m_maxFlow = area->GetFlowDistance();
			m_maxFlowArea = area;
		}

		return true;
	}

	SurvivorBot *m_me;
	TerrorNavArea *m_maxFlowArea;
	float m_maxFlow;
};


//-----------------------------------------------------------------------------------------------------
/**
 * Build a path towards the escape (next checkpoint or finale)
 * using flow gradients.
 */
void SurvivorBot::UpdateEscapePath( void )
{
	// NOTE: Cant wait until we're on the ground - there are places where bots can get wedged on steep slopes
	// which are not technically "on the ground", yet they are stuck
	if ( !m_escapePathTimer.IsElapsed() || GetLocomotionInterface()->IsAscendingOrDescendingLadder() || GetLocomotionInterface()->IsClimbingOrJumping() ) // || !GetLocomotionInterface()->IsOnGround() )
	{
		return;
	}

	m_escapePathTimer.Start( RandomFloat( 1.0f, 2.0f ) );


	const float minPathLength = 2000.0f;

	// find an area up ahead on the way to the checkpoint/finale
	TerrorNavArea *myArea = (TerrorNavArea *)GetLastKnownArea();
	TerrorNavArea *area = myArea;
	if ( area )
	{
		if ( m_escapePath.IsValid() && m_escapePath.FirstSegment() && m_escapePath.FirstSegment()->area == area )
		{
			// we haven't moved yet
			return;
		}

		if ( IsDebugging( NEXTBOT_PATH ) )
		{
			DevMsg( "%3.2f: %s: UpdateEscapePath REPATH.\n", gpGlobals->curtime, GetDebugIdentifier() );
		}

		CNavArea::MakeNewMarker();
		area->Mark();

		float pathLength = 0.0f;
		TerrorNavArea *next;

		while( ( next = area->GetNextEscapeStep() ) != NULL && 
				!next->IsMarked() &&
				pathLength < minPathLength )
		{
			// don't lookahead through areas we can't actually traverse (ie: temporarily blocked doors, etc)
			if ( !GetLocomotionInterface()->IsAreaTraversable( next ) )
			{
				// this is as far as we can go
				break;
			}

			next->Mark();

			pathLength += ( next->GetCenter() - area->GetCenter() ).Length();

			area = next;
		}

		if ( area == myArea )
		{
			// we're stuck in a local flow maxima - search to find our way out
			HighestFlowAreaScan flowScan( this );
			SearchSurroundingAreas( myArea, GetAbsOrigin(), flowScan, 1000.0f, 0, GetTeamNumber() );

			if ( flowScan.m_maxFlowArea == NULL )
			{
				// we are completely out of luck
				area = myArea;
			}
			else
			{
				area = flowScan.m_maxFlowArea;
			}
		}

		// actually path to this area to allow us to account for
		// darkness, cliff danger, teammates, etc
		SurvivorBotPathCost cost( this );
		if ( m_escapePath.Compute( this, area->GetCenter(), cost ) == false )
		{
			if ( IsDebugging( NEXTBOT_PATH ) )
			{
				DevMsg( "%3.2f: %s: UpdateEscapePath failed: Pathfind failed.\n", gpGlobals->curtime, GetDebugIdentifier() );
			}

			// the escape path is blocked - defer to following the human
			const SurvivorTeamSituation &team = GetTeamSituation();
			if ( team.m_leaderHuman )
			{
				if ( m_escapePath.Compute( this, team.m_leaderHuman->GetAbsOrigin(), cost ) == false )
				{
					// can't even reach the human leader - we're stuck
					m_escapePath.Invalidate();

					if ( IsDebugging( NEXTBOT_PATH ) )
					{
						DevMsg( "%3.2f: %s: UpdateEscapePath failed: Pathfind to leader human also failed.\n", gpGlobals->curtime, GetDebugIdentifier() );
					}
				}
			}
			else
			{
				// if no humans - just forge ahead anyway
				if ( IsDebugging( NEXTBOT_PATH ) )
				{
					DevMsg( "%3.2f: %s: UpdateEscapePath failed: Pathfind to failed, but using it anyway.\n", gpGlobals->curtime, GetDebugIdentifier() );
				}
			}
		}

		if ( SurvivorBotDebugTeamMovement.GetBool() )
		{
			NDebugOverlay::Line( GetAbsOrigin(), area->GetCenter(), 0, 255, 0, true, m_escapePathTimer.GetRemainingTime() );
			area->Draw();
		}
	}
	else
	{
		// no escape
		m_escapePath.Invalidate();

		if ( IsDebugging( NEXTBOT_PATH ) )
		{
			DevMsg( "%3.2f: %s: UpdateEscapePath failed: No last known area.\n", gpGlobals->curtime, GetDebugIdentifier() );
		}
	}
}


//----------------------------------------------------------------------------------------------------------
ConVar SurvivorBotEnforceProximityRange( "sb_enforce_proximity_range", "1500", FCVAR_CHEAT );
ConVar SurvivorBotEnforceProximityLookatTimeout( "sb_enforce_proximity_lookat_timeout", "10", FCVAR_CHEAT );

/**
 * If we are too far from the closest human for whatever reason, relocate and mindwipe me.
 */
void SurvivorBot::EnforceProximityToHumans( void )
{
	if ( GetTeamNumber() == TEAM_L4D1_SURVIVOR )
		return;

	// can we move?
	if ( !IsAbleToMove() )
	{
		// don't teleport if we're not allowed to move
		ClearImmobileStatus();
		return;
	}

	if ( TheDirector->GetScriptedEventManager()->AreAllSurvivorsInBattlefield() || TheDirector->AreAllSurvivorsInFinaleArea() || CTerrorGameRules::IsSurvivalMode() )
	{
		// everyone is where they should be
		return;
	}

	if ( GetTimeSinceAttackedByEnemy() < 1.5f )
	{
		// This used to be an IsInCombat() check, but that function is almost always true when things are busy. Instead, get 
		// moving as soon as it has been a little while since I've been hurt by an enemy.
		return;
	}

	if ( !IsImmobile() || GetImmobileDuration() < 5.0f )
	{
		// if we're trying to move, don't teleport us, we'll get there
		return;
	}

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		// We're not allowed to teleport in Versus or Scavenge. Bugbait – Bug 54360
		return;
	}

	if ( TheDirector->GetScriptedEventManager()->IsSacrificeFinale() && TheDirector->IsFinaleVehicleReady() )
	{
		// Brock H. - TRS - 08/10/2010
		// Don't teleport, may trigger a failure condition
		return;
	}

	const SurvivorTeamSituation &team = GetTeamSituation();

	if ( team.m_closestHuman )
	{
		if ( team.m_closeHumanRange > SurvivorBotEnforceProximityRange.GetFloat() )
		{
			// try to avoid teleporting until all humans look away
			// if a human has been watching us for too long, teleport anyway
			if ( !m_inTeamFOVTimer.HasStarted() || m_inTeamFOVTimer.IsLessThen( SurvivorBotEnforceProximityLookatTimeout.GetFloat() ) )
			{
				SurvivorCollector roster;
				ForEachSurvivor( roster );

				for( int i=0; i<roster.m_survivor.Count(); ++i )
				{
					if ( !roster.m_survivor[i]->IsBot() && roster.m_survivor[i]->IsInFieldOfView( this ) )
					{
						// a human is looking towards us and can see our silhouette - don't teleport
						if ( !m_inTeamFOVTimer.HasStarted() )
						{
							m_inTeamFOVTimer.Start();
						}

						return;
					}
				}

				// no human is looking toward us
				m_inTeamFOVTimer.Invalidate();
			}

			// we are too far away - relocate!
			DevMsg( "%3.2f: SurvivorBot %s was too far away and was forcibly relocated\n", gpGlobals->curtime, GetDebugIdentifier() );

			Vector forward;
			team.m_closestHuman->EyeVectors( &forward );
			forward.z = 0.0f;

			// teleport behind eye position a bit so they resolve behind us and we hopefully don't see them.
			Vector teleportPos = team.m_closestHuman->GetAbsOrigin() - 10.0f * forward;

			if ( team.m_closestHuman->IsHangingFromLedge() )
			{
				// don't teleport in the air where he's hanging, teleport where he'll be standing
				// once he's pulled up from his ledge hang
				teleportPos = team.m_closestHuman->GetHangStandPosition();
			}

			// don't use Teleport, as it tries to fixup the position, which can put them into our view
			AddEffects( EF_NOINTERP );
			SetAbsOrigin( teleportPos );

			// mindwipe me so I don't try to continue a behavior that no longer makes sense
			GetIntentionInterface()->Reset();
		}
		else
		{
			// close enough - no need to teleport
			m_inTeamFOVTimer.Invalidate();
		}
	}
}


//----------------------------------------------------------------------------------------------------------
/**
 * Update behavior
 */
void SurvivorBot::Update( void )
{
	VPROF_BUDGET( "SurvivorBot::Update", "SurvivorBot::Update" );
	if ( !IsOnASurvivorTeam() )
	{
		// somehow we ended up on a non-survivor team
		engine->ServerCommand( UTIL_VarArgs( "kick \"%s\"\n", GetPlayerName() ) );
		return;
	}

	if ( !IsAlive() )
	{
		return;
	}

	if ( bot_mimic.GetInt() != 0 )
	{
		return;
	}

	CBaseCombatWeapon *pCurrentPrimaryWeapon = Weapon_GetSlot( WEAPON_SLOT_PRIMARY );
	if( pCurrentPrimaryWeapon != NULL )
	{
		int nAmmoIndex = pCurrentPrimaryWeapon->GetPrimaryAmmoType();
		int nTargetAmmoCount = (GetAmmoDef()->MaxCarry( nAmmoIndex, this ) / 3);
		m_bPrimaryWeaponLowOnAmmo = (pCurrentPrimaryWeapon->Clip1() + GetAmmoCount( nAmmoIndex )) < nTargetAmmoCount;
	}
	else
	{
		m_bPrimaryWeaponLowOnAmmo = false;
	}

	// safety hammer to salvage stuck bots
	EnforceProximityToHumans();

	// update frequently needed team state information
	UpdateTeamSituation();

	if ( m_needsMindWipe )
	{
		// we were stuck-relocated and need to forgot what we were doing, so we don't go do it again immediately
		// we can't do this in the un-stick code because it is called from deep within the behavior system
		GetIntentionInterface()->Reset();
		m_needsMindWipe = false;
	}

	BaseClass::Update();

	// hack to make sure we have a valid nav area
	if ( GetLastKnownArea() == NULL )
	{
		CNavArea *area = TheNavMesh->GetNearestNavArea( GetAbsOrigin() );
		if ( area )
		{
			GetLocomotionInterface()->Approach( area->GetCenter() );
		}
	}

	// TODO: Rethink this
	const RecognizedActor *threat = GetIntentionInterface()->GetVisibleThreat();
	if ( threat && threat->GetActor() && threat->GetActor()->IsAlive() && threat->GetActor()->IsA( ZOMBIE_WITCH ) )
	{
		m_inhibitFlashlightTimer.Start( 1.0f );
	}

	if ( SurvivorBotFlashlight.GetInt() == 1 )
	{
		FlashlightTurnOn();
	}
	else if ( SurvivorBotFlashlight.GetInt() == -1 )
	{
		FlashlightTurnOff();
	}
	else
	{
		if ( m_inhibitFlashlightTimer.IsElapsed() && HasDoneOnLeavingCheckpoint() )
		{
			FlashlightTurnOn();
		}
		else
		{
			FlashlightTurnOff();
		}
	}
	
	if ( false && IsDebugging( NEXTBOT_PATH ) )
	{
		const Path &escapePath = GetEscapePath();
		
		escapePath.Draw();
	}

	if ( SurvivorBotShowThreatAreas.GetBool() )
	{
		for( int i=0; i<m_threatAreaVector.Count(); ++i )
		{
			m_threatAreaVector[i]->DrawFilled( 255, 0, 0, 128, NDEBUG_PERSIST_TILL_NEXT_SERVER );
		}
	}

	if ( !SurvivorBotMove.GetBool() )
	{
		ReleaseForwardButton();
		ReleaseBackwardButton();
		ReleaseLeftButton();
		ReleaseRightButton();
		ReleaseJumpButton();
	}

	if ( SurvivorBotDontBash.GetBool() )
	{
		ReleaseMeleeButton();
	}

	// track when we are in a narrow corridor-like area
	Vector forward = GetLocomotionInterface()->GetMotionVector();
	forward.z = 0.0f;
	forward.NormalizeInPlace();

	Vector right( -forward.y, forward.x, 0.0f );				

	float halfWidth = SurvivorBotNarrowCorridorWidth.GetFloat() / 2.0f;

	const Vector &pos = GetLocomotionInterface()->GetFeet();
	Vector side = halfWidth * right;

	if ( IsDebugging( NEXTBOT_LOCOMOTION ) )
	{
		NDebugOverlay::HorzArrow( pos - side, pos + side, 2.0f, 255, 0, 255, 128, false, 0.1f );
	}

	if ( GetLocomotionInterface()->IsPotentiallyTraversable( pos, side + pos, ILocomotion::IMMEDIATELY ) ||
		 GetLocomotionInterface()->IsPotentiallyTraversable( pos, -side + pos, ILocomotion::IMMEDIATELY ) )
	{
		if ( !GetLocomotionInterface()->HasPotentialGap( pos, side + pos ) ||
			 !GetLocomotionInterface()->HasPotentialGap( pos, -side + pos ) )
		{
			m_isInNarrowCorridor = false;
		}
		else
		{
			// close gaps/cliffs/dropoffs on either side
			m_isInNarrowCorridor = true;
		}
	}
	else
	{
		// close walls on either side
		m_isInNarrowCorridor = true;
	}

	// greet friends
	AcknowledgeFriendsAttention();

	// emit pending vocalizations
	if ( m_vocalizeConcept && m_vocalizeTimer.IsElapsed() )
	{
		// if we have a subject, look at them
		if ( m_vocalizeSubject != NULL )
		{
			GetBodyInterface()->AimHeadTowards( m_vocalizeSubject, IBody::INTERESTING, 1.0f, NULL, "Looking at who I'm talking to" );

			if ( m_vocalizeSubject->IsPlayer() && IsASurvivorTeam( m_vocalizeSubject->GetTeamNumber() ) )
			{
				// include survivor subjects in appropriate speech events
				CFmtStr subject( "subject:%s", SurvivorCharacterName( ToTerrorPlayer( m_vocalizeSubject )->GetCharacter() ) );
				SpeakIfAllowed( m_vocalizeConcept, SPEECH_PRIORITY_NORMAL, subject );
			}
			else
			{
				SpeakIfAllowed( m_vocalizeConcept, SPEECH_PRIORITY_NORMAL );
			}
		}
		else
		{
			// no subject
			SpeakIfAllowed( m_vocalizeConcept, SPEECH_PRIORITY_NORMAL );
		}

		m_vocalizeConcept = NULL;
	}
}


//-----------------------------------------------------------------------------------------------------
/**
 * If a human friend is looking at us, say "hi"
 */
void SurvivorBot::AcknowledgeFriendsAttention( void )
{
	const SurvivorTeamSituation &team = GetTeamSituation();

	// if a human player is nearby and looking at me, acknowledge him
	if ( m_acknowledgeTimer.IsElapsed() && 
		 !IsInCombat() && 
		 !team.IsAnyTeammateInCombat() && 
		 !IsProgressBarActive() )
	{
		bool needHelp = ( IsIncapacitated() || IsHangingFromTongue() || IsHangingFromLedge() );

		// these are "intimate" responses, meant for close range
		const float inRange = 500.0f;

		// find closest human who is looking directly at me
		CTerrorPlayer *currentLooker = NULL;
		float currentLookerRange = FLT_MAX;

		for( int i=0; i<team.m_friendCount; ++i )
		{
			if ( team.m_friend[i]->IsFakeClient() ||		// don't acknowledge other bots
				 team.m_friendRange[i] > inRange ||			// too far
				 team.m_friend[i]->IsIncapacitated() ||		// pounced, tongued, incap
				 team.m_friend[i]->IsHangingFromLedge() ||
				 team.m_friend[i]->IsIT() )
			{
				continue;
			}

			// nearby human player
			Vector theirViewVector;
			team.m_friend[i]->EyeVectors( &theirViewVector );

			Vector to = EyePosition() - team.m_friend[i]->EyePosition();
			float range = to.NormalizeInPlace();

			if ( range < currentLookerRange && DotProduct( theirViewVector, to ) > 0.98f && GetVisionInterface()->IsAbleToSee( team.m_friend[i], IVision::DISREGARD_FOV ) )
			{
				// keep closest friend who is looking at me at the moment
				currentLooker = team.m_friend[i];
				currentLookerRange = range;
			}
		}

		if ( currentLooker )
		{
			// track looker more frequently
			m_acknowledgeTimer.Start( 0.1f );

			if ( m_looker.Get() == NULL || currentLooker != m_looker )
			{
				// new looker
				m_looker = currentLooker;
				m_lookerTimer.Start();
			}
			else if ( m_lookerTimer.IsGreaterThen( SurvivorBotMinAttentionNoticeTime.GetFloat() ) )
			{
				// a friend is continuing to look at me
				// they have looked at us continuously for long enough, respond to them
				CFmtStr modifiers( "Subject:%s", DescribeSubject( m_looker ) );

				if ( needHelp )
				{
					// ask for help
					SpeakIfAllowed( "SurvivorBotNoteHumanAttentionNeedHelp", SPEECH_PRIORITY_NORMAL, modifiers );
				}
				else
				{
					// give them acknowledgment
					SpeakIfAllowed( "SurvivorBotNoteHumanAttention", SPEECH_PRIORITY_NORMAL, modifiers );
				}

				GetBodyInterface()->AimHeadTowards( m_looker, IBody::IMPORTANT, 1.0f, NULL, "Looking at friend who is looking at me" );
				m_acknowledgeTimer.Start( 1.0f );
				return;
			}
		}
		else
		{
			// no looker
			m_looker = NULL;
			m_lookerTimer.Invalidate();
			m_acknowledgeTimer.Start( 0.25f );
		}
	}
}


//-----------------------------------------------------------------------------------------------------
/**
 * Do lightweight maintenance behaviors every frame
 */
void SurvivorBot::Maintain( void )
{
	LookAround();
	MaintainWeaponry();

	// if there is a Witch around, shut off our flashlight
	if ( TheDirector->IsWitchInPlay() )
	{
		InhibitFlashlight( RandomFloat( 30.0f, 45.0f ) );
	}
}


//-----------------------------------------------------------------------------------------------------
void SurvivorBot::PhysicsSimulate( void )
{
	VPROF( "SurvivorBot::PhysicsSimulate" );

	Maintain();

	int humanSpectator = m_humanSpectatorUserID.Get();
	if ( humanSpectator > 0 )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByUserId( humanSpectator ) );
		if ( !player )
		{
			if ( m_isHumanSpectatorLoading )
			{
				if ( engine->IsUserIDInUse( humanSpectator ) )
				{
					// he's still transitioning, so he still wants to take over
					m_loadingProgress = engine->GetLoadingProgressForUserID( humanSpectator );

					if ( !TheDirector->HasAnySurvivorLeftSafeArea() )
					{
						CBasePlayer::PhysicsSimulate();
					}
					else
					{
						BaseClass::PhysicsSimulate();
					}

					return;
				}
				else
				{
					// he got timed out before connecting, or he just disconnected
					if ( SurvivorBotTransition.GetBool() )
					{
						UTIL_LogPrintf( "%s<%d> TIMED OUT TRANSITIONING PLAYER %d\n", GetPlayerName(), GetUserID(), humanSpectator );
						RemoveTransitioningPlayerRecord( humanSpectator );
						if ( m_loadingPlayerNeedsUpgrade )
						{
							m_loadingPlayerNeedsUpgrade = false;
						}
					}
					ResetHumanSpectator();
				}
			}
			else
			{
				// Someone was spectating us with the intent to take over, but he disconnected
				ResetHumanSpectator();
			}
		}
		else if ( player->GetTeamNumber() != TEAM_SPECTATOR )
		{
			// He decided not to take over after all
			if ( SurvivorBotTransition.GetBool() && m_isHumanSpectatorLoading )
			{
				UTIL_LogPrintf( "%s<%d> STOPS BEING HELD BY NON-SPECTATOR %s\n", GetPlayerName(), GetUserID(), player->GetPlayerName() );
			}
			ResetHumanSpectator();
		}
	}
	else
	{
		const float replacementInterval = SurvivorBotReplacementInterval.GetFloat();
		if ( replacementInterval > 0.0f && m_connectedToServerTimer.IsGreaterThen( replacementInterval ) )
		{
			ReplaceWithBot( true );
		}
	}

	// If the bot's position is locked, disable his AI
	if ( (GetPlayerPositionEntity() != NULL) || SurvivorBotStop.GetBool() || NextBotStop.GetBool() || (GetFlags() & FL_FROZEN) != 0 )
	{
		if ( SurvivorBotStop.GetInt() < 0 )
			return;

		// If the game is paused, don't keep stuffing in user commands
		if ( gpGlobals->frametime == 0.0f )
			return;

		CBasePlayer::PhysicsSimulate();

		if ( !HasQueuedUsercmds() )
		{
			float forwardSpeed = 0.0f;
			float strafeSpeed = 0.0f;
			float verticalSpeed = 0.0f;

			CUserCmd userCmd;
			_NextBot_BuildUserCommand( &userCmd, EyeAngles(), forwardSpeed, strafeSpeed, verticalSpeed, 0, 0 );

			ProcessUsercmds( &userCmd, 1, 1, 0, false );
		}

		return;
	}

	if ( !TheNextBots().GetSelected() || TheNextBots().GetSelected()->IsSelf( this ) )
	{
		if ( SurvivorBotCrouch.GetBool() )
		{
			PressCrouchButton();
		}

		if ( SurvivorBotOpenFire.GetBool() )
		{
			if ( m_fireButtonToggle )
			{
				ReleaseFireButton();
			}
			else
			{
				PressFireButton();
			}
			m_fireButtonToggle = !m_fireButtonToggle;
		}
	}

	// If we are in perf-crawling mode then stop for snapshots on the way
	if ( SurvivorBotPerfCrawl.GetBool() )
	{
		bool bSignalPerfDump = true;
		char const *szBotName = SurvivorBotPerfDumpBots.GetString();
		unsigned int iCharacter = GetCharacter();
		if ( szBotName && *szBotName )
		{
			bSignalPerfDump = false;
			if ( iCharacter < NUM_SURVIVOR_CHARACTERS &&
				strlen( szBotName ) > iCharacter )
			{
				char ch = szBotName[ iCharacter ];
				char const *szUse = "+1Xx";
				if ( strchr( szUse, ch ) )
					bSignalPerfDump = true;
			}
		}

		if ( bSignalPerfDump ) switch ( s_PerfCrawl_eState )
		{
		case PERFCRAWL_WALKING:
			{
				PlayerBody *pBody = GetBodyInterface();
				Vector vecCurrentPos = pBody->GetEyePosition();
				if ( ( vecCurrentPos - s_PerfCrawl_posLastPos ).Length() > SurvivorBotPerfCrawlDist.GetFloat() )
				{
					// Ok, survivor bot walked enough
					// switch to snapshot mode
					s_PerfCrawl_eState = PERFCRAWL_SNAPSHOT;
					s_PerfCrawl_posLastPos = pBody->GetEyePosition();
					s_PerfCrawl_flLastTime = gpGlobals->curtime;

					if ( bSignalPerfDump )
						SurvivorBotPerfDump.SetValue( 1 );
				}
			}
			break;

		case PERFCRAWL_SNAPSHOT:
			{
				PlayerBody *pBody = GetBodyInterface();
				if ( gpGlobals->curtime > s_PerfCrawl_flLastTime + SurvivorBotPerfCrawlTime.GetFloat() )
				{
					// Move on to the next angle
					int numAngles = SurvivorBotPerfCrawlAng.GetInt();
					if ( ++ s_PerfCrawl_nLastAng > numAngles )
					{
						// Proceed walking
						s_PerfCrawl_eState = PERFCRAWL_WALKING;
						s_PerfCrawl_posLastPos = pBody->GetEyePosition();
						s_PerfCrawl_nLastAng = 0;

						if ( bSignalPerfDump )
							SurvivorBotPerfDump.SetValue( 0 );
						break;
					}

					s_PerfCrawl_flLastTime = gpGlobals->curtime;

					Vector vecEyes = pBody->GetEyePosition();
					Vector vecView = pBody->GetViewVector();

					float flAngle = 2 * M_PI / numAngles;
					float flSin, flCos;
					SinCos( flAngle, &flSin, &flCos );
					
					Vector vecNewView = vecView;
					vecNewView.x = flCos * vecView.x - flSin * vecView.y;
					vecNewView.y = flSin * vecView.x + flCos * vecView.y;

					pBody->AimHeadTowards( vecEyes + 100 * vecNewView, IBody::CRITICAL, 2 * SurvivorBotPerfCrawlTime.GetFloat() );
				}

				// Keep staring at this angle for the given time
				{
					pBody->Update();

					CBasePlayer::PhysicsSimulate();

					if ( !HasQueuedUsercmds() )
					{
						float forwardSpeed = 0.0f;
						float strafeSpeed = 0.0f;
						float verticalSpeed = 0.0f;

						CUserCmd userCmd;
						_NextBot_BuildUserCommand( &userCmd, EyeAngles(), forwardSpeed, strafeSpeed, verticalSpeed, 0, 0 );

						ProcessUsercmds( &userCmd, 1, 1, 0, false );
					}

					return;
				}
			}
			break;
		}
		else if ( SurvivorBotPerfDump.GetBool() )
		{
			// Stand still during the snapshot
			if ( !HasQueuedUsercmds() )
			{
				float forwardSpeed = 0.0f;
				float strafeSpeed = 0.0f;
				float verticalSpeed = 0.0f;

				CUserCmd userCmd;
				_NextBot_BuildUserCommand( &userCmd, EyeAngles(), forwardSpeed, strafeSpeed, verticalSpeed, 0, 0 );

				ProcessUsercmds( &userCmd, 1, 1, 0, false );
			}
			return;
		}
	}

	BaseClass::PhysicsSimulate();
}


//----------------------------------------------------------------------------------------------------------
class ExposedAreaCollector
{
public:
	ExposedAreaCollector( CTerrorPlayer *me )
	{
		m_me = me;
		m_farAheadArea = NULL;
		m_farAheadFlow = 0.0f;
		m_farBehindArea = NULL;
		m_farBehindFlow = 9999999999.9f;
	}

	bool operator() ( TerrorNavArea *area )
	{
		// assume our teammates have cleared areas they looked at so we don't have to
		// TODO: OBSCURED and NOT_CLEARABLE areas are continually re-added if we dont skip them
		if ( !area->IsCleared() && !area->HasSpawnAttributes( TerrorNavArea::SPAWN_OBSCURED | TerrorNavArea::SPAWN_NOT_CLEARABLE | TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			m_areaVector.AddToTail( area );
		}

		// track the areas farthest ahead and behind that we can see
		if ( area->IsFlowValid() )
		{
			if ( !m_farAheadArea || m_farAheadArea->GetFlowDistance() < area->GetFlowDistance() )
			{
				m_farAheadArea = area;
				m_farAheadFlow = area->GetFlowDistance();
			}

			if ( !m_farBehindArea || m_farBehindArea->GetFlowDistance() > area->GetFlowDistance() )
			{
				m_farBehindArea = area;
				m_farBehindFlow = area->GetFlowDistance();
			}
		}

		return true;
	}

	CTerrorPlayer *m_me;
	CUtlVector< TerrorNavArea * > m_areaVector;
	TerrorNavArea *m_farAheadArea;
	float m_farAheadFlow;
	TerrorNavArea *m_farBehindArea;
	float m_farBehindFlow;
};


//----------------------------------------------------------------------------------------------------------
void SurvivorBot::OnNavAreaChanged( CNavArea *enteredArea, CNavArea *leftArea )
{
	// build set of areas that we are currently exposed to 
	ExposedAreaCollector exposed( this );
	if ( enteredArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)enteredArea;
		area->ForAllCompletelyVisibleAreas( exposed );
	}

	m_threatAreaVector.AddVectorToTail( exposed.m_areaVector );

	m_farAheadArea = exposed.m_farAheadArea;
	m_farBehindArea = exposed.m_farBehindArea;

	// keep our escape route up to date
	UpdateEscapePath();

	BaseClass::OnNavAreaChanged( enteredArea, leftArea );
}


//----------------------------------------------------------------------------------------------------------
void SurvivorBot::UpdateTeamSituation( void )
{
	// update team-wide situational data
	ForEachTerrorPlayer< ITerrorPlayerFunctor >( m_situation );
}


//----------------------------------------------------------------------------------------------------------
const SurvivorTeamSituation &SurvivorBot::GetTeamSituation( void ) const
{
	// Compact our friends list, since they might have become NULL and we don't want to have to
	// NULL-check everywhere.
	for ( int i=m_situation.m_friendCount-1; i>=0; --i )
	{
		if ( m_situation.m_friend[i] == NULL )
		{
			if ( i == m_situation.m_friendCount - 1 )
			{
				// last guy is NULL.  Just reduce the count.
				--m_situation.m_friendCount;
			}
			else
			{
				// someone in the front/middle of the list is NULL.  Swap in the last guy and reduce the count.
				m_situation.m_friend[i] = m_situation.m_friend[m_situation.m_friendCount-1];
				--m_situation.m_friendCount;
			}
		}
	}

	return m_situation;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if we are ahead of our teammate along the path to the next checkpoint
 */
bool SurvivorBot::IsAheadOf( CTerrorPlayer *teammate ) const
{
	TerrorNavArea *myArea = GetLastKnownArea();
	TerrorNavArea *themArea = teammate->GetLastKnownArea();

	if ( !myArea || !themArea )
	{
		return false;
	}

	if ( myArea == themArea )
	{
		return ( entindex() > teammate->entindex() );
	}

	if ( myArea->GetFlowDistance() > themArea->GetFlowDistance() )
	{
		return true;
	}
	else if ( myArea->GetFlowDistance() == themArea->GetFlowDistance() )
	{
		return ( entindex() > teammate->entindex() );
	}

	return false;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if we are behind our teammate along the path to the next checkpoint
 */
bool SurvivorBot::IsBehind( CTerrorPlayer *teammate ) const
{
	TerrorNavArea *myArea = GetLastKnownArea();
	TerrorNavArea *themArea = teammate->GetLastKnownArea();

	if ( !myArea || !themArea )
	{
		return false;
	}

	if ( myArea == themArea )
	{
		return ( entindex() < teammate->entindex() );
	}

	if ( myArea->GetFlowDistance() < themArea->GetFlowDistance() )
	{
		return true;
	}
	else if ( myArea->GetFlowDistance() == themArea->GetFlowDistance() )
	{
		return ( entindex() < teammate->entindex() );
	}

	return false;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if we are very close to a Checkpoint (and should hurry up and get into it)
 */
bool SurvivorBot::IsNearCheckpoint( void ) const
{
	const Checkpoint *checkpoint = TheTerrorNavMesh()->GetLastCheckpoint();
	if ( checkpoint == NULL )
	{
		return false;
	}

	// this is a bit of a hack so bots don't try to enter locked checkpoints
	if ( checkpoint->IsLocked() )
	{
		return false;
	}

	const TerrorNavArea *checkpointArea = checkpoint->GetLargestArea();
	if ( checkpointArea == NULL )
	{
		return false;
	}

	const TerrorNavArea *area = GetLastKnownArea();

	const float closeRange = 1500.0f;
	return ( area && checkpointArea->GetFlowDistance() - area->GetFlowDistance() < closeRange );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if we're not being immediately attacked and are available to do something
 */
bool SurvivorBot::IsAvailable( void ) const
{
	// do NOT consider InCombat as unavailable, or we wont move to save friends
	if ( GetTimeSinceAttackedByEnemy() < 1.0f && !IsBeingHeroic() )
	{
		// we're busy being beaten upon
		if ( false && IsDebugging( NEXTBOT_BEHAVIOR ) )
		{
			DevMsg( "%3.2f: %s: Not available: Being beaten on.\n", gpGlobals->curtime, GetDebugIdentifier() );
		}
		return false;
	}

	const RecognizedActor *threat = GetIntentionInterface()->GetThreat();
	if ( threat && GetIntentionInterface()->IsImmediatelyDangerousTo( this, threat->GetActor() ) )
	{
		// something is really dangerous to us right now
		if ( false && IsDebugging( NEXTBOT_BEHAVIOR ) )
		{
			DevMsg( "%3.2f: %s: Not available: Under imminent threat.\n", gpGlobals->curtime, GetDebugIdentifier() );
			NDebugOverlay::HorzArrow( GetAbsOrigin(), threat->GetActor()->GetAbsOrigin(), 10.0f, 255, 0, 0, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
		}
		return false;
	}

	if ( !IsAbleToMove() )
	{
		if ( false && IsDebugging( NEXTBOT_BEHAVIOR ) )
		{
			DevMsg( "%3.2f: %s: Not available: I can't move.\n", gpGlobals->curtime, GetDebugIdentifier() );
		}
		return false;
	}

	return true;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if path cuts through fire, return earliest point on path in fire in "where"
 */
bool SurvivorBot::IsPathInFire( const Path &path, Vector *where ) const
{
	const int maxInfernos = 8;
	CInferno *infernoSet[ maxInfernos ];
	int infernoCount = 0;

	// collect the active infernos
	CInferno *inferno = NULL;
	static CGameString infernoStr( "inferno" );
	while( infernoCount < maxInfernos && ( inferno = (CInferno *)gEntList.FindEntityByClassnameFast( inferno, infernoStr ) ) != NULL )
	{
		infernoSet[ infernoCount++ ] = inferno;
	}

	// walk the path and check if it cuts through an inferno
	const Path::Segment *prior = path.FirstSegment(); 
	const Path::Segment *s = path.NextSegment( prior );
	while( s )
	{
		for( int i=0; i<infernoCount; ++i )
		{
			if ( infernoSet[i]->IsTouching( prior->pos, s->pos, where ) )
			{
				// path enters the fire
				return true;
			}
		}

		prior = s;
		s = path.NextSegment( s );
	}	

	return false;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if we are positioned to protect given friend from incoming enemies
 */
bool SurvivorBot::IsAbleToCoverFriend( CTerrorPlayer *buddy ) const
{
	if ( !IsRangeLessThan( buddy, SurvivorBotNeighborRange.GetFloat() ) )
		return false;

	if ( buddy->IsInCombat() )
	{
		// if our friend is in combat but we can't see any threats, 
		// we're not in a position to cover him yet
		if ( GetIntentionInterface()->GetVisibleThreat() == NULL )
		{
			return false;
		}
	}

	return const_cast< SurvivorBot* >( this )->IsAbleToSee( buddy, CBaseCombatCharacter::DISREGARD_FOV );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool SurvivorBot::TestPosition( const Vector &vecPosition, CBaseEntity *pIgnoreEntity )
{
	// Should I bother checking for ducked survivors?
	trace_t trace;
	if ( pIgnoreEntity )
	{
		UTIL_TraceHull( vecPosition, vecPosition, VEC_HULL_MIN, VEC_HULL_MAX, MASK_SOLID | CONTENTS_IGNORE_GHOSTS, pIgnoreEntity, COLLISION_GROUP_NONE, &trace );
		if ( trace.startsolid || trace.allsolid )
			return false;
	}
	else
	{
		UTIL_TraceHull( vecPosition, vecPosition, VEC_HULL_MIN, VEC_HULL_MAX, MASK_SOLID | CONTENTS_IGNORE_GHOSTS, this, COLLISION_GROUP_NONE, &trace );
		if ( trace.startsolid || trace.allsolid )
			return false;
	}
	
	return true;
}

//----------------------------------------------------------------------------------------------------------
/**
 * Teleport this SurvivorBot to a valid place and get him un-stuck
 */
void SurvivorBot::ResolveStuckSituation( Path *path )
{
	if ( !SurvivorBotUnstick.GetBool() )
	{
		return;
	}

	// can we move?
	if ( !IsAbleToMove() || !SurvivorBotMove.GetBool() )
	{
		// don't teleport if we're not allowed to move
		ClearImmobileStatus();
		return;
	}

	// If we've been hit by a baddie in the last second, then don't allow a teleport
	if ( GetTimeSinceAttackedByEnemy() < 1.0f )
	{
		DevMsg( "%3.2f: ResolveStuckSituation: SurvivorBot( %s ) at at ( %3.2f, %3.2f, %3.2f ) unable to teleport due to recent damage.\n", gpGlobals->curtime, GetPlayerName(), GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z );
		return;
	}

	// forget what we were doing so we don't immediately try to do it again and get re-stuck
	m_needsMindWipe = true;

	// No teleporting allowed in survival mode
	if ( CTerrorGameRules::IsSurvivalMode() )
		return;

	if ( TheDirector->GetScriptedEventManager()->IsSacrificeFinale() && TheDirector->IsFinaleVehicleReady() )
	{
		// Brock H. - TRS - 08/10/2010
		// Don't teleport, may trigger a failure condition
		return;
	}

	if ( path->IsValid() )
	{
		const int maxSkipAhead = 3;
		int i=0;

		for( const Path::Segment *goal = path->GetCurrentGoal(); goal && ( i < maxSkipAhead ); goal = path->NextSegment( goal ), ++i )
		{
			// if we're already close to this goal, it may be the problem - jump to the next one
			// NOTE: We can only teleport to a goal position, as it is the only known good place to stand.
			const float nearbyRange = 50.0f;
			if ( IsRangeLessThan( goal->pos, nearbyRange ) )
			{
				continue;
			}

			// the nav mesh can be embedded under the ground a bit - step up a bit and check
			Vector adjPosition = goal->pos + Vector( 0, 0, StepHeight );

			if ( TestPosition( adjPosition, NULL ) )
			{
				Teleport( &adjPosition, NULL, NULL );
				// Reset our locomotion - we want a clean slate.
				// This is epecially important it we teleported off a ladder.
				GetLocomotionInterface()->Reset();
				GetLocomotionInterface()->ClearStuckStatus( "Teleported farther along the path" );
				DevMsg( "%3.2f: ERROR: SurvivorBot( %s ) stuck here ( %3.2f, %3.2f, %3.2f ) - forced to next path goal position\n", gpGlobals->curtime, GetPlayerName(), GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z );
				return;
			}
		}
	}

	// if all else fails, warp to another Survivor's position
	// prefer teleporting into other bots before we disrupt a human player
	const SurvivorTeamSituation &team = GetTeamSituation();

	int i, buddyCount = team.m_friendCount;
	CTerrorPlayerHandle buddyList[ NUM_SURVIVOR_CHARACTERS ];

	for( i=0; i<team.m_friendCount; ++i )
	{
		buddyList[i] = team.m_friend[i];
	}

	// Knuth-shuffle the entire set of item encounters
	for( i=0; i<buddyCount-1; ++i )
	{
		int r = RandomInt( i, buddyCount-1 );

		CTerrorPlayerHandle tmp = buddyList[i];
		buddyList[i] = buddyList[r];
		buddyList[r] = tmp;
	}

	// NOTE: We'd like to teleport into other bots first, but avoiding
	// potential race conditions with multiple stuck bots is messy
	for( i=0; i<buddyCount; ++i )
	{
		CTerrorPlayer *buddy = buddyList[i];

		if ( TestPosition( buddy->GetAbsOrigin(), buddy->GetBaseEntity() ) )
		{
			Vector forward;
			buddy->EyeVectors( &forward );
			forward.z = 0.0f;

			// teleport behind eye position a bit so they resolve behind us and we hopefully don't see them.
			Vector teleportPos = buddy->GetAbsOrigin() - 10.0f * forward;

			if ( buddy->IsHangingFromLedge() )
			{
				// don't teleport in the air where he's hanging, teleport where he'll be standing
				// once he's pulled up from his ledge hang
				teleportPos = buddy->GetHangStandPosition();
			}

			// don't use Teleport, as it tries to fixup the position, which can put them into our view
			AddEffects( EF_NOINTERP );
			SetAbsOrigin( teleportPos );

			GetLocomotionInterface()->Reset();
			GetLocomotionInterface()->ClearStuckStatus( "Teleported to nearby friend's spot" );
			DevMsg( "%3.2f: ERROR: SurvivorBot( %s ) stuck here ( %3.2f, %3.2f, %3.2f ) - forced to nearby friend position\n", gpGlobals->curtime, GetPlayerName(), GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z );
			return;
		}
	}

	Warning( "%3.2f: ResolveStuckSituation ERROR: Cannot resolve SurvivorBot( %s ) stuck situation at ( %3.2f, %3.2f, %3.2f )\n", gpGlobals->curtime, GetPlayerName(), GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z );
}

//----------------------------------------------------------------------------------------------------------
// This is a more robust check to ensure that we have collected our share of the equipment that's in the
// safe room/starting checkpoint area.
//----------------------------------------------------------------------------------------------------------
bool SurvivorBot::CheckIfReadyToLeaveCheckpoint( void )
{	
	// Must have AT MINIMUM 
	// 1) A primary weapon	OR
	// 2) Dual pistols		OR
	// 3) Magnum Pistol		OR
	// 4) A Melee weapon
	if( Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) != NULL )
	{
		return true;
	}

	CTerrorWeapon *pSecondary = ToTerrorWeapon( Weapon_GetSlot( WEAPON_SLOT_SECONDARY ) );

	if( pSecondary != NULL )
	{
		if( pSecondary->GetWeaponID() == WEAPON_PISTOL && pSecondary->IsDualWielding() )
			return true;

		if( pSecondary->GetWeaponID() == WEAPON_MELEE )
			return true;

		if( pSecondary->GetWeaponID() == WEAPON_PISTOL_MAGNUM )
			return true;
	}

	return false;
}

//----------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------
bool SurvivorBot::ShouldLeaveSaferoomToHelpTeammates()
{
	// Look for humans.
	HumanSurvivorsInCheckPointScan checkScan;
	ForEachSurvivor( checkScan );

	if( TheDirector->IsTankInPlay() )
	{
		if( checkScan.m_nResult != HumanSurvivorsInCheckPointScan::ALL_HUMANS_IN_SAFEROOM )
		{
			// Some humans are not in the saferoom and are presumably busy with the tank. Go help!
			return true;
		}
	}

	if( checkScan.m_nResult != HumanSurvivorsInCheckPointScan::ALL_HUMANS_IN_SAFEROOM )
	{
		SurvivorsDominatedScan scan(false);
		ForEachSurvivor( scan );
		if( scan.dominatedPlayers.Count() > 0 )
		{
			// Another player is having trouble with a special. Go help.
			return true;
		}
	}

	return false;
}

bool SurvivorBot::IsEscortingHumanPlayers()
{
	const SurvivorTeamSituation &team = GetTeamSituation();
	if ( team.IsSurvivingTeamAllBots() )
	{
		return false;
	}

	if( TheDirector->IsFinale() || TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive() || CTerrorGameRules::HasPlayerControlledZombies() )
	{
		return true;
	}

	if( survivorbot_escort.GetBool() )
	{
		return true;
	}

	if ( TheDirector->GetChallengeMode()->ShouldEscortHumanPlayers() )
	{
		return ANSWER_YES;
	}

	return false;
}

//----------------------------------------------------------------------------------------------------------
// Check to see if any human survivors are in the checkpoint. If so then they are probably waiting for us.
//----------------------------------------------------------------------------------------------------------
bool SurvivorBot::AreAnyHumanSurvivorsInCheckpoint()
{
	// Look for humans.
	HumanSurvivorsInCheckPointScan checkScan;
	ForEachSurvivor( checkScan );

	if( checkScan.m_nResult != HumanSurvivorsInCheckPointScan::NO_HUMANS_IN_SAFEROOM )
	{
		return true;
	}

	return false;
}

//----------------------------------------------------------------------------------------------------------
// If escorting humans, try to stay this close to them.
//----------------------------------------------------------------------------------------------------------
float SurvivorBot::GetEscortRange()
{
	if( CTerrorGameRules::IsVersusMode() )
	{
		// Stay close so that I'm not as vulnerable at one-ways in Versus.
		return 180.0f;
	}

	if( CTerrorGameRules::IsScavengeMode() )
	{
		// Stay REAL close.
		return 120.0f;
	}

	if( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		return 150.0f;
	}

	return 150.0f;
}


ConVar SurvivorBotReachabilityCacheLifetime( "sb_reachability_cache_lifetime", "3", FCVAR_CHEAT );

// shared LRU reachability cache for all SurvivorBots
SurvivorBot::IsReachableCacheInfo SurvivorBot::m_isReachableCache[ REACHABILITY_CACHE_SIZE ];


//----------------------------------------------------------------------------------------------------------
bool SurvivorBot::IsReachableNeighbor( CNavArea *pTestArea, CNavArea *pCachedArea, bool bFromTestToCached ) const
{
	SurvivorBotPathCost cost( this, SurvivorBotPathCost::IS_REACHABILITY_TEST );

	for ( int i = 0; i < NUM_DIRECTIONS; ++i )
	{
		const NavConnectVector *pVec = pCachedArea->GetAdjacentAreas( (NavDirType)i );
		for ( int j = 0; j < pVec->Count(); ++j )
		{
			const NavConnect &floorConnect = pVec->Element( j );
			if ( floorConnect.area->GetID() != pTestArea->GetID() )
				continue;

			// Directionality is important because reachability is not bidirectional.
			// bFromTestToCached is for the test fromArea -> cached fromArea
			// !bFromTestToCached is for cached toArea -> test toArea
			if ( bFromTestToCached )
				return ( cost( pCachedArea, pTestArea, NULL, NULL, -1 ) >= 0.0f );
			return ( cost( pTestArea, pCachedArea, NULL, NULL, -1 ) >= 0.0f );
		}
	}

	return NULL;
}

static ConVar sb_reachable_cache_paranoia( "sb_reachable_cache_paranoia", "0" );

SurvivorBot::ReachableCacheResultType SurvivorBot::QueryReachableCacheNeighbor( CNavArea *fromArea, CNavArea *toArea ) const
{
	// Using transitive nature: If A->B is in the cache and marked as reachable, then 
	// if fromArea->A is reachable and B->toArea is reachable, then from->toArea is reachable.
	// Look at neighbors of A to find fromArea->A and neighbors of B to find B->toArea.

	// Also: if A->B is in the cache and marked as *not* reachable, then consider new points fromArea, toArea.
	// fromArea is a neighbor of A, and toArea is a neighbor of B. If A is not reachable from B,
	// then consider paths from A->fromArea, fromArea->toArea, and toArea->B. 
	// At least one of those paths must be not reachable for A to not be able to reach B, 
	// otherwise it would have found a path from A to B. If A->fromArea is reachable,
	// and toArea->B is reachable, then fromArea->toArea must not be reachable.
	
	// Therefore: If A->B is reachable, fromArea->A and B->toArea must be reachable for the test to be valid.
	// If A->B is *not* reachable, A->fromArea and toArea->B must be reachable for the test to be valid
	for( int i=0; i<REACHABILITY_CACHE_SIZE; ++i )
	{
		const IsReachableCacheInfo &info = m_isReachableCache[i];

		if ( info.m_timestamp < 0.0f || gpGlobals->curtime - info.m_timestamp > SurvivorBotReachabilityCacheLifetime.GetFloat() )
			break;

		bool fromIsReachable = ( info.m_fromArea->GetID() == fromArea->GetID() );
		if ( !fromIsReachable )
		{
			fromIsReachable = IsReachableNeighbor( fromArea, info.m_fromArea, info.m_isReachable );
			if ( !fromIsReachable )
				continue;
		}

		bool toIsReachable = ( info.m_toArea->GetID() == toArea->GetID() );
		if ( !toIsReachable )
		{
			toIsReachable = IsReachableNeighbor( toArea, info.m_toArea, !info.m_isReachable );
			if ( !toIsReachable )
				continue;
		}

		// If both neighbors are reachable, then we have the same reachability rule as the cache contains
		bool bIsReachable = info.m_isReachable;
		CNavArea *pCachedFrom = info.m_fromArea;
		CNavArea *pCachedTo = info.m_toArea;

		// NOTE: Using the cached time stamp makes it so this newly-cached reachibility doesn't have a lifetime
		// which is different from the cache entry it's based on. If this was not the case,
		// then theoretically, this neighbor cache entry could prevent recomputation
		// of the reachability of the areas this is based on.
		// Also note: We had to insert the new cache element in the middle of the
		// cache to maintain it being sorted by timestamp

		// NOTE: This invalidates info. We can't use it after this!
		CacheReachability( fromArea, toArea, i, info.m_isReachable, info.m_timestamp );

		// Doublecheck results. It's very close to shipping and we need testing on this.
		if ( sb_reachable_cache_paranoia.GetBool() )
		{
			SurvivorBotPathCost cost( this, SurvivorBotPathCost::IS_REACHABILITY_TEST );
			bool bIsReachableTest = NavAreaBuildPath( fromArea, toArea, NULL, NULL, cost );
			if ( bIsReachable != bIsReachableTest )
			{
				// Doublecheck that the original path isn't an issue
				bool bIsCachedReachable = NavAreaBuildPath( pCachedFrom, pCachedTo, NULL, NULL, cost );
				if ( bIsCachedReachable == bIsReachable )
				{
					Warning( "Call brian! Reachability neighbor cache screwed! from: %d (cached neighbor %d) to: %d (cached neighbor %d)\n",
						fromArea->GetID(), pCachedFrom->GetID(), toArea->GetID(), pCachedTo->GetID() );
				}
			}
		}

		return bIsReachable ? CACHED_REACHABLE : CACHED_UNREACHABLE;
	}

	return NOT_CACHED_FOR_REACHABILITY;
}

SurvivorBot::ReachableCacheResultType SurvivorBot::QueryReachableCache( CNavArea *fromArea, CNavArea *toArea ) const
{																						
	if ( fromArea == NULL || toArea == NULL )
		return CACHED_UNREACHABLE;

	if ( toArea->IsBlocked( TEAM_ANY, false ) )
		return CACHED_UNREACHABLE;

	if ( fromArea == toArea )
		return CACHED_REACHABLE;

	for( int i=0; i<REACHABILITY_CACHE_SIZE; ++i )
	{
		const IsReachableCacheInfo &info = m_isReachableCache[i];

		if ( info.m_timestamp < 0.0f || gpGlobals->curtime - info.m_timestamp > SurvivorBotReachabilityCacheLifetime.GetFloat() )
		{
			break;
		}

		if ( info.m_fromArea->GetID() == fromArea->GetID() && info.m_toArea->GetID() == toArea->GetID() )
		{
			return info.m_isReachable ? CACHED_REACHABLE : CACHED_UNREACHABLE;
		}
	}

	return QueryReachableCacheNeighbor( fromArea, toArea );
}


//----------------------------------------------------------------------------------------------------------
void SurvivorBot::CacheReachability( CNavArea *fromArea, CNavArea *toArea, int nInsertionPoint, bool bIsReachable, float flTimeStamp ) const
{
	if ( fromArea == NULL || toArea == NULL )
	{
		return;
	}

	// shift all entries to make room at head (LRU)
	for( int i = REACHABILITY_CACHE_SIZE-1; i > nInsertionPoint; --i )
	{
		m_isReachableCache[i] = m_isReachableCache[i-1];
	}

	// add to head of cache
	IsReachableCacheInfo &info = m_isReachableCache[nInsertionPoint];
	info.m_fromArea = fromArea;
	info.m_toArea = toArea;
	info.m_isReachable = bIsReachable;
	info.m_timestamp = flTimeStamp;

#ifdef _DEBUG
	bool bInvalidRegion = false;
	for( int i = 0; i < REACHABILITY_CACHE_SIZE-1; ++i )
	{
		if ( !bInvalidRegion )
		{
			if ( m_isReachableCache[i].m_timestamp < 0.0f )
			{
				bInvalidRegion = true;
			}
			else
			{
				Assert(	m_isReachableCache[i].m_timestamp >= m_isReachableCache[i+1].m_timestamp );
			}
		}
		else
		{
			Assert( m_isReachableCache[i].m_timestamp < 0.0f );
		}
	}
#endif
}


//----------------------------------------------------------------------------------------------------------
bool SurvivorBot::IsReachable( CNavArea *fromArea, CNavArea *toArea ) const
{
	// check cache
	switch( QueryReachableCache( fromArea, toArea ) )
	{
	case CACHED_REACHABLE:
		return true;

	case CACHED_UNREACHABLE:
		return false;
	}

	// not in cache
	// pathfind to see if we can reach
	SurvivorBotPathCost cost( this, SurvivorBotPathCost::IS_REACHABILITY_TEST );
	bool bIsReachable = NavAreaBuildPath( fromArea, toArea, NULL, NULL, cost );
	CacheReachability( fromArea, toArea, 0, bIsReachable, gpGlobals->curtime );
	return bIsReachable;
}


//----------------------------------------------------------------------------------------------------------
bool SurvivorBot::IsReachable( CTerrorPlayer *player ) const
{
	if ( player == NULL || !player->IsAlive() )
	{
		return false;
	}

	if ( player == this )
	{
		// trivial accept
		return true;
	}

	// GetLastKnownArea always updates, even while flying from a tank punch, so we can trust it here.
	TerrorNavArea *playerArea = player->GetLastKnownArea();
	if ( player->IsHangingFromLedge() && player->GetLedgeGrabStandArea() )
	{
		playerArea = player->GetLedgeGrabStandArea();
	}

	if ( !playerArea )
	{
		return false;
	}

	const float farAwayRange = 100.0f;
	Vector closeInArea;
	playerArea->GetClosestPointOnArea( player->GetAbsOrigin(), &closeInArea );
	if ( ( player->GetAbsOrigin() - closeInArea ).AsVector2D().IsLengthGreaterThan( farAwayRange ) )
	{
		// too far from the mesh (must be 2D check for tongue-hanging victims)
		return false;
	}

	return IsReachable( GetLastKnownArea(), playerArea );
}


//----------------------------------------------------------------------------------------------
bool SurvivorBot::IsReachable( CBaseEntity *item ) const
{
	// check line-of-sight to the goal position when finding it's nav area
	// don't do the 'well behaved' ground check, since we're not necessarily going to stand on the button
	const float maxDistanceToArea = 200.0f;
	CNavArea *itemArea = TheNavMesh->GetNearestNavArea( item->WorldSpaceCenter(), true, maxDistanceToArea, true, false );

	return IsReachable( GetLastKnownArea(), itemArea );
}


//----------------------------------------------------------------------------------------------------------
__declspec( noinline )
bool SurvivorBot::IsReachable( const Vector &pos ) const
{
	// check line-of-sight to the goal position when finding it's nav area
	// don't do the 'well behaved' ground check, since we're not necessarily going to stand on the button
	const float maxDistanceToArea = 200.0f;
	CNavArea *goalArea = TheNavMesh->GetNearestNavArea( pos, true, maxDistanceToArea, true, false );

	return IsReachable( GetLastKnownArea(), goalArea );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return threat-dependent range we want to keep away
 */
float SurvivorBot::GetAvoidRange( CBaseEntity *threat ) const
{
	if ( threat == NULL )
	{
		return 0.0f;
	}
	
	switch ( ClassifyZombie( threat ) )
	{
		case ZOMBIE_BOOMER:
		{
			// boomers are only dangerous if they have line of sight to us
			if ( GetVisionInterface()->IsLineOfSightClearToEntity( threat ) )
			{
				CTerrorPlayer *boomer = ToTerrorPlayer( threat );

				if ( boomer->GetCustomAbility() && !boomer->IsStunned() && boomer->GetCustomAbility()->IsAbilityReadyToFire() )
				{
					// if we're really close, we should rush the boomer and melee him
					const float veryCloseRange = 100.0;
					if ( !boomer->IsNextShoveLethal() && IsRangeLessThan( boomer, veryCloseRange ) )
					{
						return 0.0f;
					}

					// get out of range of his vomit
					return 500.0f;
				}
				else
				{
					// get out of range of his kaboom
					return 1.1f * ZombieExplodingOuterRadius.GetFloat();
				}
			}
		}		
		
		case ZOMBIE_TANK:
			return 450.0f;

		case ZOMBIE_WITCH:
			return 300.0f;

		case ZOMBIE_SMOKER:
		case ZOMBIE_HUNTER:
		case ZOMBIE_SPITTER:
		case ZOMBIE_CHARGER:
		case ZOMBIE_JOCKEY:
		{
			CTerrorPlayer *zombie = ToTerrorPlayer( threat );

			if ( zombie->IsStunned() )
			{
				// don't retreat if they are stumbling
				return 0.0f;
			}
			else
			{
				// just back off a bit
				return 125.0f;
			}
		}

		case ZOMBIE_NORMAL:
			// don't retreat unless we're reloading or we see a lot of them
			const float closeRange = 500.0f;
			const int mobSize = 5;
			if ( IsReloading() || GetVisionInterface()->GetRecognizedCount( TEAM_ZOMBIE, closeRange ) >= mobSize )
			{
				// back away from the mob
				return 125.0f;
			}

			return 0.0f;
	}

	if ( FClassnameIs( threat, "pipe_bomb_projectile" ) )
	{
		return 425.0;
	}

	// unknown entity
	return 0.0f;
}

//----------------------------------------------------------------------------------------------------------------
/**
* Return true if given actor is our enemy
*/
bool SurvivorBot::IsEnemy( const CBaseCombatCharacter *them ) const
{
	if ( them == NULL )
		return false;

	if ( IsASurvivorTeam( them->GetTeamNumber() ) && IsASurvivorTeam( GetEntity()->GetTeamNumber() ) )
		return false;

	return BaseClass::IsEnemy( them );
}

//----------------------------------------------------------------------------------------------------------
bool SurvivorBot::IsAbleToBreak( const CBaseEntity *object ) const
{
	if ( object->GetSpawnFlags() & SF_BREAK_HULK_ONLY )
	{
		// only Tanks can break this
		return false;
	}

	if ( object->GetSpawnFlags() & SF_BREAK_MOB_ONLY )
	{
		// only infected mobs can break this
		return false;
	}

	return BaseClass::IsAbleToBreak( object );
}


//----------------------------------------------------------------------------------------------------------
const char *SurvivorBot::GetDebugIdentifier( void ) const
{
	return const_cast< SurvivorBot * >( this )->GetPlayerName();
}


//----------------------------------------------------------------------------------------------
/**
 * Return recommended movement rate based on threat exposure
 */
SurvivorBot::PaceType SurvivorBot::GetPace( void ) const
{
	if ( NextBotPlayerWalk.GetBool() )
		return WALK;

	const SurvivorTeamSituation &team = GetTeamSituation();

	if ( GetIntentionInterface()->ShouldHurry( this ) == ANSWER_YES )
	{
		// our behavior context tells us we need to hurry
		return RUN;
	}

	PaceType pace = RUN;

	// if we're facing backwards, limit speed to walk
	if ( !IsStill() && DotProduct( GetLocomotionInterface()->GetGroundMotionVector(), GetBodyInterface()->GetViewVector() ) < 0.0f ) 
	{
		// moving backwards
		pace = WALK;
	}

	// if we have our pistol out, don't move ahead until we switch to our rifle and are ready to go
/*
	CTerrorWeapon *gun = (CTerrorWeapon *)GetActiveWeapon();
	if ( gun && gun->IsPistol() )
	{
		CBaseCombatWeapon *rifle = Weapon_GetSlot( WEAPON_SLOT_PRIMARY );
		if ( rifle && rifle->HasAmmo() )
		{
			return STOP;
		}
	}
*/


	if ( IsSelf( team.m_leader ) )
	{
		// modulate speed based on exposed threat areas
		float exposedThreat = 0.0f;
		FOR_EACH_VEC( m_threatAreaVector, it )
		{
			exposedThreat += m_threatAreaVector[it]->GetSizeX() * m_threatAreaVector[it]->GetSizeY();
		}

		// causes bot to stop, but if they aren't looking around, they can get "stuck"
/*
		if ( exposedThreat > SurvivorBotThreatExposureStop.GetFloat() )
		{
			// exposed to many threat areas - stop for a bit to check out the threats
			if ( GetTimeSinceEnteredCurrentNavArea() > 3.0f )
			{
				// we've been still for too long - move ahead slowly
				pace = WALK;
			}
			else
			{
				return STOP;
			}
		}
*/

		if ( exposedThreat > SurvivorBotThreatExposureWalk.GetFloat() )
		{
			// slow down for a bit to check out the threats
			pace = WALK;
		}
	}

/*
	int count = GetVisionInterface()->GetRecognizedCount( TEAM_ZOMBIE );

	const float dangerRange = 500.0f;
	CBaseEntity *threat = GetVisionInterface()->GetPrimaryRecognizedThreat();
	if ( threat && IsDistanceBetweenLessThan( threat, dangerRange ) )
	{
		if ( count > 4 )
		{
			return STOP;
		}
		else if ( count > 2 )
		{
			pace = WALK;
		}
	}
*/

	CTerrorPlayer *buddy = team.m_leaderHuman; // team.m_closestAheadOfMe;
	if ( buddy && !IsSelf( buddy ) )
	{
		float range = team.GetDistanceToFriend( buddy );

		if ( range > SurvivorBotSeparationDangerMinRange.GetFloat() )
		{
			// straying too far away - hurry up!
			return RUN;
		}

		if ( range < SurvivorBotSeparationRange.GetFloat() )
		{
			if ( buddy->IsRunning() )
			{
				if ( buddy->GetRunningTime() > GetVisionInterface()->GetMinRecognizeTime() )
				{
					return RUN;
				}
			}

			// if buddy is sneaking, sneak
			if ( buddy->IsSneaking() )
			{
				pace = WALK;
			}

			// close enough to walk
			//pace = WALK;
		}
	}

	return pace;
}


//----------------------------------------------------------------------------------------------
void SurvivorBot::LookAround( void )
{
	if ( !IsAvailable() || IsInCombat() )
	{
		// don't sightsee when battle is going on
		return;
	}

	// visually clear any areas we are exposed to
	CUtlVector< TerrorNavArea * > &threatAreaVector = GetThreatAreaVector();

	TerrorNavArea *myArea = GetLastKnownArea();

	// periodically remove areas no longer visible to us
	if ( myArea && threatAreaVector.Count() && m_lookAroundTimer.IsElapsed() )
	{
		for( int i=0; i<threatAreaVector.Count(); ++i )
		{
			TerrorNavArea *area = threatAreaVector[i];

			if ( !myArea->IsPotentiallyVisible( area ) )
			{
				threatAreaVector.FastRemove( i );
				--i;
			}
		}

		m_lookAroundTimer.Start( 1.0f );
	}

	// look at and clear exposed threatening areas
	if ( threatAreaVector.Count() )
	{
		// newest threats are at the end
		TerrorNavArea *threatArea = threatAreaVector.Tail();

		const float eyeZ = 0.75f * GetBodyInterface()->GetStandHullHeight();

		Vector spot = threatArea->GetCenter();
		spot.z += eyeZ;

		float timeToClear = 0.005f * sqrt( threatArea->GetSizeX() * threatArea->GetSizeY() );
		timeToClear = clamp( timeToClear, 0.0f, 1.0f );

		GetBodyInterface()->AimHeadTowards( spot, IBody::INTERESTING, 2.0f, NULL, "Clearing an area" );

		// areas we are standing on or are in our view are clear
		const float clearNearRange = 100.0f;
		const Vector &viewVector = GetBodyInterface()->GetViewVector();

		for( int i=0; i<threatAreaVector.Count(); ++i )
		{
			TerrorNavArea *area = threatAreaVector[i];

			Vector spot = area->GetCenter();
			spot.z += eyeZ;

			Vector to = spot - EyePosition();
			float range = to.NormalizeInPlace();

			if ( range < clearNearRange || ( DotProduct( viewVector, to ) > 0.8f && GetBodyInterface()->GetHeadSteadyDuration() > timeToClear ) )
			{
				// cleared
				threatAreaVector.FastRemove( i );
				--i;
			}
		}
		return;
	}

	// just look around
	LookAtRandomSpot();
}


//----------------------------------------------------------------------------------------------
void SurvivorBot::LookAtRandomSpot( void )
{
	if ( !m_lookAroundTimer.IsElapsed() )
	{
		return;
	}

	// look around infrequently, since sounds, etc will draw our attention
	m_lookAroundTimer.Start( RandomFloat( 3.0f, 5.0f ) );

	IBody *body = GetBodyInterface();
	IVision *vision = GetVisionInterface();

	// check on friends
	if ( RandomFloat( 0, 100 ) < 33.0f )
	{
		const SurvivorTeamSituation &team = GetTeamSituation();

		CTerrorPlayer *buddy = team.GetRandomVisibleFriend();

		if ( buddy )
		{
			body->AimHeadTowards( buddy, IBody::BORING, m_lookAroundTimer.GetRemainingTime(), NULL, "Looking around at friend" );
			return;
		}
	}

	// look around randomly				
	Vector forward = body->GetViewVector();

	Vector ahead( forward.x, forward.y, 0.0f );
	ahead.NormalizeInPlace();

	Vector side( -ahead.y, ahead.x, 0.0f );
	side.NormalizeInPlace();

	float sign = ( RandomInt( 0, 100 ) < 50 ) ? -1.0f : 1.0f;
	forward = ahead + sign * RandomFloat( 0.5f, 2.0f ) * side + Vector( 0, 0, RandomFloat( -0.5f, 0.5f ) );

	forward.NormalizeInPlace();

	const float minLookRange = 300.0f; // 75.0f;
	Vector spot = EyePosition() + minLookRange * forward;

	// don't look directly into walls/etc
	if ( vision->IsLineOfSightClear( spot ) )
	{
		body->AimHeadTowards( spot, IBody::BORING, m_lookAroundTimer.GetRemainingTime(), NULL, "Looking around at random spot" );
	}
}


//----------------------------------------------------------------------------------------------
/**
 * Reload, weapon selection, etc
 */
void SurvivorBot::MaintainWeaponry( void )
{
	if ( IsWieldingWeaponOfType( WEAPONTYPE_SHOTGUN ) )
	{
		const float shotgunSafeTime = 1.0f;
		if ( GetTimeSinceLastFiredWeapon() > shotgunSafeTime )
		{
			// reload whenever we can, since there's no cost to doing so
			if ( !IsReloading() )
			{
				PressReloadButton();
			}
		}
	}

	// Using time since fired weapon is an approximation of the last time we saw an immediate threat.
	// We can't use the last time we saw anyone on the ZOMBIE team, or we'll get stuck watching
	// wanderers who never attack us.
	// If we just pulled out a new weapon, assume it has ammo (ie: pistols)
	const float safeTime = 5.0f;
	if ( IsAvailable() && GetTimeSinceLastFiredWeapon() > safeTime && GetTimeSinceSwitchedWeapons() > safeTime )
	{
		if ( !IsReloading() )
		{
			// top off our ammo
			PressReloadButton();			
		}
	}
}


//----------------------------------------------------------------------------------------------
/**
 * Equip our primary weapon (or pistol(s) if we're out of ammo)
 */
void SurvivorBot::EquipWeapon( void )
{
	CTerrorWeapon *rifle = (CTerrorWeapon *)Weapon_GetSlot( WEAPON_SLOT_PRIMARY );
	if ( rifle && rifle->HasAmmo() )
	{
		Weapon_Switch( rifle );
		return;
	}

	CTerrorWeapon *pSecondaryWeapon = (CTerrorWeapon *)Weapon_GetSlot( WEAPON_SLOT_SECONDARY );
	Weapon_Switch( pSecondaryWeapon );	
}


//----------------------------------------------------------------------------------------------
/**
 * Shut off flashlight for this long
 */
void SurvivorBot::InhibitFlashlight( float duration )
{
	if ( !m_inhibitFlashlightTimer.HasStarted() || m_inhibitFlashlightTimer.GetRemainingTime() < duration )
	{
		m_inhibitFlashlightTimer.Start( duration );
	}
}


//----------------------------------------------------------------------------------------------
class SurvivorHasItemFilter
{
public:
	SurvivorHasItemFilter( CSWeaponID weaponID )
	{
		m_weaponID = weaponID;
	}

	bool operator() ( CTerrorPlayer *survivor ) const
	{
		return ( survivor->GetTerrorWeapon( m_weaponID ) != NULL );
	}

	CSWeaponID m_weaponID;
};

//----------------------------------------------------------------------------------------------
// As SurvivorHasItemFilter, but allows us to specify a slot instead of a specific item, meaning
// that pills and adrenaline will be considered 'equal', as well as any future items for the 
// PILLS slot.
//----------------------------------------------------------------------------------------------
class SurvivorHasItemInSlotFilter
{
public:
	SurvivorHasItemInSlotFilter( int slot )
	{
		m_weaponSlot = slot;
	}

	bool operator() ( CTerrorPlayer *survivor ) const
	{
		return ( survivor->Weapon_GetSlot( m_weaponSlot ) != NULL );
	}

	int m_weaponSlot;
};

//----------------------------------------------------------------------------------------------
bool SurvivorBot::TryGivePillsToPatient( CTerrorPlayer *patient, float nearbyTravelDistance )
{
	if ( !patient->Weapon_GetSlot( WEAPON_SLOT_PAINPILLS ) )	// no item in pills slot
	{
		// nobody has a kit, see if anyone has pills for the patient
		float guardianTravelDistance = FLT_MAX;
		SurvivorHasItemInSlotFilter hasPillsFilter( WEAPON_SLOT_PAINPILLS );
		CTerrorPlayer *guardianWithPills = TheDirector->GetTacticalServices()->GetSurvivorAbleToReachEntityFirst( patient, hasPillsFilter, &guardianTravelDistance );

		if ( guardianWithPills && IsSelf( guardianWithPills ) && guardianTravelDistance < nearbyTravelDistance )
		{
			// Do not give pills if patient is holding a gas can, we would knock it out of their hands!
			if ( !patient->Weapon_GetSlot( WEAPON_SLOT_CARRIED_PROP ) )
			{
				// we're the closest to the patient and have pills, give them
				return true;
			}
		}
	}

	return false;
}

//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorBot::UseHealingItems( SurvivorAction *currentAction )
{
	return Named::SurvivorBot_UseHealingItems.Invoke( [&]() -> SurvivorActionResult
	{
	// throttle how often we evaluate this
	if ( !m_lowFrequencyBehaviorTimer.IsElapsed() )
	{
		return currentAction->Continue();
	}

	m_lowFrequencyBehaviorTimer.Reset();

	if ( !IsAvailable() )
	{
		// I'm too busy right now
		return currentAction->Continue();
	}

	if ( TheDirector->IsActivePipeBombInPlay() )
	{
		// don't heal if there is a beeping pipe bomb nearby
		return currentAction->Continue();
	}

	const SurvivorTeamSituation &team = GetTeamSituation();

	const float lowHealth = 60.0f;
	const float criticalHealth = 40.0f;

	// TODO: need to check how far away Tank is yet
	bool isUsingKitAllowed = !TheDirector->IsTankInPlay() && !IsNearCheckpoint() && !IsInCombat();

	// discount temporary health since it decays
	float myApparentHealth = GetHealth() + SurvivorBotTempHealthConsiderFactor.GetFloat() * GetHealthBuffer();

	//
	// Does a friend need health that I have? Prefer humans first, then fellow bots.
	//
	// first see if any friends need healing
	CTerrorPlayer *patient = team.m_mostInjuredHuman;
	CTerrorPlayer *mostInjured = IsSelf( team.m_mostInjured ) ? NULL : team.m_mostInjured;

	if ( patient == NULL )
	{
		patient = mostInjured;
	}
	else if ( mostInjured && !patient->IsOnThirdStrike() )
	{
		// Look for a more injured subject to heal, unless this patient is third strike.
		if ( mostInjured->GetHealth() + SurvivorBotTempHealthConsiderFactor.GetFloat() * mostInjured->GetHealthBuffer() < patient->GetHealth() + SurvivorBotTempHealthConsiderFactor.GetFloat() * patient->GetHealthBuffer() )
		{
			patient = mostInjured;
		}
	}

	if ( patient != NULL )
	{
		if ( patient->IsInCombat() || patient->IsOnLadder() || patient->IsAdrenalineActive() )
		{
			// our patient is busy right now
			patient = NULL;
		}
	}

	// Players rarely take the time to heal themselves in scavenge. There are many reasons
	// why a bot should not disturb them by trying to heal or handing pills. (sjb)
	const float toughness = SurvivorBotToughnessBuffer.GetFloat();
	if ( patient )
	{
		// discount temporary health since it decays
		float patientActualHealth = patient->GetHealth() + SurvivorBotTempHealthConsiderFactor.GetFloat() * patient->GetHealthBuffer();

		if ( patientActualHealth < lowHealth &&						// the patient is hurt enough to heal
			 patientActualHealth < myApparentHealth + toughness )		// the patient is more hurt than I am
		{
			const float nearbyTravelDistance = 1000.0f;
			if ( patientActualHealth < criticalHealth )
			{
				// needs kit if possible, pills otherwise
				float guardianTravelDistance = FLT_MAX;
				SurvivorHasItemFilter hasKitFilter( WEAPON_FIRST_AID_KIT );
				CTerrorPlayer *guardianWithKit = isUsingKitAllowed ? TheDirector->GetTacticalServices()->GetSurvivorAbleToReachEntityFirst( patient, hasKitFilter, &guardianTravelDistance ) : NULL;
				if ( guardianWithKit )
				{ 
					if ( IsSelf( guardianWithKit ) && guardianTravelDistance < nearbyTravelDistance )
					{
						// we're the closest to the patient and have a kit, heal them
						// If the patient is a human and has a health kit out, don't heal them, or we'll cause a stalemate
						// in SurvivorHealFriend where the bot aborts the behavior because the player is holding a kit (sjb)
						bool bShouldHealThisPatient = true;

						if( !patient->IsBot() )
						{
							// This is a human patient. Only heal them if the are not holdind a health kit.
							CTerrorWeapon *pPatientsTerrorWeapon = patient->GetActiveTerrorWeapon();

							if( pPatientsTerrorWeapon != NULL && pPatientsTerrorWeapon->GetWeaponID() == WEAPON_FIRST_AID_KIT )
							{
								bShouldHealThisPatient = false;
							}
						}

						if( bShouldHealThisPatient )
						{
							return currentAction->SuspendFor( new SurvivorHealFriend( patient ), "Trying to heal a friend" );			
						}
					}
				}

				// If here we couldn't heal them, try giving pills
				if ( TryGivePillsToPatient( patient, nearbyTravelDistance ) )
				{
					// we're the closest to the patient and have pills, give them
					return currentAction->SuspendFor( new SurvivorGivePillsToFriend( patient ), "Giving pills to a friend" );
				}
			}
			else if ( TryGivePillsToPatient( patient, nearbyTravelDistance ) )
			{
				// we're the closest to the patient and have pills, give them
				return currentAction->SuspendFor( new SurvivorGivePillsToFriend( patient ), "Giving pills to a friend" );
			}
		}
	}

	//
	// Heal ourselves, if we need to
	//
	// don't use a kit alone
	const float closeRange = 400.0f;
	if ( team.m_closest && team.GetDistanceToFriend( team.m_closest ) > closeRange )
	{
		// closest teammate is far away - don't use a kit yet
		isUsingKitAllowed = false;
	}

	if ( myApparentHealth < criticalHealth && isUsingKitAllowed )
	{
		// I need to use whatever kind of healing I can
		if ( GetTerrorWeapon( WEAPON_FIRST_AID_KIT ) != NULL )
		{
			// use my kit
			return currentAction->SuspendFor( new SurvivorHealSelf );
		}
	}
	
	if ( GetHealth() + GetHealthBuffer() < lowHealth )
	{
		if ( !IsInAnyCheckpoint() )
		{
			// use pills or adrenaline if I have them
			if ( GetTerrorWeapon( WEAPON_PAIN_PILLS ) != NULL )
			{
				// Pills are instant.
				return currentAction->SuspendFor( new SurvivorTakePills );
			}
			if ( GetTerrorWeapon( WEAPON_ADRENALINE ) != NULL )
			{
				// Adrenaline requires a bit of personal space since I need time to play the animation,
				// and I'll start over if I get interrupted
				if( GetTimeSinceAttackedByEnemy() > 2.0f )
				{
					return currentAction->SuspendFor( new SurvivorTakePills );
				}
			}
		}		
	}

	// no healing action right now
	return currentAction->Continue();
	}, this, currentAction );
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorBot::ScavengeNearbyItems( SurvivorAction *currentAction )
{
	// if we're under attack, don't try to scavenge 
	if ( !IsAvailable() )
	{
		return currentAction->Continue();
	}

	if ( !IsInAnyCheckpoint() && GetTimeSinceAttackedByEnemy() < 2.0f )
	{
		// we're busy fighting off the zombies, don't go hunting for loot, unless we're 
		// safe inside a checkpoint.
		return currentAction->Continue();
	}

	const SurvivorTeamSituation &team = GetTeamSituation();
	if ( team.IsAnyTeammateNearCheckpoint() )
	{
		// don't scavenge near a checkpoint - get inside
		return currentAction->Continue();
	}


	TerrorNavArea *myArea = GetLastKnownArea();
	if ( myArea == NULL )
	{
		return currentAction->Continue();
	}

	if ( TheDirector->IsFinale() && TheDirector->IsFinaleVehicleReady() )
	{
		// we should be escaping, not looking for items
		return currentAction->Continue();
	}

	// throttle frequency - testing if an item is reachable can be expensive
	// scavenge as quickly as we can in the checkpoint, so we're ready as soon as the humans are
	if ( m_scavengeTimer.IsElapsed() || myArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
	{
		m_scavengeTimer.Start( RandomFloat( 0.5f, 1.0f ) );

		// is there any loot nearby to collect?
		// NOTE: This should not return loot outside of the safe room if we havent left it yet
		CBaseEntity *loot;
		
		// This prevents bots running off wild in the middle of the match. NOTE: It's safe to ask this
		// in any game mode because the round is guaranteed NOT active if Scavenge mode is not being played. (sjb)
		loot = FindScavengeItem( 35.0f * 12.0f );

		if ( loot )
		{
			TerrorNavArea *lootArea = TheDirector->GetItemManager()->GetNavAreaForScavengeItem( loot );

			if ( !lootArea )
			{
				// this should never happen
				return currentAction->Continue();
			}

			// if we're not in a safe area, limit access to loot
			if ( !myArea || !myArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			{
				const float aheadFlowTolerance = 250.0f;
				if ( lootArea->GetFlowDistance() > GetFlowDistance() + aheadFlowTolerance )
				{
					// this loot is too far ahead yet
					return currentAction->Continue();
				}

				const float behindFlowTolerance = 750.0f;
				if ( lootArea->GetFlowDistance() < GetFlowDistance() - behindFlowTolerance )
				{
					// this loot is too far behind us to backtrack for
					return currentAction->Continue();
				}

				// regardless of flow, don't stray too far from the team
				if ( team.m_leader && ( loot->GetAbsOrigin() - team.m_leader->GetAbsOrigin() ).IsLengthGreaterThan( SurvivorBotMaxScavengeSeparation.GetFloat() ) )
				{
					// too far away
					return currentAction->Continue();
				}

				// don't collect healing items "in the wild" if someone else is closer to it
				CTerrorWeapon *pWeapon = ToTerrorWeapon( loot );
				if ( pWeapon )
				{
					if ( pWeapon->GetCSWpnData().GetWeaponType() == WEAPONTYPE_HEALING )
					{
						CTerrorPlayer *closest = TheDirector->GetTacticalServices()->GetSurvivorAbleToReachEntityFirst( loot );
						if ( !closest || !IsSelf( closest ) )
						{
							// someone else has dibs
							return currentAction->Continue();
						}
					}
				}
			}

			// there's a loot nearby - let's collect it
			// first, ask the new behavior if we can actually scavenge this loot right now,
			// to avoid a behavior loop that leaves us effectively immobile
			SurvivorCollectObject *behavior = new SurvivorCollectObject( loot );
			if ( behavior->ShouldGiveUp( this ) )
			{
				delete behavior;
			}
			else
			{
				return currentAction->SuspendFor( behavior, "Scavenging something" );
			}
		}
	}

	return currentAction->Continue();
}

SurvivorActionResult SurvivorBot::L4D1_ScavengeNearbyItems( SurvivorAction *currentAction )
{
	TerrorNavArea *myArea = GetLastKnownArea();
	if ( myArea == NULL )
	{
		return currentAction->Continue();
	}

	// frequency throttle of this is from inside L4D1SurvivorBehavior, as the only place it should be called is from L4D1SurvivorBehavior::Update

	// is there any loot nearby to collect?
	// NOTE: This should not return loot outside of the safe room if we havent left it yet
	CBaseEntity *loot = FindScavengeItem();
	if ( loot )
	{
		TerrorNavArea *lootArea = TheDirector->GetItemManager()->GetNavAreaForScavengeItem( loot );

		if ( !lootArea )
		{
			// this should never happen
			return currentAction->Continue();
		}

		const float aheadFlowTolerance = 250.0f;
		if ( lootArea->GetFlowDistance() > GetFlowDistance() + aheadFlowTolerance )
		{
			// this loot is too far ahead yet
			return currentAction->Continue();
		}

		const float behindFlowTolerance = 750.0f;
		if ( lootArea->GetFlowDistance() < GetFlowDistance() - behindFlowTolerance )
		{
			// this loot is too far behind us to backtrack for
			return currentAction->Continue();
		}

		// regardless of flow, don't stray too far from the team
		/*
		if ( team.m_leader && ( loot->GetAbsOrigin() - team.m_leader->GetAbsOrigin() ).IsLengthGreaterThan( SurvivorBotMaxScavengeSeparation.GetFloat() ) )
		{
			// too far away
			return currentAction->Continue();
		}*/
	
		// don't collect healing items
		CTerrorWeapon *pWeapon = ToTerrorWeapon( loot );
		if ( pWeapon && pWeapon->GetCSWpnData().GetWeaponType() == WEAPONTYPE_HEALING )
		{
			return currentAction->Continue();
		}

		// there's a loot nearby - let's collect it
		// first, ask the new behavior if we can actually scavenge this loot right now,
		// to avoid a behavior loop that leaves us effectively immobile
		SurvivorCollectObject *behavior = new SurvivorCollectObject( loot );
		if ( behavior->ShouldGiveUp( this ) )
		{
			delete behavior;
		}
		else
		{
			return currentAction->SuspendFor( behavior, "Scavenging something" );
		}
	}

	return currentAction->Continue();
}

//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorBot::TryLeaveCheckpoint( SurvivorAction *currentAction )
{
	const SurvivorTeamSituation &team = GetTeamSituation();

	// Only if we are all bots
	if ( !TheDirector->IsAllBotSurvivorTeam() || !team.IsSurvivingTeamAllBots() )
	{
		return currentAction->Continue();
	}

	// See if everyone is ready to go.
	for( int i=0; i<team.m_friendCount; ++i )
	{
		if ( team.m_friend[i]->IsFakeClient() )
		{
			if ( !( (SurvivorBot *)(team.m_friend[i].Get()) )->IsReadyToLeaveCheckpoint() )
			{
				// this guy isn't ready yet
				return currentAction->Continue();
			}
		}
	}	

	// everyone is ready - let's go
	return currentAction->Done( "Everyone is ready - moving out!" );
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorBot::InteractWithUsables( SurvivorAction *currentAction )
{
	const SurvivorTeamSituation &team = GetTeamSituation();

	// make sure we're not under attack, and there are no human teammates left alive
	if ( !IsAvailable() || 
		 !team.IsSurvivingTeamAllBots() || 
		 TheDirector->GetScriptedEventManager()->IsBattlefieldPanicEventActive() || 
		 TheDirector->GetScriptedEventManager()->IsPanicEventActive() ||
		 TheDirector->IsTankInPlay() ||
		 CTerrorGameRules::IsSurvivalMode() )
	{
		return currentAction->Continue();
	}

	// We don't need to check all the time.
	if ( m_checkUsablesTimer.IsElapsed() )
	{
		m_checkUsablesTimer.Start( RandomFloat( 3.0f, 5.0f ) );		

		// See what usable items there are here. Something might help us out.
		static CGameString buttonStr( "func_button" );
		CBaseEntity *pUseEntity = gEntList.FindEntityByClassnameNearestFast( buttonStr, GetAbsOrigin(), SurvivorBotUseButtonRange.GetFloat() );

		if ( !pUseEntity && TheDirector->AreAllSurvivorsInFinaleArea() )
		{
			// look for the finale radio
			pUseEntity = gEntList.FindEntityByClassnameNearest( "trigger_finale", GetAbsOrigin(), SurvivorBotUseButtonRange.GetFloat() );
		}

		if ( pUseEntity )
		{
			TerrorNavArea *buttonArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( 
				pUseEntity->WorldSpaceCenter(),
				false,
				2.0f * SurvivorBotUseButtonRange.GetFloat(),
				false,
				false );

			// only buttons within 500 flow, and reachable
			if ( buttonArea && fabs( buttonArea->GetFlowDistance() - GetFlowDistance() ) < 500.0f )
			{
				Vector vecUsePosition;
				buttonArea->GetClosestPointOnArea( pUseEntity->WorldSpaceCenter(), &vecUsePosition );

				if ( IsReachable( vecUsePosition ) )
				{
					// try to run up and use it!
					m_checkUsablesTimer.Start( RandomFloat( 20.0f, 30.0f ) );
					return currentAction->SuspendFor( new SurvivorUseObject( pUseEntity, vecUsePosition ), "Trying to use something to help us along" );
				}
			}
		}
	}

	return currentAction->Continue();
}

SurvivorActionResult SurvivorBot::L4D1_InteractWithUsables( SurvivorAction *currentAction )
{
	// make sure we're not under attack
	if ( !IsAvailable() )
	{
		return currentAction->Continue();
	}

	// We don't need to check all the time.
	if ( m_checkUsablesTimer.IsElapsed() )
	{
		m_checkUsablesTimer.Start( RandomFloat( 3.0f, 5.0f ) );		

		// see if there is a vacant minigun nearby
		static CGameString buttonStr( "prop_mounted_machine_gun" );
		CBaseEntity *pUseEntity = gEntList.FindEntityByClassnameNearestFast( buttonStr, GetAbsOrigin(), SurvivorBotUseButtonRange.GetFloat() );
		if ( pUseEntity && IsReachable( pUseEntity ) )
		{
			CPropMountedGun *pGun = assert_cast< CPropMountedGun * >( pUseEntity );

			if ( !pGun->IsOccupied() )
			{
				// try to run up and use it!
				m_checkUsablesTimer.Start( RandomFloat( 20.0f, 30.0f ) );
				return currentAction->SuspendFor( new SurvivorApproachMinigun( pUseEntity ), "Trying to approach and use a minigun" );
			}				
		}
	}

	return currentAction->Continue();
}

//----------------------------------------------------------------------------------------------
/**
 * Save friends who are in danger of dying right now!
 */
SurvivorActionResult SurvivorBot::SaveFriendsInImmediateTrouble( SurvivorAction *currentAction )
{
	const SurvivorTeamSituation &team = GetTeamSituation();

	// if we're under attack, can't save friends yet
	if ( !IsAvailable() )
	{
		if ( IsDebugging( NEXTBOT_BEHAVIOR ) )
		{
			DevMsg( "%3.2f: %s: SaveFriendsInImmediateTrouble: Not available at the moment\n", gpGlobals->curtime, GetDebugIdentifier() );
		}
		return currentAction->Continue();
	}

	// adjust how quickly we react to a teammate being pounced/tongued based on difficulty and game mode
	float rescueReactionTime = SurvivorBotFriendImmobilizedReactionTimeNormal.GetFloat();
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		rescueReactionTime = SurvivorBotFriendImmobilizedReactionTimeVS.GetFloat();
	}
	else if ( GetDifficulty() == DIFFICULTY_IMPOSSIBLE )
	{
		rescueReactionTime = SurvivorBotFriendImmobilizedReactionTimeExpert.GetFloat();
	}
	else if ( GetDifficulty() == DIFFICULTY_HARD )
	{
		rescueReactionTime = SurvivorBotFriendImmobilizedReactionTimeHard.GetFloat();
	}

	if( IsBeingHeroic() )
	{
		// React a little faster if I'm being heroic. Never longer than a second.
		rescueReactionTime = MIN( rescueReactionTime, 1.0f );
	}

	// Highest priority is saving friends from witches
	if ( !TheDirector->IsTankInPlay() && (team.m_downHuman || team.m_down) )
	{
		CTerrorPlayer *pVictim;
		team.m_downHuman != NULL ? pVictim = team.m_downHuman : pVictim = team.m_down;

		if( pVictim->HasWitchAttacker() )
		{
			CFmtStr modifiers( "Subject:%s", DescribeSubject( team.m_downHuman ) );
			SpeakIfAllowed( "SurvivorBotMovingToReviveFriend", SPEECH_PRIORITY_NORMAL, modifiers );
			return currentAction->SuspendFor( new SurvivorLiberateBesiegedFriend( pVictim, new SurvivorDispatchEnemy( pVictim->GetMyWitchAttacker() ) ), "Rescuing a downed friend from witch" );
		}
	}

	// if a friend is being Pounced by a Hunter, save them
	if ( team.GetPounceVictim() && !IsSelf( team.GetPounceVictim() ) && team.GetPounceVictim()->GetPounceDuration() > rescueReactionTime && IsReachable( team.GetPounceVictim() ) )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( team.GetPounceVictim() ) );
		SpeakIfAllowed( "SurvivorBotMoveToSavePouncedFriend", SPEECH_PRIORITY_NORMAL, modifiers );

		return currentAction->SuspendFor( new SurvivorLiberateBesiegedFriend( team.GetPounceVictim(), new SurvivorDislodgeVictim( team.GetPounceVictim(), true ) ), "Trying to dislodge Pounced friend!" );
	}

	// if a friend is being pulled by a Smoker, save them
	if ( team.GetTongueVictim() && !IsSelf( team.GetTongueVictim() ) && team.GetTongueVictim()->GetTongueTimer().IsGreaterThen( rescueReactionTime ) && IsReachable( team.GetTongueVictim() ) )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( team.GetTongueVictim() ) );
		SpeakIfAllowed( "SurvivorBotMoveToSaveTonguedFriend", SPEECH_PRIORITY_NORMAL, modifiers );

		CTerrorPlayer *victim = team.GetTongueVictim();
		if ( victim->IsHangingFromLedge() )
		{
			// if they are hanging from a ledge, we need to REVIVE them, not dislodge them
			return currentAction->SuspendFor( new SurvivorLiberateBesiegedFriend( victim, new SurvivorReviveFriend( victim ) ), "Rescuing friend ledge-hanging from a Smoker Tongue!" );
		}

		return currentAction->SuspendFor( new SurvivorLiberateBesiegedFriend( victim, new SurvivorDislodgeVictim( victim, true ) ), "Trying to dislodge Smoker-tongued friend!" );
	}

	// if a friend is being pummeled, save them
	if ( team.GetPummelVictim() && !IsSelf( team.GetPummelVictim() ) && IsReachable( team.GetPummelVictim() ) )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( team.GetPummelVictim() ) );
		SpeakIfAllowed( "SurvivorBotMoveToSavePummeledFriend", SPEECH_PRIORITY_NORMAL, modifiers );

		//if( GetRangeTo( team.GetPummelVictim() ) < 60.0f )
		//{
			return currentAction->SuspendFor( new SurvivorLiberateBesiegedFriend( team.GetPummelVictim(), new SurvivorDispatchEnemy( team.GetPummelVictim()->GetPummelAttacker() ) ), "Trying to dispatch Pummeler!" );
		//}

		//return currentAction->SuspendFor( new SurvivorLiberateBesiegedFriend( team.GetPummelVictim(), new SurvivorDislodgeVictim( team.GetPummelVictim(), false ) ), "Trying to dislodge Pummeled friend!" );
	}

	if ( team.GetJockeyVictim() && !IsSelf( team.GetJockeyVictim() ) && IsReachable( team.GetJockeyVictim() ) )
	{
#if 0
		CFmtStr modifiers( "Subject:%s", DescribeSubject( team.GetJockeyVictim() ) );
		SpeakIfAllowed( "SurvivorBotMoveToSaveJockeyedFriend", SPEECH_PRIORITY_NORMAL, modifiers );
#endif
		return currentAction->SuspendFor( new SurvivorLiberateBesiegedFriend( team.GetJockeyVictim(), new SurvivorDislodgeVictim( team.GetJockeyVictim(), true ) ), "Trying to dislodge Jockeyed friend!" );
	}
	// incapacitated friends who are under attack or who have nearly bled out need our help right now
	// it does no good to revive friends being beaten on, however
	const float criticalHealth = 150.0f;
	const float safeTime = 1.5f;

	bool bShouldHelpIncappedBots = true;

	if( team.m_down && TheDirector->IsFinale() )
	{
		NumHumansInRescueVehicleScan humanScan;
		ForEachSurvivor( humanScan );
		if( humanScan.GetCount() > 0 )
		{
			// Don't help any incapped bots in a finale if any humans are on the rescue vehicle, 
			// indicating that they intend to leave the fallen bot(s) for dead.
			bShouldHelpIncappedBots = false;
		}
	}

	// save humans first!
	if ( team.m_downHuman && !TheDirector->IsTankInPlay() )
	{
		// a human friend needs help
		CFmtStr modifiers( "Subject:%s", DescribeSubject( team.m_downHuman ) );
		SpeakIfAllowed( "SurvivorBotMovingToReviveFriend", SPEECH_PRIORITY_NORMAL, modifiers );

		return currentAction->SuspendFor( new SurvivorLiberateBesiegedFriend( team.m_downHuman, new SurvivorReviveFriend( team.m_downHuman ) ), "Rescuing a downed human friend in big trouble" );
	}

	if ( team.m_down && bShouldHelpIncappedBots && !IsSelf( team.m_down ) && ( team.m_downHealth < criticalHealth || team.m_down->GetTimeSinceAttackedByEnemy() > safeTime ) )
	{
		// a friend needs help
		CFmtStr modifiers( "Subject:%s", DescribeSubject( team.m_down ) );
		SpeakIfAllowed( "SurvivorBotMovingToReviveFriend", SPEECH_PRIORITY_NORMAL, modifiers );

		return currentAction->SuspendFor( new SurvivorLiberateBesiegedFriend( team.m_down, new SurvivorReviveFriend( team.m_down ) ), "Rescuing a downed friend in big trouble" );
	}

	return currentAction->Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * Save friends who are incapacitated or stuck in a rescue closet but otherwise safe for now.
 */
SurvivorActionResult SurvivorBot::RescueImmobilizedFriends( SurvivorAction *currentAction )
{
	// If we are perf-crawling then don't save friends
	if ( SurvivorBotPerfCrawl.GetBool() )
	{
		return currentAction->Continue();
	}

	// if we're under attack, can't save friends yet
	if ( !IsAvailable() )
	{
		return currentAction->Continue();
	}

	const SurvivorTeamSituation &team = GetTeamSituation();

	// rescue incapacitated friends, preferring humans to bots
	const float safeTime = 1.5f;

	CTerrorPlayer *pDownHumanTerrorPlayer = ToTerrorPlayer( team.m_downHuman );
	CTerrorPlayer *pDownTerrorPlayer = ToTerrorPlayer( team.m_down );

	if ( pDownHumanTerrorPlayer != NULL && !pDownHumanTerrorPlayer->HasWitchAttacker() )
	{
		if ( team.m_downHuman->GetTimeSinceAttackedByEnemy() > safeTime || IsBeingHeroic() )
		{
			CFmtStr modifiers( "Subject:%s", DescribeSubject( team.m_downHuman ) );
			SpeakIfAllowed( "SurvivorBotMovingToReviveFriend", SPEECH_PRIORITY_NORMAL, modifiers );

			return currentAction->SuspendFor( new SurvivorLiberateBesiegedFriend( team.m_downHuman, new SurvivorReviveFriend( team.m_downHuman ) ), "Rescuing a human friend" );
		}
	}
	else if ( pDownTerrorPlayer != NULL && !IsSelf( pDownTerrorPlayer ) && !pDownTerrorPlayer->HasWitchAttacker() && !TheDirector->IsFinaleVehicleReady() )
	{
		// Don't revive bot friends by using this code once the rescue vehicle is arrived.
		// Force the code in SaveFriendsInImmediateDanger to run. (sjb)
		if ( team.m_down->GetTimeSinceAttackedByEnemy() > safeTime )
		{
			CFmtStr modifiers( "Subject:%s", DescribeSubject( team.m_down ) );
			SpeakIfAllowed( "SurvivorBotMovingToReviveFriend", SPEECH_PRIORITY_NORMAL, modifiers );

			return currentAction->SuspendFor( new SurvivorLiberateBesiegedFriend( team.m_down, new SurvivorReviveFriend( team.m_down ) ), "Rescuing a bot friend" );
		}
	}

	// does a teammate need rescuing from a closet?
	CSurvivorRescue *rescue = NULL;
	static CGameString infoSurvivorRescueStr( "info_survivor_rescue" );
	while ( ( rescue = (CSurvivorRescue *)gEntList.FindEntityByClassnameFast( rescue, infoSurvivorRescueStr )) != NULL )
	{
		if ( rescue->IsCallingForHelp() && IsSelf( team.GetFriendClosestTo( rescue ) ) && IsReachable( rescue ) )
		{
			CFmtStr modifiers( "Subject:%s", DescribeSubject( rescue->GetSurvivor() ) );
			SpeakIfAllowed( "SurvivorBotMoveToRescueFriendFromCloset", SPEECH_PRIORITY_NORMAL, modifiers );

			return currentAction->SuspendFor( new SurvivorRescueBarricadedFriend( rescue ), "Rescuing a trapped friend" );
		}	
	}

	return currentAction->Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * Vocalize something in the future
 */
void SurvivorBot::Say( const char *concept, SayPriorityType priority, float delay, CBaseCombatCharacter *subject )
{
	// don't repeat ourselves
	const float minRepeatInterval = 5.0f;

	for( int i=0; i<m_vocalizeHistoryCount; ++i )
	{
		if ( FStrEq( concept, m_vocalizeHistory[i].m_concept ) )
		{
			if ( gpGlobals->curtime - m_vocalizeHistory[i].m_timestamp < minRepeatInterval )
			{
				// too soon to say this again
				return;
			}
		}
	}

	if ( m_vocalizeConcept )
	{
		// we're waiting to say something already
		if ( m_vocalizePriority > priority )
		{
			// new vocal is less important - skip it
			return;
		}
	}

	m_vocalizeConcept = concept;
	m_vocalizePriority = priority;
	m_vocalizeTimer.Start( delay );
	m_vocalizeSubject = subject;

	// remember when we said this
	m_vocalizeHistory[ m_vocalizeHistoryIndex ].m_concept = concept;
	m_vocalizeHistory[ m_vocalizeHistoryIndex ].m_timestamp = gpGlobals->curtime;

	if ( ++m_vocalizeHistoryIndex >= VOCALIZE_HISTORY_COUNT )
	{
		m_vocalizeHistoryIndex = 0;
	}

	if ( m_vocalizeHistoryCount < VOCALIZE_HISTORY_COUNT )
	{
		++m_vocalizeHistoryCount;
	}
}


//----------------------------------------------------------------------------------------------
/**
 * Invoked when we earn an award/demerit
 */
void SurvivorBot::OnAwardEarned( AwardType type, CBaseEntity *subject )
{
	BaseClass::OnAwardEarned( type, subject );

	if ( TerrorAward::GetCategoryFromType( type ) != AWARD_CATEGORY_FAULT )
	{
		switch( type )
		{
		case AWARD_IT_SURVIVOR:
		case AWARD_GRENADIER:
		case AWARD_BOOMER_COMBO:
		case AWARD_HULK_SLAYER:
		case AWARD_WITCH_SLAYER:
		case AWARD_WITCH_EXECUTIONER:
		case AWARD_SKEET_SHOOT:
		case AWARD_PARRY:
		case AWARD_VOMIT_STOP:
		case AWARD_HULK_SHUT_OUT:
			Say( "SurvivorBotAwardHurrah", SAY_BORING, RandomFloat( 0.5f, 1.0f ) );
			break;
		}
	}
}


//----------------------------------------------------------------------------------------------
bool SurvivorBot::SetHumanSpectator( CTerrorPlayer *player )
{
	if ( m_humanSpectatorUserID.Get() > 0 )
		return false;

	m_humanSpectatorUserID = player->GetUserID();
	m_humanSpectatorEntIndex = player->entindex();
	m_loadingProgress = 0;
	m_isHumanSpectatorLoading = false;
	if ( m_loadingPlayerName.Get()[0] != '\0' )
	{
		Q_strncpy( m_loadingPlayerName.GetForModify(), "", MAX_PLAYER_NAME_LENGTH );
	}
	m_loadingPlayerNeedsUpgrade = false;

	return true;
}


//----------------------------------------------------------------------------------------------
bool SurvivorBot::SetHumanSpectatorByUserID( int userID, const char *playerName )
{
	if ( m_humanSpectatorUserID.Get() > 0 )
		return false;

	m_humanSpectatorUserID = userID;

	CBasePlayer *pPlayer = UTIL_PlayerByUserId( userID );
	if ( pPlayer )
	{
		m_humanSpectatorEntIndex = pPlayer->entindex();
	}
	else
	{
		m_humanSpectatorEntIndex = 0;
	}
	m_loadingProgress = 0;
	m_isHumanSpectatorLoading = true;
	Q_strncpy( m_loadingPlayerName.GetForModify(), playerName, MAX_PLAYER_NAME_LENGTH );
	m_loadingPlayerNeedsUpgrade = userID > 0 && !TheDirector->IsTransitionScenarioRestart();

	return true;
}


//----------------------------------------------------------------------------------------------
void SurvivorBot::ResetHumanSpectator( void )
{
	m_humanSpectatorUserID = 0;
	m_humanSpectatorEntIndex = 0;
	m_loadingProgress = 0;
	m_isHumanSpectatorLoading = false;
	if ( m_loadingPlayerName.Get()[0] != '\0' )
	{
		Q_strncpy( m_loadingPlayerName.GetForModify(), "", MAX_PLAYER_NAME_LENGTH );
	}
	m_loadingPlayerNeedsUpgrade = false;
	//engine->SetFakeClientConVarValue( edict(), "name", SurvivorCharacterDisplayName( GetCharacter() ) );
}


//--------------------------------------------------------------------------------------------------------
void SurvivorBot::Event_Killed( const CTakeDamageInfo &info )
{
	BaseClass::Event_Killed( info );

	// If there's a human waiting to take over, let him in (we're dead, so we don't have to give him our position, health, etc).
	if ( m_humanSpectatorUserID.Get() > 0 )
	{
		Assert( GetTeamNumber() == TEAM_SURVIVOR );

		CTerrorPlayer *humanSpectator = ToTerrorPlayer( UTIL_PlayerByUserId( m_humanSpectatorUserID.Get() ) );
		if ( humanSpectator )
		{
			SurvivorCharacterType character = GetCharacter();
			HandleCommand_JoinTeam( TEAM_SPECTATOR );

			// Note the human's idle state when swapping him back to survivor
			humanSpectator->NoteIdleStateWhenTakingOverDeadBot();
			bool wasIdle = humanSpectator->WasIdleWhenTakingOverBot();

			humanSpectator->HandleCommand_JoinTeam( TEAM_SURVIVOR, character );

			if ( wasIdle )
			{
				// Now force him to be idle when rescued.  HandleCommand_JoinTeam chains through to Spawn,
				// which clears this state, so we check above, and set it back for real after the Spawn.
				humanSpectator->ForceIdleStateWhenTakingOverDeadBot();
			}
			ResetHumanSpectator();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Switch to given weapon if has ammo (false if failed)
 */
bool SurvivorBot::Weapon_Switch( CBaseCombatWeapon *pWeapon, int viewmodelindex )
{
	m_weaponSwitchTimer.Start();

	return BaseClass::Weapon_Switch( pWeapon, viewmodelindex );
}

//--------------------------------------------------------------------------------------------------------
/**
 * Fill in useful data for the response rules to parse
 */
void SurvivorBot::ModifyOrAppendCriteria( AI_CriteriaSet& set )
{
	set.AppendCriteria( "BotIsAvailable", IsAvailable() ? "1" : "0" );
	set.AppendCriteria( "BotIsNearCheckpoint", IsNearCheckpoint() ? "1" : "0" );
	set.AppendCriteria( "BotIsInNarrowCorridor", IsInNarrowCorridor() ? "1" : "0" );
//	set.AppendCriteria( "BotIsHurrying", GetIntentionInterface()->ShouldHurry( this ) ? "1" : "0" );

	const SurvivorTeamSituation &team = GetTeamSituation();
	set.AppendCriteria( "BotTeamLeader", DescribeSubject( team.m_leader ) );
	set.AppendCriteria( "BotClosestFriend", DescribeSubject( team.m_closest ) );
	set.AppendCriteria( "BotClosestHumanFriend", DescribeSubject( team.m_closestHuman ) );
	set.AppendCriteria( "BotClosestInCombatFriend", DescribeSubject( team.m_closestInCombat ) );
	set.AppendCriteria( "BotClosestVisibleFriend", DescribeSubject( team.m_closestVisible ) );

	CFmtStr time( "%f", team.GetTimeSinceAnyFriendVisible() );
	set.AppendCriteria( "BotTimeSinceAnyFriendVisible", time );

	CFmtStr nearCount( "%d", team.GetCoverageCount() );
	set.AppendCriteria( "BotNearbyVisibleFriendCount", nearCount );

	BaseClass::ModifyOrAppendCriteria( set );
}


//--------------------------------------------------------------------------------------------------------
/**
 * For use with response rules
 */
const char *DescribeSubject( CBaseEntity *subject )
{
	if ( subject == NULL )
	{
		return "";
	}

	if ( subject->GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( subject->IsPlayer() )
		{
			return ZombieClassName( ToTerrorPlayer( subject )->GetClass() );
		}
		else if ( subject->MyInfectedPointer() )
		{
			return ZombieClassName( subject->MyInfectedPointer()->GetClass() );
		}
	}
	else if ( IsASurvivorTeam( subject->GetTeamNumber() ) && subject->IsPlayer() )
	{
		return SurvivorCharacterName( ToTerrorPlayer( subject )->GetCharacter() );
	}

	if ( FClassnameIs( subject, "pipe_bomb_projectile" ) )
	{
		return "PIPE_BOMB";
	}

	return "";
}

//-----------------------------------------------------------------------------------------------------------------
// Since L4D2 has larger finale maps than L4D1, we don't let bots sprint all the way to the rescue vehicle as 
// soon as it is ready. Now if the bot is escorting a human, they're not allowed into the rescue vehicle until a
// human from the team is in it.
//-----------------------------------------------------------------------------------------------------------------
bool SurvivorBot::IsAllowedToMoveToRescueVehicle()
{
	if( !IsEscortingHumanPlayers() || GetTeamSituation().IsSurvivingTeamAllBots() )
	{
		// Go for it!
		return true;
	}

	NumHumansInRescueVehicleScan rescueScan;
	ForEachSurvivor( rescueScan );
	return rescueScan.GetCount() > 0;
}

//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
bool SurvivorBot::IsAnyWitchCloserThan( float flDist )
{
	float flDistSqr = Square( flDist );
	Infected *pWitch;

	for( int i = 0 ; i < TheWitches.Count() ; i++ )
	{
		pWitch = TheWitches[ i ];
		if( pWitch->GetAbsOrigin().DistToSqr( GetAbsOrigin() ) < flDistSqr && pWitch->IsAlive() )
		{
			return true;
		}
	}

	return false;
}
