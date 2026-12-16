//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: encapsulates and implements all the accessing of the game dll from external
//			sources (only the engine at the time of writing)
//			This files ONLY contains functions and data necessary to build an interface
//			to external modules
//===========================================================================//

#include "cbase.h"
#include "namedpoints.h"
#include "zoneswitches.h"
#include "gamestringpool.h"
#include "mapentities_shared.h"
#include "game.h"
#include "entityapi.h"
#include "client.h"
#include "saverestore.h"
#include "entitylist.h"
#include "gamerules.h"
#include "soundent.h"
#include "player.h"
#include "server_class.h"
#include "ai_node.h"
#include "ai_link.h"
#include "ai_saverestore.h"
#include "ai_networkmanager.h"
#include "ndebugoverlay.h"
#include "ivoiceserver.h"
#include <stdarg.h>
#include "movehelper_server.h"
#include "networkstringtable_gamedll.h"
#include "filesystem.h"
#include "func_areaportalwindow.h"
#include "igamesystem.h"
#include "init_factory.h"
#include "vstdlib/random.h"
#include "env_wind_shared.h"
#include "engine/ienginesound.h"
#include "ispatialpartition.h"
#include "textstatsmgr.h"
#include "bitbuf.h"
#include "saverestoretypes.h"
#include "physics_saverestore.h"
#include "achievement_saverestore.h"
#include "tier0/vprof.h"
#include "effect_dispatch_data.h"
#include "engine/istaticpropmgr.h"
#include "templateentities.h"
#include "ai_speech.h"
#include "soundenvelope.h"
#include "usermessages.h"
#include "physics.h"
#include "igameevents.h"
#include "eventlog.h"
#include "datacache/idatacache.h"
#include "engine/ivdebugoverlay.h"
#include "shareddefs.h"
#include "props.h"
#include "timedeventmgr.h"
#include "gameinterface.h"
#include "eventqueue.h"
#include "hltvdirector.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "nav_mesh.h"
#include "ai_responsesystem.h"
#include "saverestore_stringtable.h"
#include "util.h"
#include "tier0/icommandline.h"
#include "datacache/imdlcache.h"
#include "engine/iserverplugin.h"
#include "engine/inetsupport.h"
#ifdef _WIN32
#include "ienginevgui.h"
#ifdef TERROR
#include "vgui_gamedll_int.h"
#include "vgui_controls/animationcontroller.h"
#endif
#endif
#include "ragdoll_shared.h"
#include "toolframework/iserverenginetools.h"
#include "sceneentity.h"
#include "appframework/iappsystemgroup.h"
#include "scenefilecache/iscenefilecache.h"
#include "tier2/tier2.h"
#include "particles/particles.h"
#include "gamestats.h"
#include "ixboxsystem.h"
#include "matchmaking/imatchframework.h"
#include "querycache.h"
#include "shadowmap_transmit.h"
#include "world.h"
#include "particle_parse.h"
#include "steam/steam_gameserver.h"
#include "tier3/tier3.h"
#include "serverbenchmark_base.h"
#include "vscript/ivscript.h"
#include "foundryhelpers_server.h"
#include "entity_tools_server.h"
#include "foundry/iserverfoundry.h"
#include "point_template.h"
#include "../../engine/iblackbox.h"
#include "vstdlib/jobthread.h"
#include "vscript_server.h"
#include "serverdemo_system.h"

#ifdef INFESTED_DLL
#include "missionchooser/iasw_mission_chooser.h"
#endif

#ifdef PORTAL2
#include "portal2/photo.h"
#endif // PORTAL2

#if defined( TERROR )
#include "terrorgamerules.h"
#include "matchmaking/left4dead/imatchext_l4d.h"
#include "zombiemanager.h"
#include "team.h"
#include "survivorbot/survivorbot.h"
#include "director.h"
#include "director_itemmanager.h"
extern void InstallBotControl( void );
extern void RemoveBotControl( void );
#elif defined( CSTRIKE_DLL ) // BOTPORT: TODO: move these ifdefs out
#include "bot/bot.h"
#endif

#ifdef PORTAL
#include "prop_portal_shared.h"
#include "portal_player.h"
#endif

// TERROR
#include "terror/director.h"
#include "terror/director_session.h"
#include "terror/playerreport.h"
#include "terror/awardpool.h"
#include "nextbotmanager.h"
#include "tutor.h"
#include "terrorshared.h"

#ifdef _WIN32
#include "igameuifuncs.h"
#endif

extern IToolFrameworkServer *g_pToolFrameworkServer;
extern IParticleSystemQuery *g_pParticleSystemQuery;

extern ConVar commentary;


IUploadGameStats *gamestatsuploader = NULL;

#if !defined( NO_STEAM )
#include "iworkshop.h"
#endif // !NO_STEAM


#include "serverhooks.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CTimedEventMgr g_NetworkPropertyEventMgr;

ISaveRestoreBlockHandler *GetEventQueueSaveRestoreBlockHandler();
ISaveRestoreBlockHandler *GetCommentarySaveRestoreBlockHandler();

CUtlLinkedList<CMapEntityRef, unsigned short> g_MapEntityRefs;

// Engine interfaces.
IVEngineServer	*engine = NULL;
IVoiceServer	*g_pVoiceServer = NULL;
#if !defined(_STATIC_LINKED)
IFileSystem		*filesystem = NULL;
#else
extern IFileSystem *filesystem;
#endif
INetworkStringTableContainer *networkstringtable = NULL;
IStaticPropMgrServer *staticpropmgr = NULL;
IUniformRandomStream *random = NULL;
IEngineSound *enginesound = NULL;
ISpatialPartition *partition = NULL;
IVModelInfo *modelinfo = NULL;
IEngineTrace *enginetrace = NULL;
IGameEventManager2 *gameeventmanager = NULL;
IDataCache *datacache = NULL;
IVDebugOverlay * debugoverlay = NULL;
ISoundEmitterSystemBase *soundemitterbase = NULL;
IServerPluginHelpers *serverpluginhelpers = NULL;
INetSupport *pINetSupport = NULL;
#ifdef SERVER_USES_VGUI
IEngineVGui *enginevgui = NULL;
#endif // SERVER_USES_VGUI
IServerEngineTools *serverenginetools = NULL;
IServerFoundry *serverfoundry = NULL;
ISceneFileCache *scenefilecache = NULL;
#ifdef SERVER_USES_VGUI
IGameUIFuncs *gameuifuncs = NULL;
#endif // SERVER_USES_VGUI
IXboxSystem *xboxsystem = NULL;	// Xbox 360 only
IScriptManager *scriptmanager = NULL;
IBlackBox *blackboxrecorder = NULL;

#if !defined( NO_STEAM )
IWorkshop *workshop = NULL;
#endif // !NO_STEAM

#ifdef INFESTED_DLL
IASW_Mission_Chooser *missionchooser = NULL;
#endif

#ifdef TERROR
IMatchExtL4D *g_pMatchExtL4D = NULL;
#endif

IGameSystem *SoundEmitterSystem();

bool ModelSoundsCacheInit();
void ModelSoundsCacheShutdown();

void SceneManager_ClientActive( CBasePlayer *player );

class IMaterialSystem;
class IStudioRender;

#ifdef _DEBUG
static ConVar s_UseNetworkVars( "UseNetworkVars", "1", FCVAR_CHEAT, "For profiling, toggle network vars." );
#endif

// For memory sampling on the Xbox 360
ConVar sv_no_navmesh( "sv_no_navmesh", "0", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Block loading of the navmesh. Unplayable, only used for memory sampling." );

extern ConVar sv_noclipduringpause;
ConVar sv_massreport( "sv_massreport", "0" );
ConVar sv_force_transmit_ents( "sv_force_transmit_ents", "0", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Will transmit all entities to client, regardless of PVS conditions (will still skip based on transmit flags, however)." );

ConVar sv_autosave( "sv_autosave", "1", 0, "Set to 1 to autosave game on level transition. Does not affect autosave triggers." );
ConVar *sv_maxreplay = NULL;
ConVar ent_steadystate_delay( "ent_steadystate_delay", "5", 0, "Time in seconds without network state changes until an entity is considered for trickle updates" );
ConVar ent_steadystate_enable( "ent_steadystate_enable", "1" );
ConVar ent_steadystate_cooldown( "ent_steadystate_cooldown", "5.0", 0, "Time in seconds after player state changes before steady state changes can occur." );

static ConVar  *g_pcv_commentary = NULL;
static ConVar *g_pcv_ThreadMode = NULL;

ConVar debug_l4dverbose( "debug_l4dverbose", "1", 0, "Add more l4d specific data to the bug report." );

#if !defined(NO_STEAM)
//-----------------------------------------------------------------------------
// Purpose: singleton accessor
//-----------------------------------------------------------------------------
static CSteam3Server s_Steam3Server;
CSteam3Server  &Steam3Server()
{
	return s_Steam3Server;
}

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CSteam3Server::CSteam3Server() 
{
	m_bInitialized = false;
}
#endif

// String tables
INetworkStringTable *g_pStringTableParticleEffectNames = NULL;
INetworkStringTable *g_pStringTableEffectDispatch = NULL;
INetworkStringTable *g_pStringTableVguiScreen = NULL;
INetworkStringTable *g_pStringTableMaterials = NULL;
INetworkStringTable *g_pStringTableInfoPanel = NULL;
INetworkStringTable *g_pStringTableClientSideChoreoScenes = NULL;

#if defined( TERROR )
INetworkStringTable *g_pStringTableMeleeWeapons = NULL;
#endif

CStringTableSaveRestoreOps g_VguiScreenStringOps;

// Holds global variables shared between engine and game.
CGlobalVars *gpGlobals;
static int		g_nCommandClientIndex = 0;

// The chapter number of the current
static int		g_nCurrentChapterIndex = -1;

static ConVar sv_showhitboxes( "sv_showhitboxes", "-1", FCVAR_CHEAT, "Send server-side hitboxes for specified entity to client (NOTE:  this uses lots of bandwidth, use on listen server only)." );

static ClientPutInServerOverrideFn g_pClientPutInServerOverride = NULL;
static void UpdateChapterRestrictions( const char *mapname );

CSharedEdictChangeInfo *g_pSharedChangeInfo = NULL;

IChangeInfoAccessor *CBaseEdict::GetChangeAccessor()
{
	return engine->GetChangeAccessor( (const edict_t *)this );
}

const IChangeInfoAccessor *CBaseEdict::GetChangeAccessor() const
{
	return engine->GetChangeAccessor( (const edict_t *)this );
}

const char *GetHintTypeDescription( CAI_Hint *pHint );

void ClientPutInServerOverride( ClientPutInServerOverrideFn fn )
{
	g_pClientPutInServerOverride = fn;
}

ConVar ai_post_frame_navigation( "ai_post_frame_navigation", "0" );
class CPostFrameNavigationHook;
extern CPostFrameNavigationHook *PostFrameNavigationSystem( void );

static bool g_bHeadTrackingEnabled = false;

bool IsHeadTrackingEnabled()
{
#if defined( HL2_DLL )
	return g_bHeadTrackingEnabled;
#else
	return false;
#endif
}

// True if -pressdemo is on the commandline. Use for showfloor demos, such as E3.
static bool g_bPressDemoMode = false;
bool IsPressDemoMode( void )
{
	return g_bPressDemoMode;
}

//-----------------------------------------------------------------------------
// Also in cdll so linked libs can extern it
//-----------------------------------------------------------------------------
bool UTIL_IsDedicatedServer( void )
{
	return engine->IsDedicatedServer();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : int
//-----------------------------------------------------------------------------
int UTIL_GetCommandClientIndex( void )
{
	// -1 == unknown,dedicated server console
	// 0  == player 1

	// Convert to 1 based offset
	return (g_nCommandClientIndex+1);
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : CBasePlayer
//-----------------------------------------------------------------------------
CBasePlayer *UTIL_GetCommandClient( void )
{
	int idx = UTIL_GetCommandClientIndex();
	if ( idx > 0 )
	{
		return UTIL_PlayerByIndex( idx );
	}

	// HLDS console issued command
	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: Retrieves the MOD directory for the active game (ie. "hl2")
//-----------------------------------------------------------------------------

bool UTIL_GetModDir( char *lpszTextOut, unsigned int nSize )
{
	// Must pass in a buffer at least large enough to hold the desired string
	const char *pGameDir = CommandLine()->ParmValue( "-game", "hl2" );
	Assert( strlen(pGameDir) <= nSize );
	if ( strlen(pGameDir) > nSize )
		return false;

	Q_strncpy( lpszTextOut, pGameDir, nSize );
	if ( Q_strnchr( lpszTextOut, '/', nSize ) || Q_strnchr( lpszTextOut, '\\', nSize ) )
	{
		// Strip the last directory off (which will be our game dir)
		Q_StripLastDir( lpszTextOut, nSize );
		
		// Find the difference in string lengths and take that difference from the original string as the mod dir
		int dirlen = Q_strlen( lpszTextOut );
		Q_strncpy( lpszTextOut, pGameDir + dirlen, Q_strlen( pGameDir ) - dirlen + 1 );
	}

	return true;
}

extern void InitializeCvars( void );

CBaseEntity*	FindPickerEntity( CBasePlayer* pPlayer );
CAI_Node*		FindPickerAINode( CBasePlayer* pPlayer, NodeType_e nNodeType );
CAI_Link*		FindPickerAILink( CBasePlayer* pPlayer );
float			GetFloorZ(const Vector &origin);
void			UpdateAllClientData( void );
void			DrawMessageEntities();

CON_COMMAND_F( sv_showhitboxes_cursor, "Show the hitboxes of the pointed-at entity", FCVAR_CHEAT )
{
	CBaseEntity	*pEnt = FindPickerEntity( UTIL_GetCommandClient() );
	if ( pEnt == NULL) return;

	sv_showhitboxes.SetValue( pEnt->entindex() );
}

#include "ai_network.h"

// For now just using one big AI network
extern ConVar think_limit;


#if 0
//-----------------------------------------------------------------------------
// Purpose: Draw output overlays for any measure sections
// Input  : 
//-----------------------------------------------------------------------------
void DrawMeasuredSections(void)
{
	int		row = 1;
	float	rowheight = 0.025;

	CMeasureSection *p = CMeasureSection::GetList();
	while ( p )
	{
		char str[256];
		Q_snprintf(str,sizeof(str),"%s",p->GetName());
		NDebugOverlay::ScreenText( 0.01,0.51+(row*rowheight),str, 255,255,255,255, 0.0 );
		
		Q_snprintf(str,sizeof(str),"%5.2f\n",p->GetTime().GetMillisecondsF());
		//Q_snprintf(str,sizeof(str),"%3.3f\n",p->GetTime().GetSeconds() * 100.0 / Plat_FloatTime());
		NDebugOverlay::ScreenText( 0.28,0.51+(row*rowheight),str, 255,255,255,255, 0.0 );

		Q_snprintf(str,sizeof(str),"%5.2f\n",p->GetMaxTime().GetMillisecondsF());
		//Q_snprintf(str,sizeof(str),"%3.3f\n",p->GetTime().GetSeconds() * 100.0 / Plat_FloatTime());
		NDebugOverlay::ScreenText( 0.34,0.51+(row*rowheight),str, 255,255,255,255, 0.0 );


		row++;

		p = p->GetNext();
	}

	bool sort_reset = false;

	// Time to redo sort?
	if ( measure_resort.GetFloat() > 0.0 &&
		Plat_FloatTime() >= CMeasureSection::m_dNextResort )
	{
		// Redo it
		CMeasureSection::SortSections();
		// Set next time
		CMeasureSection::m_dNextResort = Plat_FloatTime() + measure_resort.GetFloat();
		// Flag to reset sort accumulator, too
		sort_reset = true;
	}

	// Iterate through the sections now
	p = CMeasureSection::GetList();
	while ( p )
	{
		// Update max 
		p->UpdateMax();

		// Reset regular accum.
		p->Reset();
		// Reset sort accum less often
		if ( sort_reset )
		{
			p->SortReset();
		}
		p = p->GetNext();
	}

}
#endif

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void DrawAllDebugOverlays( void ) 
{
	NDebugOverlay::PurgeTextOverlays();

	// If in debug select mode print the selection entities name or classname
	if (CBaseEntity::m_bInDebugSelect)
	{
		CBasePlayer* pPlayer =  UTIL_PlayerByIndex( CBaseEntity::m_nDebugPlayer );

		if (pPlayer)
		{
			// First try to trace a hull to an entity
			CBaseEntity *pEntity = FindPickerEntity( pPlayer );

			if ( pEntity ) 
			{
				pEntity->DrawDebugTextOverlays();
				pEntity->DrawBBoxOverlay();
				pEntity->SendDebugPivotOverlay();
			}
		}
	}

	// --------------------------------------------------------
	//  Draw debug overlay lines 
	// --------------------------------------------------------
	UTIL_DrawOverlayLines();

#ifndef TERROR // There is no AI network manager in L4D; it uses a nav mesh.
	// ------------------------------------------------------------------------
	// If in wc_edit mode draw a box to highlight which node I'm looking at
	// ------------------------------------------------------------------------
	if (engine->IsInEditMode())
	{
		CBasePlayer* pPlayer = UTIL_PlayerByIndex( CBaseEntity::m_nDebugPlayer );
		if (pPlayer) 
		{
			if (g_pAINetworkManager->GetEditOps()->m_bLinkEditMode)
			{
				CAI_Link* pAILink = FindPickerAILink(pPlayer);
				if (pAILink)
				{
					// For now just using one big AI network
					Vector startPos = g_pBigAINet->GetNode(pAILink->m_iSrcID)->GetPosition(g_pAINetworkManager->GetEditOps()->m_iHullDrawNum);
					Vector endPos	= g_pBigAINet->GetNode(pAILink->m_iDestID)->GetPosition(g_pAINetworkManager->GetEditOps()->m_iHullDrawNum);
					Vector linkDir	= startPos-endPos;
					float linkLen = VectorNormalize( linkDir );
					
					// Draw in green if link that's been turned off
					if (pAILink->m_LinkInfo & bits_LINK_OFF)
					{
						NDebugOverlay::BoxDirection(startPos, Vector(-4,-4,-4), Vector(-linkLen,4,4), linkDir, 0,255,0,40,0);
					}
					else
					{
						NDebugOverlay::BoxDirection(startPos, Vector(-4,-4,-4), Vector(-linkLen,4,4), linkDir, 255,0,0,40,0);
					}
				}
			}
			else
			{
				CAI_Node* pAINode;
				if (g_pAINetworkManager->GetEditOps()->m_bAirEditMode)
				{
					pAINode = FindPickerAINode(pPlayer,NODE_AIR);
				}
				else
				{
					pAINode = FindPickerAINode(pPlayer,NODE_GROUND);
				}

				if (pAINode)
				{
					Vector vecPos = pAINode->GetPosition(g_pAINetworkManager->GetEditOps()->m_iHullDrawNum);
					NDebugOverlay::Box( vecPos, Vector(-8,-8,-8), Vector(8,8,8), 255,0,0,40,0);

					if ( pAINode->GetHint() )
					{
						CBaseEntity *pEnt = (CBaseEntity *)pAINode->GetHint();
						if ( pEnt->GetEntityName() != NULL_STRING )
						{
							NDebugOverlay::Text( vecPos + Vector(0,0,6), STRING(pEnt->GetEntityName()), false, 0 );
						}
						NDebugOverlay::Text( vecPos, GetHintTypeDescription( pAINode->GetHint() ), false, 0 );
					}
				}
			}
			// ------------------------------------
			// If in air edit mode draw guide line
			// ------------------------------------
			if (g_pAINetworkManager->GetEditOps()->m_bAirEditMode)
			{
				UTIL_DrawPositioningOverlay(g_pAINetworkManager->GetEditOps()->m_flAirEditDistance);
			}
			else
			{
				NDebugOverlay::DrawGroundCrossHairOverlay();
			}
		}
	}

	// For not just using one big AI Network
	if ( g_pAINetworkManager )
	{
		g_pAINetworkManager->GetEditOps()->DrawAINetworkOverlay();
	}
#endif

	// PERFORMANCE: only do this in developer mode
	if ( g_pDeveloper->GetInt() )
	{
		// iterate through all objects for debug overlays
		const CEntInfo *pInfo = gEntList.FirstEntInfo();

		for ( ;pInfo; pInfo = pInfo->m_pNext )
		{
			CBaseEntity *ent = (CBaseEntity *)pInfo->m_pEntity;
			// HACKHACK: to flag off these calls
			if ( ent->m_debugOverlays || ent->m_pTimedOverlay )
			{
				MDLCACHE_CRITICAL_SECTION();
				ent->DrawDebugGeometryOverlays();
			}
		}
	}

	if ( sv_massreport.GetInt() )
	{
		// iterate through all objects for debug overlays
		const CEntInfo *pInfo = gEntList.FirstEntInfo();

		for ( ;pInfo; pInfo = pInfo->m_pNext )
		{
			CBaseEntity *ent = (CBaseEntity *)pInfo->m_pEntity;
			if (!ent->VPhysicsGetObject())
				continue;

			char tempstr[512];
			Q_snprintf(tempstr, sizeof(tempstr),"%s: Mass: %.2f kg / %.2f lb (%s)", 
				STRING(ent->GetModelName()), ent->VPhysicsGetObject()->GetMass(), 
				kg2lbs(ent->VPhysicsGetObject()->GetMass()), 
				GetMassEquivalent(ent->VPhysicsGetObject()->GetMass()));
			ent->EntityText(0, tempstr, 0);
		}
	}

	// A hack to draw point_message entities w/o developer required
	DrawMessageEntities();
}

// enable threading of init functions on x360
static ConVar sv_threaded_init("sv_threaded_init", IsX360() ? "1" : "0");

static bool InitGameSystems( CreateInterfaceFn appSystemFactory )
{
	// The string system must init first + shutdown last
	IGameSystem::Add( GameStringSystem() );

	// Physics must occur before the sound envelope manager
	IGameSystem::Add( PhysicsGameSystem() );

	// Precache system must be next (requires physics game system)
	IGameSystem::Add( g_pPrecacheRegister );

#ifndef TERROR
	// Used to service deferred navigation queries for NPCs
	IGameSystem::Add( (IGameSystem *) PostFrameNavigationSystem() );
#endif

	// Add game log system
	IGameSystem::Add( GameLogSystem() );

	// Add HLTV director 
	IGameSystem::Add( HLTVDirectorSystem() );

	// Add sound emitter
	IGameSystem::Add( SoundEmitterSystem() );

#ifdef SERVER_USES_VGUI
	// Startup vgui
	if ( enginevgui )
	{
		if(!VGui_Startup( appSystemFactory ))
			return false;
	}
#endif // SERVER_USES_VGUI

	// load Mod specific game events ( MUST be before InitAllSystems() so it can pickup the mod specific events)
	gameeventmanager->LoadEventsFromFile("resource/ModEvents.res");

#ifdef CSTRIKE_DLL // BOTPORT: TODO: move these ifdefs out
	InstallBotControl();
#endif

	if ( !IGameSystem::InitAllSystems() )
		return false;

	// Due to dependencies, these are not autogamesystems
	if ( !ModelSoundsCacheInit() )
	{
		return false;
	}

	// Parse the particle manifest file & register the effects within it
//	ParseParticleEffects( false );

	InvalidateQueryCache();

	// TERROR
	TheDirector = new CDirector;
	TheDirector->Init();
	ThePlayerReporter = new PlayerReporter;
	TheAwardPool = new CAwardPool;
	TheTutor().Reset();

	// create the Navigation Mesh interface
	TheNavMesh = NavMeshFactory();

	// init the gamestatsupload connection
	gamestatsuploader->InitConnection();

	return true;
}

CServerGameDLL g_ServerGameDLL;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR(CServerGameDLL, IServerGameDLL, INTERFACEVERSION_SERVERGAMEDLL, g_ServerGameDLL);

CZoneSwitches g_Zone = {};
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CZoneSwitches, CZoneSwitches, ZONE_SWITCHES_VERSION, g_Zone );
CZoneServerData g_ZoneServer;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CZoneServerData, CZoneServerData, ZONE_SERVER_DATA_VERSION, g_ZoneServer );

// The server thread owns both tables. No listener may survive its bridge DLL.
#include "serverentityapi.h"

ServerHooks::CGamePoints g_ServerGamePoints;
EXPORT_SERVER_REGISTRY()

namespace Named
{
using namespace ServerHooks;
CNamedPoint CTankClaw_DoSwing( "CTankClaw::DoSwing", Type::Entity, Type::Void );
CNamedPoint CTankClaw_GroundPound( "CTankClaw::GroundPound", Type::Entity, Type::Void );
CNamedPoint CTankClaw_OnPlayerHit( "CTankClaw::OnPlayerHit", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CTankRock_Detonate( "CTankRock::Detonate", Type::Entity, Type::Void );
CNamedPoint CTankRock_OnRelease( "CTankRock::OnRelease", Type::Entity, Type::Void,
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference } );
CNamedPoint CTankRock_BounceTouch( "CTankRock::BounceTouch", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CDeathFallCamera_Enable( "CDeathFallCamera::Enable", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CTerrorPlayer_Cough( "CTerrorPlayer::Cough", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CTerrorPlayer_OnIncapacitatedAsSurvivor( "CTerrorPlayer::OnIncapacitatedAsSurvivor",
	Type::Entity, Type::Void,
	CParameter{ Type::Object, Pass::ConstReference } );
CNamedPoint CTerrorPlayer_OnKnockedDown( "CTerrorPlayer::OnKnockedDown", Type::Entity, Type::Void,
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CTerrorPlayer_OnSlammedSurvivor( "CTerrorPlayer::OnSlammedSurvivor", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Bool, Pass::Value },
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CTerrorPlayer_QueuePummelVictim( "CTerrorPlayer::QueuePummelVictim", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Float, Pass::Value } );
CNamedPoint ThrowImpactedSurvivor( "ThrowImpactedSurvivor", Type::Void, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Float, Pass::Value },
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CTerrorPlayer_CancelStagger( "CTerrorPlayer::CancelStagger", Type::Entity, Type::Void );
CNamedPoint CTerrorPlayer_IsMotionControlledXY( "CTerrorPlayer::IsMotionControlledXY", Type::Entity, Type::Bool,
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CTerrorPlayer_Fling( "CTerrorPlayer::Fling", Type::Entity, Type::Void,
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Float, Pass::Value } );
CNamedPoint CTerrorPlayer_IsDominatedBySpecialInfected( "CTerrorPlayer::IsDominatedBySpecialInfected",
	Type::Entity, Type::Bool );
CNamedPoint CTerrorPlayer_OnFalling( "CTerrorPlayer::OnFalling", Type::Entity, Type::Void );
CNamedPoint Witch_SetHarasser( "Witch::SetHarasser", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint Tank_EnterStasis( "Tank::EnterStasis", Type::Entity, Type::Void );
CNamedPoint Tank_LeaveStasis( "Tank::LeaveStasis", Type::Entity, Type::Void );
CNamedPoint ZombieManager_GetRandomPZSpawnPosition( "ZombieManager::GetRandomPZSpawnPosition",
	Type::Address, Type::Bool,
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Triple, Pass::Pointer } );
CNamedPoint ZombieManager_SpawnSpecial( "ZombieManager::SpawnSpecial", Type::Address, Type::Entity,
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference } );
CNamedPoint ZombieManager_SpawnSpecial_Clone( "ZombieManager::SpawnSpecial_Clone", Type::Address, Type::Entity,
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Address, Pass::Pointer },
	CParameter{ Type::Triple, Pass::ConstReference } );
CNamedPoint ZombieManager_SpawnTank( "ZombieManager::SpawnTank", Type::Address, Type::Entity,
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference } );
CNamedPoint ZombieManager_SpawnWitch( "ZombieManager::SpawnWitch", Type::Address, Type::Entity,
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference } );
CNamedPoint ZombieManager_SpawnWitchBride( "ZombieManager::SpawnWitchBride", Type::Address, Type::Entity,
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference } );
CNamedPoint CDirector_OnMobRushStart( "CDirector::OnMobRushStart", Type::Address, Type::Void );
CNamedPoint ZombieManager_SpawnITMob( "ZombieManager::SpawnITMob", Type::Address, Type::Void,
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint ZombieManager_SpawnMob( "ZombieManager::SpawnMob", Type::Address, Type::Void,
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CTerrorPlayer_OnEnterGhostState( "CTerrorPlayer::OnEnterGhostState", Type::Entity, Type::Void );
CNamedPoint CTerrorPlayer_TakeOverBot( "CTerrorPlayer::TakeOverBot", Type::Entity, Type::Bool,
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CDirector_OnFinishIntro( "CDirector::OnFinishIntro", Type::Address, Type::Void );
CNamedPoint CDirector_IsTeamFull( "CDirector::IsTeamFull", Type::Address, Type::Bool,
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CTerrorGameRules_ClearTeamScores( "CTerrorGameRules::ClearTeamScores", Type::Address, Type::Void,
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CTerrorGameRules_SetCampaignScores( "CTerrorGameRules::SetCampaignScores", Type::Address, Type::Void,
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CDirector_OnFirstSurvivorLeftSafeArea( "CDirector::OnFirstSurvivorLeftSafeArea", Type::Address, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CDirector_OnForceSurvivorPositions( "CDirector::OnForceSurvivorPositions", Type::Address, Type::Void,
	CParameter{ Type::Address, Pass::ConstReference } );
CNamedPoint CDirector_OnReleaseSurvivorPositions( "CDirector::OnReleaseSurvivorPositions", Type::Address, Type::Void,
	CParameter{ Type::Address, Pass::ConstReference } );
CNamedPoint SpeakResponseConceptFromEntityIO( "SpeakResponseConceptFromEntityIO", Type::Void, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Address, Pass::Pointer },
	CParameter{ Type::Object, Pass::Value } );
CNamedPoint CTerrorPlayer_GetCrouchTopSpeed( "CTerrorPlayer::GetCrouchTopSpeed", Type::Entity, Type::Float );
CNamedPoint CTerrorPlayer_GetRunTopSpeed( "CTerrorPlayer::GetRunTopSpeed", Type::Entity, Type::Float );
CNamedPoint CTerrorPlayer_GetWalkTopSpeed( "CTerrorPlayer::GetWalkTopSpeed", Type::Entity, Type::Float );
CNamedPoint CDirector_GetScriptValueInt( "CDirector::GetScriptValueInt", Type::Address, Type::Int,
	CParameter{ Type::String, Pass::Pointer },
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CDirector_GetScriptValueFloat( "CDirector::GetScriptValueFloat", Type::Address, Type::Float,
	CParameter{ Type::String, Pass::Pointer },
	CParameter{ Type::Float, Pass::Value } );
CNamedPoint CDirector_GetScriptValueVector( "CDirector::GetScriptValueVector", Type::Address, Type::Triple,
	CParameter{ Type::String, Pass::Pointer },
	CParameter{ Type::Triple, Pass::Value } );
CNamedPoint CDirector_GetScriptValueString( "CDirector::GetScriptValueString", Type::Address, Type::String,
	CParameter{ Type::String, Pass::Pointer },
	CParameter{ Type::String, Pass::Pointer },
	CParameter{ Type::String, Pass::Pointer },
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CTerrorGameRules_HasConfigurableDifficultySetting( "CTerrorGameRules::HasConfigurableDifficultySetting", Type::Void, Type::Bool );
CNamedPoint CTerrorGameRules_GetSurvivorSet( "CTerrorGameRules::GetSurvivorSet", Type::Void, Type::Int );
CNamedPoint CTerrorGameRules_FastGetSurvivorSet( "CTerrorGameRules::FastGetSurvivorSet", Type::Void, Type::Int );
CNamedPoint CDirectorVersusMode_GetMissionVersusBossSpawning( "CDirectorVersusMode::GetMissionVersusBossSpawning", Type::Address, Type::Bool,
	CParameter{ Type::Float, Pass::Reference },
	CParameter{ Type::Float, Pass::Reference },
	CParameter{ Type::Float, Pass::Reference },
	CParameter{ Type::Float, Pass::Reference } );
CNamedPoint ZombieManager_ReplaceTank( "ZombieManager::ReplaceTank", Type::Address, Type::Bool,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CDirector_TryOfferingTankBot( "CDirector::TryOfferingTankBot", Type::Address, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CDirector_AddSurvivorBot( "CDirector::AddSurvivorBot", Type::Address, Type::Void,
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CThrow_ActivateAbililty( "CThrow::ActivateAbililty", Type::Entity, Type::Void );
CNamedPoint CBaseAnimating_SelectWeightedSequence( "CBaseAnimating::SelectWeightedSequence", Type::Entity, Type::Int,
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CTerrorPlayer_DoAnimationEvent( "CTerrorPlayer::DoAnimationEvent", Type::Entity, Type::Void,
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CTerrorMeleeWeapon_GetDamageForVictim( "CTerrorMeleeWeapon::GetDamageForVictim", Type::Entity, Type::Float,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CTerrorMeleeWeapon_StartMeleeSwing( "CTerrorMeleeWeapon::StartMeleeSwing", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CDirectorScriptedEventManager_SendInRescueVehicle( "CDirectorScriptedEventManager::SendInRescueVehicle", Type::Address, Type::Void );
CNamedPoint CDirectorScriptedEventManager_ChangeFinaleStage( "CDirectorScriptedEventManager::ChangeFinaleStage", Type::Address, Type::Void,
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::String, Pass::Pointer } );
CNamedPoint CDirectorVersusMode_EndVersusModeRound( "CDirectorVersusMode::EndVersusModeRound",
	Type::Address, Type::Void,
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CTerrorPlayer_OnLedgeGrabbed( "CTerrorPlayer::OnLedgeGrabbed", Type::Entity, Type::Void,
	CParameter{ Type::Triple, Pass::ConstReference } );
CNamedPoint CTerrorPlayer_OnRevived( "CTerrorPlayer::OnRevived", Type::Entity, Type::Void );
CNamedPoint CDirector_CreateRescuableSurvivors( "CDirector::CreateRescuableSurvivors", Type::Address, Type::Void );
CNamedPoint CTerrorPlayer_OnStaggered( "CTerrorPlayer::OnStaggered", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Triple, Pass::Pointer } );
CNamedPoint CTerrorWeapon_OnSwingStart( "CTerrorWeapon::OnSwingStart", Type::Entity, Type::Void );
CNamedPoint CTerrorPlayer_OnShovedBySurvivor( "CTerrorPlayer::OnShovedBySurvivor", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Triple, Pass::ConstReference } );
CNamedPoint CTerrorWeapon_OnHit( "CTerrorWeapon::OnHit", Type::Entity, Type::Bool,
	CParameter{ Type::Object, Pass::Reference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CTerrorPlayer_OnShovedByPounceLanding( "CTerrorPlayer::OnShovedByPounceLanding", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CTerrorPlayer_DropWeapons( "CTerrorPlayer::DropWeapons", Type::Entity, Type::Void,
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CInferno_Spread( "CInferno::Spread", Type::Entity, Type::Void,
	CParameter{ Type::Triple, Pass::ConstReference } );
CNamedPoint CMolotovProjectile_Create( "CMolotovProjectile::Create", Type::Void, Type::Entity,
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CPipeBombProjectile_Create( "CPipeBombProjectile::Create", Type::Void, Type::Entity,
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Float, Pass::Value } );
CNamedPoint CVomitJarProjectile_Create( "CVomitJarProjectile::Create", Type::Void, Type::Entity,
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CGrenadeLauncher_Projectile_Create( "CGrenadeLauncher_Projectile::Create", Type::Void, Type::Entity,
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CPipeBombProjectile_Detonate( "CPipeBombProjectile::Detonate", Type::Entity, Type::Void );
CNamedPoint CMolotovProjectile_Detonate( "CMolotovProjectile::Detonate", Type::Entity, Type::Void );
CNamedPoint CVomitJarProjectile_Detonate( "CVomitJarProjectile::Detonate", Type::Entity, Type::Void );
CNamedPoint CGrenadeLauncher_Projectile_Explode( "CGrenadeLauncher_Projectile::Explode", Type::Entity, Type::Void,
	CParameter{ Type::Address, Pass::Pointer },
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CTerrorPlayer_Extinguish( "CTerrorPlayer::Extinguish", Type::Entity, Type::Void );
CNamedPoint CTerrorPlayer_OnPouncedOnSurvivor( "CTerrorPlayer::OnPouncedOnSurvivor", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CTerrorPlayer_GrabVictimWithTongue( "CTerrorPlayer::GrabVictimWithTongue", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CTerrorPlayer_OnLeptOnSurvivor( "CTerrorPlayer::OnLeptOnSurvivor", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CTerrorPlayer_OnStartCarryingVictim( "CTerrorPlayer::OnStartCarryingVictim", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CCharge_ImpactStagger( "CCharge::ImpactStagger", Type::Entity, Type::Void );
CNamedPoint CTerrorPlayer_OnVomitedUpon( "CTerrorPlayer::OnVomitedUpon", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CTerrorPlayer_OnHitByVomitJar( "CTerrorPlayer::OnHitByVomitJar", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint Infected_OnHitByVomitJar( "Infected::OnHitByVomitJar", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CTongue_ActivateAbility( "CTongue::ActivateAbility", Type::Entity, Type::Void );
CNamedPoint CVomit_ActivateAbility( "CVomit::ActivateAbility", Type::Entity, Type::Void );
CNamedPoint CLunge_ActivateAbility( "CLunge::ActivateAbility", Type::Entity, Type::Void );
CNamedPoint CLeap_ActivateAbility( "CLeap::ActivateAbility", Type::Entity, Type::Void );
CNamedPoint CSpitAbility_ActivateAbility( "CSpitAbility::ActivateAbility", Type::Entity, Type::Void );
CNamedPoint CCharge_ActivateAbility( "CCharge::ActivateAbility", Type::Entity, Type::Void );
CNamedPoint CTerrorPlayer_SetClass( "CTerrorPlayer::SetClass", Type::Entity, Type::Void,
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CTerrorPlayer_MaterializeFromGhost( "CTerrorPlayer::MaterializeFromGhost", Type::Entity, Type::Void );
CNamedPoint SurvivorBot_UseHealingItems( "SurvivorBot::UseHealingItems", Type::Entity, Type::Object,
	CParameter{ Type::Address, Pass::Pointer } );
CNamedPoint SurvivorBot_FindScavengeItem( "SurvivorBot::FindScavengeItem", Type::Entity, Type::Entity,
	CParameter{ Type::Float, Pass::Value } );
CNamedPoint BossZombiePlayerBot_ChooseVictim( "BossZombiePlayerBot::ChooseVictim", Type::Entity, Type::Entity,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CInsectSwarm_CanHarm( "CInsectSwarm::CanHarm", Type::Entity, Type::Bool,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CBreakableProp_Break( "CBreakableProp::Break", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Object, Pass::ConstReference } );
CNamedPoint CPhysicsProp_OnTakeDamage( "CPhysicsProp::OnTakeDamage", Type::Entity, Type::Int,
	CParameter{ Type::Object, Pass::ConstReference } );
CNamedPoint CGasCan_Event_Killed( "CGasCan::Event_Killed", Type::Entity, Type::Void,
	CParameter{ Type::Object, Pass::ConstReference } );
CNamedPoint CGasCan_ShouldStartAction( "CGasCan::ShouldStartAction", Type::Entity, Type::Bool,
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CGasCan_OnActionComplete( "CGasCan::OnActionComplete", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CBaseBackpackItem_StartAction( "CBaseBackpackItem::StartAction", Type::Entity, Type::Bool,
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CTerrorPlayer_StartUseAction( "CTerrorPlayer::StartUseAction", Type::Entity, Type::Void,
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Float, Pass::Value },
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint OnVocalize( "OnVocalize", Type::Entity, Type::Void,
	CParameter{ Type::String, Pass::Pointer },
	CParameter{ Type::Float, Pass::Value },
	CParameter{ Type::Float, Pass::Value } );
CNamedPoint CServerGameDLL_ServerHibernationUpdate( "CServerGameDLL::ServerHibernationUpdate",
	Type::Address, Type::Void,
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint InfoChangelevel_SaveEntities( "InfoChangelevel::SaveEntities", Type::Entity, Type::Void );
CNamedPoint CTerrorPlayer_TransitionRestore( "CTerrorPlayer::TransitionRestore", Type::Entity, Type::Address );
CNamedPoint RestoreTransitionedSurvivorBots( "RestoreTransitionedSurvivorBots", Type::Void, Type::Void );
CNamedPoint InfectedShoved_OnShoved( "InfectedShoved::OnShoved", Type::Address, Type::Object,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CBasePlayer_WaterMove( "CBasePlayer::WaterMove", Type::Entity, Type::Void );
CNamedPoint CBaseEntity_AcceptInput( "CBaseEntity::AcceptInput", Type::Entity, Type::Bool,
	CParameter{ Type::String, Pass::Pointer },
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Object, Pass::Value },
	CParameter{ Type::Int, Pass::Value } );
CNamedPoint CBaseEntity_GetMaxHealth( "CBaseEntity::GetMaxHealth", Type::Entity, Type::Int );
CNamedPoint CTerrorPlayer_WantsLagCompensationOnEntity(
	"CTerrorPlayer::WantsLagCompensationOnEntity", Type::Entity, Type::Bool,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Object, Pass::Pointer },
	CParameter{ Type::Object, Pass::Pointer } );
CNamedPoint CTerrorPlayer_OnShovedByLunge( "CTerrorPlayer::OnShovedByLunge", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Bool, Pass::Value } );
CNamedPoint CTerrorPlayer_CreateNoise( "CTerrorPlayer::CreateNoise", Type::Entity, Type::Void,
	CParameter{ Type::Float, Pass::Value } );
CNamedPoint CBaseEntity_TestHitboxes( "CBaseEntity::TestHitboxes", Type::Entity, Type::Bool,
	CParameter{ Type::Object, Pass::ConstReference },
	CParameter{ Type::Int, Pass::Value },
	CParameter{ Type::Object, Pass::Reference } );
CNamedPoint CBaseCombatCharacter_Weapon_ShootPosition(
	"CBaseCombatCharacter::Weapon_ShootPosition", Type::Entity, Type::Triple );
CNamedPoint CTerrorPlayer_OnVoiceTransmit( "CTerrorPlayer::OnVoiceTransmit", Type::Entity, Type::Void );
CNamedPoint CTongue_UpdateBend( "CTongue::UpdateBend", Type::Entity, Type::Bool );
CNamedPoint CDirector_SwapTeams( "CDirector::SwapTeams", Type::Address, Type::Void );
CNamedPoint CDirectorItemManager_AreCSWeaponsAllowed(
	"CDirectorItemManager::AreCSWeaponsAllowed", Type::Address, Type::Bool );
CNamedPoint CDirectorScriptedEventManager_UpdateScriptedTankStage(
	"CDirectorScriptedEventManager::UpdateScriptedTankStage", Type::Address, Type::Bool,
	CParameter{ Type::Object, Pass::Reference } );
CNamedPoint CWeaponSpawn_GiveItem( "CWeaponSpawn::GiveItem", Type::Entity, Type::Entity,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::String, Pass::Pointer } );
CNamedPoint CBaseProp_CalculateBlockLOS( "CBaseProp::CalculateBlockLOS", Type::Entity, Type::Void );
CNamedPoint CBasePlayer_ShouldAutoaim( "CBasePlayer::ShouldAutoaim", Type::Entity, Type::Bool );
CNamedPoint CCharge_HandleCustomCollision( "CCharge::HandleCustomCollision", Type::Entity, Type::Bool,
	CParameter{ Type::Entity, Pass::Pointer },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Triple, Pass::ConstReference },
	CParameter{ Type::Object, Pass::Pointer },
	CParameter{ Type::Object, Pass::Pointer } );
CNamedPoint CBaseAbility_OnTouch( "CBaseAbility::OnTouch", Type::Entity, Type::Void,
	CParameter{ Type::Entity, Pass::Pointer } );
CNamedPoint CBaseEntity_PhysicsSolidMaskForEntity( "CBaseEntity::PhysicsSolidMaskForEntity", Type::Entity, Type::Int );
CNamedPoint CBaseShotgun_GetReloadDurationModifier(
	"CBaseShotgun::GetReloadDurationModifier", Type::Entity, Type::Float );
CNamedPoint CTerrorGun_GetRateOfFire( "CTerrorGun::GetRateOfFire", Type::Entity, Type::Float );
CNamedPoint CTerrorGun_IsFullyAutomatic( "CTerrorGun::IsFullyAutomatic", Type::Entity, Type::Bool );
CNamedPoint CGameMovement_SetGroundEntity( "CGameMovement::SetGroundEntity", Type::Address, Type::Void,
	CParameter{ Type::Object, Pass::Pointer },
	CParameter{ Type::Object, Pass::Pointer } );
}
static auto &s_GamePoints = g_ServerGamePoints;
static ServerHooks::CEnginePoints *s_pEnginePoints;
static ServerHooks::IServerBridge *s_pBridge;
static CSysModule *s_pBridgeModule;

static void UnloadServerBridge()
{
	if ( !s_pBridgeModule )
		return;
	if ( s_pBridge )
		s_pBridge->Unload();
	s_GamePoints = {};
	if ( s_pEnginePoints )
		*s_pEnginePoints = {};
	s_pEnginePoints = nullptr;
	s_pBridge = nullptr;
	Sys_UnloadModule( s_pBridgeModule );
	s_pBridgeModule = nullptr;
}

static void LoadServerBridge( CreateInterfaceFn engineFactory )
{
	// Native code must come from the writable game directory, never a mounted addon.
	char root[MAX_PATH], path[MAX_PATH];
	engine->GetGameDir( root, sizeof( root ) );
	V_AppendSlash( root, sizeof( root ) );
	V_strcat_safe( root, "addons/sourcemod" );
	V_ComposeFileName( root, "bin/x64/sourcemod.left4slop2.dll", path, sizeof( path ) );
	if ( !filesystem->FileExists( path ) )
		return;

	InstallEntityAPI( s_GamePoints.m_API );
	s_pBridgeModule = Sys_LoadModule( path );
	CreateInterfaceFn factory = Sys_GetFactory( s_pBridgeModule );
	if ( factory )
	{
		s_pEnginePoints = static_cast<ServerHooks::CEnginePoints *>( engineFactory( SERVER_ENGINE_POINTS_VERSION, nullptr ) );
		s_pBridge = static_cast<ServerHooks::IServerBridge *>( factory( SERVER_BRIDGE_VERSION, nullptr ) );
		if ( s_pBridge && s_pEnginePoints &&
			s_pBridge->Load( engineFactory, Sys_GetFactoryThis(), gpGlobals, root, s_GamePoints, *s_pEnginePoints ) )
			return;
	}
	Warning( "Failed to load %s (%s)\n", path, SERVER_BRIDGE_VERSION );
	UnloadServerBridge();
}

bool CServerGameDLL::DLLInit( CreateInterfaceFn appSystemFactory, 
		CreateInterfaceFn physicsFactory, CreateInterfaceFn fileSystemFactory, 
		CGlobalVars *pGlobals)
{

	COM_TimestampedLog( "ConnectTier1/2/3Libraries - Start" );

	ConnectTier1Libraries( &appSystemFactory, 1 );
	ConnectTier2Libraries( &appSystemFactory, 1 );
	ConnectTier3Libraries( &appSystemFactory, 1 );

	COM_TimestampedLog( "ConnectTier1/2/3Libraries - Finish" );

	// Connected in ConnectTier1Libraries
	if ( cvar == NULL )
		return false;

	// Steam (client and game server) is brought up by the engine; the game DLL only uses the accessors.

	COM_TimestampedLog( "Factories - Start" );

	// init each (seperated for ease of debugging)
	if ( (engine = (IVEngineServer*)appSystemFactory(INTERFACEVERSION_VENGINESERVER, NULL)) == NULL )
		return false;
	if ( (g_pVoiceServer = (IVoiceServer*)appSystemFactory(INTERFACEVERSION_VOICESERVER, NULL)) == NULL )
		return false;
	if ( (networkstringtable = (INetworkStringTableContainer *)appSystemFactory(INTERFACENAME_NETWORKSTRINGTABLESERVER,NULL)) == NULL )
		return false;
	if ( (staticpropmgr = (IStaticPropMgrServer *)appSystemFactory(INTERFACEVERSION_STATICPROPMGR_SERVER,NULL)) == NULL )
		return false;
	if ( (random = (IUniformRandomStream *)appSystemFactory(VENGINE_SERVER_RANDOM_INTERFACE_VERSION, NULL)) == NULL )
		return false;
	if ( (enginesound = (IEngineSound *)appSystemFactory(IENGINESOUND_SERVER_INTERFACE_VERSION, NULL)) == NULL )
		return false;
	if ( (partition = (ISpatialPartition *)appSystemFactory(INTERFACEVERSION_SPATIALPARTITION, NULL)) == NULL )
		return false;
	if ( (modelinfo = (IVModelInfo *)appSystemFactory(VMODELINFO_SERVER_INTERFACE_VERSION, NULL)) == NULL )
		return false;
	if ( (enginetrace = (IEngineTrace *)appSystemFactory(INTERFACEVERSION_ENGINETRACE_SERVER,NULL)) == NULL )
		return false;
	if ( (filesystem = (IFileSystem *)fileSystemFactory(FILESYSTEM_INTERFACE_VERSION,NULL)) == NULL )
		return false;
	if ( (gameeventmanager = (IGameEventManager2 *)appSystemFactory(INTERFACEVERSION_GAMEEVENTSMANAGER2,NULL)) == NULL )
		return false;
	if ( (datacache = (IDataCache*)appSystemFactory(DATACACHE_INTERFACE_VERSION, NULL )) == NULL )
		return false;
	if ( (soundemitterbase = (ISoundEmitterSystemBase *)appSystemFactory(SOUNDEMITTERSYSTEM_INTERFACE_VERSION, NULL)) == NULL )
		return false;
	if ( (gamestatsuploader = (IUploadGameStats *)appSystemFactory( INTERFACEVERSION_UPLOADGAMESTATS, NULL )) == NULL )
		return false;
	if ( !mdlcache )
		return false;
	if ( (serverpluginhelpers = (IServerPluginHelpers *)appSystemFactory(INTERFACEVERSION_ISERVERPLUGINHELPERS, NULL)) == NULL )
		return false;
	if ( (scenefilecache = (ISceneFileCache *)appSystemFactory( SCENE_FILE_CACHE_INTERFACE_VERSION, NULL )) == NULL )
		return false;
	if ( (blackboxrecorder = (IBlackBox *)appSystemFactory(BLACKBOX_INTERFACE_VERSION, NULL)) == NULL )
		return false;
	if ( (xboxsystem = (IXboxSystem *)appSystemFactory( XBOXSYSTEM_INTERFACE_VERSION, NULL )) == NULL )
		return false;
	if ( (pINetSupport = (INetSupport *)appSystemFactory( INETSUPPORT_VERSION_STRING, NULL )) == NULL )
		return false;

#if !defined( NO_STEAM )
	if ( ( workshop = (IWorkshop*)appSystemFactory( WORKSHOP_INTERFACE_VERSION, NULL )) == NULL )
		return false;
#endif // !NO_STEAM

	if ( !CommandLine()->CheckParm( "-noscripting") )
	{
		scriptmanager = (IScriptManager *)appSystemFactory( VSCRIPT_INTERFACE_VERSION, NULL );
	}


#ifdef SERVER_USES_VGUI
	// If not running dedicated, grab the engine vgui interface
	if ( !engine->IsDedicatedServer() )
	{
		if ( ( enginevgui = ( IEngineVGui * )appSystemFactory(VENGINE_VGUI_VERSION, NULL)) == NULL )
			return false;

		// This interface is optional, and is only valid when running with -tools
		serverenginetools = ( IServerEngineTools * )appSystemFactory( VSERVERENGINETOOLS_INTERFACE_VERSION, NULL );

		gameuifuncs = (IGameUIFuncs * )appSystemFactory( VENGINE_GAMEUIFUNCS_VERSION, NULL );
	}
#endif // SERVER_USES_VGUI

#ifdef INFESTED_DLL
	if ( (missionchooser = (IASW_Mission_Chooser *)appSystemFactory(ASW_MISSION_CHOOSER_VERSION, NULL)) == NULL )
		return false;
#endif

#ifdef TERROR
	if ( ( g_pMatchExtL4D = ( IMatchExtL4D * ) appSystemFactory( IMATCHEXT_L4D_INTERFACE, NULL ) ) == NULL )
		return false;
	if ( !g_pMatchFramework )
		return false;
	if ( IMatchExtensions *pIMatchExtensions = g_pMatchFramework->GetMatchExtensions() )
		pIMatchExtensions->RegisterExtensionInterface(
			INTERFACEVERSION_SERVERGAMEDLL, static_cast< IServerGameDLL * >( this ) );
#endif

	COM_TimestampedLog( "Factories - Finish" );

	COM_TimestampedLog( "soundemitterbase->Connect" );

	// Yes, both the client and game .dlls will try to Connect, the soundemittersystem.dll will handle this gracefully
	if ( !soundemitterbase->Connect( appSystemFactory ) )
		return false;

	if ( CommandLine()->FindParm( "-headtracking" ) )
		g_bHeadTrackingEnabled = true;

	if ( CommandLine()->FindParm( "-pressdemo" ) )
		g_bPressDemoMode = true;

	// cache the globals
	gpGlobals = pGlobals;

	g_pSharedChangeInfo = engine->GetSharedEdictChangeInfo();
	
	COM_TimestampedLog( "MathLib_Init" );

	MathLib_Init( 2.2f, 2.2f, 0.0f, 2.0f );

	// save these in case other system inits need them
	factorylist_t factories;
	factories.engineFactory = appSystemFactory;
	factories.fileSystemFactory = fileSystemFactory;
	factories.physicsFactory = physicsFactory;
	FactoryList_Store( factories );

	COM_TimestampedLog( "gameeventmanager->LoadEventsFromFile" );
	// load used game events  
	gameeventmanager->LoadEventsFromFile("resource/gameevents.res");

	COM_TimestampedLog( "InitializeCvars" );
	// init the cvar list first in case inits want to reference them
	InitializeCvars();
	
	COM_TimestampedLog( "g_pParticleSystemMgr->Init" );
	// Initialize the particle system
	bool bPrecacheParticles = IsPC() && !engine->IsCreatingXboxReslist();
	if ( !g_pParticleSystemMgr->Init( g_pParticleSystemQuery, bPrecacheParticles ) )
	{
		return false;
	}

	sv_cheats = g_pCVar->FindVar( "sv_cheats" );
	if ( !sv_cheats )
		return false;

	g_pcv_commentary = g_pCVar->FindVar( "commentary" );
	g_pcv_ThreadMode = g_pCVar->FindVar( "host_thread_mode" );

	sv_maxreplay = g_pCVar->FindVar( "sv_maxreplay" );

	COM_TimestampedLog( "g_pGameSaveRestoreBlockSet" );

	g_pGameSaveRestoreBlockSet->AddBlockHandler( GetEntitySaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->AddBlockHandler( GetPhysSaveRestoreBlockHandler() );
#ifndef  TERROR
	g_pGameSaveRestoreBlockSet->AddBlockHandler( GetAISaveRestoreBlockHandler() );
#endif
	g_pGameSaveRestoreBlockSet->AddBlockHandler( GetTemplateSaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->AddBlockHandler( GetDefaultResponseSystemSaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->AddBlockHandler( GetCommentarySaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->AddBlockHandler( GetEventQueueSaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->AddBlockHandler( GetAchievementSaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->AddBlockHandler( GetVScriptSaveRestoreBlockHandler() );

	bool bInitSuccess = false;
	if ( sv_threaded_init.GetBool() )
	{
		CFunctorJob *pGameJob = new CFunctorJob( CreateFunctor( ParseParticleEffects, false ), "ParseParticleEffects" );
		g_pThreadPool->AddJob( pGameJob );
		bInitSuccess = InitGameSystems( appSystemFactory );

		// FIXME: This method is a bit of a hack.  Revisit post L4D-360.
		// Try to update the screen every .06 seconds while waiting.
		float flLastUpdateTime = -1.0f;

		while( !pGameJob->IsFinished() )
		{
			float flTime = Plat_FloatTime();

			if ( flTime - flLastUpdateTime > .06f )
			{
				flLastUpdateTime = flTime;
				engine->RefreshScreenIfNecessary();
			}

			ThreadSleep( 0 );
		}
		pGameJob->Release();
	}
	else
	{
		COM_TimestampedLog( "ParseParticleEffects" );
		ParseParticleEffects( false );
		COM_TimestampedLog( "InitGameSystems - Start" );
		bInitSuccess = InitGameSystems( appSystemFactory );
		COM_TimestampedLog( "InitGameSystems - Finish" );
	}
	// try to get debug overlay, may be NULL if on HLDS
	debugoverlay = (IVDebugOverlay *)appSystemFactory( VDEBUG_OVERLAY_INTERFACE_VERSION, NULL );

	if ( bInitSuccess )
		LoadServerBridge( appSystemFactory );
	return bInitSuccess;
}

void CServerGameDLL::PostInit()
{
	IGameSystem::PostInitAllSystems();

#ifdef SERVER_USES_VGUI
	if ( !engine->IsDedicatedServer() && enginevgui )
	{
		if ( VGui_PostInit() )
		{
			// all good
		}
	}
#endif // SERVER_USES_VGUI
}

void CServerGameDLL::PostToolsInit()
{
	if ( serverenginetools )
	{
		serverfoundry = ( IServerFoundry * )serverenginetools->QueryInterface( VSERVERFOUNDRY_INTERFACE_VERSION );
	}
}

void CServerGameDLL::DLLShutdown( void )
{
	UnloadServerBridge();

	// Due to dependencies, these are not autogamesystems
	ModelSoundsCacheShutdown();

	g_pGameSaveRestoreBlockSet->RemoveBlockHandler( GetVScriptSaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->RemoveBlockHandler( GetAchievementSaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->RemoveBlockHandler( GetCommentarySaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->RemoveBlockHandler( GetEventQueueSaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->RemoveBlockHandler( GetDefaultResponseSystemSaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->RemoveBlockHandler( GetTemplateSaveRestoreBlockHandler() );
#ifndef TERROR
	g_pGameSaveRestoreBlockSet->RemoveBlockHandler( GetAISaveRestoreBlockHandler() );
#endif
	g_pGameSaveRestoreBlockSet->RemoveBlockHandler( GetPhysSaveRestoreBlockHandler() );
	g_pGameSaveRestoreBlockSet->RemoveBlockHandler( GetEntitySaveRestoreBlockHandler() );

	char *pFilename = g_TextStatsMgr.GetStatsFilename();
	if ( !pFilename || !pFilename[0] )
	{
		g_TextStatsMgr.SetStatsFilename( "stats.txt" );
	}
	g_TextStatsMgr.WriteFile( filesystem );

	IGameSystem::ShutdownAllSystems();

#ifdef SERVER_USES_VGUI
	if ( enginevgui )
	{
		VGui_Shutdown();
	}
#endif // SERVER_USES_VGUI

#ifdef CSTRIKE_DLL // BOTPORT: TODO: move these ifdefs out
	RemoveBotControl();
#endif

	// TERROR
	if (TheDirector)
	{
		delete TheDirector;
		TheDirector = NULL;
	}
	if (TheAwardPool)
	{
		delete TheAwardPool;
		TheAwardPool = NULL;
	}
	if (ThePlayerReporter)
	{
		delete ThePlayerReporter;
		ThePlayerReporter = NULL;
	}
	
	// destroy the Navigation Mesh interface
	if (TheNavMesh)
	{
		delete TheNavMesh;
		TheNavMesh = NULL;
	}

	ServerDemoSystem_Shutdown();

#ifndef NO_STEAM	
	// SteamAPI_Shutdown(); << Steam shutdown is controlled by engine
#endif
	
	DisconnectTier3Libraries();
	DisconnectTier2Libraries();
	ConVar_Unregister();
	DisconnectTier1Libraries();
}


//-----------------------------------------------------------------------------
// Purpose: See shareddefs.h for redefining this.  Don't even think about it, though, for HL2.  Or you will pay.  ywb 9/22/03
// Output : float
//-----------------------------------------------------------------------------
float CServerGameDLL::GetTickInterval( void ) const
{
	float tickinterval = DEFAULT_TICK_INTERVAL;

#if defined( CSTRIKE_DLL )
	// in CS reduce tickrate/sec by default
	tickinterval *= 2;
#endif

// Ignoring this for now, server ops are abusing it
#if !defined( TF_DLL ) && !defined( TERROR )
	// override if tick rate specified in command line
	if ( CommandLine()->CheckParm( "-tickrate" ) )
	{
		float tickrate = CommandLine()->ParmValue( "-tickrate", 0 );
		if ( tickrate > 10 )
			tickinterval = 1.0f / tickrate;
	}
#endif

	return tickinterval;
}

// This is called when a new game is started. (restart, map)
bool CServerGameDLL::GameInit( void )
{
	ResetGlobalState();
	engine->ServerCommand( "exec game.cfg\n" );
	engine->ServerExecute( );
	CBaseEntity::sm_bAccurateTriggerBboxChecks = true;

	IGameEvent *event = gameeventmanager->CreateEvent( "game_init" );
	if ( event )
	{
		gameeventmanager->FireEvent( event );
	}

	return true;
}

// This is called when a game ends (server disconnect, death, restart, load)
// NOT on level transitions within a game
void CServerGameDLL::GameShutdown( void )
{
#ifdef TERROR
	TheDirector->OnServerShutdown();
#endif

#if defined( CSTRIKE_DLL ) && !defined( TERROR )// BOTPORT: TODO: move these ifdefs out
	TheBots->ServerDeactivate();
#endif

	ResetGlobalState();

	// Engine is about to destroy its steam 3 interfaces, so we need to shut them down too
#ifndef NO_STEAM
	Steam3Server().Shutdown();
#endif
}

static bool g_OneWayTransition = false;
void Game_SetOneWayTransition( void )
{
	g_OneWayTransition = true;
}

static CUtlVector<EHANDLE> g_RestoredEntities;
// just for debugging, assert that this is the only time this function is called
static bool g_InRestore = false;

void AddRestoredEntity( CBaseEntity *pEntity )
{
	Assert(g_InRestore);
	if ( !pEntity )
		return;

	g_RestoredEntities.AddToTail( EHANDLE(pEntity) );
}

void EndRestoreEntities()
{
	if ( !g_InRestore )
		return;
		
	// The entire hierarchy is restored, so we can call GetAbsOrigin again.
	//CBaseEntity::SetAbsQueriesValid( true );

	// Call all entities' OnRestore handlers
	for ( int i = g_RestoredEntities.Count()-1; i >=0; --i )
	{
		CBaseEntity *pEntity = g_RestoredEntities[i].Get();
		if ( pEntity && !pEntity->IsDormant() )
		{
			MDLCACHE_CRITICAL_SECTION();
			pEntity->OnRestore();
		}
	}

	g_RestoredEntities.Purge();

	IGameSystem::OnRestoreAllSystems();

	g_InRestore = false;
	gEntList.CleanupDeleteList();

	// HACKHACK: UNDONE: We need to redesign the main loop with respect to save/load/server activate
	g_ServerGameDLL.ServerActivate( NULL, 0, 0 );
	CBaseEntity::SetAllowPrecache( false );
}

void BeginRestoreEntities()
{
	if ( g_InRestore )
	{
		DevMsg( "BeginRestoreEntities without previous EndRestoreEntities.\n" );
		gEntList.CleanupDeleteList();
	}
	g_RestoredEntities.Purge();
	g_InRestore = true;

	CBaseEntity::SetAllowPrecache( true );

	// No calls to GetAbsOrigin until the entire hierarchy is restored!
	//CBaseEntity::SetAbsQueriesValid( false );
}

//-----------------------------------------------------------------------------
// Purpose: This prevents sv.tickcount/gpGlobals->tickcount from advancing during restore which
//  would cause a lot of the NPCs to fast forward their think times to the same
//  tick due to some ticks being elapsed during restore where there was no simulation going on
//-----------------------------------------------------------------------------
bool CServerGameDLL::IsRestoring()
{
	return g_InRestore;
}

bool CServerGameDLL::SupportsSaveRestore()
{
#ifdef INFESTED_DLL
	return false;
#endif

	return true;
}

// Called any time a new level is started (after GameInit() also on level transitions within a game)
bool CServerGameDLL::LevelInit( const char *pMapName, char const *pMapEntities, char const *pOldLevel, char const *pLandmarkName, bool loadGame, bool background )
{
	auto original = [&]() -> bool
	{
	VPROF("CServerGameDLL::LevelInit");
	ShadowMapTransmit_LevelShutdown();
	if ( GetWorldEntity() )
		GetWorldEntity()->RefreshShadowMapTransmitReady();
	DebugDumpEntity( "level_init\t%s", pMapName );
	ResetWindspeed();
	UpdateChapterRestrictions( pMapName );

	// IGameSystem::LevelInitPreEntityAllSystems() is called when the world is precached
	// That happens either in LoadGameState() or in MapEntity_ParseAllEntities()
	if ( loadGame )
	{
		if ( pOldLevel )
		{
			gpGlobals->eLoadType = MapLoad_Transition;
		}
		else
		{
			gpGlobals->eLoadType = MapLoad_LoadGame;
		}

		BeginRestoreEntities();
		if ( !engine->LoadGameState( pMapName, 1 ) )
		{
			if ( pOldLevel )
			{
				MapEntity_ParseAllEntities( pMapEntities );
			}
			else
			{
				// Regular save load case
				return false;
			}
		}

		if ( pOldLevel )
		{
			engine->LoadAdjacentEnts( pOldLevel, pLandmarkName );
		}

		if ( g_OneWayTransition )
		{
			engine->ClearSaveDirAfterClientLoad();
		}

		if ( pOldLevel && sv_autosave.GetBool() == true && gpGlobals->maxClients == 1 )
		{
			// This is a single-player style level transition.
			// Queue up an autosave one second into the level
			CBaseEntity *pAutosave = CBaseEntity::Create( "logic_autosave", vec3_origin, vec3_angle, NULL );
			if ( pAutosave )
			{
				g_EventQueue.AddEvent( pAutosave, "Save", 1.0, NULL, NULL );
				g_EventQueue.AddEvent( pAutosave, "Kill", 1.1, NULL, NULL );
			}
		}
	}
	else
	{
		if ( background )
		{
			gpGlobals->eLoadType = MapLoad_Background;
		}
		else
		{
			gpGlobals->eLoadType = MapLoad_NewGame;
		}

		// Clear out entity references, and parse the entities into it.
		g_MapEntityRefs.Purge();
		CMapLoadEntityFilter filter;
		MapEntity_ParseAllEntities( pMapEntities, &filter );

		g_pServerBenchmark->StartBenchmark();

		// Now call the mod specific parse
		LevelInit_ParseAllEntities( pMapEntities );
	}

	// Check low violence settings for this map
	g_RagdollLVManager.SetLowViolence( pMapName );

	// Now that all of the active entities have been loaded in, precache any entities who need point_template parameters
	//  to be parsed (the above code has loaded all point_template entities)
	PrecachePointTemplates();

	// load MOTD from file into stringtable
	LoadMessageOfTheDay();

	// Sometimes an ent will Remove() itself during its precache, so RemoveImmediate won't happen.
	// This makes sure those ents get cleaned up.
	gEntList.CleanupDeleteList();

	g_AIFriendliesTalkSemaphore.Release();
	g_AIFoesTalkSemaphore.Release();
	g_OneWayTransition = false;

	// clear any pending autosavedangerous
	m_fAutoSaveDangerousTime = 0.0f;
	m_fAutoSaveDangerousMinHealthToCommit = 0.0f;

	// ask for the latest game rules
	if ( GameRules() )
	{
		GameRules()->UpdateGameplayStatsFromSteam();
	}

#ifdef PORTAL2
	UTIL_ClearPlacementHelpers();
#endif // PORTAL2

	if ( g_pServerDemoSystem )
	{
		g_pServerDemoSystem->OnInitLevel( pMapName );
	}

	ShadowMapTransmit_LevelInit();
	if ( GetWorldEntity() )
		GetWorldEntity()->RefreshShadowMapTransmitReady();
	return true;
	};
	return s_GamePoints.m_LevelInit.Invoke( original, pMapName, pMapEntities, pOldLevel,
		pLandmarkName, loadGame, background );
}

//-----------------------------------------------------------------------------
// Purpose: called after every level change and load game, iterates through all the
//			active entities and gives them a chance to fix up their state
//-----------------------------------------------------------------------------
#ifdef DEBUG
bool g_bReceivedChainedActivate;
bool g_bCheckForChainedActivate;
#define BeginCheckChainedActivate() if (0) ; else { g_bCheckForChainedActivate = true; g_bReceivedChainedActivate = false; }
#define EndCheckChainedActivate( bCheck )	\
	if (0) ; else \
	{ \
		if ( bCheck ) \
		{ \
			char msg[ 1024 ];	\
			Q_snprintf( msg, sizeof( msg ),  "Entity (%i/%s/%s) failed to call base class Activate()\n", pClass->entindex(), pClass->GetClassname(), STRING( pClass->GetEntityName() ) );	\
			AssertMsg( g_bReceivedChainedActivate == true, msg ); \
		} \
		g_bCheckForChainedActivate = false; \
	}
#else
#define BeginCheckChainedActivate()			((void)0)
#define EndCheckChainedActivate( bCheck )	((void)0)
#endif

void CServerGameDLL::ServerActivate( edict_t *pEdictList, int edictCount, int clientMax )
{
	auto original = [&]()
	{
	// HACKHACK: UNDONE: We need to redesign the main loop with respect to save/load/server activate
	if ( g_InRestore )
		return;

	if ( gEntList.ResetDeleteList() != 0 )
	{
		Msg( "ERROR: Entity delete queue not empty on level start!\n" );
	}

	for ( CBaseEntity *pClass = gEntList.FirstEnt(); pClass != NULL; pClass = gEntList.NextEnt(pClass) )
	{
		if ( pClass && !pClass->IsDormant() )
		{
			MDLCACHE_CRITICAL_SECTION();

			BeginCheckChainedActivate();
			pClass->Activate();
			
			// We don't care if it finished activating if it decided to remove itself.
			EndCheckChainedActivate( !( pClass->GetEFlags() & EFL_KILLME ) ); 
		}
	}

	IGameSystem::LevelInitPostEntityAllSystems();
	// No more precaching after PostEntityAllSystems!!!
	CBaseEntity::SetAllowPrecache( false );

	// only display the think limit when the game is run with "developer" mode set
	if ( !g_pDeveloper->GetInt() )
	{
		think_limit.SetValue( 0 );
	}

	// load the Navigation Mesh for this map
	if ( !sv_no_navmesh.GetBool() )
	{
		TheNavMesh->Load();
	}
	
	// TERROR
	TheDirector->OnMapLoaded();

#if defined( CSTRIKE_DLL ) && !defined( TERROR ) // BOTPORT: TODO: move these ifdefs out
	TheBots->ServerActivate();
#endif
	};
	return s_GamePoints.m_ServerActivate.Invoke( original, pEdictList, edictCount, clientMax );
}

//-----------------------------------------------------------------------------
// Purpose: Called at the start of every game frame
//-----------------------------------------------------------------------------
ConVar  trace_report( "trace_report", "0" );

void CServerGameDLL::GameFrame( bool simulating )
{
	auto original = [&]()
	{
	VPROF( "CServerGameDLL::GameFrame" );

	// Don't run frames until fully restored
	if ( g_InRestore )
		return;

#ifndef NO_STEAM
	// All the calls to us from the engine prior to gameframe (like LevelInit & ServerActivate)
	// are done before the engine has got the Steam API connected, so we have to wait until now to connect ourselves.
	if ( Steam3Server().CheckInitialized() )
	{
		GameRules()->UpdateGameplayStatsFromSteam();
	}
#endif

	g_bIsLogging = engine->IsLogEnabled();
	if ( CBaseEntity::IsSimulatingOnAlternateTicks() )
	{
		// only run simulation on even numbered ticks
		if ( gpGlobals->tickcount & 1 )
		{
			UpdateAllClientData();
			return;
		}
		// If we're skipping frames, then the frametime is 2x the normal tick
		gpGlobals->frametime *= 2.0f;
	}

	float oldframetime = gpGlobals->frametime;

#ifdef _DEBUG
	// For profiling.. let them enable/disable the networkvar manual mode stuff.
	g_bUseNetworkVars = s_UseNetworkVars.GetBool();
#endif

	extern void GameStartFrame( void );
	extern void ServiceEventQueue( void );
	extern void Physics_RunThinkFunctions( bool simulating );

	// Delete anything that was marked for deletion
	//  outside of server frameloop (e.g., in response to concommand)
	VProfCode( gEntList.CleanupDeleteList() );
	HandleFoundryEntitySpawnRecords();

	VProfCode( IGameSystem::FrameUpdatePreEntityThinkAllSystems() );
	VProfCode( GameStartFrame() );

	VProfCode( TheNavMesh->Update() );

	gamestatsuploader->UpdateConnection();
	
	// TERROR
	VProfCode( TheDirector->Update() );
	VProfCode( TheNextBots().Update() );

	VProfCode( UpdateQueryCache() );
	g_pServerBenchmark->UpdateBenchmark();

	VProfCode( Physics_RunThinkFunctions( simulating ) );
	
	VProfCode( IGameSystem::FrameUpdatePostEntityThinkAllSystems() );

	// UNDONE: Make these systems IGameSystems and move these calls into FrameUpdatePostEntityThink()
	// service event queue, firing off any actions whos time has come
	ServiceEventQueue();

	// free all ents marked in think functions
	gEntList.CleanupDeleteList();

	// FIXME:  Should this only occur on the final tick?
	VProfCode( UpdateAllClientData() );

	if ( g_pGameRules )
	{
		VProfCode( g_pGameRules->EndGameFrame() );
	}

	if ( trace_report.GetBool() )
	{
		int total = 0, totals[3];
		for ( int i = 0; i < 3; i++ )
		{
			totals[i] = enginetrace->GetStatByIndex( i, true );
			if ( totals[i] > 0 )
			{
				total += totals[i];
			}
		}

		if ( total )
		{
			Msg("Trace: %d, contents %d, enumerate %d\n", totals[0], totals[1], totals[2] );
		}
	}

	// Any entities that detect network state changes on a timer do it here.
	g_NetworkPropertyEventMgr.FireEvents();

	gpGlobals->frametime = oldframetime;
	};
	return s_GamePoints.m_GameFrame.Invoke( original, simulating );
}

//-----------------------------------------------------------------------------
// Purpose: Called every frame even if not ticking
// Input  : simulating - 
//-----------------------------------------------------------------------------
void CServerGameDLL::PreClientUpdate( bool simulating )
{
	if ( !simulating )
		return;

	/*
	if (game_speeds.GetInt())
	{
		DrawMeasuredSections();
	}
	*/

//#ifdef _DEBUG  - allow this in release for now
	DrawAllDebugOverlays();
//#endif
	
	IGameSystem::PreClientUpdateAllSystems();

	if ( sv_showhitboxes.GetInt() == -1 )
		return;

	if ( sv_showhitboxes.GetInt() == 0 )
	{
		// assume it's text
		CBaseEntity *pEntity = NULL;

		while (1)
		{
			pEntity = gEntList.FindEntityByName( pEntity, sv_showhitboxes.GetString() );
			if ( !pEntity )
				break;

			CBaseAnimating *anim = dynamic_cast< CBaseAnimating * >( pEntity );

			if (anim)
			{
				anim->DrawServerHitboxes();
			}
		}
		return;
	}

	CBaseAnimating *anim = dynamic_cast< CBaseAnimating * >( CBaseEntity::Instance( INDEXENT( sv_showhitboxes.GetInt() ) ) );
	if ( !anim )
		return;

	anim->DrawServerHitboxes();
}

void CServerGameDLL::Think( bool finalTick )
{
	auto original = [&]()
	{
	if ( m_fAutoSaveDangerousTime != 0.0f && m_fAutoSaveDangerousTime < gpGlobals->curtime )
	{
		// The safety timer for a dangerous auto save has expired
		CBasePlayer *pPlayer = UTIL_PlayerByIndex( 1 );

		if ( pPlayer && ( pPlayer->GetDeathTime() == 0.0f || pPlayer->GetDeathTime() > gpGlobals->curtime )
			&& !pPlayer->IsSinglePlayerGameEnding()
			)
		{
			if( pPlayer->GetHealth() >= m_fAutoSaveDangerousMinHealthToCommit )
			{
				// The player isn't dead, so make the dangerous auto save safe
				engine->ServerCommand( "autosavedangerousissafe\n" );
			}
		}

		m_fAutoSaveDangerousTime = 0.0f;
		m_fAutoSaveDangerousMinHealthToCommit = 0.0f;
	}

	// TODO: Reasonable place for this?
	if ( g_pServerDemoSystem )
	{
		g_pServerDemoSystem->Think();
	}
	};
	return s_GamePoints.m_Think.Invoke( original, finalTick );
}

void CServerGameDLL::OnQueryCvarValueFinished( QueryCvarCookie_t iCookie, edict_t *pPlayerEntity, EQueryCvarValueStatus eStatus, const char *pCvarName, const char *pCvarValue )
{
	s_GamePoints.m_QueryFinished.Invoke( []() {}, iCookie, pPlayerEntity, eStatus, pCvarName, pCvarValue );
}

// Called when a level is shutdown (including changing levels)
void CServerGameDLL::LevelShutdown( void )
{
	auto original = [&]()
	{
	ShadowMapTransmit_LevelShutdown();
	if ( GetWorldEntity() )
		GetWorldEntity()->RefreshShadowMapTransmitReady();
	MDLCACHE_CRITICAL_SECTION();
	DebugDumpEntity( "level_shutdown" );
	IGameSystem::LevelShutdownPreEntityAllSystems();

	// YWB:
	// This entity pointer is going away now and is corrupting memory on level transitions/restarts
	CSoundEnt::ShutdownSoundEnt();

	gEntList.Clear();

	InvalidateQueryCache();

#ifdef TERROR
	TheDirector->EndLocalScript();
#endif

	IGameSystem::LevelShutdownPostEntityAllSystems();

	// In case we quit out during initial load
	CBaseEntity::SetAllowPrecache( false );

	TheNavMesh->Reset();

	g_nCurrentChapterIndex = -1;

	CStudioHdr::CActivityToSequenceMapping::ResetMappings();

	if ( g_pServerDemoSystem )
	{
		g_pServerDemoSystem->OnShutdownLevel();
	}
	};
	return s_GamePoints.m_LevelShutdown.Invoke( original );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : 
// Output : ServerClass*
//-----------------------------------------------------------------------------
ServerClass* CServerGameDLL::GetAllServerClasses()
{
	return g_pServerClassHead;
}


const char *CServerGameDLL::GetGameDescription( void )
{
	return s_GamePoints.m_Entities.m_GetGameDescription.Invoke( []() { return ::GetGameDescription(); } );
}

void CServerGameDLL::CreateNetworkStringTables( void )
{
	// Create any shared string tables here (and only here!)
	// E.g.:  xxx = networkstringtable->CreateStringTable( "SceneStrings", 512 );
	g_pStringTableParticleEffectNames = networkstringtable->CreateStringTable( "ParticleEffectNames", MAX_PARTICLESYSTEMS_STRINGS, 0, 0, NSF_DICTIONARY_ENABLED );
	g_pStringTableEffectDispatch = networkstringtable->CreateStringTable( "EffectDispatch", MAX_EFFECT_DISPATCH_STRINGS );
	g_pStringTableVguiScreen = networkstringtable->CreateStringTable( "VguiScreen", MAX_VGUI_SCREEN_STRINGS );
	g_pStringTableMaterials = networkstringtable->CreateStringTable( "Materials", MAX_MATERIAL_STRINGS, 0, 0, NSF_DICTIONARY_ENABLED );
	g_pStringTableInfoPanel = networkstringtable->CreateStringTable( "InfoPanel", MAX_INFOPANEL_STRINGS );
	g_pStringTableClientSideChoreoScenes = networkstringtable->CreateStringTable( "Scenes", MAX_CHOREO_SCENES_STRINGS, 0, 0, NSF_DICTIONARY_ENABLED );
#if defined( TERROR )
	g_pStringTableMeleeWeapons = networkstringtable->CreateStringTable( "MeleeWeapons", MAX_MELEE_WEAPONS );
	Assert( g_pStringTableMeleeWeapons );
#endif

	Assert( g_pStringTableParticleEffectNames &&
			g_pStringTableEffectDispatch &&
			g_pStringTableVguiScreen &&
			g_pStringTableMaterials &&
			g_pStringTableInfoPanel &&
			g_pStringTableClientSideChoreoScenes );

	// Need this so we have the error material always handy
	PrecacheMaterial( "debug/debugempty" );
	Assert( GetMaterialIndex( "debug/debugempty" ) == 0 );

	PrecacheParticleSystem( "error" );	// ensure error particle system is handy
	Assert( GetParticleSystemIndex( "error" ) == 0 );

	PrecacheEffect( "error" );	// ensure error effect is handy
	Assert( GetEffectIndex( "error" ) == 0 );

	PrecacheMaterial( "engine/preloadtexture" );

	CreateNetworkStringTables_GameRules();

	// Set up save/load utilities for string tables
	g_VguiScreenStringOps.Init( g_pStringTableVguiScreen );
}

CSaveRestoreData *CServerGameDLL::SaveInit( int size )
{
	return ::SaveInit(size);
}

//-----------------------------------------------------------------------------
// Purpose: Saves data from a struct into a saverestore object, to be saved to disk
// Input  : *pSaveData - the saverestore object
//			char *pname - the name of the data to write
//			*pBaseData - the struct into which the data is to be read
//			*pFields - pointer to an array of data field descriptions
//			fieldCount - the size of the array (number of field descriptions)
//-----------------------------------------------------------------------------
void CServerGameDLL::SaveWriteFields( CSaveRestoreData *pSaveData, const char *pname, void *pBaseData, datamap_t *pMap, typedescription_t *pFields, int fieldCount )
{
	CSave saveHelper( pSaveData );
	saveHelper.WriteFields( pname, pBaseData, pMap, pFields, fieldCount );
}


//-----------------------------------------------------------------------------
// Purpose: Reads data from a save/restore block into a structure
// Input  : *pSaveData - the saverestore object
//			char *pname - the name of the data to extract from
//			*pBaseData - the struct into which the data is to be restored
//			*pFields - pointer to an array of data field descriptions
//			fieldCount - the size of the array (number of field descriptions)
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------

void CServerGameDLL::SaveReadFields( CSaveRestoreData *pSaveData, const char *pname, void *pBaseData, datamap_t *pMap, typedescription_t *pFields, int fieldCount )
{
	CRestore restoreHelper( pSaveData );
	restoreHelper.ReadFields( pname, pBaseData, pMap, pFields, fieldCount );
}

//-----------------------------------------------------------------------------

void CServerGameDLL::SaveGlobalState( CSaveRestoreData *s )
{
	::SaveGlobalState(s);
}

void CServerGameDLL::RestoreGlobalState(CSaveRestoreData *s)
{
	::RestoreGlobalState(s);
}

void CServerGameDLL::Save( CSaveRestoreData *s )
{
	CSave saveHelper( s );
	g_pGameSaveRestoreBlockSet->Save( &saveHelper );
}

void CServerGameDLL::Restore( CSaveRestoreData *s, bool b)
{
	if ( engine->IsOverrideLoadGameEntsOn() )
		FoundryHelpers_ClearEntityHighlightEffects();

	CRestore restore(s);
	g_pGameSaveRestoreBlockSet->Restore( &restore, b );
	g_pGameSaveRestoreBlockSet->PostRestore();

	if ( serverfoundry && engine->IsOverrideLoadGameEntsOn() )
		serverfoundry->OnFinishedRestoreSavegame();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : msg_type - 
//			*name - 
//			size - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------

bool CServerGameDLL::GetUserMessageInfo( int msg_type, char *name, int maxnamelength, int& size )
{
	if ( !usermessages->IsValidIndex( msg_type ) )
		return false;

	Q_strncpy( name, usermessages->GetUserMessageName( msg_type ), maxnamelength );
	size = usermessages->GetUserMessageSize( msg_type );
	return true;
}

CStandardSendProxies* CServerGameDLL::GetStandardSendProxies()
{
	return &g_StandardSendProxies;
}

int	CServerGameDLL::CreateEntityTransitionList( CSaveRestoreData *s, int a)
{
	CRestore restoreHelper( s );
	// save off file base
	int base = restoreHelper.GetReadPos();

	int movedCount = ::CreateEntityTransitionList(s, a);
	if ( movedCount )
	{
		g_pGameSaveRestoreBlockSet->CallBlockHandlerRestore( GetPhysSaveRestoreBlockHandler(), base, &restoreHelper, false );
#ifndef TERROR
		g_pGameSaveRestoreBlockSet->CallBlockHandlerRestore( GetAISaveRestoreBlockHandler(), base, &restoreHelper, false );
#endif
	}

	GetPhysSaveRestoreBlockHandler()->PostRestore();
#ifndef TERROR
	GetAISaveRestoreBlockHandler()->PostRestore();
#endif

	return movedCount;
}

void CServerGameDLL::PreSave( CSaveRestoreData *s )
{
	g_pGameSaveRestoreBlockSet->PreSave( s );
}

#include "client_textmessage.h"

// This little hack lets me marry BSP names to messages in titles.txt
typedef struct
{
	char *pBSPName;
	char *pTitleName;
} TITLECOMMENT;

// this list gets searched for the first partial match, so some are out of order
static TITLECOMMENT gTitleComments[] =
{
#ifdef PORTAL
	{ "testchmb_a_00",			"#Portal_Chapter1_Title"  },
	{ "testchmb_a_01",			"#Portal_Chapter1_Title"  },
	{ "testchmb_a_02",			"#Portal_Chapter2_Title"  },
	{ "testchmb_a_03",			"#Portal_Chapter2_Title"  },
	{ "testchmb_a_04",			"#Portal_Chapter3_Title"  },
	{ "testchmb_a_05",			"#Portal_Chapter3_Title"  },
	{ "testchmb_a_06",			"#Portal_Chapter4_Title"  },
	{ "testchmb_a_07",			"#Portal_Chapter4_Title"  },
	{ "testchmb_a_08_advanced",	"#Portal_Chapter5_Title"  },
	{ "testchmb_a_08",			"#Portal_Chapter5_Title"  },
	{ "testchmb_a_09_advanced",	"#Portal_Chapter6_Title"  },
	{ "testchmb_a_09",			"#Portal_Chapter6_Title"  },
	{ "testchmb_a_10_advanced",	"#Portal_Chapter7_Title"  },
	{ "testchmb_a_10",			"#Portal_Chapter7_Title"  },
	{ "testchmb_a_11_advanced",	"#Portal_Chapter8_Title"  },
	{ "testchmb_a_11",			"#Portal_Chapter8_Title"  },
	{ "testchmb_a_13_advanced",	"#Portal_Chapter9_Title"  },
	{ "testchmb_a_13",			"#Portal_Chapter9_Title"  },
	{ "testchmb_a_14_advanced",	"#Portal_Chapter10_Title"  },
	{ "testchmb_a_14",			"#Portal_Chapter10_Title"  },
	{ "testchmb_a_15",			"#Portal_Chapter11_Title"  },
	{ "escape_",				"#Portal_Chapter11_Title"  },
	{ "background2",			"#Portal_Chapter12_Title"  },
#else
	{ "intro", "#HL2_Chapter1_Title" },

	{ "d1_trainstation_05", "#HL2_Chapter2_Title" },
	{ "d1_trainstation_06", "#HL2_Chapter2_Title" },
	
	{ "d1_trainstation_", "#HL2_Chapter1_Title" },

	{ "d1_canals_06", "#HL2_Chapter4_Title" },
	{ "d1_canals_07", "#HL2_Chapter4_Title" },
	{ "d1_canals_08", "#HL2_Chapter4_Title" },
	{ "d1_canals_09", "#HL2_Chapter4_Title" },
	{ "d1_canals_1", "#HL2_Chapter4_Title" },
	
	{ "d1_canals_0", "#HL2_Chapter3_Title" },

	{ "d1_eli_", "#HL2_Chapter5_Title" },

	{ "d1_town_", "#HL2_Chapter6_Title" },

	{ "d2_coast_09", "#HL2_Chapter8_Title" },
	{ "d2_coast_1", "#HL2_Chapter8_Title" },
	{ "d2_prison_01", "#HL2_Chapter8_Title" },

	{ "d2_coast_", "#HL2_Chapter7_Title" },

	{ "d2_prison_06", "#HL2_Chapter9a_Title" },
	{ "d2_prison_07", "#HL2_Chapter9a_Title" },
	{ "d2_prison_08", "#HL2_Chapter9a_Title" },

	{ "d2_prison_", "#HL2_Chapter9_Title" },

	{ "d3_c17_01", "#HL2_Chapter9a_Title" },
	{ "d3_c17_09", "#HL2_Chapter11_Title" },
	{ "d3_c17_1", "#HL2_Chapter11_Title" },

	{ "d3_c17_", "#HL2_Chapter10_Title" },

	{ "d3_citadel_", "#HL2_Chapter12_Title" },

	{ "d3_breen_", "#HL2_Chapter13_Title" },
	{ "credits", "#HL2_Chapter14_Title" },

	{ "ep1_citadel_00", "#episodic_Chapter1_Title" },
	{ "ep1_citadel_01", "#episodic_Chapter1_Title" },
	{ "ep1_citadel_02b", "#episodic_Chapter1_Title" },
	{ "ep1_citadel_02", "#episodic_Chapter1_Title" },
	{ "ep1_citadel_03", "#episodic_Chapter2_Title" },
	{ "ep1_citadel_04", "#episodic_Chapter2_Title" },
	{ "ep1_c17_00a", "#episodic_Chapter3_Title" },
	{ "ep1_c17_00", "#episodic_Chapter3_Title" },
	{ "ep1_c17_01", "#episodic_Chapter4_Title" },
	{ "ep1_c17_02b", "#episodic_Chapter4_Title" },
	{ "ep1_c17_02", "#episodic_Chapter4_Title" },
	{ "ep1_c17_05", "#episodic_Chapter5_Title" },
	{ "ep1_c17_06", "#episodic_Chapter5_Title" },

	{ "ep2_outland_01a", "#ep2_Chapter1_Title" },
	{ "ep2_outland_01", "#ep2_Chapter1_Title" },
	{ "ep2_outland_02", "#ep2_Chapter2_Title" },
	{ "ep2_outland_03", "#ep2_Chapter2_Title" },
	{ "ep2_outland_04", "#ep2_Chapter2_Title" },
	{ "ep2_outland_05", "#ep2_Chapter3_Title" },
	
	{ "ep2_outland_06a", "#ep2_Chapter4_Title" },
	{ "ep2_outland_06", "#ep2_Chapter3_Title" },

	{ "ep2_outland_07", "#ep2_Chapter4_Title" },
	{ "ep2_outland_08", "#ep2_Chapter4_Title" },
	{ "ep2_outland_09", "#ep2_Chapter5_Title" },
	
	{ "ep2_outland_10a", "#ep2_Chapter5_Title" },
	{ "ep2_outland_10", "#ep2_Chapter5_Title" },

	{ "ep2_outland_11a", "#ep2_Chapter6_Title" },
	{ "ep2_outland_11", "#ep2_Chapter6_Title" },
	
	{ "ep2_outland_12a", "#ep2_Chapter7_Title" },
	{ "ep2_outland_12", "#ep2_Chapter6_Title" },
#endif
};

void CServerGameDLL::GetSaveComment( char *text, int maxlength, float flMinutes, float flSeconds, bool bNoTime )
{
	char comment[64];
	const char	*pName;
	int		i;

	char const *mapname = STRING( gpGlobals->mapname );

	pName = NULL;

	// Try to find a matching title comment for this mapname
	for ( i = 0; i < ARRAYSIZE(gTitleComments) && !pName; i++ )
	{
		if ( !Q_strnicmp( mapname, gTitleComments[i].pBSPName, strlen(gTitleComments[i].pBSPName) ) )
		{
			// found one
			int j;

			// Got a message, post-process it to be save name friendly
			Q_strncpy( comment, gTitleComments[i].pTitleName, sizeof( comment ) );
			pName = comment;
			j = 0;
			// Strip out CRs
			while ( j < 64 && comment[j] )
			{
				if ( comment[j] == '\n' || comment[j] == '\r' )
					comment[j] = 0;
				else
					j++;
			}
			break;
		}
	}
	
	// If we didn't get one, use the designer's map name, or the BSP name itself
	if ( !pName )
	{
		pName = mapname;
	}

	if ( bNoTime )
	{
		Q_snprintf( text, maxlength, "%-64.64s", pName );
	}
	else
	{
		int minutes = flMinutes;
		int seconds = flSeconds;

		// Wow, this guy/gal must suck...!
		if ( minutes >= 1000 )
		{
			minutes = 999;
			seconds = 59;
		}

		int minutesAdd = ( seconds / 60 );
		seconds %= 60;

		// add the elapsed time at the end of the comment, for the ui to parse out
		Q_snprintf( text, maxlength, "%-64.64s %03d:%02d", pName, (minutes + minutesAdd), seconds );
	}
}

void CServerGameDLL::WriteSaveHeaders( CSaveRestoreData *s )
{
	CSave saveHelper( s );
	g_pGameSaveRestoreBlockSet->WriteSaveHeaders( &saveHelper );
	g_pGameSaveRestoreBlockSet->PostSave();
}

void CServerGameDLL::ReadRestoreHeaders( CSaveRestoreData *s )
{
	CRestore restoreHelper( s );
	g_pGameSaveRestoreBlockSet->PreRestore();
	g_pGameSaveRestoreBlockSet->ReadRestoreHeaders( &restoreHelper );
}

void CServerGameDLL::PreSaveGameLoaded( char const *pSaveName, bool bInGame )
{
	gamestats->Event_PreSaveGameLoaded( pSaveName, bInGame );
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if the game DLL wants the server not to be made public.
//			Used by commentary system to hide multiplayer commentary servers from the master.
//-----------------------------------------------------------------------------
bool CServerGameDLL::ShouldHideServer( void )
{
	if ( g_pcv_commentary && g_pcv_commentary->GetBool() )
		return true;

	if ( gpGlobals && gpGlobals->eLoadType == MapLoad_Background )
		return true;

	return false;
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CServerGameDLL::InvalidateMdlCache()
{
	CBaseAnimating *pAnimating;
	for ( CBaseEntity *pEntity = gEntList.FirstEnt(); pEntity != NULL; pEntity = gEntList.NextEnt(pEntity) )
	{
		pAnimating = dynamic_cast<CBaseAnimating *>(pEntity);
		if ( pAnimating )
		{
			pAnimating->InvalidateMdlCache();
		}
	}
	CStudioHdr::CActivityToSequenceMapping::ResetMappings();
}

static KeyValues * FindLaunchOptionByValue( KeyValues *pLaunchOptions, char const *szLaunchOption )
{
	if ( !pLaunchOptions || !szLaunchOption || !*szLaunchOption )
		return NULL;

	for ( KeyValues *val = pLaunchOptions->GetFirstSubKey(); val; val = val->GetNextKey() )
	{
		char const *szValue = val->GetString();
		if ( szValue && *szValue && !Q_stricmp( szValue, szLaunchOption ) )
			return val;
	}

	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: Called to apply lobby settings to a dedicated server
//-----------------------------------------------------------------------------
bool CServerGameDLL::ApplyGameSettings( KeyValues *pKV )
{
	if ( !pKV )
		return false;

#ifdef TERROR
	extern ConVar ZombieDifficulty;
	extern ConVar DirectorMinStartPlayers;
	extern ConVar mp_gamemode;
	extern ConVar mp_roundlimit;
	// Matchmaking names reservation packages after the mod directory (left4slop2), not the retail "left4dead2".
	extern const char *COM_GetModDirectory();
#endif

	// Fix the game settings request when a generic request for
	// map launch comes in (it might be nested under reservation
	// processing)
	bool bAlreadyLoadingMap = false;
	if ( !Q_stricmp( pKV->GetName(), "::ExecGameTypeCfg" ) )
	{
		if ( !engine )
			return false;

		char const *szNewMap = pKV->GetString( "map/mapname", "" );
		if ( !szNewMap || !*szNewMap )
			return false;

		KeyValues *pLaunchOptions = engine->GetLaunchOptions();
		if ( !pLaunchOptions )
			return false;

		if ( FindLaunchOptionByValue( pLaunchOptions, "changelevel" ) ||
			 FindLaunchOptionByValue( pLaunchOptions, "changelevel2" ) )
			return false;

		if ( FindLaunchOptionByValue( pLaunchOptions, "map_background" ) )
		{
			// Special settings for background map
			mp_gamemode.SetValue( "coop" );
			ZombieDifficulty.SetValue( "normal" );
			DirectorMinStartPlayers.SetValue( 0 );
			return true;
		}

		bAlreadyLoadingMap = true;

#ifdef TERROR
		if ( FindLaunchOptionByValue( pLaunchOptions, "reserved" ) )
		{
			// We are already reserved, but we still need to let the engine
			// baseserver know how many human slots to allocate
			int numSlots = !CTerrorGameRules::HasPlayerControlledZombies() ? 4 : 8;
			pKV->SetInt( "Members/numSlots", numSlots );
			return true;
		}

		bool bFound = false;
		KeyValues *pGameModes = g_pMatchExtL4D->GetGameModeInfo();
		for ( KeyValues *modeName = pGameModes->GetFirstTrueSubKey(); modeName;	modeName = modeName->GetNextTrueSubKey() )
		{
			if ( FindLaunchOptionByValue( pLaunchOptions, modeName->GetName() ) )
			{
				pKV->SetString( "Game/mode", modeName->GetName() );
				pKV->SetInt( "Members/numSlots", modeName->GetInt( "maxplayers", 4 ) );
				bFound = true;
				break;
			}
		}

		if ( !bFound )
		{
			// set values based on mp_gamemode
			KeyValues *pGameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );
			if ( pGameMode )
			{
				pKV->SetString( "Game/mode", pGameMode->GetName() );
				pKV->SetInt( "Members/numSlots", pGameMode->GetInt( "maxplayers", 4 ) );
			}
		}

		DevMsg( "  Adjusting game mode %s, %d slots.\n", pKV->GetString( "Game/mode", "(unknown)" ), pKV->GetInt( "Members/numSlots", 0 ) );

		char const *arrDifficulties[4] = { "easy", "normal", "hard", "impossible" };
		for ( int  k = 0; k < ARRAYSIZE( arrDifficulties ); ++ k )
		{
			if ( !FindLaunchOptionByValue( pLaunchOptions, arrDifficulties[k] ) )
				continue;
			
			pKV->SetString( "Game/difficulty", arrDifficulties[k] );
			DevMsg( "  Adjusting difficulty %s.\n", arrDifficulties[k] );
			break;
		}

		pKV->SetName( COM_GetModDirectory() );
#endif
	}

#ifdef TERROR
	if ( Q_stricmp( pKV->GetName(), COM_GetModDirectory() ) )
		return false;

	KeyValues *pInfoMission = NULL;
	KeyValues *pInfoChapter = g_pMatchExtL4D->GetMapInfo( pKV, &pInfoMission );

	//
	// Game Mode
	//
	char const *szGameMode = pKV->GetString( "Game/mode", "" );
	if ( szGameMode && *szGameMode )
	{
		mp_gamemode.SetValue( szGameMode );
	}
	DevMsg( "            game mode = %s\n", szGameMode );

	//
	// Difficulty
	//
	if ( char const *szDifficulty = pKV->GetString( "Game/difficulty", NULL ) )
	{
		DevMsg( "            difficulty = %s\n", szDifficulty );
		ZombieDifficulty.SetValue( szDifficulty );
	}

	//
	// Round Limit
	//
	if ( int nRoundLimit = pKV->GetInt( "Game/maxrounds" ) )
	{
		DevMsg( "            roundlimit = %d\n", nRoundLimit );
		mp_roundlimit.SetValue( nRoundLimit );
	}
	
	//
	// Players connecting
	//
	int iNumPlayers = pKV->GetInt( "Members/numPlayers", -1 );
	if ( iNumPlayers != -1 )
	{
		DevMsg( "            num players = %d\n", iNumPlayers );
		DirectorMinStartPlayers.SetValue( iNumPlayers );
	}

	//
	// Game extras
	//

	/*
	// Disabling Bat as a pre-order bonus
	if ( int iExtra = pKV->GetInt( "GameExtras/bat" ) )
	{
		DevMsg( "            extras bat = %s\n", ( iExtra > 0 ) ? "enabled" : "disabled" );

		if ( TheDirector )
		{
			CDirectorItemManager *pItemManager = TheDirector->GetItemManager();
			if ( pItemManager )
			{
				pItemManager->SetWeaponAllowed_Bat( !!( iExtra > 0 ) );
			}
		}
	}
	*/
	
	if ( int iExtra = pKV->GetInt( "GameExtras/csguns" ) )
	{
		DevMsg( "            extras csguns = %s\n", ( iExtra > 0 ) ? "enabled" : "disabled" );

		bool bAllowed = !!( iExtra > 0 );
		CSWeaponAllowed weapon = CS_WEAPON_ALLOWED_NONE;

		// 50% chance to select to spawn one of the german weapons.
		if ( bAllowed && random->RandomInt( 0, 1 ) )
		{
			// this being set to non-0 means the knife is allowed to spawn
			weapon = (CSWeaponAllowed)random->RandomInt( CS_WEAPON_ALLOWED_SMG_MP5, CS_WEAPON_ALLOWED_SNIPER_AWP );			
		}
		else
		{
			bAllowed = false;
		}	

		if ( TheDirector )
		{
			CDirectorItemManager *pItemManager = TheDirector->GetItemManager();
			if ( pItemManager )
			{
				pItemManager->SetWeaponAllowed_CSWeapon( bAllowed, weapon );
			}
		}
	}

	//
	// Change map as the last command
	//
	if ( pInfoChapter && !bAlreadyLoadingMap )
	{
		// Vitaliy: Disable cheats as part of reservation in case they were enabled (unless we are on Steam Beta)
		if ( sv_force_transmit_ents.IsFlagSet( FCVAR_DEVELOPMENTONLY ) &&	// any convar with FCVAR_DEVELOPMENTONLY flag will be sufficient here
			 sv_cheats && sv_cheats->GetBool() )
		{
			sv_cheats->SetValue( 0 );
		}

		char const *szMapCommand = pKV->GetString( "map/mapcommand", "map" );
		char const *szBspName = pInfoChapter->GetString( "map" );
		DevMsg( "            starting: %s %s...\n", szMapCommand, szBspName );
		engine->ServerCommand( CFmtStr( "%s %s reserved\n",
			szMapCommand,
			szBspName ) );
	}
#endif 

	return true;
}

void CServerGameDLL::GetMatchmakingTags( char *buf, size_t bufSize )
{
#ifdef TERROR
	// Additional "tags" that L4D matchmaking wants to know about
	// static ConVarRef mp_gamemode( "mp_gamemode" );
	extern ConVar mp_gamemode;

	if ( g_pMatchExtL4D )
	{
		char const *szBaseGameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() )->GetString( "base", mp_gamemode.GetString() );
		if ( szBaseGameMode && szBaseGameMode[0] )
		{
			Q_strncpy( buf, szBaseGameMode, bufSize );
			return;
		}
	}

	Q_strncpy( buf, mp_gamemode.GetString(), bufSize );
#endif
}

void CServerGameDLL::GetMatchmakingGameData( char *buf, size_t bufSize )
{
	char * const bufBase = buf;
	int len = 0;

	// Put the game key
	Q_snprintf( buf, bufSize, "g:l4d2," );
	len = strlen( buf );
	buf += len;
	bufSize -= len;

#ifdef TERROR
	// Supported l4d2 game types
	static ConVarRef sv_gametypes( "sv_gametypes" );
	if ( sv_gametypes.IsValid() && sv_gametypes.GetString()[0] )
	{
		Q_snprintf( buf, bufSize, "%s,", sv_gametypes.GetString() );
		len = strlen( buf );
		buf += len;
		bufSize -= len;
	}

	// Additional "game data" that L4D matchmaking wants to know about.
	// 2019's engine calls this from CBaseServer::SetHibernating before the game DLL's DLLInit has run, so the
	// match extension may not exist yet; 2019's own answer only writes what its ConVars hold in that case.
	KeyValues *pAllMissions = g_pMatchExtL4D ? g_pMatchExtL4D->GetAllMissions() : NULL;

	// Build a list of missions
	int numMissions = 0;
	for ( KeyValues *pMission = pAllMissions ? pAllMissions->GetFirstTrueSubKey() : NULL;
		  pMission;
		  pMission = pMission->GetNextTrueSubKey() )
	{
		if ( pMission->GetInt( "BuiltIn" ) )
			continue;

		char const *szMission = pMission->GetString( "CfgTag" );
		int len = strlen( szMission );

		if ( bufSize <= len + 1 )
		{
			Warning( "GameData: Too many missions installed, not advertising for mission \"%s\"\n", pMission->GetString( "Name" ) );
			continue;
		}

		Q_strncpy( buf, szMission, len + 1 );
		buf += len;
		*( buf ++ ) = ',';
		bufSize -= len + 1;

		++ numMissions;
	}
#endif

	// Trim the last comma if anything was written
	if ( buf > bufBase )
		buf[ -1 ] = 0;
}

void PrecacheParticleFileAndSystems( const char *pParticleSystemFile );

//-----------------------------------------------------------------------------
// 2019's server slots for Steam auth, GC, UGC, GOTV and SDR. L4D2 has no
// server-side feature behind them, so the answers are 2019's with those
// features off; where a 2019 facility is named, L4D2's tree has no counterpart.
//-----------------------------------------------------------------------------
bool CServerGameDLL::ShouldPreferSteamAuth()
{
	return true;
}

bool CServerGameDLL::ShouldAllowDirectConnect()
{
	return true;
}

bool CServerGameDLL::FriendsReqdForDirectConnect()
{
	// 2019 reads sv_dc_friends_reqd, whose default is 0; L4D2 has no such convar.
	return false;
}

bool CServerGameDLL::IsLoadTestServer()
{
	return CommandLine()->FindParm( "-sv_load_test" ) != 0;
}

bool CServerGameDLL::IsValveDS()
{
	return IsValveDedicated();
}

KeyValues *CServerGameDLL::GetExtendedServerInfoForNewClient()
{
	// 2019 builds this from its game-type table; L4D2 advertises through GetMatchmakingGameData instead.
	return NULL;
}

void CServerGameDLL::UpdateGCInformation()
{
}

bool CServerGameDLL::ReportGCQueuedMatchStart( int32 iReservationStage, uint32 *puiConfirmedAccounts, int numConfirmedAccounts )
{
	return true;
}

PublishedFileId_t CServerGameDLL::GetUGCMapFileID( const char *szMapPath )
{
	return 0;
}

bool CServerGameDLL::HasPendingMapDownloads( void ) const
{
	return false;
}

void CServerGameDLL::UpdateUGCMap( PublishedFileId_t id )
{
}

EncryptedMessageKeyType_t CServerGameDLL::GetMessageEncryptionKey( INetMessage *pMessage )
{
	// 2019 keys GOTV voice and public chat per caster account; L4D2 has neither casters nor a GOTV relay.
	return kEncryptedMessageKeyType_None;
}

bool CServerGameDLL::ShouldHoldGameServerReservation( float flTimeElapsedWithoutClients )
{
	return false;	// let the server get unreserved
}

void CServerGameDLL::OnPureServerFileValidationFailure( edict_t *edictClient, const char *path, const char *fileName, uint32 crc, int32 hashType, int32 len, int packNumber, int packFileID )
{
}

char const *CServerGameDLL::ClientConnectionValidatePreNetChan( bool bGameServer, char const *adr, int nAuthProtocol, uint64 ullSteamID )
{
	return NULL;	// allow connections by default
}

void CServerGameDLL::OnEngineClientNetworkEvent( edict_t *edictClient, uint64 ullSteamID, int nEventType, void *pvParam )
{
}

void CServerGameDLL::EngineGotvSyncPacket( const CEngineGotvSyncPacket *pPkt )
{
}

bool CServerGameDLL::OnEngineClientProxiedRedirect( uint64 ullClient, const char *adrProxiedRedirect, const char *adrRegular )
{
	return false;
}

bool CServerGameDLL::LogForHTTPListeners( const char *szLogLine )
{
	// 2019 owns a ServerLogHTTPDispatcher; L4D2's server has no HTTP log listeners.
	return false;
}

bool CServerGameDLL::ValidateAndAddActiveCaster( const CSteamID &steamID, bool bAdd )
{
	return false;	// L4D2 has no tournament caster list
}

void CServerGameDLL::GameServerSteamAPIActivated( bool bActive )
{
	// 2019 inits steamgameserverapicontext and activates GCClientSystem here; L4D2 owns
	// neither (the engine activates the game server, L4D2's Steam work waits for GameFrame).
}

void CServerGameDLL::PrecacheParticleSystemFile( const char *pParticleSystemFile )
{
	PrecacheParticleFileAndSystems( pParticleSystemFile );
}

void CServerGameDLL::ServerHibernationUpdate( bool bHibernating )
{
	return Named::CServerGameDLL_ServerHibernationUpdate.Invoke( [&]() -> void
	{
	auto original = [&]()
	{
	m_bIsHibernating = bHibernating;

	if ( m_bIsHibernating && TheDirector && TerrorGameRules() )
	{
		if ( engine->IsDedicatedServer() && m_bIsHibernating )
		{
			PlayerCounter allSurvivors( TEAM_SURVIVOR, -1, false );
			ForEachPlayer( allSurvivors );
			PlayerCounter allInfected( TEAM_ZOMBIE, -1, false );
			ForEachPlayer( allInfected );

			if ( allSurvivors.m_count == 0 && allInfected.m_count == 0 )
			{
				const char *levelName = STRING(gpGlobals->mapname);

				// No players left on the server. Restart the campaign.
				extern ConVar mp_gamemode;
				
				// If we were in a team game, drop the team
				if ( const char *newMode = StringAfterPrefix( mp_gamemode.GetString(), "team" ) )
				{
					mp_gamemode.SetValue( newMode );
				}

				// In survival mode just stay on the same map and restart
				if ( !CTerrorGameRules::IsSingleChapterMode() )
				{
					// Try to load the first map in the campaign,
					// regardless of where we started when we left the lobby
					if ( KeyValues *pFirstMap = CTerrorGameRules::GetMissionFirstMap() )
					{
						levelName = pFirstMap->GetString( "map", levelName );
					}
				}

				// We have to force the restart manually, because we're not going to get Director updates after this point.
				TheDirector->RestartScenarioFromVote( levelName );
				TheDirector->Restart();
				TheDirector->PlayerAvatarResetAll();
				TheDirector->GetSessionManager()->Reset();
			}
		}
	}
	};
	return s_GamePoints.m_ServerHibernationUpdate.Invoke( original, bHibernating );
	}, this, bHibernating );
}

//-----------------------------------------------------------------------------
// Purpose: Generate a lump file name for a given bsp & index
// Input  : *bspfilename - 
//			*lumpfilename - 
//			iIndex - 
//-----------------------------------------------------------------------------
void CServerGameDLL::GenerateLumpFileName( const char *bspfilename, char *lumpfilename, int iBufferSize, int iIndex )
{
	const char *pDecorator = "l";
	const char *pExt = IsX360() ? ".360.lmp" : ".lmp";

#ifdef TERROR
	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		pDecorator = "h";
	}
	else if ( CTerrorGameRules::IsScavengeMode() )
	{
		pDecorator = "s";
	}
#endif

	char lumppre[MAX_PATH];
	V_StripExtension( bspfilename, lumppre, MAX_PATH );
	Q_snprintf( lumpfilename, iBufferSize, "%s_%s_%d%s", lumppre, pDecorator, iIndex, pExt );
}

//-----------------------------------------------------------------------------
// Purpose: Called during a transition, to build a map adjacency list
//-----------------------------------------------------------------------------
void CServerGameDLL::BuildAdjacentMapList( void )
{
	// retrieve the pointer to the save data
	CSaveRestoreData *pSaveData = gpGlobals->pSaveData;

	if ( pSaveData )
		pSaveData->levelInfo.connectionCount = BuildChangeList( pSaveData->levelInfo.levelList, MAX_LEVEL_CONNECTIONS );
}

//-----------------------------------------------------------------------------
// Purpose: Sanity-check to verify that a path is a relative path inside the game dir
// Taken From: engine/cmd.cpp
//-----------------------------------------------------------------------------
static bool IsValidPath( const char *pszFilename )
{
	if ( !pszFilename )
	{
		return false;
	}

	if ( Q_strlen( pszFilename ) <= 0    ||
		 Q_IsAbsolutePath( pszFilename ) || // to protect absolute paths
		 Q_strstr( pszFilename, ".." ) )    // to protect relative paths
	{
		return false;
	}

	return true;
}

static void ValidateMOTDFilename( IConVar *pConVar, const char *oldValue, float flOldValue )
{
	ConVarRef var( pConVar );
	if ( !IsValidPath( var.GetString() ) )
	{
		var.SetValue( var.GetDefault() );
	}
}

static ConVar motdfile( "motdfile", "motd.txt", FCVAR_RELEASE, "The MOTD file to load.", ValidateMOTDFilename );
static ConVar hostfile( "hostfile", "host.txt", FCVAR_RELEASE, "The HOST file to load.", ValidateMOTDFilename );
void LoadMOTDFile( const char *stringname, ConVar *pConvarFilename )
{
	char data[16384];

	int length = filesystem->Size( pConvarFilename->GetString(), "GAME" );
	if ( length <= 0 || length >= (sizeof(data)-1) )
	{
		DevMsg("Invalid file size for %s\n", pConvarFilename->GetString() );
		return;
	}

	FileHandle_t hFile = filesystem->Open( pConvarFilename->GetString(), "rb", "GAME" );
	if ( hFile == FILESYSTEM_INVALID_HANDLE )
		return;

	filesystem->Read( data, length, hFile );
	filesystem->Close( hFile );

	data[length] = 0;

	g_pStringTableInfoPanel->AddString( CBaseEntity::IsServer(), stringname, length+1, data );
}

void CServerGameDLL::LoadMessageOfTheDay()
{
	LoadMOTDFile( "motd", &motdfile );
	LoadMOTDFile( "hostfile", &hostfile );
}

// keeps track of which chapters the user has unlocked
ConVar sv_unlockedchapters( "sv_unlockedchapters", "1", FCVAR_ARCHIVE
#if defined( VALVE_X360_GAME_THAT_USES_THIS_CONVAR )
						   | FCVAR_ARCHIVE_XBOX
#endif
						   );

//-----------------------------------------------------------------------------
// Purpose: Updates which chapters are unlocked
//-----------------------------------------------------------------------------
void UpdateChapterRestrictions( const char *mapname )
{
	// look at the chapter for this map
	char chapterTitle[64];
	chapterTitle[0] = 0;
	for ( int i = 0; i < ARRAYSIZE(gTitleComments); i++ )
	{
		if ( !Q_strnicmp( mapname, gTitleComments[i].pBSPName, strlen(gTitleComments[i].pBSPName) ) )
		{
			// found
			Q_strncpy( chapterTitle, gTitleComments[i].pTitleName, sizeof( chapterTitle ) );
			int j = 0;
			while ( j < 64 && chapterTitle[j] )
			{
				if ( chapterTitle[j] == '\n' || chapterTitle[j] == '\r' )
					chapterTitle[j] = 0;
				else
					j++;
			}

			break;
		}
	}

	if ( !chapterTitle[0] )
		return;

	// make sure the specified chapter title is unlocked
	strlwr( chapterTitle );
	
	// Get our active mod directory name
	char modDir[MAX_PATH];
	if ( UTIL_GetModDir( modDir, sizeof(modDir) ) == false )
		return;

	char chapterNumberPrefix[64];
	Q_snprintf(chapterNumberPrefix, sizeof(chapterNumberPrefix), "#%s_chapter", modDir);

	const char *newChapterNumber = strstr( chapterTitle, chapterNumberPrefix );
	if ( newChapterNumber )
	{
		// cut off the front
		newChapterNumber += strlen( chapterNumberPrefix );
		char newChapter[32];
		Q_strncpy( newChapter, newChapterNumber, sizeof(newChapter) );

		// cut off the end
		char *end = strstr( newChapter, "_title" );
		if ( end )
		{
			*end = 0;
		}

		int nNewChapter = atoi( newChapter );

		// HACK: HL2 added a zany chapter "9a" which wreaks
		//       havoc in this stupid atoi-based chapter code.
		if ( !Q_stricmp( modDir, "hl2" ) )
		{
			if ( !Q_stricmp( newChapter, "9a" ) )
			{
				nNewChapter = 10;
			}
			else if ( nNewChapter > 9 )
			{
				nNewChapter++;
			}
		}

		// ok we have the string, see if it's newer
		const char *unlockedChapter = sv_unlockedchapters.GetString();
		int nUnlockedChapter = atoi( unlockedChapter );

		if ( nUnlockedChapter < nNewChapter )
		{
			// ok we're at a higher chapter, unlock
			sv_unlockedchapters.SetValue( nNewChapter );

			// HACK: Call up through a better function than this? 7/23/07 - jdw
// 			if ( IsX360() )
// 			{
// 				engine->ServerCommand( "host_writeconfig\n" );	<<- it is going to fail anyway since we need to specify a controller index for config writes : 9/14/2009 - vitaliy
// 			}
		}

		g_nCurrentChapterIndex = nNewChapter;
	}
}

//-----------------------------------------------------------------------------
// Precaches a vgui screen overlay material
//-----------------------------------------------------------------------------
void PrecacheMaterial( const char *pMaterialName )
{
	Assert( pMaterialName && pMaterialName[0] );
	g_pStringTableMaterials->AddString( CBaseEntity::IsServer(), pMaterialName );
}


//-----------------------------------------------------------------------------
// Converts a previously precached material into an index
//-----------------------------------------------------------------------------
int GetMaterialIndex( const char *pMaterialName )
{
	if (pMaterialName)
	{
		int nIndex = g_pStringTableMaterials->FindStringIndex( pMaterialName );
		
		if (nIndex != INVALID_STRING_INDEX )
		{
			return nIndex;
		}
		else
		{
			DevMsg("Warning! GetMaterialIndex: couldn't find material %s\n ", pMaterialName );
			return 0;
		}
	}

	// This is the invalid string index
	return 0;
}

//-----------------------------------------------------------------------------
// Converts a previously precached material index into a string
//-----------------------------------------------------------------------------
const char *GetMaterialNameFromIndex( int nMaterialIndex )
{
	return g_pStringTableMaterials->GetString( nMaterialIndex );
}


//-----------------------------------------------------------------------------
// Precaches a particle system and returns a usable string index
//-----------------------------------------------------------------------------
int PrecacheParticleSystem( const char *pParticleSystemName )
{
	Assert( pParticleSystemName && pParticleSystemName[0] );
	return g_pStringTableParticleEffectNames->AddString( CBaseEntity::IsServer(), pParticleSystemName );
}

// 2019's ExtraParticleFilesTable has no L4D2 producer or consumer; the file is loaded
// here and its systems reach clients through ParticleEffectNames.
void PrecacheParticleFileAndSystems( const char *pParticleSystemFile )
{
	g_pParticleSystemMgr->ShouldLoadSheets( true );
	g_pParticleSystemMgr->ReadParticleConfigFile( pParticleSystemFile, true, false );
	g_pParticleSystemMgr->DecommitTempMemory();

	CUtlVector<CUtlString> systems;
	g_pParticleSystemMgr->GetParticleSystemsInFile( pParticleSystemFile, &systems );

	for ( int i = 0; i < systems.Count(); ++i )
	{
		PrecacheParticleSystem( systems[i] );
	}
}


//-----------------------------------------------------------------------------
// Converts a previously precached material into an index
//-----------------------------------------------------------------------------
int GetParticleSystemIndex( const char *pParticleSystemName )
{
	if ( pParticleSystemName )
	{
		int nIndex = g_pStringTableParticleEffectNames->FindStringIndex( pParticleSystemName );
		if (nIndex != INVALID_STRING_INDEX )
			return nIndex;

		DevWarning("Server: Missing precache for particle system \"%s\"!\n", pParticleSystemName );
	}

	// This is the invalid string index
	return 0;
}

//-----------------------------------------------------------------------------
// Converts a previously precached material index into a string
//-----------------------------------------------------------------------------
const char *GetParticleSystemNameFromIndex( int nMaterialIndex )
{
	if ( nMaterialIndex < g_pStringTableParticleEffectNames->GetMaxStrings() )
		return g_pStringTableParticleEffectNames->GetString( nMaterialIndex );
	return "error";
}


//-----------------------------------------------------------------------------
// Precaches an effect (used by DispatchEffect)
//-----------------------------------------------------------------------------
void PrecacheEffect( const char *pEffectName )
{
	Assert( pEffectName && pEffectName[0] );
	g_pStringTableEffectDispatch->AddString( CBaseEntity::IsServer(), pEffectName );
}


//-----------------------------------------------------------------------------
// Converts a previously precached effect into an index
//-----------------------------------------------------------------------------
int GetEffectIndex( const char *pEffectName )
{
	if ( pEffectName )
	{
		int nIndex = g_pStringTableEffectDispatch->FindStringIndex( pEffectName );
		if (nIndex != INVALID_STRING_INDEX )
			return nIndex;

		DevWarning("Server: Missing precache for effect \"%s\"!\n", pEffectName );
	}

	// This is the invalid string index
	return 0;
}

//-----------------------------------------------------------------------------
// Converts a previously precached effect index into a string
//-----------------------------------------------------------------------------
const char *GetEffectNameFromIndex( int nEffectIndex )
{
	if ( nEffectIndex < g_pStringTableEffectDispatch->GetMaxStrings() )
		return g_pStringTableEffectDispatch->GetString( nEffectIndex );
	return "error";
}



//-----------------------------------------------------------------------------
// Returns true if host_thread_mode is set to non-zero (and engine is running in threaded mode)
//-----------------------------------------------------------------------------
bool IsEngineThreaded()
{
	if ( g_pcv_ThreadMode )
	{
		return g_pcv_ThreadMode->GetBool();
	}
	return false;
}

class CServerGameEnts : public IServerGameEnts
{
public:
	virtual void			MarkEntitiesAsTouching( edict_t *e1, edict_t *e2 );
	virtual void			FreeContainingEntity( edict_t * ); 
	virtual edict_t*		BaseEntityToEdict( CBaseEntity *pEnt );
	virtual CBaseEntity*	EdictToBaseEntity( edict_t *pEdict );
	virtual void			CheckTransmit( CCheckTransmitInfo *pInfo, const unsigned short *pEdictIndices, int nEdicts );
	virtual void			PrepareForFullUpdate( edict_t *pEdict );
	virtual void			PreparePVSInfo_Parallel( const unsigned short *pEdictIndices, int nEdicts, volatile uint32 *pCounter );
};
EXPOSE_SINGLE_INTERFACE(CServerGameEnts, IServerGameEnts, INTERFACEVERSION_SERVERGAMEENTS);

//-----------------------------------------------------------------------------
// Purpose: Marks entities as touching
// Input  : *e1 - 
//			*e2 - 
//-----------------------------------------------------------------------------
void CServerGameEnts::MarkEntitiesAsTouching( edict_t *e1, edict_t *e2 )
{
	CBaseEntity *entity = GetContainingEntity( e1 );
	CBaseEntity *entityTouched = GetContainingEntity( e2 );
	if ( entity && entityTouched )
	{
		// HACKHACK: UNDONE: Pass in the trace here??!?!?
		trace_t tr;
		UTIL_ClearTrace( tr );
		tr.endpos = (entity->GetAbsOrigin() + entityTouched->GetAbsOrigin()) * 0.5;
		entity->PhysicsMarkEntitiesAsTouching( entityTouched, tr );
	}
}

void CServerGameEnts::FreeContainingEntity( edict_t *e )
{
	::FreeContainingEntity(e);
}

edict_t* CServerGameEnts::BaseEntityToEdict( CBaseEntity *pEnt )
{
	if ( pEnt )
		return pEnt->edict();
	else
		return NULL;
}

CBaseEntity* CServerGameEnts::EdictToBaseEntity( edict_t *pEdict )
{
	if ( pEdict )
		return CBaseEntity::Instance( pEdict );
	else
		return NULL;
}


/* Yuck.. ideally this would be in CServerNetworkProperty's header, but it requires CBaseEntity and
// inlining it gives a nice speedup.
inline void CServerNetworkProperty::CheckTransmit( CCheckTransmitInfo *pInfo )
{
	// If we have a transmit proxy, let it hook our ShouldTransmit return value.
	if ( m_pTransmitProxy )
	{
		nShouldTransmit = m_pTransmitProxy->ShouldTransmit( pInfo, nShouldTransmit );
	}

	if ( m_pOuter->ShouldTransmit( pInfo ) )
	{
		m_pOuter->SetTransmit( pInfo );
	}
} */

class CRecomputePVSInfoIterator
{
	const unsigned short *m_pEdictIndices;
	edict_t *m_pBaseEdict;
public:
	CRecomputePVSInfoIterator( const unsigned short *pEdictIndices ) :
		m_pEdictIndices( pEdictIndices )
	{
		m_pBaseEdict = gpGlobals->pEdicts;
	}

	void ProcessEdict( uint i )
	{
		int iEdict = m_pEdictIndices[ i ];
		edict_t *pEdict = &m_pBaseEdict[ iEdict ];
		int nFlags = pEdict->m_fStateFlags;
		if ( nFlags & ( FL_EDICT_DONTSEND | FL_EDICT_ALWAYS ) )
			return;
		if ( !( nFlags & FL_EDICT_PVSCHECK ) )
			return;
		CServerNetworkProperty *netProp = static_cast< CServerNetworkProperty* >( pEdict->GetNetworkable() );
		netProp->RecomputePVSInformation(); // this will temporarily lock the edict in this thread; another thread may run far ahead sometimes and attempt to lock it, too, which may cause ThreadSleep() to be called and that thread will stall for up to 1ms or more. But it shouldn't happen often.
	}
};

void CServerGameEnts::PreparePVSInfo_Parallel( const unsigned short *pEdictIndices, int nEdicts, volatile uint32 *pCounter )
{
	CRecomputePVSInfoIterator iterator( pEdictIndices );
	InterlockedIterate( pCounter, nEdicts, &iterator, &CRecomputePVSInfoIterator::ProcessEdict );
}

void CServerGameEnts::CheckTransmit( CCheckTransmitInfo *pInfo, const unsigned short *pEdictIndices, int nEdicts )
{
	// NOTE: for speed's sake, this assumes that all networkables are CBaseEntities and that the edict list
	// is consecutive in memory. If either of these things change, then this routine needs to change, but
	// ideally we won't be calling any virtual from this routine. This speedy routine was added as an
	// optimization which would be nice to keep.
	edict_t *pBaseEdict = gpGlobals->pEdicts;

	// get recipient player's skybox:
	CBaseEntity *pRecipientEntity = CBaseEntity::Instance( pInfo->m_pClientEnt );
	int recipientIndex = ENTINDEX(pInfo->m_pClientEnt);

	Assert( pRecipientEntity && pRecipientEntity->IsPlayer() );
	if ( !pRecipientEntity )
		return;
	
	MDLCACHE_CRITICAL_SECTION();
	CBasePlayer *pRecipientPlayer = static_cast<CBasePlayer*>( pRecipientEntity );
	const int skyBoxArea = pRecipientPlayer->m_Local.m_skybox3d.area;
	int nSteadySlotsAvail = pRecipientPlayer->GetAvailableSteadyStateSlots();
	bool bSteadyStateEnabled = ent_steadystate_enable.GetBool();
	if ( !bSteadyStateEnabled )
		nSteadySlotsAvail = 0;

	float steadyStateChangeTime = gpGlobals->curtime - ent_steadystate_delay.GetFloat();
#ifndef _X360
	const bool bIsHLTV = pRecipientPlayer->IsHLTV();

	// m_pTransmitAlways must be set if HLTV client
	Assert( bIsHLTV == ( pInfo->m_pTransmitAlways != NULL) );
#endif

	// Spatial state is shared across recipients, but permission never is.
	// Snapshot after simulation, at the first transmit callback of this tick.
	ShadowMapTransmit_BeginTick();
	bool bShadowTransmitChecked = false;

	for ( int i=0; i < nEdicts; i++ )
	{
		int iEdict = pEdictIndices[i];
#if _X360
		if ( i < nEdicts-1 )
		{
			PREFETCH360(&pBaseEdict[pEdictIndices[i+1]],0);
		}
#endif

		edict_t *pEdict = &pBaseEdict[iEdict];
		int nFlags = pEdict->m_fStateFlags & (FL_EDICT_DONTSEND|FL_EDICT_ALWAYS|FL_EDICT_PVSCHECK|FL_EDICT_FULLCHECK);

		// entity needs no transmit
		if ( nFlags & FL_EDICT_DONTSEND )
			continue;
		PREFETCH360(pEdict->GetUnknown(),0);

		// entity is already marked for sending
		if ( pInfo->m_pTransmitEdict->Get( iEdict ) )
			continue;
		
		if ( nFlags & FL_EDICT_ALWAYS )
		{
			// FIXME: Hey! Shouldn't this be using SetTransmit so as 
			// to also force network down dependent entities?
			while ( true )
			{
				// mark entity for sending
				pInfo->m_pTransmitEdict->Set( iEdict );
	
#ifndef _X360
				if ( bIsHLTV )
				{
					pInfo->m_pTransmitAlways->Set( iEdict );
				}
#endif	
				CServerNetworkProperty *pEnt = static_cast<CServerNetworkProperty*>( pEdict->GetNetworkable() );
				if ( !pEnt )
					break;

				CServerNetworkProperty *pParent = pEnt->GetNetworkParent();
				if ( !pParent )
					break;

				pEdict = pParent->edict();
				iEdict = pParent->entindex();
			}
			continue;
		}

		// FIXME: Would like to remove all dependencies
		CBaseEntity *pEnt = ( CBaseEntity * )pEdict->GetUnknown();
		Assert( dynamic_cast< CBaseEntity* >( pEdict->GetUnknown() ) == pEnt );

		if ( pEnt->IsPlayer() )
		{
			pRecipientPlayer->SetPlayerInPVS( pEnt->entindex(), false );
		}

		if ( nFlags == FL_EDICT_FULLCHECK )
		{
			// do a full ShouldTransmit() check, may return FL_EDICT_CHECKPVS
			nFlags = pEnt->ShouldTransmit( pInfo );

			Assert( !(nFlags & FL_EDICT_FULLCHECK) );

			if ( nFlags & FL_EDICT_ALWAYS )
			{
				pEnt->SetTransmit( pInfo, true );

				if ( pEnt->IsPlayer() )
				{
					pRecipientPlayer->SetPlayerInPVS( pEnt->entindex(), true );
				}
				continue;
			}
		}

		// don't send this entity
		if ( !( nFlags & FL_EDICT_PVSCHECK ) )
			continue;

		// At this join the ordinary FULLCHECK / ShouldTransmit semantic rejections are complete; only spatial
		// (PVS/area) culling remains. The batch also repeats those semantic checks for candidates absent from the
		// engine list and validates every required network ancestor.
		if ( !bShadowTransmitChecked && ShadowMapTransmit_Ready() )
		{
			ShadowMapTransmit_CheckTransmit( pInfo, pEdictIndices, nEdicts );
			bShadowTransmitChecked = true;
		}
		if ( bShadowTransmitChecked && pInfo->m_pTransmitEdict->Get( iEdict ) )
			continue;

		// If the ent is PVS-only, but is in a steady state, force continous send w/o doing expensive checks
		if ( bSteadyStateEnabled )
		{
			if ( nSteadySlotsAvail > 0 )
			{
				if ( pEnt->BecomeSteadyStateForPlayer( pRecipientPlayer, recipientIndex, steadyStateChangeTime ) )
				{
					--nSteadySlotsAvail;
					pRecipientPlayer->OnEntitySteadyStateStart();
				}
			}

			if ( pEnt->IsSteadyStateForPlayer(recipientIndex) )
			{
				pEnt->SetTransmit( pInfo, true );
				continue;
			}	
		}

		CServerNetworkProperty *netProp = static_cast<CServerNetworkProperty*>( pEdict->GetNetworkable() );

#ifndef _X360
		if ( bIsHLTV )
		{
			// for the HLTV we don't cull against PVS
			if ( netProp->AreaNum() == skyBoxArea )
			{
				pEnt->SetTransmit( pInfo, true );
			}
			else
			{
				pEnt->SetTransmit( pInfo, false );
			}
			continue;
		}
#endif

		// Always send entities in the player's 3d skybox.
		// Sidenote: call of AreaNum() ensures that PVS data is up to date for this entity
		bool bSameAreaAsSky = netProp->AreaNum() == skyBoxArea;
		if ( bSameAreaAsSky )
		{
			pEnt->SetTransmit( pInfo, true );

			if ( pEnt->IsPlayer() )
			{
				pRecipientPlayer->SetPlayerInPVS( pEnt->entindex(), true );
			}
			continue;
		}

		bool bInPVS = netProp->IsInPVS( pInfo );
		if ( bInPVS || sv_force_transmit_ents.GetBool() )
		{
			// only send if entity is in PVS
			pEnt->SetTransmit( pInfo, false );
			if ( pEnt->IsPlayer() )
			{
				pRecipientPlayer->SetPlayerInPVS( pEnt->entindex(), true );
			}
			continue;
		}

		// If the entity is marked "check PVS" but it's in hierarchy, walk up the hierarchy looking for the
		//  for any parent which is also in the PVS.  If none are found, then we don't need to worry about sending ourself
		CBaseEntity *orig = pEnt;
		CServerNetworkProperty *check = netProp->GetNetworkParent();

		// BUG BUG:  I think it might be better to build up a list of edict indices which "depend" on other answers and then
		// resolve them in a second pass.  Not sure what happens if an entity has two parents who both request PVS check?
        while ( check )
		{
			int checkIndex = check->entindex();

			// Parent already being sent
			if ( pInfo->m_pTransmitEdict->Get( checkIndex ) )
			{
				orig->SetTransmit( pInfo, true );
				if ( orig->IsPlayer() )
				{
					pRecipientPlayer->SetPlayerInPVS( orig->entindex(), true );
				}
				break;
			}

			edict_t *checkEdict = check->edict();
			int checkFlags = checkEdict->m_fStateFlags & (FL_EDICT_DONTSEND|FL_EDICT_ALWAYS|FL_EDICT_PVSCHECK|FL_EDICT_FULLCHECK);
			if ( checkFlags & FL_EDICT_DONTSEND )
				break;

			if ( checkFlags & FL_EDICT_ALWAYS )
			{
				orig->SetTransmit( pInfo, true );
				if ( orig->IsPlayer() )
				{
					pRecipientPlayer->SetPlayerInPVS( orig->entindex(), true );
				}
				break;
			}

			if ( checkFlags == FL_EDICT_FULLCHECK )
			{
				// do a full ShouldTransmit() check, may return FL_EDICT_CHECKPVS
				CBaseEntity *pCheckEntity = check->GetBaseEntity();
				nFlags = pCheckEntity->ShouldTransmit( pInfo );
				Assert( !(nFlags & FL_EDICT_FULLCHECK) );
				if ( nFlags & FL_EDICT_ALWAYS )
				{
					pCheckEntity->SetTransmit( pInfo, true );
					orig->SetTransmit( pInfo, true );
					if ( orig->IsPlayer() )
					{
						pRecipientPlayer->SetPlayerInPVS( orig->entindex(), true );
					}
				}
				break;
			}

			if ( checkFlags & FL_EDICT_PVSCHECK )
			{
				// Check pvs
				check->RecomputePVSInformation();
				bool bMoveParentInPVS = check->IsInPVS( pInfo );
				if ( bMoveParentInPVS )
				{
					orig->SetTransmit( pInfo, true );
					if ( orig->IsPlayer() )
					{
						pRecipientPlayer->SetPlayerInPVS( orig->entindex(), true );
					}
					break;
				}
			}

			// Continue up chain just in case the parent itself has a parent that's in the PVS...
			check = check->GetNetworkParent();
		}
	}

	// A wholly rejected/empty callback may still omit public eligible entities.
	// The helper independently enforces recipient semantics for the full set.
	if ( !bShadowTransmitChecked )
		ShadowMapTransmit_CheckTransmit( pInfo, pEdictIndices, nEdicts );

//	Msg("A:%i, N:%i, F: %i, P: %i\n", always, dontSend, fullCheck, PVS );
}

//-----------------------------------------------------------------------------
// Purpose: called before a full update, so the server can flush any custom PVS info, etc
//-----------------------------------------------------------------------------
void CServerGameEnts::PrepareForFullUpdate( edict_t *pEdict )
{
	CBaseEntity *pEntity = CBaseEntity::Instance( pEdict );

	Assert( pEntity && pEntity->IsPlayer() );

	if ( !pEntity )
		return;

	CBasePlayer *pPlayer = static_cast<CBasePlayer*>( pEntity );
	pPlayer->PrepareForFullUpdate();
}


CServerGameClients g_ServerGameClients;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR(CServerGameClients, IServerGameClients, INTERFACEVERSION_SERVERGAMECLIENTS, g_ServerGameClients );


//-----------------------------------------------------------------------------
// Purpose: called when a player tries to connect to the server
// Input  : *pEdict - the new player
//			char *pszName - the players name
//			char *pszAddress - the IP address of the player
//			reject - output - fill in with the reason why
//			maxrejectlen -- sizeof output buffer
//			the player was not allowed to connect.
// Output : Returns TRUE if player is allowed to join, FALSE if connection is denied.
//-----------------------------------------------------------------------------
bool CServerGameClients::ClientConnect( edict_t *pEdict, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen )
{	
	auto original = [&]()
	{
	return g_pGameRules->ClientConnected( pEdict, pszName, pszAddress, reject, maxrejectlen );
	};
	return s_GamePoints.m_ClientConnect.Invoke( original, pEdict, pszName, pszAddress, reject, maxrejectlen );
}

//-----------------------------------------------------------------------------
// Purpose: Called when a player is fully active (i.e. ready to receive messages)
// Input  : *pEntity - the player
//-----------------------------------------------------------------------------
void CServerGameClients::ClientActive( edict_t *pEdict, bool bLoadGame )
{
	MDLCACHE_CRITICAL_SECTION();
	
	::ClientActive( pEdict, bLoadGame );

	// If we just loaded from a save file, call OnRestore on valid entities
	EndRestoreEntities();

	if ( gpGlobals->eLoadType != MapLoad_LoadGame )
	{
		// notify all entities that the player is now in the game
		for ( CBaseEntity *pEntity = gEntList.FirstEnt(); pEntity != NULL; pEntity = gEntList.NextEnt(pEntity) )
		{
			pEntity->PostClientActive();
		}
	}

	// Tell the sound controller to check looping sounds
	CBasePlayer *pPlayer = ( CBasePlayer * )CBaseEntity::Instance( pEdict );
	CSoundEnvelopeController::GetController().CheckLoopingSoundsForPlayer( pPlayer );
	SceneManager_ClientActive( pPlayer );
}

//-----------------------------------------------------------------------------
// Purpose: called when a player disconnects from a server
// Input  : *pEdict - the player
//-----------------------------------------------------------------------------
void CServerGameClients::ClientDisconnect( edict_t *pEdict )
{
	auto original = [&]()
	{
	extern bool	g_fGameOver;

	CBasePlayer *player = ( CBasePlayer * )CBaseEntity::Instance( pEdict );
	if ( player )
	{
		if ( !g_fGameOver )
		{
			player->SetMaxSpeed( 0.0f );

			CSound *pSound;
			pSound = CSoundEnt::SoundPointerForIndex( CSoundEnt::ClientSoundIndex( pEdict ) );
			{
				// since this client isn't around to think anymore, reset their sound. 
				if ( pSound )
				{
					pSound->Reset();
				}
			}

		// since the edict doesn't get deleted, fix it so it doesn't interfere.
			player->RemoveFlag( FL_AIMTARGET ); // don't attract autoaim
			player->AddFlag( FL_DONTTOUCH );	// stop it touching anything
			player->AddFlag( FL_NOTARGET );	// stop NPCs noticing it
			player->AddSolidFlags( FSOLID_NOT_SOLID );		// nonsolid

			if ( g_pGameRules )
			{
				g_pGameRules->ClientDisconnected( pEdict );
				gamestats->Event_PlayerDisconnected( player );
			}
		}

		// Make sure all Untouch()'s are called for this client leaving
		CBaseEntity::PhysicsRemoveTouchedList( player );
		CBaseEntity::PhysicsRemoveGroundList( player );

#if !defined( NO_ENTITY_PREDICTION )
		// Make sure anything we "own" is simulated by the server from now on
		player->ClearPlayerSimulationList();
#endif
	}
	};
	return s_GamePoints.m_ClientDisconnect.Invoke( original, pEdict );
}

void CServerGameClients::ClientPutInServer( edict_t *pEntity, const char *playername )
{
	auto original = [&]()
	{
	if ( g_pClientPutInServerOverride )
		g_pClientPutInServerOverride( pEntity, playername );
	else
		::ClientPutInServer( pEntity, playername );

	CBasePlayer *pPlayer = ToBasePlayer( GetContainingEntity( pEntity ) );
	if ( pPlayer )
	{
		bool bIsSplitScreenPlayer = engine->IsSplitScreenPlayer( pPlayer->entindex() );
		CBasePlayer *pAttachedTo = NULL;
		if ( bIsSplitScreenPlayer )
		{
			pAttachedTo = (CBasePlayer *)::GetContainingEntity( engine->GetSplitScreenPlayerAttachToEdict( pPlayer->entindex() ) );
		}

		pPlayer->SetSplitScreenPlayer( bIsSplitScreenPlayer, pAttachedTo );
	}
	};
	return s_GamePoints.m_ClientPutInServer.Invoke( original, pEntity, playername );
}

void CServerGameClients::ClientCommand( edict_t *pEntity, const CCommand &args )
{
	const CCommand *pArgs = &args;
	auto original = [&]()
	{
		CBasePlayer *pPlayer = ToBasePlayer( GetContainingEntity( pEntity ) );
		::ClientCommand( pPlayer, *pArgs );
	};
	s_GamePoints.m_ClientCommand.Invoke( original, pEntity, pArgs );
}

//-----------------------------------------------------------------------------
// Purpose: called after the player changes userinfo - gives dll a chance to modify 
//			it before it gets sent into the rest of the engine->
// Input  : *pEdict - the player
//			*infobuffer - their infobuffer
//-----------------------------------------------------------------------------
void CServerGameClients::ClientSettingsChanged( edict_t *pEdict )
{
	auto original = [&]()
	{
	// Is the client spawned yet?
	if ( !pEdict->GetUnknown() )
		return;

	CBasePlayer *player = ( CBasePlayer * )CBaseEntity::Instance( pEdict );
	
	if ( !player )
		return;

#define QUICKGETCVARVALUE(v) (engine->GetClientConVarValue( player->entindex(), v ))

	// get network setting for prediction & lag compensation
	
	// Unfortunately, we have to duplicate the code in cdll_bounded_cvars.cpp here because the client
	// doesn't send the virtualized value up (because it has no way to know when the virtualized value
	// changes). Possible todo: put the responsibility on the bounded cvar to notify the engine when
	// its virtualized value has changed.		
	
	player->m_nUpdateRate = Q_atoi( QUICKGETCVARVALUE("cl_updaterate") );
	static const ConVar *pMinUpdateRate = g_pCVar->FindVar( "sv_minupdaterate" );
	static const ConVar *pMaxUpdateRate = g_pCVar->FindVar( "sv_maxupdaterate" );
	if ( pMinUpdateRate && pMaxUpdateRate )
		player->m_nUpdateRate = (int)clamp( player->m_nUpdateRate, pMinUpdateRate->GetFloat(), pMaxUpdateRate->GetFloat() );

	bool useInterpolation = Q_atoi( QUICKGETCVARVALUE("cl_interpolate") ) != 0;
	if ( useInterpolation )
	{
		float flLerpRatio = Q_atof( QUICKGETCVARVALUE("cl_interp_ratio") );
		if ( flLerpRatio == 0 )
			flLerpRatio = 1.0f;
		float flLerpAmount = Q_atof( QUICKGETCVARVALUE("cl_interp") );

		static const ConVar *pMin = g_pCVar->FindVar( "sv_client_min_interp_ratio" );
		static const ConVar *pMax = g_pCVar->FindVar( "sv_client_max_interp_ratio" );
		if ( pMin && pMax && pMin->GetFloat() != -1 )
		{
			flLerpRatio = clamp( flLerpRatio, pMin->GetFloat(), pMax->GetFloat() );
		}
		else
		{
			if ( flLerpRatio == 0 )
				flLerpRatio = 1.0f;
		}
		// #define FIXME_INTERP_RATIO
		player->m_fLerpTime = MAX( flLerpAmount, flLerpRatio / player->m_nUpdateRate );
	}
	else
	{
		player->m_fLerpTime = 0.0f;
	}
	
#if !defined( NO_ENTITY_PREDICTION )
	bool usePrediction = Q_atoi( QUICKGETCVARVALUE("cl_predict")) != 0;

	if ( usePrediction )
	{
		player->m_bPredictWeapons  = Q_atoi( QUICKGETCVARVALUE("cl_predictweapons")) != 0;
		player->m_bLagCompensation = Q_atoi( QUICKGETCVARVALUE("cl_lagcompensation")) != 0;
	}
	else
#endif
	{
		player->m_bPredictWeapons  = false;
		player->m_bLagCompensation = false;
	}
	

#undef QUICKGETCVARVALUE

	g_pGameRules->ClientSettingsChanged( player );
	};
	return s_GamePoints.m_ClientSettingsChanged.Invoke( original, pEdict );
}


#ifdef PORTAL
//-----------------------------------------------------------------------------
// Purpose: Runs CFuncAreaPortalBase::UpdateVisibility on each portal
// Input  : pAreaPortal - The Area portal to test for visibility from portals
// Output : int - 1 if any portal needs this area portal open, 0 otherwise.
//-----------------------------------------------------------------------------
int TestAreaPortalVisibilityThroughPortals ( CFuncAreaPortalBase* pAreaPortal, edict_t *pViewEntity, unsigned char *pvs, int pvssize  )
{
	int iPortalCount = CProp_Portal_Shared::AllPortals.Count();
	if( iPortalCount == 0 )
		return 0;

	CProp_Portal **pPortals = CProp_Portal_Shared::AllPortals.Base();

	for ( int i = 0; i != iPortalCount; ++i )
	{
		CProp_Portal* pLocalPortal = pPortals[ i ];
		if ( pLocalPortal && pLocalPortal->m_bActivated )
		{
			CProp_Portal* pRemotePortal = pLocalPortal->m_hLinkedPortal.Get();

			// Make sure this portal's linked portal is in the PVS before we add what it can see
			if ( pRemotePortal && pRemotePortal->m_bActivated && pRemotePortal->NetworkProp() && 
				pRemotePortal->NetworkProp()->IsInPVS( pViewEntity, pvs, pvssize ) )
			{
				bool bIsOpenOnClient = true;
				float fovDistanceAdjustFactor = 1.0f;
				Vector portalOrg = pLocalPortal->GetAbsOrigin();
				int iPortalNeedsThisPortalOpen = pAreaPortal->UpdateVisibility( portalOrg, fovDistanceAdjustFactor, bIsOpenOnClient );

				// Stop checking on success, this portal needs to be open
				if ( iPortalNeedsThisPortalOpen )
				{
					return iPortalNeedsThisPortalOpen;
				}
			}
		}
	}
	
	return 0;
}
#endif

//-----------------------------------------------------------------------------
// Purpose: A client can have a separate "view entity" indicating that his/her view should depend on the origin of that
//  view entity.  If that's the case, then pViewEntity will be non-NULL and will be used.  Otherwise, the current
//  entity's origin is used.  Either is offset by the m_vecViewOffset to get the eye position.
// From the eye position, we set up the PAS and PVS to use for filtering network messages to the client.  At this point, we could
//  override the actual PAS or PVS values, or use a different origin.
// NOTE:  Do not cache the values of pas and pvs, as they depend on reusable memory in the engine, they are only good for this one frame
// Input  : *pViewEntity - 
//			*pClient - 
//			**pvs - 
//			**pas - 
//-----------------------------------------------------------------------------
void CServerGameClients::ClientSetupVisibility( EnginePVSContext_t *pEnginePVSContext, edict_t *pViewEntity, edict_t *pClient, unsigned char *pvs, int pvssize )
{
	Vector org;

	// Reset the PVS!!!
	engine->ResetPVS( pEnginePVSContext, pvs, pvssize );

	g_pToolFrameworkServer->PreSetupVisibility();

	// Find the client's PVS
	CBaseEntity *pVE = NULL;
	if ( pViewEntity )
	{
		pVE = GetContainingEntity( pViewEntity );
		// If we have a viewentity, it overrides the player's origin
		if ( pVE )
		{
			org = pVE->EyePosition();
			engine->AddOriginToPVS( pEnginePVSContext, org );
		}
	}

	float fovDistanceAdjustFactor = 1;

	CUtlVector< Vector > areaPortalOrigins;

	CBasePlayer *pPlayer = ( CBasePlayer * )GetContainingEntity( pClient );
	if ( pPlayer )
	{
		if ( !pVE )
		{
			org = pPlayer->EyePosition();
		}
		pPlayer->SetupVisibility( pEnginePVSContext, pVE, pvs, pvssize );
		UTIL_SetClientVisibilityPVS( pClient, pvs, pvssize );
		fovDistanceAdjustFactor = pPlayer->GetFOVDistanceAdjustFactorForNetworking();

		areaPortalOrigins.AddToTail( org );

		// Merge in areaportal "window" states from from split screen players by passing in the extra PVS origins!!!
		for ( int i = 1; i < MAX_SPLITSCREEN_PLAYERS; ++i )
		{
			CBasePlayer *pl = (CBasePlayer *)ToBasePlayer( GetContainingEntity( engine->GetSplitScreenPlayerForEdict( pPlayer->entindex(), i ) ) );
			if ( !pl )
				continue;
			org = pl->EyePosition();
			areaPortalOrigins.AddToTail( org );
		}
	}
	else
	{
		Warning( "ClientSetupVisibility: No entity for edict!\n" );
		areaPortalOrigins.AddToTail( org );
	}

	unsigned char portalBits[MAX_AREA_PORTAL_STATE_BYTES];
	memset( portalBits, 0, sizeof( portalBits ) );
	
	int portalNums[512];
	bool isOpen[512];
	int iOutPortal = 0;

	for( unsigned short i = g_AreaPortals.Head(); i != g_AreaPortals.InvalidIndex(); i = g_AreaPortals.Next(i) )
	{
		CFuncAreaPortalBase *pCur = g_AreaPortals[i];

		bool bIsOpenOnClient = true;
		
		// Update our array of which portals are open and flush it if necessary.		
		portalNums[iOutPortal] = pCur->m_portalNumber;
		isOpen[iOutPortal] = pCur->UpdateVisibility( pEnginePVSContext, areaPortalOrigins, fovDistanceAdjustFactor, bIsOpenOnClient );

#ifdef PORTAL
		// If the client doesn't need this open, test if portals might need this area portal open
		if ( isOpen[iOutPortal] == 0 )
		{
			isOpen[iOutPortal] = TestAreaPortalVisibilityThroughPortals( pCur, pViewEntity, pvs, pvssize );
		}
#endif

		++iOutPortal;
		if ( iOutPortal >= ARRAYSIZE( portalNums ) )
		{
			engine->SetAreaPortalStates( pEnginePVSContext, portalNums, isOpen, iOutPortal );
			iOutPortal = 0;
		}

		// Version 0 portals (ie: shipping Half-Life 2 era) are always treated as open
		// for purposes of the m_chAreaPortalBits array on the client.
		if ( pCur->m_iPortalVersion == 0 )
			bIsOpenOnClient = true;

		if ( bIsOpenOnClient )
		{
			if ( pCur->m_portalNumber < 0 )
				continue;
			else if ( pCur->m_portalNumber >= sizeof( portalBits ) * 8 )
				Error( "ClientSetupVisibility: portal number (%d) too large", pCur->m_portalNumber );
			else
				portalBits[pCur->m_portalNumber >> 3] |= (1 << (pCur->m_portalNumber & 7));
		}	
	}

	// Flush the remaining areaportal states.
	engine->SetAreaPortalStates( pEnginePVSContext, portalNums, isOpen, iOutPortal );

	// Update the area bits that get sent to the client.
	Assert( pPlayer );
	if ( pPlayer )
	{
		pPlayer->m_Local.UpdateAreaBits( pEnginePVSContext, pPlayer, portalBits );
	}

#ifdef PORTAL 
	// *After* the player's view has updated its area bits, add on any other areas seen by portals
	CPortal_Player* pPortalPlayer = dynamic_cast<CPortal_Player*>( pPlayer );
	if ( pPortalPlayer )
	{
		pPortalPlayer->UpdatePortalViewAreaBits( pvs, pvssize );
	}
#endif //PORTAL
}




//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *player - 
//			*buf - 
//			numcmds - 
//			totalcmds - 
//			dropped_packets - 
//			ignore - 
//			paused - 
// Output : float
//-----------------------------------------------------------------------------
#define CMD_MAXBACKUP 64

float CServerGameClients::ProcessUsercmds( edict_t *player, bf_read *buf, int numcmds, int totalcmds,
	int dropped_packets, bool ignore, bool paused )
{
	int				i;
	CUserCmd		*from, *to;

	// We track last three command in case we drop some 
	//  packets but get them back.
	CUserCmd cmds[ CMD_MAXBACKUP ];  

	CUserCmd		cmdNull;  // For delta compression
	
	Assert( numcmds >= 0 );
	Assert( ( totalcmds - numcmds ) >= 0 );

	CBasePlayer *pPlayer = NULL;
	CBaseEntity *pEnt = CBaseEntity::Instance(player);
	if ( pEnt && pEnt->IsPlayer() )
	{
		pPlayer = static_cast< CBasePlayer * >( pEnt );
	}
	// Too many commands?
	if ( totalcmds < 0 || totalcmds >= ( CMD_MAXBACKUP - 1 ) )
	{
		const char *name = "unknown";
		if ( pPlayer )
		{
			name = pPlayer->GetPlayerName();
		}

		Msg("CBasePlayer::ProcessUsercmds: too many cmds %i sent for player %s\n", totalcmds, name );
		// FIXME:  Need a way to drop the client from here
		//SV_DropClient ( host_client, false, "CMD_MAXBACKUP hit" );
		buf->SetOverflowFlag();
		return 0.0f;
	}

	// Initialize for reading delta compressed usercmds
	cmdNull.Reset();
	from = &cmdNull;
	for ( i = totalcmds - 1; i >= 0; i-- )
	{
		to = &cmds[ i ];
		ReadUsercmd( buf, to, from );
		from = to;
	}

	// Client not fully connected or server has gone inactive  or is paused, just ignore
	if ( ignore || !pPlayer )
	{
		return 0.0f;
	}

	MDLCACHE_CRITICAL_SECTION();
	pPlayer->ProcessUsercmds( cmds, numcmds, totalcmds, dropped_packets, paused );

	return TICK_INTERVAL;
}


void CServerGameClients::PostClientMessagesSent( void )
{
	VPROF("CServerGameClients::PostClient");
	gEntList.PostClientMessagesSent();
}

// Sets the client index for the client who typed the command into his/her console
void CServerGameClients::SetCommandClient( int index )
{
	auto original = [&]() { g_nCommandClientIndex = index; };
	s_GamePoints.m_SetCommandClient.Invoke( original, index );
}

int	CServerGameClients::GetReplayDelay( edict_t *pEdict, int &entity )
{
	CBasePlayer *pPlayer = ( CBasePlayer * )CBaseEntity::Instance( pEdict );

	if ( !pPlayer )
		return 0;

	entity = pPlayer->GetReplayEntity();

	return pPlayer->GetDelayTicks();
}


//-----------------------------------------------------------------------------
// The client's userinfo data lump has changed
//-----------------------------------------------------------------------------
void CServerGameClients::ClientEarPosition( edict_t *pEdict, Vector *pEarOrigin )
{
	CBasePlayer *pPlayer = ( CBasePlayer * )CBaseEntity::Instance( pEdict );
	if (pPlayer)
	{
		*pEarOrigin = pPlayer->EarPosition();
	}
	else
	{
		// Shouldn't happen
		Assert(0);
		*pEarOrigin = vec3_origin;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *player - 
// Output : CPlayerState
//-----------------------------------------------------------------------------
CPlayerState *CServerGameClients::GetPlayerState( edict_t *player )
{
	// Is the client spawned yet?
	if ( !player || !player->GetUnknown() )
		return NULL;

	CBasePlayer *pBasePlayer = ( CBasePlayer * )CBaseEntity::Instance( player );
	if ( !pBasePlayer )
		return NULL;

	return &pBasePlayer->pl;
}

//-----------------------------------------------------------------------------
// Purpose: Anything this game .dll wants to add to the bug reporter text (e.g., the entity/model under the picker crosshair)
//  can be added here
// Input  : *buf - 
//			buflen - 
//-----------------------------------------------------------------------------
void CServerGameClients::GetBugReportInfo( char *buf, int buflen )
{
	recentNPCSpeech_t speech[ SPEECH_LIST_MAX_SOUNDS ];
	int  num;
	int  i;

	buf[ 0 ] = 0;

#if defined( TERROR )	
	// Dump survivor bot data into the debug report. Note: the buffer length, this may need to be increased (see bugreporter.cpp).
	// NOTE: This is pretty hacky putting it here, but it is temporary for finding bugs for CERT!  Move it to a cs_gameinterface.cpp file, etc...
	if ( debug_l4dverbose.GetBool() )
	{
		CTeam *pTeam = GetGlobalTeam( TEAM_SURVIVOR );
		if ( pTeam )
		{
			Q_snprintf( buf, buflen, "%s\nSurvivorBot Data\n", buf );

			int nPlayerCount = pTeam->GetNumPlayers();
			for ( int iPlayer = 0; iPlayer < nPlayerCount; ++iPlayer )
			{
				// Only want to print out bot player state.
				CTerrorPlayer *pPlayer = ToTerrorPlayer( pTeam->GetPlayer( iPlayer ) );
				if ( pPlayer && pPlayer->IsBot() )
				{
					SurvivorBot *pBot = dynamic_cast<SurvivorBot*>( pPlayer );
					if ( pBot )
					{
						SurvivorIntention *pIntention =	pBot->GetIntentionInterface();
						if ( pIntention )
						{
							// This is kind of hacky, but...
							Behavior<SurvivorBot> *pBehavior = dynamic_cast<Behavior<SurvivorBot>*>( pIntention->FirstContainedResponder() );
							if ( pBehavior )
							{ 
								Action<SurvivorBot> *pAction = dynamic_cast<Action<SurvivorBot>*>( pBehavior->FirstContainedResponder() );
								if ( pAction )
								{
									Vector vecPos = pPlayer->GetAbsOrigin();
									Q_snprintf( buf, buflen, "%s%s(%4.2f %4.2f %4.2f): %s", buf, pBot->GetDebugIdentifier(), vecPos.x, vecPos.y, vecPos.z, pAction->GetFullName() );
								}

								Behavior<SurvivorBot> *pLegs = dynamic_cast<Behavior<SurvivorBot>*>( pIntention->NextContainedResponder( pBehavior ) );
								if ( pLegs )
								{
									pAction = dynamic_cast<Action<SurvivorBot>*>( pLegs->FirstContainedResponder() );
									if ( pAction )
									{
										Q_snprintf( buf, buflen, "%s - %s\n", buf, pAction->GetFullName() );
									}
								}
							}
						}
					}
				}
			}

			Q_snprintf( buf, buflen, "%s\n", buf );
		}
	}
#endif

	if ( gpGlobals->maxClients == 1 )
	{
		CBaseEntity *ent = FindPickerEntity( UTIL_PlayerByIndex(1) );
		if ( ent )
		{
			Q_snprintf( buf, buflen, "Picker %i/%s - ent %s model %s\n",
				ent->entindex(),
				ent->GetClassname(),
				STRING( ent->GetEntityName() ),
				STRING(ent->GetModelName()) );
		}

		// get any sounds that were spoken by NPCs recently
		num = GetRecentNPCSpeech( speech );
		if ( num > 0 )
		{
			Q_snprintf( buf, buflen, "%sRecent NPC speech:\n", buf );
			for( i = 0; i < num; i++ )
			{
				Q_snprintf( buf, buflen, "%s   time: %6.3f   sound name: %s   scene: %s\n", buf, speech[ i ].time, speech[ i ].name, speech[ i ].sceneName );
			}
			Q_snprintf( buf, buflen, "%sCurrent time: %6.3f\n", buf, gpGlobals->curtime );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: TERROR: A player sent a voice packet
//-----------------------------------------------------------------------------
void CServerGameClients::ClientVoice( edict_t *pEdict )
{
	CBasePlayer *pPlayer = ( CBasePlayer * )CBaseEntity::Instance( pEdict );
	if (pPlayer)
	{
		pPlayer->OnVoiceTransmit();
	}
}

//-----------------------------------------------------------------------------
// Purpose: A user has had their network id setup and validated 
//-----------------------------------------------------------------------------
void CServerGameClients::NetworkIDValidated( const char *pszUserName, const char *pszNetworkID, CSteamID steamID )
{
}

int CServerGameClients::GetMaxSplitscreenPlayers()
{
	return MAX_SPLITSCREEN_PLAYERS;
}

int CServerGameClients::GetMaxHumanPlayers()
{
	if ( g_pGameRules )
	{
		return g_pGameRules->GetMaxHumanPlayers();
	}
	return -1;
}

//-----------------------------------------------------------------------------
class AddRecipientsToFilter
{
	CRecipientFilter *m_filter;

public:
	AddRecipientsToFilter( CRecipientFilter *filter )
	{
		m_filter = filter;
	}

	bool operator()( CBasePlayer *player )
	{
		m_filter->AddRecipient( player );
		return true;
	}
};

// The client has submitted a keyvalues command
void CServerGameClients::ClientCommandKeyValues( edict_t *pEntity, KeyValues *pKeyValues )
{
	auto original = [&]()
	{
	CBasePlayer *pPlayer = ( CBasePlayer * )CBaseEntity::Instance( pEntity );
	pPlayer;

	if ( !pKeyValues )
		return;

	char const *szCommand = pKeyValues->GetName();

	if ( FStrEq( szCommand, "avatarinfo" ) )
	{
		// Player is communicating team and avatar setting
		TheDirector->PlayerAvatarSet( pEntity, pKeyValues );
	}
	else if ( FStrEq( szCommand, "FreeWeekendUserEscaped" ) )
	{
		CRecipientFilter filter;
		AddRecipientsToFilter add( &filter );
		ForEachTerrorPlayer( add, true );

		UserMessageBegin( filter, "AchievementEvent" );
			WRITE_SHORT( ACHIEVEMENT_L4D_HELP_FREE_WEEKEND_PLAYER_SURVIVE );
		MessageEnd();
	}
	else if ( FStrEq( szCommand, "FreeChristmasUserEscaped" ) )
	{
		CRecipientFilter filter;
		AddRecipientsToFilter add( &filter );
		ForEachTerrorPlayer( add, true );

		UserMessageBegin( filter, "AchievementEvent" );
		WRITE_SHORT( ACHIEVEMENT_L4D_HELP_FREE_CHRISTMAS_PLAYER_SURVIVE );
		MessageEnd();
	}
	};
	return s_GamePoints.m_ClientCommandKeyValues.Invoke( original, pEntity, pKeyValues );
}

void CServerGameClients::ClientFullyConnect( edict_t *pEdict )
{
	// 2019's ::ClientFullyConnect (game/server/cstrike15/cs_client.cpp) runs its CS:GO
	// auth-complete stage; L4D2 completes the connection in ClientPutInServer/ClientActive.
}

bool CServerGameClients::ClientReplayEvent( edict_t *pEntity, const ClientReplayEventParams_t &params )
{
	return false;	// replay is off
}

const char *CServerGameClients::ClientNameHandler( uint64 xuid, const char *pchName )
{
	return pchName;	// account not resolved here, use whatever name they provided
}

void CServerGameClients::ClientSvcUserMessage( edict_t *pEntity, int nType, int nPassthrough, uint32 cbSize, const void *pvBuffer )
{
	// 2019 parses CS:GO protobuf user messages here; L4D2 has none of those message types.
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static bf_write *g_pMsgBuffer = NULL;

void EntityMessageBegin( CBaseEntity * entity, bool reliable /*= false*/ ) 
{
	Assert( !g_pMsgBuffer );

	Assert ( entity );

	g_pMsgBuffer = engine->EntityMessageBegin( entity->entindex(), entity->GetServerClass(), reliable );
}

void UserMessageBegin( IRecipientFilter& filter, const char *messagename )
{
	Assert( !g_pMsgBuffer );

	Assert( messagename );

	int msg_type = usermessages->LookupUserMessage( messagename );
	
	if ( msg_type == -1 )
	{
		Error( "UserMessageBegin:  Unregistered message '%s'\n", messagename );
	}

	g_pMsgBuffer = engine->UserMessageBegin( &filter, msg_type, messagename );
}

void MessageEnd( void )
{
	Assert( g_pMsgBuffer );

	engine->MessageEnd();

	g_pMsgBuffer = NULL;
}

void MessageWriteByte( int iValue)
{
	if (!g_pMsgBuffer)
		Error( "WRITE_BYTE called with no active message\n" );

	g_pMsgBuffer->WriteByte( iValue );
}

void MessageWriteChar( int iValue)
{
	if (!g_pMsgBuffer)
		Error( "WRITE_CHAR called with no active message\n" );

	g_pMsgBuffer->WriteChar( iValue );
}

void MessageWriteShort( int iValue)
{
	if (!g_pMsgBuffer)
		Error( "WRITE_SHORT called with no active message\n" );

	g_pMsgBuffer->WriteShort( iValue );
}

void MessageWriteWord( int iValue )
{
	if (!g_pMsgBuffer)
		Error( "WRITE_WORD called with no active message\n" );

	g_pMsgBuffer->WriteWord( iValue );
}

void MessageWriteLong( int iValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteLong called with no active message\n" );

	g_pMsgBuffer->WriteLong( iValue );
}

void MessageWriteFloat( float flValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteFloat called with no active message\n" );

	g_pMsgBuffer->WriteFloat( flValue );
}

void MessageWriteAngle( float flValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteAngle called with no active message\n" );

	g_pMsgBuffer->WriteBitAngle( flValue, 8 );
}

void MessageWriteCoord( float flValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteCoord called with no active message\n" );

	g_pMsgBuffer->WriteBitCoord( flValue );
}

void MessageWriteVec3Coord( const Vector& rgflValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteVec3Coord called with no active message\n" );

	g_pMsgBuffer->WriteBitVec3Coord( rgflValue );
}

void MessageWriteVec3Normal( const Vector& rgflValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteVec3Normal called with no active message\n" );

	g_pMsgBuffer->WriteBitVec3Normal( rgflValue );
}

void MessageWriteBitVecIntegral( const Vector& vecValue )
{
	if (!g_pMsgBuffer)
		Error( "MessageWriteBitVecIntegral called with no active message\n" );

	for ( int i = 0; i < 3; ++i )
	{
		g_pMsgBuffer->WriteBitCoordMP( vecValue[ i ], kCW_Integral );
	}
}

void MessageWriteAngles( const QAngle& rgflValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteVec3Normal called with no active message\n" );

	g_pMsgBuffer->WriteBitAngles( rgflValue );
}

void MessageWriteString( const char *sz )
{
	if (!g_pMsgBuffer)
		Error( "WriteString called with no active message\n" );

	g_pMsgBuffer->WriteString( sz );
}

void MessageWriteEntity( int iValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteEntity called with no active message\n" );

	g_pMsgBuffer->WriteShort( iValue );
}

void MessageWriteEHandle( CBaseEntity *pEntity )
{
	if (!g_pMsgBuffer)
		Error( "WriteEHandle called with no active message\n" );

	long iEncodedEHandle;
	
	if( pEntity )
	{
		EHANDLE hEnt = pEntity;

		int iSerialNum = hEnt.GetSerialNumber() & (1 << NUM_NETWORKED_EHANDLE_SERIAL_NUMBER_BITS) - 1;
		iEncodedEHandle = hEnt.GetEntryIndex() | (iSerialNum << MAX_EDICT_BITS);
	}
	else
	{
		iEncodedEHandle = INVALID_NETWORKED_EHANDLE_VALUE;
	}
	
	g_pMsgBuffer->WriteLong( iEncodedEHandle );
}

// bitwise
void MessageWriteBool( bool bValue )
{
	if (!g_pMsgBuffer)
		Error( "WriteBool called with no active message\n" );

	g_pMsgBuffer->WriteOneBit( bValue ? 1 : 0 );
}

void MessageWriteUBitLong( unsigned int data, int numbits )
{
	if (!g_pMsgBuffer)
		Error( "WriteUBitLong called with no active message\n" );

	g_pMsgBuffer->WriteUBitLong( data, numbits );
}

void MessageWriteSBitLong( int data, int numbits )
{
	if (!g_pMsgBuffer)
		Error( "WriteSBitLong called with no active message\n" );

	g_pMsgBuffer->WriteSBitLong( data, numbits );
}

void MessageWriteBits( const void *pIn, int nBits )
{
	if (!g_pMsgBuffer)
		Error( "WriteBits called with no active message\n" );

	g_pMsgBuffer->WriteBits( pIn, nBits );
}

class CServerDLLSharedAppSystems : public IServerDLLSharedAppSystems
{
public:
	CServerDLLSharedAppSystems()
	{
		AddAppSystem( "soundemittersystem" DLL_EXT_STRING, SOUNDEMITTERSYSTEM_INTERFACE_VERSION );
		AddAppSystem( "scenefilecache" DLL_EXT_STRING, SCENE_FILE_CACHE_INTERFACE_VERSION );
#ifdef INFESTED_DLL
		AddAppSystem( "missionchooser" DLL_EXT_STRING, ASW_MISSION_CHOOSER_VERSION );
#endif
	}

	virtual int	Count()
	{
		return m_Systems.Count();
	}
	virtual char const *GetDllName( int idx )
	{
		return m_Systems[ idx ].m_pModuleName;
	}
	virtual char const *GetInterfaceName( int idx )
	{
		return m_Systems[ idx ].m_pInterfaceName;
	}
private:
	void AddAppSystem( char const *moduleName, char const *interfaceName )
	{
		AppSystemInfo_t sys;
		sys.m_pModuleName = moduleName;
		sys.m_pInterfaceName = interfaceName;
		m_Systems.AddToTail( sys );
	}

	CUtlVector< AppSystemInfo_t >	m_Systems;
};

EXPOSE_SINGLE_INTERFACE( CServerDLLSharedAppSystems, IServerDLLSharedAppSystems, SERVER_DLL_SHARED_APPSYSTEMS );


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CServerGameTags::GetTaggedConVarList( KeyValues *pCvarTagList )
{
	if ( pCvarTagList && g_pGameRules )
	{
		g_pGameRules->GetTaggedConVarList( pCvarTagList );
	}
}
