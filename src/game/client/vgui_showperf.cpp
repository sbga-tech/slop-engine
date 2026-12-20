//========= Copyright Valve Corporation, All rights reserved. ============//
// Purpose: cl_showperf performance meter: map and enhanced-lighting state, FPS, frame/CPU/GPU statistics,
// upscaler and frame-generation state, and the GPU pass breakdown. The retail cl_showfps panel is unchanged.
//=====================================================================================//

#include "cbase.h"
#include "ifpspanel.h"
#ifdef _WIN32
#include "winlite.h"
#endif
#include <math.h>
#include <vgui_controls/Panel.h>
#include "view.h"
#include <vgui/IVGui.h>
#include "VGuiMatSurface/IMatSystemSurface.h"
#include <vgui_controls/Controls.h>
#include <vgui/ISurface.h>
#include <vgui/IScheme.h>
#include <vgui/IPanel.h>
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "../common/xbox/xboxstubs.h"
#include "tier0/cpumonitoring.h"
#include "util_shared.h"
#include "framegen_dx12.h"
#include "upscaler_dx12.h"
#include "shadowmaps_dx12.h"
#include "shaderapi/ishaderapidx12.h"
#include "../../materialsystem/mod_impl/imatgpu_dx12.h"

#include "tier0/memdbgon.h"

static ConVar cl_showperf( "cl_showperf", "0", FCVAR_ARCHIVE,
	"Performance: 0 off, 1 map and FPS, 2 graphs, 3 texture streaming and GPU breakdown" );

static IShaderAPIDX12 *GetShaderAPIDX12ForPerf()
{
	static bool s_bResolved = false;
	static IShaderAPIDX12 *s_pShaderAPIDX12 = nullptr;
	if ( !s_bResolved )
	{
		s_bResolved = true;
		CreateInterfaceFn factory = Sys_GetFactory( "shaderapidx12" );
		s_pShaderAPIDX12 = factory ? static_cast<IShaderAPIDX12 *>( factory( SHADERAPIDX12_INTERFACE_VERSION, nullptr ) ) : nullptr;
	}
	return s_pShaderAPIDX12;
}

static IMaterialSystemDX12 *GetMaterialSystemDX12ForPerf()
{
	static IMaterialSystemDX12 *const s_pMaterialSystemDX12 =
		static_cast<IMaterialSystemDX12 *>( materials->QueryInterface( MATERIALSYSTEM_DX12_INTERFACE_VERSION ) );
	return s_pMaterialSystemDX12;
}

static Color FpsMsColor( float flMs )
{
	if ( flMs < 15.0f )
		return Color( 48, 225, 96, 255 );
	if ( flMs < 22.0f )
		return Color( 255, 224, 48, 255 );
	return Color( 245, 58, 52, 255 );
}

static Color FpsPctColor( float flPct )
{
	if ( flPct < 70.0f )
		return Color( 48, 225, 96, 255 );
	if ( flPct < 90.0f )
		return Color( 255, 224, 48, 255 );
	return Color( 245, 58, 52, 255 );
}

static const char *FpsUpscalerName( int nStatus )
{
	if ( nStatus <= 0 )
		return "native";
	switch ( ( nStatus >> 8 ) & 0xff )
	{
	case 1:
	case 5: // DLSS Ray Reconstruction reports the DLSS path
		return "DLSS";
	case 2:
		return "FSR";
	case 3:
		return "XeSS";
	case 4: // SMAA T2x maps to native
	default:
		return "native";
	}
}

static void FormatScalePercent( float flScale, char *pszOut, int nOutSize )
{
	const float flPct = clamp( flScale * 100.0f, 1.0f, 100.0f );
	const float flRounded = floorf( flPct + 0.5f );
	if ( flPct >= 99.95f )
	{
		V_strncpy( pszOut, "100%", nOutSize );
	}
	else if ( fabsf( flPct - flRounded ) < 0.05f )
	{
		V_snprintf( pszOut, nOutSize, "%d%%", static_cast<int>( flRounded ) );
	}
	else
	{
		V_snprintf( pszOut, nOutSize, "%.1f%%", flPct );
	}
}
static void DrawTextWithShadow( vgui::HFont hFont, int nX, int nY, const Color &clr, const char *pszText, int nShadowOffset )
{
	wchar_t wszBuf[256];
	int nLen = 0;
	for ( ; pszText[nLen] && nLen < ARRAYSIZE( wszBuf ) - 1; ++nLen )
		wszBuf[nLen] = static_cast<unsigned char>( pszText[nLen] );
	wszBuf[nLen] = 0;

	vgui::surface()->DrawSetTextFont( hFont );
	if ( nShadowOffset > 0 )
	{
		vgui::surface()->DrawSetTextColor( 0, 0, 0, 150 );
		vgui::surface()->DrawSetTextPos( nX + nShadowOffset, nY + nShadowOffset );
		vgui::surface()->DrawPrintText( wszBuf, nLen );
	}
	vgui::surface()->DrawSetTextColor( clr.r(), clr.g(), clr.b(), clr.a() );
	vgui::surface()->DrawSetTextPos( nX, nY );
	vgui::surface()->DrawPrintText( wszBuf, nLen );
}

static int MeasureTextWidth( vgui::HFont hFont, const char *pszText )
{
	wchar_t wszBuf[256];
	int nLen = 0;
	for ( ; pszText[nLen] && nLen < ARRAYSIZE( wszBuf ) - 1; ++nLen )
		wszBuf[nLen] = static_cast<unsigned char>( pszText[nLen] );
	wszBuf[nLen] = 0;

	int nWidth = 0, nTall = 0;
	vgui::surface()->GetTextSize( hFont, wszBuf, nWidth, nTall );
	return nWidth;
}

static void DrawRightAlignedText( vgui::HFont hFont, int nRight, int nY, const Color &clr, const char *pszText, int nShadowOffset )
{
	const int nWidth = MeasureTextWidth( hFont, pszText );
	const int nX = MAX( 2, nRight - nWidth );
	DrawTextWithShadow( hFont, nX, nY, clr, pszText, nShadowOffset );
}

// Draws "(" + pszInner + ")" right-aligned without the left bearing of pszInner's first glyph, so tabular digits such
// as Tahoma's '1' sit against the parenthesis.
static void DrawRightAlignedParenthesized( vgui::HFont hFont, int nRight, int nY, const Color &clr, const char *pszPrefix, const char *pszInner, int nShadowOffset )
{
	char szTail[128];
	V_snprintf( szTail, sizeof( szTail ), "%s)", pszInner );
	char szHead[96];
	V_snprintf( szHead, sizeof( szHead ), "%s(", pszPrefix );
	int nBearing = 0, nGlyph = 0, nAfter = 0;
	vgui::surface()->GetCharABCwide( hFont, static_cast<unsigned char>( szTail[0] ), nBearing, nGlyph, nAfter );
	const int nTailX = nRight - MeasureTextWidth( hFont, szTail );
	const int nHeadX = MAX( 2, nTailX + MAX( 0, nBearing ) - MeasureTextWidth( hFont, szHead ) );
	DrawTextWithShadow( hFont, nHeadX, nY, clr, szHead, nShadowOffset );
	DrawTextWithShadow( hFont, nTailX, nY, clr, szTail, nShadowOffset );
}

static const char *FormatBreakdownScopeName( const char *pszRaw )
{
	// Legacy markers still use their original names in PIX and -dx12stats. Keep labels exact and sorted by token.
	static constexpr const char *kNames[][2] = {
		{ "2D Client Rendering", "Client HUD and 2D effects" },
		{ "ApplyEntityGlowEffects()", "L4D2 entity highlights" },
		{ "CModelRenderSystem::ComputeTranslucentRenderData (FASTPATH)", "Translucent model data prep" },
		{ "CModelRenderSystem::DrawModels (FASTPATH)", "Fast-path model draws" },
		{ "CReflectiveGlassView::Draw", "Planar glass reflection" },
		{ "CRefractiveGlassView::Draw", "Planar glass refraction" },
		{ "CShadowMgr::RenderFlashlights()", "Projected flashlight passes" },
		{ "CUI_ItemPreviewRenderer::RenderCapture", "Inventory model preview" },
		{ "DECAL_SHADOWS", "Decal shadow projection" },
		{ "Decals: Abovewater", "Above-water decals and overlays" },
		{ "Decals: IntersectsWater", "Waterline decals and overlays" },
		{ "Decals: Underwater", "Underwater decals and overlays" },
		{ "Decals: WaterSurface", "Water surface decals and overlays" },
		{ "Detail cards", "Detail sprite shading" },
		{ "Detail cull", "Detail sprite culling" },
		{ "Detail motion", "Detail sprite motion vectors" },
		{ "Detail prepass", "Detail sprite depth prepass" },
		{ "Detail push", "Detail sprite push field" },
		{ "Detail sun", "Detail sprite sun shadow depth" },
		{ "DoBlurFade()", "Screen blur and fade" },
		{ "DoDepthOfField()", "Depth of field" },
		{ "DoEnginePostProcessing()", "Engine post-processing" },
		{ "Draw Flashlight Volumetrics", "Legacy flashlight beams" },
		{ "DrawOpaqueBrushModel()", "Opaque brush models" },
		{ "DrawShadowBatchList()", "Brush shadow depth batches" },
		{ "DrawSmokeFogOverlay()", "Smoke fog overlay" },
		{ "DrawSortedBatchList()", "Sorted brush batches" },
		{ "DrawTransLists()", "Translucent brush batches" },
		{ "DrawViewModels()", "First-person viewmodels" },
		{ "EntityGlowEffects", "Entity glow and outline" },
		{ "Flashlight bounce apply", "World flashlight bounce composite" },
		{ "Flashlight bounce hands", "Viewmodel flashlight bounce" },
		{ "GTAO apply", "GTAO scene composite" },
		{ "GTAO compute", "GTAO estimate and denoise" },
		{ "Local contrast base", "Local contrast downsample" },
		{ "Motion blur tile dilate", "Velocity tile neighborhood maxima" },
		{ "Motion blur tile reduce", "Velocity tile maxima" },
		{ "Motion vectors", "World entity motion vectors" },
		{ "Paint", "Paint overlays" },
		{ "Post copy", "Post FX scene color copy" },
		{ "Probe PVS upload", "Visible light probe upload" },
		{ "Render-To-Texture Shadows", "Render-to-texture shadow atlas" },
		{ "RenderGlowModels", "Entity glow mask" },
		{ "SSR", "Screen-space reflections" },
		{ "SSR capture", "SSR scene color and depth capture" },
		{ "SSR color mips", "SSR scene color pyramid" },
		{ "Shader_WorldShadowDepthFillX360()", "World shadow depth fill" },
		{ "Shadow Depth Textures", "Legacy flashlight shadow maps" },
		{ "Sort: Abovewater", "World geometry: above water" },
		{ "Sort: IntersectsWater", "World geometry: crossing water" },
		{ "Sort: Underwater", "World geometry: below water" },
		{ "Sort: WaterSurface", "World geometry: water surface" },
		{ "Static sun", "Static sun shadow chart" },
		{ "Sun sky tile", "Sun sky occluder depth tile" },
		{ "Terror engine post", "Legacy L4D2 post-processing" },
		{ "Viewmodel self shadow", "Viewmodel sun self-shadow depth" },
		{ "Viewmodel shadow setup", "Viewmodel shadow map preparation" },
		{ "Viewmodel transparency", "Viewmodel translucent color" },
		{ "Viewmodel velocity", "Viewmodel motion vectors" },
		{ "Volumetric march", "Volumetric ray march" },
		{ "Volumetric temporal", "Volumetric history resolve" },
		{ "Volumetric upsample", "Volumetric scene composite" },
		{ "Water SSR depth", "Water SSR scene depth capture" },
		{ "WorldStaticMeshCreate()", "World static mesh upload" },
		{ "framestagenotify", "Client render-start work" },
	};
	int nFirst = 0, nEnd = ARRAYSIZE( kNames );
	while ( nFirst < nEnd )
	{
		const int nMid = ( nFirst + nEnd ) / 2;
		const int nCompare = V_strcmp( pszRaw, kNames[nMid][0] );
		if ( nCompare == 0 )
			return kNames[nMid][1];
		if ( nCompare < 0 )
			nEnd = nMid;
		else
			nFirst = nMid + 1;
	}
	return pszRaw;
}

static const char *FitBreakdownScopeName( vgui::HFont hFont, const char *pszName, int nWidth, int nAvailable,
	char *pszShort, int nShortSize )
{
	if ( nWidth <= nAvailable )
		return pszName;
	if ( nAvailable <= 0 )
		return "";

	// Only narrow panels need the abbreviated path. Measure the same text that will actually be drawn.
	int nFirst = 0, nLast = static_cast<int>( V_strlen( pszName ) ) - 1;
	while ( nFirst <= nLast )
	{
		const int nMid = ( nFirst + nLast ) / 2;
		V_snprintf( pszShort, nShortSize, "%.*s...", nMid, pszName );
		if ( MeasureTextWidth( hFont, pszShort ) <= nAvailable )
			nFirst = nMid + 1;
		else
			nLast = nMid - 1;
	}
	if ( nLast < 0 )
		return "";
	V_snprintf( pszShort, nShortSize, "%.*s...", nLast, pszName );
	return pszShort;
}

//-----------------------------------------------------------------------------
// Purpose: Framerate indicator panel
//-----------------------------------------------------------------------------
class CShowPerfPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CShowPerfPanel, vgui::Panel );

public:
	CShowPerfPanel( vgui::VPANEL parent );
	virtual			~CShowPerfPanel( void );

	virtual void	ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void	Paint();
	virtual void	OnTick( void );
	void OnFrameStage( int nStage );

	virtual bool	ShouldDraw( void );

protected:
	MESSAGE_FUNC_INT_INT( OnScreenSizeChanged, "OnScreenSizeChanged", oldwide, oldtall );

private:
	static constexpr int kWindowCapacity = 512;
	static constexpr int kGraphCapacity = 96;
	static constexpr double kWindowSeconds = 1.0;
	static constexpr double kGraphInterval = 0.05;
	static constexpr double kCpuPollInterval = 0.1;

	struct FrameSample_t
	{
		double time;
		float frameMs;
		float cpuMs;
		float gpuMs;
		bool hasGpu;
	};

	struct GraphSample_t
	{
		float fps;
		float frameMs;
		float cpuPct;
		float gpuPct;
		bool hasGpu;
	};

	struct MetricStats_t
	{
		float avg;
		float minVal;
		float maxVal;
		float last;
		bool valid;
	};

	void ComputeSize( void );
	void UpdateFonts( int nScreenTall );
	void UpdateGpuTimingState();
	void InitAverages();
	int ScalePx( int nVal );
	float SampleSystemCpuPercent( double flNow );
	void RecordFrameSample( double flNow, float flFrameMs, float flCpuMs, bool bHasGpu, float flGpuMs );
	void ComputeWindowStats( double flNow, MetricStats_t &frmStats, MetricStats_t &cpuStats, MetricStats_t &gpuStats ) const;
	void DrawHistoryGraph( int nLabelRight, int nGraphLeft, int nGraphRight, int nY, int nGraphH,
		const char *pszLabel, int nMetricKind, float flMaxScale ) const;

	vgui::HFont		m_hFont;
	vgui::HFont		m_hFpsFont;
	vgui::HFont		m_hFrameMsFont;
	vgui::HFont		m_hMapFont;
	vgui::HFont		m_hTableFont;
	vgui::HFont		m_hInfoFont;
	vgui::HFont		m_hSmallFont;
	int				m_nFontScreenTall;
	double			m_flLastFrameStart;
	float			m_flLastCpuFrameMs;
	double			m_flLastGraphSampleTime;
	double			m_flLastCpuPollTime;
	uint64			m_nPrevCpuIdle;
	uint64			m_nPrevCpuKernel;
	uint64			m_nPrevCpuUser;
	bool			m_bHaveCpuPoll;
	float			m_flLastCpuPct;

	FrameSample_t	m_Window[kWindowCapacity];
	int				m_nWindowHead;
	int				m_nWindowCount;

	GraphSample_t	m_Graph[kGraphCapacity];
	int				m_nGraphHead;
	int				m_nGraphCount;

	unsigned int	m_nLastGpuSeq;
	float			m_flLastGpuMs;
	bool			m_bHaveGpuTiming;

	bool			m_bLastDraw;
	bool			m_bGpuTimingRequested;
};

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CShowPerfPanel::CShowPerfPanel( vgui::VPANEL parent ) : BaseClass( NULL, "CShowPerfPanel" )
{
	SetParent( parent );
	SetVisible( false );
	SetCursor( NULL );
	SetMouseInputEnabled( false );
	SetKeyBoardInputEnabled( false );

	SetFgColor( Color( 255, 255, 255, 255 ) );
	SetPaintBackgroundEnabled( false );
	SetPaintBorderEnabled( false );

	m_hFont = 0;
	m_hFpsFont = vgui::INVALID_FONT;
	m_hFrameMsFont = vgui::INVALID_FONT;
	m_hMapFont = vgui::INVALID_FONT;
	m_hTableFont = vgui::INVALID_FONT;
	m_hInfoFont = vgui::INVALID_FONT;
	m_hSmallFont = vgui::INVALID_FONT;
	m_nFontScreenTall = 0;
	m_bGpuTimingRequested = false;
	m_bLastDraw = false;
	InitAverages();

	ComputeSize();

	vgui::ivgui()->AddTickSignal( GetVPanel(), 250 );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CShowPerfPanel::~CShowPerfPanel( void )
{
}

void CShowPerfPanel::InitAverages()
{
	m_flLastFrameStart = -1.0;
	m_flLastCpuFrameMs = 0.0f;
	m_flLastGraphSampleTime = -1.0;
	m_flLastCpuPollTime = -1.0;
	m_nPrevCpuIdle = 0;
	m_nPrevCpuKernel = 0;
	m_nPrevCpuUser = 0;
	m_bHaveCpuPoll = false;
	m_flLastCpuPct = 0.0f;
	m_nWindowHead = 0;
	m_nWindowCount = 0;
	m_nGraphHead = 0;
	m_nGraphCount = 0;
	m_nLastGpuSeq = 0;
	m_flLastGpuMs = 0.0f;
	m_bHaveGpuTiming = false;
}

int CShowPerfPanel::ScalePx( int nVal )
{
	int wide = 0, tall = 0;
	vgui::ipanel()->GetSize( GetVParent(), wide, tall );
	const float flScale = tall > 0 ? ( static_cast<float>( tall ) / 720.0f ) : 1.0f;
	return MAX( 1, static_cast<int>( nVal * flScale + 0.5f ) );
}

void CShowPerfPanel::UpdateGpuTimingState()
{
	const bool bEnable = cl_showperf.GetInt() >= 2;
	if ( bEnable == m_bGpuTimingRequested )
		return;
	if ( IShaderAPIDX12 *pShaderAPIDX12 = GetShaderAPIDX12ForPerf() )
	{
		pShaderAPIDX12->SetGpuTimingEnabled( bEnable );
		m_bGpuTimingRequested = bEnable;
	}
	else if ( !bEnable )
	{
		m_bGpuTimingRequested = false;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Updates panel to handle the new screen size
//-----------------------------------------------------------------------------
void CShowPerfPanel::OnScreenSizeChanged( int iOldWide, int iOldTall )
{
	BaseClass::OnScreenSizeChanged( iOldWide, iOldTall );
	ComputeSize();
}

//-----------------------------------------------------------------------------
// Purpose: Computes panel's desired size and position
//-----------------------------------------------------------------------------
void CShowPerfPanel::ComputeSize( void )
{
	int wide = 0, tall = 0;
	vgui::ipanel()->GetSize( GetVParent(), wide, tall );

	if ( tall > 0 && tall != m_nFontScreenTall )
	{
		UpdateFonts( tall );
	}

	const int panelWide = MIN( wide, ScalePx( 380 ) );
	int x = wide - panelWide;
	int y = 0;
	if ( IsX360() )
	{
		x -= static_cast<int>( XBOX_MINBORDERSAFE * wide );
		y += static_cast<int>( XBOX_MINBORDERSAFE * tall );
	}
	SetPos( x, y );
	SetSize( panelWide, MAX( 64, tall - y ) );
}

static void SetCleanRegularFont( vgui::HFont &hFont, int nTall, vgui::HFont hFallback )
{
	if ( hFont == vgui::INVALID_FONT )
	{
		hFont = vgui::surface()->CreateFont();
	}
	if ( hFont == vgui::INVALID_FONT )
	{
		hFont = hFallback;
		return;
	}
	// This tree's vgui::ISurface has no font flag enum; these are ISurfaceV30's antialias and custom-generated flags.
	const int nFlags = 0x010 | 0x400;
	if ( vgui::surface()->SetFontGlyphSet( hFont, "Tahoma", nTall, 400, 0, 0, nFlags ) )
		return;
	if ( vgui::surface()->SetFontGlyphSet( hFont, "Segoe UI", nTall, 400, 0, 0, nFlags ) )
		return;
	if ( vgui::surface()->SetFontGlyphSet( hFont, "Verdana", nTall, 400, 0, 0, nFlags ) )
		return;
	if ( !vgui::surface()->SetFontGlyphSet( hFont, "Arial", nTall, 400, 0, 0, nFlags ) )
	{
		hFont = hFallback;
	}
}

void CShowPerfPanel::UpdateFonts( int nScreenTall )
{
	if ( nScreenTall <= 0 )
		return;
	m_nFontScreenTall = nScreenTall;

	const float flScale = static_cast<float>( nScreenTall ) / 720.0f;
	const int nFpsTall = MAX( 18, static_cast<int>( 26.0f * flScale + 0.5f ) );
	const int nFrameMsTall = MAX( 12, static_cast<int>( 16.0f * flScale + 0.5f ) );
	const int nMapTall = MAX( 12, static_cast<int>( 12.0f * flScale + 0.5f ) );
	const int nTableTall = MAX( 11, static_cast<int>( 11.0f * flScale + 0.5f ) );
	const int nInfoTall = MAX( 11, static_cast<int>( 11.0f * flScale + 0.5f ) );
	const int nSmallTall = MAX( 10, static_cast<int>( 10.0f * flScale + 0.5f ) );

	SetCleanRegularFont( m_hFpsFont, nFpsTall, m_hFont );
	SetCleanRegularFont( m_hFrameMsFont, nFrameMsTall, m_hFont );
	SetCleanRegularFont( m_hMapFont, nMapTall, m_hFont );
	SetCleanRegularFont( m_hTableFont, nTableTall, m_hFont );
	SetCleanRegularFont( m_hInfoFont, nInfoTall, m_hFont );
	SetCleanRegularFont( m_hSmallFont, nSmallTall, m_hFont );
}

void CShowPerfPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_hFont = pScheme->GetFont( "DefaultFixedOutline" );
	Assert( m_hFont );

	m_nFontScreenTall = 0;
	ComputeSize();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CShowPerfPanel::OnTick( void )
{
	UpdateGpuTimingState();
	ComputeSize();
	bool bVisible = ShouldDraw();
	if ( IsVisible() != bVisible )
	{
		SetVisible( bVisible );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CShowPerfPanel::ShouldDraw( void )
{
	UpdateGpuTimingState();
	if ( !cl_showperf.GetInt() || ( gpGlobals->absoluteframetime <= 0 ) )
	{
		m_bLastDraw = false;
		return false;
	}

	if ( !m_bLastDraw )
	{
		m_bLastDraw = true;
		InitAverages();
	}
	return true;
}

float CShowPerfPanel::SampleSystemCpuPercent( double flNow )
{
#ifdef _WIN32
	if ( m_bHaveCpuPoll && ( flNow - m_flLastCpuPollTime ) < kCpuPollInterval )
		return m_flLastCpuPct;

	FILETIME ftIdle, ftKernel, ftUser;
	if ( GetSystemTimes( &ftIdle, &ftKernel, &ftUser ) )
	{
		const uint64 nIdle = ( static_cast<uint64>( ftIdle.dwHighDateTime ) << 32 ) | ftIdle.dwLowDateTime;
		const uint64 nKernel = ( static_cast<uint64>( ftKernel.dwHighDateTime ) << 32 ) | ftKernel.dwLowDateTime;
		const uint64 nUser = ( static_cast<uint64>( ftUser.dwHighDateTime ) << 32 ) | ftUser.dwLowDateTime;
		if ( m_bHaveCpuPoll )
		{
			const uint64 nDeltaIdle = nIdle - m_nPrevCpuIdle;
			const uint64 nDeltaTotal = ( nKernel - m_nPrevCpuKernel ) + ( nUser - m_nPrevCpuUser );
			if ( nDeltaTotal > 0 )
			{
				const uint64 nBusy = nDeltaTotal > nDeltaIdle ? ( nDeltaTotal - nDeltaIdle ) : 0;
				m_flLastCpuPct = clamp( static_cast<float>( ( static_cast<double>( nBusy ) * 100.0 ) / static_cast<double>( nDeltaTotal ) ), 0.0f, 100.0f );
			}
		}
		m_nPrevCpuIdle = nIdle;
		m_nPrevCpuKernel = nKernel;
		m_nPrevCpuUser = nUser;
		m_bHaveCpuPoll = true;
		m_flLastCpuPollTime = flNow;
	}
#endif
	return m_flLastCpuPct;
}

// FRAME_START is dispatched once per accepted engine frame. Paint can move by several milliseconds
// relative to that boundary as simulation ticks and the material queue trade time.
void CShowPerfPanel::OnFrameStage( int nStage )
{
	if ( nStage == FRAME_RENDER_END && m_flLastFrameStart >= 0.0 )
	{
		m_flLastCpuFrameMs = static_cast<float>( ( Plat_FloatTime() - m_flLastFrameStart ) * 1000.0 );
		return;
	}
	if ( nStage != FRAME_START )
		return;
	const int mode = cl_showperf.GetInt();
	if ( !mode )
	{
		m_flLastFrameStart = -1.0;
		return;
	}
	const double now = Plat_FloatTime();
	const double previous = m_flLastFrameStart;
	m_flLastFrameStart = now;
	if ( previous < 0.0 )
		return;

	IShaderAPIDX12 *api = mode >= 2 ? GetShaderAPIDX12ForPerf() : nullptr;
	if ( api )
	{
		float gpuMs;
		unsigned int sequence;
		if ( api->GetLastGpuFrameMs( gpuMs, sequence ) && gpuMs > 0.0f )
		{
			m_flLastGpuMs = gpuMs;
			m_nLastGpuSeq = sequence;
			m_bHaveGpuTiming = true;
		}
	}
	const float frameMs = static_cast<float>( ( now - previous ) * 1000.0 );
	RecordFrameSample( now, frameMs, m_flLastCpuFrameMs, api && m_bHaveGpuTiming, m_flLastGpuMs );
}

void CShowPerfPanel::RecordFrameSample( double flNow, float flFrameMs, float flCpuMs, bool bHasGpu, float flGpuMs )
{
	FrameSample_t &slot = m_Window[m_nWindowHead];
	slot.time = flNow;
	slot.frameMs = flFrameMs;
	slot.cpuMs = flCpuMs;
	slot.gpuMs = flGpuMs;
	slot.hasGpu = bHasGpu;
	m_nWindowHead = ( m_nWindowHead + 1 ) % kWindowCapacity;
	if ( m_nWindowCount < kWindowCapacity )
		++m_nWindowCount;

	const float flCpuPct = SampleSystemCpuPercent( flNow );
	if ( m_nGraphCount == 0 || ( flNow - m_flLastGraphSampleTime ) >= kGraphInterval )
	{
		GraphSample_t &g = m_Graph[m_nGraphHead];
		// The FPS graph follows output cadence. CPU/GPU utilization still uses rendered frame time.
		g.frameMs = flFrameMs / FrameGenDX12_ShownPerFrame();
		g.fps = g.frameMs > 0.01f ? ( 1000.0f / g.frameMs ) : 0.0f;
		g.cpuPct = flCpuPct;
		g.hasGpu = bHasGpu;
		g.gpuPct = ( bHasGpu && flFrameMs > 0.01f ) ? clamp( ( flGpuMs / flFrameMs ) * 100.0f, 0.0f, 100.0f ) : 0.0f;
		m_nGraphHead = ( m_nGraphHead + 1 ) % kGraphCapacity;
		if ( m_nGraphCount < kGraphCapacity )
			++m_nGraphCount;
		m_flLastGraphSampleTime = flNow;
	}
}

void CShowPerfPanel::ComputeWindowStats( double flNow, MetricStats_t &frmStats, MetricStats_t &cpuStats, MetricStats_t &gpuStats ) const
{
	frmStats = { 0.0f, 0.0f, 0.0f, 0.0f, false };
	cpuStats = { 0.0f, 0.0f, 0.0f, 0.0f, false };
	gpuStats = { 0.0f, 0.0f, 0.0f, 0.0f, false };

	double flFrmSum = 0.0;
	double flCpuSum = 0.0;
	double flGpuSum = 0.0;
	int nFrmCount = 0;
	int nGpuCount = 0;

	for ( int n = 0; n < m_nWindowCount; ++n )
	{
		const int nIdx = ( m_nWindowHead - 1 - n + kWindowCapacity ) % kWindowCapacity;
		const FrameSample_t &s = m_Window[nIdx];
		if ( n > 0 && ( flNow - s.time ) > kWindowSeconds )
			break;

		if ( nFrmCount == 0 )
		{
			frmStats.minVal = frmStats.maxVal = frmStats.last = s.frameMs;
			cpuStats.minVal = cpuStats.maxVal = cpuStats.last = s.cpuMs;
			frmStats.valid = true;
			cpuStats.valid = true;
		}
		else
		{
			if ( s.frameMs < frmStats.minVal ) frmStats.minVal = s.frameMs;
			if ( s.frameMs > frmStats.maxVal ) frmStats.maxVal = s.frameMs;
			if ( s.cpuMs < cpuStats.minVal ) cpuStats.minVal = s.cpuMs;
			if ( s.cpuMs > cpuStats.maxVal ) cpuStats.maxVal = s.cpuMs;
		}
		flFrmSum += s.frameMs;
		flCpuSum += s.cpuMs;
		++nFrmCount;

		if ( s.hasGpu )
		{
			if ( nGpuCount == 0 )
			{
				gpuStats.minVal = gpuStats.maxVal = gpuStats.last = s.gpuMs;
				gpuStats.valid = true;
			}
			else
			{
				if ( s.gpuMs < gpuStats.minVal ) gpuStats.minVal = s.gpuMs;
				if ( s.gpuMs > gpuStats.maxVal ) gpuStats.maxVal = s.gpuMs;
			}
			flGpuSum += s.gpuMs;
			++nGpuCount;
		}
	}

	if ( nFrmCount > 0 )
	{
		frmStats.avg = static_cast<float>( flFrmSum / nFrmCount );
		cpuStats.avg = static_cast<float>( flCpuSum / nFrmCount );
	}
	if ( nGpuCount > 0 )
	{
		gpuStats.avg = static_cast<float>( flGpuSum / nGpuCount );
	}
}

void CShowPerfPanel::DrawHistoryGraph( int nLabelRight, int nGraphLeft, int nGraphRight, int nY, int nGraphH,
	const char *pszLabel, int nMetricKind, float flMaxScale ) const
{
	const int nLabelTall = vgui::surface()->GetFontTall( m_hTableFont );
	const int nLabelY = nY + ( nGraphH - nLabelTall ) / 2;
	DrawRightAlignedText( m_hTableFont, nLabelRight, nLabelY, Color( 255, 255, 255, 255 ), pszLabel, 1 );

	const int nBottom = nY + nGraphH;
	// Crisp 1px white L-axis with subtle 1px shadow, no background panel.
	vgui::surface()->DrawSetColor( Color( 0, 0, 0, 170 ) );
	vgui::surface()->DrawFilledRect( nGraphLeft + 1, nY + 1, nGraphLeft + 2, nBottom + 2 );
	vgui::surface()->DrawFilledRect( nGraphLeft + 1, nBottom + 1, nGraphRight + 2, nBottom + 2 );
	vgui::surface()->DrawSetColor( Color( 255, 255, 255, 230 ) );
	vgui::surface()->DrawFilledRect( nGraphLeft, nY, nGraphLeft + 1, nBottom + 1 );
	vgui::surface()->DrawFilledRect( nGraphLeft, nBottom, nGraphRight + 1, nBottom + 1 );
	if ( m_nGraphCount <= 0 || flMaxScale <= 0.0f )
		return;

	const int nPlotLeft = nGraphLeft + 2;
	const int nPlotW = MAX( 1, nGraphRight - nPlotLeft );
	const int nPlotTop = nY + 1;
	const int nPlotH = MAX( 1, nGraphH - 2 );
	const int nStart = ( m_nGraphHead - m_nGraphCount + kGraphCapacity ) % kGraphCapacity;

	int nPrevX = 0;
	int nPrevY = 0;
	bool bHavePrev = false;

	for ( int i = 0; i < m_nGraphCount; ++i )
	{
		const GraphSample_t &s = m_Graph[( nStart + i ) % kGraphCapacity];
		if ( nMetricKind == 2 && !s.hasGpu )
		{
			bHavePrev = false;
			continue;
		}

		float flVal = 0.0f;
		Color clr( 255, 255, 255, 255 );
		if ( nMetricKind == 0 )
		{
			flVal = s.fps;
			clr = FpsMsColor( s.frameMs );
		}
		else if ( nMetricKind == 1 )
		{
			flVal = s.cpuPct;
			clr = FpsPctColor( s.cpuPct );
		}
		else
		{
			flVal = s.gpuPct;
			clr = FpsPctColor( s.gpuPct );
		}

		const float flFrac = clamp( flVal / flMaxScale, 0.0f, 1.0f );
		// Right-align samples so the newest point sits at the right edge while the buffer fills.
		const int nSlotFromRight = ( m_nGraphCount - 1 ) - i;
		const int nX = nGraphRight - ( nSlotFromRight * nPlotW ) / MAX( 1, kGraphCapacity - 1 );
		const int nPY = nPlotTop + nPlotH - static_cast<int>( flFrac * nPlotH + 0.5f );

		const int nLineT = MAX( 1, nGraphH / 12 );
		vgui::surface()->DrawSetColor( clr );
		if ( bHavePrev )
		{
			const int nSegL = MIN( nPrevX, nX );
			const int nSegR = MAX( nPrevX, nX ) + 1;
			const int nSegT = MIN( nPrevY, nPY );
			const int nSegB = MIN( nBottom, MAX( nPrevY, nPY ) + nLineT );
			vgui::surface()->DrawFilledRect( nSegL, nSegT, nSegR, nSegB );
		}
		else
		{
			vgui::surface()->DrawFilledRect( nX, nPY, nX + 1, MIN( nBottom, nPY + nLineT ) );
		}
		nPrevX = nX;
		nPrevY = nPY;
		bHavePrev = true;
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CShowPerfPanel::Paint()
{
	UpdateGpuTimingState();

	const int nShowFpsMode = cl_showperf.GetInt();
	const int nRight = GetWide() - ScalePx( 10 );
	int nY = ScalePx( 8 );
	char szLine[256];

	IShaderAPIDX12 *pShaderAPIDX12 = GetShaderAPIDX12ForPerf();
	const bool bIsDX12 = ( pShaderAPIDX12 != nullptr );

	if ( nShowFpsMode > 0 )
	{
		MetricStats_t frmStats, cpuStats, gpuStats;
		ComputeWindowStats( m_flLastFrameStart, frmStats, cpuStats, gpuStats );

		const float renderMs = frmStats.valid ? frmStats.avg : gpGlobals->absoluteframetime * 1000.0f;
		const float renderFps = renderMs > 0.01f ? 1000.0f / renderMs : 0.0f;
		const int nFgStatus = FrameGenDX12_Status();
		const float shown = nFgStatus > 0 ? FrameGenDX12_ShownPerFrame() : 1.0f;
		const int nDisplayFps = static_cast<int>( renderFps * shown + 0.5f );

		const Color clrWhite( 255, 255, 255, 255 );
		const int nMapTall = vgui::surface()->GetFontTall( m_hMapFont );
		const int nBodyShadow = 1;

		// Level 1: <mapname> (Enhanced Lighting: on|off)
		char szMapName[128];
		const char *pszLevel = engine->GetLevelName();
		if ( pszLevel && pszLevel[0] )
			V_FileBase( pszLevel, szMapName, sizeof( szMapName ) );
		else
			V_strncpy( szMapName, "menu", sizeof( szMapName ) );

		const bool bEnhancedLighting = ShadowMapsDX12_MapState().runtimeActive;
		V_snprintf( szLine, sizeof( szLine ), "%s (Enhanced Lighting: %s)", szMapName, bEnhancedLighting ? "on" : "off" );
		DrawRightAlignedText( m_hMapFont, nRight, nY, clrWhite, szLine, nBodyShadow );
		nY += nMapTall;
		// Level 1: Large FPS readout (26px at 720p)
		V_snprintf( szLine, sizeof( szLine ), "%d FPS", nDisplayFps );
		DrawRightAlignedText( m_hFpsFont, nRight, nY, clrWhite, szLine, 1 );
		nY += vgui::surface()->GetFontTall( m_hFpsFont ) - ScalePx( 2 );

		if ( nFgStatus > 0 || nShowFpsMode >= 2 )
		{
			if ( nFgStatus > 0 )
			{
				const int engineFps = static_cast<int>( renderFps + 0.5f );
				if ( nShowFpsMode >= 2 )
					V_snprintf( szLine, sizeof( szLine ), "%d Engine FPS  |  %.2f ms", engineFps, renderMs );
				else
					V_snprintf( szLine, sizeof( szLine ), "%d Engine FPS", engineFps );
			}
			else
				V_snprintf( szLine, sizeof( szLine ), "%.2fms", renderMs );
			DrawRightAlignedText( m_hFrameMsFont, nRight, nY, clrWhite, szLine, 1 );
			nY += vgui::surface()->GetFontTall( m_hFrameMsFont ) + ScalePx( 4 );
		}

		if ( nShowFpsMode >= 2 )
		{
			// Level 2: avg / min / max / last table
			const int nTableTall = vgui::surface()->GetFontTall( m_hTableFont );
			const int nColW = MeasureTextWidth( m_hTableFont, "000.00" ) + ScalePx( 6 );
			const int nColLast = nRight;
			const int nColMax = nColLast - nColW;
			const int nColMin = nColMax - nColW;
			const int nColAvg = nColMin - nColW;
			const int nColLabel = nColAvg - nColW - ScalePx( 2 );
			const int nTableStep = nTableTall + ScalePx( 1 );

			DrawRightAlignedText( m_hTableFont, nColAvg, nY, clrWhite, "avg", nBodyShadow );
			DrawRightAlignedText( m_hTableFont, nColMin, nY, clrWhite, "min", nBodyShadow );
			DrawRightAlignedText( m_hTableFont, nColMax, nY, clrWhite, "max", nBodyShadow );
			DrawRightAlignedText( m_hTableFont, nColLast, nY, clrWhite, "last", nBodyShadow );
			nY += nTableStep;

			auto DrawMetricRow = [&]( const char *pszName, const MetricStats_t &st )
			{
				DrawRightAlignedText( m_hTableFont, nColLabel, nY, clrWhite, pszName, nBodyShadow );
				V_snprintf( szLine, sizeof( szLine ), "%.2f", st.avg );
				DrawRightAlignedText( m_hTableFont, nColAvg, nY, FpsMsColor( st.avg ), szLine, nBodyShadow );
				V_snprintf( szLine, sizeof( szLine ), "%.2f", st.minVal );
				DrawRightAlignedText( m_hTableFont, nColMin, nY, FpsMsColor( st.minVal ), szLine, nBodyShadow );
				V_snprintf( szLine, sizeof( szLine ), "%.2f", st.maxVal );
				DrawRightAlignedText( m_hTableFont, nColMax, nY, FpsMsColor( st.maxVal ), szLine, nBodyShadow );
				V_snprintf( szLine, sizeof( szLine ), "%.2f", st.last );
				DrawRightAlignedText( m_hTableFont, nColLast, nY, FpsMsColor( st.last ), szLine, nBodyShadow );
				nY += nTableStep;
			};

			if ( frmStats.valid )
				DrawMetricRow( "FRM", frmStats );
			if ( cpuStats.valid )
				DrawMetricRow( "CPU", cpuStats );
			if ( bIsDX12 && gpuStats.valid )
				DrawMetricRow( "GPU", gpuStats );

			// Level 2: Small rolling history graphs (FPS, CPU %, GPU %)
			nY += ScalePx( 4 );
			const int nGraphW = MAX( ScalePx( 120 ), nColW * 4 - ScalePx( 6 ) );
			const int nGraphH = MAX( ScalePx( 11 ), nTableTall );
			const int nGraphGap = ScalePx( 3 );
			const int nGraphLeft = nRight - nGraphW;
			const int nGraphLabelRight = nGraphLeft - ScalePx( 5 );
			float flMaxFps = 120.0f;
			for ( int i = 0; i < m_nGraphCount; ++i )
			{
				const int nIdx = ( m_nGraphHead - 1 - i + kGraphCapacity ) % kGraphCapacity;
				if ( m_Graph[nIdx].fps > flMaxFps )
					flMaxFps = m_Graph[nIdx].fps;
			}
			flMaxFps = ceilf( flMaxFps / 60.0f ) * 60.0f;

			DrawHistoryGraph( nGraphLabelRight, nGraphLeft, nRight, nY, nGraphH, "FPS", 0, flMaxFps );
			nY += nGraphH + nGraphGap;

			DrawHistoryGraph( nGraphLabelRight, nGraphLeft, nRight, nY, nGraphH, "CPU", 1, 100.0f );
			nY += nGraphH + nGraphGap;

			if ( bIsDX12 && gpuStats.valid )
			{
				DrawHistoryGraph( nGraphLabelRight, nGraphLeft, nRight, nY, nGraphH, "GPU", 2, 100.0f );
				nY += nGraphH + nGraphGap;
			}

			// Level 2: Resolution + upscaler (hidden on -dx9), FG (only when active), DLSS NR (only when active)
			const int nInfoStep = vgui::surface()->GetFontTall( m_hInfoFont ) + ScalePx( 1 );
			nY += ScalePx( 3 );
			if ( bIsDX12 )
			{
				int nOutW = 0, nOutH = 0;
				vgui::surface()->GetScreenSize( nOutW, nOutH );
				char szPct[16];
				FormatScalePercent( UpscalerDX12_RenderScale(), szPct, sizeof( szPct ) );
				const char *pszUpscaler = FpsUpscalerName( UpscalerDX12_Status() );
				char szPrefix[32], szInner[48];
				V_snprintf( szPrefix, sizeof( szPrefix ), "%dx%d ", nOutW, nOutH );
				V_snprintf( szInner, sizeof( szInner ), "%s %s", szPct, pszUpscaler );
				DrawRightAlignedParenthesized( m_hInfoFont, nRight, nY, clrWhite, szPrefix, szInner, nBodyShadow );
				nY += nInfoStep;
			}

			if ( nFgStatus > 0 )
			{
				if ( const char *pszFgName = FrameGenDX12_ActiveName() )
				{
					const int nMult = 1 + SHADERAPIDX12_FRAMEGEN_STATUS_GENERATED( nFgStatus );
					V_snprintf( szLine, sizeof( szLine ), "FG: %s %dx", pszFgName, nMult );
					DrawRightAlignedText( m_hInfoFont, nRight, nY, clrWhite, szLine, nBodyShadow );
					nY += nInfoStep;
				}
			}

			const int nNrLayers = UpscalerDX12_NrStatus();
			if ( nNrLayers > 0 )
			{
				V_snprintf( szLine, sizeof( szLine ), "DLSS NR: %dx", nNrLayers );
				DrawRightAlignedText( m_hInfoFont, nRight, nY, clrWhite, szLine, nBodyShadow );
				nY += nInfoStep;
			}
		}

		// Level 3: Texture streaming pool, video memory and streamed texture states (DX12 material system only)
		if ( nShowFpsMode >= 3 )
		{
			if ( IMaterialSystemDX12 *pMaterialSystemDX12 = GetMaterialSystemDX12ForPerf() )
			{
				TextureStreamingStatsDX12 stream;
				pMaterialSystemDX12->GetTextureStreamingStats( stream );
				const int nInfoStep = vgui::surface()->GetFontTall( m_hInfoFont ) + ScalePx( 1 );
				const double flMiB = 1.0 / ( 1024.0 * 1024.0 );
				nY += ScalePx( 5 );
				if ( !stream.enabled )
					V_strncpy( szLine, "Texture streaming: off", sizeof( szLine ) );
				else if ( !stream.poolKnown )
					V_snprintf( szLine, sizeof( szLine ), "Textures: %.0f MiB (no pool)", stream.residentBytes * flMiB );
				else
					V_snprintf( szLine, sizeof( szLine ), "Textures: %.0f / %.0f MiB (%s)", stream.residentBytes * flMiB,
						stream.poolBytes * flMiB, stream.poolAuto ? "Auto" : "fixed" );
				DrawRightAlignedText( m_hInfoFont, nRight, nY, clrWhite, szLine, nBodyShadow );
				nY += nInfoStep;
				if ( stream.videoBudget )
				{
					V_snprintf( szLine, sizeof( szLine ), "VRAM: %.0f / %.0f MiB", stream.videoUsage * flMiB, stream.videoBudget * flMiB );
					DrawRightAlignedText( m_hInfoFont, nRight, nY, stream.videoUsage > stream.videoBudget ? Color( 255, 120, 80, 255 ) : clrWhite, szLine, nBodyShadow );
					nY += nInfoStep;
				}
				if ( stream.textures )
				{
					V_snprintf( szLine, sizeof( szLine ), "%u streamed: %u full, %u partial, %u coarse", stream.textures, stream.full,
						stream.partial, stream.coarse );
					DrawRightAlignedText( m_hInfoFont, nRight, nY, clrWhite, szLine, nBodyShadow );
					nY += nInfoStep;
					// Bias above 0: the pool is short even for recently drawn textures.
					V_snprintf( szLine, sizeof( szLine ), "%u pinned, %u reads, bias %d", stream.pinned, stream.readsInFlight, stream.bias );
					DrawRightAlignedText( m_hInfoFont, nRight, nY, stream.bias ? Color( 255, 200, 80, 255 ) : clrWhite, szLine, nBodyShadow );
					nY += nInfoStep;
				}
			}
		}

		// Level 3: Frame Time Breakdown (hidden on -dx9 / when GPU timing unavailable)
		if ( nShowFpsMode >= 3 && bIsDX12 )
		{
			ShaderAPIDX12GpuTiming_t timing{};
			if ( pShaderAPIDX12->GetGpuTiming( timing ) && timing.available && timing.count > 0 )
			{
				nY += ScalePx( 5 );
				const int nSmallTall = vgui::surface()->GetFontTall( m_hSmallFont );
				const int nSmallStep = nSmallTall + ScalePx( 1 );
				const int nMsColW = MeasureTextWidth( m_hSmallFont, "00.00ms" );
				const int nBarGap = ScalePx( 5 );
				const int nBarW = ScalePx( 44 );
				const int nBarH = MAX( 2, ScalePx( 2 ) );
				const int nBarRight = nRight - nMsColW - nBarGap;
				const int nBarLeft = nBarRight - nBarW;
				const int nNameRight = nBarLeft - nBarGap;
				const int nArrowW = MeasureTextWidth( m_hSmallFont, "> " );
				const char *names[SHADERAPIDX12_GPU_TIMING_MAX_EVENTS];
				int nameWidths[SHADERAPIDX12_GPU_TIMING_MAX_EVENTS];

				float flBarRefMs = MAX( timing.gpuFrameMs, 0.5f );
				int nMaxDepth = 0;
				for ( unsigned int event = 0; event < timing.count; ++event )
				{
					const ShaderAPIDX12GpuTimingEvent_t &ev = timing.events[event];
					if ( ev.ms > flBarRefMs )
						flBarRefMs = ev.ms;
					nMaxDepth = MAX( nMaxDepth, static_cast<int>( ev.depth ) );
					names[event] = FormatBreakdownScopeName( ev.name );
					nameWidths[event] = MeasureTextWidth( m_hSmallFont, names[event] );
				}
				const int nIndentBudget = nNameRight - nArrowW - ScalePx( 100 ) - 2;
				const int nIndentStep = clamp( nIndentBudget / MAX( nMaxDepth, 1 ), 1, ScalePx( 8 ) );
				int nMaxNameBlockW = 0;
				for ( unsigned int event = 0; event < timing.count; ++event )
				{
					const int nWidth = timing.events[event].depth * nIndentStep + nArrowW + nameWidths[event];
					nMaxNameBlockW = MAX( nMaxNameBlockW, nWidth );
				}
				const int nNameColLeft = MAX( 2, nNameRight - nMaxNameBlockW - 1 );

				for ( unsigned int event = 0; event < timing.count; ++event )
				{
					const ShaderAPIDX12GpuTimingEvent_t &ev = timing.events[event];
					const Color clrName = ev.depth > 0 ? Color( 215, 215, 215, 255 ) : clrWhite;
					const int nArrowX = nNameColLeft + ev.depth * nIndentStep;
					const int nNameX = nArrowX + nArrowW;
					const bool bHasChild = event + 1 < timing.count && timing.events[event + 1].depth > ev.depth;
					if ( bHasChild && nNameX <= nNameRight )
						DrawTextWithShadow( m_hSmallFont, nArrowX, nY, clrName, ">", 1 );
					char szShort[SHADERAPIDX12_GPU_TIMING_NAME_LENGTH + 3];
					const char *pszName = FitBreakdownScopeName( m_hSmallFont, names[event], nameWidths[event],
						nNameRight - nNameX - 1, szShort, sizeof( szShort ) );
					if ( *pszName )
						DrawTextWithShadow( m_hSmallFont, nNameX, nY, clrName, pszName, 1 );

					const int nBarY = nY + ( nSmallTall - nBarH ) / 2;
					vgui::surface()->DrawSetColor( Color( 0, 0, 0, 140 ) );
					vgui::surface()->DrawFilledRect( nBarLeft + 1, nBarY + 1, nBarRight + 1, nBarY + nBarH + 1 );
					vgui::surface()->DrawSetColor( Color( 255, 255, 255, 45 ) );
					vgui::surface()->DrawFilledRect( nBarLeft, nBarY, nBarRight, nBarY + nBarH );

					const int nFillW = clamp( static_cast<int>( ( ev.ms / flBarRefMs ) * nBarW + 0.5f ), 1, nBarW );
					vgui::surface()->DrawSetColor( Color( 245, 245, 245, 240 ) );
					vgui::surface()->DrawFilledRect( nBarLeft, nBarY, nBarLeft + nFillW, nBarY + nBarH );

					V_snprintf( szLine, sizeof( szLine ), "%.2fms", ev.ms );
					DrawRightAlignedText( m_hSmallFont, nRight, nY, clrWhite, szLine, 1 );
					nY += nSmallStep;
				}
			}
		}
	}
}

static CShowPerfPanel *s_pShowPerfPanel = NULL;

void ShowPerfPanel_OnFrameStage( int nStage )
{
	if ( s_pShowPerfPanel )
		s_pShowPerfPanel->OnFrameStage( nStage );
}

void ShowPerfPanel_Create( vgui::VPANEL parent )
{
	if ( !s_pShowPerfPanel )
	{
		s_pShowPerfPanel = new CShowPerfPanel( parent );
	}
}

void ShowPerfPanel_Destroy()
{
	if ( s_pShowPerfPanel )
	{
		s_pShowPerfPanel->SetParent( (vgui::Panel *)NULL );
		s_pShowPerfPanel->MarkForDeletion();
		s_pShowPerfPanel = NULL;
	}
}
