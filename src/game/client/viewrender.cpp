//===== Copyright 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: Responsible for drawing the scene
//
//===========================================================================//

#include "cbase.h"
#include "view.h"
#include "iviewrender.h"
#include "view_shared.h"
#include "ivieweffects.h"
#include "iinput.h"
#include "model_types.h"
#include "cdll_client_int.h"
#include "clientsideeffects.h"
#include "c_physicsprop.h"
#include "particlemgr.h"
#include "viewrender.h"
#include "motionvectors_dx12.h"
#include "../../engine/ishadowocclusion.h"
#include "shaderapi/iprobedebug_dx12.h"
#include "tier1/callqueue.h"
#include "upscaler_dx12.h"
#include "postprocess_dx12.h"
#include "../../materialsystem/mod_impl/imatgpu_dx12.h"
#include "../../materialsystem/mod_impl/imatcaster_dx12.h"
#include "gtao_dx12.h"
#include "pbr_debug_dx12.h"
#include "screenspace_dx12.h"
#include "scene_passes_dx12.h"
#include "ssr_dx12.h"
#include "framegen_dx12.h"
#include "iclientmode.h"
#include "voice_status.h"
#include "glow_overlay.h"
#include "materialsystem/imesh.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/materialsystem_config.h"
#include "detailobjectsystem.h"
#include "tier0/vprof.h"
#include "tier1/mempool.h"
#include "vstdlib/jobthread.h"
#include "datacache/imdlcache.h"
#include "engine/ienginetrace.h"
#include "engine/ivmodelinfo.h"
#include "tier0/icommandline.h"
#include "view_scene.h"
#include "particles_ez.h"
#include "engine/istaticpropmgr.h"
#include "engine/ivdebugoverlay.h"
#include "c_pixel_visibility.h"
#include "precache_register.h"
#include "c_rope.h"
#include "c_effects.h"
#include "smoke_fog_overlay.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "vgui_int.h"
#include "ienginevgui.h"
#include "screenspaceeffects.h"
#include "toolframework_client.h"
#include "c_func_reflective_glass.h"
#include "keyvalues.h"
#include "renderparm.h"
#include "modelrendersystem.h"
#include "vgui/isurface.h"

#if defined( LEFT4DEAD )
#include "zombiebot/clientinfected.h"
#include "infectedragdoll.h"
#endif

#ifdef PORTAL
//#include "c_portal_player.h"
#include "portal_render_targets.h"
#include "portalrender.h"
#endif
#if ( defined( HL2_CLIENT_DLL ) || defined( CSTRIKE_DLL ) || defined( INFESTED_DLL ) ) && !defined( TERROR )
#define USE_MONITORS
#endif
#include "rendertexture.h"
#include "viewpostprocess.h"
#include "viewdebug.h"

#ifdef USE_MONITORS
#include "c_point_camera.h"
#endif // USE_MONITORS

// Projective textures
#include "c_env_projected_texture.h"
#include "shadowmaps_dx12.h"
#include "shadowmap_scene.h"
#include "deferred/light_editor.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


static void testfreezeframe_f( void )
{
	view->FreezeFrame( 3.0 );
}
static ConCommand test_freezeframe( "test_freezeframe", testfreezeframe_f, "Test the freeze frame code.", FCVAR_CHEAT );

class CShadowMapReceiverScope
{
public:
	CShadowMapReceiverScope() : m_bBegun( false ) {}
	CShadowMapReceiverScope( const CViewSetup &setup, ShadowMapReceiverViewKind_t kind )
		: m_bBegun( false ) { Begin( setup, kind ); }
	~CShadowMapReceiverScope() { Finish(); }
	// The 2019 engine restores the outer view's near/far in PopView, so no metadata refresh is needed here.
	void Begin( const CViewSetup &setup, ShadowMapReceiverViewKind_t kind, float maxReceiverDepth = FLT_MAX,
		const ShadowMapViewModelCasters_t *viewModel = NULL )
	{
		Finish();
		m_bBegun = ShadowMapsDX12_BeginReceiverView( setup, kind, maxReceiverDepth, viewModel );
	}
	bool CanDraw() const { return ShadowMapsDX12_CanDrawReceiverViews(); }
	void Finish() { if ( m_bBegun ) { ShadowMapsDX12_EndReceiverView(); m_bBegun = false; } }
private:
	bool m_bBegun;
};

static ShadowMapReceiverViewKind_t ShadowMapViewKind( view_id_t id, int flags )
{
	if ( flags & DF_RENDER_REFLECTION ) return SHADOWMAP_VIEW_REFLECTION;
	if ( flags & DF_RENDER_REFRACTION ) return SHADOWMAP_VIEW_REFRACTION;
	if ( id == VIEW_MONITOR ) return SHADOWMAP_VIEW_MONITOR;
	if ( id == VIEW_REFLECTION ) return SHADOWMAP_VIEW_REFLECTION;
	if ( id == VIEW_REFRACTION ) return SHADOWMAP_VIEW_REFRACTION;
	if ( id == VIEW_INTRO_PLAYER || id == VIEW_INTRO_CAMERA ) return SHADOWMAP_VIEW_INTRO;
	return SHADOWMAP_VIEW_MAIN;
}

//-----------------------------------------------------------------------------

static ConVar r_visocclusion( "r_visocclusion", "0", FCVAR_CHEAT );

static ConVar r_probe_debug( "r_probe_debug", "0", FCVAR_CHEAT,
    "Baked probes in the main PVS: 0 off, 1 shaded, 2 white placement markers.", true, 0, true, 2 );
extern ConVar vcollide_wireframe;
extern ConVar mat_motion_blur_enabled;
extern ConVar r_depthoverlay;
extern ConVar mat_viewportscale;
extern ConVar mat_viewportupscale;

static ConVar r_novis( "r_novis","0", FCVAR_CHEAT, "Turn off the PVS." ); // Copied from engine/mod_vis.cpp

//-----------------------------------------------------------------------------
// Convars related to controlling rendering
//-----------------------------------------------------------------------------
static ConVar cl_max_shadow_renderable_dist("cl_max_shadow_renderable_dist", "3000", FCVAR_CHEAT, "Max distance from the camera at which things will be rendered for shadows" );

ConVar r_entityclips( "r_entityclips", "1" ); //FIXME: Nvidia drivers before 81.94 on cards that support user clip planes will have problems with this, require driver update? Detect and disable?

// Matches the version in the engine
static ConVar r_drawopaqueworld( "r_drawopaqueworld", "1", FCVAR_CHEAT );
static ConVar r_drawtranslucentworld( "r_drawtranslucentworld", "1", FCVAR_CHEAT );
static ConVar r_3dsky( "r_3dsky","1", 0, "Enable the rendering of 3d sky boxes" );
static ConVar r_3dskyonly( "r_3dskyonly", "0", FCVAR_CHEAT, "Only draw the 3d skybox. . skip the rest of the world." );
static ConVar r_skybox( "r_skybox","1", FCVAR_CHEAT, "Enable the rendering of sky boxes" );
ConVar r_drawviewmodel( "r_drawviewmodel","1", FCVAR_CHEAT );
static ConVar r_drawtranslucentrenderables( "r_drawtranslucentrenderables", "1", FCVAR_CHEAT );
static ConVar r_drawopaquerenderables( "r_drawopaquerenderables", "1", FCVAR_CHEAT );
static ConVar r_viewmodel_depth_prepass( "r_viewmodel_depth_prepass", "1", FCVAR_ARCHIVE, "Draw first-person model depth early", true, 0, true, 1 );
static ConVar r_threaded_renderables( "r_threaded_renderables", "1", 0,
	"Split shadow culling across threads" );

ConVar r_flashlightvolumetrics( "r_flashlightvolumetrics", "1" );
ConVar r_flashlightvolumetricsdrawnatend( "r_flashlightvolumetricsdrawnatend", "1" );


// FIXME: This is not static because we needed to turn it off for TF2 playtests
ConVar r_DrawDetailProps( "r_DrawDetailProps", "1", FCVAR_NONE, "0=Off, 1=Normal, 2=Wireframe" );

ConVar r_worldlistcache( "r_worldlistcache", "1" );

//-----------------------------------------------------------------------------
// Convars related to fog color
//-----------------------------------------------------------------------------
static void GetFogColor( fogparams_t *pFogParams, float *pColor, bool ignoreOverride = false, bool ignoreHDRColorScale = false );
static float GetFogMaxDensity( fogparams_t *pFogParams, bool ignoreOverride = false );
static bool GetFogEnable( fogparams_t *pFogParams, bool ignoreOverride = false );
static float GetFogStart( fogparams_t *pFogParams, bool ignoreOverride = false );
static float GetFogEnd( fogparams_t *pFogParams, bool ignoreOverride = false );
static float Get2DSkyboxFogFactor( fogparams_t *pFogParams, bool ignoreOverride = false );
static float GetSkyboxFogStart( bool ignoreOverride = false );
static float GetSkyboxFogEnd( bool ignoreOverride = false );
static float GetSkyboxFogMaxDensity( bool ignoreOverride = false );
static void GetSkyboxFogColor( float *pColor, bool ignoreOverride = false, bool ignoreHDRColorScale = false );
static void FogOverrideCallback( IConVar *pConVar, char const *pOldString, float flOldValue );
static ConVar fog_override( "fog_override", "0", FCVAR_CHEAT, "Overrides the map's fog settings (-1 populates fog_ vars with map's values)", FogOverrideCallback );
// set any of these to use the maps fog
static ConVar fog_start( "fog_start", "-1", FCVAR_CHEAT );
static ConVar fog_end( "fog_end", "-1", FCVAR_CHEAT );
static ConVar fog_color( "fog_color", "-1 -1 -1", FCVAR_CHEAT );
static ConVar fog_enable( "fog_enable", "1", FCVAR_CHEAT );
static ConVar fog_startskybox( "fog_startskybox", "-1", FCVAR_CHEAT );
static ConVar fog_endskybox( "fog_endskybox", "-1", FCVAR_CHEAT );
static ConVar fog_maxdensityskybox( "fog_maxdensityskybox", "-1", FCVAR_CHEAT );
static ConVar fog_colorskybox( "fog_colorskybox", "-1 -1 -1", FCVAR_CHEAT );
static ConVar fog_enableskybox( "fog_enableskybox", "1", FCVAR_CHEAT );
static ConVar fog_maxdensity( "fog_maxdensity", "-1", FCVAR_CHEAT );
static ConVar fog_hdrcolorscale( "fog_hdrcolorscale", "-1", FCVAR_CHEAT );
static ConVar fog_hdrcolorscaleskybox( "fog_hdrcolorscaleskybox", "-1", FCVAR_CHEAT );
static ConVar fog_2dskyboxfogfactor( "fog_2dskyboxfogfactor", "-1", FCVAR_CHEAT );

void SetupCurrentView( const Vector &vecOrigin, const QAngle &angles, view_id_t viewID, bool bDrawWorldNormal = false, bool bCullFrontFaces = false );
void FinishCurrentView();

static void FogOverrideCallback( IConVar *pConVar, char const *pOldString, float flOldValue )
{
	C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !localPlayer )
		return;

	ConVarRef var( pConVar );
	if ( var.GetInt() == -1 )
	{
		fogparams_t *pFogParams = localPlayer->GetFogParams();

		float fogColor[3];
		fog_start.SetValue( GetFogStart( pFogParams, true ) );
		fog_end.SetValue( GetFogEnd( pFogParams, true ) );
		GetFogColor( pFogParams, fogColor, true, true );
		fog_color.SetValue( VarArgs( "%.1f %.1f %.1f", fogColor[0]*255, fogColor[1]*255, fogColor[2]*255 ) );
		fog_enable.SetValue( GetFogEnable( pFogParams, true ) );
		fog_startskybox.SetValue( GetSkyboxFogStart( true ) );
		fog_endskybox.SetValue( GetSkyboxFogEnd( true ) );
		fog_maxdensityskybox.SetValue( GetSkyboxFogMaxDensity( true ) );
		GetSkyboxFogColor( fogColor, true, true );
		fog_colorskybox.SetValue( VarArgs( "%.1f %.1f %.1f", fogColor[0]*255, fogColor[1]*255, fogColor[2]*255 ) );
		fog_enableskybox.SetValue( localPlayer->m_Local.m_skybox3d.fog.enable.Get() );
		fog_maxdensity.SetValue( GetFogMaxDensity( pFogParams, true ) );
		fog_hdrcolorscale.SetValue( pFogParams->HDRColorScale );
		fog_hdrcolorscaleskybox.SetValue( localPlayer->m_Local.m_skybox3d.fog.HDRColorScale.Get() );
	}
}

//-----------------------------------------------------------------------------
// Water-related convars
//-----------------------------------------------------------------------------
static ConVar r_debugcheapwater( "r_debugcheapwater", "0", FCVAR_CHEAT );
#ifndef _X360
static ConVar r_waterforceexpensive( "r_waterforceexpensive", "1" );
#endif
static ConVar r_waterforcereflectentities( "r_waterforcereflectentities", "1" );
static ConVar r_WaterDrawRefraction( "r_WaterDrawRefraction", "1", 0, "Enable water refraction" );
static ConVar r_WaterDrawReflection( "r_WaterDrawReflection", "1", 0, "Enable water reflection" );
static ConVar r_ForceWaterLeaf( "r_ForceWaterLeaf", "1", 0, "Enable for optimization to water - considers view in leaf under water for purposes of culling" );
static ConVar mat_drawwater( "mat_drawwater", "1", FCVAR_CHEAT );
static ConVar mat_clipz( "mat_clipz", "1" );


//-----------------------------------------------------------------------------
// Other convars
//-----------------------------------------------------------------------------
static ConVar cl_drawmonitors( "cl_drawmonitors", "1" );
static ConVar r_eyewaterepsilon( "r_eyewaterepsilon", "7.0f", FCVAR_CHEAT );

extern ConVar cl_leveloverview;

ConVar r_fastzreject( "r_fastzreject", "0", 0, "Activate/deactivates a fast z-setting algorithm to take advantage of hardware with fast z reject. Use -1 to default to hardware settings" );

//-----------------------------------------------------------------------------
// Globals
//-----------------------------------------------------------------------------
static Vector g_vecCurrentRenderOrigin(0,0,0);
static QAngle g_vecCurrentRenderAngles(0,0,0);
static Vector g_vecCurrentVForward(0,0,0), g_vecCurrentVRight(0,0,0), g_vecCurrentVUp(0,0,0);
static VMatrix g_matCurrentCamInverse;
bool s_bCanAccessCurrentView = false;
IntroData_t *g_pIntroData = NULL;
static bool	g_bRenderingView = false;			// For debugging...
static int g_CurrentViewID = VIEW_NONE;
bool g_bRenderingScreenshot = false;

static FrustumCache_t s_FrustumCache;
FrustumCache_t *FrustumCache( void )
{
	return &s_FrustumCache;
}


#define FREEZECAM_SNAPSHOT_FADE_SPEED 340
float g_flFreezeFlash[ MAX_SPLITSCREEN_PLAYERS ];

//-----------------------------------------------------------------------------

CON_COMMAND( r_cheapwaterstart,  "" )
{
	if( args.ArgC() == 2 )
	{
		float dist = atof( args[ 1 ] );
		view->SetCheapWaterStartDistance( dist );
	}
	else
	{
		float start, end;
		view->GetWaterLODParams( start, end );
		Warning( "r_cheapwaterstart: %f\n", start );
	}
}

CON_COMMAND( r_cheapwaterend,  "" )
{
	if( args.ArgC() == 2 )
	{
		float dist = atof( args[ 1 ] );
		view->SetCheapWaterEndDistance( dist );
	}
	else
	{
		float start, end;
		view->GetWaterLODParams( start, end );
		Warning( "r_cheapwaterend: %f\n", end );
	}
}


#ifdef PORTAL2
struct AperturePhotoViewQueue_t
{
	EHANDLE hEnt;
	ITexture *pTexture;
	int iFailedTries;
};
CUtlVector<AperturePhotoViewQueue_t> g_AperturePhotoQueue;

void Aperture_QueuePhotoView( EHANDLE hPhotoEntity, ITexture *pRenderTarget )
{
	if( pRenderTarget == NULL )
		return;

	AperturePhotoViewQueue_t temp;
	temp.hEnt = hPhotoEntity;
	temp.pTexture = pRenderTarget;
	temp.iFailedTries = 0;
	
	g_AperturePhotoQueue.AddToTail( temp );
}
#endif



//-----------------------------------------------------------------------------
// Describes a pruned set of leaves to be rendered this view. Reference counted
// because potentially shared by a number of views
//-----------------------------------------------------------------------------
struct ClientWorldListInfo_t : public CRefCounted1<WorldListInfo_t>
{
	ClientWorldListInfo_t() 
	{ 
		memset( (WorldListInfo_t *)this, 0, sizeof(WorldListInfo_t) ); 
		m_pOriginalLeafIndex = NULL;
		m_bPooledAlloc = false;
	}

	// Allocate a list intended for pruning
	static ClientWorldListInfo_t *AllocPooled( const ClientWorldListInfo_t &exemplar );

	// Because we remap leaves to eliminate unused leaves, we need a remap
	// when drawing translucent surfaces, which requires the *original* leaf index
	// using m_pOriginalLeafIndex[ remapped leaf index ] == actual leaf index
	uint16 *m_pOriginalLeafIndex;

private:
	virtual bool OnFinalRelease();

	bool m_bPooledAlloc;
	static CObjectPool<ClientWorldListInfo_t> gm_Pool;
};


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

class CWorldListCache
{
public:
	CWorldListCache()
	{

	}
	void Flush()
	{
		for ( int i = m_Entries.FirstInorder(); i != m_Entries.InvalidIndex(); i = m_Entries.NextInorder( i ) )
		{
			delete m_Entries[i];
		}
		m_Entries.RemoveAll();
	}

	bool Find( const CViewSetup &viewSetup, IWorldRenderList **ppList, ClientWorldListInfo_t **ppListInfo )
	{
		Entry_t lookup( viewSetup );

		int i = m_Entries.Find( &lookup );

		if ( i != m_Entries.InvalidIndex() )
		{
			Entry_t *pEntry = m_Entries[i];
			*ppList = InlineAddRef( pEntry->pList );
			*ppListInfo = InlineAddRef( pEntry->pListInfo );
			return true;
		}

		return false;
	}

	void Add( const CViewSetup &viewSetup, IWorldRenderList *pList, ClientWorldListInfo_t *pListInfo )
	{
		m_Entries.Insert( new Entry_t( viewSetup, pList, pListInfo ) );
	}

private:
	struct Entry_t
	{
		Entry_t( const CViewSetup &viewSetup, IWorldRenderList *pList = NULL, ClientWorldListInfo_t *pListInfo = NULL ) :
			pList( ( pList ) ? InlineAddRef( pList ) : NULL ),
			pListInfo( ( pListInfo ) ? InlineAddRef( pListInfo ) : NULL )
		{
            // @NOTE (toml 8/18/2006): because doing memcmp, need to fill all of the fields and the padding!
			memset( &m_bOrtho, 0, offsetof(Entry_t, pList ) - offsetof(Entry_t, m_bOrtho ) );
			m_bOrtho = viewSetup.m_bOrtho;			
			m_OrthoLeft = viewSetup.m_OrthoLeft;		
			m_OrthoTop = viewSetup.m_OrthoTop;
			m_OrthoRight = viewSetup.m_OrthoRight;
			m_OrthoBottom = viewSetup.m_OrthoBottom;
			fov = viewSetup.fov;				
			origin = viewSetup.origin;					
			angles = viewSetup.angles;				
			zNear = viewSetup.zNear;			
			zFar = viewSetup.zFar;			
			m_flAspectRatio = viewSetup.m_flAspectRatio;
			m_bOffCenter = viewSetup.m_bOffCenter;
			m_flOffCenterTop = viewSetup.m_flOffCenterTop;
			m_flOffCenterBottom = viewSetup.m_flOffCenterBottom;
			m_flOffCenterLeft = viewSetup.m_flOffCenterLeft;
			m_flOffCenterRight = viewSetup.m_flOffCenterRight;
		}

		~Entry_t()
		{
			if ( pList )
				pList->Release();
			if ( pListInfo )
				pListInfo->Release();
		}

		// The fields from CViewSetup that would actually affect the list
		float	m_OrthoLeft;		
		float	m_OrthoTop;
		float	m_OrthoRight;
		float	m_OrthoBottom;
		float	fov;				
		Vector	origin;					
		QAngle	angles;				
		float	zNear;			
		float	zFar;			
		float	m_flAspectRatio;
		float	m_flOffCenterTop;
		float	m_flOffCenterBottom;
		float	m_flOffCenterLeft;
		float	m_flOffCenterRight;
		bool	m_bOrtho;			
		bool	m_bOffCenter;

		IWorldRenderList *pList;
		ClientWorldListInfo_t *pListInfo;
	};

	class CEntryComparator
	{
	public:
		CEntryComparator( int ) {}
		bool operator!() const { return false; }
		bool operator()( const Entry_t *lhs, const Entry_t *rhs ) const 
		{ 
			return ( memcmp( lhs, rhs, sizeof(Entry_t) - ( sizeof(Entry_t) - offsetof(Entry_t, pList ) ) ) < 0 );
		}
	};

	CUtlRBTree<Entry_t *, unsigned short, CEntryComparator> m_Entries;
};

CWorldListCache g_WorldListCache;

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
class CBaseWorldView : public CRendering3dView
{
	DECLARE_CLASS( CBaseWorldView, CRendering3dView );
protected:
	CBaseWorldView(CViewRender *pMainView) : CRendering3dView( pMainView ), m_flWaterFogFar( 0.0f ) {}
	CShadowMapReceiverScope m_ShadowReceiverScope;
	view_id_t m_WorldViewID = VIEW_ILLEGAL;

	virtual bool	AdjustView( float waterHeight );

	void DrawSetup( float waterHeight, view_id_t viewID, int iForceViewLeaf = -1 );
	void DrawExecute( float waterHeight, float waterZAdjust, float flWaterFogEnd, bool bCheapWaterView = false );

	virtual void	PushView( float waterHeight );
	virtual void	PopView();

protected:
	void DrawWaterFogFarPlane( float flWaterFogEnd );
	void			CollectMotionVectorRenderables( CUtlVector< CClientRenderablesList::CEntry > &list );
	void			DrawMotionVectors( const CUtlVector< CClientRenderablesList::CEntry > &list );
	void			DrawDeferredSkybox( view_id_t viewID );

	float m_flWaterFogFar;
};



//-----------------------------------------------------------------------------
// Standard 3d skybox view
//-----------------------------------------------------------------------------
class CSkyboxView : public CBaseWorldView
{
	DECLARE_CLASS( CSkyboxView, CBaseWorldView );
public:
	CSkyboxView(CViewRender *pMainView) : 
		CBaseWorldView( pMainView ),
		m_pSky3dParams( NULL )
	  {
	  }

	bool			Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, bool bDeferred = false );
	void			Draw();

protected:

#ifdef PORTAL
	virtual bool ShouldDrawPortals() { return false; }
#endif

	virtual SkyboxVisibility_t	ComputeSkyboxVisibility();

	bool			GetSkyboxFogEnable();

	void			Enable3dSkyboxFog( void );
	void			DrawInternal( view_id_t iSkyBoxViewID = VIEW_3DSKY, bool bInvokePreAndPostRender = true, ITexture *pRenderTarget = NULL );

	sky3dparams_t *	PreRender3dSkyboxWorld( SkyboxVisibility_t nSkyboxVisible );

	sky3dparams_t *m_pSky3dParams;
};

void TransformFromWorldToSkyboxSpace( const sky3dparams_t &skyboxParams, const Vector &worldPos, Vector &skyboxPos )
{
	if ( skyboxParams.scale > 0 )
	{
		float scale = 1.0f / skyboxParams.scale;
		VectorScale( worldPos, scale, skyboxPos );
	}
	VectorAdd( skyboxPos, skyboxParams.origin, skyboxPos );
}

float TransformZFromWorldToSkyboxSpace( const sky3dparams_t &skyboxParams, float worldZ )
{
	float skyboxZ;
	if ( skyboxParams.scale > 0 )
	{
		float scale = 1.0f / skyboxParams.scale;
		skyboxZ = worldZ * scale;
	}
	skyboxZ += skyboxParams.origin.GetZ();
	return skyboxZ;
}

unsigned char *SetAreaTo3dsky( const sky3dparams_t &skyboxParams )
{
	unsigned char **areabits = render->GetAreaBits();
	unsigned char *savebits;
	unsigned char tmpbits[ 32 ];
	savebits = *areabits;
	memset( tmpbits, 0, sizeof(tmpbits) );

	// set the sky area bit
	tmpbits[skyboxParams.area >> 3] |= 1 << ( skyboxParams.area & 7 );

	*areabits = tmpbits;

	return savebits;
}

ConVar mat_skybox_water_reflection( "mat_skybox_water_reflection", "1" );
ConVar mat_skybox_reflection_clip( "mat_skybox_reflection_clip", "0" );

class CAboveWaterSkyboxView : public CSkyboxView
{
	DECLARE_CLASS( CAboveWaterSkyboxView, CSkyboxView );
public:
	CAboveWaterSkyboxView( CViewRender *pMainView ) : BaseClass( pMainView ), m_SkyboxReflectionView( pMainView )
	{
	}

	bool Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, const VisibleFogVolumeInfo_t &fogInfo )
	{
		bool retVal = BaseClass::Setup( view, pClearFlags, pSkyboxVisible );
		// Override draw flags set by BaseClass::Setup
		// We don't care to render anything underwater here.
		m_DrawFlags &= ~( DF_RENDER_UNDERWATER | DF_DRAW_ENTITITES );
		m_fogInfo = fogInfo;
		return retVal;
	}

	void Draw()
	{
		if ( mat_skybox_water_reflection.GetBool() )
		{
			// render reflection of the skybox into the reflection render target.
			int nClearFlags = VIEW_CLEAR_DEPTH;
//			int nClearFlags = VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR;
			SkyboxVisibility_t skyboxVisibility;
			if ( m_SkyboxReflectionView.Setup( *this, &nClearFlags, &skyboxVisibility ) )
			{
				m_pMainView->AddViewToScene( &m_SkyboxReflectionView );
			}
		}
		BaseClass::Draw();
	}

	class CSkyboxReflectionView : public CSkyboxView
	{
		DECLARE_CLASS( CSkyboxReflectionView, CSkyboxView );
	public:
		CSkyboxReflectionView( CViewRender *pMainView ) : CSkyboxView( pMainView ) {}

		bool Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible )
		{
			BaseClass::Setup( view, pClearFlags, pSkyboxVisible );

			*pSkyboxVisible = ComputeSkyboxVisibility();
			m_pSky3dParams = PreRender3dSkyboxWorld( *pSkyboxVisible );

			if ( !m_pSky3dParams )
			{
				return false;
			}

			// At this point, we've cleared everything we need to clear
			// The next path will need to clear depth, though.
			m_ClearFlags = *pClearFlags;
			*pClearFlags &= ~( VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH | VIEW_CLEAR_STENCIL | VIEW_CLEAR_FULL_TARGET );
			*pClearFlags |= VIEW_CLEAR_DEPTH; // Need to clear depth after rednering the skybox

			// NOTE: Clearing the color is unnecessary since we're drawing the skybox
			// and dest-alpha is never used in the reflection
			m_DrawFlags = DF_RENDER_REFLECTION | DF_NO_WATER_PLANE_FUDGE | DF_RENDER_ABOVEWATER;
			if ( mat_skybox_reflection_clip.GetBool() )
			{
				m_DrawFlags |= DF_CLIP_Z | DF_CLIP_BELOW;
			}
			// Don't do z prepass. . . it's a perf loss.
			m_DrawFlags |= DF_NO_Z_PREPASS;

			// NOTE: This will cause us to draw the 2d skybox in the reflection 
			if( r_skybox.GetBool() )
			{
				m_DrawFlags |= DF_DRAWSKYBOX;
			}

			bool bReflectEntities = true;
			if( bReflectEntities )
			{
				m_DrawFlags |= DF_DRAW_ENTITITES;
			}
			return true;
		}
		void Draw()
		{
			CMatRenderContextPtr pRenderContext( materials );
			PIXEVENT( pRenderContext, "3D skybox water reflection" );
			TransformFromWorldToSkyboxSpace( *m_pSky3dParams, origin, origin );

			Enable3dSkyboxFog();
			
			unsigned char *savebits = SetAreaTo3dsky( *m_pSky3dParams );

			// BUGBUG: Fix this!!!  We shouldn't need to call setup vis for the sky if we're connecting
			// the areas.  We'd have to mark all the clusters in the skybox area in the PVS of any 
			// cluster with sky.  Then we could just connect the areas to do our vis.
			//m_bOverrideVisOrigin could hose us here, so call direct
			render->ViewSetupVis( false, 1, &m_pSky3dParams->origin.Get() );

			// Store off view origin and angles and set the new view
			int nSaveViewID = CurrentViewID();
			SetupCurrentView( origin, angles, VIEW_REFLECTION );

			// Disable occlusion visualization in reflection
			bool bVisOcclusion = r_visocclusion.GetBool();
			r_visocclusion.SetValue( 0 );

			float waterZ = TransformZFromWorldToSkyboxSpace( *m_pSky3dParams, GetOuter()->m_fogInfo.m_flWaterHeight );

			DrawSetup( waterZ, VIEW_REFLECTION );

			DrawExecute( waterZ, 0.0f, 0.0f );

			r_visocclusion.SetValue( bVisOcclusion );

			// finish off the view and restore the previous view.
			SetupCurrentView( origin, angles, ( view_id_t )nSaveViewID );

			// This is here for multithreading
			pRenderContext->Flush();

			// restore old area bits
			unsigned char **areabits = render->GetAreaBits();
			*areabits = savebits;
		}

	private:
		CAboveWaterSkyboxView *GetOuter() { return GET_OUTER( CAboveWaterSkyboxView, m_SkyboxReflectionView ); }
	};

	friend class CSkyboxReflectionView;

	CSkyboxReflectionView m_SkyboxReflectionView;
	VisibleFogVolumeInfo_t m_fogInfo;
};

//-----------------------------------------------------------------------------
// 3d skybox view when drawing portals
//-----------------------------------------------------------------------------
#ifdef PORTAL
class CPortalSkyboxView : public CSkyboxView
{
	DECLARE_CLASS( CPortalSkyboxView, CSkyboxView );
public:
	CPortalSkyboxView(CViewRender *pMainView) : 
	  CSkyboxView( pMainView ),
		  m_pRenderTarget( NULL )
	  {}

	  bool			Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, ITexture *pRenderTarget = NULL );

	  //Skybox drawing through portals with workarounds to fix area bits, position/scaling, view id's..........
	  void			Draw();

private:
	virtual SkyboxVisibility_t	ComputeSkyboxVisibility();

	ITexture *m_pRenderTarget;
};
#endif


//-----------------------------------------------------------------------------
// Shadow depth texture
//-----------------------------------------------------------------------------
class CShadowDepthView : public CRendering3dView
{
	DECLARE_CLASS( CShadowDepthView, CRendering3dView );
public:
	CShadowDepthView(CViewRender *pMainView) : CRendering3dView( pMainView ) {}

	void Setup( const CViewSetup &shadowViewIn, ITexture *pRenderTarget, ITexture *pDepthTexture );
	void Draw();

private:
	ITexture *m_pRenderTarget;
	ITexture *m_pDepthTexture;
};

//-----------------------------------------------------------------------------
// Freeze frame. Redraws the frame at which it was enabled.
//-----------------------------------------------------------------------------
class CFreezeFrameView : public CRendering3dView
{
	DECLARE_CLASS( CFreezeFrameView, CRendering3dView );
public:
	CFreezeFrameView(CViewRender *pMainView) : CRendering3dView( pMainView ) {}

	void Setup( const CViewSetup &view );
	void Draw();

private:
	CMaterialReference m_pFreezeFrame;
	CMaterialReference m_TranslucentSingleColor;

	int					m_nSubRect[ 4 ];
	int					m_nScreenSize[ 2 ];
};


//-----------------------------------------------------------------------------
// Draws the scene when there's no water or only cheap water
//-----------------------------------------------------------------------------
class CSimpleWorldView : public CBaseWorldView
{
	DECLARE_CLASS( CSimpleWorldView, CBaseWorldView );
public:
	CSimpleWorldView(CViewRender *pMainView) : CBaseWorldView( pMainView ) {}

	void			Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t& info, ViewCustomVisibility_t *pCustomVisibility = NULL );
	void			Draw();

protected:
	void DrawSimpleWorld( view_id_t viewID );

private: 
	VisibleFogVolumeInfo_t m_fogInfo;

};


//-----------------------------------------------------------------------------
// Base class for scenes with water
//-----------------------------------------------------------------------------
class CBaseWaterView : public CBaseWorldView
{
	DECLARE_CLASS( CBaseWaterView, CBaseWorldView );
public:
	CBaseWaterView(CViewRender *pMainView) : 
		CBaseWorldView( pMainView ),
		m_SoftwareIntersectionView( pMainView )
	{}

	//	void Setup( const CViewSetup &, const WaterRenderInfo_t& info );

protected:
	void			CalcWaterEyeAdjustments( const VisibleFogVolumeInfo_t &fogInfo, float &newWaterHeight, float &waterZAdjust, bool bSoftwareUserClipPlane );

	class CSoftwareIntersectionView : public CBaseWorldView
	{
		DECLARE_CLASS( CSoftwareIntersectionView, CBaseWorldView );
	public:
		CSoftwareIntersectionView(CViewRender *pMainView) : CBaseWorldView( pMainView ) {}

		void Setup( bool bAboveWater );
		void Draw();

	private: 
		CBaseWaterView *GetOuter() { return GET_OUTER( CBaseWaterView, m_SoftwareIntersectionView ); }
	};

	friend class CSoftwareIntersectionView;

	CSoftwareIntersectionView m_SoftwareIntersectionView;

	WaterRenderInfo_t m_waterInfo;
	float m_waterHeight;
	float m_waterZAdjust;
	bool m_bSoftwareUserClipPlane;
	VisibleFogVolumeInfo_t m_fogInfo;
};


//-----------------------------------------------------------------------------
// Scenes above water
//-----------------------------------------------------------------------------
class CAboveWaterView : public CBaseWaterView
{
	DECLARE_CLASS( CAboveWaterView, CBaseWaterView );
public:
	CAboveWaterView(CViewRender *pMainView) : 
		CBaseWaterView( pMainView ),
		m_ReflectionView( pMainView ),
		m_IntersectionView( pMainView ),
		m_WaterSurfaceView( pMainView ),
		m_TranslucentEntitiesAboveWaterView( pMainView )
	{}

	void Setup( const CViewSetup &view, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t &waterInfo, bool bPreserveSkyColor );
	void			Draw();

	class CReflectionView : public CBaseWorldView
	{
		DECLARE_CLASS( CReflectionView, CBaseWorldView );
	public:
		CReflectionView(CViewRender *pMainView) : CBaseWorldView( pMainView ) {}

		void Setup( bool bReflectEntities, bool bReflect2DSkybox );
		void Draw();

	private:
		CAboveWaterView *GetOuter() { return GET_OUTER( CAboveWaterView, m_ReflectionView ); }
	};

	class CIntersectionView : public CBaseWorldView
	{
		DECLARE_CLASS( CIntersectionView, CBaseWorldView );
	public:
		CIntersectionView(CViewRender *pMainView) : CBaseWorldView( pMainView ) {}

		void Setup();
		void Draw();

	private:
		CAboveWaterView *GetOuter() { return GET_OUTER( CAboveWaterView, m_IntersectionView ); }
	};

	class CWaterSurfaceView : public CBaseWorldView
	{
		DECLARE_CLASS( CWaterSurfaceView, CBaseWorldView );
	public:
		CWaterSurfaceView( CViewRender *pMainView ) : CBaseWorldView( pMainView ) {}

		void Setup();
		void Draw();

	private:
		CAboveWaterView *GetOuter() { return GET_OUTER( CAboveWaterView, m_WaterSurfaceView ); }
	};

	class CTranslucentEntitiesAboveWaterView : public CBaseWorldView
	{
		DECLARE_CLASS( CWaterSurfaceView, CBaseWorldView );
	public:
		CTranslucentEntitiesAboveWaterView( CViewRender *pMainView ) : CBaseWorldView( pMainView ) {}

		void Setup();
		void Draw();

		void DrawExecute( float waterHeight, view_id_t viewID, float waterZAdjust, float flWaterFogEnd );


	private:
		CAboveWaterView *GetOuter() { return GET_OUTER( CAboveWaterView, m_TranslucentEntitiesAboveWaterView ); }
	};

	friend class CReflectionView;
	friend class CIntersectionView;
	friend class CWaterSurfaceView;
	friend class CTranslucentEntitiesAboveWaterView;

	bool m_bViewIntersectsWater;

	CReflectionView m_ReflectionView;
	CIntersectionView m_IntersectionView;
	CWaterSurfaceView m_WaterSurfaceView;
	CTranslucentEntitiesAboveWaterView m_TranslucentEntitiesAboveWaterView;
};


//-----------------------------------------------------------------------------
// Scenes below water
//-----------------------------------------------------------------------------
class CUnderWaterView : public CBaseWaterView
{
	DECLARE_CLASS( CUnderWaterView, CBaseWaterView );
public:
	CUnderWaterView(CViewRender *pMainView) : 
		CBaseWaterView( pMainView ),
		m_RefractionView( pMainView )
	{}

	void			Setup( const CViewSetup &view, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t& info );
	void			Draw();

	class CRefractionView : public CBaseWorldView
	{
		DECLARE_CLASS( CRefractionView, CBaseWorldView );
	public:
		CRefractionView(CViewRender *pMainView) : CBaseWorldView( pMainView ) {}

		void Setup();
		void Draw();

	private:
		CUnderWaterView *GetOuter() { return GET_OUTER( CUnderWaterView, m_RefractionView ); }
	};

	friend class CRefractionView;

	bool m_bDrawSkybox; // @MULTICORE (toml 8/17/2006): remove after setup hoisted

	CRefractionView m_RefractionView;
};


//-----------------------------------------------------------------------------
// Scenes containing reflective glass
//-----------------------------------------------------------------------------
class CReflectiveGlassView : public CSimpleWorldView
{
	DECLARE_CLASS( CReflectiveGlassView, CSimpleWorldView );
public:
	CReflectiveGlassView( CViewRender *pMainView ) : BaseClass( pMainView )
	{
	}

	virtual bool AdjustView( float flWaterHeight );
	virtual void PushView( float waterHeight );
	virtual void PopView( );
	void Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t &waterInfo, const cplane_t &reflectionPlane );
	void Draw();

	cplane_t m_ReflectionPlane;
};

class CRefractiveGlassView : public CSimpleWorldView
{
	DECLARE_CLASS( CRefractiveGlassView, CSimpleWorldView );
public:
	CRefractiveGlassView( CViewRender *pMainView ) : BaseClass( pMainView )
	{
	}

	virtual bool AdjustView( float flWaterHeight );
	virtual void PushView( float waterHeight );
	virtual void PopView( );
	void Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t &waterInfo, const cplane_t &reflectionPlane );
	void Draw();

	cplane_t m_ReflectionPlane;
};




//-----------------------------------------------------------------------------
// view of a single entity by itself
//-----------------------------------------------------------------------------
#ifdef PORTAL2
class CAperturePhotoView : public CSimpleWorldView
{
	DECLARE_CLASS( CAperturePhotoView, CSimpleWorldView );
public:
	CAperturePhotoView(CViewRender *pMainView) : 
	  CSimpleWorldView( pMainView ),
		  m_pRenderTarget( NULL )
	  {}

	  bool			Setup( C_BaseEntity *pTargetEntity, const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, ITexture *pRenderTarget = NULL );

	  //Skybox drawing through portals with workarounds to fix area bits, position/scaling, view id's..........
	  void			Draw();

#ifdef PORTAL
	  virtual bool	ShouldDrawPortals() { return false; }
#endif

private:
	ITexture *m_pRenderTarget;
	C_BaseEntity *m_pTargetEntity;
};
#endif


//-----------------------------------------------------------------------------
// Computes draw flags for the engine to build its world surface lists
//-----------------------------------------------------------------------------
static inline unsigned long BuildEngineDrawWorldListFlags( unsigned nDrawFlags )
{
	unsigned long nEngineFlags = 0;

	if ( ( nDrawFlags & DF_SKIP_WORLD ) == 0 )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_WORLD_GEOMETRY;
	}

	if ( ( nDrawFlags & DF_SKIP_WORLD_DECALS_AND_OVERLAYS ) == 0 )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_DECALS_AND_OVERLAYS;
	}

	if ( nDrawFlags & DF_DRAWSKYBOX )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_SKYBOX;
	}

	if ( nDrawFlags & DF_RENDER_ABOVEWATER )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_STRICTLYABOVEWATER;
		nEngineFlags |= DRAWWORLDLISTS_DRAW_INTERSECTSWATER;
	}

	if ( nDrawFlags & DF_RENDER_UNDERWATER )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_STRICTLYUNDERWATER;
		nEngineFlags |= DRAWWORLDLISTS_DRAW_INTERSECTSWATER;
	}

	if ( nDrawFlags & DF_RENDER_WATER )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_WATERSURFACE;
	}

	if( nDrawFlags & DF_CLIP_SKYBOX )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_CLIPSKYBOX;
	}

	if( nDrawFlags & DF_SHADOW_DEPTH_MAP )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_SHADOWDEPTH;
		nEngineFlags &= ~DRAWWORLDLISTS_DRAW_DECALS_AND_OVERLAYS;
	}

	if( nDrawFlags & DF_RENDER_REFRACTION )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_REFRACTION;
	}

	if( nDrawFlags & DF_RENDER_REFLECTION )
	{
		nEngineFlags |= DRAWWORLDLISTS_DRAW_REFLECTION;
	}

	return nEngineFlags;
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
static void SetClearColorToFogColor()
{
	unsigned char ucFogColor[3];
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->GetFogColor( ucFogColor );
	if( g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_INTEGER )
	{
		// @MULTICORE (toml 8/16/2006): Find a way to not do this twice in eye above water case
		float scale = LinearToGammaFullRange( pRenderContext->GetToneMappingScaleLinear().x );
		ucFogColor[0] *= scale;
		ucFogColor[1] *= scale;
		ucFogColor[2] *= scale;
	}
	pRenderContext->ClearColor4ub( ucFogColor[0], ucFogColor[1], ucFogColor[2], 255 );
}

//-----------------------------------------------------------------------------
// Precache of necessary materials
//-----------------------------------------------------------------------------

#ifdef HL2_CLIENT_DLL
PRECACHE_REGISTER_BEGIN( GLOBAL, PrecacheViewRender )
	PRECACHE( MATERIAL, "scripted/intro_screenspaceeffect" )
PRECACHE_REGISTER_END()
#endif

PRECACHE_REGISTER_BEGIN( GLOBAL, PrecachePostProcessingEffects )
	PRECACHE( MATERIAL, "dev/blurfiltery_and_add_nohdr" )
	PRECACHE( MATERIAL, "dev/blurfilterx" )
	PRECACHE( MATERIAL, "dev/blurfilterx_nohdr" )
	PRECACHE( MATERIAL, "dev/blurfiltery" )
	PRECACHE( MATERIAL, "dev/blurfiltery_nohdr" )
	PRECACHE( MATERIAL, "dev/blurfiltery_nohdr_clear" )
	PRECACHE( MATERIAL, "dev/bloomadd" )
	PRECACHE( MATERIAL, "dev/downsample" )
	PRECACHE( MATERIAL, "dev/downsample_non_hdr" )
	PRECACHE( MATERIAL, "dev/no_pixel_write" )
	PRECACHE( MATERIAL, "dev/lumcompare" )
	PRECACHE( MATERIAL, "dev/floattoscreen_combine" )
	PRECACHE( MATERIAL, "dev/copyfullframefb_vanilla" )
	PRECACHE( MATERIAL, "dev/copyfullframefb" )
	PRECACHE( MATERIAL, "dev/engine_post" )
	PRECACHE( MATERIAL, "dev/engine_post_splitscreen" )
	PRECACHE( MATERIAL, "dev/motion_blur" )
	PRECACHE( MATERIAL, "dev/motion_blur_mv" )
	PRECACHE( MATERIAL, "dev/halo_add_to_screen" )
	PRECACHE( MATERIAL, "dev/depth_of_field" )
	PRECACHE( MATERIAL, "dev/blurgaussian_3x3" )
	PRECACHE( MATERIAL, "dev/fade_blur" )
	#ifdef LEFT4DEAD
		PRECACHE( MATERIAL, "dev/glow_color" )
		PRECACHE( MATERIAL, "dev/glow_downsample" )
		PRECACHE( MATERIAL, "dev/glow_blur_x" )
		PRECACHE( MATERIAL, "dev/glow_blur_y" )
	#endif
PRECACHE_REGISTER_END( )

//-----------------------------------------------------------------------------
// Accessors to return the current view being rendered
//-----------------------------------------------------------------------------
const Vector &CurrentViewOrigin()
{
	Assert( s_bCanAccessCurrentView );
	return g_vecCurrentRenderOrigin;
}

// Used for debugging only!
const Vector &UnreliableCachedViewOrigin()
{
	return g_vecCurrentRenderOrigin;
}

const QAngle &CurrentViewAngles()
{
	Assert( s_bCanAccessCurrentView );
	return g_vecCurrentRenderAngles;
}

const Vector &CurrentViewForward()
{
	Assert( s_bCanAccessCurrentView );
	return g_vecCurrentVForward;
}

// Used for debugging only!
const Vector &UnreliableCachedViewForward()
{
	return g_vecCurrentVForward;
}


const Vector &CurrentViewRight()
{
	Assert( s_bCanAccessCurrentView );
	return g_vecCurrentVRight;
}

const Vector &CurrentViewUp()
{
	Assert( s_bCanAccessCurrentView );
	return g_vecCurrentVUp;
}

// Used for debugging only!
const Vector &UnreliableCachedViewUp()
{
	return g_vecCurrentVUp;
}

const VMatrix &CurrentWorldToViewMatrix()
{
	Assert( s_bCanAccessCurrentView );
	return g_matCurrentCamInverse;
}


//-----------------------------------------------------------------------------
// Methods to set the current view/guard access to view parameters
//-----------------------------------------------------------------------------
void AllowCurrentViewAccess( bool allow )
{
	s_bCanAccessCurrentView = allow;
}

bool IsCurrentViewAccessAllowed()
{
	return s_bCanAccessCurrentView;
}

static ConVar mat_lpreview_mode( "mat_lpreview_mode", "-1", FCVAR_CHEAT );
void SetupCurrentView( const Vector &vecOrigin, const QAngle &angles, view_id_t viewID, bool bDrawWorldNormal, bool bCullFrontFaces )
{
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	// Store off view origin and angles
	g_vecCurrentRenderOrigin = vecOrigin;
	g_vecCurrentRenderAngles = angles;

	// Compute the world->main camera transform
	ComputeCameraVariables( vecOrigin, angles, 
		&g_vecCurrentVForward, &g_vecCurrentVRight, &g_vecCurrentVUp, &g_matCurrentCamInverse );

	g_CurrentViewID = viewID;
	AllowCurrentViewAccess( true );

	// Cache off fade distances
	float flScreenFadeMinSize, flScreenFadeMaxSize;
	view->GetScreenFadeDistances( &flScreenFadeMinSize, &flScreenFadeMaxSize );
	modelinfo->SetViewScreenFadeRange( flScreenFadeMinSize, flScreenFadeMaxSize );

	CMatRenderContextPtr pRenderContext( materials );

	if ( bDrawWorldNormal )
		pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_ENABLE_FIXED_LIGHTING, ENABLE_FIXED_LIGHTING_OUTPUTNORMAL_AND_DEPTH );

	if ( mat_lpreview_mode.GetInt() != -1 )
		pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_ENABLE_FIXED_LIGHTING, mat_lpreview_mode.GetInt() );

	if ( bCullFrontFaces )
	{
		pRenderContext->FlipCulling( true );
	}
}

view_id_t CurrentViewID()
{
	Assert( g_CurrentViewID != VIEW_ILLEGAL );
	return ( view_id_t )g_CurrentViewID;
}

//-----------------------------------------------------------------------------
// Purpose: Portal views are considered 'Main' views. This function tests a view id 
//			against all view ids used by portal renderables, as well as the main view.
//-----------------------------------------------------------------------------
bool IsMainView ( view_id_t id )
{
#if defined(PORTAL)
	return ( (id == VIEW_MAIN) || g_pPortalRender->IsPortalViewID( id ) );
#else
	return (id == VIEW_MAIN);
#endif
}

void FinishCurrentView()
{
	AllowCurrentViewAccess( false );
}

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
void CSimpleRenderExecutor::AddView( CRendering3dView *pView )
{
 	CBase3dView *pPrevRenderer = m_pMainView->SetActiveRenderer( pView );
	pView->Draw();
	m_pMainView->SetActiveRenderer( pPrevRenderer );
}

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CViewRender::CViewRender()
	: m_SimpleExecutor( this )
{
	m_flCheapWaterStartDistance = 0.0f;
	m_flCheapWaterEndDistance = 0.1f;
	m_BaseDrawFlags = 0;
	m_pActiveRenderer = NULL;
	m_pDeferredSkybox = NULL;
	m_pViewModelPrepassView = NULL;
	m_bViewModelDepthInScene = false;
	m_pCurrentlyDrawingEntity = NULL;
	m_bAllowViewAccess = false;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
inline bool CViewRender::ShouldDrawEntities( void )
{
	return ( !m_pDrawEntities || (m_pDrawEntities->GetInt() != 0) );
}


//-----------------------------------------------------------------------------
// Purpose: Check all conditions which would prevent drawing the view model
// Input  : drawViewmodel - 
//			*viewmodel - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CViewRender::ShouldDrawViewModel( bool bDrawViewmodel )
{
	if ( !bDrawViewmodel )
		return false;

	if ( !r_drawviewmodel.GetBool() )
		return false;

	ASSERT_LOCAL_PLAYER_RESOLVABLE();

	if ( !C_BasePlayer::GetLocalPlayer() )
		return false;

	if ( C_BasePlayer::GetLocalPlayer()->ShouldDrawLocalPlayer() )
		return false;

	if ( !ShouldDrawEntities() )
		return false;

	if ( render->GetViewEntity() > gpGlobals->maxClients )
		return false;

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CViewRender::UpdateRefractIfNeededByList( CViewModelRenderablesList::RenderGroups_t &list )
{
	int nCount = list.Count();
	for( int i=0; i < nCount; ++i )
	{
		IClientRenderable *pRenderable = list[i].m_pRenderable;
		Assert( pRenderable );
		if ( pRenderable->GetRenderFlags() & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB )
		{
			UpdateRefractTexture();
			return true;
		}
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CViewRender::DrawRenderablesInList( CViewModelRenderablesList::RenderGroups_t &renderGroups, int flags, bool motion )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
#if defined( DBGFLAG_ASSERT )
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
#endif
	Assert( m_pCurrentlyDrawingEntity == NULL );
	int nCount = renderGroups.Count();
	for( int i=0; i < nCount; ++i )
	{
		IClientRenderable *pRenderable = renderGroups[i].m_pRenderable;
		Assert( pRenderable );

		// Non-view models wanting to render in view model list...
		if ( pRenderable->ShouldDraw() )
		{
			Assert( !IsSplitScreenSupported() || pRenderable->ShouldDrawForSplitScreenUser( nSlot ) );
			if ( motion )
			{
				// Model-less viewmodel effects (e.g. muzzle particles) have no model transforms to replay.
				if ( !pRenderable->GetModel() )
					continue;
				MotionVectorsDX12_SetObject( pRenderable );
			}
			m_pCurrentlyDrawingEntity = pRenderable->GetIClientUnknown()->GetBaseEntity();
			pRenderable->DrawModel( STUDIO_RENDER | flags, renderGroups[i].m_InstanceData );
		}
	}
	m_pCurrentlyDrawingEntity = NULL;
}

// Viewmodels are drawn into the front of the depth range so nothing of the scene intersects them. The screen-space
// effects read native depth below this as "no geometry" (DX12_VIEWMODEL_DEPTH_MAX, viewmodel_depth.hlsli).
static const float kViewModelDepthRangeMax = 0.1f;

void CViewRender::DrawViewModelMotionVectors( const CViewSetup &viewRender, CViewModelRenderablesList &list,
	bool bDepthHack )
{
	VPROF_BUDGET( "CViewRender::DrawViewModelMotionVectors", VPROF_BUDGETGROUP_OTHER_UNACCOUNTED );

	// Empty automatic passes advance camera history without copying unchanged
	// motion. Force mode retains the ordinary pass for custom target users.
	auto &opaque = list.m_RenderGroups[ CViewModelRenderablesList::VM_GROUP_OPAQUE ];
	auto &translucent = list.m_RenderGroups[ CViewModelRenderablesList::VM_GROUP_TRANSLUCENT ];

	CMatRenderContextPtr pRenderContext( materials );
	// The pushed viewport is 0..1 deep. The viewmodels were drawn (and, with r_viewmodel_depth_prepass, put into the
	// depth buffer) through DepthRange( 0, kViewModelDepthRangeMax ): their velocity draws must land on that same depth
	// or the LEQUAL test rejects them, leaving the camera reprojection of their compressed depth (a large bogus velocity
	// that motion blur smears the weapon with).
	if ( bDepthHack )
		pRenderContext->DepthRange( 0.0f, kViewModelDepthRangeMax );
	const Rect_t viewport = { viewRender.x, viewRender.y, viewRender.width, viewRender.height };
	if ( !MotionVectorsDX12_BeginPass( pRenderContext, viewport, true, opaque.Count() || translucent.Count() ) )
		return;

	// A single blended material can put the whole model (including opaque meshes and bonemerged arms)
	// in the translucent group. Replay both colour submissions against their final depth in one camera pass.
	DrawRenderablesInList( opaque, 0, true );
	DrawRenderablesInList( translucent, STUDIO_TRANSPARENCY, true );

	MotionVectorsDX12_EndPass( pRenderContext );
}

// The projection the viewmodels are drawn with: the main view through their own field of view and depth planes.
static CViewSetup ViewModelViewSetup( const CViewSetup &view )
{
	CViewSetup viewModelSetup( view );
	viewModelSetup.zNear = view.zNearViewmodel;
	viewModelSetup.zFar = view.zFarViewmodel;
	viewModelSetup.fov = view.fovViewmodel;
	viewModelSetup.m_flAspectRatio = engine->GetScreenAspectRatio( view.width, view.height );
	return viewModelSetup;
}

static bool ViewModelListNeedsFrameBuffer( const CViewModelRenderablesList::RenderGroups_t &list )
{
	for ( int i = 0; i < list.Count(); ++i )
	{
		if ( list[i].m_pRenderable->GetRenderFlags() & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB )
			return true;
	}
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Opaque viewmodel depth, drawn inside the main view's opaque depth prepass with the projection, depth
//			range and submission DrawViewModels uses after the scene. Nothing of the 3D scene shows through an
//			opaque viewmodel, so the world, renderables and translucents are then not shaded under it, and the
//			viewmodels' own colour pass has no overdraw.
//-----------------------------------------------------------------------------
void CViewRender::DrawViewModelDepthPrepass()
{
#ifndef PORTAL // Near a portal the viewmodels clear depth instead of using the depth range this relies on.
	if ( !m_pViewModelPrepassView || !r_viewmodel_depth_prepass.GetBool() || ToolsEnabled() || !ShouldDrawViewModel( true ) )
		return;
	// Depth of field filters the scene before the viewmodels are drawn, so it needs the scene behind them.
	if ( IsDepthOfFieldEnabled() )
		return;
	CViewModelRenderablesList list;
	ClientLeafSystem()->CollateViewModelRenderables( &list );
	CViewModelRenderablesList::RenderGroups_t &opaqueList = list.m_RenderGroups[ CViewModelRenderablesList::VM_GROUP_OPAQUE ];
	if ( opaqueList.Count() == 0 )
		return;
	// A refracting viewmodel samples the scene behind it (UpdateRefractIfNeededByList).
	if ( ViewModelListNeedsFrameBuffer( opaqueList ) ||
		ViewModelListNeedsFrameBuffer( list.m_RenderGroups[ CViewModelRenderablesList::VM_GROUP_TRANSLUCENT ] ) )
		return;

	CMatRenderContextPtr pRenderContext( materials );
	// Water fog selects another vertex shader combo than the fog-free colour pass; only identical vertex programs
	// are relied on to reproduce the depth.
	if ( pRenderContext->GetFogMode() == MATERIAL_FOG_LINEAR_BELOW_FOG_Z )
		return;
	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PushMatrix();
	m_ViewModelDepthSetup = ViewModelViewSetup( *m_pViewModelPrepassView );
	render->Push3DView( pRenderContext, m_ViewModelDepthSetup, 0, NULL, GetFrustum() );
	pRenderContext->DepthRange( 0.0f, kViewModelDepthRangeMax );
	DrawRenderablesInList( opaqueList );
	m_bViewModelDepthInScene = true;
	pRenderContext->DepthRange( 0.0f, 1.0f );
	render->PopView( pRenderContext, GetFrustum() );
	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PopMatrix();
	// DrawRenderablesInList leaves the viewmodels' alpha and colour modulation set.
	static const float one[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	render->SetColorModulation( one );
	render->SetBlend( 1.0f );
#endif
}


//-----------------------------------------------------------------------------
// Purpose: Actually draw the view model
// Input  : drawViewModel - 
//-----------------------------------------------------------------------------
void CViewRender::DrawViewModels( const CViewSetup &view, bool drawViewmodel )
{
	VPROF( "CViewRender::DrawViewModel" );
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

#ifdef PORTAL //in portal, we'd like a copy of the front buffer without the gun in it for use with the depth doubler
	g_pPortalRender->UpdateDepthDoublerTexture( view );
#endif

	bool bShouldDrawPlayerViewModel = ShouldDrawViewModel( drawViewmodel );
	bool bShouldDrawToolViewModels = ToolsEnabled();

	if ( !bShouldDrawPlayerViewModel && !bShouldDrawToolViewModels )
		return;

	CMatRenderContextPtr pRenderContext( materials );
	MDLCACHE_CRITICAL_SECTION();

	#if defined( _X360 )
	{
		PIXEVENT( pRenderContext, "PushGPR DrawViewModels" );
		pRenderContext->PushVertexShaderGPRAllocation( 32 );
	}
	#endif

	PIXEVENT( pRenderContext, "DrawViewModels()" );

	// Restore the matrices
	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PushMatrix();

	CViewSetup viewModelSetup = ViewModelViewSetup( view );

	render->Push3DView( pRenderContext, viewModelSetup, 0, NULL, GetFrustum() );
	// Everything the viewmodel pass binds streams to full resolution first and is never shrunk for the budget.
	IMatRenderContextDX12 *pStreamingPin = ScreenSpaceDX12_NativeContext( pRenderContext );
	if ( pStreamingPin )
		pStreamingPin->SetTextureStreamingPin( true );
	CShadowMapReceiverScope shadowScope;

#ifdef PORTAL //the depth range hack doesn't work well enough for the portal mod (and messing with the depth hack values makes some models draw incorrectly)
				//step up to a full depth clear if we're extremely close to a portal (in a portal environment)
	extern bool LocalPlayerIsCloseToPortal( void ); //defined in C_Portal_Player.cpp, abstracting to a single bool function to remove explicit dependence on c_portal_player.h/cpp, you can define the function as a "return true" in other build configurations at the cost of some perf
	bool bUseDepthHack = !LocalPlayerIsCloseToPortal();
	if( !bUseDepthHack )
		pRenderContext->ClearBuffers( false, true, false );
#else
	const bool bUseDepthHack = true;
#endif

	// FIXME: Add code to read the current depth range
	float depthmin = 0.0f;
	float depthmax = 1.0f;

	
	CViewModelRenderablesList list;
	ClientLeafSystem()->CollateViewModelRenderables( &list );
	CViewModelRenderablesList::RenderGroups_t &opaqueList = list.m_RenderGroups[ CViewModelRenderablesList::VM_GROUP_OPAQUE ];
	CViewModelRenderablesList::RenderGroups_t &translucentList = list.m_RenderGroups[ CViewModelRenderablesList::VM_GROUP_TRANSLUCENT ];

	if ( ToolsEnabled() && ( !bShouldDrawPlayerViewModel || !bShouldDrawToolViewModels ) )
	{
		int nOpaque = opaqueList.Count();
		for ( int i = nOpaque-1; i >= 0; --i )
		{
			IClientRenderable *pRenderable = opaqueList[ i ].m_pRenderable;
			bool bEntity = pRenderable->GetIClientUnknown()->GetBaseEntity() ? true : false;
			if ( ( bEntity && !bShouldDrawPlayerViewModel ) || ( !bEntity && !bShouldDrawToolViewModels ) )
			{
				opaqueList.FastRemove( i );
			}
		}

		int nTranslucent = translucentList.Count();
		for ( int i = nTranslucent-1; i >= 0; --i )
		{
			IClientRenderable *pRenderable = translucentList[ i ].m_pRenderable;
			bool bEntity = pRenderable->GetIClientUnknown()->GetBaseEntity() ? true : false;
			if ( ( bEntity && !bShouldDrawPlayerViewModel ) || ( !bEntity && !bShouldDrawToolViewModels ) )
			{
				translucentList.FastRemove( i );
			}
		}
	}

	// Collation may contain hidden or model-less viewmodels. Match the draw
	// predicate before preparing shadows for a receiver that will not exist.
	bool hasReceiver = false;
	bool hasOpaqueReceiver = false;
	// Camera-forward extent of the drawn viewmodels: no viewmodel pixel lies beyond it.
	float maxReceiverDepth = 0.0f;
	// Opaque studio viewmodels (weapon, arms) cast sun shadows onto the viewmodel only.
	CUtlVector< IClientRenderable * > selfCasters( 0, 8 );
	Vector receiverMins( FLT_MAX, FLT_MAX, FLT_MAX ), receiverMaxs( -FLT_MAX, -FLT_MAX, -FLT_MAX );
	Vector viewForward;
	AngleVectors( viewModelSetup.angles, &viewForward );
	auto addReceiver = [&]( IClientRenderable *pRenderable, bool opaque )
	{
		if ( !pRenderable->ShouldDraw() )
			return;
		hasReceiver = true;
		hasOpaqueReceiver |= opaque;
		const model_t *model = pRenderable->GetModel();
		if ( opaque && model && modelinfo->GetModelType( model ) == mod_studio )
			selfCasters.AddToTail( pRenderable );
		Vector mins, maxs;
		pRenderable->GetRenderBoundsWorldspace( mins, maxs );
		VectorMin( receiverMins, mins, receiverMins );
		VectorMax( receiverMaxs, maxs, receiverMaxs );
		for ( int c = 0; c < 8; ++c )
		{
			const Vector corner( ( c & 1 ) ? maxs.x : mins.x, ( c & 2 ) ? maxs.y : mins.y, ( c & 4 ) ? maxs.z : mins.z );
			maxReceiverDepth = MAX( maxReceiverDepth, DotProduct( corner - viewModelSetup.origin, viewForward ) );
		}
	};
	for ( int i = 0; i < opaqueList.Count(); ++i )
		addReceiver( opaqueList[i].m_pRenderable, true );
	for ( int i = 0; i < translucentList.Count(); ++i )
		addReceiver( translucentList[i].m_pRenderable, false );
	if ( hasReceiver )
	{
		PIXEVENT( pRenderContext, "Viewmodel shadow setup" );
		const ShadowMapViewModelCasters_t viewModel = { selfCasters.Base(), selfCasters.Count(), receiverMins, receiverMaxs };
		shadowScope.Begin( viewModelSetup, SHADOWMAP_VIEW_VIEWMODEL, maxReceiverDepth, &viewModel );
	}

	// HACK HACK:  Munge the depth range to prevent view model from poking into walls, etc.
	// Force clipped down range. Nested shadow views reset the context depth range to 0..1, so apply the
	// override after their depth work has finished.
	if( bUseDepthHack )
		pRenderContext->DepthRange( 0.0f, kViewModelDepthRangeMax );

	if ( shadowScope.CanDraw() )
	{
		// Update refract for opaque models, or else for translucent models (only once for better perf)
		if ( !UpdateRefractIfNeededByList( opaqueList ) )
		{
			UpdateRefractIfNeededByList( translucentList );
		}

		static const float one[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
		const bool bMainBackBuffer = CurrentViewID() == VIEW_MAIN && pRenderContext->GetRenderTarget() == nullptr;
		// Contacts need the viewmodel projection and compressed depth, not the world bracket's depth.
		// Refraction captures the scene first; the optional replay uses the exact colour-pass list.
		IMatRenderContextDX12 *pNativeScene = nullptr;
		bool bViewModelContacts = false, bViewModelBounce = false;
		if ( bShouldDrawPlayerViewModel && hasOpaqueReceiver && bUseDepthHack && !bShouldDrawToolViewModels &&
			bMainBackBuffer && !view.m_bOrtho && !building_cubemaps.GetBool() && !g_pIntroData )
		{
			bViewModelContacts = ScreenSpaceDX12_ViewModelContacts();
			bViewModelBounce = ScreenSpaceDX12_ViewModelBounce();
			if ( bViewModelContacts || bViewModelBounce )
				pNativeScene = ScreenSpaceDX12_NativeContext( pRenderContext );
			if ( pNativeScene && bViewModelContacts )
			{
				PIXEVENT( pRenderContext, "Viewmodel contact depth" );
				if ( ScreenSpaceDX12_BeginContacts( pRenderContext, true, m_bViewModelDepthInScene, false ) )
				{
					DrawRenderablesInList( opaqueList );
					// The replay's alpha/modulation must not leak into its first colour draw.
					render->SetColorModulation( one );
					render->SetBlend( 1.0f );
				}
				ScreenSpaceDX12_EndContacts( pRenderContext );
			}
		}

		IMatRenderContextDX12 *forward = bUseDepthHack && bMainBackBuffer ? ScreenSpaceDX12_NativeContext( pRenderContext ) : nullptr;
		if ( forward )
			SSRDX12_BeginForward( pRenderContext, *forward, true );
		const bool rayReconstruction = UpscalerDX12_RayReconstructionView();
		IMatRenderContextDX12 *pGuideContext = SceneDX12_Context( pRenderContext );
		const bool captureViewModel = pGuideContext && pRenderContext->GetRenderTarget() == nullptr &&
			( rayReconstruction || bViewModelBounce ) && SceneDX12_GetGBufferTargets().albedo &&
			SceneDX12_BeginGBuffer( pRenderContext, pGuideContext, false, false, !rayReconstruction, true );
		{
			PIXEVENT( pRenderContext,
				captureViewModel ? "Viewmodel opaque color and guides" : "Viewmodel opaque color" );
			DrawRenderablesInList( opaqueList );
		}
		if ( captureViewModel )
		{
			SceneDX12_EndGBuffer( pRenderContext, pGuideContext );
			if ( pNativeScene && bViewModelBounce )
				ScreenSpaceDX12_DrawBounce( pRenderContext, true );
		}
		{
			PIXEVENT( pRenderContext, "Viewmodel transparency" );
			DrawRenderablesInList( translucentList, STUDIO_TRANSPARENCY );
		}
		if ( MotionVectorsDX12_Enabled() && !building_cubemaps.GetBool() )
		{
			PIXEVENT( pRenderContext, "Viewmodel velocity" );
			DrawViewModelMotionVectors( view, list, bUseDepthHack );
		}
		if ( forward )
			SSRDX12_EndForward( *forward );
		if ( pNativeScene && bViewModelContacts )
			ScreenSpaceDX12_ClearContacts( pRenderContext );
	}

	// Reset the depth range to the original values
	if( bUseDepthHack )
		pRenderContext->DepthRange( depthmin, depthmax );

	shadowScope.Finish();
	if ( pStreamingPin )
		pStreamingPin->SetTextureStreamingPin( false );
	render->PopView( pRenderContext, GetFrustum() );

	// Restore the matrices
	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PopMatrix();
	m_bViewModelDepthInScene = false;

	#if defined( _X360 )
		pRenderContext->PopVertexShaderGPRAllocation();
	#endif
}


//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CViewRender::ShouldDrawBrushModels( void )
{
	if ( m_pDrawBrushModels && !m_pDrawBrushModels->GetInt() )
		return false;

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Performs screen space effects, if any
//-----------------------------------------------------------------------------
void CViewRender::PerformScreenSpaceEffects( int x, int y, int w, int h )
{
	VPROF("CViewRender::PerformScreenSpaceEffects()");
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	// FIXME: Screen-space effects are busted in the editor
	if ( engine->IsHammerRunning() )
		return;

	g_pScreenSpaceEffects->RenderEffects( x, y, w, h );
}


//-----------------------------------------------------------------------------
// Purpose: Sets the screen space effect material (can't be done during rendering)
//-----------------------------------------------------------------------------
void CViewRender::SetScreenOverlayMaterial( IMaterial *pMaterial )
{
	m_ScreenOverlayMaterial.Init( pMaterial );
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
IMaterial *CViewRender::GetScreenOverlayMaterial( )
{
	return m_ScreenOverlayMaterial;
}


//-----------------------------------------------------------------------------
// Purpose: Performs screen space effects, if any
//-----------------------------------------------------------------------------
void CViewRender::PerformScreenOverlay( int x, int y, int w, int h )
{
	VPROF("CViewRender::PerformScreenOverlay()");

	if (m_ScreenOverlayMaterial)
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

		if ( m_ScreenOverlayMaterial->NeedsFullFrameBufferTexture() )
		{
			DrawScreenEffectMaterial( m_ScreenOverlayMaterial, x, y, w, h );
		}
		else if ( m_ScreenOverlayMaterial->NeedsPowerOfTwoFrameBufferTexture() )
		{
			// First copy the FB off to the offscreen texture
			UpdateRefractTexture( x, y, w, h, true );

			// Now draw the entire screen using the material...
			CMatRenderContextPtr pRenderContext( materials );
			ITexture *pTexture = GetPowerOfTwoFrameBufferTexture( );
			int sw = pTexture->GetActualWidth();
			int sh = pTexture->GetActualHeight();
			pRenderContext->DrawScreenSpaceRectangle( m_ScreenOverlayMaterial, x, y, w, h,
												 0, 0, sw-1, sh-1, sw, sh );
		}
		else
		{
			byte color[4] = { 255, 255, 255, 255 };
			render->ViewDrawFade( color, m_ScreenOverlayMaterial );
		}
	}
}

void CViewRender::DrawUnderwaterOverlay( void )
{
	IMaterial *pOverlayMat = m_UnderWaterOverlayMaterial;

	if ( pOverlayMat )
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

		CMatRenderContextPtr pRenderContext( materials );

		int x, y, w, h;

		pRenderContext->GetViewport( x, y, w, h );
		if ( pOverlayMat->NeedsFullFrameBufferTexture() )
		{
			DrawScreenEffectMaterial( pOverlayMat, x, y, w, h );
		}
		else if ( pOverlayMat->NeedsPowerOfTwoFrameBufferTexture() )
		{
			// First copy the FB off to the offscreen texture
			UpdateRefractTexture( x, y, w, h, true );

			// Now draw the entire screen using the material...
			CMatRenderContextPtr pRenderContext( materials );
			ITexture *pTexture = GetPowerOfTwoFrameBufferTexture( );
			int sw = pTexture->GetActualWidth();
			int sh = pTexture->GetActualHeight();
			pRenderContext->DrawScreenSpaceRectangle( pOverlayMat, x, y, w, h,
													  0, 0, sw-1, sh-1, sw, sh );
		}
		else
		{
			pRenderContext->DrawScreenSpaceRectangle( pOverlayMat, x, y, w, h,
													  0, 0, 1, 1, 1, 1 );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Returns the min/max fade distances
//-----------------------------------------------------------------------------
static ConVar r_fade360style( "r_fade360style", "1" );
void CViewRender::GetScreenFadeDistances( float *pMin, float *pMax )
{
	if ( pMin )
	{
		*pMin = m_FadeData.m_flPixelMin;
	}

	if ( pMax )
	{
		*pMax = m_FadeData.m_flPixelMax;
	}

	// A complete, brutal hack, necessitated by our next-week ship date. 
	// On the 360, we use fade distances to deal with splitscreen. 
	// The tuning is such that the numbers used are correct for 720p.
	// We are not doing this optimization to save on fillrate; instead we are doing it
	// to save on CPU. Therefore, specifying the fades in terms of pixels is not correct.
	// If we're not running @ 720p, then we will recompute a new number based on screen res ratio.
	if ( IsX360() || r_fade360style.GetInt() )
	{
		int screenWidth, screenHeight;
		g_pMaterialSystem->GetBackBufferDimensions( screenWidth, screenHeight );
		if ( screenHeight != 720 )
		{
			float flRatio = (float)screenHeight / 720.0f;
			if ( pMin )
			{
				*pMin *= flRatio;
			}
			if ( pMax )
			{
				*pMax *= flRatio;
			}
		}
	}

}

void CViewRender::OnScreenFadeMinSize( const CCommand &args )
{
	if ( args.ArgC() < 2 )
		return;

	m_FadeData.m_flPixelMin = atof( args[1] ) * 1000.0f;
}

void CViewRender::OnScreenFadeMaxSize( const CCommand &args )
{
	if ( args.ArgC() < 2 )
		return;

	m_FadeData.m_flPixelMax = atof( args[1] ) * 1000.0f;
}


//-----------------------------------------------------------------------------
// Purpose: Initialize the fade data.
//-----------------------------------------------------------------------------
void CViewRender::InitFadeData( void )
{
	// What system are we running.
	// GetActualCPULevel() returns the cpu_level convar value, even on the 360.
	// L4D knocks down this convar in splitscreen mode to control the fade distances.
	int nSystemLevel = GetActualCPULevel();
	m_FadeData = g_aFadeData[nSystemLevel+1];
}

C_BaseEntity *CViewRender::GetCurrentlyDrawingEntity()
{
	return m_pCurrentlyDrawingEntity;
}

void CViewRender::SetCurrentlyDrawingEntity( C_BaseEntity *pEnt )
{
	m_pCurrentlyDrawingEntity = pEnt;
}

bool CViewRender::UpdateShadowDepthTexture( ITexture *pRenderTarget, ITexture *pDepthTexture, const CViewSetup &shadowViewIn )
{
	VPROF_INCREMENT_COUNTER( "shadow depth textures rendered", 1 );

	CMatRenderContextPtr pRenderContext( materials );

	PIXEVENT( pRenderContext, "Projected light shadow depth" );

	CRefPtr<CShadowDepthView> pShadowDepthView = new CShadowDepthView( this );
	pShadowDepthView->Setup( shadowViewIn, pRenderTarget, pDepthTexture );
	AddViewToScene( pShadowDepthView );

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Renders world and all entities, etc.
//-----------------------------------------------------------------------------
void CViewRender::ViewDrawScene( bool bDrew3dSkybox, SkyboxVisibility_t nSkyboxVisible, const CViewSetup &view, int nClearFlags, view_id_t viewID, 
							     VisibleFogVolumeInfo_t &fogVolumeInfo, const WaterRenderInfo_t &waterRenderInfo, bool bDrawViewModel, int baseDrawFlags,  
							     ViewCustomVisibility_t *pCustomVisibility )
{
	VPROF( "CViewRender::ViewDrawScene" );
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	// this allows the refract texture to be updated once per *scene* on 360
	// (e.g. once for a monitor scene and once for the main scene)
	g_viewscene_refractUpdateFrame = gpGlobals->framecount - 1;

	g_pClientShadowMgr->PreRender();

	// Shadowed flashlights supported on ps_2_b and up...
	if ( ( viewID == VIEW_MAIN ) && ( !view.m_bDrawWorldNormal ) )
	{
		// On the 360, we call this even when we don't have shadow depth textures enabled, so that
		// the flashlight state gets set up properly
		g_pClientShadowMgr->ComputeShadowDepthTextures( view );
	}

	m_BaseDrawFlags = baseDrawFlags;

	SetupCurrentView( view.origin, view.angles, viewID, view.m_bDrawWorldNormal, view.m_bCullFrontFaces );

	// Invoke pre-render methods
	IGameSystem::PreRenderAllSystems();

	// Start view
	unsigned int visFlags;
	SetupVis( view, visFlags, pCustomVisibility );

	if ( !bDrew3dSkybox && 
		( nSkyboxVisible == SKYBOX_NOT_VISIBLE ) && ( visFlags & IVRenderView::VIEW_SETUP_VIS_EX_RETURN_FLAGS_USES_RADIAL_VIS ) )
	{
		// This covers the case where we don't see a 3dskybox, yet radial vis is clipping
		// the far plane.  Need to clear to fog color in this case.
		nClearFlags |= VIEW_CLEAR_COLOR;
		SetClearColorToFogColor( );
	}
	bool drawSkybox = r_skybox.GetBool();
	if ( bDrew3dSkybox || ( nSkyboxVisible == SKYBOX_NOT_VISIBLE ) )
	{
		drawSkybox = false;
	}

	ParticleMgr()->IncrementFrameCode();

	ScreenSpaceDX12_BeginVolumetrics( view );
	m_pViewModelPrepassView = ( bDrawViewModel && viewID == VIEW_MAIN ) ? &view : NULL;
	m_bViewModelDepthInScene = false;
	DrawWorldAndEntities( drawSkybox, view, nClearFlags, fogVolumeInfo, waterRenderInfo, pCustomVisibility, bDrew3dSkybox );
	m_pViewModelPrepassView = NULL;
	ScreenSpaceDX12_EndVolumetrics();

	// Disable fog for the rest of the stuff
	DisableFog();

	// UNDONE: Don't do this with masked brush models, they should probably be in a separate list
	// render->DrawMaskEntities()

	// Here are the overlays...

	if ( !view.m_bDrawWorldNormal )
	{
		CGlowOverlay::DrawOverlays( view.m_bCacheFullSceneState );
	}

	// issue the pixel visibility tests
	if ( IsMainView( CurrentViewID() ) && !view.m_bDrawWorldNormal )
	{
		PixelVisibility_EndCurrentView();
	}

	// Draw rain..
	DrawPrecipitation();


	// Draw volumetrics for shadowed flashlights
	if ( r_flashlightvolumetrics.GetBool() && r_flashlightvolumetricsdrawnatend.GetBool() && ( viewID != VIEW_SHADOW_DEPTH_TEXTURE ) && !view.m_bDrawWorldNormal )
	{
		g_pClientShadowMgr->DrawVolumetrics();
	}


	// Make sure sound doesn't stutter
	engine->Sound_ExtraUpdate();

	// Debugging info goes over the top
	CDebugViewRender::Draw3DDebuggingInfo( view );

	// Draw client side effects
	// NOTE: These are not sorted against the rest of the frame
	clienteffects->DrawEffects( gpGlobals->frametime );	

	// Mark the frame as locked down for client fx additions
	SetFXCreationAllowed( false );

	// Invoke post-render methods
	IGameSystem::PostRenderAllSystems();

	FinishCurrentView();

	// Free shadow depth textures for use in future view
	if ( ( viewID == VIEW_MAIN ) && ( !view.m_bDrawWorldNormal ) )
	{
		g_pClientShadowMgr->UnlockAllShadowDepthTextures();
	}

	// Set int rendering parameters back to defaults
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_ENABLE_FIXED_LIGHTING, 0 );

	if ( view.m_bCullFrontFaces )
	{
		pRenderContext->FlipCulling( false );
	}
}

void CheckAndTransitionColor( float flPercent, float *pColor, float *pLerpToColor )
{
	if ( pLerpToColor[0] != pColor[0] || pLerpToColor[1] != pColor[1] || pLerpToColor[2] != pColor[2] )
	{
		float flDestColor[3];

		flDestColor[0] = pLerpToColor[0];
		flDestColor[1] = pLerpToColor[1];
		flDestColor[2] = pLerpToColor[2];

		pColor[0] = FLerp( pColor[0], flDestColor[0], flPercent );
		pColor[1] = FLerp( pColor[1], flDestColor[1], flPercent );
		pColor[2] = FLerp( pColor[2], flDestColor[2], flPercent );
	}
	else
	{
		pColor[0] = pLerpToColor[0];
		pColor[1] = pLerpToColor[1];
		pColor[2] = pLerpToColor[2];
	}
}

static void GetFogColorTransition( fogparams_t *pFogParams, float *pColorPrimary, float *pColorSecondary )
{
	if ( !pFogParams )
		return;

	if ( pFogParams->lerptime >= gpGlobals->curtime )
	{
		float flPercent = 1.0f - (( pFogParams->lerptime - gpGlobals->curtime ) / pFogParams->duration );

		float flPrimaryColorLerp[3] = { pFogParams->colorPrimaryLerpTo.GetR(), pFogParams->colorPrimaryLerpTo.GetG(), pFogParams->colorPrimaryLerpTo.GetB() };
		float flSecondaryColorLerp[3] = { pFogParams->colorSecondaryLerpTo.GetR(), pFogParams->colorSecondaryLerpTo.GetG(), pFogParams->colorSecondaryLerpTo.GetB() };

		CheckAndTransitionColor( flPercent, pColorPrimary, flPrimaryColorLerp );
		CheckAndTransitionColor( flPercent, pColorSecondary, flSecondaryColorLerp );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Returns the fog color to use in rendering the current frame.
//-----------------------------------------------------------------------------
static void GetFogColor( fogparams_t *pFogParams, float *pColor, bool ignoreOverride, bool ignoreHDRColorScale )
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if ( !pbp || !pFogParams )
		return;

	bool bFogOverride = fog_override.GetBool() && !ignoreOverride;
	float HDRColorScale;
	if( bFogOverride && (fog_hdrcolorscale.GetFloat() != -1.0f) )
	{
		HDRColorScale = fog_hdrcolorscale.GetFloat();
	}
	else
	{
		HDRColorScale = pFogParams->HDRColorScale;
	}

	pColor[0] = pColor[1] = pColor[2] = -1.0f;
	const char *fogColorString = fog_color.GetString();
	if( bFogOverride && fogColorString )
	{
		sscanf( fogColorString, "%f %f %f", pColor, pColor+1, pColor+2 );
	}	

	if( (pColor[0] == -1.0f) && (pColor[1] == -1.0f) && (pColor[2] == -1.0f) ) //if not overriding fog, or if we get non-overridden fog color values
	{
		float flPrimaryColor[3] = { pFogParams->colorPrimary.GetR(), pFogParams->colorPrimary.GetG(), pFogParams->colorPrimary.GetB() };
		float flSecondaryColor[3] = { pFogParams->colorSecondary.GetR(), pFogParams->colorSecondary.GetG(), pFogParams->colorSecondary.GetB() };

		GetFogColorTransition( pFogParams, flPrimaryColor, flSecondaryColor );

		if( pFogParams->blend )
		{
			//
			// Blend between two fog colors based on viewing angle.
			// The secondary fog color is at 180 degrees to the primary fog color.
			//
			Vector forward;
			pbp->EyeVectors( &forward, NULL, NULL );
			
			Vector vNormalized = pFogParams->dirPrimary;
			VectorNormalize( vNormalized );
			pFogParams->dirPrimary = vNormalized;

			float flBlendFactor = 0.5 * forward.Dot( pFogParams->dirPrimary ) + 0.5;

			// FIXME: convert to linear colorspace
			pColor[0] = flPrimaryColor[0] * flBlendFactor + flSecondaryColor[0] * ( 1 - flBlendFactor );
			pColor[1] = flPrimaryColor[1] * flBlendFactor + flSecondaryColor[1] * ( 1 - flBlendFactor );
			pColor[2] = flPrimaryColor[2] * flBlendFactor + flSecondaryColor[2] * ( 1 - flBlendFactor );
		}
		else
		{
			pColor[0] = flPrimaryColor[0];
			pColor[1] = flPrimaryColor[1];
			pColor[2] = flPrimaryColor[2];
		}
	}

	if ( !ignoreHDRColorScale && g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE )
	{
		VectorScale( pColor, HDRColorScale, pColor );
	}

	VectorScale( pColor, 1.0f / 255.0f, pColor );
}


static float GetFogStart( fogparams_t *pFogParams, bool ignoreOverride )
{
	if( !pFogParams )
		return 0.0f;

	if( fog_override.GetInt() && !ignoreOverride )
	{
		if( fog_start.GetFloat() == -1.0f )
		{
			return pFogParams->start;
		}
		else
		{
			return fog_start.GetFloat();
		}
	}
	else
	{
		if ( pFogParams->lerptime > gpGlobals->curtime )
		{
			if ( pFogParams->start != pFogParams->startLerpTo )
			{
				if ( pFogParams->lerptime > gpGlobals->curtime )
				{
					float flPercent = 1.0f - (( pFogParams->lerptime - gpGlobals->curtime ) / pFogParams->duration );

					return FLerp( pFogParams->start, pFogParams->startLerpTo, flPercent );
				}
				else
				{
					if ( pFogParams->start != pFogParams->startLerpTo )
					{
						pFogParams->start = pFogParams->startLerpTo;
					}
				}
			}
		}

		return pFogParams->start;
	}
}

static float GetFogEnd( fogparams_t *pFogParams, bool ignoreOverride )
{
	if( !pFogParams )
		return 0.0f;

	if( fog_override.GetInt() && !ignoreOverride )
	{
		if( fog_end.GetFloat() == -1.0f )
		{
			return pFogParams->end;
		}
		else
		{
			return fog_end.GetFloat();
		}
	}
	else
	{
		if ( pFogParams->lerptime > gpGlobals->curtime )
		{
			if ( pFogParams->end != pFogParams->endLerpTo )
			{
				if ( pFogParams->lerptime > gpGlobals->curtime )
				{
					float flPercent = 1.0f - (( pFogParams->lerptime - gpGlobals->curtime ) / pFogParams->duration );

					return FLerp( pFogParams->end, pFogParams->endLerpTo, flPercent );
				}
				else
				{
					if ( pFogParams->end != pFogParams->endLerpTo )
					{
						pFogParams->end = pFogParams->endLerpTo;
					}
				}
			}
		}

		return pFogParams->end;
	}
}

static bool GetFogEnable( fogparams_t *pFogParams, bool ignoreOverride )
{
	if ( cl_leveloverview.GetFloat() > 0 )
		return false;

	// Ask the clientmode
	if ( GetClientMode()->ShouldDrawFog() == false )
		return false;

	if( fog_override.GetInt() && !ignoreOverride )
	{
		if( fog_enable.GetInt() )
		{
			return true;
		}
		else
		{
			return false;
		}
	}
	else
	{
		if( pFogParams )
			return pFogParams->enable != false;

		return false;
	}
}


static float GetFogMaxDensity( fogparams_t *pFogParams, bool ignoreOverride )
{
	if( !pFogParams )
		return 1.0f;

	if ( cl_leveloverview.GetFloat() > 0 )
		return 1.0f;

	// Ask the clientmode
	if ( !GetClientMode()->ShouldDrawFog() )
		return 1.0f;

	if ( fog_override.GetInt() && !ignoreOverride )
	{
		if ( fog_maxdensity.GetFloat() == -1.0f )
			return pFogParams->maxdensity;
		else
			return fog_maxdensity.GetFloat();
	}
	else
	{
		if ( pFogParams->lerptime > gpGlobals->curtime )
		{
			if ( pFogParams->maxdensity != pFogParams->maxdensityLerpTo )
			{
				if ( pFogParams->lerptime > gpGlobals->curtime )
				{
					float flPercent = 1.0f - (( pFogParams->lerptime - gpGlobals->curtime ) / pFogParams->duration );

					return FLerp( pFogParams->maxdensity, pFogParams->maxdensityLerpTo, flPercent );
				}
				else
				{
					if ( pFogParams->maxdensity != pFogParams->maxdensityLerpTo )
					{
						pFogParams->maxdensity = pFogParams->maxdensityLerpTo;
					}
				}
			}
		}

		return pFogParams->maxdensity;
	}
}

static float Get2DSkyboxFogFactor( fogparams_t *pFogParams, bool ignoreOverride )
{
	if( !pFogParams )
		return 0.0f;

	if ( cl_leveloverview.GetFloat() > 0 )
		return 0.0f;

	// Ask the clientmode
	if ( !GetClientMode()->ShouldDrawFog() )
		return 0.0f;

	if ( fog_override.GetInt() && !ignoreOverride )
	{
		if ( fog_2dskyboxfogfactor.GetFloat() == -1.0f )
			return pFogParams->skyboxFogFactor;
		else
			return fog_2dskyboxfogfactor.GetFloat();
	}
	else
	{

		if ( pFogParams->lerptime > gpGlobals->curtime )
		{
			if ( pFogParams->skyboxFogFactor != pFogParams->skyboxFogFactorLerpTo )
			{
				if ( pFogParams->lerptime > gpGlobals->curtime )
				{
					float flPercent = 1.0f - (( pFogParams->lerptime - gpGlobals->curtime ) / pFogParams->duration );
					return FLerp( pFogParams->skyboxFogFactor, pFogParams->skyboxFogFactorLerpTo, flPercent );
				}
				else
				{
					if ( pFogParams->skyboxFogFactor != pFogParams->skyboxFogFactorLerpTo )
					{
						pFogParams->skyboxFogFactor = pFogParams->skyboxFogFactorLerpTo;
					}
				}
			}
		}

		return pFogParams->skyboxFogFactor;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Returns the skybox fog color to use in rendering the current frame.
//-----------------------------------------------------------------------------
static void GetSkyboxFogColor( float *pColor, bool ignoreOverride, bool ignoreHDRColorScale )
{			   
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if( !pbp )
	{
		return;
	}
	CPlayerLocalData	*local		= &pbp->m_Local;

	bool bFogOverride = fog_override.GetBool() && !ignoreOverride;
	float HDRColorScale;
	if( bFogOverride && (fog_hdrcolorscaleskybox.GetFloat() != -1.0f) )
	{
		HDRColorScale = fog_hdrcolorscaleskybox.GetFloat();
	}
	else
	{
		HDRColorScale = local->m_skybox3d.fog.HDRColorScale;
	}

	pColor[0] = pColor[1] = pColor[2] = -1.0f;
	const char *fogColorString = fog_colorskybox.GetString();
	if( bFogOverride && fogColorString )
	{
		sscanf( fogColorString, "%f %f %f", pColor, pColor+1, pColor+2 );
	}	

	
	if( (pColor[0] == -1.0f) && (pColor[1] == -1.0f) && (pColor[2] == -1.0f) ) //if not overriding fog, or if we get non-overridden fog color values
	{
		if( local->m_skybox3d.fog.blend )
		{
			//
			// Blend between two fog colors based on viewing angle.
			// The secondary fog color is at 180 degrees to the primary fog color.
			//
			Vector forward;
			pbp->EyeVectors( &forward, NULL, NULL );

			Vector vNormalized = local->m_skybox3d.fog.dirPrimary;
			VectorNormalize( vNormalized );
			local->m_skybox3d.fog.dirPrimary = vNormalized;

			float flBlendFactor = 0.5 * forward.Dot( local->m_skybox3d.fog.dirPrimary ) + 0.5;
						 
			// FIXME: convert to linear colorspace
			pColor[0] = local->m_skybox3d.fog.colorPrimary.GetR() * flBlendFactor + local->m_skybox3d.fog.colorSecondary.GetR() * ( 1 - flBlendFactor );
			pColor[1] = local->m_skybox3d.fog.colorPrimary.GetG() * flBlendFactor + local->m_skybox3d.fog.colorSecondary.GetG() * ( 1 - flBlendFactor );
			pColor[2] = local->m_skybox3d.fog.colorPrimary.GetB() * flBlendFactor + local->m_skybox3d.fog.colorSecondary.GetB() * ( 1 - flBlendFactor );
		}
		else
		{
			pColor[0] = local->m_skybox3d.fog.colorPrimary.GetR();
			pColor[1] = local->m_skybox3d.fog.colorPrimary.GetG();
			pColor[2] = local->m_skybox3d.fog.colorPrimary.GetB();
		}
	}

	if ( !ignoreHDRColorScale && g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE )
	{
		VectorScale( pColor, HDRColorScale, pColor );
	}

	VectorScale( pColor, 1.0f / 255.0f, pColor );







	/*C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if ( !pbp || !pFogParams )
		return;

	bool bFogOverride = fog_override.GetBool() && !ignoreOverride;
	float HDRColorScale;
	if( bFogOverride && (fog_hdrcolorscale.GetFloat() != -1.0f) )
	{
		HDRColorScale = fog_hdrcolorscale.GetFloat();
	}
	else
	{
		HDRColorScale = pFogParams->HDRColorScale;
	}

	pColor[0] = pColor[1] = pColor[2] = -1.0f;
	const char *fogColorString = fog_color.GetString();
	if( bFogOverride && fogColorString )
	{
		sscanf( fogColorString, "%f %f %f", pColor, pColor+1, pColor+2 );
	}	

	if( (pColor[0] == -1.0f) && (pColor[1] == -1.0f) && (pColor[2] == -1.0f) ) //if not overriding fog, or if we get non-overridden fog color values
	{
		float flPrimaryColor[3] = { pFogParams->colorPrimary.GetR(), pFogParams->colorPrimary.GetG(), pFogParams->colorPrimary.GetB() };
		float flSecondaryColor[3] = { pFogParams->colorSecondary.GetR(), pFogParams->colorSecondary.GetG(), pFogParams->colorSecondary.GetB() };

		GetFogColorTransition( pFogParams, flPrimaryColor, flSecondaryColor );

		if( pFogParams->blend )
		{
			//
			// Blend between two fog colors based on viewing angle.
			// The secondary fog color is at 180 degrees to the primary fog color.
			//
			Vector forward;
			pbp->EyeVectors( &forward, NULL, NULL );

			Vector vNormalized = pFogParams->dirPrimary;
			VectorNormalize( vNormalized );
			pFogParams->dirPrimary = vNormalized;

			float flBlendFactor = 0.5 * forward.Dot( pFogParams->dirPrimary ) + 0.5;

			// FIXME: convert to linear colorspace
			pColor[0] = flPrimaryColor[0] * flBlendFactor + flSecondaryColor[0] * ( 1 - flBlendFactor );
			pColor[1] = flPrimaryColor[1] * flBlendFactor + flSecondaryColor[1] * ( 1 - flBlendFactor );
			pColor[2] = flPrimaryColor[2] * flBlendFactor + flSecondaryColor[2] * ( 1 - flBlendFactor );
		}
		else
		{
			pColor[0] = flPrimaryColor[0];
			pColor[1] = flPrimaryColor[1];
			pColor[2] = flPrimaryColor[2];
		}
	}

	if ( !ignoreHDRColorScale && g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE )
	{
		VectorScale( pColor, HDRColorScale, pColor );
	}

	VectorScale( pColor, 1.0f / 255.0f, pColor );*/
}


static float GetSkyboxFogStart( bool ignoreOverride )
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if( !pbp )
	{
		return 0.0f;
	}
	CPlayerLocalData	*local		= &pbp->m_Local;

	if( fog_override.GetInt() && !ignoreOverride )
	{
		if( fog_startskybox.GetFloat() == -1.0f )
		{
			return local->m_skybox3d.fog.start;
		}
		else
		{
			return fog_startskybox.GetFloat();
		}
	}
	else
	{
		return local->m_skybox3d.fog.start;
	}
}

static float GetSkyboxFogEnd( bool ignoreOverride )
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if( !pbp )
	{
		return 0.0f;
	}
	CPlayerLocalData	*local		= &pbp->m_Local;

	if( fog_override.GetInt() && !ignoreOverride )
	{
		if( fog_endskybox.GetFloat() == -1.0f )
		{
			return local->m_skybox3d.fog.end;
		}
		else
		{
			return fog_endskybox.GetFloat();
		}
	}
	else
	{
		return local->m_skybox3d.fog.end;
	}
}


static float GetSkyboxFogMaxDensity( bool ignoreOverride )
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if ( !pbp )
		return 1.0f;

	CPlayerLocalData *local = &pbp->m_Local;

	if ( cl_leveloverview.GetFloat() > 0 )
		return 1.0f;

	// Ask the clientmode
	if ( !GetClientMode()->ShouldDrawFog() )
		return 1.0f;

	if ( fog_override.GetInt() && !ignoreOverride )
	{
		if ( fog_maxdensityskybox.GetFloat() == -1.0f )
			return local->m_skybox3d.fog.maxdensity;
		else
			return fog_maxdensityskybox.GetFloat();
	}
	else
		return local->m_skybox3d.fog.maxdensity;
}

void CViewRender::DisableFog( void )
{
	VPROF("CViewRander::DisableFog()");

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->FogMode( MATERIAL_FOG_NONE );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CViewRender::SetupVis( const CViewSetup& view, unsigned int &visFlags, ViewCustomVisibility_t *pCustomVisibility )
{
	VPROF( "CViewRender::SetupVis" );
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	if ( pCustomVisibility && pCustomVisibility->m_nNumVisOrigins )
	{
		// Pass array or vis origins to merge
		render->ViewSetupVisEx( ShouldForceNoVis(), pCustomVisibility->m_nNumVisOrigins, pCustomVisibility->m_rgVisOrigins, visFlags );
	}
	else
	{
		// Use render origin as vis origin by default
		render->ViewSetupVisEx( ShouldForceNoVis(), 1, &view.origin, visFlags );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Renders voice feedback and other sprites attached to players
// Input  : none
//-----------------------------------------------------------------------------
void CViewRender::RenderPlayerSprites()
{
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	GetClientVoiceMgr()->DrawHeadLabels();
}

void CViewRender::DrawLetterBoxRectangles( int nSlot, const CUtlVector< vrect_t >& vecLetterBoxRectangles )
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->Bind( m_WhiteMaterial );
	IMesh* pMesh = pRenderContext->GetDynamicMesh( true );

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, vecLetterBoxRectangles.Count() );

	Color clr( 0, 0, 0, 255 );

	float zpos = -99999;

	for ( int i=0; i<vecLetterBoxRectangles.Count(); ++i )
	{
		const vrect_t &r = vecLetterBoxRectangles[ i ];

		meshBuilder.Position3f( r.x, r.y, zpos );
		meshBuilder.Color4ub( clr.r(), clr.g(), clr.b(), clr.a() );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertex();

		meshBuilder.Position3f( r.x + r.width, r.y, zpos );
		meshBuilder.Color4ub( clr.r(), clr.g(), clr.b(), clr.a() );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertex();

		meshBuilder.Position3f( r.x + r.width, r.y + r.height, zpos  );
		meshBuilder.Color4ub( clr.r(), clr.g(), clr.b(), clr.a() );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertex();

		meshBuilder.Position3f( r.x, r.y + r.height, zpos );
		meshBuilder.Color4ub( clr.r(), clr.g(), clr.b(), clr.a() );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertex();

	}
	meshBuilder.End();
	pMesh->Draw();

	
}

/*

1, 2, 3 and 4 are the possible letter box rectangles, if any are needed

(x,y)------------------------------------
|		|			2		|			|
|		|(view.x,view.y)----|			|
|		|					|			|
|	1	|					|		4	|
|		|					|			|
|		|___________________|(vright,vbottom)
|		|			3		|			|
|---------------------------------------| (right, bottom)
|										|
|										|
|										|
|										|
-----------------------------------------
*/
void CViewRender::GetLetterBoxRectangles( int nSlot, const CViewSetup &view, CUtlVector< vrect_t >& vecLetterBoxRectangles )
{
	// This uses the full screen size, not the hud or 3d inset size
	int x, y, w, h;
	VGui_GetPanelBounds( nSlot, x, y, w, h );

	int right = x + w;
	int bottom = y + h;

	vrect_t r;

	int vbottom = view.y + view.height;
	int vright = view.x + view.width;

	// HACK:  Adding in one extra pixel of slop at the border with the inset here...

	// Need rect # 1?
	if ( view.x != x )
	{
		r.x = x;
		r.y = y;
		r.width = view.x + 1;
		r.height = h;

		vecLetterBoxRectangles.AddToTail( r );
	}

	// Need rect # 2?
	if ( view.y != y )
	{
		r.x = view.x;
		r.y = y;
		r.width = view.width;
		r.height = view.y + 1;

		vecLetterBoxRectangles.AddToTail( r );
	}

	// Need rect # 3?
	if ( bottom != vbottom )
	{
		r.x = view.x;
		r.y = vbottom - 1;
		r.width = view.width;
		r.height = bottom - vbottom + 1;

		vecLetterBoxRectangles.AddToTail( r );
	}

	// Need rect # 4?
	if ( right != vright )
	{
		r.x = vright - 1;
		r.y = y;
		r.width = right - vright + 1;
		r.height = h;

		vecLetterBoxRectangles.AddToTail( r );
	}
}

//-----------------------------------------------------------------------------
// Sets up, cleans up the main 3D view
//-----------------------------------------------------------------------------
void CViewRender::SetupMain3DView( int nSlot, const CViewSetup &view, const CViewSetup &hudViewSetup, int &nClearFlags, ITexture *pRenderTarget )
{
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	// FIXME: I really want these fields removed from CViewSetup 
	// and passed in as independent flags
	// Clear the color here if requested.

	int nDepthStencilFlags = nClearFlags & ( VIEW_CLEAR_DEPTH | VIEW_CLEAR_STENCIL );
	nClearFlags &= ~( nDepthStencilFlags ); // Clear these flags
	if ( nClearFlags & VIEW_CLEAR_COLOR )
	{
		nClearFlags |= nDepthStencilFlags; // Add them back in if we're clearing color
	}

	CMatRenderContextPtr pRenderContext( materials );
	// See if this view needs borders
	CUtlVector< vrect_t > letterbox;
	GetLetterBoxRectangles( nSlot, view, letterbox );
	if ( letterbox.Count() )
	{
		CViewSetup letterBoxViewSetup;
		letterBoxViewSetup.x = 0;
		letterBoxViewSetup.y = 0;
		VGui_GetTrueScreenSize( letterBoxViewSetup.width, letterBoxViewSetup.height );
		render->Push2DView( pRenderContext, letterBoxViewSetup, 0, pRenderTarget, GetFrustum() );
		
		DrawLetterBoxRectangles( nSlot, letterbox );

		render->PopView( pRenderContext, GetFrustum() );
	}

	// If we are using HDR, we render to the HDR backbuffer
	// instead of whatever was previously the render target
	if( g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_FLOAT )
	{
		// Indicates that the render target is already HDR
		if ( view.m_bHDRTarget )
		{
			render->Push3DView( pRenderContext, view, nClearFlags, pRenderTarget, GetFrustum() );
		}
		else
		{
			pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_BACK_BUFFER_INDEX, BACK_BUFFER_INDEX_HDR );
			render->Push3DView( pRenderContext, view, nClearFlags, NULL, GetFrustum() );
		}
	}
	else
	{
		render->Push3DView( pRenderContext, view, nClearFlags, NULL, GetFrustum() );
	}
	pRenderContext.SafeRelease(); // don't want to hold for long periods in case in a locking active share thread mode

	// If we didn't clear the depth here, we'll need to clear it later
	nClearFlags ^= nDepthStencilFlags; // Toggle these bits
	if ( nClearFlags & VIEW_CLEAR_COLOR )
	{
		// If we cleared the color here, we don't need to clear it later
		nClearFlags &= ~( VIEW_CLEAR_COLOR | VIEW_CLEAR_FULL_TARGET );
	}
}

void CViewRender::CleanupMain3DView( const CViewSetup &view )
{
	// Make sure we reset from the HDR rendertarget back to the main backbuffer
	CMatRenderContextPtr pRenderContext( materials );
	if( g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_FLOAT )
	{
		pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_BACK_BUFFER_INDEX, BACK_BUFFER_INDEX_DEFAULT );
	}

	render->PopView( pRenderContext, GetFrustum() );
	pRenderContext.SafeRelease(); // don't want to hold for long periods in case in a locking active share thread mode
}


//-----------------------------------------------------------------------------
// Queues up an overlay rendering
//-----------------------------------------------------------------------------
void CViewRender::QueueOverlayRenderView( const CViewSetup &view, int nClearFlags, int whatToDraw )
{
	// Can't have 2 in a single scene
	Assert( !m_bDrawOverlay );

    m_bDrawOverlay = true;
	m_OverlayViewSetup = view;
	m_OverlayClearFlags = nClearFlags;
	m_OverlayDrawFlags = whatToDraw;
}

//-----------------------------------------------------------------------------
// Purpose: Force the view to freeze on the next frame for the specified time
//-----------------------------------------------------------------------------
void CViewRender::FreezeFrame( float flFreezeTime )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int slot = GET_ACTIVE_SPLITSCREEN_SLOT();

	if ( flFreezeTime == 0 )
	{
		m_FreezeParams[ slot ].m_flFreezeFrameUntil = 0;
		m_FreezeParams[ slot ].m_bTakeFreezeFrame = false;
	}
	else
	{
		if ( m_FreezeParams[ slot ].m_flFreezeFrameUntil > gpGlobals->curtime )
		{
			m_FreezeParams[ slot ].m_flFreezeFrameUntil += flFreezeTime;
		}
		else
		{
			m_FreezeParams[ slot ].m_flFreezeFrameUntil = gpGlobals->curtime + flFreezeTime;
			m_FreezeParams[ slot ].m_bTakeFreezeFrame = true;	
		}
	}
}

const char *COM_GetModDirectory();

void PositionHudPanels( CUtlVector< vgui::VPANEL > &list, const CViewSetup &view )
{
	for ( int i = 0; i < list.Count(); ++i )
	{
		vgui::VPANEL root = list[ i ];
		if ( root != 0 )
		{
			vgui::ipanel()->SetPos( root, view.x, view.y );
			vgui::ipanel()->SetSize( root, view.width, view.height );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: This renders the entire 3D view and the in-game hud/viewmodel
// Input  : &view - 
//			whatToDraw - 
//-----------------------------------------------------------------------------
// This renders the entire 3D view.
void CViewRender::RenderView( const CViewSetup &view, const CViewSetup &hudViewSetup, int nClearFlags, int whatToDraw )
{
	// Special/intro/frozen views must never inherit a previous main view's depth-prepass result.
	m_bViewModelDepthInScene = false;
	m_UnderWaterOverlayMaterial.Shutdown();					// underwater view will set


	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int slot = GET_ACTIVE_SPLITSCREEN_SLOT();

	m_CurrentView = view;
	// Set when the upscaler reconstructed a scaled main view at its unscaled size (no viewport stretch afterwards).
	bool bTemporalUpscaled = false;
	if( g_pPhysics2 )
	{
		Vector vecViewForward, vecViewRight, vecViewUp; 
		AngleVectors( view.angles, &vecViewForward, &vecViewRight, &vecViewUp );
		g_pPhysics2->HintCamera( view.origin, vecViewForward, vecViewUp );
	}

	C_BaseAnimating::AutoAllowBoneAccess boneaccess( true, true );
	VPROF( "CViewRender::RenderView" );
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	// Don't want Left4Dead running less than DX 9
	if ( g_pMaterialSystemHardwareConfig->GetDXSupportLevel() < 90 )
	{
		// We know they were running at least 9.0 when the game started...we check the 
		// value in ClientDLL_Init()...so they must be messing with their DirectX settings.
		if ( Q_stricmp( COM_GetModDirectory(), "left4dead2" ) == 0 )
		{
			static bool bFirstTime = true;
			if ( bFirstTime )
			{
				bFirstTime = false;
				Msg( "This game has a minimum requirement of Shader Model 2.0 to run properly.\n" );
			}
			return;
		}
	}

	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "weaponList" );

		// HACK: server-side weapons use the viewmodel model, and client-side weapons swap that out for
		// the world model in DrawModel.  This is too late for some bone setup work that happens before
		// DrawModel, so here we just iterate all weapons we know of and fix them up ahead of time.
		MDLCACHE_CRITICAL_SECTION();
		CUtlLinkedList< CBaseCombatWeapon * > &weaponList = C_BaseCombatWeapon::GetWeaponList();
		FOR_EACH_LL( weaponList, it )
		{
			C_BaseCombatWeapon *weapon = weaponList[it];
			if ( !weapon->IsDormant() )
			{
				weapon->EnsureCorrectRenderingModel();
			}
		}
	}

	CMatRenderContextPtr pRenderContext( materials );
	ITexture *saveRenderTarget = pRenderContext->GetRenderTarget();
	pRenderContext.SafeRelease(); // don't want to hold for long periods in case in a locking active share thread mode

	if ( !m_FreezeParams[ slot ].m_bTakeFreezeFrame && m_FreezeParams[ slot ].m_flFreezeFrameUntil > gpGlobals->curtime )
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "FreezeFrameView" );

		CRefPtr<CFreezeFrameView> pFreezeFrameView = new CFreezeFrameView( this );
		pFreezeFrameView->Setup( view );
		AddViewToScene( pFreezeFrameView );

		g_bRenderingView = true;
		AllowCurrentViewAccess( true );
	}
	else
	{
		g_flFreezeFlash[ slot ] = 0.0f;
		const CViewSetup *pPlayerView = GetPlayerViewSetup();
		g_pClientShadowMgr->PublishProjectedLights( pPlayerView ? *pPlayerView : view );
		DetailObjectSystem()->UpdateGpuFrame();
		ShadowMapsDX12_PrepareMainView( pPlayerView ? *pPlayerView : view );

	#ifdef USE_MONITORS
		if ( cl_drawmonitors.GetBool() && 
			( ( whatToDraw & RENDERVIEW_SUPPRESSMONITORRENDERING ) == 0 ) )
		{
			DrawMonitors( view );	
		}
	#endif

	#ifdef PORTAL2
		if( g_AperturePhotoQueue.Count() != 0 )
		{
			for( int i = g_AperturePhotoQueue.Count(); --i >= 0; )
			{
				if( g_AperturePhotoQueue[i].hEnt != NULL )
				{
					ViewDrawPhoto( g_AperturePhotoQueue[i].pTexture, g_AperturePhotoQueue[i].hEnt );
					g_AperturePhotoQueue.FastRemove( i );
				}
				else
				{
					++g_AperturePhotoQueue[i].iFailedTries;
					if( g_AperturePhotoQueue[i].iFailedTries > 10 )
					{
						g_AperturePhotoQueue.FastRemove( i );
					}
				}
			}
		}
	#endif

		g_bRenderingView = true;

		// Must be first 
		render->SceneBegin();

		g_pColorCorrectionMgr->UpdateColorCorrection();

		// Send the current tonemap scalar to the material system
		pRenderContext.GetFrom( materials );
		static IMaterialSystemDX12 *const nativeSystem = static_cast<IMaterialSystemDX12 *>(
			materials->QueryInterface( MATERIALSYSTEM_DX12_INTERFACE_VERSION ) );
		IMatRenderContextDX12 *native = nativeSystem ? nativeSystem->QueryRenderContext( pRenderContext, MATRENDERCONTEXT_DX12_INTERFACE_VERSION ) : nullptr;
		if ( native )
		{
			native->BeginSceneView();
			SSRDX12_BeginFrame( *native );
			ScreenSpaceDX12_BeginFrame();
		}
		SceneDX12_ResetGBuffer();
		// The native integer-HDR capture sets an exposure bracket before each view and divides by it
		// when merging the readbacks. Don't replace it with the player camera's exposure.
		const bool bDX12HDRCubemap = building_cubemaps.GetBool() && ScreenSpaceDX12_Available() &&
			g_pMaterialSystemHardwareConfig->GetHDRType() == HDR_TYPE_INTEGER;
		if ( !bDX12HDRCubemap )
		{
			// Send the current tonemap scalar to the material system
			UpdateMaterialSystemTonemapScalar();
		}
		// Native-AA latch for this RenderView: the mode (or 0) is submitted before the skybox and every 3D draw, so
		// monitor/intro/loading/render-target views never leave a provider armed for later draws.
		const bool mainView = !building_cubemaps.GetBool() && view.m_bDoBloomAndToneMapping && !view.m_bDrawWorldNormal &&
			saveRenderTarget == NULL && !g_pIntroData && !engine->IsDrawingLoadingImage();
		const bool bMainTemporalViewEligible = mainView && UpscalerDX12_Enabled();
		UpscalerDX12_BeginFrame( pRenderContext, bMainTemporalViewEligible, view );
		if ( mainView && native )
			SSRDX12_PrepareTargets( *native, { view.x, view.y, view.width, view.height } );
		// Frame generation: the same main-view gate, minus paused/menu/background-map frames, which keep the provider
		// selected but present in pass-through (the interpolators must not see static or UI-only frames).
		const bool bFrameGenEligible = mainView && FrameGenDX12_Enabled() && !engine->IsPaused() &&
			!engine->IsLevelMainMenuBackground() && !enginevgui->IsGameUIVisible();
		FrameGenDX12_BeginFrame( pRenderContext, bFrameGenEligible );
		const bool bMotionBlurAllowed = !building_cubemaps.GetBool() && view.m_nMotionBlurMode != MOTION_BLUR_DISABLE &&
			mat_motion_blur_enabled.GetInt() && !PostProcessDX12_BodycamActive();
		MotionVectorsDX12_BeginFrame( bMotionBlurAllowed );
		pRenderContext.SafeRelease();

		// clear happens here probably
		SetupMain3DView( slot, view, hudViewSetup, nClearFlags, saveRenderTarget );

		g_pClientShadowMgr->UpdateSplitscreenLocalPlayerShadowSkip();

		bool bDrew3dSkybox = false;
		SkyboxVisibility_t nSkyboxVisible = SKYBOX_NOT_VISIBLE;

		// This data is one frame behind, and the first frame in a map won't draw water.
		VisibleFogVolumeInfo_t &fogVolumeInfo = m_currentlyVisibleFogVolumeInfo[ GET_ACTIVE_SPLITSCREEN_SLOT() ];

		WaterRenderInfo_t waterRenderInfo;
		DetermineWaterRenderInfo( fogVolumeInfo, waterRenderInfo );

		bool bViewInSolid;
		{
			MDLCACHE_CRITICAL_SECTION();
			bViewInSolid = enginetrace->GetPointContents( view.origin ) == CONTENTS_SOLID;
		}
		// Keep auxiliary/water views on the sky-first path: their refraction/fog scene must already contain the sky.
		bool bDeferSkybox = ScreenSpaceDX12_Available() && !view.m_bDrawWorldNormal && !building_cubemaps.GetBool() &&
			!g_pIntroData && saveRenderTarget == NULL && !bViewInSolid &&
			g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_FLOAT;
#ifdef PORTAL
		bDeferSkybox = false; // Portal recursion owns the stencil/depth partition.
#endif
		if ( bDeferSkybox )
		{
			cplane_t glassPlane;
			bDeferSkybox = fogVolumeInfo.m_nVisibleFogVolume == -1 && !IsReflectiveGlassInView( view, glassPlane );
		}
		CRendering3dView *pSavedDeferredSkybox = m_pDeferredSkybox;
		m_pDeferredSkybox = NULL;
		// The deferred sky view is drawn from the main scene, so it outlives the sky block.
		CRefPtr<CSkyboxView> pSkyView;

		// Don't bother with the skybox if we're drawing an ND buffer for the SFM
		if ( !view.m_bDrawWorldNormal )
		{
			if ( waterRenderInfo.m_bReflectSkyboxOnly )
			{
				CAboveWaterSkyboxView *pSkyView = new CAboveWaterSkyboxView( this );
				if ( ( bDrew3dSkybox = pSkyView->Setup( view, &nClearFlags, &nSkyboxVisible, fogVolumeInfo ) ) != false )
				{
					AddViewToScene( pSkyView );
				}
				SafeRelease( pSkyView );
			}
			else
			{
				pSkyView = new CSkyboxView( this );
				if ( ( bDrew3dSkybox = pSkyView->Setup( view, &nClearFlags, &nSkyboxVisible, bDeferSkybox ) ) != false )
				{
					if ( bDeferSkybox )
						m_pDeferredSkybox = pSkyView;
					else
						AddViewToScene( pSkyView );
				}
			}
		}

		// Force it to clear the framebuffer if they're in solid space.
		if ( ( nClearFlags & VIEW_CLEAR_COLOR ) == 0 )
		{
			MDLCACHE_CRITICAL_SECTION();
			if ( enginetrace->GetPointContents( view.origin ) == CONTENTS_SOLID )
			{
				nClearFlags |= VIEW_CLEAR_COLOR;
			}
		}

		PreViewDrawScene( view );

		// Render world and all entities, particles, etc.
		if( !g_pIntroData )
		{
			if ( !r_3dskyonly.GetBool() )
			{
				CMatRenderContextPtr pRenderContext( materials );
				PIXEVENT( pRenderContext, "Main 3D scene" );
				ViewDrawScene( bDrew3dSkybox, nSkyboxVisible, view, nClearFlags, VIEW_MAIN, fogVolumeInfo, waterRenderInfo, whatToDraw & RENDERVIEW_DRAWVIEWMODEL );
				if ( mainView && slot == 0 && &view == pPlayerView && !view.m_bOrtho )
					LightEditor::DrawSceneMarkers( view );
			}
		}
		else
		{
			CMatRenderContextPtr pRenderContext( materials );
			PIXEVENT( pRenderContext, "Intro 3D scene" );
			ViewDrawScene_Intro( view, nClearFlags, *g_pIntroData );
		}
		m_pDeferredSkybox = pSavedDeferredSkybox;

		// Get the visible fog volume here. It'll be one frame delayed, but we need to call it after we're sure the vis is set up for this view.
		#ifdef PORTAL //in portal, we can't use the fog volume for the camera since it's almost never in the same fog volume as what's in front of the portal
			if( g_pPortalRender->GetViewRecursionLevel() == 0 )
			{
				render->GetVisibleFogVolume( view.origin, NULL, &m_currentlyVisibleFogVolumeInfo[ GET_ACTIVE_SPLITSCREEN_SLOT() ] );
			}
			else
			{
				render->GetVisibleFogVolume( g_pPortalRender->GetExitPortalFogOrigin(), NULL, &m_currentlyVisibleFogVolumeInfo[ GET_ACTIVE_SPLITSCREEN_SLOT() ] );
			}
		#else
			render->GetVisibleFogVolume( view.origin, NULL, &m_currentlyVisibleFogVolumeInfo[ GET_ACTIVE_SPLITSCREEN_SLOT() ] );
		#endif

		// We can still use the 'current view' stuff set up in ViewDrawScene
		AllowCurrentViewAccess( true );

		PostViewDrawScene( view );

		engine->DrawPortals();

		DisableFog();

		PhysicsDebugDraw();

		// Finish scene
		render->SceneEnd();

		// Draw lightsources if enabled
		render->DrawLights();

		RenderPlayerSprites();

		// Image-space motion blur and depth of field
		#if defined( _X360 )
		{
			CMatRenderContextPtr pRenderContext( materials );
			PIXEVENT( pRenderContext, "PushGPR Image-space motion blur and depth of field" );
			pRenderContext->PushVertexShaderGPRAllocation( 16 ); //Max out pixel shader threads
			pRenderContext.SafeRelease();
		}
		#endif

		if ( !building_cubemaps.GetBool() )
		{
			if ( IsDepthOfFieldEnabled() )
			{
				pRenderContext.GetFrom( materials );
				{
					PIXEVENT( pRenderContext, "DoDepthOfField()" );
					DoDepthOfField( view );
				}
				pRenderContext.SafeRelease();
			}

			// The legacy camera-angle blur keeps its original point in the frame. The DX12 velocity blur runs after
			// DrawViewModels instead, so both the colour and the velocity buffers it reads contain the viewmodel.
			if ( bMotionBlurAllowed && !MotionVectorsDX12_Enabled() )
				DoImageSpaceMotionBlur( view, view.x, view.y, view.width, view.height );
		}

		#if defined( _X360 )
		{
			CMatRenderContextPtr pRenderContext( materials );
			pRenderContext->PopVertexShaderGPRAllocation();
			pRenderContext.SafeRelease();
		}
		#endif

		GetClientMode()->PreRenderViewModels( &view );

		// Now actually draw the viewmodel
		DrawViewModels( view, whatToDraw & RENDERVIEW_DRAWVIEWMODEL );

		// Use the completed main depth (including opaque viewmodels), never a water subview's attachment.
		if ( mainView && r_probe_debug.GetBool() )
		{
			static CreateInterfaceFn factory = Sys_GetFactory( "shaderapidx12" );
			static auto *debug =
			    factory ? static_cast<IProbeDebugDX12 *>( factory( PROBE_DEBUG_DX12_INTERFACE_VERSION, nullptr ) ) : nullptr;
			if ( debug )
			{
				CMatRenderContextPtr context( materials );
				VMatrix viewMatrix, projection, worldToClip;
				context->GetMatrix( MATERIAL_VIEW, &viewMatrix );
				context->GetMatrix( MATERIAL_PROJECTION, &projection );
				MatrixMultiply( projection, viewMatrix, worldToClip );
				if ( ICallQueue *queue = context->GetCallQueue() )
					queue->QueueCall( debug, &IProbeDebugDX12::DrawProbeDebug, view.origin, worldToClip );
				else
					debug->DrawProbeDebug( view.origin, worldToClip );
			}
		}

		// The temporal upscaler runs on the complete opaque+viewmodel scene, before velocity blur and every overlay/post pass.
		// MotionVectorsDX12_FrameValid only drives the reset: the backend decides the rest itself.
		if ( bMainTemporalViewEligible )
		{
			pRenderContext.GetFrom( materials );
			bTemporalUpscaled = UpscalerDX12_Dispatch( pRenderContext, view, !MotionVectorsDX12_FrameValid( NULL ) );
			pRenderContext.SafeRelease();
		}

		// A scaled main view now holds the full-size reconstruction: velocity blur, overlays, post-processing and frame
		// generation run on the unscaled viewport. view keeps the 3D render size (the valid motion-vector region).
		CViewSetup viewPost = view;
		if ( bTemporalUpscaled )
		{
			viewPost.x = view.m_nUnscaledX;
			viewPost.y = view.m_nUnscaledY;
			viewPost.width = view.m_nUnscaledWidth;
			viewPost.height = view.m_nUnscaledHeight;
			m_CurrentView = viewPost;
			pRenderContext.GetFrom( materials );
			pRenderContext->Viewport( viewPost.x, viewPost.y, viewPost.width, viewPost.height );
			pRenderContext.SafeRelease();
		}

		if ( bMotionBlurAllowed && MotionVectorsDX12_Enabled() )
			DoImageSpaceMotionBlur( view, viewPost.x, viewPost.y, viewPost.width, viewPost.height );

		DrawUnderwaterOverlay();

		PixelVisibility_EndScene();

		#if defined( _X360 )
		{
			CMatRenderContextPtr pRenderContext( materials );
			PIXEVENT( pRenderContext, "PushGPR RenderView sreen overlays" );
			pRenderContext->PushVertexShaderGPRAllocation( 16 ); //Max out pixel shader threads
			pRenderContext.SafeRelease();
		}
		#endif

		// Draw fade over entire screen if needed
		byte color[4];
		bool blend;
		GetViewEffects()->GetFadeParams( &color[0], &color[1], &color[2], &color[3], &blend );

		// Store off color fade params to be applied in fullscreen postprocess pass
		SetViewFadeParams( color[0], color[1], color[2], color[3], blend );

		// Draw an overlay to make it even harder to see inside smoke particle systems.
		DrawSmokeFogOverlay();

		// Overlay screen fade on entire screen
		PerformScreenOverlay( viewPost.x, viewPost.y, viewPost.width, viewPost.height );

		// Prevent sound stutter if going slow
		engine->Sound_ExtraUpdate();	

		if ( g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE )
		{
			pRenderContext.GetFrom( materials );
			pRenderContext->SetToneMappingScaleLinear(Vector(1,1,1));
			pRenderContext.SafeRelease();
		}

		if ( !building_cubemaps.GetBool() && view.m_bDoBloomAndToneMapping )
		{
			pRenderContext.GetFrom( materials );
			{
				static bool bAlreadyShowedLoadTime = false;
				
				if ( ! bAlreadyShowedLoadTime )
				{
					bAlreadyShowedLoadTime = true;
					if ( CommandLine()->CheckParm( "-timeload" ) )
					{
						Warning( "time to initial render = %f\n", Plat_FloatTime() );
					}
				}

				PIXEVENT( pRenderContext, "DoEnginePostProcessing()" );

				bool bFlashlightIsOn = false;
				C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
				if ( pLocal )
				{
					bFlashlightIsOn = pLocal->IsEffectActive( EF_DIMLIGHT );
				}
				DoEnginePostProcessing( viewPost.x, viewPost.y, viewPost.width, viewPost.height, bFlashlightIsOn );
			}
			pRenderContext.SafeRelease();
		}

		// And here are the screen-space effects

		if ( IsPC() )
		{
            tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "GrabPreColorCorrectedFrame" );

			// Grab the pre-color corrected frame for editing purposes
			engine->GrabPreColorCorrectedFrame( viewPost.x, viewPost.y, viewPost.width, viewPost.height );
		}

		PerformScreenSpaceEffects( viewPost.x, viewPost.y, viewPost.width, viewPost.height );

		// r_pbr_deferred_debug: the deferred pass's raw light-count window bypasses tonemapping and post, so copy it
		// over the finished frame here, after every post pass and before the HUD.
		static ConVarRef r_pbr_deferred_debug( "r_pbr_deferred_debug", true );
		if ( r_pbr_deferred_debug.IsValid() && r_pbr_deferred_debug.GetBool() )
			PBRDebugDX12_DispatchDeferredCounts( viewPost.x, viewPost.y, viewPost.width, viewPost.height );

		// Frame generation reads the finished 3D image from the back buffer: this is the last point before the HUD
		// and VGUI draw over it. The reset follows the motion-vector history like the upscaler.
		if ( bFrameGenEligible )
		{
			pRenderContext.GetFrom( materials );
			FrameGenDX12_Dispatch( pRenderContext, viewPost, !MotionVectorsDX12_FrameValid( NULL ) );
			pRenderContext.SafeRelease();
		}


		#if defined( _X360 )
		{
			CMatRenderContextPtr pRenderContext( materials );
			pRenderContext->PopVertexShaderGPRAllocation();
			pRenderContext.SafeRelease();
		}
		#endif

		// TERROR: Do a 2nd post-processing step after color correction and other screen space effects
		//         and after tone mapping scalar is reset to 1.0, effectively disabling the tonemapping scalar
		GetClientMode()->DoPostScreenSpaceEffects( &view );

		CleanupMain3DView( view );

		if ( m_FreezeParams[ slot ].m_bTakeFreezeFrame )
		{
			pRenderContext = materials->GetRenderContext();
			if ( IsX360() )
			{
				// 360 doesn't create the Fullscreen texture
				#ifdef TERROR
					pRenderContext->CopyRenderTargetToTextureEx( GetFullFrameFrameBufferTexture( 0 ), 0, NULL, NULL );
				#else
					pRenderContext->CopyRenderTargetToTextureEx( GetFullFrameFrameBufferTexture( 1 ), 0, NULL, NULL );
				#endif
			}
			else
			{
				// The post chain reads the upscaler's own target, so RT0 no longer holds the upscaled scene.
				if ( ITexture *pUpscaled = UpscalerDX12_OutputTexture() )
				{
					Rect_t rect = { viewPost.x, viewPost.y, viewPost.width, viewPost.height };
					pRenderContext->CopyTextureToRenderTargetEx( 0, pUpscaled, &rect, &rect );
				}
				pRenderContext->CopyRenderTargetToTextureEx( GetFullscreenTexture(), 0, NULL, NULL );
			}
			pRenderContext.SafeRelease();
			m_FreezeParams[ slot ].m_bTakeFreezeFrame = false;
		}

		pRenderContext = materials->GetRenderContext();
		if ( nativeSystem )
			nativeSystem->QueryRenderContext( pRenderContext, MATRENDERCONTEXT_DX12_INTERFACE_VERSION )->EndSceneView();
		pRenderContext->SetRenderTarget( saveRenderTarget );
		pRenderContext.SafeRelease();

		// Draw the overlay
		if ( m_bDrawOverlay )
		{	   
            tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "DrawOverlay" );

			// This allows us to be ok if there are nested overlay views
			CViewSetup currentView = m_CurrentView;
			CViewSetup tempView = m_OverlayViewSetup;
			tempView.fov = ScaleFOVByWidthRatio( tempView.fov, tempView.m_flAspectRatio / ( 4.0f / 3.0f ) );
			tempView.m_bDoBloomAndToneMapping = false;				// FIXME: Hack to get Mark up and running
			tempView.m_nMotionBlurMode = MOTION_BLUR_DISABLE;		// FIXME: Hack to get Mark up and running
			m_bDrawOverlay = false;
			RenderView( tempView, hudViewSetup, m_OverlayClearFlags, m_OverlayDrawFlags );
			m_CurrentView = currentView;
		}
	}

	// A scaled view the upscaler did not reconstruct (r_upscaler_scale on an ineligible view) is stretched back
	// to the unscaled viewport.
	const bool bViewScaled = view.width != view.m_nUnscaledWidth || view.height != view.m_nUnscaledHeight;
	bool bStretchView = !bTemporalUpscaled && bViewScaled && UpscalerDX12_RenderScale() < 1.0f;
#if defined( USE_SDL )
	bStretchView |= mat_viewportupscale.GetBool() && mat_viewportscale.GetFloat() < 1.0f;
#endif
	if ( bStretchView )
	{
		CMatRenderContextPtr pRenderContext( materials );

		ITexture *pFullFrameFB1 = materials->FindTexture( "_rt_FullFrameFB1", TEXTURE_GROUP_RENDER_TARGET );

		Rect_t	DownscaleRect, UpscaleRect;

		DownscaleRect.x = view.x;
		DownscaleRect.y = view.y;
		DownscaleRect.width = view.width;
		DownscaleRect.height = view.height;

		UpscaleRect.x = view.m_nUnscaledX;
		UpscaleRect.y = view.m_nUnscaledY;
		UpscaleRect.width = view.m_nUnscaledWidth;
		UpscaleRect.height = view.m_nUnscaledHeight;

		pRenderContext->CopyRenderTargetToTextureEx( pFullFrameFB1, 0, &DownscaleRect, &DownscaleRect );
		pRenderContext->CopyTextureToRenderTargetEx( 0, pFullFrameFB1, &DownscaleRect, &UpscaleRect );
	}

	// Clear a row of pixels at the edge of the viewport if it isn't at the edge of the screen
	if ( VGui_IsSplitScreen() )
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "VGui_IsSplitScreen", __FUNCTION__ );

		CMatRenderContextPtr pRenderContext( materials );
		pRenderContext->PushRenderTargetAndViewport();

		int nScreenWidth, nScreenHeight;
		g_pMaterialSystem->GetBackBufferDimensions( nScreenWidth, nScreenHeight );

		// NOTE: view.height is off by 1 on the PC in a release build, but debug is correct! I'm leaving this here to help track this down later.
		// engine->Con_NPrintf( 25 + hh, "view( %d, %d, %d, %d ) GetBackBufferDimensions( %d, %d )\n", view.x, view.y, view.width, view.height, nScreenWidth, nScreenHeight );

		if ( view.x != 0 ) // if left of viewport isn't at 0
		{
			pRenderContext->Viewport( view.x, view.y, 1, view.height );
			pRenderContext->ClearColor3ub( 0, 0, 0 );
			pRenderContext->ClearBuffers( true, false );
		}

		if ( ( view.x + view.width ) != nScreenWidth ) // if right of viewport isn't at edge of screen
		{
			pRenderContext->Viewport( view.x + view.width - 1, view.y, 1, view.height );
			pRenderContext->ClearColor3ub( 0, 0, 0 );
			pRenderContext->ClearBuffers( true, false );
		}

		if ( view.y != 0 ) // if top of viewport isn't at 0
		{
			pRenderContext->Viewport( view.x, view.y, view.width, 1 );
			pRenderContext->ClearColor3ub( 0, 0, 0 );
			pRenderContext->ClearBuffers( true, false );
		}

		if ( ( view.y + view.height ) != nScreenHeight ) // if bottom of viewport isn't at edge of screen
		{
			pRenderContext->Viewport( view.x, view.y + view.height - 1, view.width, 1 );
			pRenderContext->ClearColor3ub( 0, 0, 0 );
			pRenderContext->ClearBuffers( true, false );
		}

		pRenderContext->PopRenderTargetAndViewport();
		pRenderContext->Release();
	}

	// Draw the 2D graphics
	m_CurrentView = hudViewSetup;
	pRenderContext = materials->GetRenderContext();
	if ( true )
	{
		PIXEVENT( pRenderContext, "2D Client Rendering" );
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "2D Client Rendering" );

		render->Push2DView( pRenderContext, hudViewSetup, 0, saveRenderTarget, GetFrustum() );

		Render2DEffectsPreHUD( hudViewSetup );

		if ( whatToDraw & RENDERVIEW_DRAWHUD )
		{
			VPROF_BUDGET( "VGui_DrawHud", VPROF_BUDGETGROUP_OTHER_VGUI );
            tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "VGui_DrawHud" );

			// paint the vgui screen
			VGui_PreRender();

			CUtlVector< vgui::VPANEL > vecHudPanels;

			vecHudPanels.AddToTail( VGui_GetClientDLLRootPanel() );

			// This block is suspect - why are we resizing fullscreen panels to be the size of the hudViewSetup
			// which is potentially only half the screen
			if ( GET_ACTIVE_SPLITSCREEN_SLOT() == 0 )
			{
				vecHudPanels.AddToTail( VGui_GetFullscreenRootVPANEL() );

#if defined( TOOLFRAMEWORK_VGUI_REFACTOR )
				vecHudPanels.AddToTail( enginevgui->GetPanel( PANEL_GAMEUIDLL ) );
#endif
				vecHudPanels.AddToTail( enginevgui->GetPanel( PANEL_CLIENTDLL_TOOLS ) );
			}

			PositionHudPanels( vecHudPanels, hudViewSetup );

			// The crosshair, etc. needs to get at the current setup stuff
			AllowCurrentViewAccess( true );

			// Draw the in-game stuff based on the actual viewport being used
			render->VGui_Paint( PAINT_INGAMEPANELS );

			AllowCurrentViewAccess( false );

			VGui_PostRender();

			GetClientMode()->PostRenderVGui();
			pRenderContext->Flush();
		}

		CDebugViewRender::Draw2DDebuggingInfo( hudViewSetup );

		Render2DEffectsPostHUD( hudViewSetup );

		g_bRenderingView = false;

		// We can no longer use the 'current view' stuff set up in ViewDrawScene
		AllowCurrentViewAccess( false );

		if ( IsPC() )
		{
			CDebugViewRender::GenerateOverdrawForTesting();
		}

		render->PopView( pRenderContext, GetFrustum() );
	}
	pRenderContext.SafeRelease();

	g_WorldListCache.Flush();

	m_CurrentView = view;
}

//-----------------------------------------------------------------------------
// Purpose: Renders extra 2D effects in derived classes while the 2D view is on the stack
//-----------------------------------------------------------------------------
void CViewRender::Render2DEffectsPreHUD( const CViewSetup &view )
{
}

//-----------------------------------------------------------------------------
// Purpose: Renders extra 2D effects in derived classes while the 2D view is on the stack
//-----------------------------------------------------------------------------
void CViewRender::Render2DEffectsPostHUD( const CViewSetup &view )
{
}



//-----------------------------------------------------------------------------
//
// NOTE: Below here is all of the stuff that needs to be done for water rendering
//
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Determines what kind of water we're going to use
//-----------------------------------------------------------------------------
void CViewRender::DetermineWaterRenderInfo( const VisibleFogVolumeInfo_t &fogVolumeInfo, WaterRenderInfo_t &info )
{
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	// By default, assume cheap water (even if there's no water in the scene!)
	info.m_bCheapWater = true;
	info.m_bRefract = false;
	info.m_bReflect = false;
	info.m_bReflectEntities = false;
	info.m_bDrawWaterSurface = false;
	info.m_bOpaqueWater = true;
	info.m_bReflectSkyboxOnly = false;
	info.m_bReflect2DSkybox = true;

	IMaterial *pWaterMaterial = fogVolumeInfo.m_pFogVolumeMaterial;
	if (( fogVolumeInfo.m_nVisibleFogVolume == -1 ) || !pWaterMaterial )
		return;


	// Use cheap water if mat_drawwater is set
	info.m_bDrawWaterSurface = mat_drawwater.GetBool();
	if ( !info.m_bDrawWaterSurface )
	{
		info.m_bOpaqueWater = false;
		return;
	}

	bool bForceReflectEntities = r_waterforcereflectentities.GetBool();

#ifdef PORTAL
	switch( g_pPortalRender->ShouldForceCheaperWaterLevel() )
	{
	case 0: //force cheap water
		info.m_bCheapWater = true;
		return;

	case 1: //downgrade level to "simple reflection"
		bForceExpensive = false;

	case 2: //downgrade level to "reflect world"
		bForceReflectEntities = false;
	
	default:
		break;
	};
#endif

	// Determine if the water surface is opaque or not
	info.m_bOpaqueWater = !pWaterMaterial->IsTranslucent();

	bool bForceCheap = false;

	// The material can override the default settings though
	IMaterialVar *pForceCheapVar = pWaterMaterial->FindVar( "$forcecheap", NULL, false );
	if ( pForceCheapVar && pForceCheapVar->IsDefined() )
	{
		bForceCheap = ( pForceCheapVar->GetIntValueFast() != 0 );
	}

	bool bDebugCheapWater = r_debugcheapwater.GetBool();
	if( bDebugCheapWater )
	{
		Msg( "Water material: %s dist to water: %f\nforcecheap: %s\n", 
			pWaterMaterial->GetName(), fogVolumeInfo.m_flDistanceToWater, 
			bForceCheap ? "true" : "false" );
	}

	// Unless expensive water is active, reflections are off.
	bool bLocalReflection;
	if( !r_WaterDrawReflection.GetBool() )
	{
		bLocalReflection = false;
	}
	else
	{
		IMaterialVar *pReflectTextureVar = pWaterMaterial->FindVar( "$reflecttexture", NULL, false );
		bLocalReflection = pReflectTextureVar && (pReflectTextureVar->GetType() == MATERIAL_VAR_TYPE_TEXTURE);
	}

	// Get the material that is for the water surface that is visible and check to see
	// what render targets need to be rendered, if any.
	if ( !r_WaterDrawRefraction.GetBool() )
	{
		info.m_bRefract = false;
	}
	else
	{
		IMaterialVar *pRefractVar = pWaterMaterial->FindVar( "$refract", NULL, false );
		info.m_bRefract = pRefractVar && ( pRefractVar->GetIntValue() != 0 );

		// Refractive water can be seen through
		if ( info.m_bRefract )
		{
			info.m_bOpaqueWater = false;
		}
	}

	info.m_bReflect = bLocalReflection;
	if ( info.m_bReflect )
	{
		if( bForceReflectEntities )
		{
			info.m_bReflectEntities = true;
		}
		else
		{
			IMaterialVar *pReflectEntitiesVar = pWaterMaterial->FindVar( "$reflectentities", NULL, false );
			info.m_bReflectEntities = pReflectEntitiesVar && (pReflectEntitiesVar->GetIntValueFast() != 0);
		}

		IMaterialVar *pReflectSkyboxOnly = pWaterMaterial->FindVar( "$reflectskyboxonly", NULL, false );
		info.m_bReflectSkyboxOnly = pReflectSkyboxOnly && ( pReflectSkyboxOnly->GetIntValueFast() != 0 );

		bool bHasReflect2DSkyboxVar;
		IMaterialVar *pReflect2DSkybox = pWaterMaterial->FindVar( "$reflect2dskybox", &bHasReflect2DSkyboxVar, false );
		if ( bHasReflect2DSkyboxVar && pReflect2DSkybox )
		{
			info.m_bReflect2DSkybox = ( pReflect2DSkybox->GetIntValueFast() != 0 );
		}
	}

	info.m_bCheapWater = !info.m_bReflect && !info.m_bRefract;

	info.m_flWaterFogFar = 0.0f;

	IMaterialVar *pWaterFogEnableVar = pWaterMaterial->FindVar( "$fogenable", NULL, false );
	if ( pWaterFogEnableVar && pWaterFogEnableVar->GetIntValueFast() )
	{
		IMaterialVar *pWaterFogVar = pWaterMaterial->FindVar( "$fogend", NULL, false );
		if ( pWaterFogVar )
		{
			info.m_flWaterFogFar = pWaterFogVar->GetFloatValue();
		}

		// L4D2's IVRenderView::SetWaterFogNearFar handed the same fog volume's $fogstart/$fogend to
		// IMatRenderContext::FogStartWater/FogEndWater, which 2019 dropped; the DX12 L4D2 shaders read the pair
		// from VECTOR_RENDERPARM_L4D2_WATER_FOG_RANGE instead.
		IMaterialVar *pWaterFogStartVar = pWaterMaterial->FindVar( "$fogstart", NULL, false );
		const float flWaterFogStart = pWaterFogStartVar ? pWaterFogStartVar->GetFloatValue() : 0.0f;
		if ( info.m_flWaterFogFar > flWaterFogStart )
		{
			Vector vecWaterFogRange( flWaterFogStart, info.m_flWaterFogFar, 0.0f );
			CMatRenderContextPtr pRenderContext( materials );
			pRenderContext->SetVectorRenderingParameter( VECTOR_RENDERPARM_L4D2_WATER_FOG_RANGE, vecWaterFogRange );
		}
	}

	if( bDebugCheapWater )
	{
		Warning( "refract: %s reflect: %s\n", info.m_bRefract ? "true" : "false", info.m_bReflect ? "true" : "false" );
	}
}

//-----------------------------------------------------------------------------
// Draws the world and all entities
//-----------------------------------------------------------------------------
void CViewRender::DrawWorldAndEntities( bool bDrawSkybox, const CViewSetup &viewIn, int nClearFlags, VisibleFogVolumeInfo_t &fogVolumeInfo,
									    const WaterRenderInfo_t &waterRenderInfo, ViewCustomVisibility_t *pCustomVisibility, bool bPreserveSkyColor )
{
	MDLCACHE_CRITICAL_SECTION();
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	if ( ( waterRenderInfo.m_bCheapWater ) && ( !r_novis.GetBool() ) )
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "bCheapWater" );
		cplane_t glassReflectionPlane;

		// Add glass views if glass is in view and we're not drawing world normals for SSAO algorithm
		if ( IsReflectiveGlassInView( viewIn, glassReflectionPlane ) && !viewIn.m_bDrawWorldNormal )
		{								    
			CRefPtr<CReflectiveGlassView> pGlassReflectionView = new CReflectiveGlassView( this );
			pGlassReflectionView->Setup( viewIn, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR, bDrawSkybox, fogVolumeInfo, waterRenderInfo, glassReflectionPlane );
			AddViewToScene( pGlassReflectionView );

			CRefPtr<CRefractiveGlassView> pGlassRefractionView = new CRefractiveGlassView( this );
			pGlassRefractionView->Setup( viewIn, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR, bDrawSkybox, fogVolumeInfo, waterRenderInfo, glassReflectionPlane );
			AddViewToScene( pGlassRefractionView );
		}

		CRefPtr<CSimpleWorldView> pNoWaterView = new CSimpleWorldView( this );
		pNoWaterView->Setup( viewIn, nClearFlags, bDrawSkybox, fogVolumeInfo, waterRenderInfo, pCustomVisibility );
		AddViewToScene( pNoWaterView );
		return;
	}

	Assert( !pCustomVisibility );

	// Blat out the visible fog leaf if we're not going to use it
	if ( !r_ForceWaterLeaf.GetBool() )
	{
		fogVolumeInfo.m_nVisibleFogVolumeLeaf = -1;
	}

	// We can see water of some sort
	if ( !fogVolumeInfo.m_bEyeInFogVolume )
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "CAboveWaterView" );
		CRefPtr<CAboveWaterView> pAboveWaterView = new CAboveWaterView( this );
		pAboveWaterView->Setup( viewIn, bDrawSkybox, fogVolumeInfo, waterRenderInfo, bPreserveSkyColor );
		AddViewToScene( pAboveWaterView );
	}
	else
	{
        tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "CUnderWaterView" );
		CRefPtr<CUnderWaterView> pUnderWaterView = new CUnderWaterView( this );
		pUnderWaterView->Setup( viewIn, bDrawSkybox, fogVolumeInfo, waterRenderInfo );
		AddViewToScene( pUnderWaterView );
	}
}


//-----------------------------------------------------------------------------
// Pushes a water render target
//-----------------------------------------------------------------------------
static Vector s_vSavedLinearLightMapScale(-1,-1,-1); // x<0 = no saved scale

static void SetLightmapScaleForWater(void)
{
	if (g_pMaterialSystemHardwareConfig->GetHDRType()==HDR_TYPE_INTEGER)
	{
		CMatRenderContextPtr pRenderContext( materials );
		s_vSavedLinearLightMapScale=pRenderContext->GetToneMappingScaleLinear();
		Vector t25=s_vSavedLinearLightMapScale;
		t25*=0.25;
		pRenderContext->SetToneMappingScaleLinear(t25);
	}
}

//-----------------------------------------------------------------------------
// Returns true if the view plane intersects the water
//-----------------------------------------------------------------------------
bool DoesViewPlaneIntersectWater( float waterZ, int leafWaterDataID )
{
	if ( leafWaterDataID == -1 )
		return false;

#ifdef PORTAL //when rendering portal views point/plane intersections just don't cut it.
	if( g_pPortalRender->GetViewRecursionLevel() != 0 )
		return g_pPortalRender->DoesExitPortalViewIntersectWaterPlane( waterZ, leafWaterDataID );
#endif

	CMatRenderContextPtr pRenderContext( materials );
	
	VMatrix viewMatrix, projectionMatrix, viewProjectionMatrix, inverseViewProjectionMatrix;
	pRenderContext->GetMatrix( MATERIAL_VIEW, &viewMatrix );
	pRenderContext->GetMatrix( MATERIAL_PROJECTION, &projectionMatrix );
	MatrixMultiply( projectionMatrix, viewMatrix, viewProjectionMatrix );
	MatrixInverseGeneral( viewProjectionMatrix, inverseViewProjectionMatrix );

	Vector mins, maxs;
	ClearBounds( mins, maxs );
	Vector testPoint[4];
	testPoint[0].Init( -1.0f, -1.0f, 0.0f );
	testPoint[1].Init( -1.0f, 1.0f, 0.0f );
	testPoint[2].Init( 1.0f, -1.0f, 0.0f );
	testPoint[3].Init( 1.0f, 1.0f, 0.0f );
	int i;
	bool bAbove = false;
	bool bBelow = false;
	float fudge = 7.0f;
	for( i = 0; i < 4; i++ )
	{
		Vector worldPos;
		Vector3DMultiplyPositionProjective( inverseViewProjectionMatrix, testPoint[i], worldPos );
		AddPointToBounds( worldPos, mins, maxs );
//		Warning( "viewplanez: %f waterZ: %f\n", worldPos.z, waterZ );
		if( worldPos.z + fudge > waterZ )
		{
			bAbove = true;
		}
		if( worldPos.z - fudge < waterZ )
		{
			bBelow = true;
		}
	}

	// early out if the near plane doesn't cross the z plane of the water.
	if( !( bAbove && bBelow ) )
		return false;

	Vector vecFudge( fudge, fudge, fudge );
	mins -= vecFudge;
	maxs += vecFudge;
	
	// the near plane does cross the z value for the visible water volume.  Call into
	// the engine to find out if the near plane intersects the water volume.
	return render->DoesBoxIntersectWaterVolume( mins, maxs, leafWaterDataID );
} 

#ifdef PORTAL 

//-----------------------------------------------------------------------------
// Purpose: Draw the scene during another draw scene call. We must draw our portals
//			after opaques but before translucents, so this ViewDrawScene resets the view
//			and doesn't flag the rendering as ended when it ends.
// Input  : bDrawSkybox - do we draw the skybox
//			&view - the camera view to render from
//			nClearFlags -  how to clear the buffer
//-----------------------------------------------------------------------------
void CViewRender::ViewDrawScene_PortalStencil( const CViewSetup &viewIn, ViewCustomVisibility_t *pCustomVisibility )
{
	VPROF( "CViewRender::ViewDrawScene_PortalStencil" );

	CViewSetup view( viewIn );

	// Record old view stats
	Vector vecOldOrigin = CurrentViewOrigin();
	QAngle vecOldAngles = CurrentViewAngles();

	int iCurrentViewID = g_CurrentViewID;
	int iRecursionLevel = g_pPortalRender->GetViewRecursionLevel();
	Assert( iRecursionLevel > 0 );

	//get references to reflection textures
	CTextureReference pPrimaryWaterReflectionTexture;
	pPrimaryWaterReflectionTexture.Init( GetWaterReflectionTexture() );
	CTextureReference pReplacementWaterReflectionTexture;
	pReplacementWaterReflectionTexture.Init( portalrendertargets->GetWaterReflectionTextureForStencilDepth( iRecursionLevel ) );

	//get references to refraction textures
	CTextureReference pPrimaryWaterRefractionTexture;
	pPrimaryWaterRefractionTexture.Init( GetWaterRefractionTexture() );
	CTextureReference pReplacementWaterRefractionTexture;
	pReplacementWaterRefractionTexture.Init( portalrendertargets->GetWaterRefractionTextureForStencilDepth( iRecursionLevel ) );


	//swap texture contents for the primary render targets with those we set aside for this recursion level
	if( pReplacementWaterReflectionTexture != NULL )
		pPrimaryWaterReflectionTexture->SwapContents( pReplacementWaterReflectionTexture );

	if( pReplacementWaterRefractionTexture != NULL )
		pPrimaryWaterRefractionTexture->SwapContents( pReplacementWaterRefractionTexture );

	bool bDrew3dSkybox = false;
	SkyboxVisibility_t nSkyboxVisible = SKYBOX_NOT_VISIBLE;
	int iClearFlags = 0;

	Draw3dSkyboxworld_Portal( view, iClearFlags, bDrew3dSkybox, nSkyboxVisible );

	bool drawSkybox = r_skybox.GetBool();
	if ( bDrew3dSkybox || ( nSkyboxVisible == SKYBOX_NOT_VISIBLE ) )
	{
		drawSkybox = false;
	}

	//generate unique view ID's for each stencil view
	view_id_t iNewViewID = (view_id_t)g_pPortalRender->GetCurrentViewId();
	SetupCurrentView( view.origin, view.angles, (view_id_t)iNewViewID );
	
	// update vis data
	unsigned int visFlags;
	SetupVis( view, visFlags, pCustomVisibility );

	VisibleFogVolumeInfo_t fogInfo;
	if( g_pPortalRender->GetViewRecursionLevel() == 0 )
	{
		render->GetVisibleFogVolume( view.origin, &fogInfo );
	}
	else
	{
		render->GetVisibleFogVolume( g_pPortalRender->GetExitPortalFogOrigin(), &fogInfo );
	}

	WaterRenderInfo_t waterInfo;
	DetermineWaterRenderInfo( fogInfo, waterInfo );

	if ( waterInfo.m_bCheapWater )
	{		     
		cplane_t glassReflectionPlane;
		if ( IsReflectiveGlassInView( viewIn, glassReflectionPlane ) )
		{								    
			CRefPtr<CReflectiveGlassView> pGlassReflectionView = new CReflectiveGlassView( this );
			pGlassReflectionView->Setup( viewIn, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR | VIEW_CLEAR_OBEY_STENCIL, drawSkybox, fogInfo, waterInfo, glassReflectionPlane );
			AddViewToScene( pGlassReflectionView );

			CRefPtr<CRefractiveGlassView> pGlassRefractionView = new CRefractiveGlassView( this );
			pGlassRefractionView->Setup( viewIn, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR | VIEW_CLEAR_OBEY_STENCIL, drawSkybox, fogInfo, waterInfo, glassReflectionPlane );
			AddViewToScene( pGlassRefractionView );
		}

		CSimpleWorldView *pClientView = new CSimpleWorldView( this );
		pClientView->Setup( view, VIEW_CLEAR_OBEY_STENCIL, drawSkybox, fogInfo, waterInfo, pCustomVisibility );
		AddViewToScene( pClientView );
		SafeRelease( pClientView );
	}
	else
	{
		// We can see water of some sort
		if ( !fogInfo.m_bEyeInFogVolume )
		{
			CRefPtr<CAboveWaterView> pAboveWaterView = new CAboveWaterView( this );
			pAboveWaterView->Setup( viewIn, drawSkybox, fogInfo, waterInfo, false );
			AddViewToScene( pAboveWaterView );
		}
		else
		{
			CRefPtr<CUnderWaterView> pUnderWaterView = new CUnderWaterView( this );
			pUnderWaterView->Setup( viewIn, drawSkybox, fogInfo, waterInfo );
			AddViewToScene( pUnderWaterView );
		}
	}

	// Disable fog for the rest of the stuff
	DisableFog();

	CGlowOverlay::DrawOverlays( view.m_bCacheFullSceneState );

	// Draw rain..
	DrawPrecipitation();

	//prerender version only
	// issue the pixel visibility tests
	PixelVisibility_EndCurrentView();

	// Make sure sound doesn't stutter
	engine->Sound_ExtraUpdate();

	// Debugging info goes over the top
	CDebugViewRender::Draw3DDebuggingInfo( view );

	// Return to the previous view
	SetupCurrentView( vecOldOrigin, vecOldAngles, (view_id_t)iCurrentViewID );
	g_CurrentViewID = iCurrentViewID; //just in case the cast to view_id_t screwed up the id #


	//swap back the water render targets
	if( pReplacementWaterReflectionTexture != NULL )
		pPrimaryWaterReflectionTexture->SwapContents( pReplacementWaterReflectionTexture );

	if( pReplacementWaterRefractionTexture != NULL )
		pPrimaryWaterRefractionTexture->SwapContents( pReplacementWaterRefractionTexture );
}

void CViewRender::Draw3dSkyboxworld_Portal( const CViewSetup &view, int &nClearFlags, bool &bDrew3dSkybox, SkyboxVisibility_t &nSkyboxVisible, ITexture *pRenderTarget ) 
{ 
	CRefPtr<CPortalSkyboxView> pSkyView = new CPortalSkyboxView( this ); 
	if ( ( bDrew3dSkybox = pSkyView->Setup( view, &nClearFlags, &nSkyboxVisible, pRenderTarget ) ) == true )
	{
		AddViewToScene( pSkyView );
	}
}

#endif //PORTAL



#ifdef PORTAL2
void CViewRender::ViewDrawPhoto( ITexture *pRenderTarget, C_BaseEntity *pTargetEntity )
{
	CRefPtr<CAperturePhotoView> pPhotoView = new CAperturePhotoView( this ); 
	int nClearFlags = VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH | VIEW_CLEAR_STENCIL;
	SkyboxVisibility_t nSkyboxVisible = SKYBOX_NOT_VISIBLE;

	CMatRenderContextPtr pRenderContext( materials );
	// pRenderContext->SetStencilEnable( false ); // FIXME: JDW

	//bool bIsDormant = pTargetEntity->IsDormant();
	//pTargetEntity->m_bDormant = false;

	//IClientRenderable *pEntRenderable = pTargetEntity->GetClientRenderable();

	bool bNoDraw = pTargetEntity->IsEffectActive( EF_NODRAW );
	if( bNoDraw )
	{
		pTargetEntity->RemoveEffects( EF_NODRAW );
	}

	bool bHandle = pTargetEntity->GetRenderHandle() == INVALID_CLIENT_RENDER_HANDLE;
	if( bHandle )
	{
		ClientLeafSystem()->AddRenderable( pTargetEntity, RENDER_GROUP_OPAQUE_ENTITY );
		ClientLeafSystem()->RenderableChanged( pTargetEntity->m_hRender );
		ClientLeafSystem()->PreRender();
	}

	//bool bShouldDraw = pEntRenderable->ShouldDraw();
	//bool bIsVisible = pTargetEntity->IsVisible();

	Assert( pTargetEntity->ShouldDraw() && pTargetEntity->IsVisible() );

	CViewSetup photoview = m_CurrentView;
	photoview.width = pRenderTarget->GetActualWidth();
	photoview.height = pRenderTarget->GetActualHeight();
	photoview.x = 0;
	photoview.y = 0;
	//photoview.origin = pCameraEnt->GetAbsOrigin();
	//photoview.angles = pCameraEnt->GetAbsAngles();
	//photoview.fov = pCameraEnt->GetFOV();
	photoview.m_bOrtho = false;
	//photoview.m_flAspectRatio = 0.0f;
	//(*this) = photoview;

	SetupCurrentView( photoview.origin, photoview.angles, VIEW_MONITOR );

	Frustum frustum;
	render->Push3DView( photoview, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR, pRenderTarget, (VPlane *)frustum );

	//HACKHACK: need to setup a proper view
	if( pPhotoView->Setup( pTargetEntity, photoview, &nClearFlags, &nSkyboxVisible, pRenderTarget ) == true )
	{
		AddViewToScene( pPhotoView );
	}

	render->PopView( frustum );

	//pTargetEntity->m_bDormant = bIsDormant;

	if( bHandle )
	{
		ClientLeafSystem()->RemoveRenderable( pTargetEntity->GetRenderHandle() );
	}

	if( bNoDraw )
	{
		pTargetEntity->AddEffects( EF_NODRAW );
	}
}
#endif

//-----------------------------------------------------------------------------
// Methods related to controlling the cheap water distance
//-----------------------------------------------------------------------------
void CViewRender::SetCheapWaterStartDistance( float flCheapWaterStartDistance )
{
	m_flCheapWaterStartDistance = flCheapWaterStartDistance;
}

void CViewRender::SetCheapWaterEndDistance( float flCheapWaterEndDistance )
{
	m_flCheapWaterEndDistance = flCheapWaterEndDistance;
}

void CViewRender::GetWaterLODParams( float &flCheapWaterStartDistance, float &flCheapWaterEndDistance )
{
	flCheapWaterStartDistance = m_flCheapWaterStartDistance;
	flCheapWaterEndDistance = m_flCheapWaterEndDistance;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : &view - 
//			&introData - 
//-----------------------------------------------------------------------------
void CViewRender::ViewDrawScene_Intro( const CViewSetup &view, int nClearFlags, const IntroData_t &introData )
{
	Assert( 0 ); // unsupported in L4D. . can bring back as necessary.
}

//-----------------------------------------------------------------------------
// Purpose: Sets up scene and renders camera view
// Input  : cameraNum - 
//			&cameraView
//			*localPlayer - 
//			x - 
//			y - 
//			width - 
//			height - 
//			highend - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CViewRender::DrawOneMonitor( ITexture *pRenderTarget, int cameraNum, C_PointCamera *pCameraEnt, 
	const CViewSetup &cameraView, C_BasePlayer *localPlayer, int x, int y, int width, int height )
{
#ifdef USE_MONITORS
	VPROF_INCREMENT_COUNTER( "cameras rendered", 1 );
	// Setup fog state for the camera.
	fogparams_t oldFogParams;
	float flOldZFar = 0.0f;

	bool fogEnabled = pCameraEnt->IsFogEnabled();

	CViewSetup monitorView = cameraView;

	fogparams_t *pFogParams = NULL;

	if ( fogEnabled )
	{	
		if ( !localPlayer )
			return false;

		pFogParams = localPlayer->GetFogParams();

		// Save old fog data.
		oldFogParams = *pFogParams;
		flOldZFar = cameraView.zFar;

		pFogParams->enable = true;
		pFogParams->start = pCameraEnt->GetFogStart();
		pFogParams->end = pCameraEnt->GetFogEnd();
		pFogParams->farz = pCameraEnt->GetFogEnd();
		pFogParams->maxdensity = pCameraEnt->GetFogMaxDensity();
		pFogParams->skyboxFogFactor = pCameraEnt->GetSkyboxFogFactor();

		unsigned char r, g, b;
		pCameraEnt->GetFogColor( r, g, b );
		pFogParams->colorPrimary.SetR( r );
		pFogParams->colorPrimary.SetG( g );
		pFogParams->colorPrimary.SetB( b );

		monitorView.zFar = pCameraEnt->GetFogEnd();
	}

	monitorView.width = width;
	monitorView.height = height;
	monitorView.x = x;
	monitorView.y = y;
	monitorView.origin = pCameraEnt->GetAbsOrigin();
	monitorView.angles = pCameraEnt->GetAbsAngles();
	monitorView.fov = pCameraEnt->GetFOV();
	monitorView.m_bOrtho = false;
	monitorView.m_flAspectRatio = pCameraEnt->UseScreenAspectRatio() ? 0.0f : 1.0f;

	// @MULTICORE (toml 8/11/2006): this should be a renderer....
	Frustum frustum;
 	render->Push3DView( monitorView, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR, pRenderTarget, (VPlane *)frustum );
	ViewDrawScene( false, SKYBOX_2DSKYBOX_VISIBLE, monitorView, 0, VIEW_MONITOR );
 	render->PopView( frustum );

	// Reset the world fog parameters.
	if ( fogEnabled )
	{
		if ( pFogParams )
		{
			*pFogParams = oldFogParams;
		}
		monitorView.zFar = flOldZFar;
	}
#endif // USE_MONITORS
	return true;
}

void CViewRender::DrawMonitors( const CViewSetup &cameraView )
{
#ifdef PORTAL
	g_pPortalRender->DrawPortalsToTextures( this, cameraView );
#endif

#ifdef USE_MONITORS

	// Early out if no cameras
	C_PointCamera *pCameraEnt = GetPointCameraList();
	if ( !pCameraEnt )
		return;

    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

#ifdef _DEBUG
	g_bRenderingCameraView = true;
#endif

	// FIXME: this should check for the ability to do a render target maybe instead.
	// FIXME: shouldn't have to truck through all of the visible entities for this!!!!
	ITexture *pCameraTarget = GetCameraTexture();
	int width = pCameraTarget->GetActualWidth();
	int height = pCameraTarget->GetActualHeight();

	C_BasePlayer *player = C_BasePlayer::GetLocalPlayer();
	
	int cameraNum;
	for ( cameraNum = 0; pCameraEnt != NULL; pCameraEnt = pCameraEnt->m_pNext )
	{
		if ( !pCameraEnt->IsActive() || pCameraEnt->IsDormant() )
			continue;

		if ( !DrawOneMonitor( pCameraTarget, cameraNum, pCameraEnt, cameraView, player, 0, 0, width, height ) )
			continue;

		++cameraNum;
	}

	if ( IsX360() && cameraNum > 0 )
	{
		// resolve render target to system memory texture
		// resolving *after* all monitors drawn to ensure a single blit using fastest resolve path
		CMatRenderContextPtr pRenderContext( materials );
		pRenderContext->PushRenderTargetAndViewport( pCameraTarget );
		pRenderContext->CopyRenderTargetToTextureEx( pCameraTarget, 0, NULL, NULL );
		pRenderContext->PopRenderTargetAndViewport();
	}

#ifdef _DEBUG
	g_bRenderingCameraView = false;
#endif

#endif // USE_MONITORS
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

ClientWorldListInfo_t *ClientWorldListInfo_t::AllocPooled( const ClientWorldListInfo_t &exemplar )
{
	ClientWorldListInfo_t *pResult = gm_Pool.GetObject();

	size_t nBytes = AlignValue( ( exemplar.m_LeafCount * (sizeof(WorldListLeafData_t) + sizeof(exemplar.m_pLeafDataList[0]))), 4096 );
	byte *pMemory = (byte *)pResult->m_pLeafDataList;

	if ( pMemory )
	{
		// Previously allocated, add a reference. Otherwise comes out of GetObject as a new object with a refcount of 1
		pResult->AddRef();
	}

	if ( !pMemory || _msize( pMemory ) < nBytes )
	{
		pMemory = (byte *)realloc( pMemory, nBytes );
	}

	pResult->m_pLeafDataList = (WorldListLeafData_t*)pMemory;
	pResult->m_pOriginalLeafIndex = (uint16*)( (byte *)( pResult->m_pLeafDataList ) + exemplar.m_LeafCount * sizeof(exemplar.m_pLeafDataList[0]) );

	pResult->m_bPooledAlloc = true;

	return pResult;
}

bool ClientWorldListInfo_t::OnFinalRelease()
{
	if ( m_bPooledAlloc )
	{
		Assert( m_pLeafDataList );
		gm_Pool.PutObject( this );
		return false;
	}
	return true;
}

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CBase3dView::CBase3dView( CViewRender *pMainView ) :
	m_pMainView( pMainView ),
	m_Frustum( pMainView->m_Frustum ),
	m_nSlot( GET_ACTIVE_SPLITSCREEN_SLOT() )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pEnt - 
// Output : int
//-----------------------------------------------------------------------------
VPlane* CBase3dView::GetFrustum()
{
	// The frustum is only valid while in a RenderView call.
	// @MULTICORE (toml 8/11/2006): reimplement this when ready -- Assert(g_bRenderingView || g_bRenderingCameraView || g_bRenderingScreenshot);	
	return m_Frustum;
}


CObjectPool<ClientWorldListInfo_t> ClientWorldListInfo_t::gm_Pool;


//-----------------------------------------------------------------------------
// Base class for 3d views
//-----------------------------------------------------------------------------
CRendering3dView::CRendering3dView(CViewRender *pMainView) :
	CBase3dView( pMainView ),
	m_pWorldRenderList( NULL ), 
	m_pRenderablesList( NULL ), 
	m_pWorldListInfo( NULL ), 
	m_pCustomVisibility( NULL ),
	m_DrawFlags( 0 ),
	m_ClearFlags( 0 )
{
}


//-----------------------------------------------------------------------------
// Sort entities in a back-to-front ordering
//-----------------------------------------------------------------------------
void CRendering3dView::Setup( const CViewSetup &setup )
{
	// @MULTICORE (toml 8/15/2006): don't reset if parameters don't require it. For now, just reset
	memcpy( static_cast<CViewSetup *>(this), &setup, sizeof( setup ) );
	ReleaseLists();

	m_pRenderablesList = new CClientRenderablesList; 
	m_pCustomVisibility = NULL;
}


//-----------------------------------------------------------------------------
// Sort entities in a back-to-front ordering
//-----------------------------------------------------------------------------
void CRendering3dView::ReleaseLists()
{
	SafeRelease( m_pWorldRenderList );
	SafeRelease( m_pRenderablesList );
	SafeRelease( m_pWorldListInfo );
	m_pCustomVisibility = NULL;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CRendering3dView::SetupRenderablesList( int viewID )
{
//	VPROF( "CViewRender::SetupRenderablesList" );

	VPROF_BUDGET( "SetupRenderablesList", VPROF_BUDGETGROUP_CLIENTLEAFSYSTEM );

	// Clear the list.
	int i;
	for( i=0; i < RENDER_GROUP_COUNT; i++ )
	{
		m_pRenderablesList->m_RenderGroupCounts[i] = 0;
	}

	// Now collate the entities in the leaves.
	if( !m_pMainView->ShouldDrawEntities() )
		return;

	m_pMainView->IncRenderablesListsNumber();

	// Precache information used commonly in CollateRenderables
	SetupRenderInfo_t setupInfo;
	setupInfo.m_pWorldListInfo = m_pWorldListInfo;
	setupInfo.m_nRenderFrame = m_pMainView->BuildRenderablesListsNumber();	// only one incremented?
	setupInfo.m_nDetailBuildFrame = m_pMainView->BuildWorldListsNumber();	//
	setupInfo.m_pRenderList = m_pRenderablesList;
	setupInfo.m_bDrawDetailObjects = GetClientMode()->ShouldDrawDetailObjects() && r_DrawDetailProps.GetInt();
	setupInfo.m_bDrawTranslucentObjects = (viewID != VIEW_SHADOW_DEPTH_TEXTURE);
	setupInfo.m_nViewID = viewID;
	setupInfo.m_vecRenderOrigin = origin;
	setupInfo.m_vecRenderForward = CurrentViewForward();

	float fMaxDist = cl_max_shadow_renderable_dist.GetFloat();

	// Shadowing light typically has a smaller farz than cl_maxrenderable_dist
	setupInfo.m_flRenderDistSq = (viewID == VIEW_SHADOW_DEPTH_TEXTURE) ? MIN(zFar, fMaxDist) : zFar;
	setupInfo.m_flRenderDistSq *= setupInfo.m_flRenderDistSq;

	ClientLeafSystem()->BuildRenderablesList( setupInfo );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
// Kinda awkward...three optional parameters at the end...
void CRendering3dView::BuildWorldRenderLists( bool bDrawEntities, int iForceViewLeaf /* = -1 */, 
	bool bUseCacheIfEnabled /* = true */, bool bShadowDepth /* = false */, float *pReflectionWaterHeight /*= NULL*/ )
{
	VPROF_BUDGET( "BuildWorldRenderLists", VPROF_BUDGETGROUP_WORLD_RENDERING );

    // @MULTICORE (toml 8/18/2006): to address....
	extern void UpdateClientRenderableInPVSStatus();
	UpdateClientRenderableInPVSStatus();

	Assert( !m_pWorldRenderList && !m_pWorldListInfo);

	m_pMainView->IncWorldListsNumber();
	// Override vis data if specified this render, otherwise use default behavior with NULL
	VisOverrideData_t* pVisData = ( m_pCustomVisibility && m_pCustomVisibility->m_VisData.m_fDistToAreaPortalTolerance != FLT_MAX ) ?  &m_pCustomVisibility->m_VisData : NULL;
	// Engine cached surface lists do not own the global decal/overlay lists. An enhanced caster traversal replaces
	// those globals; reconstruct them once for this receiver, never replay a pre-shadow cached generation.
	bool bUseCache = ( bUseCacheIfEnabled && r_worldlistcache.GetBool() && !ShadowMapsDX12_PacketsActive() );
	if ( !bUseCache || pVisData || !g_WorldListCache.Find( *this, &m_pWorldRenderList, &m_pWorldListInfo ) )
	{
        // @MULTICORE (toml 8/18/2006): when make parallel, will have to change caching to be atomic, where follow ons receive a pointer to a list that is not yet built
		m_pWorldRenderList =  render->CreateWorldList();
		m_pWorldListInfo = new ClientWorldListInfo_t;

		render->BuildWorldLists( m_pWorldRenderList, m_pWorldListInfo, 
			( m_pCustomVisibility ) ? m_pCustomVisibility->m_iForceViewLeaf : iForceViewLeaf, 
			pVisData, bShadowDepth, pReflectionWaterHeight );
		render->BuildWorldLists_Epilogue( m_pWorldRenderList, m_pWorldListInfo, bShadowDepth );

		if ( bUseCache && !pVisData )
		{
			g_WorldListCache.Add( *this, m_pWorldRenderList, m_pWorldListInfo );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Computes the actual world list info based on the render flags
//-----------------------------------------------------------------------------
void CRendering3dView::PruneWorldListInfo()
{
	// Drawing everything? Just return the world list info as-is 
	int nWaterDrawFlags = m_DrawFlags & (DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER);
	if ( nWaterDrawFlags == (DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER) )
	{
		return;
	}

	if ( nWaterDrawFlags == DF_RENDER_ABOVEWATER && !m_pWorldListInfo->m_bHasWater )
		return;
	ClientWorldListInfo_t *pNewInfo;
	// Only allocate memory if actually will draw something
	if ( m_pWorldListInfo->m_LeafCount > 0 && nWaterDrawFlags )
	{
		pNewInfo = ClientWorldListInfo_t::AllocPooled( *m_pWorldListInfo );
	}
	else
	{
		pNewInfo = new ClientWorldListInfo_t;
	}

	pNewInfo->m_ViewFogVolume = m_pWorldListInfo->m_ViewFogVolume;
	pNewInfo->m_bHasWater = m_pWorldListInfo->m_bHasWater;
	pNewInfo->m_LeafCount = 0;

	if ( nWaterDrawFlags != DF_RENDER_UNDERWATER || m_pWorldListInfo->m_bHasWater )
	{
		// Not drawing anything? Then don't bother with renderable lists
		if ( nWaterDrawFlags != 0 )
		{
			// Create a sub-list based on the actual leaves being rendered
			bool bRenderingUnderwater = (nWaterDrawFlags & DF_RENDER_UNDERWATER) != 0;
			for ( int i = 0; i < m_pWorldListInfo->m_LeafCount; ++i )
			{
				bool bLeafIsUnderwater = ( m_pWorldListInfo->m_pLeafDataList[i].waterData != -1 );
				if ( bRenderingUnderwater == bLeafIsUnderwater )
				{
					pNewInfo->m_pLeafDataList[ pNewInfo->m_LeafCount ] = m_pWorldListInfo->m_pLeafDataList[ i ];
					pNewInfo->m_pOriginalLeafIndex[ pNewInfo->m_LeafCount ] = i;
					++pNewInfo->m_LeafCount;
				}
			}
		}
	}

	m_pWorldListInfo->Release();
	m_pWorldListInfo = pNewInfo;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static inline void UpdateBrushModelLightmap( IClientRenderable *pEnt )
{
	model_t *pModel = ( model_t * )pEnt->GetModel();
	render->UpdateBrushModelLightmap( pModel, pEnt );
}

void CRendering3dView::BuildRenderableRenderLists( int viewID )
{
	MDLCACHE_CRITICAL_SECTION();

	if ( viewID != VIEW_SHADOW_DEPTH_TEXTURE )
	{
		render->BeginUpdateLightmaps();
	}

	SetupRenderablesList( viewID );

	if ( viewID != VIEW_SHADOW_DEPTH_TEXTURE )
	{
		// update lightmap on brush models if necessary
		for ( int i = 0; i < RENDER_GROUP_COUNT; ++i )
		{
			CClientRenderablesList::CEntry *pEntities = m_pRenderablesList->m_RenderGroups[i];
			int nCount = m_pRenderablesList->m_RenderGroupCounts[i];
			for( int j=0; j < nCount; ++j )
			{
				if ( pEntities[j].m_nModelType != RENDERABLE_MODEL_BRUSH )
					continue;
				Assert(pEntities[j].m_TwoPass==0);
				UpdateBrushModelLightmap( pEntities[j].m_pRenderable );
			}
		}

		render->EndUpdateLightmaps();
	}
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CRendering3dView::DrawWorld( float waterZAdjust )
{
	VPROF_INCREMENT_COUNTER( "RenderWorld", 1 );
	VPROF_BUDGET( "DrawWorld", VPROF_BUDGETGROUP_WORLD_RENDERING );
	if( !r_drawopaqueworld.GetBool() )
	{
		return;
	}

	unsigned long engineFlags = BuildEngineDrawWorldListFlags( m_DrawFlags );

	CMatRenderContextPtr pRenderContext( materials );
	render->DrawWorldLists( pRenderContext, m_pWorldRenderList, engineFlags, waterZAdjust );
}

//-----------------------------------------------------------------------------
// Sets up automatic z-prepass on the 360. No-op on PC.
//-----------------------------------------------------------------------------
void CRendering3dView::Begin360ZPass()
{
#ifdef _X360
	{
		// set up command buffer-based fast z rejection for 360
		if ( r_fastzreject.GetBool() && !( m_DrawFlags & ( DF_SHADOW_DEPTH_MAP | DF_NO_Z_PREPASS ) ) )
		{
			CMatRenderContextPtr pRenderContext( materials );
			int nNumIndices = render->GetNumIndicesForWorldLists( m_pWorldRenderList, BuildEngineDrawWorldListFlags( m_DrawFlags ) );
			pRenderContext->Begin360ZPass( nNumIndices );
		}
	}
#endif
}

//-----------------------------------------------------------------------------
// Finishes automatic z-prepass on the 360. Will kick of Z render and color
// render passes. No-op on PC.
//-----------------------------------------------------------------------------
void CRendering3dView::End360ZPass()
{
#ifdef _X360
	if ( r_fastzreject.GetBool() && !( m_DrawFlags & ( DF_SHADOW_DEPTH_MAP | DF_NO_Z_PREPASS ) ) )
	{
		CMatRenderContextPtr pRenderContext( materials );
		pRenderContext->End360ZPass();
	}
#endif
}


CMaterialReference g_material_WriteZ; //init'ed on by CViewRender::Init()

//-----------------------------------------------------------------------------
// Fakes per-entity clip planes on cards that don't support user clip planes.
//  Achieves the effect by drawing an invisible box that writes to the depth buffer
//  around the clipped area. It's not perfect, but better than nothing.
//-----------------------------------------------------------------------------
static void DrawClippedDepthBox( IClientRenderable *pEnt, float *pClipPlane )
{
//#define DEBUG_DRAWCLIPPEDDEPTHBOX //uncomment to draw the depth box as a colorful box

	static const int iQuads[6][5] = {	{ 0, 4, 6, 2, 0 }, //always an extra copy of first index at end to make some algorithms simpler
										{ 3, 7, 5, 1, 3 },
										{ 1, 5, 4, 0, 1 },
										{ 2, 6, 7, 3, 2 },
										{ 0, 2, 3, 1, 0 },
										{ 5, 7, 6, 4, 5 } };

	static const int iLines[12][2] = {	{ 0, 1 },
										{ 0, 2 },
										{ 0, 4 },
										{ 1, 3 },
										{ 1, 5 },
										{ 2, 3 },
										{ 2, 6 },
										{ 3, 7 },
										{ 4, 6 },
										{ 4, 5 },
										{ 5, 7 },
										{ 6, 7 } };


#ifdef DEBUG_DRAWCLIPPEDDEPTHBOX
	static const float fColors[6][3] = {	{ 1.0f, 0.0f, 0.0f },
											{ 0.0f, 1.0f, 1.0f },
											{ 0.0f, 1.0f, 0.0f },
											{ 1.0f, 0.0f, 1.0f },
											{ 0.0f, 0.0f, 1.0f },
											{ 1.0f, 1.0f, 0.0f } };
#endif

	
	

	Vector vNormal = *(Vector *)pClipPlane;
	float fPlaneDist = pClipPlane[3];

	Vector vMins, vMaxs;
	pEnt->GetRenderBounds( vMins, vMaxs );

	Vector vOrigin = pEnt->GetRenderOrigin();
	QAngle qAngles = pEnt->GetRenderAngles();
	
	Vector vForward, vUp, vRight;
	AngleVectors( qAngles, &vForward, &vRight, &vUp );

	Vector vPoints[8];
	vPoints[0] = vOrigin + (vForward * vMins.x) + (vRight * vMins.y) + (vUp * vMins.z);
	vPoints[1] = vOrigin + (vForward * vMaxs.x) + (vRight * vMins.y) + (vUp * vMins.z);
	vPoints[2] = vOrigin + (vForward * vMins.x) + (vRight * vMaxs.y) + (vUp * vMins.z);
	vPoints[3] = vOrigin + (vForward * vMaxs.x) + (vRight * vMaxs.y) + (vUp * vMins.z);
	vPoints[4] = vOrigin + (vForward * vMins.x) + (vRight * vMins.y) + (vUp * vMaxs.z);
	vPoints[5] = vOrigin + (vForward * vMaxs.x) + (vRight * vMins.y) + (vUp * vMaxs.z);
	vPoints[6] = vOrigin + (vForward * vMins.x) + (vRight * vMaxs.y) + (vUp * vMaxs.z);
	vPoints[7] = vOrigin + (vForward * vMaxs.x) + (vRight * vMaxs.y) + (vUp * vMaxs.z);

	int iClipped[8];
	float fDists[8];
	for( int i = 0; i != 8; ++i )
	{
		fDists[i] = vPoints[i].Dot( vNormal ) - fPlaneDist;
		iClipped[i] = (fDists[i] > 0.0f) ? 1 : 0;
	}

	Vector vSplitPoints[8][8]; //obviously there are only 12 lines, not 64 lines or 64 split points, but the indexing is way easier like this
	int iLineStates[8][8]; //0 = unclipped, 2 = wholly clipped, 3 = first point clipped, 4 = second point clipped

	//categorize lines and generate split points where needed
	for( int i = 0; i != 12; ++i )
	{
		const int *pPoints = iLines[i];
		int iLineState = (iClipped[pPoints[0]] + iClipped[pPoints[1]]);
		if( iLineState != 1 ) //either both points are clipped, or neither are clipped
		{
			iLineStates[pPoints[0]][pPoints[1]] = 
				iLineStates[pPoints[1]][pPoints[0]] = 
					iLineState;
		}
		else
		{
			//one point is clipped, the other is not
			if( iClipped[pPoints[0]] == 1 )
			{
				//first point was clipped, index 1 has the negative distance
				float fInvTotalDist = 1.0f / (fDists[pPoints[0]] - fDists[pPoints[1]]);
				vSplitPoints[pPoints[0]][pPoints[1]] = 
					vSplitPoints[pPoints[1]][pPoints[0]] =
						(vPoints[pPoints[1]] * (fDists[pPoints[0]] * fInvTotalDist)) - (vPoints[pPoints[0]] * (fDists[pPoints[1]] * fInvTotalDist));
				
				Assert( fabs( vNormal.Dot( vSplitPoints[pPoints[0]][pPoints[1]] ) - fPlaneDist ) < 0.01f );

				iLineStates[pPoints[0]][pPoints[1]] = 3;
				iLineStates[pPoints[1]][pPoints[0]] = 4;
			}
			else
			{
				//second point was clipped, index 0 has the negative distance
				float fInvTotalDist = 1.0f / (fDists[pPoints[1]] - fDists[pPoints[0]]);
				vSplitPoints[pPoints[0]][pPoints[1]] = 
					vSplitPoints[pPoints[1]][pPoints[0]] =
						(vPoints[pPoints[0]] * (fDists[pPoints[1]] * fInvTotalDist)) - (vPoints[pPoints[1]] * (fDists[pPoints[0]] * fInvTotalDist));

				Assert( fabs( vNormal.Dot( vSplitPoints[pPoints[0]][pPoints[1]] ) - fPlaneDist ) < 0.01f );

				iLineStates[pPoints[0]][pPoints[1]] = 4;
				iLineStates[pPoints[1]][pPoints[0]] = 3;
			}
		}
	}


	CMatRenderContextPtr pRenderContext( materials );
	
#ifdef DEBUG_DRAWCLIPPEDDEPTHBOX
	pRenderContext->Bind( materials->FindMaterial( "debug/debugvertexcolor", TEXTURE_GROUP_OTHER ), NULL );
#else
	pRenderContext->Bind( g_material_WriteZ, NULL );
#endif

	CMeshBuilder meshBuilder;
	IMesh* pMesh = pRenderContext->GetDynamicMesh( false );
	meshBuilder.Begin( pMesh, MATERIAL_TRIANGLES, 18 ); //6 sides, possible one cut per side. Any side is capable of having 3 tri's. Lots of padding for things that aren't possible

	//going to draw as a collection of triangles, arranged as a triangle fan on each side
	for( int i = 0; i != 6; ++i )
	{
		const int *pPoints = iQuads[i];

		//can't start the fan on a wholly clipped line, so seek to one that isn't
		int j = 0;
		do
		{
			if( iLineStates[pPoints[j]][pPoints[j+1]] != 2 ) //at least part of this line will be drawn
				break;

			++j;
		} while( j != 3 );

		if( j == 3 ) //not enough lines to even form a triangle
			continue;

		float *pStartPoint;
		float *pTriangleFanPoints[4]; //at most, one of our fans will have 5 points total, with the first point being stored separately as pStartPoint
		int iTriangleFanPointCount = 1; //the switch below creates the first for sure
		
		//figure out how to start the fan
		switch( iLineStates[pPoints[j]][pPoints[j+1]] )
		{
		case 0: //uncut
			pStartPoint = &vPoints[pPoints[j]].x;
			pTriangleFanPoints[0] = &vPoints[pPoints[j+1]].x;
			break;

		case 4: //second index was clipped
			pStartPoint = &vPoints[pPoints[j]].x;
			pTriangleFanPoints[0] = &vSplitPoints[pPoints[j]][pPoints[j+1]].x;
			break;

		case 3: //first index was clipped
			pStartPoint = &vSplitPoints[pPoints[j]][pPoints[j+1]].x;
			pTriangleFanPoints[0] = &vPoints[pPoints[j + 1]].x;
			break;

		default:
			Assert( false );
			break;
		};

		for( ++j; j != 3; ++j ) //add end points for the rest of the indices, we're assembling a triangle fan
		{
			switch( iLineStates[pPoints[j]][pPoints[j+1]] )
			{
			case 0: //uncut line, normal endpoint
				pTriangleFanPoints[iTriangleFanPointCount] = &vPoints[pPoints[j+1]].x;
				++iTriangleFanPointCount;
				break;

			case 2: //wholly cut line, no endpoint
				break;

			case 3: //first point is clipped, normal endpoint
				//special case, adds start and end point
				pTriangleFanPoints[iTriangleFanPointCount] = &vSplitPoints[pPoints[j]][pPoints[j+1]].x;
				++iTriangleFanPointCount;

				pTriangleFanPoints[iTriangleFanPointCount] = &vPoints[pPoints[j+1]].x;
				++iTriangleFanPointCount;
				break;

			case 4: //second point is clipped
				pTriangleFanPoints[iTriangleFanPointCount] = &vSplitPoints[pPoints[j]][pPoints[j+1]].x;
				++iTriangleFanPointCount;
				break;

			default:
				Assert( false );
				break;
			};
		}
		
		//special case endpoints, half-clipped lines have a connecting line between them and the next line (first line in this case)
		switch( iLineStates[pPoints[j]][pPoints[j+1]] )
		{
		case 3:
		case 4:
			pTriangleFanPoints[iTriangleFanPointCount] = &vSplitPoints[pPoints[j]][pPoints[j+1]].x;
			++iTriangleFanPointCount;
			break;
		};

		Assert( iTriangleFanPointCount <= 4 );

		//add the fan to the mesh
		int iLoopStop = iTriangleFanPointCount - 1;
		for( int k = 0; k != iLoopStop; ++k )
		{
			meshBuilder.Position3fv( pStartPoint );
#ifdef DEBUG_DRAWCLIPPEDDEPTHBOX
			float fHalfColors[3] = { fColors[i][0] * 0.5f, fColors[i][1] * 0.5f, fColors[i][2] * 0.5f };
			meshBuilder.Color3fv( fHalfColors );
#endif
			meshBuilder.AdvanceVertex();
			
			meshBuilder.Position3fv( pTriangleFanPoints[k] );
#ifdef DEBUG_DRAWCLIPPEDDEPTHBOX
			meshBuilder.Color3fv( fColors[i] );
#endif
			meshBuilder.AdvanceVertex();

			meshBuilder.Position3fv( pTriangleFanPoints[k+1] );
#ifdef DEBUG_DRAWCLIPPEDDEPTHBOX
			meshBuilder.Color3fv( fColors[i] );
#endif
			meshBuilder.AdvanceVertex();
		}
	}

	meshBuilder.End();
	pMesh->Draw();
	pRenderContext->Flush( false );
}


//-----------------------------------------------------------------------------
// Unified bit of draw code for opaque and translucent renderables
//-----------------------------------------------------------------------------
static inline int DrawRenderable( IClientRenderable *pEnt, int flags, const RenderableInstance_t &instance )
{
	Assert( view->GetCurrentlyDrawingEntity() == NULL );
	view->SetCurrentlyDrawingEntity( pEnt->GetIClientUnknown()->GetBaseEntity() );
	const int drawn = pEnt->DrawModel( flags, instance );
	view->SetCurrentlyDrawingEntity( NULL );
	return drawn;
}

//-----------------------------------------------------------------------------
// Draws all opaque renderables in leaves that were rendered
//-----------------------------------------------------------------------------
static inline int DrawOpaqueRenderable( IClientRenderable *pEnt, bool bTwoPass, bool bShadowDepth )
{
    tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s", __FUNCTION__ );

	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	float color[3];

	Assert( !IsSplitScreenSupported() || pEnt->ShouldDrawForSplitScreenUser( GET_ACTIVE_SPLITSCREEN_SLOT() ) );
	Assert( (pEnt->GetIClientUnknown() == NULL) || (pEnt->GetIClientUnknown()->GetIClientEntity() == NULL) || (pEnt->GetIClientUnknown()->GetIClientEntity()->IsBlurred() == false) );

	int flags = STUDIO_RENDER;
	if ( bTwoPass )
	{
		flags |= STUDIO_TWOPASS;
	}

	if ( bShadowDepth )
	{
		flags |= STUDIO_SHADOWDEPTHTEXTURE;
	}
	else
	{
		pEnt->GetColorModulation( color );
		render->SetColorModulation(	color );
		ShadowMapsDX12_PrepareStaticPropReceiver( pEnt );
	}
	
	RenderableInstance_t instance;
	instance.m_nAlpha = 255;
	return DrawRenderable( pEnt, flags, instance );
}

//-------------------------------------


static void SetupBonesOnBaseAnimating( C_BaseAnimating *&pBaseAnimating )
{
	pBaseAnimating->SetupBones( NULL, -1, -1, gpGlobals->curtime );
}


static void DrawOpaqueRenderables_DrawBrushModels( int nCount, CClientRenderablesList::CEntry **ppEntities, bool bShadowDepth )
{
	for( int i = 0; i < nCount; ++i )
	{
		Assert( !ppEntities[i]->m_TwoPass );
		DrawOpaqueRenderable( ppEntities[i]->m_pRenderable, false, bShadowDepth );
	}
}

// Shadow-map hooks for a static prop about to be drawn; false when it must be skipped.
static bool PrepareStaticPropDraw( IClientRenderable *pRenderable, bool bShadowDepth, IMatRenderContext *pRenderContext )
{
	if ( bShadowDepth )
		return true;
	ShadowMapsDX12_PrepareStaticPropReceiver( pRenderable );
	return !ShadowMapsDX12_PropCulled( pRenderable, pRenderContext );
}

static void DrawOpaqueRenderables_DrawStaticProps( int nCount, CClientRenderablesList::CEntry **ppEntities, bool bShadowDepth )
{
	if ( nCount == 0 )
		return;

	float one[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	render->SetColorModulation(	one );
	render->SetBlend( 1.0f );
	
	const int MAX_STATICS_PER_BATCH = 512;
	IClientRenderable *pStatics[ MAX_STATICS_PER_BATCH ];
	RenderableInstance_t pInstances[ MAX_STATICS_PER_BATCH ];
	
	int numScheduled = 0, numAvailable = MAX_STATICS_PER_BATCH;
	CMatRenderContextPtr pRenderContext( materials );

	for( int i = 0; i < nCount; ++i )
	{
		CClientRenderablesList::CEntry *itEntity = ppEntities[i];
		if ( itEntity->m_pRenderable )
			NULL;
		else
			continue;

		if ( !PrepareStaticPropDraw( itEntity->m_pRenderable, bShadowDepth, pRenderContext ) )
			continue;

		pInstances[ numScheduled ] = itEntity->m_InstanceData;
		pStatics[ numScheduled ++ ] = itEntity->m_pRenderable;
		if ( -- numAvailable > 0 )
			continue; // place a hint for compiler to predict more common case in the loop
		
		staticpropmgr->DrawStaticProps( pStatics, pInstances, numScheduled, bShadowDepth, false, vcollide_wireframe.GetBool() );
		numScheduled = 0;
		numAvailable = MAX_STATICS_PER_BATCH;
	}
	
	if ( numScheduled )
		staticpropmgr->DrawStaticProps( pStatics, pInstances, numScheduled, bShadowDepth, false, vcollide_wireframe.GetBool() );
}

static void DrawOpaqueRenderables_Range( int nCount, CClientRenderablesList::CEntry **ppEntities, bool bShadowDepth )
{
	for ( int i = 0; i < nCount; ++i )
	{
		CClientRenderablesList::CEntry *itEntity = ppEntities[i]; 
		if ( itEntity->m_pRenderable )
		{
			DrawOpaqueRenderable( itEntity->m_pRenderable, ( itEntity->m_TwoPass != 0 ), bShadowDepth );
		}
	}
}

ConVar cl_modelfastpath( "cl_modelfastpath", "1" );
ConVar cl_skipslowpath( "cl_skipslowpath", "0", FCVAR_CHEAT, "Set to 1 to skip any models that don't go through the model fast path" );
extern ConVar r_drawothermodels;
static void	DrawOpaqueRenderables_ModelRenderables( int nCount, ModelRenderSystemData_t* pModelRenderables, bool bShadowDepth )
{
	g_pModelRenderSystem->DrawModels( pModelRenderables, nCount, bShadowDepth ? MODEL_RENDER_MODE_SHADOW_DEPTH : MODEL_RENDER_MODE_NORMAL );
}

static void	DrawOpaqueRenderables_NPCs( int nCount, CClientRenderablesList::CEntry **ppEntities, bool bShadowDepth )
{
	DrawOpaqueRenderables_Range( nCount, ppEntities, bShadowDepth );
}

void CRendering3dView::DrawOpaqueRenderables( bool bShadowDepth )
{
	VPROF("CViewRender::DrawOpaqueRenderables" );

	if( !r_drawopaquerenderables.GetBool() )
		return;

	if( !m_pMainView->ShouldDrawEntities() )
		return;

	MDLCACHE_CRITICAL_SECTION();

	render->SetBlend( 1 );

	//
	// Prepare to iterate over all leaves that were visible, and draw opaque things in them.	
	//
	RopeManager()->ResetRenderCache();
	g_pParticleSystemMgr->ResetRenderCache();

	// Categorize models by type
	int nOpaqueRenderableCount = m_pRenderablesList->m_RenderGroupCounts[RENDER_GROUP_OPAQUE];
	CUtlVector< CClientRenderablesList::CEntry* > brushModels( (CClientRenderablesList::CEntry **)stackalloc( nOpaqueRenderableCount * sizeof( CClientRenderablesList::CEntry* ) ), nOpaqueRenderableCount );
	CUtlVector< CClientRenderablesList::CEntry* > staticProps( (CClientRenderablesList::CEntry **)stackalloc( nOpaqueRenderableCount * sizeof( CClientRenderablesList::CEntry* ) ), nOpaqueRenderableCount );
	CUtlVector< CClientRenderablesList::CEntry* > otherRenderables( (CClientRenderablesList::CEntry **)stackalloc( nOpaqueRenderableCount * sizeof( CClientRenderablesList::CEntry* ) ), nOpaqueRenderableCount );
	CClientRenderablesList::CEntry *pOpaqueList = m_pRenderablesList->m_RenderGroups[RENDER_GROUP_OPAQUE];
	for ( int i = 0; i < nOpaqueRenderableCount; ++i )
	{
		switch( pOpaqueList[i].m_nModelType )
		{
		case RENDERABLE_MODEL_BRUSH:		brushModels.AddToTail( &pOpaqueList[i] ); break; 
		case RENDERABLE_MODEL_STATIC_PROP:	staticProps.AddToTail( &pOpaqueList[i] ); break; 
		default:							otherRenderables.AddToTail( &pOpaqueList[i] ); break; 
		}
	}

	//
	// First do the brush models
	//
	DrawOpaqueRenderables_DrawBrushModels( brushModels.Count(), brushModels.Base(), bShadowDepth );

	// Move all static props to modelrendersystem
	bool bUseFastPath = ( cl_modelfastpath.GetInt() != 0 );

	//
	// Sort everything that's not a static prop
	//
	int nStaticPropCount = staticProps.Count();
	int numOpaqueEnts = otherRenderables.Count();
	CUtlVector< CClientRenderablesList::CEntry* > arrRenderEntsNpcsFirst( (CClientRenderablesList::CEntry **)stackalloc( numOpaqueEnts * sizeof( CClientRenderablesList::CEntry ) ), numOpaqueEnts );
	CUtlVector< ModelRenderSystemData_t > arrModelRenderables( (ModelRenderSystemData_t *)stackalloc( ( numOpaqueEnts + nStaticPropCount ) * sizeof( ModelRenderSystemData_t ) ), numOpaqueEnts + nStaticPropCount );

	// Queue up RENDER_GROUP_OPAQUE_ENTITY entities to be rendered later.
	CClientRenderablesList::CEntry *itEntity;
	if( r_drawothermodels.GetBool() )
	{
		for ( int i = 0; i < numOpaqueEnts; ++i )
		{
			itEntity = otherRenderables[i];
			if ( !itEntity->m_pRenderable )
				continue;

			IClientUnknown *pUnknown = itEntity->m_pRenderable->GetIClientUnknown();
			IClientModelRenderable *pModelRenderable = itEntity->m_pRenderable->GetClientModelRenderable();
			C_BaseEntity *pEntity = pUnknown->GetBaseEntity();

			// FIXME: Strangely, some static props are in the non-static prop bucket
			// which is what the last case in this if statement is for
			if ( bUseFastPath && pModelRenderable )
			{
				if ( !bShadowDepth )
					ShadowMapsDX12_PrepareStaticPropReceiver( itEntity->m_pRenderable );
				ModelRenderSystemData_t data;
				data.m_pRenderable = itEntity->m_pRenderable;
				data.m_pModelRenderable = pModelRenderable;
				data.m_InstanceData = itEntity->m_InstanceData;
				arrModelRenderables.AddToTail( data );
				otherRenderables.FastRemove( i );
				--i; --numOpaqueEnts;
				continue;
			}

			if ( !pEntity )
				continue;

			if ( pEntity->IsNPC() )
			{
				arrRenderEntsNpcsFirst.AddToTail( itEntity );
				otherRenderables.FastRemove( i );
				--i; --numOpaqueEnts;
				continue;
			}
		}
	}

	// Queue up the static props to be rendered later.
	if ( !vcollide_wireframe.GetBool() || !g_pPhysics2 )
	{
		CMatRenderContextPtr pRenderContext( materials );
		for ( int i = 0; i < nStaticPropCount; ++i )
		{
			itEntity = staticProps[i];
			if ( !itEntity->m_pRenderable )
				continue;

			IClientModelRenderable *pModelRenderable = itEntity->m_pRenderable->GetClientModelRenderable();
			if ( !bUseFastPath || !pModelRenderable )
				continue;
			if ( !PrepareStaticPropDraw( itEntity->m_pRenderable, bShadowDepth, pRenderContext ) )
			{
				staticProps.FastRemove( i );
				--i; --nStaticPropCount;
				continue;
			}

			ModelRenderSystemData_t data;
			data.m_pRenderable = itEntity->m_pRenderable;
			data.m_pModelRenderable = pModelRenderable;
			data.m_InstanceData = itEntity->m_InstanceData;
			arrModelRenderables.AddToTail( data );

			staticProps.FastRemove( i );
			--i; --nStaticPropCount;
		}
	}

	//
	// Draw model renderables now (ie. models that use the fast path)
	//					 
	DrawOpaqueRenderables_ModelRenderables( arrModelRenderables.Count(), arrModelRenderables.Base(), bShadowDepth );

	// Turn off z pass here. Don't want non-fastpath models with potentially large dynamic VB requirements overwrite
	// stuff in the dynamic VB ringbuffer. We're calling End360ZPass again in DrawExecute, but that's not a problem.
	// Begin360ZPass/End360ZPass don't have to be matched exactly.
	End360ZPass();

	//
	// Draw static props + opaque entities that aren't using the fast path.
	//
	DrawOpaqueRenderables_Range( otherRenderables.Count(), otherRenderables.Base(), bShadowDepth );
	DrawOpaqueRenderables_DrawStaticProps( staticProps.Count(), staticProps.Base(), bShadowDepth );

	//
	// Draw NPCs now
	//
	DrawOpaqueRenderables_NPCs( arrRenderEntsNpcsFirst.Count(), arrRenderEntsNpcsFirst.Base(), bShadowDepth );

	//
	// Ropes and particles
	//
	RopeManager()->DrawRenderCache( bShadowDepth );
	{
		CMatRenderContextPtr pRenderContext( materials );
		g_pParticleSystemMgr->DrawRenderCache( pRenderContext, bShadowDepth );
		if ( !bShadowDepth )
			DetailObjectSystem()->DrawGpuSprites();
	}
}


//-----------------------------------------------------------------------------
// Renders all translucent world + detail objects in a particular set of leaves
//-----------------------------------------------------------------------------
void CRendering3dView::DrawTranslucentWorldInLeaves( bool bShadowDepth )
{
	if ( bShadowDepth )
		return;

	VPROF_BUDGET( "CViewRender::DrawTranslucentWorldInLeaves", VPROF_BUDGETGROUP_WORLD_RENDERING );
	const ClientWorldListInfo_t& info = *m_pWorldListInfo;
	CUtlVectorFixedGrowable<int, 32> transSortIndexList;
	for( int iCurLeafIndex = info.m_LeafCount - 1; iCurLeafIndex >= 0; iCurLeafIndex-- )
	{
		if ( info.m_pLeafDataList[iCurLeafIndex].translucentSurfaceCount )
		{
			int nActualLeafIndex = info.m_pOriginalLeafIndex ? info.m_pOriginalLeafIndex[ iCurLeafIndex ] : iCurLeafIndex;
			Assert( nActualLeafIndex != INVALID_LEAF_INDEX );
			transSortIndexList.AddToTail(nActualLeafIndex);
		}
	}
	if ( transSortIndexList.Count() )
	{
		// Now draw the surfaces in this leaf
		CMatRenderContextPtr pRenderContext( materials );
		render->DrawTranslucentSurfaces( pRenderContext, m_pWorldRenderList, transSortIndexList.Base(), transSortIndexList.Count(), m_DrawFlags );
	}
}


//-----------------------------------------------------------------------------
// Renders all translucent world + detail objects in a particular set of leaves
//-----------------------------------------------------------------------------
void CRendering3dView::DrawTranslucentWorldAndDetailPropsInLeaves( int iCurLeafIndex, int iFinalLeafIndex, int nEngineDrawFlags, int &nDetailLeafCount, LeafIndex_t* pDetailLeafList, bool bShadowDepth )
{
	if ( bShadowDepth )
		return;

	CUtlVectorFixedGrowable<int, 32> transSortIndexList;
	VPROF_BUDGET( "CViewRender::DrawTranslucentWorldAndDetailPropsInLeaves", VPROF_BUDGETGROUP_WORLD_RENDERING );
	CMatRenderContextPtr pRenderContext( materials );
	const ClientWorldListInfo_t& info = *m_pWorldListInfo;
	for( ; iCurLeafIndex >= iFinalLeafIndex; iCurLeafIndex-- )
	{
		if ( info.m_pLeafDataList[iCurLeafIndex].translucentSurfaceCount )
		{
			int nActualLeafIndex = info.m_pOriginalLeafIndex ? info.m_pOriginalLeafIndex[ iCurLeafIndex ] : iCurLeafIndex;
			Assert( nActualLeafIndex != INVALID_LEAF_INDEX );
			// First draw any queued-up detail props from previously visited leaves
			if ( nDetailLeafCount )
			{
				DetailObjectSystem()->RenderTranslucentDetailObjects( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nDetailLeafCount, pDetailLeafList );
				nDetailLeafCount = 0;
			}
			transSortIndexList.AddToTail(nActualLeafIndex);
		}

		// Queue up detail props that existed in this leaf
		if ( ClientLeafSystem()->ShouldDrawDetailObjectsInLeaf( info.m_pLeafDataList[iCurLeafIndex].leafIndex, m_pMainView->BuildWorldListsNumber() ) )
		{
			if ( transSortIndexList.Count() )
			{
				// Now draw the surfaces in this leaf
				render->DrawTranslucentSurfaces( pRenderContext, m_pWorldRenderList, transSortIndexList.Base(), transSortIndexList.Count(), nEngineDrawFlags );
			}
			pDetailLeafList[nDetailLeafCount] = info.m_pLeafDataList[iCurLeafIndex].leafIndex;
			++nDetailLeafCount;
		}
	}
	if ( transSortIndexList.Count() )
	{
		// Now draw the surfaces in this leaf
		render->DrawTranslucentSurfaces( pRenderContext, m_pWorldRenderList, transSortIndexList.Base(), transSortIndexList.Count(), nEngineDrawFlags );
	}
}

//-----------------------------------------------------------------------------
// Renders all translucent entities in the render list
//-----------------------------------------------------------------------------
static inline void DrawTranslucentRenderable( IClientRenderable *pEnt, const RenderableInstance_t &instance, bool twoPass, bool bShadowDepth )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();

	Assert( !IsSplitScreenSupported() || pEnt->ShouldDrawForSplitScreenUser( GET_ACTIVE_SPLITSCREEN_SLOT() ) );

	// Renderable list building should already have caught this
	Assert( instance.m_nAlpha > 0 );

	// Determine blending amount and tell engine
	float blend = (float)( instance.m_nAlpha / 255.0f );

	// Tell engine
	render->SetBlend( blend );

	float color[3];
	pEnt->GetColorModulation( color );
	render->SetColorModulation(	color );

	int flags = STUDIO_RENDER | STUDIO_TRANSPARENCY;
	if ( twoPass )
		flags |= STUDIO_TWOPASS;

	if ( bShadowDepth )
		flags |= STUDIO_SHADOWDEPTHTEXTURE;
	else
		ShadowMapsDX12_PrepareStaticPropReceiver( pEnt );

	DrawRenderable( pEnt, flags, instance );
}


//-----------------------------------------------------------------------------
// Renders all translucent entities in the render list
//-----------------------------------------------------------------------------
void CRendering3dView::DrawTranslucentRenderablesNoWorld( bool bInSkybox )
{
	VPROF( "CViewRender::DrawTranslucentRenderablesNoWorld" );

	if ( !m_pMainView->ShouldDrawEntities() || !r_drawtranslucentrenderables.GetBool() )
		return;

	// Draw the particle singletons.
	DrawParticleSingletons( bInSkybox );

	bool bShadowDepth = (m_DrawFlags & DF_SHADOW_DEPTH_MAP ) != 0;

	CClientRenderablesList::CEntry *pEntities = m_pRenderablesList->m_RenderGroups[RENDER_GROUP_TRANSLUCENT];
	int iCurTranslucentEntity = m_pRenderablesList->m_RenderGroupCounts[RENDER_GROUP_TRANSLUCENT] - 1;

	while( iCurTranslucentEntity >= 0 )
	{
		IClientRenderable *pRenderable = pEntities[iCurTranslucentEntity].m_pRenderable;
		int nRenderFlags = pRenderable->GetRenderFlags();
		
		if ( nRenderFlags & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB )
		{
			UpdateRefractTexture();
		}

		if ( nRenderFlags & ERENDERFLAGS_NEEDS_FULL_FB )
		{
			UpdateScreenEffectTexture();
		}

		DrawTranslucentRenderable( pRenderable, pEntities[iCurTranslucentEntity].m_InstanceData, 
			pEntities[iCurTranslucentEntity].m_TwoPass != 0, bShadowDepth );
		--iCurTranslucentEntity;
	}

	// Reset the blend state.
	render->SetBlend( 1 );
}


//-----------------------------------------------------------------------------
// Renders all translucent entities in the render list that ignore the Z buffer
//-----------------------------------------------------------------------------
void CRendering3dView::DrawNoZBufferTranslucentRenderables( void )
{
	VPROF( "CViewRender::DrawNoZBufferTranslucentRenderables" );

	if ( !m_pMainView->ShouldDrawEntities() || !r_drawtranslucentrenderables.GetBool() )
		return;

	bool bShadowDepth = (m_DrawFlags & DF_SHADOW_DEPTH_MAP ) != 0;

	// FIXME: This ignores Z. We don't need to sort it at all? Not sure about refraction here...
	// Could use fast path
	CClientRenderablesList::CEntry *pEntities = m_pRenderablesList->m_RenderGroups[RENDER_GROUP_TRANSLUCENT_IGNOREZ];
	int iCurTranslucentEntity = m_pRenderablesList->m_RenderGroupCounts[RENDER_GROUP_TRANSLUCENT_IGNOREZ] - 1;

	while( iCurTranslucentEntity >= 0 )
	{
		IClientRenderable *pRenderable = pEntities[iCurTranslucentEntity].m_pRenderable;
		int nRenderFlags = pRenderable->GetRenderFlags();
		if ( nRenderFlags & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB )
		{
			UpdateRefractTexture();
		}

		if ( nRenderFlags & ERENDERFLAGS_NEEDS_FULL_FB )
		{
			UpdateScreenEffectTexture();
		}

		DrawTranslucentRenderable( pRenderable, pEntities[iCurTranslucentEntity].m_InstanceData,
			pEntities[iCurTranslucentEntity].m_TwoPass != 0, bShadowDepth );
		--iCurTranslucentEntity;
	}

	// Reset the blend state.
	render->SetBlend( 1 );
}


static ConVar r_unlimitedrefract( "r_unlimitedrefract", "0" );

static void UpdateNecessaryRenderTargets( int nRenderFlags )
{
	if ( nRenderFlags )
	{
		CMatRenderContextPtr pRenderContext( materials );
		ITexture *rt = pRenderContext->GetRenderTarget();

		// supress refract update
		if (
			( nRenderFlags & ERENDERFLAGS_REFRACT_ONLY_ONCE_PER_FRAME ) &&
			( nRenderFlags & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB ) &&
			( gpGlobals->framecount == g_viewscene_refractUpdateFrame ) &&
			( r_unlimitedrefract.GetInt() == 0 ) )
		{
			nRenderFlags &= ~( ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB );
		}
		if ( rt )
		{
			if ( nRenderFlags & ERENDERFLAGS_NEEDS_FULL_FB )
			{
				UpdateScreenEffectTexture( 0, 0, 0, rt->GetActualWidth(), rt->GetActualHeight(), true );
			}
			else if ( nRenderFlags & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB )
			{
				UpdateRefractTexture(0, 0, rt->GetActualWidth(), rt->GetActualHeight());
			}
		}
		else
		{
			if ( nRenderFlags & ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB )
			{
				UpdateRefractTexture();
			}
		}

		pRenderContext.SafeRelease();
	}
}

//-----------------------------------------------------------------------------
// Renders all translucent world, entities, and detail objects in a particular set of leaves
//-----------------------------------------------------------------------------
ConVar cl_tlucfastpath( "cl_tlucfastpath", "1" );
extern ConVar cl_colorfastpath;

void CRendering3dView::DrawTranslucentRenderables( bool bInSkybox, bool bShadowDepth )
{
	const ClientWorldListInfo_t& info = *m_pWorldListInfo;

#ifdef PORTAL //if we're in the portal mod, we need to make a detour so we can render portal views using stencil areas
	if( ShouldDrawPortals() ) //no recursive stencil views during skybox rendering (although we might be drawing a skybox while already in a recursive stencil view)
	{
		int iDrawFlagsBackup = m_DrawFlags;

		if( g_pPortalRender->DrawPortalsUsingStencils( (CViewRender *)m_pMainView ) )// @MULTICORE (toml 8/10/2006): remove this hack cast
		{
			m_DrawFlags = iDrawFlagsBackup;

			//reset visibility
			unsigned int iVisFlags = 0;
			m_pMainView->SetupVis( *this, iVisFlags, m_pCustomVisibility );		

			//recreate drawlists (since I can't find an easy way to backup the originals)
			{
				SafeRelease( m_pWorldRenderList );
				SafeRelease( m_pWorldListInfo );
				BuildWorldRenderLists( ((m_DrawFlags & DF_DRAW_ENTITITES) != 0), m_pCustomVisibility ? m_pCustomVisibility->m_iForceViewLeaf : -1, false );

				AssertMsg( m_DrawFlags & DF_DRAW_ENTITITES, "It shouldn't be possible to get here if this wasn't set, needs special case investigation" );
			}

			if( r_depthoverlay.GetBool() )
			{
				CMatRenderContextPtr pRenderContext( materials );
				ITexture *pDepthTex = GetFullFrameDepthTexture();

				if ( pDepthTex )
				{
					IMaterial *pMaterial = materials->FindMaterial( "debug/showz", TEXTURE_GROUP_OTHER, true );
					IMaterialVar *BaseTextureVar = pMaterial->FindVar( "$basetexture", NULL, false );
					IMaterialVar *pDepthInAlpha = NULL;
					if( IsPC() )
					{
						pDepthInAlpha = pMaterial->FindVar( "$ALPHADEPTH", NULL, false );
						pDepthInAlpha->SetIntValue( 1 );
					}

					BaseTextureVar->SetTextureValue( pDepthTex );

					pRenderContext->OverrideDepthEnable( true, false ); //don't write to depth, or else we'll never see translucents
					pRenderContext->DrawScreenSpaceQuad( pMaterial );
					pRenderContext->OverrideDepthEnable( false, true );
				}
			}
		}
		else
		{
			//done recursing in, time to go back out and do translucents
			CMatRenderContextPtr pRenderContext( materials );		

			UpdateFullScreenDepthTexture();
		}
	}
#else
	{
		//opaques generally write depth, and translucents generally don't.
		//So immediately after opaques are done is the best time to snap off the depth buffer to a texture.
		switch ( g_CurrentViewID )
		{				 
		case VIEW_MAIN:
#ifdef _X360
		case VIEW_INTRO_CAMERA:
		case VIEW_INTRO_PLAYER:
#endif
			UpdateFullScreenDepthTexture();
			break;

		default:
			materials->GetRenderContext()->SetFullScreenDepthTextureValidityFlag( false );
			break;
		}
	}
#endif

	if ( !r_drawtranslucentworld.GetBool() )
	{
		DrawTranslucentRenderablesNoWorld( bInSkybox );
		return;
	}

	VPROF( "CViewRender::DrawTranslucentRenderables" );
	int iPrevLeaf = info.m_LeafCount - 1;
	int nDetailLeafCount = 0;
	LeafIndex_t *pDetailLeafList = (LeafIndex_t*)stackalloc( info.m_LeafCount * sizeof(LeafIndex_t) );

// 	bool bDrawUnderWater = (nFlags & DF_RENDER_UNDERWATER) != 0;
// 	bool bDrawAboveWater = (nFlags & DF_RENDER_ABOVEWATER) != 0;
// 	bool bDrawWater = (nFlags & DF_RENDER_WATER) != 0;
// 	bool bClipSkybox = (nFlags & DF_CLIP_SKYBOX ) != 0;
	unsigned long nEngineDrawFlags = BuildEngineDrawWorldListFlags( m_DrawFlags & ~DF_DRAWSKYBOX );

	DetailObjectSystem()->BeginTranslucentDetailRendering();

	if ( m_pMainView->ShouldDrawEntities() && r_drawtranslucentrenderables.GetBool() )
	{
		MDLCACHE_CRITICAL_SECTION();
		// Draw the particle singletons.
		DrawParticleSingletons( bInSkybox );

		int nTranslucentRenderableCount = m_pRenderablesList->m_RenderGroupCounts[RENDER_GROUP_TRANSLUCENT];
		CClientRenderablesList::CEntry *pEntities = m_pRenderablesList->m_RenderGroups[RENDER_GROUP_TRANSLUCENT];
		int iCurTranslucentEntity = nTranslucentRenderableCount - 1;

		int *pFastPathIndex = (int*)stackalloc( nTranslucentRenderableCount * sizeof( int ) );
		CUtlVector< ModelRenderSystemData_t > fastPathData( (ModelRenderSystemData_t *)stackalloc( nTranslucentRenderableCount * sizeof( ModelRenderSystemData_t ) ), nTranslucentRenderableCount );
		TranslucentInstanceRenderData_t *pRenderData = (TranslucentInstanceRenderData_t*)stackalloc( nTranslucentRenderableCount * sizeof( TranslucentInstanceRenderData_t ) );
		TranslucentTempData_t tempData;
		tempData.m_pColorMeshHandles = ( DataCacheHandle_t * )stackalloc( nTranslucentRenderableCount * sizeof( DataCacheHandle_t ) );
		bool bDoFastPath = cl_tlucfastpath.GetBool();
		bool bColorizeFastPath = cl_colorfastpath.GetBool();
		IMaterial *pFastPathColorMaterial = g_pModelRenderSystem->GetFastPathColorMaterial();
		if ( bDoFastPath )
		{
			for ( int i = 0; i < nTranslucentRenderableCount; ++i )
			{
				Assert( pEntities[i].m_pRenderable );
				IClientRenderable *pRenderable = pEntities[i].m_pRenderable;
				IClientModelRenderable *pModelRenderable = pRenderable->GetClientModelRenderable();
				if ( pModelRenderable )
				{
					int j = fastPathData.AddToTail( );
					ModelRenderSystemData_t &data = fastPathData[j];
					data.m_pRenderable = pRenderable;
					data.m_pModelRenderable = pModelRenderable;
					data.m_InstanceData = pEntities[i].m_InstanceData;
					pFastPathIndex[i] = j;
				}
				else
				{
					pFastPathIndex[i] = -1;
				}
			}

			g_pModelRenderSystem->ComputeTranslucentRenderData( fastPathData.Base(), fastPathData.Count(), nTranslucentRenderableCount, pRenderData, &tempData );
		}

		bool bRenderingWaterRenderTargets = ( m_DrawFlags & ( DF_RENDER_REFRACTION | DF_RENDER_REFLECTION ) ) ? true : false;

		while( iCurTranslucentEntity >= 0 )
		{
			// Seek the current leaf up to our current translucent-entity leaf.
			int iThisLeaf = pEntities[iCurTranslucentEntity].m_iWorldListInfoLeaf;

			// First draw the translucent parts of the world up to and including those in this leaf
			DrawTranslucentWorldAndDetailPropsInLeaves( iPrevLeaf, iThisLeaf, nEngineDrawFlags, nDetailLeafCount, pDetailLeafList, bShadowDepth );

			// We're traversing the leaf list backwards to get the appropriate sort ordering (back to front)
			iPrevLeaf = iThisLeaf - 1;

			// Draw all the translucent entities with this leaf.			    
			int nLeaf = info.m_pLeafDataList[iThisLeaf].leafIndex;

			bool bDrawDetailProps = ClientLeafSystem()->ShouldDrawDetailObjectsInLeaf( nLeaf, m_pMainView->BuildWorldListsNumber() );
			if ( bDrawDetailProps )
			{
				// Draw detail props up to but not including this leaf
				Assert( nDetailLeafCount > 0 ); 
				--nDetailLeafCount;
				Assert( pDetailLeafList[nDetailLeafCount] == nLeaf );
				DetailObjectSystem()->RenderTranslucentDetailObjects( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nDetailLeafCount, pDetailLeafList );

				// Draw translucent renderables in the leaf interspersed with detail props
				for( ;pEntities[iCurTranslucentEntity].m_iWorldListInfoLeaf == iThisLeaf && iCurTranslucentEntity >= 0; --iCurTranslucentEntity )
				{
					IClientRenderable *pRenderable = pEntities[iCurTranslucentEntity].m_pRenderable;

					// Draw any detail props in this leaf that's farther than the entity
					const Vector &vecRenderOrigin = pRenderable->GetRenderOrigin();
					DetailObjectSystem()->RenderTranslucentDetailObjectsInLeaf( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nLeaf, &vecRenderOrigin );

					int nRenderFlags = pRenderable->GetRenderFlags();
					
					if ( ( nRenderFlags & ( ERENDERFLAGS_NEEDS_FULL_FB | ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB ) ) && !bShadowDepth )
					{
						if( bRenderingWaterRenderTargets )
						{
							continue;
						}

						UpdateNecessaryRenderTargets( nRenderFlags );
					}

					// Then draw the translucent renderable
					if ( bDoFastPath && pFastPathIndex[iCurTranslucentEntity] >= 0 )
					{
						if ( bColorizeFastPath )
						{
							g_pStudioRender->ForcedMaterialOverride( pFastPathColorMaterial );
						}
						TranslucentInstanceRenderData_t &renderData = pRenderData[ pFastPathIndex[iCurTranslucentEntity] ]; 
						if ( !renderData.m_pModelInfo )
						{
							continue; // there was an error with this model
						}
						int nDrawFlags = pEntities[iCurTranslucentEntity].m_TwoPass ? STUDIORENDER_DRAW_TRANSLUCENT_ONLY : STUDIORENDER_DRAW_ENTIRE_MODEL;
						g_pStudioRender->DrawModelArray( *renderData.m_pModelInfo, 1, renderData.m_pInstanceData, sizeof(StudioArrayInstanceData_t), nDrawFlags );
						g_pStudioRender->ForcedMaterialOverride( NULL );
					}
					else
					{
						DrawTranslucentRenderable( pRenderable, pEntities[iCurTranslucentEntity].m_InstanceData,
							(pEntities[iCurTranslucentEntity].m_TwoPass != 0), bShadowDepth );
					}
				}

				// Draw all remaining props in this leaf
				DetailObjectSystem()->RenderTranslucentDetailObjectsInLeaf( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nLeaf, NULL );
			}
			else
			{
				// Draw queued up detail props (we know that the list of detail leaves won't include this leaf, since ShouldDrawDetailObjectsInLeaf is false)
				// Therefore no fixup on nDetailLeafCount is required as in the above section
				DetailObjectSystem()->RenderTranslucentDetailObjects( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nDetailLeafCount, pDetailLeafList );

				for( ;pEntities[iCurTranslucentEntity].m_iWorldListInfoLeaf == iThisLeaf && iCurTranslucentEntity >= 0; --iCurTranslucentEntity )
				{
					IClientRenderable *pRenderable = pEntities[iCurTranslucentEntity].m_pRenderable;

					int nRenderFlags = pRenderable->GetRenderFlags();

					if ( ( nRenderFlags & ( ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB | ERENDERFLAGS_NEEDS_FULL_FB ) ) && !bShadowDepth )
					{
						if( bRenderingWaterRenderTargets )
						{
							continue;
						}
						UpdateNecessaryRenderTargets( nRenderFlags );
					}

					if ( bDoFastPath && pFastPathIndex[iCurTranslucentEntity] >= 0 )
					{
						if ( bColorizeFastPath )
						{
							g_pStudioRender->ForcedMaterialOverride( pFastPathColorMaterial );
						}
						TranslucentInstanceRenderData_t &renderData = pRenderData[ pFastPathIndex[iCurTranslucentEntity] ]; 
						if ( !renderData.m_pModelInfo )
						{
							continue; // there was an error with this model
						}
						int nDrawFlags = pEntities[iCurTranslucentEntity].m_TwoPass ? STUDIORENDER_DRAW_TRANSLUCENT_ONLY : STUDIORENDER_DRAW_ENTIRE_MODEL;
						g_pStudioRender->DrawModelArray( *renderData.m_pModelInfo, 1, renderData.m_pInstanceData, sizeof(StudioArrayInstanceData_t), nDrawFlags );
						g_pStudioRender->ForcedMaterialOverride( NULL );
					}
					else
					{
						DrawTranslucentRenderable( pRenderable, pEntities[iCurTranslucentEntity].m_InstanceData,
							(pEntities[iCurTranslucentEntity].m_TwoPass != 0), bShadowDepth );
					}
				}
			}

			nDetailLeafCount = 0;
		}

		if ( bDoFastPath )
		{
			g_pModelRenderSystem->CleanupTranslucentTempData( &tempData );
		}
	}

	// Draw the rest of the surfaces in world leaves
	DrawTranslucentWorldAndDetailPropsInLeaves( iPrevLeaf, 0, nEngineDrawFlags, nDetailLeafCount, pDetailLeafList, bShadowDepth );

	// Draw any queued-up detail props from previously visited leaves
	DetailObjectSystem()->RenderTranslucentDetailObjects( m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), CurrentViewForward(), CurrentViewRight(), CurrentViewUp(), nDetailLeafCount, pDetailLeafList );

	// Reset the blend state.
	render->SetBlend( 1 );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CRendering3dView::EnableWorldFog( int nFogVolumeID )
{
	VPROF("CViewRender::EnableWorldFog");
	CMatRenderContextPtr pRenderContext( materials );

	fogparams_t *pFogParams = NULL;
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if ( pbp )
	{
		pFogParams = pbp->GetFogParams();
	}

	if ( nFogVolumeID != -1 )
	{
		render->SetFogVolumeState( nFogVolumeID, true );
		// L4D2 also called IVRenderView::SetWaterFogNearFar here, which pushed this fog volume's
		// $fogstart/$fogend into IMatRenderContext::FogStartWater/FogEndWater; 2019 dropped both. The pair is
		// published as VECTOR_RENDERPARM_L4D2_WATER_FOG_RANGE where the water material is known
		// (CViewRender::DetermineWaterRenderInfo).
	}

	if( GetFogEnable( pFogParams ) )
	{
		float fogColor[3];
		GetFogColor( pFogParams, fogColor );
		pRenderContext->FogMode( MATERIAL_FOG_LINEAR );
		pRenderContext->FogColor3fv( fogColor );
		pRenderContext->FogStart( GetFogStart( pFogParams ) );
		pRenderContext->FogEnd( GetFogEnd( pFogParams ) );
		pRenderContext->FogMaxDensity( GetFogMaxDensity( pFogParams ) );
		pRenderContext->SetFloatRenderingParameter( FLOAT_RENDERPARM_L4D2_2D_SKYBOX_FOG_FACTOR, Get2DSkyboxFogFactor( pFogParams ) );
	}
	else
	{
		pRenderContext->FogMode( MATERIAL_FOG_NONE );
	}
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
int CRendering3dView::GetDrawFlags()
{
	return m_DrawFlags;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CRendering3dView::SetFogVolumeState( const VisibleFogVolumeInfo_t &fogInfo, bool bUseHeightFog )
{
	render->SetFogVolumeState( fogInfo.m_nVisibleFogVolume, bUseHeightFog );

#ifdef PORTAL

	//the idea behind fog shifting is this...
	//Normal fog simulates the effect of countless tiny particles between your viewpoint and whatever geometry is rendering.
	//But, when rendering to a portal view, there's a large space between the virtual camera and the portal exit surface.
	//This space isn't supposed to exist, and therefore has none of the tiny particles that make up fog.
	//So, we have to shift fog start/end out to align the distances with the portal exit surface instead of the virtual camera to eliminate fog simulation in the non-space
	if( g_pPortalRender->GetViewRecursionLevel() == 0 )
		return; //rendering one of the primary views, do nothing

	g_pPortalRender->ShiftFogForExitPortalView();

#endif //#ifdef PORTAL
}


//-----------------------------------------------------------------------------
// Standard 3d skybox view
//-----------------------------------------------------------------------------
SkyboxVisibility_t CSkyboxView::ComputeSkyboxVisibility()
{
	return engine->IsSkyboxVisibleFromPoint( origin );
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CSkyboxView::GetSkyboxFogEnable()
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if( !pbp )
	{
		return false;
	}
	CPlayerLocalData	*local		= &pbp->m_Local;

	if( fog_override.GetInt() )
	{
		if( fog_enableskybox.GetInt() )
		{
			return true;
		}
		else
		{
			return false;
		}
	}
	else
	{
		return !!local->m_skybox3d.fog.enable;
	}
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CSkyboxView::Enable3dSkyboxFog( void )
{
	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();
	if( !pbp )
	{
		return;
	}
	CPlayerLocalData	*local		= &pbp->m_Local;
	fogparams_t *pWorldFogParams = pbp->GetFogParams();
	
	CMatRenderContextPtr pRenderContext( materials );

	if( GetSkyboxFogEnable() )
	{
		float fogColor[3];
		GetSkyboxFogColor( fogColor );
		float scale = 1.0f;
		if ( local->m_skybox3d.scale > 0.0f )
		{
			scale = 1.0f / local->m_skybox3d.scale;
		}
		pRenderContext->FogMode( MATERIAL_FOG_LINEAR );
		pRenderContext->FogColor3fv( fogColor );
		pRenderContext->FogStart( GetSkyboxFogStart() * scale );
		pRenderContext->FogEnd( GetSkyboxFogEnd() * scale );
		pRenderContext->FogMaxDensity( GetSkyboxFogMaxDensity() );
		pRenderContext->SetFloatRenderingParameter( FLOAT_RENDERPARM_L4D2_2D_SKYBOX_FOG_FACTOR, Get2DSkyboxFogFactor( pWorldFogParams ) );
	}
	else
	{
		pRenderContext->FogMode( MATERIAL_FOG_NONE );
	}
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
sky3dparams_t *CSkyboxView::PreRender3dSkyboxWorld( SkyboxVisibility_t nSkyboxVisible )
{
	if ( ( nSkyboxVisible != SKYBOX_3DSKYBOX_VISIBLE ) && r_3dsky.GetInt() != 2 )
		return NULL;

	// render the 3D skybox
	if ( !r_3dsky.GetInt() )
		return NULL;

	C_BasePlayer *pbp = C_BasePlayer::GetLocalPlayer();

	// No local player object yet...
	if ( !pbp )
		return NULL;

	CPlayerLocalData* local = &pbp->m_Local;
	if ( local->m_skybox3d.area == 255 )
		return NULL;

	return &local->m_skybox3d;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
static float GetWorldFogEnd()
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
	Assert( localPlayer );
	if ( localPlayer )
	{
		fogparams_t *pFogParams = localPlayer->GetFogParams();
		return GetFogEnd( pFogParams );
	}
	return 0.0f;
}

static ConVar r_clip3Dskyboxneartoworldfar( "r_clip3Dskyboxneartoworldfar", "-1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "-1: do whatever the sky_camera clip_3D_skybox_near_to_world_far says, 0: force no clip, 1: force clip" );
static ConVar r_clip3Dskyboxneartoworldfarfudge( "r_clip3Dskyboxneartoworldfarfudge", "0.0", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "offset to pull the near clip plane in for the 3dskybox when using r_clip3Dskyboxneartoworldfar.  This ensures that there is some overlap between the 3dskybox and the world,  PROFIT!" );

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CSkyboxView::DrawInternal( view_id_t iSkyBoxViewID, bool bInvokePreAndPostRender, ITexture *pRenderTarget )
{
	unsigned char **areabits = render->GetAreaBits();
	unsigned char *savebits;
	unsigned char tmpbits[ 32 ];
	savebits = *areabits;
	memset( tmpbits, 0, sizeof(tmpbits) );

	// set the sky area bit
	tmpbits[m_pSky3dParams->area>>3] |= 1 << (m_pSky3dParams->area&7);

	*areabits = tmpbits;

	// if you can get really close to the skybox geometry it's possible that you'll be able to clip into it
	// with this near plane.  If so, move it in a bit.  It's at 2.0 to give us more precision.  That means you 
	// need to keep the eye position at least 2 * scale away from the geometry in the skybox
	zNear = 2.0f;
	zFar = MAX_TRACE_LENGTH;

	// Tweak the zNear for the 3d skybox based on what the zFar is for the world so that we don't doubly render things that are both in the 3d skybox and the world.
	if ( m_pSky3dParams->scale > 0.0f )
	{
		bool bDoClip = m_pSky3dParams->bClip3DSkyBoxNearToWorldFar;
		// Override the map setting for whether or not to clip via r_clip3Dskyboxneartoworldfar
		switch( r_clip3Dskyboxneartoworldfar.GetInt() )
		{
		case 0:
			bDoClip = false;
			break;
		case 1:
			bDoClip = true;
			break;
		default:
			break;
		}
		if ( bDoClip )
		{
			float flWorldSpaceOffset = m_pSky3dParams->flClip3DSkyBoxNearToWorldFarOffset;
			flWorldSpaceOffset += r_clip3Dskyboxneartoworldfarfudge.GetFloat();
			// Use the far plane in the world to deduce a near plane in 3d skybox space.
			float flSkyboxZNearFromWorldFogZFar = ( 1.0f / m_pSky3dParams->scale ) * ( GetWorldFogEnd() + flWorldSpaceOffset );
			zNear = MAX( flSkyboxZNearFromWorldFogZFar, zNear );
		}
	}

	// scale origin by sky scale
	if ( m_pSky3dParams->scale > 0 )
	{
		float scale = 1.0f / m_pSky3dParams->scale;
		VectorScale( origin, scale, origin );
	}
	Enable3dSkyboxFog();
	VectorAdd( origin, m_pSky3dParams->origin, origin );

	// BUGBUG: Fix this!!!  We shouldn't need to call setup vis for the sky if we're connecting
	// the areas.  We'd have to mark all the clusters in the skybox area in the PVS of any 
	// cluster with sky.  Then we could just connect the areas to do our vis.
	//m_bOverrideVisOrigin could hose us here, so call direct
	render->ViewSetupVis( false, 1, &m_pSky3dParams->origin.Get() );
	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "3D skybox" );
	render->Push3DView( pRenderContext, (*this), m_ClearFlags, pRenderTarget, GetFrustum() );

	// Store off view origin and angles
	SetupCurrentView( origin, angles, iSkyBoxViewID );

#if defined( _X360 )
	CMatRenderContextPtr pRenderContext( materials );
	{
		PIXEVENT( pRenderContext, "PushGPR CSkyboxView::DrawInternal" );
		pRenderContext->PushVertexShaderGPRAllocation( 32 );
	}
	pRenderContext.SafeRelease();
#endif

	// Invoke pre-render methods
	if ( bInvokePreAndPostRender )
	{
		IGameSystem::PreRenderAllSystems();
	}

	CShadowMapReceiverScope shadowScope( *this, SHADOWMAP_VIEW_SKY3D );
	// Shadow traversal changed visibility as well as global decal/overlay lists.
	if ( ShadowMapsDX12_PacketsActive() )
		render->ViewSetupVis( false, 1, &m_pSky3dParams->origin.Get() );

	render->BeginUpdateLightmaps();
	BuildWorldRenderLists( true, -1, true );
	BuildRenderableRenderLists( iSkyBoxViewID );
	render->EndUpdateLightmaps();


	// The lighting packet is already active; no caster traversal may follow the sky receiver list build.
	if ( shadowScope.CanDraw() )
	{
		DrawWorld( 0.0f );

		// Iterate over all leaves and render objects in those leaves
		DrawOpaqueRenderables( false );

		// Iterate over all leaves and render objects in those leaves
		DrawTranslucentRenderables( true, false );
		DrawNoZBufferTranslucentRenderables();
	}
	shadowScope.Finish();

	m_pMainView->DisableFog();

	CGlowOverlay::UpdateSkyOverlays( zFar, m_bCacheFullSceneState );

	PixelVisibility_EndCurrentView();

	// restore old area bits
	*areabits = savebits;

	// Invoke post-render methods
	if( bInvokePreAndPostRender )
	{
		IGameSystem::PostRenderAllSystems();
		FinishCurrentView();
	}

	// FIXME: Workaround to 3d skybox not depth-of-fielding properly. The real fix is for the 3d skybox dest alpha depth values
	// to be biased. Currently all I do is clear alpha to 1 after the 3D skybox path. This avoids the skybox being unblurred.
	if( IsDepthOfFieldEnabled() )
	{
		// draw a fullscreen quad setting destalpha to 1

		IMaterial *pMat = materials->FindMaterial( "dev/clearalpha", TEXTURE_GROUP_OTHER, true );
		if ( pMat != NULL )
		{
			int nWidth = 0;
			int nHeight = 0;
			int nDummy = 0;
			pRenderContext->GetViewport( nDummy, nDummy, nWidth, nHeight );

			pRenderContext->DrawScreenSpaceRectangle(
				pMat,
				0, 0, nWidth, nHeight,
				0, 0, nWidth-1, nHeight-1,
				nWidth, nHeight, NULL /*GetClientWorldEntity()->GetClientRenderable()*/ );
		}
	}

	render->PopView( pRenderContext, GetFrustum() );

#if defined( _X360 )
	pRenderContext.GetFrom( materials );
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CSkyboxView::Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, bool bDeferred )
{
	BaseClass::Setup( view );

	// The skybox might not be visible from here
	*pSkyboxVisible = ComputeSkyboxVisibility();
	m_pSky3dParams = PreRender3dSkyboxWorld( *pSkyboxVisible );

	if ( !m_pSky3dParams )
	{
		return false;
	}

	// move in the near plane to account for smaller collision deltas in scaled skyboxes
	if ( m_pSky3dParams->scale > 1 )
	{
		// note: In testing it appears that we only need to move the near plane in a little bit to solve
		// the problems we have.  Clamp this to a scale of 4 so it is less likely to cause precision problems
		float flScale = clamp( m_pSky3dParams->scale.Get(), 1, 4 );
		zNear = view.zNear / flScale;
	}
	if ( bDeferred )
	{
		// Main clear/fog behaviour stays with the main view. The visibility mask admits only depth-clear pixels;
		// they are already a cleared sky depth surface, so Push3DView must not clear the main depth/stencil.
		m_ClearFlags = 0;
	}
	else
	{
		// At this point, we've cleared everything we need to clear
		// The next path will need to clear depth, though.
		m_ClearFlags = *pClearFlags;
		*pClearFlags &= ~( VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH | VIEW_CLEAR_STENCIL | VIEW_CLEAR_FULL_TARGET );
		*pClearFlags |= VIEW_CLEAR_DEPTH; // Need to clear depth after rednering the skybox
	}

	m_DrawFlags = DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER | DF_RENDER_WATER;
	if( r_skybox.GetBool() )
	{
		m_DrawFlags |= DF_DRAWSKYBOX;
	}

	return true;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CSkyboxView::Draw()
{
	VPROF_BUDGET( "CViewRender::Draw3dSkyboxworld", "3D Skybox" );

	DrawInternal();
}

bool CViewRender::DrawDeferredSkybox()
{
	CRendering3dView *pSkybox = m_pDeferredSkybox;
	if ( !pSkybox )
		return false;
	m_pDeferredSkybox = NULL;
	CMatRenderContextPtr context( materials );
	IMatRenderContextDX12 *native = SceneDX12_Context( context );
	Assert( native );
	SceneDX12_BeginSkybox( context, native );
	AddViewToScene( pSkybox );
	SceneDX12_EndSkybox( context, native );
	return true;
}

void CShadowMapRopeFootprint::Reset( const float *clip, int size )
{
	memcpy( m_Matrix, clip, sizeof( m_Matrix ) );
	m_Footprint.Reset( m_Matrix, size );
	m_HasConservative.store( false, std::memory_order_release );
	m_Complete.store( true, std::memory_order_release );
}
void CShadowMapRopeFootprint::BeginQueued()
{
	m_Complete.store( false, std::memory_order_release );
}
ShadowMapDepthFootprint_t *CShadowMapRopeFootprint::BeginReplay()
{
	m_Complete.store( false, std::memory_order_release );
	return &m_Footprint;
}
void CShadowMapRopeFootprint::EndReplay()
{
	m_Complete.store( true, std::memory_order_release );
}
bool CShadowMapRopeFootprint::IsComplete() const
{
	return m_Complete.load( std::memory_order_acquire );
}
bool CShadowMapRopeFootprint::CanReset()
{
	// The pool owns one reference. Existing queue/cached readers own every other
	// reference; only the main thread can acquire new ones after this check.
	const int references = AddRef(); Release();
	return references == 2;
}
void CShadowMapRopeFootprint::AddConservativeBounds( const Vector &mins, const Vector &maxs )
{
	ShadowMapDepthFootprint_t clip;
	clip.Reset( m_Matrix, m_Footprint.size );
	if ( m_HasConservative.load( std::memory_order_relaxed ) )
	{
		clip.x0 = m_ConservativeX0; clip.y0 = m_ConservativeY0; clip.x1 = m_ConservativeX1; clip.y1 = m_ConservativeY1;
		clip.full = m_ConservativeFull; clip.reasons = m_ConservativeReasons;
	}
	clip.AddBounds( mins, maxs );
	m_ConservativeX0 = clip.x0; m_ConservativeY0 = clip.y0; m_ConservativeX1 = clip.x1; m_ConservativeY1 = clip.y1;
	m_ConservativeFull = clip.full; m_ConservativeReasons = clip.reasons;
	m_HasConservative.store( true, std::memory_order_release );
}
bool CShadowMapRopeFootprint::CopyConservative( int &x0, int &y0, int &x1, int &y1, bool &full, uint32 &reasons ) const
{
	if ( !m_HasConservative.load( std::memory_order_acquire ) ) return false;
	x0 = m_ConservativeX0; y0 = m_ConservativeY0; x1 = m_ConservativeX1; y1 = m_ConservativeY1;
	full = m_ConservativeFull; reasons = m_ConservativeReasons;
	return true;
}

void ShadowMapDepthMask_t::Include( int size, int left, int top, int right, int bottom )
{
	if ( left >= right || top >= bottom ) return;
	Assert( size % kSide == 0 );
	const int cell = size / kSide;
	const int first = left / cell, end = ( right - 1 ) / cell + 1;
	const uint16 span = uint16( ( 1u << end ) - ( 1u << first ) );
	const int last = ( bottom - 1 ) / cell;
	for ( int row = top / cell; row <= last; ++row )
		rows[row] |= span;
}

void ShadowMapDepthFootprint_t::Include( const ShadowMapDepthFootprint_t &projected )
{
	if ( projected.full )
	{
		SetFull( projected.reasons );
		return;
	}
	x0 = MIN( x0, projected.x0 ); x1 = MAX( x1, projected.x1 );
	y0 = MIN( y0, projected.y0 ); y1 = MAX( y1, projected.y1 );
	if ( mask ) mask->Include( size, projected.x0, projected.y0, projected.x1, projected.y1 );
}

void ShadowMapDepthFootprint_t::Reset( const float *clip, int chartSize )
{
	matrix = clip; size = chartSize; x0 = y0 = size; x1 = y1 = 0; full = false; reasons = 0;
	mask = nullptr;
}
void ShadowMapDepthFootprint_t::SetFull( uint32 reason )
{
	full = true; reasons |= reason; x0 = y0 = 0; x1 = y1 = size;
	if ( mask ) memset( mask->rows, 0xff, sizeof( mask->rows ) );
}
static bool FootprintHomogeneous( const float *matrix, const Vector &point, float out[4] )
{
	if ( !point.IsValid() ) return false;
	out[0] = matrix[0] * point.x + matrix[1] * point.y + matrix[2] * point.z + matrix[3];
	out[1] = matrix[4] * point.x + matrix[5] * point.y + matrix[6] * point.z + matrix[7];
	out[2] = matrix[8] * point.x + matrix[9] * point.y + matrix[10] * point.z + matrix[11];
	out[3] = matrix[12] * point.x + matrix[13] * point.y + matrix[14] * point.z + matrix[15];
	return ShadowMap_IsFiniteFloat( out[0] ) && ShadowMap_IsFiniteFloat( out[1] ) &&
		ShadowMap_IsFiniteFloat( out[2] ) && ShadowMap_IsFiniteFloat( out[3] );
}
static void IncludeClipPoint( ShadowMapDepthFootprint_t &footprint, float cx, float cy, float w )
{
	if ( footprint.full ) return;
	const float px = ( cx / w * 0.5f + 0.5f ) * footprint.size, py = ( 0.5f - cy / w * 0.5f ) * footprint.size;
	if ( !ShadowMap_IsFiniteFloat( px ) || !ShadowMap_IsFiniteFloat( py ) ) { footprint.SetFull( SHADOWMAP_FOOTPRINT_NONFINITE ); return; }
	footprint.x0 = MIN( footprint.x0, int( floorf( clamp( px - 2.0f, 0.0f, float( footprint.size ) ) ) ) );
	footprint.y0 = MIN( footprint.y0, int( floorf( clamp( py - 2.0f, 0.0f, float( footprint.size ) ) ) ) );
	footprint.x1 = MAX( footprint.x1, int( ceilf( clamp( px + 2.0f, 0.0f, float( footprint.size ) ) ) ) );
	footprint.y1 = MAX( footprint.y1, int( ceilf( clamp( py + 2.0f, 0.0f, float( footprint.size ) ) ) ) );
}
// Points with w at or below this are behind the light's near plane and are not projected.
static const float kFootprintNearW = 1.0e-4f;
static void IncludeClippedSegment( ShadowMapDepthFootprint_t &footprint, const float a[4], const float b[4] )
{
	if ( footprint.full ) return;
	const bool frontA = a[3] > kFootprintNearW, frontB = b[3] > kFootprintNearW;
	if ( frontA && frontB )
	{
		IncludeClipPoint( footprint, a[0], a[1], a[3] );
		IncludeClipPoint( footprint, b[0], b[1], b[3] );
		return;
	}
	if ( !frontA && !frontB ) return;
	const float t = ( kFootprintNearW - a[3] ) / ( b[3] - a[3] );
	float c[4];
	for ( int i = 0; i < 4; ++i ) c[i] = a[i] + ( b[i] - a[i] ) * t;
	IncludeClipPoint( footprint, c[0], c[1], kFootprintNearW );
	if ( frontA ) IncludeClipPoint( footprint, a[0], a[1], a[3] );
	else IncludeClipPoint( footprint, b[0], b[1], b[3] );
}
void ShadowMapDepthFootprint_t::AddPoint( const Vector &point )
{
	if ( full ) return;
	float c[4];
	if ( !FootprintHomogeneous( matrix, point, c ) ) { SetFull( SHADOWMAP_FOOTPRINT_NONFINITE ); return; }
	// A lone vertex has no edge to clip. Callers with connectivity use AddTriangle/AddBounds.
	if ( c[3] <= 0 ) { SetFull( SHADOWMAP_FOOTPRINT_W_NONPOSITIVE ); return; }
	IncludeClipPoint( *this, c[0], c[1], c[3] );
	if ( mask ) mask->Include( size, x0, y0, x1, y1 );
}
void ShadowMapDepthFootprint_t::AddBounds( const Vector &mins, const Vector &maxs )
{
	if ( full ) return;
	if ( mask )
	{
		ShadowMapDepthFootprint_t projected;
		projected.Reset( matrix, size );
		projected.AddBounds( mins, maxs );
		Include( projected );
		return;
	}
	if ( !mins.IsValid() || !maxs.IsValid() ) { SetFull( SHADOWMAP_FOOTPRINT_NONFINITE ); return; }
	if ( mins.x > maxs.x || mins.y > maxs.y || mins.z > maxs.z ) { SetFull( SHADOWMAP_FOOTPRINT_INVALID_BOUNDS ); return; }
	float corner[8][4];
	for ( int i = 0; i < 8; ++i )
	{
		if ( !FootprintHomogeneous( matrix, Vector( i & 1 ? maxs.x : mins.x, i & 2 ? maxs.y : mins.y, i & 4 ? maxs.z : mins.z ), corner[i] ) )
		{
			SetFull( SHADOWMAP_FOOTPRINT_NONFINITE );
			return;
		}
	}
	// An unclipped box reaches its projected extrema at its corners. Visit eight vertices once and round only the
	// final extrema. Keep the edge clipper for near-plane crossings.
	float minX = FLT_MAX, minY = FLT_MAX, maxX = -FLT_MAX, maxY = -FLT_MAX;
	int i = 0;
	for ( ; i < ARRAYSIZE( corner ); ++i )
	{
		const float *p = corner[i];
		if ( p[3] <= kFootprintNearW )
			break;
		const float px = ( p[0] / p[3] * 0.5f + 0.5f ) * size;
		const float py = ( 0.5f - p[1] / p[3] * 0.5f ) * size;
		if ( !ShadowMap_IsFiniteFloat( px ) || !ShadowMap_IsFiniteFloat( py ) )
		{
			SetFull( SHADOWMAP_FOOTPRINT_NONFINITE );
			return;
		}
		minX = MIN( minX, px );
		minY = MIN( minY, py );
		maxX = MAX( maxX, px );
		maxY = MAX( maxY, py );
	}
	if ( i == ARRAYSIZE( corner ) )
	{
		x0 = MIN( x0, int( floorf( clamp( minX - 2.0f, 0.0f, float( size ) ) ) ) );
		y0 = MIN( y0, int( floorf( clamp( minY - 2.0f, 0.0f, float( size ) ) ) ) );
		x1 = MAX( x1, int( ceilf( clamp( maxX + 2.0f, 0.0f, float( size ) ) ) ) );
		y1 = MAX( y1, int( ceilf( clamp( maxY + 2.0f, 0.0f, float( size ) ) ) ) );
		return;
	}
	static const int edges[12][2] = { {0,1},{0,2},{0,4},{1,3},{1,5},{2,3},{2,6},{3,7},{4,5},{4,6},{5,7},{6,7} };
	for ( int e = 0; e < 12 && !full; ++e )
		IncludeClippedSegment( *this, corner[edges[e][0]], corner[edges[e][1]] );
}
void ShadowMapDepthFootprint_t::AddTriangle( const Vector &a, const Vector &b, const Vector &c )
{
	if ( full ) return;
	if ( mask )
	{
		ShadowMapDepthFootprint_t projected;
		projected.Reset( matrix, size );
		projected.AddTriangle( a, b, c );
		Include( projected );
		return;
	}
	float ca[4], cb[4], cc[4];
	if ( !FootprintHomogeneous( matrix, a, ca ) || !FootprintHomogeneous( matrix, b, cb ) || !FootprintHomogeneous( matrix, c, cc ) )
	{
		SetFull( SHADOWMAP_FOOTPRINT_NONFINITE );
		return;
	}
	IncludeClippedSegment( *this, ca, cb );
	IncludeClippedSegment( *this, cb, cc );
	IncludeClippedSegment( *this, cc, ca );
}
void ShadowMapDepthFootprint_t::AddQuad( const Vector v[4] )
{
	AddTriangle( v[0], v[1], v[2] );
	AddTriangle( v[0], v[2], v[3] );
}

static ConVar r_shadowmap_moc( "r_shadowmap_moc", "1", FCVAR_NONE,
	"Cull immutable props against the current local or sun chart's opaque world depth" );

static ConVar r_shadowmap_cpu_batch( "r_shadowmap_cpu_batch", "1", FCVAR_NONE,
	"Batch certified rigid studio casters on the client and reuse their root poses across shadow views" );
static ConVar r_shadowmap_caster_reuse( "r_shadowmap_caster_reuse", "1", FCVAR_NONE,
	"Replay completed rigid caster captures when client batching is off" );

struct ShadowStudioPose_t
{
	int frame = -1;
	uint32 serial;
	uint64 revision, registration;
	const model_t *model;
	studiohwdata_t *hardware;
	Vector origin;
	QAngle angles;
	int finestLOD;
	matrix3x4a_t root;

	// The legacy path only replays a completed capture of the same LOD, body, skin and opaque material state.
	uint64 replayKey;
	IMaterial *replayMaterial;
	int replayLOD, replayBody, replaySkin;
	bool replayTwoSided, replayNoDraw;
};

// Client view producer only. Cache collisions redo preparation; no slot owns or extends an entity/model lifetime.
class CShadowStudioPoseCache
{
public:
	void Invalidate()
	{
		for ( auto &pose : m_Poses ) pose.frame = -1;
	}

	ShadowStudioPose_t &Get( const C_BaseEntity &entity, const model_t *model, studiohwdata_t *hardware,
		const Vector &origin, const QAngle &angles )
	{
		const uint32 serial = entity.GetRefEHandle().ToInt();
		ShadowStudioPose_t &pose = m_Poses[serial & ( kPoseSlots - 1 )];
		const uint64 revision = entity.GetShadowDepthRevision();
		const uint64 registration = entity.GetShadowDepthRegistrationRevision();
		const int frame = gpGlobals->framecount;
		if ( pose.frame != frame || pose.serial != serial || pose.model != model || pose.hardware != hardware ||
			pose.revision != revision || pose.registration != registration || pose.origin != origin || pose.angles != angles )
		{
			pose.frame = frame;
			pose.serial = serial;
			pose.model = model;
			pose.hardware = hardware;
			pose.origin = origin;
			pose.angles = angles;
			pose.revision = revision;
			pose.registration = registration;
			pose.finestLOD = MAX_NUM_LODS;
			pose.replayKey = 0;
		}
		return pose;
	}

	uint64 NextReplayKey() { return ++m_LastReplayKey; }

private:
	static constexpr int kPoseSlots = 2048;
	ShadowStudioPose_t m_Poses[kPoseSlots];
	uint64 m_LastReplayKey = 0;
};

class CShadowStudioDrawRun
{
public:
	CShadowStudioDrawRun( const ShadowMapDepthScene_t &scene, IMatRenderContext &context, CShadowStudioPoseCache &poses )
		: m_Scene( scene ), m_Context( context ), m_Poses( poses )
	{
		static ConVarRef lod( "r_lod" ), entity( "r_entity" ), stats( "r_drawmodelstatsoverlay" );
		static ConVarRef wireframe( "mat_wireframe" ), sequenceDebug( "r_sequence_debug" );
		static ConVarRef physicsLighting( "r_PhysPropStaticLighting" ), studioSkin( "r_skin" );
		const bool eligible = scene.instanceCasters && !ShadowMapsDX12_InViewModelDepthView() && !g_bTextMode &&
			r_drawothermodels.GetInt() == 1 && !vcollide_wireframe.GetBool() && !wireframe.GetInt() &&
			!stats.GetInt() && entity.GetInt() == -1 && !sequenceDebug.GetInt();
		m_Batch = eligible && r_shadowmap_cpu_batch.GetBool();
		m_Replay = eligible && !m_Batch && r_shadowmap_caster_reuse.GetBool() && !studioSkin.GetInt();
		m_ForcedLOD = lod.GetInt();
		m_CheckPhysicsLighting = physicsLighting.GetBool();
	}

	void Flush()
	{
		if ( !m_Count ) return;
		VPROF_BUDGET( "Shadowmaps.DrawStudioArray", "Shadowmaps" );
		SetClip( m_Exempt );
		float color[3];
		render->GetColorModulation( color );
		const float blend = render->GetBlend();
		for ( int i = 0; i < m_Count; ++i )
			m_Instances[i].m_DiffuseModulation.Init( color[0], color[1], color[2], blend );
		g_pStudioRender->ClearAllShadows();
		g_pStudioRender->SetColorModulation( color );
		g_pStudioRender->SetAlphaModulation( blend );
		g_pStudioRender->SetViewState( CurrentViewOrigin(), CurrentViewRight(), CurrentViewUp(), CurrentViewForward() );
		StudioArrayData_t array = { m_Header, m_Hardware, m_Instances, m_Count };
		g_pStudioRender->DrawModelShadowArray( 1, &array, int( sizeof( m_Instances[0] ) ),
			STUDIORENDER_SHADOWDEPTHTEXTURE | STUDIORENDER_DRAW_OPAQUE_ONLY );
		++m_ArrayCount;
		m_Count = 0;
	}

	void SetClip( bool exempt )
	{
		if ( m_Scene.skyClip && m_Clip != int( exempt ) )
		{
			m_Scene.casterDraw->SetCasterClipExempt( exempt );
			m_Clip = int( exempt );
		}
	}

	void Draw( const ShadowMapSceneCaster_t &caster )
	{
		IClientRenderable *renderable = caster.renderable;
		const model_t *model = renderable->GetModel();
		const bool studio = model && modelinfo->GetModelType( model ) == mod_studio;
		const bool exempt = m_Scene.skyClip && studio && caster.skyRegion >= 0 && caster.skyRegion == m_Scene.skyRegion;
		const bool twoPass = modelinfo->IsTranslucentTwoPass( model );
		if ( ( m_Batch || m_Replay ) && studio && model == caster.standardRigidStudio && !twoPass &&
			TryStudioCaster( renderable, model, exempt ) )
			return;

		Flush();
		SetClip( exempt );
		DrawOpaqueRenderable( renderable, twoPass, true );
		m_Clip = -1; // Arbitrary DrawModel callbacks are an ordering/state boundary.
		++m_FallbackCount;
	}

	void Finish()
	{
		Flush();
		VPROF_INCREMENT_COUNTER( "Shadow CPU array instances", m_InstanceCount );
		VPROF_INCREMENT_COUNTER( "Shadow CPU array submissions", m_ArrayCount );
		VPROF_INCREMENT_COUNTER( "Shadow CPU pose hits", m_PoseHits );
		VPROF_INCREMENT_COUNTER( "Shadow CPU ordinary draws", m_FallbackCount );
	}

private:
	bool TryStudioCaster( IClientRenderable *renderable, const model_t *model, bool exempt )
	{
		IClientUnknown *unknown = renderable->GetIClientUnknown();
		C_BaseEntity *entity = unknown ? unknown->GetBaseEntity() : NULL;
		C_BaseAnimating *animating = entity ? entity->GetBaseAnimating() : NULL;
		if ( !animating || renderable != entity->GetClientRenderable() || !entity->m_bReadyToDraw ||
			renderable->GetRenderClipPlane() || entity->IsFollowingEntity() ||
			( entity->GetMoveParent() && ( entity->GetParentAttachment() || entity->IsEffectActive( EF_BONEMERGE ) ) ) ||
			entity->GetRenderMode() != kRenderNormal || entity->GetRenderFX() != kRenderFxNone ||
			!entity->GetRefEHandle().IsValid() || animating->IsRagdoll() || animating->GetModelScale() != 1.0f ||
			animating->GetSequence() == -1 || renderable->GetModelInstance() == MODEL_INSTANCE_INVALID )
			return false;
		if ( m_CheckPhysicsLighting )
		{
			const auto *physics = dynamic_cast<C_PhysicsProp *>( entity );
			if ( physics && !physics->CanReuseRigidShadowDepth() ) return false;
		}
		CStudioHdr *drawHeader = animating->GetModelPtr();
		if ( !drawHeader || !drawHeader->SequencesAvailable() ) return false;
		studiohdr_t *header = modelinfo->GetStudiomodel( model );
		studiohwdata_t *hardware = mdlcache->GetHardwareData( modelinfo->GetCacheHandle( model ) );
		if ( !header || !hardware || !hardware->m_pLODs || !header->numbodyparts ||
			!( header->flags & STUDIOHDR_FLAGS_STATIC_PROP ) || ( header->flags & STUDIOHDR_FLAGS_DO_NOT_CAST_SHADOWS ) ||
			header->numbones != 1 || header->numflexdesc || header->numflexcontrollers || header->numflexrules )
			return false;
		const int lastLOD = hardware->m_NumLODs - 1;
		if ( hardware->m_RootLOD < 0 || lastLOD < hardware->m_RootLOD || lastLOD >= MAX_NUM_LODS ) return false;
		const Vector &origin = renderable->GetRenderOrigin();
		const QAngle &angles = renderable->GetRenderAngles();
		// Match CModelRender::ComputeLOD for a normal depth draw. In particular, project against this chart,
		// not the chart that originally prepared the root. One model may select different LODs on two faces.
		const int lod = clamp( m_ForcedLOD == -1 && hardware->m_RootLOD != lastLOD ?
			hardware->GetLODForMetric( hardware->LODMetric( m_Context.ComputePixelWidthOfSphere( origin, 0.5f ) ) ) :
			m_ForcedLOD, hardware->m_RootLOD, lastLOD );
		const int body = renderable->GetBody(), skin = renderable->GetSkin();
		ShadowStudioPose_t &pose = m_Poses.Get( *entity, model, hardware, origin, angles );
		if ( m_Replay ) return TryReplay( renderable, *entity, model, pose, lod, body, skin, exempt );

		if ( pose.finestLOD > lod || !animating->IsBoneCacheValid() )
		{
			// The engine still performs the first setup (time, draw gates, exact LOD and bone mask).
			// For a static-prop studio header its single root is already in pose-to-world space.
			ModelRenderInfo_t info;
			matrix3x4_t modelToWorld;
			AngleMatrix( angles, origin, modelToWorld );
			info.pModelToWorld = &modelToWorld;
			info.origin = origin;
			info.angles = angles;
			info.pModel = model;
			info.pRenderable = renderable;
			info.entity_index = entity->entindex();
			info.instance = renderable->GetModelInstance();
			info.flags = STUDIO_RENDER | STUDIO_SHADOWDEPTHTEXTURE;
			info.body = body;
			info.skin = skin;
			info.hitboxset = animating->GetHitboxSet();
			CMatRenderDataReference reference( &m_Context );
			DrawModelState_t state;
			matrix3x4_t *bones;
			Assert( view->GetCurrentlyDrawingEntity() == NULL );
			view->SetCurrentlyDrawingEntity( entity );
			const bool ready = modelrender->DrawModelSetup( &m_Context, info, &state, &bones );
			view->SetCurrentlyDrawingEntity( NULL );
			if ( !ready || state.m_lod != lod ) return false;
			pose.root = bones[0];
			pose.finestLOD = lod;
		}
		else
			++m_PoseHits;

		if ( m_Count && ( m_Hardware != hardware || m_Exempt != exempt || m_LOD != lod ||
			m_Body != body || m_Skin != skin || m_Count == ARRAYSIZE( m_Instances ) ) )
			Flush();
		m_Header = header;
		m_Hardware = hardware;
		m_Exempt = exempt;
		m_LOD = lod;
		m_Body = body;
		m_Skin = skin;
		m_Roots[m_Count] = pose.root;
		StudioArrayInstanceData_t &instance = m_Instances[m_Count];
		instance = {};
		instance.m_nLOD = lod;
		instance.m_nBody = body;
		instance.m_nSkin = skin;
		instance.m_pPoseToWorld = &m_Roots[m_Count++];
		++m_InstanceCount;
		entity->DrawBBoxVisualizations();
		return true;
	}

	bool TryReplay( IClientRenderable *renderable, C_BaseEntity &entity, const model_t *model, ShadowStudioPose_t &pose,
		int lod, int body, int skin, bool exempt )
	{
		// Unlike a new array packet, a captured strip does not resample its depth material.
		// Only keep replay for a single, live-checked opaque material, and only after the queue confirms capture.
		IMaterial *material = NULL;
		if ( modelinfo->GetModelMaterialCount( model ) != 1 ||
			modelinfo->GetModelMaterials( model, 1, &material ) != 1 || !material ||
			material->HasProxy() || material->IsAlphaTested() || material->IsTranslucent() )
			return false;
		bool found;
		IMaterialVar *sway = material->FindVar( "$treesway", &found, false );
		if ( found && sway->GetIntValue() ) return false;
		const bool twoSided = material->IsTwoSided(), noDraw = material->GetMaterialVarFlag( MATERIAL_VAR_NO_DRAW );
		SetClip( exempt );
		if ( pose.replayKey && pose.replayLOD == lod && pose.replayBody == body && pose.replaySkin == skin &&
			pose.replayMaterial == material && pose.replayTwoSided == twoSided && pose.replayNoDraw == noDraw )
		{
			if ( m_Scene.casterDraw->CasterReplayState( pose.replayKey, pose.frame ) == 1 )
			{
				m_Scene.casterDraw->ReplayCaster( pose.replayKey );
				entity.DrawBBoxVisualizations();
				return true;
			}
			DrawOpaqueRenderable( renderable, false, true );
		}
		else
		{
			pose.replayKey = m_Poses.NextReplayKey();
			pose.replayLOD = lod;
			pose.replayBody = body;
			pose.replaySkin = skin;
			pose.replayMaterial = material;
			pose.replayTwoSided = twoSided;
			pose.replayNoDraw = noDraw;
			m_Scene.casterDraw->BeginCasterCapture( pose.replayKey, pose.frame );
			const int drawn = DrawOpaqueRenderable( renderable, false, true );
			m_Scene.casterDraw->EndCasterCapture();
			if ( !drawn ) pose.replayKey = 0;
		}
		++m_FallbackCount;
		return true;
	}

	const ShadowMapDepthScene_t &m_Scene;
	IMatRenderContext &m_Context;
	CShadowStudioPoseCache &m_Poses;
	bool m_Batch, m_Replay, m_CheckPhysicsLighting;
	int m_ForcedLOD;
	int m_Clip = 0, m_Count = 0;
	int m_ArrayCount = 0, m_InstanceCount = 0, m_PoseHits = 0, m_FallbackCount = 0;
	studiohdr_t *m_Header = NULL;
	studiohwdata_t *m_Hardware = NULL;
	int m_LOD, m_Body, m_Skin;
	bool m_Exempt;
	static constexpr int kRunCapacity = 64;
	StudioArrayInstanceData_t m_Instances[kRunCapacity];
	matrix3x4a_t m_Roots[kRunCapacity];
};
struct ShadowDrawCandidate_t
{
	int index; // -1 when rejected
	ShadowMapDepthFootprint_t bounds;
};

struct ShadowDrawBatch_t
{
	const ShadowMapDepthScene_t *scene;
	const ShadowMapInfluenceVolume_t *volume;
	ShadowDrawCandidate_t *output;
	int first, end;
};

static void ClassifyShadowDrawBatch( ShadowDrawBatch_t &batch )
{
	// Only read the receiver's frozen bounds/layer snapshot. In particular,
	// no virtual renderable calls, MDL cache locks, render context or shared
	// append counters on workers. Each job owns a disjoint output interval.
	const ShadowMapDepthScene_t &s = *batch.scene;
	for ( int i = batch.first; i < batch.end; ++i )
	{
		int index = s.candidateIndices ? ( *s.candidateIndices )[s.candidateFirst + i] : i;
		const ShadowMapSceneCaster_t &caster = ( *s.casters )[index];
		ShadowDrawCandidate_t &out = batch.output[i];
		out.index = -1;
		if ( caster.immutable ? !s.drawStatic : !s.drawDynamic ) continue;
		if ( !caster.immutable &&
			( ( s.dynamicLayer == SHADOWMAP_DYNAMIC_RIGID && !caster.rigid ) ||
			  ( s.dynamicLayer == SHADOWMAP_DYNAMIC_OVERLAY && ( caster.rigid || caster.culled ) ) ||
			  ( s.dynamicLayer == SHADOWMAP_DYNAMIC_RECEIVED && caster.culled ) ) ) continue;
		if ( !ShadowMapScene_VolumeIntersectsBox( *batch.volume, caster.mins, caster.maxs ) ) continue;
		out.index = index;
		if ( s.overlayFootprint )
		{
			out.bounds.Reset( s.overlayFootprint->matrix, s.overlayFootprint->size );
			out.bounds.AddBounds( caster.mins, caster.maxs );
		}
	}
}

static bool BeginShadowOverlayCaster( ShadowMapDepthFootprint_t &footprint, const ShadowMapSceneCaster_t &caster,
	const ShadowMapDepthFootprint_t &projected, bool ropesTracked )
{
	if ( footprint.full ) return false;
	IClientUnknown *unknown = caster.renderable->GetIClientUnknown();
	C_BaseEntity *entity = unknown ? unknown->GetBaseEntity() : NULL;
	// Ropes report the generated mesh through their deferred draw, not the node
	// AABB (which does not include spline overshoot or view-dependent width).
	if ( entity && dynamic_cast<C_RopeKeyframe *>( entity ) )
	{
		if ( !ropesTracked ) footprint.SetFull( SHADOWMAP_FOOTPRINT_ROPE );
		return false;
	}
	if ( !caster.staticProp && !entity ) { footprint.SetFull( SHADOWMAP_FOOTPRINT_CUSTOM_DRAW ); return false; }
	if ( projected.full ) { footprint.SetFull( projected.reasons ); return false; }
	footprint.Include( projected );
	return true;
}

static void AddChangedShadowBounds( ShadowMapDepthFootprint_t &footprint, const ShadowMapSceneCaster_t &caster )
{
	if ( footprint.full ) return;
	Vector mins, maxs;
	caster.renderable->GetRenderBoundsWorldspace( mins, maxs );
	if ( mins != caster.mins || maxs != caster.maxs ) footprint.AddBounds( mins, maxs );
}

// The ordinary flashlight view retains its engine textures and camera lists. Feature views own neither:
// private native depth is bound AFTER Push3DView.
class CFeatureShadowDepthView : public CRendering3dView
{
public:
	explicit CFeatureShadowDepthView( CViewRender *mainView )
		: CRendering3dView( mainView ), m_pScene( nullptr ), m_pReceiverVis( nullptr )
	{
	}
	~CFeatureShadowDepthView() { ClearWorldScratch(); }
	void ClearWorldScratch()
	{
		// Base pointers are non-owning aliases of these retained scratch entries.
		m_pWorldRenderList = NULL; m_pWorldListInfo = NULL;
		m_StudioPoses.Invalidate();
		for ( int i = 0; i < m_WorldScratch.Count(); ++i )
		{
			m_WorldScratch[i].list->Release();
			m_WorldScratch[i].info->Release();
		}
		m_WorldScratch.RemoveAll(); m_pScene = NULL; m_pReceiverVis = NULL;
	}
	void SetScene( const ShadowMapDepthScene_t &scene, ViewCustomVisibility_t *receiverVis )
	{
		// CRendering3dView::Setup releases lists and allocates a camera renderable list on every call. Feature
		// draws use the manager's caster arrays instead; retain only reusable world-list scratch here.
		m_pScene = &scene; m_pReceiverVis = receiverVis;
		*static_cast<CViewSetup *>( this ) = scene.lightView;
	}
	virtual void Draw()
	{
		VPROF_BUDGET( "CFeatureShadowDepthView::Draw", "Shadowmaps" );
		const ShadowMapDepthScene_t &s = *m_pScene;
		Vector savedOrigin = g_vecCurrentRenderOrigin;
		QAngle savedAngles = g_vecCurrentRenderAngles;
		view_id_t savedId = (view_id_t)g_CurrentViewID;
		bool savedAccess = s_bCanAccessCurrentView;
		VPlane savedFrustum[6];
		memcpy( savedFrustum, GetFrustum(), sizeof( savedFrustum ) );
		float savedBlend = render->GetBlend(), savedColor[3];
		render->GetColorModulation( savedColor );
		unsigned char **areaBits = render->GetAreaBits();
		unsigned char *savedAreaBits = *areaBits;
		unsigned char allAreas[32]; memset( allAreas, 255, sizeof( allAreas ) );
		*areaBits = allAreas;
		SetupCurrentView( origin, angles, VIEW_SHADOW_DEPTH_TEXTURE );
		ShadowMapsDX12_SetInFeatureDepthView( true );
		unsigned int visFlags = 0;
		const bool strip = s.stripWidth != 0;
		// The engine's cropped ortho traversal ignores PVS marks. Don't stamp the whole BSP or
		// restore receiver visibility when that traversal is active. Older engines still need both.
		static ConVarRef stripVis( "r_shadowmap_strip_vis", true ), lockPVS( "r_lockpvs" );
		const bool useStripVis = strip && stripVis.IsValid() && stripVis.GetBool() && !lockPVS.GetBool();
		const bool setupVis = s.drawWorld && !useStripVis;
		if ( setupVis )
			render->ViewSetupVisEx( true, 1, &origin, visFlags );
		CMatRenderContextPtr context( materials );
		render->Push3DView( context, *this, 0, NULL, GetFrustum() );
		MaterialHeightClipMode_t savedHeightClip = context->GetHeightClipMode();
		MaterialFogMode_t savedFog = context->GetFogMode();
		bool savedClipping = context->EnableClipping( false );
		context->SetHeightClipMode( MATERIAL_HEIGHTCLIPMODE_DISABLE );
		context->FogMode( MATERIAL_FOG_NONE );
		IMatRenderContextDX12 *native = s.passMaterials->QueryRenderContext( context, MATRENDERCONTEXT_DX12_INTERFACE_VERSION );
		const RenderPassStateDX12 savedPass = native->GetPassState();
		if ( s.skyClip )
			ShadowMapsDX12_RasterSkyClip( *context, *native, *s.skyClip, s.size );
		const int left = s.x + s.stripX, top = s.y + s.stripY;
		const int w = strip ? s.stripWidth : s.size, h = strip ? s.stripHeight : s.size;
		context->PushRenderTargetAndViewport( s.target, s.target, left, top, w, h );
		native->SetPassState( { RenderPassDX12::DepthOnly, RenderViewDX12::Main, 0 } );
		if ( s.clear ) native->ClearDepthRect( { left, top, w, h }, 1.f );
		s.casterDraw->BeginCasterDepth( s.skyClip ? s.skyClip->target : nullptr, s.x, s.y,
			s.skyClip ? s.skyClip->depthBias : 0.f );
		MDLCACHE_CRITICAL_SECTION();
		if ( s.drawWorld )
		{
			// Never reuse a list retained by queued engine draws; no camera cache,
			// camera renderable-list allocation or pruned water leaves.
			AcquireWorldScratch();
			VisOverrideData_t visibility;
			visibility.m_vecVisOrigin = origin;
			visibility.m_fDistToAreaPortalTolerance = FLT_MAX;
			static ConVarRef portalsOpenAll( "r_portalsopenall" );
			int previousPortals = portalsOpenAll.GetInt();
			portalsOpenAll.SetValue( 1 );
			render->BuildWorldLists( m_pWorldRenderList, m_pWorldListInfo, -1, &visibility, true, NULL );
			render->BuildWorldLists_Epilogue( m_pWorldRenderList, m_pWorldListInfo, true );
			portalsOpenAll.SetValue( previousPortals );
			m_DrawFlags = DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER | DF_SHADOW_DEPTH_MAP;
			render->DrawWorldLists( context, m_pWorldRenderList, BuildEngineDrawWorldListFlags( m_DrawFlags ), 0 );
			DrawTranslucentWorldInLeaves( true );
		}
		modelrender->ForcedMaterialOverride( NULL, OVERRIDE_DEPTH_WRITE );
		render->SetBlend( 1.0f );
		static const float white[3] = { 1.0f, 1.0f, 1.0f };
		IClientRenderable *statics[512], *exemptStatics[512];
		RenderableInstance_t instances[512];
		for ( int i = 0; i < ARRAYSIZE( instances ); ++i )
			instances[i].m_nAlpha = 255;
		int count = 0, exemptCount = 0;
		CShadowStudioDrawRun studioDraws( s, *context, m_StudioPoses );
		auto drawStaticBatch = [&]( IClientRenderable **props, int &batchCount, bool exempt )
		{
			if ( !batchCount ) return;
			studioDraws.Flush();
			render->SetColorModulation( white );
			studioDraws.SetClip( exempt );
			staticpropmgr->DrawStaticProps( props, instances, batchCount, true, false, false );
			batchCount = 0;
		};
		ShadowMapInfluenceVolume_t volume;
		volume.mins = s.volume.m_vecMins; volume.maxs = s.volume.m_vecMaxs;
		volume.planeCount = s.volume.m_nPlaneCount;
		memcpy( volume.planes, s.volume.m_Planes, sizeof( volume.planes ) );
		// DrawModel defers ropes and particles into per-view caches. Match the ordinary opaque pass so successive
		// light views neither accumulate duplicate entries nor leave their depth geometry undrawn. Rigid opaque
		// depthwrite casters inside the markers are batched into instanced draws by the backend
		// (r_shadowmap_instancing); ropes/particles and detail casters below use other shaders and stay outside.
		if ( s.instanceCasters ) s.casterDraw->BeginCasterBatch();
		{
			RopeManager()->ResetRenderCache();
			g_pParticleSystemMgr->ResetRenderCache();
			const int candidateCount = s.candidateIndices ? s.candidateCount : s.casters->Count();
			m_Candidates.SetCount( candidateCount );
			const int batchSize = 64;
			const int batches = ( candidateCount + batchSize - 1 ) / batchSize;
			m_Batches.SetCount( batches );
			for ( int b = 0; b < batches; ++b )
			{
				ShadowDrawBatch_t &job = m_Batches[b];
				job.scene = &s; job.volume = &volume; job.output = m_Candidates.Base();
				job.first = b * batchSize; job.end = MIN( job.first + batchSize, candidateCount );
			}
			// Workers classify disjoint intervals; the caller joins before any entity/rope/particle/material callback.
			if ( batches >= 4 && r_threaded_renderables.GetBool() )
				ParallelProcess( m_Batches.Base(), batches, &ClassifyShadowDrawBatch, NULL, NULL, 3 );
			else
			{
				for ( int b = 0; b < batches; ++b )
					ClassifyShadowDrawBatch( m_Batches[b] );
			}
			// Only a clean pass has a matching world list. Never borrow another chart's visibility, or
			// suppress animated, custom or rigid callbacks whose draw can change the submitted bounds.
			if ( !strip && s.drawWorld && s.drawStatic && candidateCount >= 24 && r_shadowmap_moc.GetBool() )
				CullOccludedProps( context, s, candidateCount );
			for ( int i = 0; i < candidateCount; ++i )
			{
				int casterIndex = m_Candidates[i].index;
				if ( casterIndex < 0 ) continue;
				const ShadowMapSceneCaster_t &caster = ( *s.casters )[casterIndex];
				if ( !caster.immutable && s.overlayCasterDraws ) ++*s.overlayCasterDraws;
				const bool sampleBounds = s.overlayFootprint &&
					BeginShadowOverlayCaster( *s.overlayFootprint, caster, m_Candidates[i].bounds, s.overlayRopeFootprint != NULL );
				if ( sampleBounds ) AddChangedShadowBounds( *s.overlayFootprint, caster );
				if ( caster.staticProp )
				{
					const bool skyExempt = s.skyClip && caster.skyRegion >= 0 && caster.skyRegion == s.skyRegion;
					IClientRenderable **batch = skyExempt ? exemptStatics : statics;
					int &batchCount = skyExempt ? exemptCount : count;
					batch[batchCount++] = caster.renderable;
					if ( batchCount == ARRAYSIZE( statics ) )
						drawStaticBatch( batch, batchCount, skyExempt );
				}
				else
				{
					studioDraws.Draw( caster );
					// SetupBones/custom draw callbacks can refresh bounds during drawing.
					if ( sampleBounds ) AddChangedShadowBounds( *s.overlayFootprint, caster );
				}
			}
			studioDraws.Finish();
			drawStaticBatch( statics, count, false );
			drawStaticBatch( exemptStatics, exemptCount, true );
		}
		if ( s.instanceCasters ) s.casterDraw->EndCasterBatch();
		studioDraws.SetClip( false );
		RopeManager()->DrawRenderCache( true, s.overlayRopeFootprint );
		g_pParticleSystemMgr->DrawRenderCache( context, true );
		if ( s.drawDetail )
			DetailObjectSystem()->DrawShadowCasters( s.volume, s.detail, s.orientedDetail, s.overlayFootprint );
		modelrender->ForcedMaterialOverride( NULL );
		s.casterDraw->EndCasterDepth();
		native->SetPassState( savedPass );
		context->PopRenderTargetAndViewport();
		context->EnableClipping( savedClipping );
		context->SetHeightClipMode( savedHeightClip );
		context->FogMode( savedFog );
		render->PopView( context, GetFrustum() );
		*areaBits = savedAreaBits;
		memcpy( GetFrustum(), savedFrustum, sizeof( savedFrustum ) );
		if ( setupVis )
			m_pMainView->SetupVis( s.receiverView, visFlags, m_pReceiverVis );
		SetupCurrentView( savedOrigin, savedAngles, savedId );
		ShadowMapsDX12_SetInFeatureDepthView( false );
		s_bCanAccessCurrentView = savedAccess;
		render->SetBlend( savedBlend ); render->SetColorModulation( savedColor );
	}
private:
	// CSM clean passes can recur every frame. Probe low-yield cascades every eighth rebuild instead of
	// rasterizing a second world for a handful of props. A skipped probe draws all candidates as usual.
	int m_SunProbeDelay[4] = {};
	void CullOccludedProps( IMatRenderContext *context, const ShadowMapDepthScene_t &s, int count )
	{
		const bool ortho = s.lightView.m_bOrtho;
		int &delay = m_SunProbeDelay[( s.x != 0 ) + 2 * ( s.y != 0 )];
		if ( ortho && delay )
		{
			--delay;
			return;
		}
		static CreateInterfaceFn factory = Sys_GetFactory( "engine" );
		static auto *moc = factory ? static_cast<IShadowOcclusion *>(
			factory( ENGINE_SHADOW_OCCLUSION_VERSION, nullptr ) ) : nullptr;
		if ( !moc ) return;
		VMatrix view, projection, clip;
		context->GetMatrix( MATERIAL_VIEW, &view );
		context->GetMatrix( MATERIAL_PROJECTION, &projection );
		MatrixMultiply( projection, view, clip );
		int hidden = 0;
		if ( moc->Build( m_pWorldRenderList, BuildEngineDrawWorldListFlags( m_DrawFlags ), clip,
			ortho, s.size, s.skyClip ? s.skyClip->clipPositions : nullptr, s.skyClip ? s.skyClip->vertexCount : 0 ) )
		{
			for ( int i = 0; i < count; ++i )
			{
				int &index = m_Candidates[i].index;
				if ( index < 0 ) continue;
				const auto &prop = ( *s.casters )[index];
				if ( prop.immutable && moc->Hidden( prop.mins, prop.maxs ) )
				{
					index = -1;
					++hidden;
				}
			}
		}
		if ( ortho && hidden * 10 < count ) delay = 7;
	}

	CShadowStudioPoseCache m_StudioPoses;
	CUtlVector<ShadowDrawBatch_t> m_Batches;
	CUtlVector<ShadowDrawCandidate_t> m_Candidates;
	struct WorldScratch_t { IWorldRenderList *list; ClientWorldListInfo_t *info; };
	CUtlVector<WorldScratch_t> m_WorldScratch;
	void AcquireWorldScratch()
	{
		for ( int i = 0; i < m_WorldScratch.Count(); ++i )
		{
			WorldScratch_t &scratch = m_WorldScratch[i];
			int refs = scratch.list->AddRef(); scratch.list->Release();
			if ( refs != 2 ) continue; // pool owner + this temporary probe
			m_pWorldRenderList = scratch.list; m_pWorldListInfo = scratch.info;
			return;
		}
		WorldScratch_t scratch;
		scratch.list = render->CreateWorldList(); scratch.info = new ClientWorldListInfo_t;
		m_WorldScratch.AddToTail( scratch );
		m_pWorldRenderList = scratch.list; m_pWorldListInfo = scratch.info;
	}
	const ShadowMapDepthScene_t *m_pScene;
	ViewCustomVisibility_t *m_pReceiverVis;
};

static CFeatureShadowDepthView *s_pFeatureShadowDepthView = NULL;

void ViewRender_ClearShadowMapScenes()
{
	if ( s_pFeatureShadowDepthView ) s_pFeatureShadowDepthView->ClearWorldScratch();
}

void ViewRender_DrawShadowMapScene( const ShadowMapDepthScene_t &scene )
{
	static CFeatureShadowDepthView shadowView( CViewRender::GetMainView() );
	s_pFeatureShadowDepthView = &shadowView;
	CBase3dView *active = CViewRender::GetMainView()->GetActiveRenderer();
	ViewCustomVisibility_t *customVis = active ? static_cast<CRendering3dView *>( active )->GetCustomVisibility() : NULL;
	shadowView.SetScene( scene, customVis );
	CViewRender::GetMainView()->AddViewToScene( &shadowView );
}


#ifdef PORTAL
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CPortalSkyboxView::Setup( const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, ITexture *pRenderTarget )
{
	if ( !BaseClass::Setup( view, pClearFlags, pSkyboxVisible ) )
		return false;

	m_pRenderTarget = pRenderTarget;
	return true;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
SkyboxVisibility_t CPortalSkyboxView::ComputeSkyboxVisibility()
{
	return g_pPortalRender->IsSkyboxVisibleFromExitPortal();
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CPortalSkyboxView::Draw()
{
	AssertMsg( (g_pPortalRender->GetViewRecursionLevel() != 0) && g_pPortalRender->IsRenderingPortal(), "This is designed for through-portal views. Use the regular skybox drawing code for primary views" );

	VPROF_BUDGET( "CViewRender::Draw3dSkyboxworld_Portal", "3D Skybox (portal view)" );

	int iCurrentViewID = g_CurrentViewID;

	Frustum FrustumBackup;
	memcpy( FrustumBackup, GetFrustum(), sizeof( Frustum ) );

	CMatRenderContextPtr pRenderContext( materials );

	bool bClippingEnabled = pRenderContext->EnableClipping( false );

	//NOTE: doesn't magically map to VIEW_3DSKY at (0,0) like PORTAL_VIEWID maps to VIEW_MAIN
	view_id_t iSkyBoxViewID = (view_id_t)g_pPortalRender->GetCurrentSkyboxViewId();

	bool bInvokePreAndPostRender = ( g_pPortalRender->ShouldUseStencilsToRenderPortals() == false );

	DrawInternal( iSkyBoxViewID, bInvokePreAndPostRender, m_pRenderTarget );

	pRenderContext->ClearBuffersObeyStencil( false, true );

	pRenderContext->EnableClipping( bClippingEnabled );

	memcpy( GetFrustum(), FrustumBackup, sizeof( Frustum ) );
	render->OverrideViewFrustum( FrustumBackup );

	g_CurrentViewID = iCurrentViewID;
}
#endif // PORTAL



#ifdef PORTAL2
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CAperturePhotoView::Setup( C_BaseEntity *pTargetEntity, const CViewSetup &view, int *pClearFlags, SkyboxVisibility_t *pSkyboxVisible, ITexture *pRenderTarget )
{
	if( pTargetEntity == NULL )
		return false;

	IClientRenderable *pEntRenderable = pTargetEntity->GetClientRenderable();

	if( pEntRenderable == NULL )
		return false;

	m_pTargetEntity = pTargetEntity;

	VisibleFogVolumeInfo_t fogInfo;
	WaterRenderInfo_t waterInfo;

	memset( &fogInfo, 0, sizeof( VisibleFogVolumeInfo_t ) );
	memset( &waterInfo, 0, sizeof( WaterRenderInfo_t ) );
	waterInfo.m_bCheapWater = true;
	BaseClass::Setup( view, *pClearFlags, false, fogInfo, waterInfo, NULL );
	
	m_pRenderTarget = pRenderTarget;
	return true;
}

ConVar cl_camera_minimal_photos( "cl_camera_minimal_photos", "1", 0, "Draw just the targetted entity when taking a camera photo" );


void AddIClientRenderableToRenderList( IClientRenderable *pRenderable, CClientRenderablesList *pRenderablesList )
{
	CClientRenderablesList::CEntry renderableEntry;
	RenderGroup_t group = ClientLeafSystem()->GenerateRenderListEntry( pRenderable, renderableEntry );
	if( group == RENDER_GROUP_COUNT )
		return;

	for( int i = 0; i != pRenderablesList->m_RenderGroupCounts[group]; ++i )
	{
		if( pRenderablesList->m_RenderGroups[group][i].m_pRenderable == pRenderable )
			return; //already in the list
	}

	int iAddIndex = pRenderablesList->m_RenderGroupCounts[group];
	++pRenderablesList->m_RenderGroupCounts[group];
	pRenderablesList->m_RenderGroups[group][iAddIndex] = renderableEntry;
}

void GetAllChildRenderables( C_BaseEntity *pEntity, IClientRenderable **pKeepers, int &iKeepCount, int iKeepArraySize )
{
	IClientRenderable *pThisRenderable = pEntity->GetClientRenderable();
	
	//avoid duplicates and infinite recursion
	for( int i = 0; i != iKeepCount; ++i )
	{
		if( pThisRenderable == pKeepers[i] )
			return;
	}

	pKeepers[iKeepCount++] = pThisRenderable;

	if( pEntity->ParticleProp() )
	{
		iKeepCount += pEntity->ParticleProp()->GetAllParticleEffectRenderables( &pKeepers[iKeepCount], iKeepArraySize - iKeepCount );
	}
	if( pEntity->GetEffectEntity() != NULL )
	{
		GetAllChildRenderables( pEntity->GetEffectEntity(), pKeepers, iKeepCount, iKeepArraySize );
	}
	for( C_BaseEntity *pMoveChild = pEntity->FirstMoveChild(); pMoveChild != NULL; pMoveChild = pMoveChild->NextMovePeer() )
	{
		GetAllChildRenderables( pMoveChild, pKeepers, iKeepCount, iKeepArraySize );
	}
}

ConVar cl_blur_test( "cl_blur_test", "0", 0, "Blurs entities that have had their photo taken" );
ConVar cl_photo_disable_model_alpha_writes( "cl_photo_disable_model_alpha_writes", "1", FCVAR_ARCHIVE, "Disallows the target entity in photos from writing to the photo's alpha channel" );
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAperturePhotoView::Draw()
{
	CMatRenderContextPtr pRenderContext( materials );

	Vector vDiff = m_pTargetEntity->GetRenderOrigin() - origin;
	Vector vMins, vMaxs;
	m_pTargetEntity->GetRenderBounds( vMins, vMaxs );
	float fGoodDist = max((vMaxs - vMins).Length() * (1.5f/2.0f), 20.0f );
	float fLength = vDiff.Length();
	if( fLength > fGoodDist )
	{
		//move the camera closer for a better view
#if 1 //use camera forward as offset direction
		Vector vCameraForward;
		AngleVectors( angles, &vCameraForward );

		origin = m_pTargetEntity->WorldSpaceCenter() - (vCameraForward * fGoodDist); 
#else //use existing offset direction, but shorter
		origin = m_pTargetEntity->WorldSpaceCenter() - (vDiff * (fGoodDist / fLength));
#endif
		//Vector vCameraForward;
		//AngleVectors( angles, &vCameraForward );
		//origin += vCameraForward * ((fLength - fGoodDist) * vCameraForward.Dot( vDiff / fLength ));
	}

	render->Push3DView( *this, VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR | VIEW_CLEAR_STENCIL, m_pRenderTarget, GetFrustum() );
	SetupCurrentView( origin, angles, VIEW_MONITOR );


	MDLCACHE_CRITICAL_SECTION();

	bool bDrawEverything = !cl_camera_minimal_photos.GetBool();
	//Build the world list for now because I don't want to track down crash bugs and this doesn't happen often.
	BuildWorldRenderLists( true, -1, true, false ); // @MULTICORE (toml 8/9/2006): Portal problem, not sending custom vis down
	if( !bDrawEverything )
	{
		memset( m_pRenderablesList->m_RenderGroupCounts, 0, sizeof( m_pRenderablesList->m_RenderGroupCounts ) );
	}
	
	BuildRenderableRenderLists( CurrentViewID() );

	IClientRenderable *keepHandles[MAX_EDICTS];
	int iKeepChildren = 0;
	GetAllChildRenderables( m_pTargetEntity, keepHandles, iKeepChildren, MAX_EDICTS );

	//set the target entity as the only entity in the renderables list
	{
		if( !bDrawEverything )
			memset( m_pRenderablesList->m_RenderGroupCounts, 0, sizeof( m_pRenderablesList->m_RenderGroupCounts ) );

		for( int i = 0; i != iKeepChildren; ++i )
		{
			AddIClientRenderableToRenderList( keepHandles[i], m_pRenderablesList );
		}
	}

	engine->Sound_ExtraUpdate();	// Make sure sound doesn't stutter

	m_DrawFlags = m_pMainView->GetBaseDrawFlags() | DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER;	// Don't draw water surface...

	IMaterial *pPhotoBackground = materials->FindMaterial( "photos/photo_background", TEXTURE_GROUP_CLIENT_EFFECTS, false );
	pRenderContext->DrawScreenSpaceQuad( pPhotoBackground );

	if( cl_photo_disable_model_alpha_writes.GetBool() )
		pRenderContext->OverrideAlphaWriteEnable( true, false );

	if( bDrawEverything )
		DrawWorld( 0.0f );

	DrawOpaqueRenderables( false );
	if( bDrawEverything )
	{
		DrawTranslucentRenderables( false, false );
	}
	else
	{
		DrawTranslucentRenderablesNoWorld( false );
	}

	if( cl_photo_disable_model_alpha_writes.GetBool() )
		pRenderContext->OverrideAlphaWriteEnable( false, false );

	IMaterial *pPhotoForeground = materials->FindMaterial( "photos/photo_foreground", TEXTURE_GROUP_CLIENT_EFFECTS, false );
	pRenderContext->DrawScreenSpaceQuad( pPhotoForeground );

	m_DrawFlags = 0;
	render->PopView( GetFrustum() );

	if( cl_blur_test.GetBool() )
		m_pTargetEntity->SetBlurState( true );
}
#endif


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CShadowDepthView::Setup( const CViewSetup &shadowViewIn, ITexture *pRenderTarget, ITexture *pDepthTexture )
{
	BaseClass::Setup( shadowViewIn );
	m_pRenderTarget = pRenderTarget;
	m_pDepthTexture = pDepthTexture;
}


bool DrawingShadowDepthView( void ) //for easy externing
{
	return (CurrentViewID() == VIEW_SHADOW_DEPTH_TEXTURE);
}
						  
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CShadowDepthView::Draw()
{
	VPROF_BUDGET( "CShadowDepthView::Draw", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );

	// Start view
	unsigned int visFlags;
	m_pMainView->SetupVis( (*this), visFlags );  // @MULTICORE (toml 8/9/2006): Portal problem, not sending custom vis down

	CMatRenderContextPtr pRenderContext( materials );

	pRenderContext->ClearColor3ub(0xFF, 0xFF, 0xFF);

#if defined( _X360 )
	{
		PIXEVENT( pRenderContext, "PushGPR CShadowDepthView::Draw" );
		pRenderContext->PushVertexShaderGPRAllocation( 112 ); //almost all work is done in vertex shaders for depth rendering, max out their threads
	}
#endif

	pRenderContext.SafeRelease();

	pRenderContext.GetFrom( materials );
	if( IsPC() )
	{
		render->Push3DView( pRenderContext, (*this), VIEW_CLEAR_DEPTH, m_pRenderTarget, GetFrustum(), m_pDepthTexture );
	}
	else if( IsX360() )
	{
		//for the 360, the dummy render target has a separate depth buffer which we Resolve() from afterward
		render->Push3DView( pRenderContext, (*this), VIEW_CLEAR_DEPTH, m_pRenderTarget, GetFrustum() );
	}

	SetupCurrentView( origin, angles, VIEW_SHADOW_DEPTH_TEXTURE );

	MDLCACHE_CRITICAL_SECTION();

	{
		VPROF_BUDGET( "BuildWorldRenderLists", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );
		BuildWorldRenderLists( true, -1, true, true ); // @MULTICORE (toml 8/9/2006): Portal problem, not sending custom vis down
	}

	{
		VPROF_BUDGET( "BuildRenderableRenderLists", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );
		BuildRenderableRenderLists( CurrentViewID() );
	}

	engine->Sound_ExtraUpdate();	// Make sure sound doesn't stutter

	m_DrawFlags = m_pMainView->GetBaseDrawFlags() | DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER | DF_SHADOW_DEPTH_MAP;	// Don't draw water surface...

	{
		VPROF_BUDGET( "DrawWorld", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );
		DrawWorld( 0.0f );
	}

	// Draw opaque and translucent renderables with appropriate override materials
	// OVERRIDE_DEPTH_WRITE is OK with a NULL material pointer
	modelrender->ForcedMaterialOverride( NULL, OVERRIDE_DEPTH_WRITE );	

	{
		VPROF_BUDGET( "DrawOpaqueRenderables", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );
		DrawOpaqueRenderables( true );
	}

	modelrender->ForcedMaterialOverride( 0 );

	m_DrawFlags = 0;

	pRenderContext.GetFrom( materials );

	if( IsX360() )
	{
		//Resolve() the depth texture here. Before the pop so the copy will recognize that the resolutions are the same
		pRenderContext->CopyRenderTargetToTextureEx( m_pDepthTexture, -1, NULL, NULL );
	}

	render->PopView( pRenderContext, GetFrustum() );

#if defined( _X360 )
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CFreezeFrameView::Setup( const CViewSetup &shadowViewIn )
{
	BaseClass::Setup( shadowViewIn );

	MEM_ALLOC_CREDIT();
	VGui_GetTrueScreenSize( m_nScreenSize[ 0 ], m_nScreenSize[ 1 ] );
	VGui_GetPanelBounds( GET_ACTIVE_SPLITSCREEN_SLOT(), m_nSubRect[ 0 ], m_nSubRect[ 1 ], m_nSubRect[ 2 ], m_nSubRect[ 3 ] );

	KeyValues *pVMTKeyValues = new KeyValues( "UnlitGeneric" );
#ifdef TERROR
	pVMTKeyValues->SetString( "$basetexture", IsX360() ? "_rt_FullFrameFB" : "_rt_FullScreen" );
#else
	pVMTKeyValues->SetString( "$basetexture", IsX360() ? "_rt_FullFrameFB1" : "_rt_FullScreen" );
#endif
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pVMTKeyValues->SetInt( "$nofog", 1 );
	pVMTKeyValues->SetInt( "$ignorez", 1 );
	m_pFreezeFrame.Init( "FreezeFrame_FullScreen", TEXTURE_GROUP_OTHER, pVMTKeyValues );
	m_pFreezeFrame->Refresh();

	m_TranslucentSingleColor.Init( "debug/debugtranslucentsinglecolor", TEXTURE_GROUP_OTHER );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFreezeFrameView::Draw( void )
{
	CMatRenderContextPtr pRenderContext( materials );

#if defined( _X360 )
	{
		PIXEVENT( pRenderContext, "PushGPR CFreezeFrameView::Draw" );
		pRenderContext->PushVertexShaderGPRAllocation( 16 ); //max out pixel shader threads
	}
#endif

	pRenderContext->DrawScreenSpaceRectangle( m_pFreezeFrame, x, y, width, height,
		m_nSubRect[ 0 ], m_nSubRect[ 1 ], m_nSubRect[ 0 ] + m_nSubRect[ 2 ] - 1, m_nSubRect[ 1 ] + m_nSubRect[ 3 ] - 1, m_nScreenSize[ 0 ], m_nScreenSize[ 1 ] );

	//Fake a fade during freezeframe view.
	if ( g_flFreezeFlash[ m_nSlot ] >= gpGlobals->curtime && 
		engine->IsTakingScreenshot() == false )
	{
		// Overlay screen fade on entire screen
		IMaterial* pMaterial = m_TranslucentSingleColor;

		int iFadeAlpha = FREEZECAM_SNAPSHOT_FADE_SPEED * ( g_flFreezeFlash[ m_nSlot ] - gpGlobals->curtime );
		
		iFadeAlpha = MIN( iFadeAlpha, 255 );
		iFadeAlpha = MAX( 0, iFadeAlpha );
		
		pMaterial->AlphaModulate( iFadeAlpha * ( 1.0f / 255.0f ) );
		pMaterial->ColorModulate( 1.0f,	1.0f, 1.0f );
		pMaterial->SetMaterialVarFlag( MATERIAL_VAR_IGNOREZ, true );

		pRenderContext->DrawScreenSpaceRectangle( pMaterial, x, y, width, height, m_nSubRect[ 0 ], m_nSubRect[ 1 ], m_nSubRect[ 0 ] + m_nSubRect[ 2 ] - 1, m_nSubRect[ 1 ] + m_nSubRect[ 3 ] - 1, m_nScreenSize[ 0 ], m_nScreenSize[ 1 ] );
	}

#if defined( _X360 )
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}

//-----------------------------------------------------------------------------
// Pops a water render target
//-----------------------------------------------------------------------------
bool CBaseWorldView::AdjustView( float waterHeight )
{
	if( m_DrawFlags & DF_RENDER_REFRACTION )
	{
		ITexture *pTexture = GetWaterRefractionTexture();

		// Use the aspect ratio of the main view! So, don't recompute it here
		x = y = 0;
		width = pTexture->GetActualWidth();
		height = pTexture->GetActualHeight();

		return true;
	}

	if( m_DrawFlags & DF_RENDER_REFLECTION )
	{
		ITexture *pTexture = GetWaterReflectionTexture();

		// Use the aspect ratio of the main view! So, don't recompute it here
		x = y = 0;
		width = pTexture->GetActualWidth();
		height = pTexture->GetActualHeight();
		angles[0] = -angles[0];
		angles[2] = -angles[2];
		origin[2] -= 2.0f * ( origin[2] - (waterHeight));
		return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Pops a water render target
//-----------------------------------------------------------------------------
void CBaseWorldView::PushView( float waterHeight )
{
	float spread = 2.0f;
	if ( !( m_DrawFlags & DF_NO_WATER_PLANE_FUDGE ) )
	{
		if( m_DrawFlags & DF_FUDGE_UP )
		{
			waterHeight += spread;
		}
		else
		{
			waterHeight -= spread;
		}
	}

	MaterialHeightClipMode_t clipMode = MATERIAL_HEIGHTCLIPMODE_DISABLE;
	if ( ( m_DrawFlags & DF_CLIP_Z ) && mat_clipz.GetBool() )
	{
		if( m_DrawFlags & DF_CLIP_BELOW )
		{
			clipMode = MATERIAL_HEIGHTCLIPMODE_RENDER_ABOVE_HEIGHT;
		}
		else
		{
			clipMode = MATERIAL_HEIGHTCLIPMODE_RENDER_BELOW_HEIGHT;
		}
	}

	CMatRenderContextPtr pRenderContext( materials );

	if( m_DrawFlags & DF_RENDER_REFRACTION )
	{
		pRenderContext->SetFogZ( waterHeight );
		pRenderContext->SetHeightClipZ( waterHeight );
		pRenderContext->SetHeightClipMode( clipMode );

		// Have to re-set up the view since we reset the size
		render->Push3DView( pRenderContext, *this, m_ClearFlags, GetWaterRefractionTexture(), GetFrustum() );

		return;
	}

	if( m_DrawFlags & DF_RENDER_REFLECTION )
	{
		ITexture *pTexture = GetWaterReflectionTexture();

		pRenderContext->SetFogZ( waterHeight );

		bool bSoftwareUserClipPlane = g_pMaterialSystemHardwareConfig->UseFastClipping();
		if( bSoftwareUserClipPlane && ( origin[2] > waterHeight - r_eyewaterepsilon.GetFloat() ) )
		{
			waterHeight = origin[2] + r_eyewaterepsilon.GetFloat();
		}

		pRenderContext->SetHeightClipZ( waterHeight );
		pRenderContext->SetHeightClipMode( clipMode );

		render->Push3DView( pRenderContext, *this, m_ClearFlags, pTexture, GetFrustum() );

		SetLightmapScaleForWater();
		return;
	}

	if ( m_ClearFlags & ( VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR | VIEW_CLEAR_STENCIL ) )
	{
		if ( ( m_ClearFlags & VIEW_CLEAR_OBEY_STENCIL ) )
		{
			pRenderContext->ClearBuffersObeyStencil( ( m_ClearFlags & VIEW_CLEAR_COLOR ) ? true : false, ( m_ClearFlags & VIEW_CLEAR_DEPTH ) ? true : false );
		}
		else
		{
			pRenderContext->ClearBuffers( ( m_ClearFlags & VIEW_CLEAR_COLOR ) ? true : false, ( m_ClearFlags & VIEW_CLEAR_DEPTH ) ? true : false, ( m_ClearFlags & VIEW_CLEAR_STENCIL ) ? true : false );
		}
	}

	pRenderContext->SetHeightClipMode( clipMode );
	if ( clipMode != MATERIAL_HEIGHTCLIPMODE_DISABLE )
	{   
		if ( m_flWaterFogFar > 0.0f )
		{
			// Adjust clip plane to make an underwater clip plane that clips everything beyond the full water fog range for perf.
			waterHeight -= m_flWaterFogFar;
		}
		pRenderContext->SetHeightClipZ( waterHeight );
	}
}


//-----------------------------------------------------------------------------
// Pops a water render target
//-----------------------------------------------------------------------------
void CBaseWorldView::PopView()
{
	CMatRenderContextPtr pRenderContext( materials );

	pRenderContext->SetHeightClipMode( MATERIAL_HEIGHTCLIPMODE_DISABLE );
	if( m_DrawFlags & (DF_RENDER_REFRACTION | DF_RENDER_REFLECTION) )
	{
		if ( IsX360() )
		{
			// these renders paths used their surfaces, so blit their results
			if ( m_DrawFlags & DF_RENDER_REFRACTION )
			{
				pRenderContext->CopyRenderTargetToTextureEx( GetWaterRefractionTexture(), NULL, NULL );
			}
			if ( m_DrawFlags & DF_RENDER_REFLECTION )
			{
				pRenderContext->CopyRenderTargetToTextureEx( GetWaterReflectionTexture(), NULL, NULL );
			}
		}

		render->PopView( pRenderContext, GetFrustum() );
		if (s_vSavedLinearLightMapScale.x>=0)
		{
			pRenderContext->SetToneMappingScaleLinear(s_vSavedLinearLightMapScale);
			s_vSavedLinearLightMapScale.x=-1;
		}
	}
}


//-----------------------------------------------------------------------------
// Draws the world + entities
//-----------------------------------------------------------------------------
void CBaseWorldView::DrawSetup( float waterHeight, view_id_t viewID, int iForceViewLeaf )
{
	// The containing view is still current during setup. In particular, underwater refraction
	// uses the backbuffer, so it has no DF_RENDER_REFRACTION target flag to identify it.
	m_WorldViewID = viewID;
	int savedViewID = g_CurrentViewID;
	g_CurrentViewID = VIEW_ILLEGAL;

	bool bViewChanged = AdjustView( waterHeight );

	CMatRenderContextPtr pRenderContext( materials );
	if ( bViewChanged )
	{
		render->Push3DView( pRenderContext, *this, 0, NULL, GetFrustum() );
	}

	// Build caster worlds before Shader_WorldBegin creates this receiver's decal/overlay lists. Keep the packet
	// alive through DrawExecute; water, monitor and intro views have independent instances/scopes.
	m_ShadowReceiverScope.Begin( *this, ShadowMapViewKind( viewID, m_DrawFlags | m_pMainView->GetBaseDrawFlags() ) );

	render->BeginUpdateLightmaps();

	bool bDrawEntities = ( m_DrawFlags & DF_DRAW_ENTITITES ) != 0;
	bool bDrawReflection = ( m_DrawFlags & DF_RENDER_REFLECTION ) != 0;
	BuildWorldRenderLists( bDrawEntities, iForceViewLeaf, true, false, bDrawReflection ? &waterHeight : NULL );

	PruneWorldListInfo();

	if ( bDrawEntities )
	{
		BuildRenderableRenderLists( viewID );
	}

	render->EndUpdateLightmaps();

	if ( bViewChanged )
	{
		render->PopView( pRenderContext, GetFrustum() );
	}

	g_CurrentViewID = savedViewID;
}

static ConVar r_drawunderwaterfogblocker( "r_drawunderwaterfogblocker", "1", FCVAR_DEVELOPMENTONLY );
// Draw a big quad at the far fog plane under water so that we don't have to worry about geometry getting clipped away at the far plane.
void CBaseWorldView::DrawWaterFogFarPlane( float flWaterFogEnd )
{
	if ( !r_drawunderwaterfogblocker.GetBool() )
	{
		return;
	}

#if 0
	// Need to draw the far plane of the frustum ending at the water fog end.
	// Compute view bases
	const Vector &vOrigin = CurrentViewOrigin();
	const Vector &vForward = CurrentViewForward();
	const Vector &vUp = CurrentViewUp();
	const Vector &vRight = CurrentViewRight();
#else
	// Compensate for the bull crap that is cylindrical fog.  Use the path above once it is gone.
	// Need to calculate a basis based on the view basis, but where up is 0, 0, 1.
	const Vector &vOrigin = CurrentViewOrigin();

	Vector vRight = CurrentViewRight();
	vRight.z = 0.0f;
	if ( vRight.IsZero() )
	{
		// avoid the case where we are looking straight up or down.
		return;
	}
	vRight.NormalizeInPlace();

	const Vector vUp( 0.0f, 0.0f, 1.0f );

	Vector vForward;
	CrossProduct( vUp, vRight, vForward );
	vForward.NormalizeInPlace();

	CrossProduct( vForward, vUp, vRight );
	vRight.NormalizeInPlace();
#endif

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->Bind( m_pMainView->GetBlackCheap() );
	IMesh *pMesh = pRenderContext->GetDynamicMesh( true );

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	float flScale = 2.0f;

	Vector pos;
	pos = vOrigin + ( vForward * flWaterFogEnd ) - ( vRight * flScale * flWaterFogEnd ) + ( vUp * flScale * flWaterFogEnd );
	meshBuilder.Position3fv( pos.Base() );
	meshBuilder.AdvanceVertex();

	pos = vOrigin + ( vForward * flWaterFogEnd ) + ( vRight * flScale * flWaterFogEnd ) + ( vUp * flScale * flWaterFogEnd );
	meshBuilder.Position3fv( pos.Base() );
	meshBuilder.AdvanceVertex();

	pos = vOrigin + ( vForward * flWaterFogEnd ) + ( vRight * flScale * flWaterFogEnd ) - ( vUp * flScale * flWaterFogEnd );
	meshBuilder.Position3fv( pos.Base() );
	meshBuilder.AdvanceVertex();

	pos = vOrigin + ( vForward * flWaterFogEnd ) - ( vRight * flScale * flWaterFogEnd ) - ( vUp * flScale * flWaterFogEnd );
	meshBuilder.Position3fv( pos.Base() );
	meshBuilder.AdvanceVertex();
	meshBuilder.End();

	pMesh->Draw();
}

void CBaseWorldView::CollectMotionVectorRenderables( CUtlVector< CClientRenderablesList::CEntry > &list )
{
	list.RemoveAll();
	const int nCount = m_pRenderablesList->m_RenderGroupCounts[RENDER_GROUP_OPAQUE];
	const CClientRenderablesList::CEntry *pEntries = m_pRenderablesList->m_RenderGroups[RENDER_GROUP_OPAQUE];
	for ( int i = 0; i < nCount; ++i )
	{
		IClientRenderable *pRenderable = pEntries[i].m_pRenderable;
		if ( pEntries[i].m_nModelType != RENDERABLE_MODEL_STATIC_PROP && pRenderable && pRenderable->GetIClientUnknown()->GetBaseEntity() )
			list.AddToTail( pEntries[i] );
	}
}

void CBaseWorldView::DrawMotionVectors( const CUtlVector< CClientRenderablesList::CEntry > &list )
{
	VPROF_BUDGET( "CBaseWorldView::DrawMotionVectors", VPROF_BUDGETGROUP_OTHER_UNACCOUNTED );

	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "Motion vectors" );
	const Rect_t viewport = { x, y, width, height };
	if ( !MotionVectorsDX12_BeginPass( pRenderContext, viewport, false, true ) )
		return;

	for ( int i = 0; i < list.Count(); ++i )
	{
		MotionVectorsDX12_SetObject( list[i].m_pRenderable );
		DrawOpaqueRenderable( list[i].m_pRenderable, list[i].m_TwoPass != 0, false );
	}

	MotionVectorsDX12_EndPass( pRenderContext, []( const VMatrix &previousClip )
	    {
		    return DetailObjectSystem()->DrawGpuSpriteMotion( previousClip );
	    } );
}

void CBaseWorldView::DrawDeferredSkybox( view_id_t viewID )
{
	if ( viewID != VIEW_MAIN || !m_pMainView->DrawDeferredSkybox() )
		return;

	// Matrices, near/far and enhanced receiver packets are stacked; client current-view globals and visibility
	// are not. Opaque decals/overlays are already consumed; main translucent surfaces use the retained world list.
	SetupCurrentView( origin, angles, viewID, m_bDrawWorldNormal, m_bCullFrontFaces );
	unsigned int visFlags;
	m_pMainView->SetupVis( *this, visFlags, m_pCustomVisibility );
	if ( m_DrawFlags & DF_DRAW_ENTITITES )
	{
		render->BeginUpdateLightmaps();
		BuildRenderableRenderLists( viewID );
		render->EndUpdateLightmaps();
	}
	EnableWorldFog();
}

void CBaseWorldView::DrawExecute( float waterHeight, float waterZAdjust, float flWaterFogEnd, bool bCheapWaterView )
{
	const view_id_t viewID = m_WorldViewID;
	// Match the receiver selected during setup without redirecting a backbuffer copy to a water target.
	CMatRenderContextPtr pRenderContext( materials );
	IMatRenderContextDX12 *nativeView = SceneDX12_Context( pRenderContext );
	RenderPassStateDX12 savedPass = {};
	if ( nativeView )
	{
		savedPass = nativeView->GetPassState();
		RenderPassStateDX12 pass = savedPass;
		const auto kind = ShadowMapViewKind( viewID, m_DrawFlags | m_pMainView->GetBaseDrawFlags() );
		pass.view = kind == SHADOWMAP_VIEW_REFLECTION ? RenderViewDX12::Reflection :
			kind == SHADOWMAP_VIEW_REFRACTION ? RenderViewDX12::Refraction : RenderViewDX12::Main;
		nativeView->SetPassState( pass );
	}
	pRenderContext.SafeRelease();

	// @MULTICORE (toml 8/16/2006): rethink how, where, and when this is done...
	if ( ( viewID == VIEW_MAIN ) || ( viewID == VIEW_MONITOR ) )
	{
		g_pClientShadowMgr->ComputeShadowTextures( *this, m_pWorldListInfo->m_LeafCount, m_pWorldListInfo->m_pLeafDataList );
	}

	// Make sure sound doesn't stutter
	engine->Sound_ExtraUpdate();

	int savedViewID = g_CurrentViewID;
	g_CurrentViewID = viewID;

	// Update our render view flags.
	int iDrawFlagsBackup = m_DrawFlags;
	m_DrawFlags |= m_pMainView->GetBaseDrawFlags();

	PushView( waterHeight );
	CShadowMapReceiverScope &shadowScope = m_ShadowReceiverScope;

	pRenderContext.GetFrom( materials );
#if defined( _X360 )
	pRenderContext->PushVertexShaderGPRAllocation( 32 );
#endif

	ITexture *pSaveFrameBufferCopyTexture = pRenderContext->GetFrameBufferCopyTexture( 0 );
	pRenderContext->SetFrameBufferCopyTexture( GetPowerOfTwoFrameBufferTexture() );

	const bool bFullbright = materials->GetCurrentConfigForVideoCard().nFullbright == 1;
	const bool bMainSceneView = viewID == VIEW_MAIN && !m_bDrawWorldNormal && !building_cubemaps.GetBool() &&
		!g_pIntroData && !( m_DrawFlags & ( DF_RENDER_REFLECTION | DF_RENDER_REFRACTION ) );
	// Cheap water in the main view takes the SSR water pass: draw it after the opaque scene like the refracting path.
	const bool bCheapWaterSSR = bCheapWaterView && bMainSceneView && ( m_DrawFlags & DF_RENDER_WATER ) &&
		( m_DrawFlags & DF_DRAW_ENTITITES ) && r_drawopaqueworld.GetBool() &&
		pRenderContext->GetRenderTarget() == nullptr && SSRDX12_WaterEnabled();
	if ( bCheapWaterSSR )
		m_DrawFlags &= ~DF_RENDER_WATER;
	const bool bWaterFrameBuffer = ( m_DrawFlags & DF_ABOVEWATER_RENDERING_HACK ) != 0;
	pRenderContext.SafeRelease();

	if ( shadowScope.CanDraw() )
	{
		const bool bDrawEntities = ( m_DrawFlags & DF_DRAW_ENTITITES ) != 0;

		if ( bWaterFrameBuffer )
		{
			pRenderContext.GetFrom( materials );
			pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_L4D2_WRITE_WATER_FOG_TO_DESTALPHA, 1 );
			pRenderContext.SafeRelease();
		}

		const bool drawCards = bDrawEntities && !m_bDrawWorldNormal && !building_cubemaps.GetBool() &&
		    ( viewID == VIEW_MAIN || viewID == VIEW_REFLECTION || viewID == VIEW_REFRACTION || viewID == VIEW_MONITOR );
		const int previousCards = DetailObjectSystem()->PrepareGpuView( bMainSceneView, m_pWorldListInfo->m_pLeafDataList,
		    drawCards ? m_pWorldListInfo->m_LeafCount : 0, m_pMainView->BuildWorldListsNumber(),
		    m_pRenderablesList->m_DetailFade, CurrentViewOrigin(), GetFrustum() );

		// Use the normal world/model submission, never the flashlight shadow list or shadow-LOD studio path.
		// The backend changes only pixel coverage/color writes, so vertex transforms, skinning, flex and LOD match.
		bool bDepthPrepass = false;
		// Underwater refraction shades the clipped above-water world forward at full resolution.
		// It clears its own depth on the backbuffer; glass and waterline intersection views do not.
		const bool bRefractPrepass = viewID == VIEW_REFRACTION && bDrawEntities && ( m_DrawFlags & DF_CLIP_BELOW ) &&
			!( m_DrawFlags & ( DF_RENDER_REFLECTION | DF_RENDER_REFRACTION ) ) && !m_bDrawWorldNormal &&
			!building_cubemaps.GetBool() && !g_pIntroData && nativeView && nativeView->GetSceneTargets().sampleCount == 1;
		if ( ( bMainSceneView || bRefractPrepass ) && nativeView && SceneDX12_DepthPrepassEnabled() )
		{
			CMatRenderContextPtr pDepthContext( materials );
			if ( pDepthContext->GetRenderTarget() == nullptr )
			{
				PIXEVENT( pDepthContext, "Opaque depth prepass" );
				const RenderPassStateDX12 pass = nativeView->GetPassState();
				RenderPassStateDX12 depth = pass;
				depth.pass = RenderPassDX12::DepthOnly;
				nativeView->SetPassState( depth );
				// Viewmodels first: neither the rest of this prepass nor the scene then shades under them.
				if ( bMainSceneView )
					m_pMainView->DrawViewModelDepthPrepass();
				if ( r_drawopaqueworld.GetBool() )
				{
					const unsigned long flags = BuildEngineDrawWorldListFlags( m_DrawFlags | DF_SKIP_WORLD_DECALS_AND_OVERLAYS ) &
						~( DRAWWORLDLISTS_DRAW_SKYBOX | DRAWWORLDLISTS_DRAW_WATERSURFACE );
					render->DrawWorldLists( pDepthContext, m_pWorldRenderList, flags, waterZAdjust );
				}
				if ( bDrawEntities )
					DrawOpaqueRenderables( false );
				nativeView->SetPassState( pass );
				nativeView->OverrideDepthFunc( true, SHADER_DEPTHFUNC_EQUAL );
				bDepthPrepass = true;
			}
		}

		CMatRenderContextPtr pEffectContext( materials );
		IMatRenderContextDX12 *pNativeScene = nullptr;
		bool bContacts = false, bSSR = false;
		const bool bBounce = bDrawEntities && bMainSceneView && !bFullbright && ScreenSpaceDX12_WantsBounce();
		if ( bDrawEntities && bMainSceneView && !pEffectContext->GetRenderTarget() )
		{
			pNativeScene = ScreenSpaceDX12_NativeContext( pEffectContext );
			if ( pNativeScene )
			{
				Vector forward;
				AngleVectors( angles, &forward );
				bContacts = !bFullbright && ScreenSpaceDX12_BeginEffects( pEffectContext, origin, forward );
				bSSR = SSRDX12_Enabled();
			}
		}
		if ( pNativeScene && bContacts )
		{
			PIXEVENT( pEffectContext, "World contact depth" );
			if ( ScreenSpaceDX12_BeginContacts( pEffectContext, false, m_pMainView->ViewModelDepthInScene() != NULL, bDepthPrepass ) )
			{
				DrawWorld( waterZAdjust );
				DrawOpaqueRenderables( false );
			}
			ScreenSpaceDX12_EndContacts( pEffectContext );
		}

		const int gbufferDebug = pNativeScene && !ScreenSpaceDX12_ContactDebug() ? PBRDebugDX12_GBufferChannel() : 0;
		// The main opaque pass writes the PBR G-buffer and leaves its realtime light to the deferred pass below. A
		// multisampled scene has no per-sample deferred pass: its receivers stay forward.
		const bool bDeferred = pNativeScene && !bFullbright && pNativeScene->GetSceneTargets().sampleCount == 1;
		const bool bAlbedoGuide = pNativeScene && ( bBounce || UpscalerDX12_RayReconstructionView() );
		const bool bGBuffer = pNativeScene && ( bDeferred || bSSR || bAlbedoGuide || gbufferDebug ) &&
			SceneDX12_BeginGBuffer( pEffectContext, pNativeScene, bSSR, bDeferred, bAlbedoGuide );

		Begin360ZPass();
		m_DrawFlags |= DF_SKIP_WORLD_DECALS_AND_OVERLAYS;
		{
			PIXEVENT( pEffectContext, "Opaque world surfaces" );
			DrawWorld( waterZAdjust );
		}
		m_DrawFlags &= ~DF_SKIP_WORLD_DECALS_AND_OVERLAYS;

		bool bUnderWaterView = ( ( m_DrawFlags & DF_CLIP_Z ) && !( m_DrawFlags & DF_CLIP_BELOW ) );
		if ( bUnderWaterView )
		{
			DrawWaterFogFarPlane( flWaterFogEnd );
		}

		CUtlVector< CClientRenderablesList::CEntry > motionEntries;
		const bool bMotionVectors = bDrawEntities && viewID == VIEW_MAIN && !m_bDrawWorldNormal &&
			MotionVectorsDX12_Enabled() && !building_cubemaps.GetBool();
		if ( bMotionVectors )
			CollectMotionVectorRenderables( motionEntries );
		if ( bDrawEntities )
		{
			PIXEVENT( pEffectContext, "Opaque entities and props" );
			DrawOpaqueRenderables( false );
		}
		End360ZPass();		// DrawOpaqueRenderables currently already calls End360ZPass. No harm in calling it again to make sure we're always ending it

		if ( bGBuffer && bDeferred )
		{
			const auto opaque = pNativeScene->GetPassState();
			auto decals = opaque;
			decals.pass = RenderPassDX12::MaterialDecals;
			pNativeScene->SetPassState( decals );
			{
				PIXEVENT( pEffectContext, "Material decals" );
				m_DrawFlags |= DF_SKIP_WORLD;
				DrawWorld( waterZAdjust );
				m_DrawFlags &= ~DF_SKIP_WORLD;
			}
			pNativeScene->SetPassState( opaque );
			SceneDX12_BeginForwardDecals( pEffectContext, pNativeScene );
		}

		// Only draw decals on opaque surfaces after now. Benefit is two-fold: Early Z benefits on PC, and
		// we're pulling out stuff that uses the dynamic VB from the 360 Z pass
		// (which can lead to rendering corruption if we overflow the dyn. VB ring buffer).
		m_DrawFlags |= DF_SKIP_WORLD;
		DrawWorld( waterZAdjust );
		m_DrawFlags &= ~DF_SKIP_WORLD;

		if ( bGBuffer )
			SceneDX12_EndGBuffer( pEffectContext, pNativeScene );
		if ( bDepthPrepass )
			nativeView->OverrideDepthFunc( false );
		if ( bMotionVectors )
			DrawMotionVectors( motionEntries );
		DetailObjectSystem()->EndGpuView( previousCards );

		if ( bWaterFrameBuffer || bCheapWaterSSR )
		{
			PIXEVENT( pEffectContext, "Water surface and refraction copy" );
			pRenderContext.GetFrom( materials );
			if ( bWaterFrameBuffer )
				pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_L4D2_WRITE_WATER_FOG_TO_DESTALPHA, 0 );

			Rect_t viewportRect;
			viewportRect.x = x; viewportRect.y = y; viewportRect.width = width; viewportRect.height = height;

			static bool bToolsMode = !IsX360() && ( CommandLine()->CheckParm( "-tools" ) != NULL );

			// copy the backbuffer to the refract render target.
			ITexture *pOpaqueColor = NULL;
			if ( bToolsMode )
			{
				// Copy from the SFM subrect to the whole power of two frame buffer texture. Tools downsample into a
				// different rectangle; only the full-size copy aligns one-to-one with depth.
				pRenderContext->CopyRenderTargetToTextureEx( GetPowerOfTwoFrameBufferTexture(), 0, &viewportRect, NULL );
			}
			else
			{
				pOpaqueColor = GetFullFrameFrameBufferTexture( 0 );
				pRenderContext->CopyRenderTargetToTextureEx( pOpaqueColor, 0, &viewportRect, &viewportRect );
			}
			const bool bWaterScope = pNativeScene && bSSR && r_drawopaqueworld.GetBool();
			if ( bWaterScope )
				SSRDX12_BeginWater( pRenderContext, *pNativeScene, pOpaqueColor );
			pRenderContext.SafeRelease( );

			// Render the water surface only here.
			int nSaveDrawFlags = m_DrawFlags;
			if ( bWaterFrameBuffer )
			{
				m_DrawFlags = DF_RENDER_WATER | DF_FUDGE_UP | DF_NO_Z_PREPASS;
				shadowmgr->PushSinglePassFlashlightStateEnabled( true );
				DrawWorld( waterZAdjust );
				shadowmgr->PopSinglePassFlashlightStateEnabled();
			}
			else
			{
				m_DrawFlags = DF_RENDER_WATER;
				DrawWorld( waterZAdjust );
			}
			if ( bWaterScope )
				SSRDX12_EndWater( *pNativeScene );
			m_DrawFlags = nSaveDrawFlags | ( bCheapWaterSSR ? DF_RENDER_WATER : 0 );
		}

		// Draw volumetrics for shadowed flashlights
		if ( r_flashlightvolumetrics.GetBool() && !r_flashlightvolumetricsdrawnatend.GetBool() && ( viewID != VIEW_SHADOW_DEPTH_TEXTURE ) && !m_bDrawWorldNormal )
		{
			g_pClientShadowMgr->DrawVolumetrics();
		}

		DrawDeferredSkybox( viewID );

		if ( !m_bDrawWorldNormal )
		{
			if ( bDrawEntities )
			{
				// GTAO over the complete opaque scene, before any translucency; the client latches repeats within a frame. The
				// AO term is computed before SSR, which occludes its reflected hits with it, and applied after SSR's correction.
				const bool bGtao = bMainSceneView && !bFullbright && !ScreenSpaceDX12_ContactDebug() && GTAODX12_Enabled();
				if ( bGtao )
				{
					CMatRenderContextPtr pGtaoContext( materials );
					PIXEVENT( pGtaoContext, "GTAO compute" );
					GTAODX12_Compute( pGtaoContext, m_pMainView->ViewModelDepthInScene() );
				}
				if ( pNativeScene )
				{
					if ( bBounce )
						ScreenSpaceDX12_DrawBounce( pEffectContext, false );
					if ( bSSR )
						SSRDX12_Draw( pEffectContext, *pNativeScene, bMotionVectors );
					ScreenSpaceDX12_ClearContacts( pEffectContext );
				}
				if ( bGtao )
				{
					CMatRenderContextPtr pGtaoContext( materials );
					PIXEVENT( pGtaoContext, "GTAO apply" );
					GTAODX12_Apply( pGtaoContext );
				}
				// mat_pbr_showgbuffer replaces the opaque scene color with the selected G-buffer channel (after GTAO, so AO does not tint it).
				if ( bGBuffer && gbufferDebug )
					PBRDebugDX12_Dispatch( gbufferDebug );

				{
					PIXEVENT( pEffectContext, "Translucent world and entities" );
					if ( pNativeScene )
						SSRDX12_BeginForward( pEffectContext, *pNativeScene, false );
					DrawTranslucentRenderables( false, false );
					DrawNoZBufferTranslucentRenderables();
					if ( pNativeScene )
						SSRDX12_EndForward( *pNativeScene );
				}
			}
			else
			{
				PIXEVENT( pEffectContext, "Translucent world brushes" );
				// Draw translucent world brushes only, no entities
				DrawTranslucentWorldInLeaves( false );
			}
		}
	}

	// issue the pixel visibility tests for sub-views
	if ( !IsMainView( CurrentViewID() ) && CurrentViewID() != VIEW_INTRO_CAMERA )
	{
		PixelVisibility_EndCurrentView();
	}

	pRenderContext.GetFrom( materials );
	pRenderContext->SetFrameBufferCopyTexture( pSaveFrameBufferCopyTexture );
	// Use the still-active receiver lighting packet after the last scene draw.
	if ( bMainSceneView && !bFullbright && shadowScope.CanDraw() )
		ScreenSpaceDX12_DrawVolumetrics( pRenderContext );
	shadowScope.Finish();
	PopView();
	if ( nativeView )
		nativeView->SetPassState( savedPass );

	m_DrawFlags = iDrawFlagsBackup;

	g_CurrentViewID = savedViewID;

#if defined( _X360 )
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}

//-----------------------------------------------------------------------------
// Draws the scene when there's no water or only cheap water
//-----------------------------------------------------------------------------
void CSimpleWorldView::Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t &waterInfo, ViewCustomVisibility_t *pCustomVisibility )
{
	BaseClass::Setup( view );

	m_ClearFlags = nClearFlags;
	m_DrawFlags = DF_DRAW_ENTITITES;

	if ( !waterInfo.m_bOpaqueWater )
	{
		m_DrawFlags |= DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER;
	}
	else
	{
		bool bViewIntersectsWater = DoesViewPlaneIntersectWater( fogInfo.m_flWaterHeight, fogInfo.m_nVisibleFogVolume );
		if( bViewIntersectsWater )
		{
			// have to draw both sides if we can see both.
			m_DrawFlags |= DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER;
		}
		else if ( fogInfo.m_bEyeInFogVolume )
		{
			m_DrawFlags |= DF_RENDER_UNDERWATER;
		}
		else
		{
			m_DrawFlags |= DF_RENDER_ABOVEWATER;
		}
	}
	if ( waterInfo.m_bDrawWaterSurface )
	{
		m_DrawFlags |= DF_RENDER_WATER;
	}

	if ( !fogInfo.m_bEyeInFogVolume && bDrawSkybox )
	{
		m_DrawFlags |= DF_DRAWSKYBOX;
	}

	m_pCustomVisibility = pCustomVisibility;
	m_fogInfo = fogInfo;
}


//-----------------------------------------------------------------------------
// Draws the scene when there's no water or only cheap water
//-----------------------------------------------------------------------------
void CSimpleWorldView::Draw()
{
	DrawSimpleWorld( CurrentViewID() );
}

void CSimpleWorldView::DrawSimpleWorld( view_id_t viewID )
{
	VPROF( "CViewRender::ViewDrawScene_NoWater" );

	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "World without planar water" );

#if defined( _X360 )
	{
		PIXEVENT( pRenderContext, "PushGPR CSimpleWorldView::Draw" );
		pRenderContext->PushVertexShaderGPRAllocation( 32 ); //lean toward pixel shader threads
	}
#endif

	pRenderContext.SafeRelease();

	DrawSetup( 0, viewID );

	if ( !m_fogInfo.m_bEyeInFogVolume )
	{
		EnableWorldFog();
	}
	else
	{
		m_ClearFlags |= VIEW_CLEAR_COLOR;

		SetFogVolumeState( m_fogInfo, false );

		pRenderContext.GetFrom( materials );

		unsigned char ucFogColor[3];
		pRenderContext->GetFogColor( ucFogColor );
		pRenderContext->ClearColor4ub( ucFogColor[0], ucFogColor[1], ucFogColor[2], 255 );
	}

	pRenderContext.SafeRelease();

	DrawExecute( 0, 0, 0.0f, !m_fogInfo.m_bEyeInFogVolume );

	pRenderContext.GetFrom( materials );
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );

#if defined( _X360 )
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CBaseWaterView::CalcWaterEyeAdjustments( const VisibleFogVolumeInfo_t &fogInfo,
											 float &newWaterHeight, float &waterZAdjust, bool bSoftwareUserClipPlane )
{
	if( !bSoftwareUserClipPlane )
	{
		newWaterHeight = fogInfo.m_flWaterHeight;
		waterZAdjust = 0.0f;
		return;
	}

	newWaterHeight = fogInfo.m_flWaterHeight;
	float eyeToWaterZDelta = origin[2] - fogInfo.m_flWaterHeight;
	float epsilon = r_eyewaterepsilon.GetFloat();
	waterZAdjust = 0.0f;
	if( fabs( eyeToWaterZDelta ) < epsilon )
	{
		if( eyeToWaterZDelta > 0 )
		{
			newWaterHeight = origin[2] - epsilon;
		}
		else
		{
			newWaterHeight = origin[2] + epsilon;
		}
		waterZAdjust = newWaterHeight - fogInfo.m_flWaterHeight;
	}

	//	Warning( "view.origin[2]: %f newWaterHeight: %f fogInfo.m_flWaterHeight: %f waterZAdjust: %f\n", 
	//		( float )view.origin[2], newWaterHeight, fogInfo.m_flWaterHeight, waterZAdjust );
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CBaseWaterView::CSoftwareIntersectionView::Setup( bool bAboveWater )
{
	BaseClass::Setup( *GetOuter() );

	m_DrawFlags = 0;
	m_DrawFlags = ( bAboveWater ) ? DF_RENDER_UNDERWATER : DF_RENDER_ABOVEWATER;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CBaseWaterView::CSoftwareIntersectionView::Draw()
{
	DrawSetup( GetOuter()->m_waterHeight, VIEW_REFRACTION );
	DrawExecute( GetOuter()->m_waterHeight, GetOuter()->m_waterZAdjust, GetOuter()->m_flWaterFogFar );
}

//-----------------------------------------------------------------------------
// Draws the scene when the view point is above the level of the water
//-----------------------------------------------------------------------------
void CAboveWaterView::Setup( const CViewSetup &view, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t& waterInfo, bool bPreserveSkyColor )
{
	BaseClass::Setup( view );

	m_bSoftwareUserClipPlane = g_pMaterialSystemHardwareConfig->UseFastClipping();

	CalcWaterEyeAdjustments( fogInfo, m_waterHeight, m_waterZAdjust, m_bSoftwareUserClipPlane );

	// BROKEN STUFF!
	if ( m_waterZAdjust == 0.0f )
	{
		m_bSoftwareUserClipPlane = false;
	}

	m_DrawFlags = DF_DRAW_ENTITITES;
	m_ClearFlags = VIEW_CLEAR_DEPTH;
	// DX12 scene: a sky-first 3D view has already written the scene color, and DF_DRAWSKYBOX only asks for another
	// 2D sky draw; otherwise give the scene a defined background. Retail (no DX12 scene system) keeps depth-only.
	if ( ScreenSpaceDX12_Available() && !waterInfo.m_bRefract && !bDrawSkybox && !bPreserveSkyColor )
		m_ClearFlags |= VIEW_CLEAR_COLOR;

#ifdef PORTAL
	if( g_pPortalRender->ShouldObeyStencilForClears() )
		m_ClearFlags |= VIEW_CLEAR_OBEY_STENCIL;
#endif

	if ( bDrawSkybox )
	{
		m_DrawFlags |= DF_DRAWSKYBOX;
	}

	m_flWaterFogFar = 0.0f;

	// draw above and beneath water, but don't draw the water surface.
	m_DrawFlags |= ( DF_RENDER_UNDERWATER | DF_RENDER_ABOVEWATER | DF_FUDGE_UP );

	/* // Disabling for now...not sure we want to do this since it might cause geometry downhill of the water surface to get clipped
	if ( ( waterInfo.m_flWaterFogFar > 0.0f ) && ( !r_novis.GetBool() ) )
	{
		m_DrawFlags |= ( DF_CLIP_Z | DF_CLIP_BELOW );
		m_flWaterFogFar = waterInfo.m_flWaterFogFar * 1.1f;	// Magic fudge factor to avoid a seam with the current water shader.
	}
	*/

	m_fogInfo = fogInfo;
	m_waterInfo = waterInfo;
}

		 
//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::Draw()
{
	VPROF( "CViewRender::ViewDrawScene_EyeAboveWater" );

	// eye is outside of water
	
	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "World above water" );
	
	// render the reflection
	if( m_waterInfo.m_bReflect )
	{
		if ( !m_waterInfo.m_bReflectSkyboxOnly )
		{
			m_ReflectionView.Setup( m_waterInfo.m_bReflectEntities, m_waterInfo.m_bReflect2DSkybox );
			m_pMainView->AddViewToScene( &m_ReflectionView );
		}
	}
	
	// This is the new path that uses a blit of the backbuffer to do water refraction.
	m_DrawFlags |= DF_ABOVEWATER_RENDERING_HACK;

	// render the world without the water surface.
	DrawSetup( m_waterHeight, CurrentViewID() );
	EnableWorldFog( m_fogInfo.m_nVisibleFogVolume );
	DrawExecute( m_waterHeight, m_waterZAdjust, 0.0f );
	
	m_DrawFlags &= ~DF_ABOVEWATER_RENDERING_HACK;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CReflectionView::Setup( bool bReflectEntities, bool bReflect2DSkybox )
{
	BaseClass::Setup( *GetOuter() );

	// Change to this line to visualize water that is in the 3d skybox.
//	m_ClearFlags = VIEW_CLEAR_DEPTH | VIEW_CLEAR_COLOR;
	m_ClearFlags = VIEW_CLEAR_DEPTH;

	// NOTE: Clearing the color is unnecessary since we're drawing the skybox
	// and dest-alpha is never used in the reflection
	m_DrawFlags = DF_RENDER_REFLECTION | DF_CLIP_Z | DF_CLIP_BELOW | 
		DF_RENDER_ABOVEWATER;

	// NOTE: This will cause us to draw the 2d skybox in the reflection 
	// (which we want to do instead of drawing the 3d skybox)
	if ( bReflect2DSkybox )
	{
		m_DrawFlags |= DF_DRAWSKYBOX;
	}

	if( bReflectEntities )
	{
		m_DrawFlags |= DF_DRAW_ENTITITES;
	}
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CReflectionView::Draw()
{
	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "Planar water reflection" );
#ifdef PORTAL
	g_pPortalRender->WaterRenderingHandler_PreReflection();
#endif

	// Store off view origin and angles and set the new view
	int nSaveViewID = CurrentViewID();
	SetupCurrentView( origin, angles, VIEW_REFLECTION );

	// Disable occlusion visualization in reflection
	bool bVisOcclusion = r_visocclusion.GetBool();
	r_visocclusion.SetValue( 0 );

	DrawSetup( GetOuter()->m_fogInfo.m_flWaterHeight, VIEW_REFLECTION, GetOuter()->m_fogInfo.m_nVisibleFogVolumeLeaf );

	EnableWorldFog();
	DrawExecute( GetOuter()->m_fogInfo.m_flWaterHeight, 0.0f, 0.0f );

	r_visocclusion.SetValue( bVisOcclusion );
	
#ifdef PORTAL
	// deal with stencil
	g_pPortalRender->WaterRenderingHandler_PostReflection();
#endif

	// finish off the view and restore the previous view.
	SetupCurrentView( origin, angles, ( view_id_t )nSaveViewID );

	// This is here for multithreading
	pRenderContext->Flush();
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CIntersectionView::Setup()
{
	BaseClass::Setup( *GetOuter() );
	m_DrawFlags = DF_RENDER_UNDERWATER | DF_CLIP_Z | DF_DRAW_ENTITITES;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CIntersectionView::Draw()
{
	DrawSetup( GetOuter()->m_fogInfo.m_flWaterHeight, VIEW_NONE );

	SetFogVolumeState( GetOuter()->m_fogInfo, true );
	SetClearColorToFogColor( );
	DrawExecute( GetOuter()->m_fogInfo.m_flWaterHeight, 0, 0.0f );
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CWaterSurfaceView::Setup()
{
	BaseClass::Setup( *GetOuter() );
	m_DrawFlags = DF_RENDER_WATER | DF_FUDGE_UP | DF_NO_Z_PREPASS;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CWaterSurfaceView::Draw()
{
	shadowmgr->PushSinglePassFlashlightStateEnabled( true );
	DrawSetup( GetOuter()->m_fogInfo.m_flWaterHeight, VIEW_NONE );
	DrawExecute( GetOuter()->m_fogInfo.m_flWaterHeight, 0, 0.0f );
	shadowmgr->PopSinglePassFlashlightStateEnabled();
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CTranslucentEntitiesAboveWaterView::Setup()
{
	BaseClass::Setup( *GetOuter() );
	m_DrawFlags = DF_DRAW_ENTITITES | DF_RENDER_ABOVEWATER;
}

void CAboveWaterView::CTranslucentEntitiesAboveWaterView::DrawExecute( float waterHeight, view_id_t viewID, float waterZAdjust, float flWaterFogEnd )
{
	int savedViewID = g_CurrentViewID;
	g_CurrentViewID = viewID;

	// Update our render view flags.
	int iDrawFlagsBackup = m_DrawFlags;
	m_DrawFlags |= m_pMainView->GetBaseDrawFlags();

	PushView( waterHeight );

	CMatRenderContextPtr pRenderContext( materials );

#if defined( _X360 )
	{
		PIXEVENT( pRenderContext, "PushGPR CAboveWaterView::CTranslucentEntitiesAboveWaterView::DrawExecute" );
		pRenderContext->PushVertexShaderGPRAllocation( 32 );
	}
#endif

	ITexture *pSaveFrameBufferCopyTexture = pRenderContext->GetFrameBufferCopyTexture( 0 );
	pRenderContext->SetFrameBufferCopyTexture( GetPowerOfTwoFrameBufferTexture() );
	pRenderContext.SafeRelease();

	if ( !m_bDrawWorldNormal )
	{
		if ( m_DrawFlags & DF_DRAW_ENTITITES )
		{
			CMatRenderContextPtr pRenderContext( materials );
			DrawTranslucentRenderables( false, false );
			DrawNoZBufferTranslucentRenderables();
		}
		else
		{
			// Draw translucent world brushes only, no entities
			DrawTranslucentWorldInLeaves( false );
		}
	}

	// issue the pixel visibility tests for sub-views
	if ( !IsMainView( CurrentViewID() ) && CurrentViewID() != VIEW_INTRO_CAMERA )
	{
		PixelVisibility_EndCurrentView();
	}

	pRenderContext.GetFrom( materials );
	pRenderContext->SetFrameBufferCopyTexture( pSaveFrameBufferCopyTexture );
	PopView();

	m_DrawFlags = iDrawFlagsBackup;

	g_CurrentViewID = savedViewID;

#if defined( _X360 )
	pRenderContext->PopVertexShaderGPRAllocation();
#endif
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CAboveWaterView::CTranslucentEntitiesAboveWaterView::Draw()
{
	DrawSetup( GetOuter()->m_fogInfo.m_flWaterHeight, VIEW_MAIN );
	DrawExecute( GetOuter()->m_fogInfo.m_flWaterHeight, VIEW_MAIN, 0, 0.0f );
}

//-----------------------------------------------------------------------------
// Draws the scene when the view point is under the level of the water
//-----------------------------------------------------------------------------
void CUnderWaterView::Setup( const CViewSetup &view, bool bDrawSkybox, const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t& waterInfo )
{
	BaseClass::Setup( view );

	m_bSoftwareUserClipPlane = g_pMaterialSystemHardwareConfig->UseFastClipping();

	CalcWaterEyeAdjustments( fogInfo, m_waterHeight, m_waterZAdjust, m_bSoftwareUserClipPlane );

	IMaterial *pWaterMaterial = fogInfo.m_pFogVolumeMaterial;
		IMaterialVar *pScreenOverlayVar = pWaterMaterial->FindVar( "$underwateroverlay", NULL, false );
		if ( pScreenOverlayVar && ( pScreenOverlayVar->IsDefined() ) )
		{
			char const *pOverlayName = pScreenOverlayVar->GetStringValue();
			if ( pOverlayName[0] != '0' )						// fixme!!!
			{
				IMaterial *pOverlayMaterial = materials->FindMaterial( pOverlayName,  TEXTURE_GROUP_OTHER );
				m_pMainView->SetWaterOverlayMaterial( pOverlayMaterial );
			}
		}
	// NOTE: We're not drawing the 2d skybox under water since it's assumed to not be visible.

	// render the world underwater
	// Clear the color to get the appropriate underwater fog color
	m_DrawFlags = DF_FUDGE_UP | DF_RENDER_UNDERWATER | DF_DRAW_ENTITITES;
	m_ClearFlags = VIEW_CLEAR_DEPTH;

	if( !m_bSoftwareUserClipPlane )
	{
		m_DrawFlags |= DF_CLIP_Z;
	}
	if ( waterInfo.m_bDrawWaterSurface )
	{
		m_DrawFlags |= DF_RENDER_WATER;
	}
	if ( !waterInfo.m_bRefract && !waterInfo.m_bOpaqueWater )
	{
		m_DrawFlags |= DF_RENDER_ABOVEWATER;
	}

	m_fogInfo = fogInfo;
	m_waterInfo = waterInfo;
	m_bDrawSkybox = bDrawSkybox;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CUnderWaterView::Draw()
{
	// FIXME: The 3d skybox shouldn't be drawn when the eye is under water

	VPROF( "CViewRender::ViewDrawScene_EyeUnderWater" );

	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "World below water" );

	if ( m_waterInfo.m_bRefract )
	{
		// render refraction (out of water)
		m_RefractionView.Setup( );
		m_pMainView->AddViewToScene( &m_RefractionView );
	}

	if ( !m_waterInfo.m_bRefract )
	{
		// clear to water fog color if we aren't rendering refraction.
		SetFogVolumeState( m_fogInfo, true );
		unsigned char ucFogColor[3];
		pRenderContext->GetFogColor( ucFogColor );
		pRenderContext->ClearColor4ub( ucFogColor[0], ucFogColor[1], ucFogColor[2], 255 );
	}

	DrawSetup( m_waterHeight, CurrentViewID() );
	SetFogVolumeState( m_fogInfo, false );
	DrawExecute( m_waterHeight, m_waterZAdjust, m_waterInfo.m_flWaterFogFar );
	m_ClearFlags = 0;

	if( m_waterZAdjust != 0.0f && m_bSoftwareUserClipPlane && m_waterInfo.m_bRefract )
	{
		m_SoftwareIntersectionView.Setup( false );
		m_SoftwareIntersectionView.Draw( );
	}
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );

}



//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CUnderWaterView::CRefractionView::Setup()
{
	BaseClass::Setup( *GetOuter() );
	// NOTE: Refraction renders into the back buffer, over the top of the 3D skybox
	// It is then blitted out into the refraction target. This is so that
	// we only have to set up 3d sky vis once, and only render it once also!
	m_DrawFlags = DF_CLIP_Z | 
		DF_CLIP_BELOW | DF_RENDER_ABOVEWATER | 
		DF_DRAW_ENTITITES;

	m_ClearFlags = VIEW_CLEAR_DEPTH;
	if ( GetOuter()->m_bDrawSkybox )
	{
		m_ClearFlags |= VIEW_CLEAR_COLOR;
		m_DrawFlags |= DF_DRAWSKYBOX | DF_CLIP_SKYBOX;
	}
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CUnderWaterView::CRefractionView::Draw()
{
	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "Underwater refraction view" );
	SetFogVolumeState( GetOuter()->m_fogInfo, true );
	unsigned char ucFogColor[3];
	pRenderContext->GetFogColor( ucFogColor );
	pRenderContext->ClearColor4ub( ucFogColor[0], ucFogColor[1], ucFogColor[2], 255 );

	DrawSetup( GetOuter()->m_waterHeight, VIEW_REFRACTION );

	EnableWorldFog();
	DrawExecute( GetOuter()->m_waterHeight, GetOuter()->m_waterZAdjust, GetOuter()->m_flWaterFogFar );

	Rect_t viewportRect;
	pRenderContext->GetViewport( viewportRect.x, viewportRect.y, viewportRect.width, viewportRect.height );

	static bool bToolsMode = !IsX360() && ( CommandLine()->CheckParm( "-tools" ) != NULL );

	// copy the backbuffer to the refract render target.
	if ( bToolsMode )
	{
		// Copy from the SFM subrect to the whole power of two frame buffer texture.
		pRenderContext->CopyRenderTargetToTextureEx( GetPowerOfTwoFrameBufferTexture(), 0, &viewportRect, NULL );
	}
	else
	{
		pRenderContext->CopyRenderTargetToTextureEx( GetFullFrameFrameBufferTexture( 0 ), 0, &viewportRect, &viewportRect );
	}

}


//-----------------------------------------------------------------------------
//
// Reflective glass view starts here
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Draws the scene when the view contains reflective glass
//-----------------------------------------------------------------------------
void CReflectiveGlassView::Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, 
	const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t &waterInfo, const cplane_t &reflectionPlane )
{
	BaseClass::Setup( view, nClearFlags, bDrawSkybox, fogInfo, waterInfo, NULL );
	m_ReflectionPlane = reflectionPlane;
}


bool CReflectiveGlassView::AdjustView( float flWaterHeight )
{
	ITexture *pTexture = GetWaterReflectionTexture();
		   
	// Use the aspect ratio of the main view! So, don't recompute it here
	x = y = 0;
	width = pTexture->GetActualWidth();
	height = pTexture->GetActualHeight();

	// Reflect the camera origin + vectors around the reflection plane 
	float flDist = DotProduct( origin, m_ReflectionPlane.normal ) - m_ReflectionPlane.dist;
	VectorMA( origin, - 2.0f * flDist, m_ReflectionPlane.normal, origin );

	Vector vecForward, vecUp;
	AngleVectors( angles, &vecForward, NULL, &vecUp );

	float flDot = DotProduct( vecForward, m_ReflectionPlane.normal );
	VectorMA( vecForward, - 2.0f * flDot, m_ReflectionPlane.normal, vecForward );

	flDot = DotProduct( vecUp, m_ReflectionPlane.normal );
	VectorMA( vecUp, - 2.0f * flDot, m_ReflectionPlane.normal, vecUp );

	VectorAngles( vecForward, vecUp, angles );
	return true;
}

void CReflectiveGlassView::PushView( float waterHeight )
{
	CMatRenderContextPtr pRenderContext( materials );
	render->Push3DView( pRenderContext, *this, m_ClearFlags, GetWaterReflectionTexture(), GetFrustum() );
	 
	Vector4D plane;
	VectorCopy( m_ReflectionPlane.normal, plane.AsVector3D() );
	plane.w = m_ReflectionPlane.dist + 0.1f;

	pRenderContext->PushCustomClipPlane( plane.Base() );
}

void CReflectiveGlassView::PopView( )
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->PopCustomClipPlane( );
	render->PopView( pRenderContext, GetFrustum() );
}


//-----------------------------------------------------------------------------
// Renders reflective or refractive parts of glass
//-----------------------------------------------------------------------------
void CReflectiveGlassView::Draw()
{
	VPROF( "CReflectiveGlassView::Draw" );

	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "CReflectiveGlassView::Draw" );

	// Disable occlusion visualization in reflection
	bool bVisOcclusion = r_visocclusion.GetBool();
	r_visocclusion.SetValue( 0 );
				   
	DrawSimpleWorld( VIEW_REFLECTION );

	r_visocclusion.SetValue( bVisOcclusion );

	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );
	pRenderContext->Flush();
}



//-----------------------------------------------------------------------------
// Draws the scene when the view contains reflective glass
//-----------------------------------------------------------------------------
void CRefractiveGlassView::Setup( const CViewSetup &view, int nClearFlags, bool bDrawSkybox, 
	const VisibleFogVolumeInfo_t &fogInfo, const WaterRenderInfo_t &waterInfo, const cplane_t &reflectionPlane )
{
	BaseClass::Setup( view, nClearFlags, bDrawSkybox, fogInfo, waterInfo, NULL );
	m_ReflectionPlane = reflectionPlane;
}


bool CRefractiveGlassView::AdjustView( float flWaterHeight )
{
	ITexture *pTexture = GetWaterRefractionTexture();

	// Use the aspect ratio of the main view! So, don't recompute it here
	x = y = 0;
	width = pTexture->GetActualWidth();
	height = pTexture->GetActualHeight();
	return true;
}


void CRefractiveGlassView::PushView( float waterHeight )
{
	CMatRenderContextPtr pRenderContext( materials );
	render->Push3DView( pRenderContext, *this, m_ClearFlags, GetWaterRefractionTexture(), GetFrustum() );

	Vector4D plane;
	VectorMultiply( m_ReflectionPlane.normal, -1, plane.AsVector3D() );
	plane.w = -m_ReflectionPlane.dist + 0.1f;

	pRenderContext->PushCustomClipPlane( plane.Base() );
}


void CRefractiveGlassView::PopView( )
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->PopCustomClipPlane( );
	render->PopView( pRenderContext, GetFrustum() );
}



//-----------------------------------------------------------------------------
// Renders reflective or refractive parts of glass
//-----------------------------------------------------------------------------
void CRefractiveGlassView::Draw()
{
	VPROF( "CRefractiveGlassView::Draw" );

	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "CRefractiveGlassView::Draw" );

	DrawSimpleWorld( VIEW_REFRACTION );

	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );
	pRenderContext->Flush();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void FrustumCache_t::Add( const CViewSetup *pView, int iSlot )
{
	// Check for a valid view setup.
	if ( !pView )
		return;

	// Create the perspective frustum.
	GeneratePerspectiveFrustum( pView->origin, pView->angles, pView->zNear, pView->zFar, pView->fov, pView->m_flAspectRatio, m_Frustums[iSlot] );
}
