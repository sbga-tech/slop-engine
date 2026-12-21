//========= Copyright Valve Corporation, All rights reserved. ============//
#include "cbase.h"
#include "deferred/deferred_lights.h"
#include "deferred/light_editor.h"
#include "shadowmaps_dx12.h"
#include "iclientshadowmgr.h"
#include "view.h"
#include "KeyValues.h"
#include "fmtstr.h"
#include "filesystem.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "deferred/light_editor_map.inl"
#include "deferred/light_editor_camera.inl"
#include "deferred/light_editor_bake.inl"
#include "deferred/light_editor_ui.inl"

static Vector LightPlacement( float setback = 0.0f );
#include "deferred/light_editor.inl"

#include "tier0/strict_warnings.h"
#include "tier0/memdbgon.h"

// The client thread owns projector handles and the packed, non-projector upload list.
static CUtlVector<ClientShadowHandle_t> s_Cookies;
static CUtlVector<DeferredLight_t> s_LocalLights;

static void FillCookieState( const DeferredLight_t &light, FlashlightState_t &state )
{
	Vector forward, right, up;
	AngleVectors( light.angles, &forward, &right, &up );
	BasisToQuaternion( forward, right, up, state.m_quatOrientation );
	state.m_vecLightOrigin = light.origin;
	state.m_fHorizontalFOVDegrees = light.outerCone * 2.0f;
	state.m_fVerticalFOVDegrees = state.m_fHorizontalFOVDegrees;
	state.m_NearZ = 4.0f;
	state.m_FarZ = light.radius > state.m_NearZ ? light.radius : state.m_NearZ + 1.0f;
	// Projectors use C + L/d + Q/d², unlike map lights' 1/(C + L*d + Q*d²).
	// Match the map brightness at the 100-unit reference distance.
	const float reference = DotProduct( light.attenuation, Vector( 1, 100, 10000 ) );
	state.m_fConstantAtten = light.attenuation.x / reference;
	state.m_fLinearAtten = light.attenuation.y * 10000.0f / reference;
	state.m_fQuadraticAtten = light.attenuation.z * 1.0e8f / reference;
	const float scale = ( g_pMaterialSystemHardwareConfig->GetHDREnabled() ? 0.25f : 2.0f ) *
		( g_pMaterialSystemHardwareConfig->UsesSRGBCorrectBlending() ? 2.5f : 1.0f );
	Vector rgb = light.color * ( light.intensity / ( reference * scale ) );
	state.m_Color[0] = rgb.x;
	state.m_Color[1] = rgb.y;
	state.m_Color[2] = rgb.z;
	state.m_Color[3] = 0;
	state.m_bEnableShadows = light.shadow;
	state.m_bVolumetric = light.volumetric;
	state.m_flShadowSlopeScaleDepthBias = g_pMaterialSystemHardwareConfig->GetShadowSlopeScaleDepthBias();
	state.m_flShadowDepthBias = g_pMaterialSystemHardwareConfig->GetShadowDepthBias();
	state.m_pSpotlightTexture = materials->FindTexture( light.cookie, TEXTURE_GROUP_OTHER, false );
	state.m_nSpotlightTextureFrame = 0;
}

CDeferredLightManager::CDeferredLightManager() : CAutoGameSystemPerFrame( "DeferredLightManager" ),
	m_NextId( 1 ), m_Dirty( true )
{
}

static CDeferredLightManager g_DeferredLights;

CDeferredLightManager &DeferredLights()
{
	return g_DeferredLights;
}

bool CDeferredLightManager::MapFile( char *path, int pathBytes ) const
{
	const char *level = engine->GetLevelName();
	if ( !level || !level[0] )
		return false;
	char base[MAX_PATH];
	Q_FileBase( level, base, sizeof( base ) );
	if ( !base[0] )
		return false;
	Q_snprintf( path, pathBytes, "maps/%s_lights.txt", base );
	return true;
}

static void SetLegacyFalloff( DeferredLight_t &light )
{
	light.attenuation.Init( 0, 0, 1 );
	light.exponent = 1;
	light.capDist = 1.0e22f;
	light.startFade = light.radius * 0.8f;
	light.endFade = light.radius;
}

DeferredLight_t &CDeferredLightManager::Add( const DeferredLight_t &light )
{
	int index = m_Lights.AddToTail( light );
	DeferredLight_t &stored = m_Lights[index];
	stored.id = m_NextId++;
	SetLegacyFalloff( stored );
	Invalidate();
	return stored;
}

DeferredLight_t *CDeferredLightManager::Find( int id )
{
	for ( int i = 0; i < m_Lights.Count(); ++i )
	{
		if ( m_Lights[i].id == id )
			return &m_Lights[i];
	}
	return NULL;
}

bool CDeferredLightManager::Load()
{
	Invalidate();
	m_Lights.RemoveAll();
	m_NextId = 1;
	char path[MAX_PATH];
	if ( !MapFile( path, sizeof( path ) ) )
		return false;
	KeyValues *root = new KeyValues( "lights" );
	if ( !root->LoadFromFile( filesystem, path, "GAME" ) )
	{
		root->deleteThis();
		return false;
	}
	for ( KeyValues *sub = root->GetFirstSubKey(); sub; sub = sub->GetNextKey() )
	{
		if ( Q_stricmp( sub->GetName(), "light" ) )
			continue;
		DeferredLight_t light;
		memset( &light, 0, sizeof( light ) );
		sscanf( sub->GetString( "origin", "0 0 0" ), "%f %f %f", &light.origin.x, &light.origin.y, &light.origin.z );
		sscanf( sub->GetString( "angles", "0 0 0" ), "%f %f %f", &light.angles.x, &light.angles.y, &light.angles.z );
		sscanf( sub->GetString( "color", "1 1 1" ), "%f %f %f", &light.color.x, &light.color.y, &light.color.z );
		light.intensity = sub->GetFloat( "intensity", 10000 );
		light.radius = sub->GetFloat( "radius", 256 );
		light.innerCone = sub->GetFloat( "innerCone", 20 );
		light.outerCone = sub->GetFloat( "outerCone", 45 );
		light.spot = sub->GetInt( "spot" ) != 0;
		light.shadow = sub->GetInt( "shadow", 1 ) != 0;
		light.volumetric = sub->GetInt( "volumetric", 0 ) != 0;
		V_strncpy( light.cookie, sub->GetString( "cookie", "" ), sizeof( light.cookie ) );
		light.id = sub->GetInt( "id", 0 );
		if ( light.id <= 0 || Find( light.id ) )
			light.id = m_NextId++;
		else if ( light.id >= m_NextId )
			m_NextId = light.id + 1;
		SetLegacyFalloff( light );
		m_Lights.AddToTail( light );
	}
	root->deleteThis();
	return true;
}

bool CDeferredLightManager::Save()
{
	char path[MAX_PATH];
	if ( !MapFile( path, sizeof( path ) ) )
		return false;
	KeyValues *root = new KeyValues( "lights" );
	for ( int i = 0; i < m_Lights.Count(); ++i )
	{
		const DeferredLight_t &light = m_Lights[i];
		KeyValues *sub = new KeyValues( "light" );
		root->AddSubKey( sub );
		sub->SetString( "origin", CFmtStr( "%f %f %f", light.origin.x, light.origin.y, light.origin.z ) );
		sub->SetString( "angles", CFmtStr( "%f %f %f", light.angles.x, light.angles.y, light.angles.z ) );
		sub->SetString( "color", CFmtStr( "%f %f %f", light.color.x, light.color.y, light.color.z ) );
		sub->SetFloat( "intensity", light.intensity );
		sub->SetFloat( "radius", light.radius );
		sub->SetFloat( "innerCone", light.innerCone );
		sub->SetFloat( "outerCone", light.outerCone );
		sub->SetInt( "spot", light.spot ? 1 : 0 );
		sub->SetInt( "shadow", light.shadow ? 1 : 0 );
		sub->SetInt( "volumetric", light.volumetric ? 1 : 0 );
		sub->SetString( "cookie", light.cookie );
		sub->SetInt( "id", light.id );
	}
	CUtlBuffer buf( 0, 0, CUtlBuffer::TEXT_BUFFER );
	root->RecursiveSaveToFile( buf, 0 );
	root->deleteThis();
	filesystem->CreateDirHierarchy( "maps", "GAME" );
	return filesystem->WriteFile( path, "GAME", buf );
}

void CDeferredLightManager::DestroyCookies()
{
	for ( int i = 0; i < s_Cookies.Count(); ++i )
		g_pClientShadowMgr->DestroyFlashlight( s_Cookies[i] );
	s_Cookies.RemoveAll();
}

void CDeferredLightManager::UpdateCookies()
{
	s_LocalLights.RemoveAll();
	int used = 0;
	auto publish = [&]( const CUtlVector<DeferredLight_t> &lights )
	{
		for ( const DeferredLight_t &light : lights )
		{
			if ( light.omit ) continue;
			if ( !light.spot || !light.cookie[0] )
			{
				s_LocalLights.AddToTail( light );
				continue;
			}
			FlashlightState_t state;
			FillCookieState( light, state );
			if ( IsErrorTexture( state.m_pSpotlightTexture ) )
			{
				Warning( "Light editor: missing cookie %s; using untextured spot\n", light.cookie );
				s_LocalLights.AddToTail( light );
				continue;
			}
			if ( used == s_Cookies.Count() )
			{
				ClientShadowHandle_t handle = g_pClientShadowMgr->CreateFlashlight( state );
				if ( handle == CLIENTSHADOW_INVALID_HANDLE )
				{
					s_LocalLights.AddToTail( light );
					continue;
				}
				s_Cookies.AddToTail( handle );
			}
			else
				g_pClientShadowMgr->UpdateFlashlightState( s_Cookies[used], state );
			g_pClientShadowMgr->SetFlashlightLightWorld( s_Cookies[used], true );
			g_pClientShadowMgr->UpdateProjectedTexture( s_Cookies[used++], true );
		}
	};
	if ( LightEditor::Active() )
		publish( LightEditor::s_Map.runtime );
	else
	{
		publish( m_Lights );
		publish( LightEditor::s_BakedCookies );
	}
	while ( s_Cookies.Count() > used )
	{
		g_pClientShadowMgr->DestroyFlashlight( s_Cookies.Tail() );
		s_Cookies.RemoveMultipleFromTail( 1 );
	}
	ShadowMapsDX12_SetDynamicLights( s_LocalLights.Base(), s_LocalLights.Count() );
}

void CDeferredLightManager::LevelInitPostEntity()
{
	Load();
}

void CDeferredLightManager::LevelShutdownPreEntity()
{
	LightEditor::BakeLevelShutdown();
	LightEditor::Close();
	DestroyLightEditorPanels();
	LightEditor::s_BakedEdits.Purge();
	LightEditor::s_BakedCookies.Purge();
	LightEditor::s_DisabledBeams.Purge();
	s_LocalLights.Purge();
	DestroyCookies();
	m_Lights.RemoveAll();
	m_NextId = 1;
	ShadowMapsDX12_SetDynamicLights( NULL, 0 );
}

void CDeferredLightManager::Update( float frametime )
{
	static ConVarRef cheats( "sv_cheats" );
	if ( LightEditor::Active() && !cheats.GetBool() ) LightEditor::Close();
	// Closing the console or pause menu can queue an unpause after entering the editor.
	if ( LightEditor::Active() && !engine->IsPaused() ) LightEditor::PauseHost();
	if ( LightEditor::Active() ) UpdateEditorWindows();
	if ( !m_Dirty ) return;
	m_Dirty = false;
	UpdateCookies();
}

static Vector LightPlacement( float setback )
{
	Vector forward;
	AngleVectors( MainViewAngles( GET_ACTIVE_SPLITSCREEN_SLOT() ), &forward );
	const Vector start = MainViewOrigin( GET_ACTIVE_SPLITSCREEN_SLOT() );
	trace_t tr;
	UTIL_TraceLine( start, start + forward * 4096.0f, MASK_SOLID_BRUSHONLY, NULL, COLLISION_GROUP_NONE, &tr );
	if ( tr.fraction == 1.0f ) return start + forward * 128.0f;
	return tr.endpos + tr.plane.normal * 8.0f - forward * MIN( setback, 2048.0f * tr.fraction );
}

static void DeferredLightAdd()
{
	DeferredLight_t light;
	memset( &light, 0, sizeof( light ) );
	light.origin = LightPlacement();
	light.angles = MainViewAngles( GET_ACTIVE_SPLITSCREEN_SLOT() );
	light.color.Init( 1, 1, 1 );
	light.intensity = 10000;
	light.radius = 256;
	light.innerCone = 20;
	light.outerCone = 45;
	light.spot = false;
	light.shadow = true;
	DeferredLight_t &added = DeferredLights().Add( light );
	Msg( "deferred_light_add: id %d at %.0f %.0f %.0f\n", added.id, added.origin.x, added.origin.y, added.origin.z );
}

static void DeferredLightsSaveCmd()
{
	char path[MAX_PATH];
	if ( DeferredLights().MapFile( path, sizeof( path ) ) && DeferredLights().Save() )
		Msg( "deferred_lights_save: wrote %s\n", path );
	else
		Warning( "deferred_lights_save: failed\n" );
}

static void DeferredLightsReloadCmd()
{
	if ( DeferredLights().Load() )
		Msg( "deferred_lights_reload: %d lights\n", DeferredLights().Lights().Count() );
	else
		Warning( "deferred_lights_reload: no lights file for this map\n" );
}

ConCommand deferred_light_add( "deferred_light_add", DeferredLightAdd, "Place a light at the crosshair" );
ConCommand deferred_lights_save( "deferred_lights_save", DeferredLightsSaveCmd, "Save this map's lights" );
ConCommand deferred_lights_reload( "deferred_lights_reload", DeferredLightsReloadCmd, "Reload this map's lights" );
