// TerrorClientmode.cpp
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "terrorclientmode.h"

#include "hud.h"
#include "cdll_client_int.h"
#include "iinput.h"
#include "deferred/light_editor.h"
#include "vgui/isurface.h"
#include "vgui/ipanel.h"
#include <vgui_controls/animationcontroller.h>
#include "ivmodemanager.h"
#include "filesystem.h"
#include "vgui/ivgui.h"
#include "hud_basechat.h"
#include "view_shared.h"
#include "view.h"
#include "ivrenderview.h"
#include "iviewrender.h"
#include "viewrender.h"
#include "cstrikeclassmenu.h"
#include "model_types.h"
#include "iefx.h"
#include "dlight.h"
#include <imapoverview.h>
#include "c_playerresource.h"
#include "c_soundscape.h"
#include <keyvalues.h>
#include "text_message.h"
#include "panelmetaclassmgr.h"
#include "vguicenterprint.h"
#include "physpropclientside.h"
#include "c_weapon__stubs.h"
#include <engine/ienginesound.h>
#include "c_cs_hostage.h"
#include "buy_presets/buy_presets.h"
#include "perfwizardpanel.h"
#include "bitbuf.h"
#include "usermessages.h"
#include "prediction.h"
#include "terrorshared.h"
#include "clientterrorplayer.h"
#include "fmtstr.h"
#include "transitioningplayer.h"
#include "datacache/imdlcache.h"
#include <vgui/ilocalize.h>
#include "hud_macros.h"
#include "shaderapi/ishaderapi.h"

#include "hud/reportscreen/personalstatssummary.h"
#include "vgui/transitionstats.h"
#include "gameui/igameui.h"
#include "ienginevgui.h"
#include "materialsystem/itexture.h"
#include "view_scene.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/materialsystem_config.h"
#include "materialsystem/MaterialSystemUtil.h"

#include "abilities/baseability.h"
#include "debugoverlay_shared.h"

#include "tutorclient.h"
#include "nextbot/c_nextbot.h"
#include "zombiebot/clientinfected.h"
#include "hud_crosshair.h"
#include "zombieintropanel.h"

#include "clientterrorplayerresource.h"
#include "clientscoreboardterror.h"
#include "survivalmodescoreboard.h"

#include "flashlighteffect.h"
#include "viewpostprocess.h"
#include "ivieweffects.h"
#include "shake.h"
#include "clientgameui/clientgameuipanel.h"
#include "terrorgamerules.h"
#include "hud/statscrawl.h"
#include "toolframework_client.h"
#include "ienginevgui.h"
#include "hud_chat.h"
#include "glowmanager.h"
#include "weapons/terrorweapon.h"
#include "clientsurvivordeathmodel.h"
#include "spawnmodemenus.h"

#include "terror/zombiebot/clientwitch.h"

#include "tier0/vprof.h"

#ifndef	NO_STEAM
#include	"CegClientWrapper.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
extern ConVar SurvivorVisionDelay;
extern ConVar SurvivorVisionFadeInTime;
extern ConVar cl_ideal_spec_mode;
extern ConVar voice_modenable;

void DrawClientPaths( void );

// Retail L4D2: archived, 75..120, driven by the Multiplayer page's FOV slider and read by C_TerrorPlayer::GetDefaultFOV.
ConVar fov_desired( "fov_desired", "90", FCVAR_ARCHIVE | FCVAR_USERINFO, "Sets the base field-of-view for non-splitscreen.", true, 75.0, true, 120.0 );
ConVar voice_spatialize( "voice_spatialize", "0", FCVAR_USERINFO, "Spatializes voice chat", true, 0, true, 1 );

ConVar r_bloomtintexponent( "r_bloomtintexponent", "2.2" );
ConVar r_bloomtintexponent_ghost( "r_bloomtintexponent_ghost", "0.1" );
static bool s_bloomTintExponentGhost = false;

ConVar GlowBlurScale( "cl_glow_blur_scale", "3", FCVAR_CHEAT, "Controls the size of the halo shown around players and usable items" );
ConVar GlowDebug( "cl_glow_debug", "0" );

extern ConVar cl_colorblind;

ConVar ItemGlowRed( "cl_glow_item_r", "0.7", FCVAR_RELEASE );
ConVar ItemGlowGreen( "cl_glow_item_g", "0.7", FCVAR_RELEASE );
ConVar ItemGlowBlue( "cl_glow_item_b", "1.0", FCVAR_RELEASE );

ConVar FarItemGlowRed( "cl_glow_item_far_r", "0.3", FCVAR_RELEASE );
ConVar FarItemGlowGreen( "cl_glow_item_far_g", "0.4", FCVAR_RELEASE );
ConVar FarItemGlowBlue( "cl_glow_item_far_b", "1.0", FCVAR_RELEASE );

ConVar cl_glow_it_timer_ratio_reduction( "cl_glow_it_timer_ratio_reduction", "0.08", FCVAR_CHEAT, "Shortens the IT time remaining ratio that's applied to glow visibility by this amount." );

ConVar ThirdStrikeItemGlowRed( "cl_glow_thirdstrike_item_r", "1.0", FCVAR_RELEASE );
ConVar ThirdStrikeItemGlowGreen( "cl_glow_thirdstrike_item_g", "0.0", FCVAR_RELEASE );
ConVar ThirdStrikeItemGlowBlue( "cl_glow_thirdstrike_item_b", "0.0", FCVAR_RELEASE );
ConVar ThirdStrikeItemGlowColorBlindRed( "cl_glow_thirdstrike_item_colorblind_r", "0.3", FCVAR_RELEASE );
ConVar ThirdStrikeItemGlowColorBlindGreen( "cl_glow_thirdstrike_item_colorblind_g", "1.0", FCVAR_RELEASE );
ConVar ThirdStrikeItemGlowColorBlindBlue( "cl_glow_thirdstrike_item_colorblind_b", "1.0", FCVAR_RELEASE );

ConVar sv_glowenable( "sv_glowenable", "1", FCVAR_REPLICATED, "Turns on and off the terror glow highlight effects" );

extern ConVar sv_disable_glow_survivors;
extern ConVar sv_disable_glow_faritems;

extern bool g_bDumpRenderTargets; // in viewpostprocess.cpp

static void ViewModelFOVSurvivorChangeCallback( IConVar *var, const char *pOldValue, float flOldValue )
{
	DevMsg( "debugfov: Changing cl_viewmodelfovsurvivor from %f to %f\n", flOldValue, ( ( ConVar * )var )->GetFloat() );
}

// FIXME FIXME!!!!!!!  These need to be cheats for the PC.  VGui_OnSplitScreenStateChanged needs to get called after convars get reverted so that these can be marked as cheats.
// This is a hack to get these working properly on the 360. 
// Exposing survivor viewmodel FOV for PC customers to tweak their weapon position. (KWD)
ConVar cl_viewmodelfovsurvivor( "cl_viewmodelfovsurvivor", "51", FCVAR_RELEASE | FCVAR_ARCHIVE, "", ViewModelFOVSurvivorChangeCallback );
ConVar cl_viewmodelfovhunter( "cl_viewmodelfovhunter", "50", FCVAR_DEVELOPMENTONLY );
ConVar cl_viewmodelfovtank( "cl_viewmodelfovtank", "50", FCVAR_DEVELOPMENTONLY );
ConVar cl_viewmodelfovboomer( "cl_viewmodelfovboomer", "50", FCVAR_DEVELOPMENTONLY );
ConVar cl_viewmodelfovsmoker( "cl_viewmodelfovsmoker", "50", FCVAR_DEVELOPMENTONLY );

extern ConVar GlowBrightness;

extern ConVar AbilityGlowRed;
extern ConVar AbilityGlowGreen;
extern ConVar AbilityGlowBlue;
extern ConVar AbilityGlowColorBlindRed;
extern ConVar AbilityGlowColorBlindGreen;
extern ConVar AbilityGlowColorBlindBlue;
extern ConVar spec_keep_team_cc;
extern ConVar spec_keep_team_glows;

ConVar cl_transition_blur_fade_time( "cl_transition_blur_fade_time", "2.0" );

//-----------------------------------------------------------------------------
// L4D2's dev/glow_downsample, dev/glow_blur_x and dev/glow_blur_y name Downsample_nohdr and BlurFilterX/Y. In this
// engine those are CS:GO's: they ignore $kernel and blur with the 13-tap bloom kernel, about four times wider than
// the $kernel 1 taps the VMTs ask for. Load the mounted VMTs and re-point them at the native L4D2 shaders.
// dev/halo_add_to_screen blends in gamma space, but the DX12 frame is linear: its native shader takes a copy of the
// frame and blends there.
//-----------------------------------------------------------------------------
class CTerrorGlowMaterials : public CAutoGameSystem
{
public:
	enum Material_t
	{
		GLOW_DOWNSAMPLE = 0,
		GLOW_BLUR_X,
		GLOW_BLUR_Y,
		GLOW_HALO_ADD,
		GLOW_MATERIAL_COUNT
	};

	CTerrorGlowMaterials() : CAutoGameSystem( "TerrorGlowMaterials" ) {}

	IMaterial *Get( Material_t material )
	{
		if ( !m_Materials[material].IsValid() )
		{
			static const char *const originals[GLOW_MATERIAL_COUNT] = {
				"dev/glow_downsample", "dev/glow_blur_x", "dev/glow_blur_y", "dev/halo_add_to_screen" };
			static const char *const shaders[GLOW_MATERIAL_COUNT] = {
				"L4D2_Downsample_nohdr", "L4D2_BlurFilterX", "L4D2_BlurFilterY", "L4D2_HaloAdd" };
			static const char *const names[GLOW_MATERIAL_COUNT] = {
				"__l4d2/glow_downsample", "__l4d2/glow_blur_x", "__l4d2/glow_blur_y", "__l4d2/halo_add_to_screen" };
			KeyValues *pVMT = new KeyValues( shaders[material] );
			if ( !pVMT->LoadFromFile( filesystem, CFmtStr( "materials/%s.vmt", originals[material] ), "GAME" ) )
			{
				// Like L4D2's own lookup, a missing VMT yields the error material.
				pVMT->deleteThis();
				m_Materials[material].Init( originals[material], TEXTURE_GROUP_OTHER );
				return m_Materials[material];
			}
			pVMT->SetName( shaders[material] );
			if ( material == GLOW_HALO_ADD )
				pVMT->SetString( "$frametexture", "_rt_FullFrameFB" );
			m_Materials[material].Init( names[material], pVMT );
		}
		return m_Materials[material];
	}

	virtual void Shutdown() OVERRIDE
	{
		for ( int i = 0; i < GLOW_MATERIAL_COUNT; ++i )
			m_Materials[i].Shutdown();
	}

private:
	CMaterialReference m_Materials[GLOW_MATERIAL_COUNT];
};

static CTerrorGlowMaterials g_TerrorGlowMaterials;

#define GLOW_MASK 0xFA // bit 0 is used for tone mapping, and bit 2 is used for the deferred shadow mask, so ignore them

#define GLOW_360_RT_WIDTH ( MIN( 1120, pSetup->width ) )
#define GLOW_360_RT_HEIGHT ( MIN( 624, pSetup->height ) )

// helper functions for setting a tight scissor rect around glowing entities
static bool GetScreenSpaceRectFromPoints( IMatRenderContext *pRenderContext, Vector* vWorldSpacePoints, int nNumPoints, int *nLeft, int *nTop, int *nRight, int *nBottom );
static bool GetScreenSpaceRectFromRenderBounds( IMatRenderContext *pRenderContext, IClientRenderable* pRenderable, int *nLeft, int *nTop, int *nRight, int *nBottom );
static void SetScissorRectForRenderable( IMatRenderContext *pRenderContext, IClientRenderable* pRenderable );
static void DisableScissorRect( IMatRenderContext* pRenderContext );

void VoxCallback( IConVar *var, const char *oldString, float oldFloat )
{
	if ( engine && engine->IsConnected() )
	{
		ConVarRef voice_vox( var->GetName() );
		if ( voice_vox.GetBool() && voice_modenable.GetBool() )
		{
			engine->ClientCmd_Unrestricted( "voicerecord_toggle on\n" );
		}
		else
		{
			engine->ClientCmd_Unrestricted( "voicerecord_toggle off\n" );
		}
	}
}
ConVar voice_vox( "voice_vox", "0", FCVAR_ARCHIVE, "Voice chat uses a vox-style always on", true, 0, true, 1, VoxCallback );


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( cl_reloadpostprocessparams, "", FCVAR_CHEAT )
{
	// get optional filename
	if ( args.ArgC() == 2 )
	{
		GetTerrorClientMode()->LoadPostProcessParamsFromFile( args[1] );
	}
	else
	{
		GetTerrorClientMode()->LoadPostProcessParamsFromFile();
	}
}


//--------------------------------------------------------------------------------------------------------
const char* TerrorClientMode::ms_postProcessEffectNames[NUM_POST_EFFECTS] = 
{
	"default",
	"pills_1",
	"pills_2",
	"healed",
	"it",
	"pounced",
	"pounced_incap",
	"choked",
	"choked_incap",
	"3rd_strike",
	"incap_1",
	"incap_2",
	"incap_3",
	"high_stress",
	"on_fire",
	"adrenaline",
	"defibrillator",
	"map_control_unused"
};


//--------------------------------------------------------------------------------------------------------
PostProcessEffectParams_t TerrorClientMode::ms_postProcessParams[NUM_POST_EFFECTS] =
{
	{ 0.5f, 0.0f, 0.8f, 1.1f, 0.0f, 0.0f },	// default
	{ 3.0f, 0.0f, 0.8f, 1.1f, 0.0f, 0.0f },	// pills
	{ 0.0f, 0.0f, 0.8f, 1.1f, 0.0f, 0.0f },	// pills
	{ 0.0f, 0.0f, 0.8f, 1.1f, 0.0f, 0.0f },	// healed
	{ -0.7f, -0.7f, 0.8f, 1.1f, 0.0f, 0.0f },	// it
	{ 1.0f, 0.0f, 0.7f, 1.0f, 1.0f, 0.0f },	// pounced
	{ 1.0f, 0.0f, 0.7f, 1.0f, 1.0f, 1.0f },	// pounced incap
	{ 1.0f, 0.0f, 0.7f, 1.0f, 1.0f, 0.0f },	// choked (same as pounced for now)
	{ 1.0f, 0.0f, 0.7f, 1.0f, 1.0f, 1.0f },	// choked incap (same as pounced for now)
	{ 1.0f,-1.0f, 0.6f, 1.0f, 0.0f, 0.0f },	// 3rd strike
	{ 1.0f,-1.0f, 0.8f, 1.1f, 0.0f, 0.0f },	// incap
	{ 0.0f,-1.0f, 0.2f, 0.6f, 0.0f, 0.0f },	// incap
	{ 0.0f,-1.0f, 0.0f, 0.5f, 0.0f, 1.0f },	// incap
	{ 1.0f, 0.3f, 0.8f, 1.1f, 0.0f, 0.0f },	// high stress
	{ 1.25f,-.65f, 0.4f, .85f, 0.0f, 0.0f },// on fire
	{ 1.80f,-1.0f, 0.6f, .95f, 0.0f, 0.0f },	// adrenaline
	{ -0.80f,-.80f, 0.26f, .95f, 1.0f, -3.0f }	// defibrillator
};


//--------------------------------------------------------------------------------------------------------
class CVoxManager : public CAutoGameSystem
{
public:
	CVoxManager() : CAutoGameSystem( "VoxManager" )
	{
	}


	virtual void LevelInitPostEntity( void )
	{
		if ( voice_vox.GetBool() && voice_modenable.GetBool() )
		{
			engine->ClientCmd_Unrestricted( "voicerecord_toggle on\n" );
		}
	}


	virtual void LevelShutdownPreEntity( void )
	{
		if ( voice_vox.GetBool() )
		{
			engine->ClientCmd_Unrestricted( "voicerecord_toggle off\n" );
		}
	}
};


//--------------------------------------------------------------------------------------------------------

static CVoxManager s_VoxManager;

//Precahce the cinematic spotlight
PRECACHE_REGISTER_BEGIN( GLOBAL, PrecacheSpotlight )
	PRECACHE( MATERIAL, "effects/spotlight" )
PRECACHE_REGISTER_END()

//--------------------------------------------------------------------------------------------------------
TerrorClientMode g_TerrorClientMode[ MAX_SPLITSCREEN_PLAYERS ];
IClientMode *GetClientModeNormal( void )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	return &g_TerrorClientMode[ GET_ACTIVE_SPLITSCREEN_SLOT() ];
}

//--------------------------------------------------------------------------------------------------------
FullscreenTerrorClientMode g_FullscreenTerrorClientMode;
IClientMode *GetFullscreenClientModeNormal( void )
{
	return &g_FullscreenTerrorClientMode;
}

//--------------------------------------------------------------------------------------------------------
TerrorClientMode* GetTerrorClientMode( void )
{
	return assert_cast< TerrorClientMode* >( GetClientModeNormal() );
}

//--------------------------------------------------------------------------------------------------------
TerrorClientMode* GetTerrorClientMode( int nSplitScreenSlot )
{
	Assert( ( nSplitScreenSlot >= 0 ) && ( nSplitScreenSlot < MAX_SPLITSCREEN_PLAYERS ) );
	return &g_TerrorClientMode[ nSplitScreenSlot ];
}

//--------------------------------------------------------------------------------------------------------
TerrorClientMode::TerrorClientMode()
{
	m_infectedColorCorrectionPercent = 0.0f;
	m_thirdstrikeColorCorrectionPercent = 0.0f;
	m_ghostColorCorrectionPercent = 0.0f;
	m_zombieIntroColorCorrectionPercent = 0.0f;

	m_infectedColorCorrectionHandle = INVALID_CLIENT_CCHANDLE;
	m_thirdstrikeColorCorrectionHandle = INVALID_CLIENT_CCHANDLE;
	m_ghostColorCorrectionHandle = INVALID_CLIENT_CCHANDLE;
	m_zombieIntroColorCorrectionHandle = INVALID_CLIENT_CCHANDLE;

	m_hudPosition = 0;
	m_activeHudPosition = 0;

	m_bFlashlightEffectActive = false;
	m_bOverrideTonemapping = false;
	m_fFlashlightEffectStartTonemapScale = 0.0f;

	m_bBlurFadeActive = false;
	m_bHoldBlurFade = false;
	m_bIsInTransition = false;
	m_BlurFadeScale = 0;

	m_activePostProcessEffect = POST_EFFECT_DEFAULT;
	m_pActivePostProcessController = NULL;
	m_postProcessLerpStartParams = ms_postProcessParams[ POST_EFFECT_DEFAULT ];
	m_postProcessLerpEndParams = ms_postProcessParams[ POST_EFFECT_DEFAULT ];
	m_postProcessCurrentParams = ms_postProcessParams[ POST_EFFECT_DEFAULT ];
	m_bShakeActive = false;

	m_bGlowDisabled = false;

	m_pCrosshair = NULL;

	m_pActiveFXVolumeColorCorrection = NULL;

	m_flShowTransitionStatsTime = -1;
}


//--------------------------------------------------------------------------------------------------------
TerrorClientMode::~TerrorClientMode()
{
	CancelCinematicFlashlightEffect();
	StopPounceShake();
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::InitViewport( void )
{
	// skip over ClientModeCSNormal
	ClientModeShared::InitViewport();

	m_pViewport = new TerrorViewport();

	m_pViewport->Start( gameuifuncs, gameeventmanager );
	TheClientGameUI()->Start();
}


//--------------------------------------------------------------------------------------------------------
static void __MsgFunc_ShowStats( bf_read &msg )
{
	extern ConVar hud_takesshots;

	CTransitionStatsPanel *stats = TransitionStatsPanel();
	if ( stats )
	{	
		stats->InitStats();	// init the panel, but don't show it yet

		GetTerrorClientMode()->ShowTransitionStatsIn( cl_transition_blur_fade_time.GetFloat() );
	}	

	// Close any open radial menus
	engine->ClientCmd_Unrestricted( "-mouse_menu" );

	if ( hud_takesshots.GetBool() == true )
	{
		GetHud().SetScreenShotTime( gpGlobals->curtime + 1.0 ); // take a screenshot in 1 second
	}

	GetTerrorClientMode()->SetIsInTransition( true );
	GetTerrorClientMode()->StartBlurFade( false );
}


//--------------------------------------------------------------------------------------------------------
static void __MsgFunc_BlurFade( bf_read &msg )
{
	// Close any open radial menus
	engine->ClientCmd_Unrestricted( "-mouse_menu" );

	GetTerrorClientMode()->StartBlurFade( true );
}


//--------------------------------------------------------------------------------------------------------
#define WITCH_SPLATTER_COUNT 35
#define WITCH_SPLATTER_MAXHITS 25
#define WITCH_SPLATTER_RADIUS 128
#define WITCH_SPLATTER_BIAS 0.25

static void PerformBloodSplatter( const Vector &pos )
{
	// This can happen much more than once a frame if the witch is flailing about
	// in a horde of common infected.
	static int s_nLastFrameSplatted = -1;
	if ( s_nLastFrameSplatted == gpGlobals->framecount )
		return;
	s_nLastFrameSplatted = gpGlobals->framecount;

	MDLCACHE_CRITICAL_SECTION();

	float flRadius = WITCH_SPLATTER_RADIUS;
	Vector vecDiagonal( flRadius, flRadius, flRadius );
	Vector vecMins, vecMaxs;
	VectorAdd( pos, vecDiagonal, vecMaxs );
	VectorSubtract( pos, vecDiagonal, vecMins );

	ITraceListData *pTraceListData = enginetrace->AllocTraceListData();
	enginetrace->SetupLeafAndEntityListBox( vecMins, vecMaxs, pTraceListData );

	Ray_t ray;
	Vector vecEndPoint;
	const int nSplatCount = WITCH_SPLATTER_COUNT;
	int nMaxSplatCount = WITCH_SPLATTER_MAXHITS;
	trace_t result;
	CTraceFilterNoNPCsOrPlayer filter( NULL, COLLISION_GROUP_NONE );
	for( int i=0; i < nSplatCount; ++i )
	{
		RandomVectorInUnitSphere( &vecEndPoint );
		VectorNormalize( vecEndPoint );

		// Bias downwards to make it more likely to hit something
		vecEndPoint.z *= ( 1.0f - WITCH_SPLATTER_BIAS );
		vecEndPoint.z -= WITCH_SPLATTER_BIAS;
		VectorNormalize( vecEndPoint );

		vecEndPoint *= flRadius;
		vecEndPoint += pos;

		ray.Init( pos, vecEndPoint );
		enginetrace->TraceRayAgainstLeafAndEntityList( ray, pTraceListData, MASK_SOLID, &filter, &result );
		if ( !result.DidHit() )
			continue;

		UTIL_BloodDecalTrace( &result, BLOOD_COLOR_RED );
		if ( --nMaxSplatCount <= 0 )
			break;
	}
	enginetrace->FreeTraceListData( pTraceListData );
}

static void __MsgFunc_WitchBloodSplatter( bf_read &msg )
{
	Vector pos;
	msg.ReadBitVec3Coord( pos );
	g_ClientSimulationQueue.QueueCall( PerformBloodSplatter, pos );
}


//--------------------------------------------------------------------------------------------------------
static void __MsgFunc_AllPlayersConnectedGameStarting( bf_read &msg )
{
	if ( C_TerrorPlayerResource *pRes = TerrorPlayerResource() )
	{
		pRes->UnfreezeTeam();
	}

	engine->HideLoadingPlaque();
}


//-----------------------------------------------------------------------------
void __MsgFunc_DisconnectToLobby( bf_read &msg )
{
	if ( IsPressDemoMode() )
	{
		engine->ClientCmd( "disconnect" );
		return;
	}

#ifdef _DEMO
	if ( g_pStatsCrawlPanel && g_pStatsCrawlPanel->IsVisible() )
	{
#ifdef _X360
		engine->ClientCmd( "cc_demo_play_exitmovie\n" );
#else
		CBaseHudChat *hudChat = CBaseHudChat::GetHudChat();
		CHudChat *terrorChat = dynamic_cast<CHudChat *>( hudChat );

		if ( terrorChat )
		{
			terrorChat->StopMessageMode( false );
		}
		enginevgui->ActivateGameUI();
		engine->ClientCmd( "playvideo l4d_pc_upsell" );
#endif

	}
#endif

	g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
		"OnEngineEndGame", "reason", "gameover" ) );
}

//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::Init( void )
{
	SetLoadingBackground( LOADING_BACKGROUND_NORMAL );

	BaseClass::Init();

	ListenForGameEvent( "round_start_pre_entity" );
	ListenForGameEvent( "round_start" );
	ListenForGameEvent( "survival_goal_reached" );
	ListenForGameEvent( "round_end" );
	ListenForGameEvent( "pills_used" );
	ListenForGameEvent( "heal_success" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "player_team" );

	HOOK_MESSAGE( ShowStats );
	HOOK_MESSAGE( BlurFade );
	HOOK_MESSAGE( WitchBloodSplatter );
	HOOK_MESSAGE( AllPlayersConnectedGameStarting );
	HOOK_MESSAGE( DisconnectToLobby );

	void MusicInit( void );
	MusicInit();

	LoadPostProcessParamsFromFile();

	m_pCrosshair = ( CHudCrosshair *)GET_HUDELEMENT( CHudCrosshair );
	Assert( m_pCrosshair );
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::Shutdown( void )
{
	m_pActiveFXVolumeColorCorrection = NULL;
	DestroyPersonalStatsSummaryPanel();
	CancelCinematicFlashlightEffect();
	StopPounceShake();
	BaseClass::Shutdown();
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::LevelInit( const char *newmap )
{
	Assert( g_TransitioningPlayers.Count() == 0 );
	g_TransitioningPlayers.RemoveAll();
	BaseClass::LevelInit( newmap );

	CEG_PROTECT_VIRTUAL( TerrorClientMode_LevelInit );

	char szName[ MAX_PATH ] = "";

	if ( m_infectedColorCorrectionHandle == INVALID_CLIENT_CCHANDLE )
	{
		const char *szRawFile = "materials/correction/infected.raw";
		V_snprintf( szName, sizeof( szName ), "%s_ss%d", szRawFile, GET_ACTIVE_SPLITSCREEN_SLOT() );
		m_infectedColorCorrectionPercent = 0.0f;
		m_infectedColorCorrectionHandle = g_pColorCorrectionMgr->AddColorCorrection( szName, szRawFile );
	}

	if ( m_thirdstrikeColorCorrectionHandle == INVALID_CLIENT_CCHANDLE )
	{
		const char *szRawFile = "materials/correction/thirdstrike.raw";
		V_snprintf( szName, sizeof( szName ), "%s_ss%d", szRawFile, GET_ACTIVE_SPLITSCREEN_SLOT() );
		m_thirdstrikeColorCorrectionPercent = 0.0f;
		m_thirdstrikeColorCorrectionHandle = g_pColorCorrectionMgr->AddColorCorrection( szName, szRawFile );
	}

	if ( m_ghostColorCorrectionHandle == INVALID_CLIENT_CCHANDLE )
	{
		const char *szRawFile = "materials/correction/ghost.raw";
		V_snprintf( szName, sizeof( szName ), "%s_ss%d", szRawFile, GET_ACTIVE_SPLITSCREEN_SLOT() );
		m_ghostColorCorrectionPercent = 0.0f;
		m_ghostColorCorrectionHandle = g_pColorCorrectionMgr->AddColorCorrection( szName, szRawFile );
	}

	if ( m_zombieIntroColorCorrectionHandle == INVALID_CLIENT_CCHANDLE )
	{
		const char *szRawFile = "materials/correction/zombieintro.raw";
		V_snprintf( szName, sizeof( szName ), "%s_ss%d", szRawFile, GET_ACTIVE_SPLITSCREEN_SLOT() );
		m_zombieIntroColorCorrectionPercent = 0.0f;
		m_zombieIntroColorCorrectionHandle = g_pColorCorrectionMgr->AddColorCorrection( szName, szRawFile );
	}

	m_spotLightTexture.Init( "effects/spotlight", TEXTURE_GROUP_OTHER, true );

	m_deathPanelOpenTime = 0.0f;
	m_viewYawOffset = 0.0f;

	m_bBlurFadeActive = false;
	m_bHoldBlurFade = false;
	m_bIsInTransition = false;
	m_blurFadeTimer.Invalidate();

	// reset post effects
	m_postProcessEffectCountdown.Invalidate();
	m_pillsUsedTimer.Invalidate();
	m_healedTimer.Invalidate();
	PostProcessLerpTo( POST_EFFECT_DEFAULT, 0.0f );
	m_postProcessLerpEndParams.fGrainStrength = 1.0;
	m_postProcessLerpEndParams.fTopVignetteStrength = 1.0;
	CancelCinematicFlashlightEffect();
	// extra precaution to make sure the tonemap override is really really off
	SetOverrideTonemapScale( false, 0.0f );
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::LevelShutdown( void )
{
	BaseClass::LevelShutdown();
	g_pColorCorrectionMgr->RemoveColorCorrection( m_infectedColorCorrectionHandle );
	g_pColorCorrectionMgr->RemoveColorCorrection( m_thirdstrikeColorCorrectionHandle );
	g_pColorCorrectionMgr->RemoveColorCorrection( m_ghostColorCorrectionHandle );

	if ( m_pActiveFXVolumeColorCorrection )
	{
		m_pActiveFXVolumeColorCorrection->EnableOnClient( false );
		m_pActiveFXVolumeColorCorrection = NULL;
	}
	m_pActivePostProcessController = NULL;

	m_infectedColorCorrectionPercent = 0.0f;
	m_thirdstrikeColorCorrectionPercent = 0.0f;
	m_ghostColorCorrectionPercent = 0.0f;
	m_zombieIntroColorCorrectionPercent = 0.0f;

	m_infectedColorCorrectionHandle = INVALID_CLIENT_CCHANDLE;
	m_thirdstrikeColorCorrectionHandle = INVALID_CLIENT_CCHANDLE;
	m_ghostColorCorrectionHandle = INVALID_CLIENT_CCHANDLE;
	m_zombieIntroColorCorrectionHandle = INVALID_CLIENT_CCHANDLE;

	m_spotLightTexture.Shutdown();

	CancelCinematicFlashlightEffect();
	StopPounceShake();

	// reset post effects
	PostProcessLerpTo( POST_EFFECT_DEFAULT, 0.0f );
	m_postProcessLerpEndParams.fGrainStrength = 1.0;
	m_postProcessLerpEndParams.fTopVignetteStrength = 1.0;
}

void TerrorClientMode::GameShutdown()
{
	BaseClass::GameShutdown();
	m_flShowTransitionStatsTime = -1; 
}

//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::OnResetHUD( void )
{
	m_activeHudPosition = 0;

	const char *szSpawnModePanelNames[] = 
	{
		PANEL_SPAWNMODE,
		PANEL_SPAWNHUNTER,
		PANEL_SPAWNSMOKER,
		PANEL_SPAWNBOOMER,
		PANEL_SPAWNCHARGER,
		PANEL_SPAWNJOCKEY,
		PANEL_SPAWNSPITTER
	};

	m_vecSpawnModeMenus.RemoveAll();

	for ( int i=0; i<ARRAYSIZE(szSpawnModePanelNames); i++ )
	{
		vgui::PHandle handle;
		handle = GetClientMode()->GetViewport()->FindChildByName( szSpawnModePanelNames[i] );
		if ( handle.Get() )
		{
			m_vecSpawnModeMenus.AddToTail( handle );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::AddHudPosition( HudPositionType pos )
{
	m_hudPosition |= pos;
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::RemoveHudPosition( HudPositionType pos )
{
	m_hudPosition &= ~pos;
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::UpdateHudPosition( void )
{
	if ( m_hudPosition != m_activeHudPosition )
	{
		m_activeHudPosition = m_hudPosition;

		if ( m_hudPosition & HUD_POSITION_DEATH )
		{
			GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "DeathPanelOpen" );
		}
		else if ( m_hudPosition & HUD_POSITION_INTRO )
		{
			GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "ZombieIntroPanelOpen" );
		}
		else
		{
			GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "ResetChatPosition" );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::OnLevelLoadingStarted( void )
{
	BaseClass::OnLevelLoadingStarted();
	
	// If the server is in a transition but we're not (we joined just after the saferoom door was closed and didn't get the showstats message)
	// then our transition stats panel isn't set up and the client will see nothing but a black screen.. .. Do
	if ( !IsInTransition() && TerrorGameRules() && ( TerrorGameRules()->IsTransitioningToNextMap() || TerrorGameRules()->IsVersusVoteRestarting() ) )
	{
		if ( materials && view )
		{
			// Slam the blur and freeze-frame the screen. Transition stats panel usually does this on a delay, but it's too late in this case.
			CMatRenderContextPtr pRenderContext( materials );
			int xl, yl, dest_width, dest_height;
			pRenderContext->GetViewport( xl, yl, dest_width, dest_height );
			DoBlurFade( powf( 1.0f, 0.7f ), 0.0f, xl, yl, dest_width, dest_height );
			view->FreezeFrame( 0.f );
		}

		CTransitionStatsPanel *stats = TransitionStatsPanel();
		if ( stats )
		{	
			stats->InitStats();
		}	

		// Close any open radial menus
		engine->ClientCmd_Unrestricted( "-mouse_menu" );

		SetIsInTransition( true );

		// Show the transition stats panel now
		GetFullscreenViewPortInterface()->ShowPanel( PANEL_TRANSITION_STATS, true );
	}
}

//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::Update( void )
{
	BaseClass::Update();
	TheTutorDisplay().Update();
	UpdateHudPosition();
	UpdateCinematicFlashlightEffect();
	UpdatePostProcessingEffects();

	if ( m_flShowTransitionStatsTime > 0 && m_flShowTransitionStatsTime < gpGlobals->curtime )
	{
		GetFullscreenViewPortInterface()->ShowPanel( PANEL_TRANSITION_STATS, true );
		m_flShowTransitionStatsTime = -1;
	}
}


ConVar cl_cinematiclight_r( "cl_cinematiclight_r", "3.0", FCVAR_CHEAT );
ConVar cl_cinematiclight_g( "cl_cinematiclight_g", "0.3", FCVAR_CHEAT  );
ConVar cl_cinematiclight_b( "cl_cinematiclight_b", "0.05", FCVAR_CHEAT  );
ConVar cl_cinematiclight_tonemap( "cl_cinematiclight_tonemap", "0.4", FCVAR_CHEAT  );
ConVar cl_cinematiclight_scale( "cl_cinematiclight_scale", "7.0", FCVAR_CHEAT  );

void TerrorClientMode::UpdateCinematicFlashlightEffect()
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();
	if ( !player )
	{
		CancelCinematicFlashlightEffect();
		return;
	}

	bool bPounceMode = player->IsPounceVictim() || player->IsPouncing();
	bool bJockeyMode = player->IsJockeyVictim();
	bool bLedgeHangMode = player->IsHangingFromLedge();
	bool bTongueHangMode = player->IsHangingFromTongue();
	bool bTongueDragMode = player->IsDraggingFromTongueParalyzed();
	bool bHealMode = player->IsPerformingActionOnSelf();
	bool bChargerPummelMode = player->IsPummeling() || player->IsPummelVictim();

	bool bTongueDraggedSomeone = false;
	C_TerrorPlayer *pTongueVictim = player->GetTongueVictim();

	if ( pTongueVictim && pTongueVictim->ReachedTongueOwner() )
		bTongueDraggedSomeone = true;

	if ( !bPounceMode && !bJockeyMode && !bLedgeHangMode && !bTongueHangMode && !bTongueDragMode && !bHealMode && !bChargerPummelMode && !bTongueDraggedSomeone )
	{
		CancelCinematicFlashlightEffect();
		return;
	}

	Vector brightness( cl_cinematiclight_r.GetFloat(), cl_cinematiclight_g.GetFloat(), cl_cinematiclight_b.GetFloat() );
	Vector dimWhite( 0.3f, 0.3f, 0.3f );

	// put flashlight over pounce scene

	C_TerrorPlayer *pHighlightedPlayer = NULL;
	if ( player->IsPounceVictim() )
	{
		pHighlightedPlayer = player->GetPounceAttacker();
		m_bOverrideTonemapping = true;
	}
	else if ( player->IsPouncing() )
	{
		pHighlightedPlayer = player;
		m_bOverrideTonemapping = true;
	}
	else if ( player->IsJockeyVictim() )
	{
		pHighlightedPlayer = player;
		m_bOverrideTonemapping = true;
		brightness = Vector( 0.3f, 0.3f, 0.0f );
	}
	else if ( player->IsJockeyAttacker() )
	{
		pHighlightedPlayer = player;
		m_bOverrideTonemapping = true;
	}
	else if ( player->IsPummelVictim() || player->IsCarryVictim() )
	{
		pHighlightedPlayer = player->GetPummelAttacker();
		m_bOverrideTonemapping = true;
	}
	else if ( player->IsPummeling() || player->IsCarryAttacker() )
	{
		pHighlightedPlayer = player;
		m_bOverrideTonemapping = true;
	}
	else if ( player->IsHangingFromLedge() )
	{
		pHighlightedPlayer = player;
		m_bOverrideTonemapping = true;
	}
	else if ( player->IsHangingFromTongue() )
	{
		pHighlightedPlayer = player;
		m_bOverrideTonemapping = true;
	}
	else if ( bChargerPummelMode )
	{
		pHighlightedPlayer = player;
		m_bOverrideTonemapping = true;
	}
	else if ( player->IsDraggingFromTongueParalyzed() )
	{
		pHighlightedPlayer = player;
		brightness = dimWhite;
		if ( m_bOverrideTonemapping )
		{
			SetOverrideTonemapScale( false, 0.0f );
		}
		m_bOverrideTonemapping = false;
	}
	else if ( player->IsPerformingActionOnSelf() )
	{
		pHighlightedPlayer = player;
		brightness = dimWhite;
		if ( m_bOverrideTonemapping )
		{
			SetOverrideTonemapScale( false, 0.0f );
		}
		m_bOverrideTonemapping = false;
	}
	else if ( bTongueDraggedSomeone )
	{
		pHighlightedPlayer = player->GetTongueVictim();
		m_bOverrideTonemapping = true;
	}

	if ( !pHighlightedPlayer )
	{
		CancelCinematicFlashlightEffect();
		return;
	}

	if ( !m_bFlashlightEffectActive )
	{
		m_fFlashlightEffectStartTonemapScale = GetCurrentTonemapScale();
		m_bFlashlightEffectActive = true;
		m_fFlashlightEffectStartTime = gpGlobals->curtime;
		m_flashLightFadeTimer.Start( 3.0f );
	}

	Vector vecFlashlightOrigin;
	Vector vecFlashlightForward( 0.0f, 0.0f, -1.0f );
	Vector vecFlashlightRight( 1.0f, 0.0f, 0.0f );
	Vector vecFlashlightUp( 0.0f, 1.0f, 0.0f );
	float fFOV = 0.0f;

	float invScale = 1.0f;
	if ( m_fFlashlightEffectStartTonemapScale != 0.0f )
	{
		invScale = 1.0f / m_fFlashlightEffectStartTonemapScale;
	}
	brightness = brightness * invScale * cl_cinematiclight_scale.GetFloat();

	float fTonemapScale = m_fFlashlightEffectStartTonemapScale * cl_cinematiclight_tonemap.GetFloat();

	if ( bPounceMode )
	{
		vecFlashlightOrigin = pHighlightedPlayer->GetAbsOrigin();
		vecFlashlightOrigin.z += 90.0f;

		fFOV = 68.0f;
	}
	if ( bJockeyMode )
	{
		vecFlashlightOrigin = pHighlightedPlayer->GetAbsOrigin();
		vecFlashlightOrigin.z += 120.0f;

		fFOV = 68.0f;
	}
	else if( bChargerPummelMode )
	{
		vecFlashlightOrigin = pHighlightedPlayer->GetAbsOrigin();
		vecFlashlightOrigin.z += 120.0f;

		fFOV = 70.0f;
	}
	else if ( bLedgeHangMode )
	{
		vecFlashlightOrigin = pHighlightedPlayer->GetAbsOrigin();
		vecFlashlightOrigin.z += 120.0f;

		fFOV = 70.0f;
	}
	else if ( bTongueDragMode || bTongueDraggedSomeone )
	{
		vecFlashlightOrigin = pHighlightedPlayer->GetAbsOrigin();
		vecFlashlightOrigin.z += 90.0f;

		fFOV = 60.0f;
	}
	else if ( bTongueHangMode )
	{
		Vector offsetDir = pHighlightedPlayer->GetInitialTonguePullDirection();
		offsetDir.z = 0.0f;
		offsetDir.NormalizeInPlace();

		vecFlashlightOrigin = pHighlightedPlayer->GetAbsOrigin();
		vecFlashlightOrigin.z += 80.0f;
		vecFlashlightOrigin += 45.0f * offsetDir;

		Vector targetMins, targetMaxs;
		Vector targetOrigin;
		{
			MDLCACHE_CRITICAL_SECTION();
			pHighlightedPlayer->GetRenderBounds( targetMins, targetMaxs );
			targetOrigin = pHighlightedPlayer->GetRenderOrigin();
		}

		vecFlashlightForward = targetOrigin + 0.5f * ( targetMins + targetMaxs );
		vecFlashlightForward -= vecFlashlightOrigin;
		vecFlashlightForward.NormalizeInPlace();

		// orthonormalize flashlight vectors
		vecFlashlightRight -= vecFlashlightForward * vecFlashlightForward.Dot( vecFlashlightRight );
		vecFlashlightUp -= vecFlashlightForward * vecFlashlightForward.Dot( vecFlashlightUp );
		vecFlashlightRight.NormalizeInPlace();
		vecFlashlightUp.NormalizeInPlace();

		float fFadeRatio = 1.0f - m_flashLightFadeTimer.GetRemainingRatio();
		brightness *= fFadeRatio;
		fTonemapScale = Lerp( fFadeRatio, m_fFlashlightEffectStartTonemapScale, fTonemapScale );
		fFOV = 70.0f;
	}
	if ( bHealMode )
	{
		Vector vecPlayerFacing;
		QAngle vecPlayerAngle( 0, pHighlightedPlayer->GetPlayerAnimState()->GetEyeYaw(), 0 );
		AngleVectors( vecPlayerAngle, &vecPlayerFacing );
		vecPlayerFacing.NormalizeInPlace();

		vecFlashlightOrigin = pHighlightedPlayer->GetAbsOrigin();
		vecFlashlightOrigin.z += 140.f;
		vecFlashlightOrigin += vecPlayerFacing * 90.f;

		vecFlashlightForward = pHighlightedPlayer->GetAbsOrigin();
		vecFlashlightForward -= vecFlashlightOrigin;
		vecFlashlightForward.NormalizeInPlace();

		// orthonormalize flashlight vectors
		vecFlashlightRight -= vecFlashlightForward * vecFlashlightForward.Dot( vecFlashlightRight );
		vecFlashlightUp -= vecFlashlightForward * vecFlashlightForward.Dot( vecFlashlightUp );
		vecFlashlightRight.NormalizeInPlace();
		vecFlashlightUp.NormalizeInPlace();

		fFOV = 40.f;
	}

	MDLCACHE_CRITICAL_SECTION();
	FlashlightEffectManager().EnableFlashlightOverride( true );
	FlashlightEffectManager().UpdateFlashlightOverride( true, vecFlashlightOrigin, vecFlashlightForward, vecFlashlightRight,
		vecFlashlightUp, fFOV, true, m_spotLightTexture, brightness );

	// force tonemapping down
	if ( m_bOverrideTonemapping )
	{
		SetOverrideTonemapScale( true, fTonemapScale );
	}
}

void TerrorClientMode::CancelCinematicFlashlightEffect()
{
	if( m_bFlashlightEffectActive )
	{
		FlashlightEffectManager().EnableFlashlightOverride( false );
		m_bFlashlightEffectActive = false;
	}
	if ( m_bOverrideTonemapping )
	{
		SetOverrideTonemapScale( false, 0.0f );
		m_bOverrideTonemapping = false;
	}
}

ConVar cl_force_3rd_strike( "cl_force_3rd_strike", "0", FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::UpdateColorCorrectionWeights( void )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

	if ( CTerrorGameRules::HasPlayerControlledZombies() && localPlayer )
	{
		if ( spec_keep_team_cc.GetBool() )
		{
			if ( localPlayer->GetTeamNumber() != TEAM_SPECTATOR && localPlayer->GetObserverMode() != OBS_MODE_DEATHCAM )
			{
				player = localPlayer;
			}
		}
		else
		{
			player = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();
		}
	}

	if ( !player )
	{
		m_infectedColorCorrectionPercent = 0.0f;
		m_thirdstrikeColorCorrectionPercent = 0.0f;
		m_ghostColorCorrectionPercent = 0.0f;
		m_zombieIntroColorCorrectionPercent = 0.0f;
		return;
	}

	bool isInfected = false;
	bool isThirdstrike = false;
	bool isGhost = false;
	bool isZombieIntro = false;

	if ( player->IsAlive() || ( spec_keep_team_cc.GetBool() && localPlayer->GetObserverMode() != OBS_MODE_DEATHCAM ) )
	{
		switch ( player->GetTeamNumber() )
		{
		case TEAM_ZOMBIE:
			if ( C_BasePlayer::IsLocalPlayer( player ) && player->IsGhost() )
			{
				isGhost = true;
			}
			else
			{
				isInfected = true;
			}
			break;
		case TEAM_SURVIVOR:
			// Don't show third strike if we're dead or our view is attached to a camera
			isThirdstrike = player->IsAlive() && player->IsOnThirdStrike() && (player->GetViewEntity() == NULL);
			isThirdstrike |= cl_force_3rd_strike.GetBool();
			break;
		}
	}
	else
	{
		// dead PZs get color correction if they're in the intro menu
		isZombieIntro = IsZombieIntroPanelOpen();
	}

	m_infectedColorCorrectionPercent = clamp( m_infectedColorCorrectionPercent + ((isInfected) ? 0.1f : -0.1f), 0.0f, 1.0f );
	m_thirdstrikeColorCorrectionPercent = clamp( m_thirdstrikeColorCorrectionPercent + ((isThirdstrike) ? 0.1f : -0.1f), 0.0f, 1.0f );
	m_ghostColorCorrectionPercent = clamp( m_ghostColorCorrectionPercent + ((isGhost) ? 0.1f : -0.1f), 0.0f, 1.0f );
	m_zombieIntroColorCorrectionPercent = clamp( m_zombieIntroColorCorrectionPercent + ((isZombieIntro) ? 0.1f : -0.1f), 0.0f, 1.0f );

	if ( m_ghostColorCorrectionPercent > 0.0f )
	{
		if ( !s_bloomTintExponentGhost )
		{
			r_bloomtintexponent.SetValue( r_bloomtintexponent_ghost.GetFloat() );
		}
		
		s_bloomTintExponentGhost = true;
	}
	else
	{
		if ( s_bloomTintExponentGhost )
		{
			r_bloomtintexponent.Revert();
		}

		s_bloomTintExponentGhost = false;
	}
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::OnRemoveColorCorrectionEntity( C_ColorCorrection *pEntity )
{
	if ( m_pActiveFXVolumeColorCorrection == pEntity )
	{
		m_pActiveFXVolumeColorCorrection = NULL;
		DevWarning( "Active FX Volume color correction entity being deleted on client\n" );
	}
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::OnColorCorrectionWeightsReset( void )
{
	UpdateColorCorrectionWeights();
	g_pColorCorrectionMgr->SetColorCorrectionWeight( m_infectedColorCorrectionHandle, m_infectedColorCorrectionPercent );
	g_pColorCorrectionMgr->SetColorCorrectionWeight( m_thirdstrikeColorCorrectionHandle, m_thirdstrikeColorCorrectionPercent );
	g_pColorCorrectionMgr->SetColorCorrectionWeight( m_ghostColorCorrectionHandle, m_ghostColorCorrectionPercent );
	g_pColorCorrectionMgr->SetColorCorrectionWeight( m_zombieIntroColorCorrectionHandle, m_zombieIntroColorCorrectionPercent );

	// Update clientside FX_volume color correction
	C_TerrorPlayer* pPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( localPlayer && localPlayer->GetTeamNumber() != TEAM_SPECTATOR && spec_keep_team_cc.GetBool()
				 && localPlayer->GetObserverMode() != OBS_MODE_DEATHCAM )
		{
			pPlayer = localPlayer;
		}
	}

	if ( !pPlayer )
	{
		return;
	}

	C_ColorCorrection* pCC = pPlayer->GetActiveColorCorrection();
	if ( pCC != m_pActiveFXVolumeColorCorrection )
	{
		if ( m_pActiveFXVolumeColorCorrection )
		{
			m_pActiveFXVolumeColorCorrection->EnableOnClient( false );
		}
		if ( pCC )
		{
			pCC->EnableOnClient( true, m_pActiveFXVolumeColorCorrection == NULL );
		}
		m_pActiveFXVolumeColorCorrection = pCC;
	}
}


//--------------------------------------------------------------------------------------------------------
float TerrorClientMode::GetColorCorrectionScale( void ) const
{
	float activeColorCorrection = MAX( m_thirdstrikeColorCorrectionPercent, m_ghostColorCorrectionPercent );
	activeColorCorrection = MAX( activeColorCorrection, m_infectedColorCorrectionPercent );
	activeColorCorrection = MAX( activeColorCorrection, m_zombieIntroColorCorrectionPercent );
	return 1.0f - activeColorCorrection;
}


//--------------------------------------------------------------------------------------------------------
PostProcessEffect_t TerrorClientMode::PostProcessEffectFromName( const char* pName ) const
{
	for ( int i = 0; i < NUM_POST_EFFECTS; i++ )
	{
		if ( V_stricmp( pName, ms_postProcessEffectNames[i] ) == 0 )
		{
			return PostProcessEffect_t( i );
		}
	}
	return NUM_POST_EFFECTS;
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::LoadPostProcessParamsFromFile( const char* pFileName )
{
	if ( !pFileName )
	{
		pFileName = "scripts/postprocess.txt";
	}

	MEM_ALLOC_CREDIT();
	KeyValues *pPPKeys = new KeyValues( "post_process" );
	if ( pPPKeys->LoadFromFile( g_pFullFileSystem, pFileName ) == false )
	{
		Warning( "Error loading postprocessing params from file %s\n" , pFileName );
		pPPKeys->deleteThis();
		return;
	}

	for ( KeyValues* pSubKeys = pPPKeys->GetFirstTrueSubKey(); pSubKeys; pSubKeys = pSubKeys->GetNextTrueSubKey() )
	{
		PostProcessEffect_t effect = PostProcessEffectFromName( pSubKeys->GetName() );
		if ( effect == NUM_POST_EFFECTS )
		{
			Warning( "Unknown postprocess effect type: %s\n", pSubKeys->GetName() );
			continue;
		}

		ms_postProcessParams[effect].fLocalContrastStrength = pSubKeys->GetFloat( "localcontrast", 0.0f );
		ms_postProcessParams[effect].fLocalContrastEdgeStrength = pSubKeys->GetFloat( "edgelocalcontrast", 0.0f );
		ms_postProcessParams[effect].fVignetteStart = pSubKeys->GetFloat( "vignettestart", 1.0f );
		ms_postProcessParams[effect].fVignetteEnd = pSubKeys->GetFloat( "vignetteend", 2.0f );
		ms_postProcessParams[effect].fVignetteBlurStrength = pSubKeys->GetFloat( "vignetteblur", 0.0f );
		ms_postProcessParams[effect].fFadeToBlackStrength = pSubKeys->GetFloat( "fadetoblack", 0.0f );
	}

	// update the currently active postprocess type with the new params
	if ( m_activePostProcessEffect < NUM_POST_EFFECTS )
	{
		m_postProcessLerpEndParams = ms_postProcessParams[ m_activePostProcessEffect ];
	}

	pPPKeys->deleteThis();
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::UpdatePostProcessingEffects()
{
	static ConVarRef survivor_incap_health( "survivor_incap_health" );

	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();

	if ( player )
	{
		if ( !player->IsIncapacitated() )
		{
			m_fSmoothHealth = float( player->GetHealth() );
		}
		else
		{
			float fHealth = float( player->GetHealth() );
			if ( fHealth > m_fSmoothHealth )
			{
				m_fSmoothHealth = fHealth;
			}
			else
			{
				m_fSmoothHealth = Lerp( 0.05f, m_fSmoothHealth, fHealth );
			}
		}
	}

	if ( !player )
	{
		PostProcessLerpTo( POST_EFFECT_DEFAULT );
	}
	else if ( player->GetViewEntity() != NULL )
	{
		// Our view is on a camera

		C_PostProcessController* pPPCtrl = player->GetActivePostProcessController();

		if ( !pPPCtrl && engine->IsLevelMainMenuBackground() )
		{
			// FIXME: In the main menu the server is unable to set up the postprocess controller for the player for some reason.
			// Just use the master controller for now.
			pPPCtrl = C_PostProcessController::GetMasterController();
		}

		if ( !pPPCtrl )
		{
			PostProcessLerpTo( POST_EFFECT_DEFAULT );
		}
		else
		{
			PostProcessLerpTo( POST_EFFECT_MAP_CONTROLLED, pPPCtrl );
		}
	}
	else if ( player->IsPounceVictim() || player->IsPummelVictim() )
	{
		if ( player->IsIncapacitated() )
		{
			// lerp towards incap state

			float fNormalizedHealth = m_fSmoothHealth / survivor_incap_health.GetFloat();
			float fRatio = clamp( -2.0f * fNormalizedHealth + 1.0f, 0.0f, 1.0f );

			PostProcessEffectParams_t incapParams;
			LerpPostProcessParam(	fRatio, incapParams, ms_postProcessParams[POST_EFFECT_POUNCED],
									ms_postProcessParams[POST_EFFECT_POUNCED_INCAP] );
			PostProcessLerpTo( POST_EFFECT_POUNCED, 0.5f, &incapParams );
		}
		else
		{
			PostProcessLerpTo( POST_EFFECT_POUNCED, 0.5f );
		}

		StartPounceShake();
	}
	else if ( player->IsHangingFromTongue() )
	{
		if ( player->IsIncapacitated() )
		{
			// lerp towards incap state
			float fNormalizedHealth = m_fSmoothHealth / survivor_incap_health.GetFloat();
			float fRatio = clamp( -4.0f * fNormalizedHealth + 1.0f, 0.0f, 1.0f );

			PostProcessEffectParams_t incapParams;
			LerpPostProcessParam(	fRatio, incapParams, ms_postProcessParams[POST_EFFECT_CHOKED],
									ms_postProcessParams[POST_EFFECT_CHOKED_INCAP] );
			PostProcessLerpTo( POST_EFFECT_POUNCED, 0.5f, &incapParams );
		}
		else
		{
			PostProcessLerpTo( POST_EFFECT_CHOKED );
		}
	}
	else if ( player->IsPerformingAction( USE_ACTION_RETURN_TO_LIFE ) )
	{
		PostProcessLerpTo( POST_EFFECT_DEFIBRILLATOR );
	}
	else if ( player->IsIncapacitatedOnGround() )
	{
		float fNormalizedHealth = m_fSmoothHealth / survivor_incap_health.GetFloat();
		PostProcessEffectParams_t incapParams;

		// lerp target params based on health state, then let DoPostProcessParamLerp() do the rest
		if ( fNormalizedHealth > 0.25f )
		{
			float fRatio = clamp( ( fNormalizedHealth - 0.25f ) / 0.75f, 0.0f, 1.0f );

			LerpPostProcessParam(	1.0f - fRatio, incapParams, ms_postProcessParams[POST_EFFECT_INCAPACITATED],
									ms_postProcessParams[POST_EFFECT_INCAPACITATED_2] );
		}
		else
		{
			float fRatio = clamp( fNormalizedHealth * 4.0f, 0.0f, 1.0f );

			LerpPostProcessParam(	1.0f - fRatio, incapParams, ms_postProcessParams[POST_EFFECT_INCAPACITATED_2],
									ms_postProcessParams[POST_EFFECT_INCAPACITATED_3] );
		}

		if ( player->IsBeingRevived() )
		{
			// roundabout way of getting the revive progress
			C_TerrorPlayer* pRevivingPlayer = player->GetRevivingPlayer();
			float fReviveProgress = 0.0f;
			if ( pRevivingPlayer )
			{
				fReviveProgress = (pRevivingPlayer->m_flSimulationTime - pRevivingPlayer->m_flProgressBarStartTime) / pRevivingPlayer->m_flProgressBarDuration;
				fReviveProgress = clamp( fReviveProgress, 0.0f, 1.0f );
			}

			//fNormalizedHealth = fReviveProgress;
			// lerp back to default state
			PostProcessEffectParams_t reviveParams;
			LerpPostProcessParam(	fReviveProgress, reviveParams, incapParams,
									ms_postProcessParams[POST_EFFECT_DEFAULT] );
			incapParams = reviveParams;
		}

		PostProcessLerpTo( POST_EFFECT_INCAPACITATED, 0.5f, &incapParams );
	}
	else if ( player->IsIT() )
	{
		// lerp target params based on health state, then let DoPostProcessParamLerp() do the rest
		float flItValue = player->GetITRemainingRatio();
		if ( flItValue < 0.5f )
		{
			flItValue = MAX( 0.0f, flItValue - cl_glow_it_timer_ratio_reduction.GetFloat() );
		}

		PostProcessEffectParams_t itParams;
		LerpPostProcessParam( flItValue, itParams, ms_postProcessParams[POST_EFFECT_DEFAULT], ms_postProcessParams[POST_EFFECT_IT] );
		PostProcessLerpTo( POST_EFFECT_IT, 0.25f, &itParams );
	}
	else if ( player->IsAdrenalineActive() )
	{
		PostProcessLerpTo( POST_EFFECT_ADRENALINE );
	}
	else if ( !m_pillsUsedTimer.IsElapsed() )
	{
		PostProcessEffectParams_t pillParams;
		PostProcessEffectParams_t defaultParams;
		GetDefaultPostProcessingParams( player, &defaultParams );

		PostProcessEffect_t effectType;
		float fFadeTime;
		if ( m_pillsUsedTimer.GetRemainingRatio() > 0.8f )
		{
			effectType = POST_EFFECT_TOOK_PILLS;
			fFadeTime = 0.2f;
		}
		else
		{
			effectType = POST_EFFECT_TOOK_PILLS_2;
			fFadeTime = 1.0f;
		}
		memcpy( &pillParams, &ms_postProcessParams[ effectType ], sizeof( PostProcessEffectParams_t ) );
		pillParams.fLocalContrastStrength = clamp( defaultParams.fLocalContrastStrength + pillParams.fLocalContrastStrength, -0.3f, 3.0f );
		pillParams.fLocalContrastEdgeStrength = clamp( defaultParams.fLocalContrastEdgeStrength + pillParams.fLocalContrastEdgeStrength, -0.3f, 3.0f );
		PostProcessLerpTo( effectType, fFadeTime, &pillParams );
	}
	else if ( !m_healedTimer.IsElapsed() )
	{
		PostProcessEffectParams_t healParams;
		PostProcessEffectParams_t defaultParams;
		GetDefaultPostProcessingParams( player, &defaultParams );
		memcpy( &healParams, &ms_postProcessParams[ POST_EFFECT_HEALED ], sizeof( PostProcessEffectParams_t ) );
		healParams.fLocalContrastStrength = clamp( defaultParams.fLocalContrastStrength + healParams.fLocalContrastStrength, -0.3f, 3.0f );
		healParams.fLocalContrastEdgeStrength = clamp( defaultParams.fLocalContrastEdgeStrength + healParams.fLocalContrastEdgeStrength, -0.3f, 3.0f );

		PostProcessLerpTo( POST_EFFECT_HEALED, 0.5f, &healParams );
	}
	else if ( player->IsOnThirdStrike() || cl_force_3rd_strike.GetBool() )
	{
		PostProcessLerpTo( POST_EFFECT_3RD_STRIKE, 0.3f );
	}
	else if ( player->GetIntensity() >= 1.0f )
	{
		PostProcessEffectParams_t defaultParams;
		GetDefaultPostProcessingParams( player, &defaultParams );

		// treat the local contrast part of the high stress params as additive to the base values,
		// but clamp them to a reasonable max contrast
		PostProcessEffectParams_t stressParams;
		memcpy( &stressParams, &ms_postProcessParams[ POST_EFFECT_HIGH_STRESS ], sizeof( PostProcessEffectParams_t ) );
		stressParams.fLocalContrastStrength = clamp( defaultParams.fLocalContrastStrength + stressParams.fLocalContrastStrength, -0.3f, 1.5f );
		stressParams.fLocalContrastEdgeStrength = clamp( defaultParams.fLocalContrastEdgeStrength + stressParams.fLocalContrastEdgeStrength, -0.3f, 1.5f );
		
		PostProcessLerpTo( POST_EFFECT_HIGH_STRESS, 2.0f, &stressParams );
	}
	else if ( player->GetEffectEntity() != NULL )
	{
		PostProcessLerpTo( POST_EFFECT_ON_FIRE );
	}
	else
	{
		C_PostProcessController* pPPCtrl = player->GetActivePostProcessController();

		if ( !pPPCtrl && engine->IsLevelMainMenuBackground() )
		{
			// FIXME: In the main menu the server is unable to set up the postprocess controller for the player for some reason.
			// Just use the master controller for now.
			pPPCtrl = C_PostProcessController::GetMasterController();
		}

		if ( !pPPCtrl )
		{
			PostProcessLerpTo( POST_EFFECT_DEFAULT );
		}
		else
		{
			PostProcessLerpTo( POST_EFFECT_MAP_CONTROLLED, pPPCtrl );
		}
	}

	DoPostProcessParamLerp();

	// Apply params to postprocessing code
	SetPostProcessParams( m_postProcessCurrentParams.fLocalContrastStrength,
						  m_postProcessCurrentParams.fLocalContrastEdgeStrength,
						  m_postProcessCurrentParams.fVignetteStart,
						  m_postProcessCurrentParams.fVignetteEnd,
						  m_postProcessCurrentParams.fVignetteBlurStrength,
						  m_postProcessCurrentParams.fFadeToBlackStrength,
						  m_postProcessCurrentParams.fGrainStrength,
						  m_postProcessCurrentParams.fTopVignetteStrength );

	if (	m_activePostProcessEffect == POST_EFFECT_POUNCED ||
			m_activePostProcessEffect == POST_EFFECT_POUNCED_INCAP )
	{
	}
	else
	{
		StopPounceShake();
	}
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::StartPounceShake()
{
	if ( !m_bShakeActive )
	{
		// camera shake
		ScreenShake_t shake;

		shake.command	= SHAKE_START;
		shake.amplitude = 0.1f; //t_amp.GetFloat();
		shake.frequency = 100.0f; //t_freq.GetFloat();
		shake.duration	= 100000.0f; //t_dur.GetFloat();

		//GetViewEffects()->Shake( shake );
		m_bShakeActive = true;
	}
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::StopPounceShake()
{
	if ( m_bShakeActive )
	{
		ScreenShake_t shake;

		shake.command	= SHAKE_STOP;
		shake.amplitude = 0.0f;
		shake.frequency = 0.0f;
		shake.duration	= 0.0f;

		//GetViewEffects()->Shake( shake );
		m_bShakeActive = false;
	}
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::PostProcessLerpTo( PostProcessEffect_t effectID, float fFadeDuration, const PostProcessEffectParams_t* pTargetParams )
{
	if ( m_activePostProcessEffect == effectID )
	{
		// the target params might still be updated
		if ( pTargetParams )
		{
			// Don't copy fGrainStrength and fTopVignetteStrength on purpose. These params only come from postprocess controllers in the map
			m_postProcessLerpEndParams.fLocalContrastStrength = pTargetParams->fLocalContrastStrength;
			m_postProcessLerpEndParams.fLocalContrastEdgeStrength = pTargetParams->fLocalContrastEdgeStrength;
			m_postProcessLerpEndParams.fVignetteStart = pTargetParams->fVignetteStart;
			m_postProcessLerpEndParams.fVignetteEnd = pTargetParams->fVignetteEnd;
			m_postProcessLerpEndParams.fVignetteBlurStrength = pTargetParams->fVignetteBlurStrength;
			m_postProcessLerpEndParams.fFadeToBlackStrength = pTargetParams->fFadeToBlackStrength;
		}
		return;
	}

	m_activePostProcessEffect = effectID;
	m_pActivePostProcessController = NULL;
	m_postProcessEffectCountdown.Start( fFadeDuration );
	m_postProcessLerpStartParams = m_postProcessCurrentParams;
	if ( pTargetParams )
	{
		// Don't copy fGrainStrength and fTopVignetteStrength on purpose. These params only come from postprocess controllers in the map
		m_postProcessLerpEndParams.fLocalContrastStrength = pTargetParams->fLocalContrastStrength;
		m_postProcessLerpEndParams.fLocalContrastEdgeStrength = pTargetParams->fLocalContrastEdgeStrength;
		m_postProcessLerpEndParams.fVignetteStart = pTargetParams->fVignetteStart;
		m_postProcessLerpEndParams.fVignetteEnd = pTargetParams->fVignetteEnd;
		m_postProcessLerpEndParams.fVignetteBlurStrength = pTargetParams->fVignetteBlurStrength;
		m_postProcessLerpEndParams.fFadeToBlackStrength = pTargetParams->fFadeToBlackStrength;
	}
	else
	{
		// Don't copy fGrainStrength and fTopVignetteStrength on purpose. These params only come from postprocess controllers in the map
		m_postProcessLerpEndParams.fLocalContrastStrength = ms_postProcessParams[ effectID ].fLocalContrastStrength;
		m_postProcessLerpEndParams.fLocalContrastEdgeStrength = ms_postProcessParams[ effectID ].fLocalContrastEdgeStrength;
		m_postProcessLerpEndParams.fVignetteStart = ms_postProcessParams[ effectID ].fVignetteStart;
		m_postProcessLerpEndParams.fVignetteEnd = ms_postProcessParams[ effectID ].fVignetteEnd;
		m_postProcessLerpEndParams.fVignetteBlurStrength = ms_postProcessParams[ effectID ].fVignetteBlurStrength;
		m_postProcessLerpEndParams.fFadeToBlackStrength = ms_postProcessParams[ effectID ].fFadeToBlackStrength;
	}
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::PostProcessLerpTo( PostProcessEffect_t effectID, const C_PostProcessController* pPostProcessController )
{
	Assert( pPostProcessController );

	m_activePostProcessEffect = effectID;

	if ( m_pActivePostProcessController != pPostProcessController )
	{
		m_pActivePostProcessController = pPostProcessController;
		// Make sure to never pass in 0, because m_postProcessEffectCountdown.GetRemainingRatio() can return -inf in this case.
		m_postProcessEffectCountdown.Start( MAX( pPostProcessController->m_fFadeTime, 0.001f ) );
		m_postProcessLerpStartParams = m_postProcessCurrentParams;
	}

	m_postProcessLerpEndParams.fLocalContrastStrength = pPostProcessController->m_fLocalContrastStrength;
	m_postProcessLerpEndParams.fLocalContrastEdgeStrength = pPostProcessController->m_fLocalContrastEdgeStrength;
	m_postProcessLerpEndParams.fVignetteStart = pPostProcessController->m_fVignetteStart;
	m_postProcessLerpEndParams.fVignetteEnd = pPostProcessController->m_fVignetteEnd;
	m_postProcessLerpEndParams.fVignetteBlurStrength = pPostProcessController->m_fVignetteBlurStrength;
	m_postProcessLerpEndParams.fFadeToBlackStrength = pPostProcessController->m_fFadeToBlackStrength;
	m_postProcessLerpEndParams.fGrainStrength = pPostProcessController->m_fGrainStrength;
	m_postProcessLerpEndParams.fTopVignetteStrength = pPostProcessController->m_fTopVignetteStrength;
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::DoPostProcessParamLerp()
{
	float fAmount = 1.0f - m_postProcessEffectCountdown.GetRemainingRatio();

#define PP_LERP(x) m_postProcessCurrentParams.x = Lerp( fAmount, m_postProcessLerpStartParams.x, m_postProcessLerpEndParams.x )
	PP_LERP( fLocalContrastStrength );
	PP_LERP( fLocalContrastEdgeStrength );
	PP_LERP( fVignetteStart );
	PP_LERP( fVignetteEnd );
	PP_LERP( fVignetteBlurStrength );
	PP_LERP( fFadeToBlackStrength );
	PP_LERP( fGrainStrength );
	PP_LERP( fTopVignetteStrength );
#undef PP_LERP
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::LerpPostProcessParam( float fAmount, PostProcessEffectParams_t& result, const PostProcessEffectParams_t& from,
												const PostProcessEffectParams_t& to ) const
{
#define PP_LERP(x) result.x = Lerp( fAmount, from.x, to.x )
	PP_LERP( fLocalContrastStrength );
	PP_LERP( fLocalContrastEdgeStrength );
	PP_LERP( fVignetteStart );
	PP_LERP( fVignetteEnd );
	PP_LERP( fVignetteBlurStrength );
	PP_LERP( fFadeToBlackStrength );
	PP_LERP( fGrainStrength );
	PP_LERP( fTopVignetteStrength );
#undef PP_LERP
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::GetDefaultPostProcessingParams( C_TerrorPlayer* pPlayer, PostProcessEffectParams_t* pParams )
{
	Assert( pParams );

	C_PostProcessController* pPPCtrl = NULL;
	if ( pPlayer )
	{
		pPPCtrl = pPlayer->GetActivePostProcessController();
	}

	if ( pPPCtrl )
	{
		pParams->fLocalContrastStrength = pPPCtrl->m_fLocalContrastStrength;
		pParams->fLocalContrastEdgeStrength = pPPCtrl->m_fLocalContrastEdgeStrength;
		pParams->fVignetteStart = pPPCtrl->m_fVignetteStart;
		pParams->fVignetteEnd = pPPCtrl->m_fVignetteEnd;
		pParams->fVignetteBlurStrength = pPPCtrl->m_fVignetteBlurStrength;
		pParams->fFadeToBlackStrength= pPPCtrl->m_fFadeToBlackStrength;
		pParams->fGrainStrength = pPPCtrl->m_fGrainStrength;
		pParams->fTopVignetteStrength = pPPCtrl->m_fTopVignetteStrength;
	}
	else
	{
		memcpy( pParams, &ms_postProcessParams[ POST_EFFECT_DEFAULT ], sizeof( PostProcessEffectParams_t ) );
	}
}


//--------------------------------------------------------------------------------------------------------
class BloodRemovalAndRagdollCleanup
{
public:
	bool operator()( C_BasePlayer *player )
	{
		if ( player->ParticleProp() )
		{
			player->ParticleProp()->StopParticlesNamed( "blood_bleedout", true );
			player->ParticleProp()->StopParticlesNamed( "blood_incapacitated", true );
		}

		player->ClearRagdoll();

		return true;
	}
};

void IN_ClearDuckToggle();

void TerrorClientMode::WriteSurvivalLeaderboardStats( uint64 uiRoundTime )
{
	if ( !g_pMatchFramework )
		return;

	if ( !uiRoundTime )
		return;

	if ( IsPC() )
	{
		// Don't report stats if cheats are on
		static ConVarRef sv_cheats( "sv_cheats" );
		if ( sv_cheats.IsValid() && sv_cheats.GetBool() )
			return;
	}

	if ( !TerrorGameRules() )
		return;

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
		return;

	// Use leaderboard for game mode and map name
	char chLeaderboardName[128] = {0};
	if ( !TerrorGameRules()->GetSurvivalLeaderboardName( chLeaderboardName, ARRAYSIZE( chLeaderboardName ) ) )
		return;

	//
	// Prepare survival leaderboard data
	//
	KeyValues *pLeaderboardData = new KeyValues( "Leaderboard" );
	KeyValues::AutoDelete autodelete( pLeaderboardData );

	KeyValues *pView = new KeyValues( chLeaderboardName );
	pLeaderboardData->AddSubKey( pView );

	// Set best time
	pView->SetUint64( "besttime", uiRoundTime );
	CArrayAutoPtr< char > spPayload;
	
	if ( IsPC() )
	{
		MEM_ALLOC_CREDIT();
		
		// PC is allowed to add payload to leaderboard data
		const int maxPayloadBytes = 256;					// Steam maximum size of leaderboard payload
		char *pvPayload = new char[ maxPayloadBytes ];
		spPayload.Attach( pvPayload );						// automatically free the payload buffer unless we guarantee that ownership was transferred to leaderboard writing system
		memset( pvPayload, 0, maxPayloadBytes );
		CUtlBuffer bufPayload( pvPayload, maxPayloadBytes );
		bufPayload.ActivateByteSwapping( !CByteswap::IsMachineBigEndian() );	// network-endian payload

		//
		// Payload layout:
		//	version			[ uint8 ]
		//	4 xuids			[ 4 x uint64 ]
		//	commons			[ uint16 ]
		//	smokers			[ uint8 ]
		//	hunters			[ uint8 ]
		//	boomers			[ uint8 ]
		//	chargers		[ uint8 ]
		//	spitters		[ uint8 ]
		//	jockeys			[ uint8 ]
		//	tanks			[ uint8 ]
		//	medkits			[ uint8 ]
		//	pills			[ uint8 ]
		//	adrenalines		[ uint8 ]
		//	defibs			[ uint8 ]
		//

		//
		// Version
		//
		bufPayload.PutUnsignedChar( 1 );

		// Teammates
		int iTeammateIndex = 0;
		for ( int i = 1; i <= MAX_PLAYERS && iTeammateIndex < 4; ++ i )
		{
			C_BasePlayer *pPlayer = UTIL_PlayerByIndex(i);
			if ( !pPlayer || !g_PR->IsConnected( i ) )
				continue;
				
			if ( pPlayer->IsBot() )
				continue;

			if ( pPlayer->GetTeamNumber() != TEAM_SURVIVOR )
				continue;
			
			player_info_t pi;
			if ( !engine->GetPlayerInfo( i, &pi ) )
				continue;
			if ( !pi.xuid )
				continue;
			
			// Emit player XUID
			bufPayload.PutInt64( pi.xuid );
			++ iTeammateIndex;
		}
		for ( ; iTeammateIndex < 4; ++ iTeammateIndex )
		{
			// Emit NULL XUIDs
			bufPayload.PutInt64( 0ull );
		}

		//
		// Infected kills
		//
		CStatCollection stats;
		stats.Init( STAT_RANGE_CHECKPOINT, TEAM_SURVIVOR );

		bufPayload.PutUnsignedShort( clamp( stats.GetStatScore( STAT_MOST_COMMON_INFECTED_KILLED ), 0, SHRT_MAX ) );
		bufPayload.PutUnsignedChar( clamp( stats.GetStatScore( STAT_MOST_SMOKERS_KILLED ), 0, UCHAR_MAX ) );
		bufPayload.PutUnsignedChar( clamp( stats.GetStatScore( STAT_MOST_HUNTERS_KILLED ), 0, UCHAR_MAX ) );
		bufPayload.PutUnsignedChar( clamp( stats.GetStatScore( STAT_MOST_BOOMERS_KILLED ), 0, UCHAR_MAX ) );
		bufPayload.PutUnsignedChar( clamp( stats.GetStatScore( STAT_MOST_CHARGERS_KILLED ), 0, UCHAR_MAX ) );
		bufPayload.PutUnsignedChar( clamp( stats.GetStatScore( STAT_MOST_SPITTERS_KILLED ), 0, UCHAR_MAX ) );
		bufPayload.PutUnsignedChar( clamp( stats.GetStatScore( STAT_MOST_JOCKEYS_KILLED ), 0, UCHAR_MAX ) );
		bufPayload.PutUnsignedChar( clamp( stats.GetStatScore( STAT_MOST_TANKS_KILLED ), 0, UCHAR_MAX ) );
		bufPayload.PutUnsignedChar( clamp( stats.GetStatScore( STAT_MOST_MEDKITS_USED ), 0, UCHAR_MAX ) );
		bufPayload.PutUnsignedChar( clamp( stats.GetStatScore( STAT_MOST_PILLS_USED ), 0, UCHAR_MAX ) );
		bufPayload.PutUnsignedChar( clamp( stats.GetStatScore( STAT_MOST_ADRENALINES_USED ), 0, UCHAR_MAX ) );
		bufPayload.PutUnsignedChar( clamp( stats.GetStatScore( STAT_MOST_DEFIBRILLATORS_USED ), 0, UCHAR_MAX ) );

		//
		// Set the payload info
		//
		pView->SetPtr( ":payloadptr", pvPayload );
		pView->SetInt( ":payloadsize", bufPayload.TellPut() );
	}

	FOR_EACH_VALID_SPLITSCREEN_PLAYER( iSlot )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( iSlot );
		if ( !localPlayer )
			continue;

		// Must have played the entire round to report stats
		if ( !localPlayer->WasPresentAtSurvivalStart() )
			continue;

#ifdef _X360
		int iCtrlr = XBX_GetUserId( iSlot );
#else
		int iCtrlr = 0;
#endif

		IPlayerLocal *pPlayer = g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetLocalPlayer( iCtrlr );
		if ( !pPlayer )
			continue;
		
		pPlayer->UpdateLeaderboardData( pLeaderboardData );

		if ( IsPC() )
		{
			// PC will only update single local Steam player's leaderboard data,
			// payload is now owned by async leaderboard write operation
			spPayload.Detach();
			return;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::FireGameEvent( IGameEvent *event )
{
	const char *eventname = event->GetName();

	if ( !eventname || !eventname[0] )
		return;

	if ( Q_strcmp( "player_death", eventname ) == 0 || 
		Q_strcmp( "player_team", eventname ) == 0 )
	{
		C_BasePlayer *pPlayer = USERID2PLAYER( event->GetInt("userid") );
		if ( C_BasePlayer::IsLocalPlayer( pPlayer ) )
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );
			if ( pPlayer == C_BasePlayer::GetLocalPlayer() )
			{
				// we just died, unduck
				IN_ClearDuckToggle();
			}
		}
	}
	else if ( Q_strcmp( "round_end", eventname ) == 0 ||
				Q_strcmp( "round_start", eventname ) == 0 )
	{
		FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
			GetViewEffects()->ClearAllShakes();
			IN_ClearDuckToggle();
		}
	}


	if ( GetSplitScreenPlayerSlot() != event->GetInt( "splitscreenplayer" ) )
		return;

	if ( Q_strcmp( "round_start_pre_entity", eventname ) == 0 )
	{
		// Clean up any existing particle effects - cleans up blood pools and other 
		// persistent effects that otherwise would be duplicated on round restarts
		ParticleMgr()->RemoveOldParticleEffects( 8.0f );
	}
	else if ( Q_strcmp( "round_start", eventname ) == 0 )
	{
		// reset the pointer to the active volume to make sure everything gets reinitialized on the first frame
		m_pActiveFXVolumeColorCorrection = NULL;
		m_pActivePostProcessController = NULL;

		BloodRemovalAndRagdollCleanup scrub;
		ForEachPlayer( scrub );

		FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
			GetClientMode()->ClearBlurFade();
		}

		C_BaseEntity *entity = ClientEntityList().FirstBaseEntity();
		while ( entity )
		{
			C_BaseEntity *nextEntity = ClientEntityList().NextBaseEntity( entity );

			if ( entity->m_bClientSideRagdoll )
			{
				if ( FStrEq( entity->GetClassname(), "class C_ClientRagdoll" ) )
				{
					entity->SUB_Remove();
				}
			}

			entity = nextEntity;
		}

		C_TerrorPlayer::ResetPerformanceStats();
	}
	else if ( Q_strcmp( "round_end", eventname ) == 0 )
	{
		int iReason = event->GetInt( "reason" );
		if ( iReason == SCENARIO_SURVIVAL_RESTART )
		{
			uint64 iRoundTime = (uint64) floorf( ( event->GetFloat( "time" ) + 0.005f ) * 100 );
			WriteSurvivalLeaderboardStats( iRoundTime );
		}

		C_TerrorPlayer::SavePerformanceStats( C_TerrorPlayer::PLAYER_STATS_REASON_ROUNDEND, ( ScenarioRestartReason ) iReason );
	}
	else if ( !Q_stricmp( "survival_goal_reached", eventname ) )
	{
		int userid = event->GetInt( "userid" );
		C_BasePlayer *pPlayer = UTIL_PlayerByUserId( userid );
		if ( pPlayer && pPlayer->IsLocalPlayer( pPlayer ) )
		{
			uint64 iRoundTime = (uint64) floorf( ( TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR ) + 0.005f ) * 100 );
			WriteSurvivalLeaderboardStats( iRoundTime );
		}
	}
	else if ( Q_strcmp( "player_connect", eventname ) == 0 || Q_strcmp( "player_disconnect", eventname ) == 0 )
	{
		if ( event->GetBool( "bot" ) && V_stristr( event->GetString( "name" ), "Zombie" ) )
			return;

		// Fall through to base class for the rest of player_connect/player_disconnect processing
	}
	else if ( FStrEq( eventname, "pills_used" ) )
	{
		C_TerrorPlayer* pHealedPlayer = static_cast<C_TerrorPlayer *>( UTIL_PlayerByUserId( event->GetInt( "subject" ) ) );
		if( pHealedPlayer == C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer() )
		{
			m_pillsUsedTimer.Start( 2.0f );
		}
	}
	else if ( FStrEq( eventname, "heal_success" ) )
	{
#if !defined(NO_STEAM) && defined(USE_CEG)
		Steamworks_TestSecret(); 
		Steamworks_SelfCheck(); 
#endif
		C_TerrorPlayer* pHealedPlayer = static_cast<C_TerrorPlayer *>( UTIL_PlayerByUserId( event->GetInt( "subject" ) ) );
		if( pHealedPlayer == C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer() )
		{
			m_healedTimer.Start( 3.0f );
		}
	}

	BaseClass::FireGameEvent( event );
}

//--------------------------------------------------------------------------------------------------------
bool IsWallhackVisionActive( int teamNumber )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

	C_TerrorPlayer *localOrSpectatedPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();
	if ( !localPlayer || !localOrSpectatedPlayer )
		return false;

	if( localPlayer->GetObserverMode() == OBS_MODE_ROAMING )
		return false;

	return localOrSpectatedPlayer->GetTeamNumber() == teamNumber;
}

//--------------------------------------------------------------------------------------------------------
bool TerrorClientMode::GetUsableItemGlowColor( float * RESTRICT r, float * RESTRICT g, float * RESTRICT b ) const
{
	*r = 0.0f;
	*g = 0.0f;
	*b = 0.0f;

	C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();
	if ( pLocalPlayer == NULL )
		return false;

	if ( GetColorCorrectionScale() < 1.0f )
	{
		if ( sv_disable_glow_faritems.GetBool() )
		{
			if ( pLocalPlayer->IsA( ZOMBIE_TANK ) || pLocalPlayer->GetUseTarget() == 0 )
				return false;
		}

		if ( cl_colorblind.GetInt() == 2 )
		{
			*r = ThirdStrikeItemGlowColorBlindRed.GetFloat();
			*g = ThirdStrikeItemGlowColorBlindGreen.GetFloat();
			*b = ThirdStrikeItemGlowColorBlindBlue.GetFloat();
		}
		else
		{
			*r = ThirdStrikeItemGlowRed.GetFloat();
			*g = ThirdStrikeItemGlowGreen.GetFloat();
			*b = ThirdStrikeItemGlowBlue.GetFloat();
		}
	}
	else if ( !pLocalPlayer->IsA( ZOMBIE_TANK ) && pLocalPlayer->GetUseTarget() > 0 )
	{
		*r = ItemGlowRed.GetFloat();
		*g = ItemGlowGreen.GetFloat();
		*b = ItemGlowBlue.GetFloat();
	}
	else if ( pLocalPlayer->GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( cl_colorblind.GetInt() == 2 )
		{
			*r = AbilityGlowColorBlindRed.GetFloat();
			*g = AbilityGlowColorBlindGreen.GetFloat();
			*b = AbilityGlowColorBlindBlue.GetFloat();
		}
		else
		{
			*r = AbilityGlowRed.GetFloat();
			*g = AbilityGlowGreen.GetFloat();
			*b = AbilityGlowBlue.GetFloat();
		}
	}
	else
	{
		if ( sv_disable_glow_faritems.GetBool() )
			return false;

		*r = FarItemGlowRed.GetFloat();
		*g = FarItemGlowGreen.GetFloat();
		*b = FarItemGlowBlue.GetFloat();
	}

	if ( IsX360() )
	{
		*r = SrgbGammaTo360Gamma( *r );
		*g = SrgbGammaTo360Gamma( *g );
		*b = SrgbGammaTo360Gamma( *b );
	}

	*r *= GlowBrightness.GetFloat();
	*g *= GlowBrightness.GetFloat();
	*b *= GlowBrightness.GetFloat();
	return true;
}

//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::GetPropGlowColor( float * RESTRICT r, float * RESTRICT g, float * RESTRICT b ) const
{
	*r = FarItemGlowRed.GetFloat();
	*g = FarItemGlowGreen.GetFloat();
	*b = FarItemGlowBlue.GetFloat();

	if ( IsX360() )
	{
		*r = SrgbGammaTo360Gamma( *r );
		*g = SrgbGammaTo360Gamma( *g );
		*b = SrgbGammaTo360Gamma( *b );
	}

	*r *= GlowBrightness.GetFloat();
	*g *= GlowBrightness.GetFloat();
	*b *= GlowBrightness.GetFloat();
}

//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::GetTargetGasNozzleGlowColor( float * RESTRICT r, float * RESTRICT g, float * RESTRICT b ) const 
{
	*r = ItemGlowRed.GetFloat();
	*g = ItemGlowGreen.GetFloat();
	*b = ItemGlowBlue.GetFloat();

	if ( IsX360() )
	{
		*r = SrgbGammaTo360Gamma( *r );
		*g = SrgbGammaTo360Gamma( *g );
		*b = SrgbGammaTo360Gamma( *b );
	}

	*r *= GlowBrightness.GetFloat();
	*g *= GlowBrightness.GetFloat();
	*b *= GlowBrightness.GetFloat();
}

//--------------------------------------------------------------------------------------------------------
static void SetRenderTargetAndViewPort( ITexture *rt, int w, int h )
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->SetRenderTarget(rt);
	pRenderContext->Viewport(0,0,w,h);
}


//--------------------------------------------------------------------------------------------------------
class InfectedGlowForPZ
{
public:
	InfectedGlowForPZ( C_TerrorPlayer *us, const bool bShouldRender ) : m_us(us), bRender(bShouldRender), bFoundSomethingToRender(false) 
	{ 
	}

	bool operator()( CBaseCombatCharacter *them )
	{
		if ( m_us->GetTeamNumber() != TEAM_ZOMBIE )	// this is for PZs only
			return false;

		if ( them->GetTeamNumber() != TEAM_ZOMBIE )
			return true;

		if ( them->GetClass() != ZOMBIE_WITCH )	// just glowing witches for now..
			return true;

		if ( them->IsDormant() )
			return true;

		if ( !them->IsAlive() )
			return true;

		float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
		them->GetGlowColor( &r, &g, &b, &a );
		if ( a <= 0.0f )
			return true;

		bFoundSomethingToRender = true;

		if ( !bRender )		// found something to render, so
			return false;	// we can stop iterating

		float vGlowColor[4] = { r, g, b, a };
		render->SetBlend( vGlowColor[3] );
		render->SetColorModulation( vGlowColor ); // This only sets rgb, not alpha

		RenderableInstance_t instance;
		instance.m_nAlpha = (uint8)( vGlowColor[3] * 255.0f );

		them->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );

		return true;
	}

	const C_TerrorPlayer *m_us;
	const bool bRender;
	bool bFoundSomethingToRender;
};

//--------------------------------------------------------------------------------------------------------
bool TerrorClientMode::RenderGlowModels( const CViewSetup *pSetup, CMatRenderContextPtr &pRenderContext )
{
	//==========================================================================================//
	// This renders solid pixels with the correct coloring for each object that needs the glow.	//
	// After this function returns, this image will then be blurred and added into the frame	//
	// buffer with the objects stenciled out.													//
	//==========================================================================================//

	for ( int nLoop = 0; nLoop < 2; nLoop++ ) // First loop checks if we need to do glows at all, second loop draws
	{
		bool bFoundSomethingToRender = false;
		bool bRender = ( nLoop == 1 ) ? true : false;

		// Push RT
		if ( bRender )
		{
			pRenderContext->PushRenderTargetAndViewport();
		}

		// Save modulation color and blend
		Vector vOrigColor;
		render->GetColorModulation( vOrigColor.Base() );
		float flOrigBlend = render->GetBlend();

		// Get pointer to FullFrameFB
		ITexture *pRtFullFrame = NULL;
		ITexture *pRtGlowTexture360 = NULL;
		if ( bRender )
		{
			pRtFullFrame = materials->FindTexture( "_rt_FullFrameFB", TEXTURE_GROUP_RENDER_TARGET );

			if ( IsX360() )
			{
				pRtGlowTexture360 = materials->FindTexture( "_rt_Glows360", TEXTURE_GROUP_RENDER_TARGET );
				SetRenderTargetAndViewPort( pRtGlowTexture360, GLOW_360_RT_WIDTH, GLOW_360_RT_HEIGHT );
			}
			else
			{
				SetRenderTargetAndViewPort( pRtFullFrame, pSetup->width, pSetup->height );
			}

			pRenderContext->ClearColor3ub( 0, 0, 0 );
			pRenderContext->ClearBuffers( true, false, false );
		}

		// Set override material for glow color
		IMaterial *pMatGlowColor = NULL;
		if ( bRender )
		{
			pMatGlowColor = materials->FindMaterial( "dev/glow_color", TEXTURE_GROUP_OTHER, true );
			g_pStudioRender->ForcedMaterialOverride( pMatGlowColor );
		}

		//==================//
		// Draw the players //
		//==================//
		for ( int i = 1; i <= MAX_PLAYERS; ++i )
		{
			C_TerrorPlayer *player = static_cast<C_TerrorPlayer *>( UTIL_PlayerByIndex( i ) );

			if ( player == NULL )
				continue;

			if ( !player->IsPlayer() )
				continue;

			if ( player->IsDormant() )
				continue;

			if( !g_PR->IsConnected( i ) )
				continue;

			float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
			player->GetGlowColor( &r, &g, &b, &a );
			if ( a <= 0.0f )
				continue;

			// At this point, we know we're going to render, so if in the first main loop, break out and start rendering for real
			if ( !bRender )
			{
				bFoundSomethingToRender = true;
				break;
			}

			if ( GlowDebug.GetBool() )
			{
				SurvivorCharacterType character = player->GetCharacter();
				engine->Con_NPrintf( 10+character, "Character %d: %.2f %.2f %.2f %.2f", character, r, g, b, a );
			}

			float vGlowColor[4] = { r*a, g*a, b*a, a };
			render->SetBlend(1.0);
			render->SetColorModulation( vGlowColor ); // This only sets rgb, not alpha

			RenderableInstance_t instance;
			instance.m_nAlpha = (uint8)( vGlowColor[3] * 255.0f );

			player->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );

			// Draw all player attachments
			if ( player->IsOnASurvivorTeam() )
			{
				CBaseEntity *pAttachment = player->FirstMoveChild();
				while ( pAttachment )
				{
					// Jockeys are attached, but draw their own glows, so only add to the list if it's not a jockey
					C_TerrorPlayer *pTerrorPlayer = ToTerrorPlayer( pAttachment );
					if ( !pTerrorPlayer || !pTerrorPlayer->IsJockeyAttacker() )
					{
						pAttachment->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );
					}
					pAttachment = pAttachment->NextMovePeer();
				}
			}
		}

		if ( !bRender && bFoundSomethingToRender )
		{
			continue;
		}

		//============//
		// Use Target //
		//============//
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();
		int useIndex = localPlayer->GetPotentialUseTarget();
		if ( useIndex > 0 )
		{
			C_BaseEntity *pEnt = cl_entitylist->GetEnt( useIndex );

			// A weapon can persist as our potential use target for a couple of frames
			// after we've picked it up, which causes the glow to fill the entire screen.
			if ( pEnt == localPlayer->GetActiveWeapon() )
			{
				pEnt = NULL;
			}

			if ( pEnt && pEnt != localPlayer->GetUseEntity() )
			{
				if ( bRender )
				{
					bool do_render = true;

					float glow_mult = 1.0f;
					if (pEnt->GetGlowBackfaceMult() > 0)
					{
						QAngle ent_angles = pEnt->GetAbsAngles();
						Vector delta_pos = localPlayer->GetAbsOrigin() - pEnt->GetAbsOrigin();
						Vector ent_forward;
						AngleVectors(ent_angles, &ent_forward, NULL, NULL);
						vec_t dotval = DotProduct( ent_forward, delta_pos);
						if (dotval < 0)
						{
							glow_mult = pEnt->GetGlowBackfaceMult();
							if ( glow_mult == 0.0f )
								do_render = false;
						}
					}
					if (do_render)
					{
						float vGlowColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
						if ( GetUsableItemGlowColor( &vGlowColor[0], &vGlowColor[1], &vGlowColor[2] ) )
						{
							render->SetBlend( 1.0f );

							if (glow_mult != 1.0f )
							{
								vGlowColor[0] *= glow_mult;
								vGlowColor[1] *= glow_mult;
								vGlowColor[2] *= glow_mult;
							}

							render->SetColorModulation( vGlowColor ); // This only sets rgb, not alpha

							RenderableInstance_t instance;
							instance.m_nAlpha = 255;

							pEnt->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );
						}
					}
				}
				else
				{
					bFoundSomethingToRender = true;
				}
			}
		}

		if ( !bRender && bFoundSomethingToRender )
		{
			continue;
		}

		//===============================//
		// Other forced prop glows
		//===============================//
		GlowList_t &vecGlows = GetGlowManager()->GetGlowList();
		FOR_EACH_VEC( vecGlows, iter )
		{
			CGlowProperty *pGlow = vecGlows[iter];
			if ( !pGlow->IsGlowing() )
				continue;

			if ( pGlow->GetGlowTeam() != TEAM_ANY && localPlayer->GetTeamNumber() != pGlow->GetGlowTeam() )
				continue;

			float glow_mult = 1.0f;

			C_BaseEntity *pEnt = pGlow->GetOuter();
			if (pEnt->GetGlowBackfaceMult() <= 1.0f)
			{
				QAngle ent_angles = pEnt->GetAbsAngles();
				Vector delta_pos = localPlayer->GetAbsOrigin() - pEnt->GetAbsOrigin();
				Vector ent_forward;
				AngleVectors(ent_angles, &ent_forward, NULL, NULL);
				vec_t dotval = DotProduct( ent_forward, delta_pos);
				if (dotval < 0)
				{
					glow_mult = pEnt->GetGlowBackfaceMult();
					if ( glow_mult == 0.0f )
						continue;
				}
			}

			if ( bRender )
			{
				float vGlowColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
				GetPropGlowColor( &vGlowColor[0], &vGlowColor[1], &vGlowColor[2] );

				pGlow->GetGlowColorOverrideNormalized( &vGlowColor[0], &vGlowColor[1], &vGlowColor[2] );

				if ( vecGlows[iter]->GetOuter() == localPlayer->GetTargetGasNozzle() )				// override color when gas nozzle is within usable range
				{
					GetTargetGasNozzleGlowColor( &vGlowColor[0], &vGlowColor[1], &vGlowColor[2] );
				}

				render->SetBlend( 1.0f );

				if (glow_mult < 1.0f )  // why oh why isnt GlowColor a Vector or Color?
				{
					vGlowColor[0] *= glow_mult;
					vGlowColor[1] *= glow_mult;
					vGlowColor[2] *= glow_mult;
				}

				render->SetColorModulation( vGlowColor ); // This only sets rgb, not alpha

				RenderableInstance_t instance;
				instance.m_nAlpha = 255;

				vecGlows[iter]->GetOuter()->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );

			}
			else
			{
				bFoundSomethingToRender = true;
				break;
			}
		}

		// Render downed survivors if local player has a defibrillator out
		// Would be nice to add this to the glow property, but it is per splitscreen player
		if ( g_DeadSurvivors.Count() > 0 )
		{
			CTerrorWeapon *pActiveWeapon = localPlayer->GetActiveTerrorWeapon();
			if ( pActiveWeapon && pActiveWeapon->GetWeaponID() == WEAPON_DEFIBRILLATOR && !sv_disable_glow_survivors.GetBool() )
			{
				FOR_EACH_VEC( g_DeadSurvivors, iter )
				{
					C_SurvivorDeathModel *pDeadSurvivor = g_DeadSurvivors.Element( iter );
					if ( pDeadSurvivor )
					{
						if ( bRender )
						{
							float vGlowColor[4] = { 1.0f, 0.0f, 0.0f, 0.5f };
							render->SetBlend( vGlowColor[3] );
							render->SetColorModulation( vGlowColor ); // This only sets rgb, not alpha

							RenderableInstance_t instance;
							instance.m_nAlpha = 255;

							pDeadSurvivor->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );
						}
						else
						{
							bFoundSomethingToRender = true;
						}
					}
				}
			}
		}

		//=================//
		// Witches for PZs //
		//=================//
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			C_TerrorPlayer *glowForPlayer = spec_keep_team_glows.GetBool() ? C_TerrorPlayer::GetLocalTerrorPlayer() : C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();
			if ( glowForPlayer )
			{
				InfectedGlowForPZ glowFunctor(glowForPlayer, bRender);
				TheClientNextBots().ForEachCombatCharacter( glowFunctor );

				if ( !bRender && !bFoundSomethingToRender ) 
				{
					bFoundSomethingToRender = glowFunctor.bFoundSomethingToRender;
				}
			}		
		}
		
		//===============================//
		// Continue on to the render pass?
		//===============================//
		if ( !bRender )
		{
			if ( bFoundSomethingToRender )
				continue;
			else
				return false;
		}

		//=========//
		// Cleanup //
		//=========//
		if ( bRender )
		{
			g_pStudioRender->ForcedMaterialOverride( NULL );
			render->SetColorModulation( vOrigColor.Base() );
			render->SetBlend( flOrigBlend );
	
			if ( IsX360() )
			{
				Rect_t rect;
				rect.x = rect.y = 0;
				rect.width = GLOW_360_RT_WIDTH;
				rect.height = GLOW_360_RT_HEIGHT;

				pRenderContext->CopyRenderTargetToTextureEx( pRtFullFrame, 0, &rect, &rect );
			}
			else if ( g_bDumpRenderTargets )
			{
				DumpTGAofRenderTarget( pSetup->width, pSetup->height, "GlowModels.TGA" );
			}

			pRenderContext->PopRenderTargetAndViewport();
		}
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
class OutOfPVSStencilRender
{
public:
	bool operator()( C_TerrorPlayer *player )
	{
		bool bPlayerIsASurvivor = player->IsOnASurvivorTeam();
		
		if ( !bPlayerIsASurvivor && !player->IsAlive() )
			return true;

		C_TerrorPlayer *localPlayer = spec_keep_team_glows.GetBool() ? C_TerrorPlayer::GetLocalTerrorPlayer() : C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();
		if ( player == localPlayer && player->IsAlive() )
			return true;

		// only zombies see other zombie glows, unless it's a pouncing hunter or pounding charger or riding jockey
		if ( player->GetTeamNumber() == TEAM_ZOMBIE && localPlayer->GetTeamNumber() != TEAM_ZOMBIE
			&& !( player->IsA( ZOMBIE_HUNTER ) && player->IsPouncing() )
			&& !( player->IsA( ZOMBIE_CHARGER) && player->IsPummeling() )
			&& !( player->IsA( ZOMBIE_JOCKEY) && player->IsJockeyAttacker() )
			&& !( player->IsIT() ) )
		{
			return true;
		}

		float r, g, b, a;
		player->GetGlowColor( &r, &g, &b, &a );
		if ( a <= 0.0f )
			return true;

		// NOTE: Here, it might be in the PVS but out of the frustum
		// This check will guarantee it's out of the PVS and in the frustum
		if ( player->IsAlive() ) // Bounding boxes are wrong until players are rescued from the closet
		{
			if ( g_pClientLeafSystem->IsFrustumCulledForGlowEffect( player->RenderHandle() ) )
			{
				return true;
			}
		}

		// Test against the far clip plane and render any player that is possibly intersecting the far plane.
		// This test is done spherically even though the far plane is not. This will cause some players at the
		// very corner of the view frustum to be rendered into stencil again, but since this will be rare and
		// that case also needs to be in perf, this shouldn't be a problem.
		Vector vPlayerAabbMins, vPlayerAabbMaxs;
		player->GetRenderBoundsWorldspace( vPlayerAabbMins, vPlayerAabbMaxs );
		Vector vPlayerAabbDiagonalRay = vPlayerAabbMaxs - vPlayerAabbMins;
		Vector vPlayerOrigin = ( vPlayerAabbMins + vPlayerAabbMaxs ) * 0.5f;
		Vector vCameraToPlayerRay = vPlayerOrigin - m_pViewSetup->origin;
		if ( vCameraToPlayerRay.Length() + ( 0.5f * vPlayerAabbDiagonalRay.Length() ) < m_pViewSetup->zFar )
		{
			// The player is closer than farz, so check if they were rendered. When they are possibly touching
			// the far plane, don't early out if IsRendered() == true because part of the player may have been
			// clipped by the far plane.
			if ( player->IsRendered() )
			{
				return true;
			}
		}

		float flSavedBlend = render->GetBlend();
		render->SetBlend( 0.0f );

		RenderableInstance_t instance;
		instance.m_nAlpha = 255;
		player->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );

		render->SetBlend( flSavedBlend );

		// Save attachments of out of PVS players to render for later
		if ( bPlayerIsASurvivor )
		{
			CBaseEntity *pAttachment = player->FirstMoveChild();
			if ( pAttachment )
			{
				int p = m_Players.AddToTail();
				m_Players[p].m_pPlayer = player;
				while ( pAttachment )
				{
					// Jockeys are attached, but draw their own glows, so only add to the list if it's not a jockey
					C_TerrorPlayer *pTerrorPlayer = ToTerrorPlayer( pAttachment );
					if ( !pTerrorPlayer || !pTerrorPlayer->IsJockeyAttacker() )
					{
						m_Players[p].m_Attachments.AddToTail( pAttachment );
					}

					pAttachment = pAttachment->NextMovePeer();
				}
			}
		}

		return true;
	}

	void DrawOutOfPVSAttachments()
	{
		int nCount = m_Players.Count();
		if ( nCount == 0 )
			return;

		Frustum dummyFrustum;
		float flSavedBlend;

		CMatRenderContextPtr pRenderContext( materials );
		render->Push3DView( pRenderContext, *m_pGlowViewSetup, 0, NULL, dummyFrustum );
		flSavedBlend = render->GetBlend();

		render->SetBlend( 0 );

		RenderableInstance_t instance;
		ShaderStencilState_t state;
		state.m_bEnable = true;
		state.m_CompareFunc = SHADER_STENCILFUNC_ALWAYS;
		state.m_PassOp = SHADER_STENCILOP_SET_TO_REFERENCE;
		state.m_FailOp = SHADER_STENCILOP_KEEP;
		state.m_ZFailOp = SHADER_STENCILOP_SET_TO_REFERENCE;

		for ( int i = 0; i < nCount; ++i )
		{
			PlayerAttachments_t &outOfPVSPlayer = m_Players[i];

			C_TerrorPlayer *pPlayer = outOfPVSPlayer.m_pPlayer;
			// Set up stencil state for attachments
			unsigned int mask = 0;
			if ( pPlayer->IsAbilityTarget() || !pPlayer->IsOnASurvivorTeam() )
			{
				mask = 0x2; // Tonemapping uses 0x1 and medkits use 0x2
			}
			else
			{
				mask = 0x8; // Tonemapping uses 0x1, medkits use 0x2, deferred shadow mask uses 0x4
			}

			state.m_nWriteMask = mask;
			state.m_nReferenceValue = mask;
			pRenderContext->SetStencilState( state );

			// draw all player attachments
			instance.m_nAlpha = 0;
			int nAttachmentCount = outOfPVSPlayer.m_Attachments.Count();
			for ( int j = 0; j < nAttachmentCount; ++j )
			{
				outOfPVSPlayer.m_Attachments[j]->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );
			}
		}

		ShaderStencilState_t stateDisable;
		stateDisable.m_bEnable = false;
		pRenderContext->SetStencilState( stateDisable );

		render->SetBlend( flSavedBlend );
		render->PopView( pRenderContext, dummyFrustum );
	}

private:
	struct PlayerAttachments_t
	{
		C_TerrorPlayer *m_pPlayer;
		CUtlVector< CBaseEntity * > m_Attachments;
	};

	const CViewSetup *m_pViewSetup; // The unmodified CViewSetup passed into the glow rendering code
	const CViewSetup *m_pGlowViewSetup; // Modified to have farz pushed 9999999.0f units away

	CUtlVector< PlayerAttachments_t > m_Players;

	OutOfPVSStencilRender() {} // Don't use this...must construct with arguments below! This is private on purpose.

public:
	OutOfPVSStencilRender( const CViewSetup *pViewSetup, const CViewSetup *pGlowViewSetup )
	{
		m_pViewSetup = pViewSetup;
		m_pGlowViewSetup = pGlowViewSetup;
	}
};



class OutOfPVSStencilRenderPZGlow
{
public:
	OutOfPVSStencilRenderPZGlow(C_TerrorPlayer *us,  const CViewSetup *pViewSetup, const CViewSetup *pGlowViewSetup) : m_us(us), m_pViewSetup(pViewSetup), m_pGlowViewSetup(pGlowViewSetup)
	{ 
	}

	bool operator()( CBaseCombatCharacter *them )
	{
		if ( m_us->GetTeamNumber() != TEAM_ZOMBIE )	// this is extra support for PZs
			return false;	

		if ( them->GetClass() != ZOMBIE_WITCH )		// for now, just witches... 
			return true;

		if ( them->GetTeamNumber() != TEAM_ZOMBIE )
			return true;		

		if ( them->IsDormant() )
			return true;

		if ( !them->IsAlive() )
			return true;

		C_Witch *witch = assert_cast<C_Witch*>( them );
		

		float r, g, b, a;
		them->GetGlowColor( &r, &g, &b, &a );
		if ( a <= 0.0f )
			return true;

		// NOTE: Here, it might be in the PVS but out of the frustum
		// This check will guarantee it's out of the PVS and in the frustum
		if ( g_pClientLeafSystem->IsFrustumCulledForGlowEffect( them->RenderHandle() ) )
		{
			return true;
		}

		// Test against the far clip plane and render any player that is possibly intersecting the far plane.
		// This test is done spherically even though the far plane is not. This will cause some players at the
		// very corner of the view frustum to be rendered into stencil again, but since this will be rare and
		// that case also needs to be in perf, this shouldn't be a problem.
		Vector vPlayerAabbMins, vPlayerAabbMaxs;
		them->GetRenderBoundsWorldspace( vPlayerAabbMins, vPlayerAabbMaxs );
		const Vector vPlayerAabbDiagonalRay = vPlayerAabbMaxs - vPlayerAabbMins;
		const Vector vPlayerOrigin = ( vPlayerAabbMins + vPlayerAabbMaxs ) * 0.5f;
		const Vector vCameraToPlayerRay = vPlayerOrigin - m_pViewSetup->origin;
		if ( vCameraToPlayerRay.Length() + ( 0.5f * vPlayerAabbDiagonalRay.Length() ) < m_pViewSetup->zFar )
		{
			// The player is closer than farz, so check if they were rendered. When they are possibly touching
			// the far plane, don't early out if IsRendered() == true because part of the player may have been
			// clipped by the far plane.
			if ( witch->IsRendered() )
			{
				return true;
			}
		}

		const float flSavedBlend = render->GetBlend();
		render->SetBlend( 0.0f );

		RenderableInstance_t instance;
		instance.m_nAlpha = 255;
		them->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );

		render->SetBlend( flSavedBlend );

		return true;
	}

	const C_TerrorPlayer *m_us;

	const CViewSetup *m_pViewSetup; // The unmodified CViewSetup passed into the glow rendering code
	const CViewSetup *m_pGlowViewSetup; // Modified to have farz pushed 9999999.0f units away
};




//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::ApplyEntityGlowEffects( const CViewSetup *pSetup, CMatRenderContextPtr &pRenderContext, float flBloomScale, int x, int y, int w, int h )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();
	if ( !localPlayer || ( flBloomScale <= 0.0f ) || ( !sv_glowenable.GetBool() ) || localPlayer->GetViewEntity() )
		return;

	float flDimValue = 1.0f;

	// Fade the glows out when vomit starts dripping on our screen, and fade back in when it's gone
	if ( localPlayer->IsIT() )
	{
		float flItValue = localPlayer->GetITRemainingRatio();
		if ( flItValue < 0.5f )
		{
			flItValue = MAX( 0.0f, flItValue - cl_glow_it_timer_ratio_reduction.GetFloat() );
		}

		if ( flItValue > 0.99f )
		{
			// Fade out the first 1% of the vomit time
			flDimValue = clamp ( ( flItValue - 0.99f ) / 0.01f, 0.0f, 1.0f );
		}
		else
		{
			// Fade back in when the vomit is mostly gone
			flDimValue = 1.0f - flItValue;
			flDimValue = clamp( ( ( flDimValue - 0.7f ) / 0.3f ) * 8.0f, 0.0f, 1.0f );
		}
	}

	// Fade out glows as we do the blur fade. This avoids the glow code stepping on the blurred
	// rendertarget when showing the transition stats panel in splitscreen mode.
	if ( m_bBlurFadeActive )
	{
		// glows fade out at twice the speed of the blurfade
		flDimValue *= clamp( 2.0f * m_blurFadeTimer.GetRemainingRatio() - 1.0f, 0.0f, 1.0f );
	}

	if ( flDimValue <= 0.00001f )
	{
		// glow would be invisible, don't bother rendering anything
		return;
	}

	//======================================================//
	// Push a new 3DView with the far plane pushed far away //
	//======================================================//
	CViewSetup glowViewSetup = *pSetup;
	glowViewSetup.zFar = 9999999.0f;

	Frustum dummyFrustum;
	render->Push3DView( pRenderContext, glowViewSetup, 0, NULL, dummyFrustum );

	//=======================================================//
	// Render players out of PVS and use target into stencil //
	//=======================================================//
	// Set override shader to the same simple shader we use to render the glow models
	IMaterial *pMatGlowColor = materials->FindMaterial( "dev/glow_color", TEXTURE_GROUP_OTHER, true );
	g_pStudioRender->ForcedMaterialOverride( pMatGlowColor );

	// Render players that are out of PVS into stencil
	OutOfPVSStencilRender stencilRender( pSetup, &glowViewSetup );
	ForEachTerrorPlayer( stencilRender );
	stencilRender.DrawOutOfPVSAttachments();

	// Other glow for PZs
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		C_TerrorPlayer *glowForPlayer = spec_keep_team_glows.GetBool() ? C_TerrorPlayer::GetLocalTerrorPlayer() : C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();
		if ( glowForPlayer )
		{
			OutOfPVSStencilRenderPZGlow glowFunctor(glowForPlayer, pSetup, &glowViewSetup);
			TheClientNextBots().ForEachCombatCharacter( glowFunctor );
		}
	}

	// Render use target into stencil
	int useIndex = localPlayer->GetPotentialUseTarget();
	if ( useIndex > 0 )
	{
		C_BaseEntity *pEnt = cl_entitylist->GetEnt( useIndex );

		// A weapon can persist as our potential use target for a couple of frames
		// after we've picked it up, which causes the glow to fill the entire screen.
		if ( pEnt == localPlayer->GetActiveWeapon() )
		{
			pEnt = NULL;
		}

		if ( pEnt && pEnt != localPlayer->GetUseEntity() )
		{
			float vGlowColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			if ( GetUsableItemGlowColor( &vGlowColor[0], &vGlowColor[1], &vGlowColor[2] ) )
			{
				float flSavedBlend = render->GetBlend();
				render->SetBlend( 0.0f );

				ShaderStencilState_t state;
				state.m_bEnable = true;
				state.m_nWriteMask = 0x2;
				state.m_nReferenceValue = 0x2;
				state.m_CompareFunc = SHADER_STENCILFUNC_ALWAYS;
				state.m_PassOp = SHADER_STENCILOP_SET_TO_REFERENCE;
				state.m_FailOp = SHADER_STENCILOP_KEEP;
				state.m_ZFailOp = SHADER_STENCILOP_SET_TO_REFERENCE;
				pRenderContext->SetStencilState( state );

				RenderableInstance_t instance;
				instance.m_nAlpha = 255;
				pEnt->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );

				render->SetBlend( flSavedBlend );

				ShaderStencilState_t stateDisable;
				stateDisable.m_bEnable = false;
				pRenderContext->SetStencilState( stateDisable );
			}
		}
	}

	// Render the test glow objects into a stencil
	GlowList_t &vecGlows = GetGlowManager()->GetGlowList();
	FOR_EACH_VEC( vecGlows, iter )
	{
		CGlowProperty *pGlow = vecGlows[iter];
		if ( !pGlow->IsGlowing() )
			continue;

		if ( pGlow->GetGlowTeam() != TEAM_ANY && localPlayer->GetTeamNumber() != pGlow->GetGlowTeam() )
			continue;

		float vGlowColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		GetUsableItemGlowColor( &vGlowColor[0], &vGlowColor[1], &vGlowColor[2] );

		float flSavedBlend = render->GetBlend();
		render->SetBlend( 0.0f );

		ShaderStencilState_t state;
		state.m_bEnable = true;
		state.m_nWriteMask = 0x2;
		state.m_nReferenceValue = 0x2;
		state.m_CompareFunc = SHADER_STENCILFUNC_ALWAYS;
		state.m_PassOp = SHADER_STENCILOP_SET_TO_REFERENCE;
		state.m_FailOp = SHADER_STENCILOP_KEEP;
		state.m_ZFailOp = SHADER_STENCILOP_SET_TO_REFERENCE;
		pRenderContext->SetStencilState( state );

		RenderableInstance_t instance;
		instance.m_nAlpha = 255;
		vecGlows[iter]->GetOuter()->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );

		render->SetBlend( flSavedBlend );

		ShaderStencilState_t stateDisable;
		stateDisable.m_bEnable = false;
		pRenderContext->SetStencilState( stateDisable );
	}

	// render dead survivors into a stencil
	if ( g_DeadSurvivors.Count() > 0 )
	{
		CTerrorWeapon *pActiveWeapon = localPlayer->GetActiveTerrorWeapon();
		if ( pActiveWeapon && pActiveWeapon->GetWeaponID() == WEAPON_DEFIBRILLATOR )
		{
			FOR_EACH_VEC( g_DeadSurvivors, iter )
			{
				C_SurvivorDeathModel *pDeathModel = g_DeadSurvivors.Element( iter );
				if ( !pDeathModel )
					continue;

				float flSavedBlend = render->GetBlend();
				render->SetBlend( 0.0f );

				ShaderStencilState_t state;
				state.m_bEnable = true;
				state.m_nWriteMask = 0x2;
				state.m_nReferenceValue = 0x2;
				state.m_CompareFunc = SHADER_STENCILFUNC_ALWAYS;
				state.m_PassOp = SHADER_STENCILOP_SET_TO_REFERENCE;
				state.m_FailOp = SHADER_STENCILOP_KEEP;
				state.m_ZFailOp = SHADER_STENCILOP_SET_TO_REFERENCE;
				pRenderContext->SetStencilState( state );

				RenderableInstance_t instance;
				instance.m_nAlpha = 255;

				pDeathModel->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );

				render->SetBlend( flSavedBlend );

				ShaderStencilState_t stateDisable;
				stateDisable.m_bEnable = false;
				pRenderContext->SetStencilState( stateDisable );
			}		
		}
	}		

	// Disable forced material override
	g_pStudioRender->ForcedMaterialOverride( NULL );

	//===========================================//
	// Render the glow colors to _rt_FullFrameFB //
	//===========================================//
	bool bHaveGlowModelsToRender = RenderGlowModels( &glowViewSetup, pRenderContext );

	//======================================================//
	// Pop the glowViewSetup that has far z pushed far away //
	//======================================================//
	render->PopView( pRenderContext, dummyFrustum );

	//============================================================================================//
	// If nothing needs to glow, return early before doing any of the image space rendering below //
	//============================================================================================//
	if ( bHaveGlowModelsToRender == false )
	{
		return;
	}

	//=================================//
	// Setup state for rendering below //
	//=================================//
#if defined( _X360 )
	{
		PIXEVENT( pRenderContext, "PushGPR TerrorClientMode::ApplyEntityGlowEffects" );
		pRenderContext->PushVertexShaderGPRAllocation( 16 ); //Max out pixel shader threads
	}
#endif

	// Push RT
	pRenderContext->PushRenderTargetAndViewport();

	// Get viewport
	int nSrcWidth = pSetup->width;
	int nSrcHeight = pSetup->height;
	int nViewportX, nViewportY, nViewportWidth, nViewportHeight;
	pRenderContext->GetViewport( nViewportX, nViewportY, nViewportWidth, nViewportHeight );

	// Get material and texture pointers
	IMaterial *pMatDownsample = g_TerrorGlowMaterials.Get( CTerrorGlowMaterials::GLOW_DOWNSAMPLE );
	IMaterial *pMatBlurX = g_TerrorGlowMaterials.Get( CTerrorGlowMaterials::GLOW_BLUR_X );
	IMaterial *pMatBlurY = g_TerrorGlowMaterials.Get( CTerrorGlowMaterials::GLOW_BLUR_Y );

	ITexture *pRtFullFrame = materials->FindTexture( "_rt_FullFrameFB", TEXTURE_GROUP_RENDER_TARGET );
	ITexture *pRtQuarterSize0 = materials->FindTexture( "_rt_SmallFB0", TEXTURE_GROUP_RENDER_TARGET );
	ITexture *pRtQuarterSize1 = materials->FindTexture( "_rt_SmallFB1", TEXTURE_GROUP_RENDER_TARGET );

	//======================//
	// Downsample fb to rt0 //
	//======================//

	// First clear the full target to black if we're not going to touch every pixel
	if ( ( pRtQuarterSize0->GetActualWidth() != ( pSetup->width / 4 ) ) || ( pRtQuarterSize0->GetActualHeight() != ( pSetup->height / 4 ) ) )
	{
		SetRenderTargetAndViewPort( pRtQuarterSize0, pRtQuarterSize0->GetActualWidth(), pRtQuarterSize0->GetActualHeight() );
		pRenderContext->ClearColor3ub( 0, 0, 0 );
		pRenderContext->ClearBuffers( true, false, false );
	}

	// Set the viewport
	SetRenderTargetAndViewPort( pRtQuarterSize0, pSetup->width / 4, pSetup->height / 4 );

	IMaterialVar *pbloomexpvar = pMatDownsample->FindVar( "$bloomexp", NULL );
	if ( pbloomexpvar != NULL )
	{
		pbloomexpvar->SetFloatValue( 2.5f );
	}

	IMaterialVar *pbloomsaturationvar = pMatDownsample->FindVar( "$bloomsaturation", NULL );
	if ( pbloomsaturationvar != NULL )
	{
		pbloomsaturationvar->SetFloatValue( 1.0f );
	}

	// note the -2's below. Thats because we are downsampling on each axis and the shader
	// accesses pixels on both sides of the source coord
	int nFullFbWidth = nSrcWidth;
	int nFullFbHeight = nSrcHeight;
	if ( IsX360() )
	{
		nFullFbWidth = GLOW_360_RT_WIDTH;
		nFullFbHeight = GLOW_360_RT_HEIGHT;
	}
	pRenderContext->DrawScreenSpaceRectangle( pMatDownsample, 0, 0, nSrcWidth/4, nSrcHeight/4,
											  0, 0, nFullFbWidth - 4, nFullFbHeight - 4,
											  pRtFullFrame->GetActualWidth(), pRtFullFrame->GetActualHeight() );

	if ( IsX360() )
	{
		// Need to reset viewport to full size so we can also copy the cleared black pixels around the border
		SetRenderTargetAndViewPort( pRtQuarterSize0, pRtQuarterSize0->GetActualWidth(), pRtQuarterSize0->GetActualHeight() );
		pRenderContext->CopyRenderTargetToTextureEx( pRtQuarterSize0, 0, NULL, NULL );
	}
	else if ( g_bDumpRenderTargets )
	{
		DumpTGAofRenderTarget( nSrcWidth/4, nSrcHeight/4, "GlowDownsample.TGA" );

	}

	//============================//
	// Gaussian blur x rt0 to rt1 //
	//============================//

	// First clear the full target to black if we're not going to touch every pixel
	if ( ( pRtQuarterSize1->GetActualWidth() != ( pSetup->width / 4 ) ) || ( pRtQuarterSize1->GetActualHeight() != ( pSetup->height / 4 ) ) )
	{
		SetRenderTargetAndViewPort( pRtQuarterSize1, pRtQuarterSize1->GetActualWidth(), pRtQuarterSize1->GetActualHeight() );
		pRenderContext->ClearColor3ub( 0, 0, 0 );
		pRenderContext->ClearBuffers( true, false, false );
	}

	// Set the viewport
	SetRenderTargetAndViewPort( pRtQuarterSize1, pSetup->width / 4, pSetup->height / 4  );

	pRenderContext->DrawScreenSpaceRectangle( pMatBlurX, 0, 0, nSrcWidth/4, nSrcHeight/4,
											  0, 0, nSrcWidth/4-1, nSrcHeight/4-1,
											  pRtQuarterSize0->GetActualWidth(), pRtQuarterSize0->GetActualHeight() );
	if ( IsX360() )
	{
		pRenderContext->CopyRenderTargetToTextureEx( pRtQuarterSize1, 0, NULL, NULL );
	}
	else if ( g_bDumpRenderTargets )
	{
		DumpTGAofRenderTarget( nSrcWidth/4, nSrcHeight/4, "GlowBlurX.TGA" );
	}

	//============================//
    // Gaussian blur y rt1 to rt0 //
	//============================//
	SetRenderTargetAndViewPort( pRtQuarterSize0, pSetup->width / 4, pSetup->height / 4 );
	IMaterialVar *pBloomAmountVar = pMatBlurY->FindVar( "$bloomamount", NULL );
	pBloomAmountVar->SetFloatValue( flBloomScale );
	pRenderContext->DrawScreenSpaceRectangle( pMatBlurY, 0, 0, nSrcWidth / 4, nSrcHeight / 4,
											  0, 0, nSrcWidth / 4 - 1, nSrcHeight / 4 - 1,
											  pRtQuarterSize1->GetActualWidth(), pRtQuarterSize1->GetActualHeight() );
	if ( IsX360() )
	{
		pRenderContext->CopyRenderTargetToTextureEx( pRtQuarterSize1, 0, NULL, NULL ); //HACKHACK: copy to rt1 instead of rt0 because rt1 has linear reads enabled and works more easily with screenspace_general to fix 360 bloom issues
	}
	else if ( g_bDumpRenderTargets )
	{
		DumpTGAofRenderTarget( pSetup->width / 4, pSetup->height / 4, "GlowBlurY.TGA" );
	}

	//========//
	// Pop RT //
	//========//
	pRenderContext->PopRenderTargetAndViewport();

	//=======================================================================================================//
	// At this point, pRtQuarterSize0 is filled with the fully colored glow around everything as solid glowy //
	// blobs. Now we need to stencil out the original objects by only writing pixels that have no            //
	// stencil bits set in the range we care about.                                                          //
	//=======================================================================================================//
	IMaterial *pMatHaloAddToScreen = g_TerrorGlowMaterials.Get( CTerrorGlowMaterials::GLOW_HALO_ADD );

	// Fade the glows out when vomit starts dripping on our screen, and fade back in when it's gone
	IMaterialVar *pDimVar = pMatHaloAddToScreen->FindVar( "$C0_X", NULL );
	pDimVar->SetFloatValue( flDimValue );

	// Platform-specific exponent, due to sRGB differences
	// togl linux/win now has proper support for arbitrary sRGB reads, so no gamma exp changes should be needed
	static float flGlowExponent = IsOSX() ? 0.8f : 0.8f;

	IMaterialVar *pGlowExponentVar = pMatHaloAddToScreen->FindVar( "$C0_Y", NULL );
	pGlowExponentVar->SetFloatValue( flGlowExponent );

	// Platform-specific sRGB read/write behavior
#ifdef POSIX
	IMaterialVar *pLinearReadBaseTexVar = pMatHaloAddToScreen->FindVar( "$LINEARREAD_BASETEXTURE", NULL );
	pLinearReadBaseTexVar->SetIntValue( 0 );
	IMaterialVar *pLinearWriteVar = pMatHaloAddToScreen->FindVar( "$LINEARWRITE", NULL );
	pLinearWriteVar->SetIntValue( 0 );
#endif

	// Set stencil state
	ShaderStencilState_t state;
	state.m_bEnable = true;
	state.m_nWriteMask = 0x0; // We're not changing stencil
	state.m_nTestMask = GLOW_MASK;
	state.m_nReferenceValue = 0x0;
	state.m_CompareFunc = SHADER_STENCILFUNC_EQUAL;
	state.m_PassOp = SHADER_STENCILOP_KEEP;
	state.m_FailOp = SHADER_STENCILOP_KEEP;
	state.m_ZFailOp = SHADER_STENCILOP_KEEP;
	pRenderContext->SetStencilState( state );

	// The halo blends over a copy of the frame; the glow colours in _rt_FullFrameFB are no longer needed.
	pRenderContext->CopyRenderTargetToTextureEx( pRtFullFrame, 0, NULL, NULL );

	// The scene stencil is still at render resolution. Resolve its exterior into the unused alpha of
	// the frame copy (which shares scene depth), so the output-sized halo can test the matching pixel.
	const bool scaled = nSrcWidth != nViewportWidth || nSrcHeight != nViewportHeight;
	if ( scaled )
	{
		pRenderContext->PushRenderTargetAndViewport( pRtFullFrame );
		pRenderContext->ClearColor4ub( 0, 0, 0, 255 );
		pRenderContext->ClearBuffersObeyStencilEx( false, true, false );
		state.m_CompareFunc = SHADER_STENCILFUNC_NOTEQUAL;
		pRenderContext->SetStencilState( state );
		pRenderContext->ClearColor4ub( 0, 0, 0, 0 );
		pRenderContext->ClearBuffersObeyStencilEx( false, true, false );
		pRenderContext->PopRenderTargetAndViewport();
		state.m_bEnable = false;
		pRenderContext->SetStencilState( state );
	}
	pMatHaloAddToScreen->FindVar( "$C0_Z", NULL )->SetFloatValue( scaled ? float( nSrcWidth ) / nViewportWidth : 0 );
	pMatHaloAddToScreen->FindVar( "$C0_W", NULL )->SetFloatValue( scaled ? float( nSrcHeight ) / nViewportHeight : 0 );

	// Draw quad
	pRenderContext->DrawScreenSpaceRectangle( pMatHaloAddToScreen, 0, 0, nViewportWidth, nViewportHeight,
											  0.0f, -0.5f, nSrcWidth / 4 - 1, nSrcHeight / 4 - 1,
											  pRtQuarterSize1->GetActualWidth(),
											  pRtQuarterSize1->GetActualHeight() );

	if ( g_bDumpRenderTargets )
	{
		DumpTGAofRenderTarget( nViewportWidth, nViewportHeight, "GlowHaloAdd.TGA" );
	}

	// Disable stencil
	ShaderStencilState_t stateDisable;
	stateDisable.m_bEnable = false;
	pRenderContext->SetStencilState( stateDisable );

#if defined( _X360 )
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}

//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::StartBlurFade( bool bHold )
{
	// start fadeout
	m_bBlurFadeActive = true;
	m_blurFadeTimer.Start( cl_transition_blur_fade_time.GetFloat() );
	m_bHoldBlurFade = bHold;
}

//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::ClearBlurFade( void )
{
	m_blurFadeTimer.Invalidate();
	m_bBlurFadeActive = false;
	m_bHoldBlurFade = false;
}

//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::DoPostScreenSpaceEffects( const CViewSetup *pSetup )
{
	if ( building_cubemaps.GetBool() || GlowBrightness.GetFloat() <= 0.0f )
		return;

    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	MDLCACHE_CRITICAL_SECTION();

	CMatRenderContextPtr pRenderContext( materials );

	int xl, yl, dest_width, dest_height;
	pRenderContext->GetViewport( xl, yl, dest_width, dest_height );

	float flBloomScale = GlowBlurScale.GetFloat();

	if ( !m_bGlowDisabled )
	{
		PIXEVENT( pRenderContext, "ApplyEntityGlowEffects()" );
		ApplyEntityGlowEffects( pSetup, pRenderContext, flBloomScale, xl, yl, dest_width, dest_height );
	}

	if ( m_bBlurFadeActive )
	{
		// This code is triggered as we enter a level transition
		PIXEVENT( pRenderContext, "DoBlurFade()" );
		DoBlurFade( powf( 1.0f - m_blurFadeTimer.GetRemainingRatio(), 0.7f ), 0.0f, xl, yl, dest_width, dest_height );
		if ( m_blurFadeTimer.IsElapsed() && !m_bHoldBlurFade )
		{
			m_bBlurFadeActive = false;
		}
	}
	else if ( m_BlurFadeScale )
	{
		// This code is triggered on the 360 when the menu blur is active
		PIXEVENT( pRenderContext, "DoBlurFade()" );
		DoBlurFade( m_BlurFadeScale, 1.0f, xl, yl, dest_width, dest_height );
	}
}


//--------------------------------------------------------------------------------------------------------
void SetLoadingBackground( LoadingBackgroundType background )
{
	// only supporting transition stats
	if ( IsX360() && background != LOADING_BACKGROUND_TRANSITION_STATS )
	{
		// APSFIXME: have to revist for PC ui, depends on their loading progress style
		return;
	}
	
	// YIKES! Why in the world would you load a DLL (even if underlying RefCounted)
	// to get to the already exposed GameUI. I'm not going to change this now....will fix for the PC

	// Set up our loading background panel
	CSysModule *hStaticGameUIModule = Sys_LoadModule( "gameui" );
	if ( !hStaticGameUIModule )
		return;

	CreateInterfaceFn gameUIFactory = Sys_GetFactory( hStaticGameUIModule );
	if ( gameUIFactory )
	{
		IGameUI *pGameUI = (IGameUI *)gameUIFactory( GAMEUI_INTERFACE_VERSION, NULL );
		if ( NULL != pGameUI )
		{
			// insert another panel as the loading background dialog
			vgui::Panel *pPanel = NULL;

			switch ( background )
			{
			case LOADING_BACKGROUND_TRANSITION_STATS:
				pPanel = TransitionStatsPanel();
				break;

			case LOADING_BACKGROUND_NORMAL:
			default:
				break;
			}

			if ( pPanel )
			{
				pGameUI->SetLoadingBackgroundDialog( pPanel->GetVPanel() );
			}
			else
			{
				pGameUI->SetLoadingBackgroundDialog( NULL );
			}
		}
	}

	Sys_UnloadModule( hStaticGameUIModule );
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::DrawDebugOverlays( void ) const
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( localPlayer )
	{
		localPlayer->DrawLineOfScrimmage();
		DrawClientPaths();
	}
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::MarkDeathPanelOpen( void )
{
	m_deathPanelOpenTime = gpGlobals->realtime;
}


//--------------------------------------------------------------------------------------------------------
void TerrorClientMode::OverrideView( CViewSetup *pSetup )
{
	if ( LightEditor::Active() && GET_ACTIVE_SPLITSCREEN_SLOT() == 0 )
	{
		LightEditor::OverrideView( *pSetup, ::input->GetButtonBits( 0 ) );
		return;
	}

	BaseClass::OverrideView( pSetup );

	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !pPlayer )
	{
		m_viewYawOffset = 0.0f;
	}
	else if ( pPlayer->IsAlive() )
	{
		m_viewYawOffset = 0.0f;
	}
	else if ( m_deathPanelOpenTime + 0.1f < gpGlobals->realtime )
	{
		m_viewYawOffset = 0.0f;
	}
	else if ( pPlayer->GetObserverMode() == OBS_MODE_CHASE )
	{
		m_viewYawOffset = 18.0f;	// centers the player model fairly well
	}
	else if ( pPlayer->GetObserverMode() == OBS_MODE_IN_EYE )
	{
		m_viewYawOffset = 9.0f;	// centers the view somewhat, but not enough to break the viewmodel
	}
	else if ( pPlayer->GetObserverMode() == OBS_MODE_ROAMING )
	{
		m_viewYawOffset = 12.0f;
	}
	else
	{
		m_viewYawOffset = 0.0f;
	}

	QAngle angles( vec3_angle );
	angles[YAW] = m_viewYawOffset;

	pSetup->angles += angles;

	if ( m_pCrosshair )
	{
		m_pCrosshair->SetCrosshairAngle( -angles );
	}
}

void TerrorClientMode::ShowTransitionStatsIn( float flSeconds )
{
	m_flShowTransitionStatsTime = gpGlobals->curtime + flSeconds;
}

// Override the viewmodelfov for splitscreen support.  This variable is set via the splitscreen_config.txt file.
// FIXME: Use this method for all games?  Are there other features that we need to support to use this?
float TerrorClientMode::GetViewModelFOV( void )
{
	int nSlot = GetSplitScreenPlayerSlot();
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( nSlot );

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();
	if ( localPlayer && !localPlayer->IsInThirdPersonView() && ( localPlayer->GetTeamNumber() == TEAM_ZOMBIE ) )
	{
		switch( localPlayer->GetClass() )
		{
		case ZOMBIE_HUNTER:
			return cl_viewmodelfovhunter.GetFloat();
		case ZOMBIE_SMOKER:
			return cl_viewmodelfovsmoker.GetFloat();
		case ZOMBIE_BOOMER:
			return cl_viewmodelfovboomer.GetFloat();
		case ZOMBIE_TANK:
			return cl_viewmodelfovtank.GetFloat();
		default:
			return cl_viewmodelfovsurvivor.GetFloat();
		}
	}
	return cl_viewmodelfovsurvivor.GetFloat();
}

//-----------------------------------------------------------------------------
// Purpose: See if hud elements want key input. Return 0 if the key is swallowed
//-----------------------------------------------------------------------------
int	TerrorClientMode::HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
 	vgui::PHandle handle;
 	int iCount = m_vecSpawnModeMenus.Count();
 
 	for ( int i=0; i<iCount; i++ )
 	{
 		handle = m_vecSpawnModeMenus.Element(i);
 
		if ( handle.Get() && handle->IsVisible() )
 		{
 			CSpawnBaseMenu *pMenu = dynamic_cast<CSpawnBaseMenu *>( handle.Get() );
 			if ( pMenu )
 			{
 				if ( !pMenu->HandleKeyInput( down, keynum, pszCurrentBinding ) )
 					return 0;
 			}
 		}
 	}

	return BaseClass::HudElementKeyInput( down, keynum, pszCurrentBinding );
}

int TerrorClientMode::HandleSpectatorKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	// If we have the spectator UI up and we try to skip the outro, the spectator UI eats the command.
	// here we deny the key for the spec UI if the stats are visible
	if ( g_pStatsCrawlPanel && g_pStatsCrawlPanel->IsVisible() )
	{
		return 1;
	}

	IViewPortPanel *pScoreBoard = GetFullscreenViewPortInterface()->FindPanelByName( PANEL_SCOREBOARD );
	if ( pScoreBoard && pScoreBoard->IsVisible() )
	{
		return 1;
	}

	return BaseClass::HandleSpectatorKeyInput( down, keynum, pszCurrentBinding );
}


void TerrorClientMode::SetBlurFade( float scale )
{
	if ( IsPC() && ToolsEnabled() )
	{
		// Not valid for tools mode
		return;
	}

	m_BlurFadeScale = scale;
}

//--------------------------------------------------------------------------------------------------------

FullscreenTerrorClientMode::FullscreenTerrorClientMode()
{
#if defined( _X360 )
	m_pScoreboard = NULL;
#endif
}

void FullscreenTerrorClientMode::InitViewport()
{
	// skip over ClientModeCSNormal
	ClientModeShared::InitViewport();

	m_pViewport = new FullscreenTerrorViewport();

	m_pViewport->Start( gameuifuncs, gameeventmanager );
	TheClientGameUI()->Start();

#if defined( _X360 )
	m_pScoreboard = (CTerrorClientScoreBoardDialog *)( GetFullscreenViewPortInterface()->FindPanelByName( PANEL_SCOREBOARD ) );
	Assert( m_pScoreboard );

	m_pFullscreenSurvivalScoreboard = ( CFullscreenSurvivalModeScoreboard* )( GetFullscreenViewPortInterface()->FindPanelByName( PANEL_FULLSCREEN_SURVIVAL_SCORES ) );
	Assert( m_pFullscreenSurvivalScoreboard );
#endif
}

void FullscreenTerrorClientMode::InitWeaponSelectionHudElement( void )
{
	// Intentionally blank
}


//-----------------------------------------------------------------------------
// Purpose: See if hud elements want key input. Return 0 if the key is swallowed
//-----------------------------------------------------------------------------
int	FullscreenTerrorClientMode::HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
#if defined( _X360 )

	// Let scoreboard handle input first because on X360 we need gamertags and
	// gamercards accessible at all times when gamertag is visible.

	ButtonCode_t code = GetBaseButtonCode( keynum );

	if ( m_pScoreboard )
	{
		if ( !m_pScoreboard->HudElementKeyInput( down, code, pszCurrentBinding ) )
		{
			return 0;
		}
	}

	if ( m_pFullscreenSurvivalScoreboard )
	{
		if ( !m_pFullscreenSurvivalScoreboard->HudElementKeyInput( down, code, pszCurrentBinding ) )
		{
			return 0;
		}
	}

#endif

	// Potentially skipping the stats crawl
	if ( g_pStatsCrawlPanel && g_pStatsCrawlPanel->IsVisible() && down > 0 )
	{
		if ( !g_pStatsCrawlPanel->KeyInput( down, keynum, pszCurrentBinding ) )
		{
			return 0;
		}
	}

	return 1;
}

#if defined( _X360 )

//-----------------------------------------------------------------------------
// Purpose: See if spectator input occurred. Return 0 if the key is swallowed.
//-----------------------------------------------------------------------------
int FullscreenTerrorClientMode::HandleSpectatorKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	// On X360 when we have scoreboard up in spectator menu we cannot
	// steal any input because gamertags must be selectable and gamercards
	// must be accessible.
	// We cannot rely on any keybindings in this case since user could have
	// remapped everything.
	if ( m_pScoreboard && m_pScoreboard->IsVisible() )
	{
		return 1;
	}

	return BaseClass::HandleSpectatorKeyInput( down, keynum, pszCurrentBinding );
}

#endif
