//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: DX12 frame-generation providers (DLSS-G via Streamline, FSR frame generation via the FidelityFX
//          frame-interpolation swap chain, XeSS-FG via XeFG + XeLL) and the low-latency providers (NVIDIA Reflex,
//          AMD Anti-Lag 2, Intel XeLL). See framegen_dx12.h for the threading contract. The device owns one
//          instance and drives it from Select/CreateView/ResizeView/Present.
//
//=============================================================================//
#include "framegen_dx12.h"
#include "resources_dx12.h"
#include "command_recorder_dx12.h"
#include "provider_module_dx12.h"
#include "materialsystem/imaterialsystem.h"
#include "tier0/dbg.h"
#include "tier1/convar.h"
#include "tier1/strtools.h"
#include "tier0/icommandline.h"
#include "shaderapi/ishaderapidx12.h"
#include <stdarg.h>
#include <initializer_list>
#include <type_traits>
// Streamline 2.11.1 headers against the 2.13.0 runtime: SL structures are versioned, older headers are the safe side.
#include <sl.h>
#include <sl_dlss_g.h>
#include <sl_reflex.h>
#include <sl_pcl.h>
// FidelityFX SDK 2.3 frame generation: amd_fidelityfx_loader_dx12.dll dispatches to amd_fidelityfx_framegeneration_dx12.dll.
#include <framegeneration/include/ffx_framegeneration.h>
#include <framegeneration/include/dx12/ffx_api_framegeneration_dx12.h>
// XeSS-FG 1.3 (libxess_fg.dll) and XeLL 1.3 (libxell.dll).
#include <xess_fg/xefg_swapchain_d3d12.h>
#include <xell/xell_d3d12.h>
// Anti-Lag 2 SDK as shipped in FidelityFX SDK 2.3 (Kits/OpenSource/amd/antilag2): header-only, talks to the driver.
#include <antilag2/ffx_antilag2_dx12.h>

namespace shaderapidx12
{
bool VerifyStreamlineSignatureDX12( const wchar_t *pszFullPath ); // framegen_sl_dx12.cpp

//-----------------------------------------------------------------------------
// Purpose: Console/log name of a provider kind
//-----------------------------------------------------------------------------
const char *FrameGenKindNameDX12( FrameGenKindDX12 kind )
{
	switch ( kind )
	{
	case FrameGenKindDX12::DLSSG:
		return "DLSS-G";
	case FrameGenKindDX12::FSR:
		return "FSR frame generation";
	case FrameGenKindDX12::XeFG:
		return "XeSS-FG";
	default:
		return "none";
	}
}

static_assert( static_cast<int>( LatencyKindDX12::Reflex ) == SHADERAPIDX12_LATENCY_REFLEX && static_cast<int>( LatencyKindDX12::AntiLag2 ) == SHADERAPIDX12_LATENCY_ANTILAG2 &&
        static_cast<int>( LatencyKindDX12::XeLL ) == SHADERAPIDX12_LATENCY_XELL,
    "ReflexStatus() reports LatencyKindDX12 as the provider" );

const char *LatencyKindNameDX12( LatencyKindDX12 kind )
{
	switch ( kind )
	{
	case LatencyKindDX12::Reflex:
		return "NVIDIA Reflex";
	case LatencyKindDX12::AntiLag2:
		return "AMD Anti-Lag 2";
	case LatencyKindDX12::XeLL:
		return "Intel XeLL";
	default:
		return "none";
	}
}

namespace
{
ConVar r_framegen_debug( "r_framegen_debug", "0", FCVAR_CHEAT,
    "FSR overlay: 0 off, 1 frame and reset markers, 2 add debug view",
    true, 0, true, 2 );

constexpr uint32_t kFrameIdMask = 0x0FFFFFFFu;
constexpr float kViewSpaceToMeters = 0.0254f; // Source units are inches
constexpr D3D12_RESOURCE_STATES kNpsr = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
constexpr D3D12_RESOURCE_STATES kRead = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
// Replay failure codes (provider results are folded into the low 16 bits).
constexpr uint32_t kReplayNoContext = 0x10002u;

struct FrameGenReplayPayloadDX12
{
	CFrameGenDX12 *owner;
	FrameGenDispatchDX12 dispatch;
};

static_assert( std::is_trivially_copyable<FrameGenReplayPayloadDX12>::value, "external command payloads are copied bytewise" );

void Transition( ID3D12GraphicsCommandList *pList, ID3D12Resource *pResource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after )
{
	if ( !pResource || before == after )
		return;
	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Transition.pResource = pResource;
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	barrier.Transition.StateBefore = before;
	barrier.Transition.StateAfter = after;
	pList->ResourceBarrier( 1, &barrier );
}

// Frame ids are 28-bit and never 0 (XeFG rejects present id 0).
uint32_t ClampFrameId( uint32_t nId )
{
	nId &= kFrameIdMask;
	return nId ? nId : 1u;
}

// The low-latency technology of an adapter vendor.
LatencyKindDX12 LatencyKindForVendor( unsigned nVendor )
{
	switch ( nVendor )
	{
	case 0x10de:
		return LatencyKindDX12::Reflex;
	case 0x1002:
		return LatencyKindDX12::AntiLag2;
	case 0x8086:
		return LatencyKindDX12::XeLL;
	default:
		return LatencyKindDX12::None;
	}
}

void DlssgError( const sl::APIError &error )
{
	Warning( "ShaderAPIDX12 framegen: DLSS-G API error 0x%08x\n", static_cast<unsigned>( error.hres ) );
}

void XefgLog( const char *pszMessage, xefg_swapchain_logging_level_t level, void * )
{
	if ( level >= XEFG_SWAPCHAIN_LOGGING_LEVEL_WARNING )
		Warning( "ShaderAPIDX12 framegen: XeFG: %s\n", pszMessage ? pszMessage : "" );
	else
		Msg( "ShaderAPIDX12 framegen: XeFG: %s\n", pszMessage ? pszMessage : "" );
}

void XellLog( const char *pszMessage, xell_logging_level_t level )
{
	if ( level >= XELL_LOGGING_LEVEL_WARNING )
		Warning( "ShaderAPIDX12 framegen: XeLL: %s\n", pszMessage ? pszMessage : "" );
	else
		Msg( "ShaderAPIDX12 framegen: XeLL: %s\n", pszMessage ? pszMessage : "" );
}

// Picks a provider from an FFX GET_VERSIONS list (newest first): the first entry, logging every name.
bool SelectFfxVersion( PfnFfxQuery query, ID3D12Device *pDevice, uint64_t nCreateDescType, uint64_t &nVersionId, CUtlString &names )
{
	uint64_t nCount = 0;
	ffxQueryDescGetVersions versions{};
	versions.header.type = FFX_API_QUERY_DESC_TYPE_GET_VERSIONS;
	versions.createDescType = nCreateDescType;
	versions.device = pDevice;
	versions.outputCount = &nCount;
	if ( query( nullptr, &versions.header ) != FFX_API_RETURN_OK || !nCount )
		return false;
	CUtlVector<uint64_t> ids;
	CUtlVector<const char *> versionNames;
	ids.SetCount( static_cast<int>( nCount ) );
	ids.FillWithValue( 0 );
	versionNames.SetCount( static_cast<int>( nCount ) );
	versionNames.FillWithValue( nullptr );
	versions.versionIds = ids.Base();
	versions.versionNames = versionNames.Base();
	if ( query( nullptr, &versions.header ) != FFX_API_RETURN_OK )
		return false;
	names.Clear();
	for ( int i = 0; i < versionNames.Count(); ++i )
	{
		names += i ? ", " : "";
		names += versionNames[i] ? versionNames[i] : "?";
	}
	nVersionId = ids[0];
	return true;
}

void SetFloat4x4( sl::float4x4 &m, const float ( &rows )[16] )
{
	for ( uint32_t i = 0; i < 4; ++i )
		m.setRow( i, sl::float4( rows[i * 4 + 0], rows[i * 4 + 1], rows[i * 4 + 2], rows[i * 4 + 3] ) );
}
} // namespace

// Streamline exports (sl.interposer.dll) and the feature functions resolved through slGetFeatureFunction.
struct CFrameGenDX12::SlApi
{
	HMODULE module = nullptr; // never freed: Streamline must stay resident while any proxy object exists
	PFun_slInit *init = nullptr;
	PFun_slShutdown *shutdown = nullptr;
	PFun_slIsFeatureSupported *isFeatureSupported = nullptr;
	PFun_slSetFeatureLoaded *setFeatureLoaded = nullptr;
	PFun_slSetTagForFrame *setTagForFrame = nullptr;
	PFun_slSetConstants *setConstants = nullptr;
	PFun_slGetFeatureRequirements *getFeatureRequirements = nullptr;
	PFun_slUpgradeInterface *upgradeInterface = nullptr;
	PFun_slGetNativeInterface *getNativeInterface = nullptr;
	PFun_slGetFeatureFunction *getFeatureFunction = nullptr;
	PFun_slGetNewFrameToken *getNewFrameToken = nullptr;
	PFun_slSetD3DDevice *setD3DDevice = nullptr;
	PFun_slFreeResources *freeResources = nullptr;
	PFun_slDLSSGSetOptions *dlssgSetOptions = nullptr;
	PFun_slDLSSGGetState *dlssgGetState = nullptr;
	PFun_slReflexSetOptions *reflexSetOptions = nullptr;
	PFun_slReflexSleep *reflexSleep = nullptr;
	PFun_slReflexGetState *reflexGetState = nullptr;
	PFun_slPCLSetMarker *pclSetMarker = nullptr;
	wchar_t pluginPath[MAX_PATH] = {};
	const wchar_t *pluginPaths[1] = {};
	bool reflexReported = false;

	// Keep the two 64-frame report arrays off the hot marker path.
	__declspec( noinline ) void ReportReflexLatency()
	{
		sl::ReflexState state{};
		if ( reflexGetState( state ) == sl::Result::eOk && state.latencyReportAvailable )
		{
			reflexReported = true;
			Msg( "ShaderAPIDX12 framegen: Reflex latency report available; low latency %s\n",
			    state.lowLatencyAvailable ? "available" : "unavailable" );
		}
	}
};

struct CFrameGenDX12::FfxFgApi
{
	HMODULE loader = nullptr, effect = nullptr; // effect loaded first by full path so the loader's bare-name load binds it
	PfnFfxCreateContext createContext = nullptr;
	PfnFfxDestroyContext destroyContext = nullptr;
	PfnFfxConfigure configure = nullptr;
	PfnFfxQuery query = nullptr;
	PfnFfxDispatch dispatch = nullptr;
	uint64_t fgVersionId = 0, swapChainVersionId = 0;
};

struct CFrameGenDX12::XefgApi
{
	HMODULE xefg = nullptr;
	decltype( &xefgSwapChainGetVersion ) getVersion = nullptr;
	decltype( &xefgSwapChainD3D12CreateContext ) createContext = nullptr;
	decltype( &xefgSwapChainD3D12GetProperties ) getProperties = nullptr;
	decltype( &xefgSwapChainD3D12InitFromSwapChain ) initFromSwapChain = nullptr;
	decltype( &xefgSwapChainD3D12GetSwapChainPtr ) getSwapChainPtr = nullptr;
	decltype( &xefgSwapChainD3D12TagFrameResource ) tagFrameResource = nullptr;
	decltype( &xefgSwapChainTagFrameConstants ) tagFrameConstants = nullptr;
	decltype( &xefgSwapChainSetEnabled ) setEnabled = nullptr;
	decltype( &xefgSwapChainSetPresentId ) setPresentId = nullptr;
	decltype( &xefgSwapChainGetLastPresentStatus ) getLastPresentStatus = nullptr;
	decltype( &xefgSwapChainSetLoggingCallback ) setLoggingCallback = nullptr;
	decltype( &xefgSwapChainDestroy ) destroy = nullptr;
	decltype( &xefgSwapChainSetLatencyReduction ) setLatencyReduction = nullptr;
	decltype( &xefgSwapChainSetNumInterpolatedFrames ) setNumInterpolatedFrames = nullptr;
	decltype( &xefgSwapChainSetUiCompositionState ) setUiCompositionState = nullptr;
};

// libxell.dll: XeFG's latency reduction and standalone XeLL.
struct CFrameGenDX12::XellApi
{
	HMODULE module = nullptr;
	decltype( &xellD3D12CreateContext ) createContext = nullptr;
	decltype( &xellDestroyContext ) destroy = nullptr;
	decltype( &xellSetSleepMode ) setSleepMode = nullptr;
	decltype( &xellSleep ) sleep = nullptr;
	decltype( &xellAddMarkerData ) addMarkerData = nullptr;
	decltype( &xellSetLoggingCallback ) setLoggingCallback = nullptr;
	decltype( &xellGetVersion ) getVersion = nullptr;
	uint64_t sleepKey = ~0ull; // last xellSetSleepMode (interval | low latency << 32) on the live context
	// Activation can happen mid-frame, with older presents still queued. The client publishes
	// the first complete frame; the presenting thread latches it until the next idle reset.
	CInterlockedUInt firstSimulation;
	bool presenting = false;
};

CFrameGenDX12::CFrameGenDX12() = default;

CFrameGenDX12::~CFrameGenDX12()
{
	Shutdown();
}

void CFrameGenDX12::Fail( const char *pszFormat, ... )
{
	char szMessage[512];
	va_list args;
	va_start( args, pszFormat );
	V_vsnprintf( szMessage, sizeof( szMessage ), pszFormat, args );
	va_end( args );
	m_LastError = szMessage;
	Warning( "ShaderAPIDX12 framegen: %s\n", szMessage );
}

//-----------------------------------------------------------------------------
// Purpose: Decides provider availability for this device and logs it
//-----------------------------------------------------------------------------
bool CFrameGenDX12::Initialize( ID3D12Device *pDevice, IDXGIFactory6 *pFactory, const MaterialAdapterInfo_t &adapter, const wchar_t *pszModuleDir, bool bVerbose )
{
	Shutdown();
	if ( !pDevice || !pFactory )
		return false;
	m_pDevice = pDevice;
	m_pFactory = pFactory;
	m_bVerbose = bVerbose;
	m_nVendor = adapter.m_VendorID;
	m_nDeviceId = adapter.m_DeviceID;
	m_AdapterLuid = pDevice->GetAdapterLuid();
	V_wcscpy_safe( m_szDir, pszModuleDir );
	AppendSeparator( m_szDir, MAX_PATH );
	LoadStreamline();
	LoadFfx();
	LoadXell();
	LoadXefg();
	Msg( "ShaderAPIDX12 framegen: adapter vendor 0x%04x device 0x%04x\n", m_nVendor, m_nDeviceId );
	const char *const pszNames[] = { "dlssg", "fsr", "xefg" };
	const Provider *const pProviders[] = { &m_Dlssg, &m_Fsr, &m_Xefg };
	for ( size_t i = 0; i < ARRAYSIZE( pProviders ); ++i )
	{
		if ( pProviders[i]->available )
			Msg( "ShaderAPIDX12 framegen: %s available (%s)\n", pszNames[i], pProviders[i]->version.Get() );
		else
			Msg( "ShaderAPIDX12 framegen: %s unavailable: %s\n", pszNames[i], pProviders[i]->reason.Get() );
	}

	// One low-latency setting, dispatched by adapter vendor. -dx12latency reflex|antilag2|xell replaces the vendor
	// choice to probe another provider on this adapter.
	m_LatencyVendor = LatencyKindForVendor( m_nVendor );
	const char *pszForced = CommandLine() ? CommandLine()->ParmValue( "-dx12latency", static_cast<const char *>( nullptr ) ) : nullptr;
	if ( pszForced )
	{
		if ( !V_stricmp( pszForced, "reflex" ) )
			m_LatencyVendor = LatencyKindDX12::Reflex;
		else if ( !V_stricmp( pszForced, "antilag2" ) )
			m_LatencyVendor = LatencyKindDX12::AntiLag2;
		else if ( !V_stricmp( pszForced, "xell" ) )
			m_LatencyVendor = LatencyKindDX12::XeLL;
		else
			Warning( "ShaderAPIDX12 latency: -dx12latency %s is not reflex, antilag2 or xell; using the adapter vendor's provider\n", pszForced );
	}
	if ( m_LatencyVendor == LatencyKindDX12::None )
		m_LatencyReason.Format( "no low-latency provider for adapter vendor 0x%04x", m_nVendor );
	else if ( m_LatencyVendor == LatencyKindDX12::Reflex && !m_pSl )
		m_LatencyReason = m_Dlssg.reason;
	else if ( m_LatencyVendor == LatencyKindDX12::XeLL && !m_pXell )
		m_LatencyReason = "libxell.dll not installed beside the renderer";
	// Initialize sends the disabled state to the driver. Update enables Anti-Lag 2 at simulation start.
	if ( m_LatencyVendor == LatencyKindDX12::AntiLag2 )
		InitAntiLag2();
	Msg( "ShaderAPIDX12 latency: %s%s%s\n", LatencyKindNameDX12( m_LatencyVendor ), m_LatencyReason.IsEmpty() ? "" : " unavailable: ", m_LatencyReason.Get() );
	return true;
}

//-----------------------------------------------------------------------------
// Low latency: vendor dispatch, one sleeper per frame
//-----------------------------------------------------------------------------
void CFrameGenDX12::LoadXell()
{
	HMODULE hXell = LoadProviderModule( m_szDir, L"libxell.dll" );
	if ( !hXell )
		return;
	XellApi *pApi = new XellApi;
	pApi->module = hXell;
	if ( !ResolveExport( hXell, "xellD3D12CreateContext", pApi->createContext ) || !ResolveExport( hXell, "xellDestroyContext", pApi->destroy ) || !ResolveExport( hXell, "xellSetSleepMode", pApi->setSleepMode ) ||
	    !ResolveExport( hXell, "xellSleep", pApi->sleep ) || !ResolveExport( hXell, "xellAddMarkerData", pApi->addMarkerData ) || !ResolveExport( hXell, "xellSetLoggingCallback", pApi->setLoggingCallback ) ||
	    !ResolveExport( hXell, "xellGetVersion", pApi->getVersion ) )
	{
		Warning( "ShaderAPIDX12 framegen: libxell.dll lacks a required export\n" );
		FreeLibrary( hXell );
		delete pApi;
		return;
	}
	m_pXell = pApi;
}

void CFrameGenDX12::InitAntiLag2()
{
	// The SDK queries the AMD D3D12 extension on this device, not just the presence of the driver DLL.
	AMD::AntiLag2DX12::Context *pContext = new AMD::AntiLag2DX12::Context;
	const HRESULT hr = AMD::AntiLag2DX12::Initialize( pContext, m_pDevice );
	if ( hr != S_OK )
	{
		delete pContext;
		if ( hr == E_HANDLE )
			m_LatencyReason = "the AMD driver extension (amdxc64.dll) is not loaded: not an AMD adapter/driver";
		else
			m_LatencyReason.Format( "the driver has no Anti-Lag 2 interface (0x%08x; needs RDNA and Adrenalin 24.7.1 or newer)", static_cast<unsigned>( hr ) );
		return;
	}
	m_pAntiLag2 = pContext;
}

bool CFrameGenDX12::EnsureXellContext()
{
	if ( m_hXell )
		return true;
	if ( !m_pXell )
	{
		m_LastError = "libxell.dll not installed beside the renderer";
		return false;
	}
	xell_context_handle_t hXell = nullptr;
	const xell_result_t result = m_pXell->createContext( m_pDevice, &hXell );
	if ( result != XELL_RESULT_SUCCESS || !hXell )
	{
		Fail( "xellD3D12CreateContext failed (%d)", static_cast<int>( result ) );
		return false;
	}
	m_hXell = hXell;
	m_pXell->sleepKey = ~0ull;
	m_pXell->firstSimulation = 0;
	m_pXell->presenting = false;
	if ( m_bVerbose )
		m_pXell->setLoggingCallback( hXell, XELL_LOGGING_LEVEL_DEBUG, XellLog );
	return true;
}

// Caller holds m_MarkerMutex and has drained presentation and the GPU.
void CFrameGenDX12::DestroyXellContext()
{
	if ( m_hXell )
	{
		m_pXell->destroy( static_cast<xell_context_handle_t>( m_hXell ) );
		m_hXell = nullptr;
	}
}

// Brings up the vendor provider; m_LatencyReason says why it cannot run.
bool CFrameGenDX12::EnsureLatencyProvider()
{
	switch ( m_LatencyVendor )
	{
	case LatencyKindDX12::Reflex:
		if ( !m_pSl )
			return false;
		if ( EnsureStreamline() )
			return true;
		m_LatencyReason = m_LastError;
		return false;
	case LatencyKindDX12::AntiLag2:
		return m_pAntiLag2 != nullptr;
	case LatencyKindDX12::XeLL:
		// XeLL's integration checklist permits cross-vendor use only while XeSS-FG is enabled.
		if ( m_nVendor != 0x8086 )
		{
			m_LatencyReason = "standalone XeLL requires an Intel GPU; other vendors require XeSS-FG";
			return false;
		}
		if ( EnsureXellContext() )
			return true;
		m_LatencyReason = m_LastError;
		return false;
	default:
		return false;
	}
}

// The provider that sleeps this frame: XeLL under XeFG, else the vendor provider while a mode (or a frame
// generator) asks for low latency and the provider is up.
LatencyKindDX12 CFrameGenDX12::Sleeper() const
{
	if ( m_Kind == FrameGenKindDX12::XeFG )
		return m_hXell ? LatencyKindDX12::XeLL : LatencyKindDX12::None;
	if ( !EffectiveLatencyMode() )
		return LatencyKindDX12::None;
	switch ( m_LatencyVendor )
	{
	case LatencyKindDX12::Reflex:
		return m_bSlInitialized && m_pSl->reflexSleep ? LatencyKindDX12::Reflex : LatencyKindDX12::None;
	case LatencyKindDX12::AntiLag2:
		return m_pAntiLag2 ? LatencyKindDX12::AntiLag2 : LatencyKindDX12::None;
	case LatencyKindDX12::XeLL:
		return m_nVendor == 0x8086 && m_hXell ? LatencyKindDX12::XeLL : LatencyKindDX12::None;
	default:
		return LatencyKindDX12::None;
	}
}

int CFrameGenDX12::LatencyStatus() const
{
	if ( !m_nLatencyMode )
		return SHADERAPIDX12_REFLEX_STATUS_OFF;
	const LatencyKindDX12 sleeper = Sleeper();
	if ( sleeper == LatencyKindDX12::None )
		return SHADERAPIDX12_REFLEX_STATUS_UNAVAILABLE;
	// Boost exists only for Reflex; Anti-Lag 2 and XeLL run mode 2 as plain low latency.
	const bool bBoost = sleeper == LatencyKindDX12::Reflex && EffectiveLatencyMode() == SHADERAPIDX12_REFLEX_LOW_LATENCY_BOOST;
	return SHADERAPIDX12_REFLEX_STATUS_ACTIVE | ( static_cast<int>( sleeper ) << 8 ) | ( bBoost ? 1 << 16 : 0 );
}

//-----------------------------------------------------------------------------
// Purpose: Configures every live provider for the current sleeper: the sleeper gets the mode and the fps_max
//          limiter, the others are switched off. Caller holds m_MarkerMutex.
//-----------------------------------------------------------------------------
void CFrameGenDX12::ApplyLatency()
{
	const LatencyKindDX12 sleeper = Sleeper();
	if ( m_bSlInitialized && m_pSl->reflexSetOptions )
	{
		sl::ReflexOptions options{};
		if ( sleeper == LatencyKindDX12::Reflex )
		{
			options.mode = EffectiveLatencyMode() == SHADERAPIDX12_REFLEX_LOW_LATENCY_BOOST ? sl::ReflexMode::eLowLatencyWithBoost : sl::ReflexMode::eLowLatency;
			// Reflex limits displayed frames under both DLSS-G and FSR FG. fps_max limits rendered
			// frames, so include the interpolated presents or x2 will halve the game's frame rate.
			const float flDisplayLimit = m_Kind == FrameGenKindDX12::None ?
			    m_flFpsLimit : m_flFpsLimit * float( 1 + m_nGenerated );
			options.frameLimitUs = flDisplayLimit > 0.f ? static_cast<uint32_t>( 1000000.f / flDisplayLimit ) : 0u;
		}
		const sl::Result result = m_pSl->reflexSetOptions( options );
		if ( result != sl::Result::eOk )
			Warning( "ShaderAPIDX12 framegen: slReflexSetOptions failed (sl::Result %d)\n", static_cast<int>( result ) );
	}
	if ( m_hXell )
	{
		xell_sleep_params_t params{};
		if ( sleeper == LatencyKindDX12::XeLL )
		{
			params.bLowLatencyMode = 1;
			// XeLL caps displayed frames with XeSS-FG (30 gives 15 rendered at x2).
			const float flDisplayLimit =
			    m_Kind == FrameGenKindDX12::XeFG ? m_flFpsLimit * float( 1 + m_nGenerated ) : m_flFpsLimit;
			params.minimumIntervalUs = flDisplayLimit > 0.f ? static_cast<uint32_t>( 1000000.f / flDisplayLimit ) : 0u;
		}
		const uint64_t nKey = params.minimumIntervalUs | ( static_cast<uint64_t>( params.bLowLatencyMode ) << 32 );
		if ( nKey != m_pXell->sleepKey )
		{
			const xell_result_t result = m_pXell->setSleepMode( static_cast<xell_context_handle_t>( m_hXell ), &params );
			if ( result == XELL_RESULT_SUCCESS )
			{
				if ( !params.bLowLatencyMode )
				{
					m_pXell->firstSimulation = 0;
					m_pXell->presenting = false;
				}
				m_pXell->sleepKey = nKey;
			}
			else
				Warning( "ShaderAPIDX12 framegen: xellSetSleepMode failed (%d)\n", static_cast<int>( result ) );
		}
	}
	if ( m_pAntiLag2 )
	{
		// Update() carries the state into the driver on the sleep call; switching off has to reach it now, since
		// no sleep call follows. The delay inside that Update is a no-op once disabled.
		m_nAntiLag2MaxFps = sleeper == LatencyKindDX12::AntiLag2 && m_flFpsLimit > 0.f ? static_cast<unsigned>( m_flFpsLimit + 0.5f ) : 0u;
		if ( sleeper != LatencyKindDX12::AntiLag2 && m_pAntiLag2->m_enabled )
			AMD::AntiLag2DX12::Update( m_pAntiLag2, false, 0 );
	}
}

//-----------------------------------------------------------------------------
// Purpose: The user's low-latency mode; the vendor provider comes up on first use and the mode is re-applied at
//          every kind switch
//-----------------------------------------------------------------------------
int CFrameGenDX12::SetLatencyMode( int nMode )
{
	AUTO_LOCK( m_MarkerMutex );
	m_nLatencyMode = clamp( nMode, 0, 2 );
	const bool bProvider = !m_nLatencyMode || EnsureLatencyProvider();
	ApplyLatency();
	if ( !m_nLatencyMode )
		return SHADERAPIDX12_REFLEX_STATUS_OFF;
	if ( !bProvider && m_Kind != FrameGenKindDX12::XeFG )
	{
		m_LastError.Format( "%s: %s", LatencyKindNameDX12( m_LatencyVendor ), m_LatencyReason.Get() );
		return SHADERAPIDX12_REFLEX_STATUS_UNAVAILABLE;
	}
	return SHADERAPIDX12_REFLEX_STATUS_ACTIVE;
}

// FSR frame generation: the frame-interpolation chain reads this private data on every present it makes and
// calls SetFrameGenFrameType itself (FSR 3.1.1+, see the Anti-Lag 2 SDK README). Written only when it changes.
void CFrameGenDX12::SetAntiLag2SwapData( IDXGISwapChain3 *pSwap )
{
	const bool bEnabled = Sleeper() == LatencyKindDX12::AntiLag2;
	if ( pSwap == m_pAntiLag2DataSwap && bEnabled == m_bAntiLag2DataEnabled )
		return;
	// {5083ae5b-8070-4fca-8ee5-3582dd367d13}
	static const GUID IID_IFfxAntiLag2Data = { 0x5083ae5b, 0x8070, 0x4fca, { 0x8e, 0xe5, 0x35, 0x82, 0xdd, 0x36, 0x7d, 0x13 } };

	struct AntiLag2Data
	{
		AMD::AntiLag2DX12::Context *context;
		bool enabled;
	} data{ m_pAntiLag2, bEnabled };

	const HRESULT hr = pSwap->SetPrivateData( IID_IFfxAntiLag2Data, sizeof( data ), &data );
	if ( FAILED( hr ) )
	{
		Warning( "ShaderAPIDX12 framegen: Anti-Lag 2 swap-chain data failed (0x%08x)\n", static_cast<unsigned>( hr ) );
		return;
	}
	m_pAntiLag2DataSwap = pSwap;
	m_bAntiLag2DataEnabled = bEnabled;
}

FrameGenKindDX12 CFrameGenDX12::Resolve( int nMode ) const
{
	switch ( nMode )
	{
	case 1:
		if ( m_Dlssg.available )
			return FrameGenKindDX12::DLSSG;
		if ( m_Fsr.available )
			return FrameGenKindDX12::FSR;
		return m_Xefg.available ? FrameGenKindDX12::XeFG : FrameGenKindDX12::None;
	case 2:
		return m_Dlssg.available ? FrameGenKindDX12::DLSSG : FrameGenKindDX12::None;
	case 3:
		return m_Fsr.available ? FrameGenKindDX12::FSR : FrameGenKindDX12::None;
	case 4:
		return m_Xefg.available ? FrameGenKindDX12::XeFG : FrameGenKindDX12::None;
	default:
		return FrameGenKindDX12::None;
	}
}

const char *CFrameGenDX12::UnavailableReason( FrameGenKindDX12 kind ) const
{
	switch ( kind )
	{
	case FrameGenKindDX12::DLSSG:
		return m_Dlssg.available ? "available" : m_Dlssg.reason.Get();
	case FrameGenKindDX12::FSR:
		return m_Fsr.available ? "available" : m_Fsr.reason.Get();
	case FrameGenKindDX12::XeFG:
		return m_Xefg.available ? "available" : m_Xefg.reason.Get();
	default:
		return "no provider";
	}
}

IDXGIFactory6 *CFrameGenDX12::SwapChainFactory() const
{
	return m_Kind == FrameGenKindDX12::DLSSG ? m_pSlFactory.Get() : nullptr;
}

//-----------------------------------------------------------------------------
// Streamline (DLSS-G)
//-----------------------------------------------------------------------------
void CFrameGenDX12::LoadStreamline()
{
	if ( m_nVendor != 0x10de )
	{
		m_Dlssg.reason = "DLSS-G needs an NVIDIA RTX adapter";
		return;
	}
	wchar_t szPath[MAX_PATH];
	if ( !BuildPath( szPath, m_szDir, L"sl.interposer.dll" ) || GetFileAttributesW( szPath ) == INVALID_FILE_ATTRIBUTES )
	{
		m_Dlssg.reason = "sl.interposer.dll not installed beside the renderer";
		return;
	}
	for ( const wchar_t *pszName : { L"sl.common.dll", L"sl.dlss_g.dll", L"sl.reflex.dll", L"sl.pcl.dll", L"nvngx_dlssg.dll" } )
	{
		if ( !FileExists( m_szDir, pszName ) )
		{
			m_Dlssg.reason.Format( "%ls not installed beside the renderer", pszName );
			return;
		}
	}
	if ( !VerifyStreamlineSignatureDX12( szPath ) )
	{
		m_Dlssg.reason = "sl.interposer.dll signature verification failed";
		return;
	}
	HMODULE hModule = LoadLibraryExW( szPath, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH );
	if ( !hModule )
	{
		m_Dlssg.reason.Format( "sl.interposer.dll failed to load (error %u)", static_cast<unsigned>( GetLastError() ) );
		return;
	}
	SlApi *pApi = new SlApi;
	pApi->module = hModule;
	if ( !ResolveExport( hModule, "slInit", pApi->init ) || !ResolveExport( hModule, "slShutdown", pApi->shutdown ) || !ResolveExport( hModule, "slIsFeatureSupported", pApi->isFeatureSupported ) ||
	    !ResolveExport( hModule, "slSetFeatureLoaded", pApi->setFeatureLoaded ) || !ResolveExport( hModule, "slSetTagForFrame", pApi->setTagForFrame ) || !ResolveExport( hModule, "slSetConstants", pApi->setConstants ) ||
	    !ResolveExport( hModule, "slGetFeatureRequirements", pApi->getFeatureRequirements ) || !ResolveExport( hModule, "slUpgradeInterface", pApi->upgradeInterface ) ||
	    !ResolveExport( hModule, "slGetNativeInterface", pApi->getNativeInterface ) || !ResolveExport( hModule, "slGetFeatureFunction", pApi->getFeatureFunction ) ||
	    !ResolveExport( hModule, "slGetNewFrameToken", pApi->getNewFrameToken ) || !ResolveExport( hModule, "slSetD3DDevice", pApi->setD3DDevice ) || !ResolveExport( hModule, "slFreeResources", pApi->freeResources ) )
	{
		delete pApi;
		m_Dlssg.reason = "sl.interposer.dll lacks a required export";
		return;
	}
	// The interposer stays loaded: its proxies and plugins are not unloadable mid-process.
	V_wcscpy_safe( pApi->pluginPath, m_szDir );
	const int nLength = V_wcslen( pApi->pluginPath );
	if ( nLength > 1 && ( pApi->pluginPath[nLength - 1] == L'\\' || pApi->pluginPath[nLength - 1] == L'/' ) )
		pApi->pluginPath[nLength - 1] = 0;
	pApi->pluginPaths[0] = pApi->pluginPath;
	m_pSl = pApi;
	char szVersion[64], szDlssgVersion[64];
	FileVersion( m_szDir, L"sl.interposer.dll", szVersion, sizeof( szVersion ) );
	FileVersion( m_szDir, L"nvngx_dlssg.dll", szDlssgVersion, sizeof( szDlssgVersion ) );
	// slInit is deferred to the first DLSS-G selection (F9); the feature probe runs there and may still demote it.
	m_Dlssg.version.Format( "Streamline %s, DLSS-G %s, signed; feature support checked on first use", szVersion, szDlssgVersion );
	m_Dlssg.available = true;
}

//-----------------------------------------------------------------------------
// Purpose: slInit once per device (manual hooking), proxies for device and factory, Reflex/DLSS-G support probes
//-----------------------------------------------------------------------------
bool CFrameGenDX12::EnsureStreamline()
{
	if ( m_bSlInitialized )
		return true;
	if ( !m_pSl )
		return false;
	static const bool s_bLog = CommandLine() && CommandLine()->CheckParm( "-dx12framegenlog" );
	const sl::Feature features[] = { sl::kFeatureDLSS_G, sl::kFeatureReflex, sl::kFeaturePCL };
	sl::Preferences pref{};
	pref.showConsole = false;
	pref.logLevel = s_bLog ? sl::LogLevel::eVerbose : sl::LogLevel::eOff;
	pref.pathsToPlugins = m_pSl->pluginPaths;
	pref.numPathsToPlugins = 1;
	pref.pathToLogsAndData = s_bLog ? m_pSl->pluginPath : nullptr;
	pref.flags = static_cast<sl::PreferenceFlags>( static_cast<uint64_t>( sl::PreferenceFlags::eUseManualHooking ) | static_cast<uint64_t>( sl::PreferenceFlags::eDisableCLStateTracking ) |
	    static_cast<uint64_t>( sl::PreferenceFlags::eUseFrameBasedResourceTagging ) );
	pref.featuresToLoad = features;
	pref.numFeaturesToLoad = ARRAYSIZE( features );
	pref.engine = sl::EngineType::eCustom;
	pref.engineVersion = "Source SDK 2013 DX12";
	pref.projectId = "6c3d9c52-8c1e-4b2a-9f4e-1b5a0d7e2c41";
	pref.renderAPI = sl::RenderAPI::eD3D12;
	sl::Result result = m_pSl->init( pref, sl::kSDKVersion );
	if ( result != sl::Result::eOk )
	{
		Fail( "slInit failed (sl::Result %d)", static_cast<int>( result ) );
		m_Dlssg.available = false;
		m_Dlssg.reason = m_LastError;
		return false;
	}
	m_bSlInitialized = true;
	const auto fail = [&]( const char *pszWhat, sl::Result r )
	{
		Fail( "%s (sl::Result %d)", pszWhat, static_cast<int>( r ) );
		m_Dlssg.available = false;
		m_Dlssg.reason = m_LastError;
		m_pSlFactory.Reset();
		m_pSlDevice.Reset();
		m_pSl->shutdown();
		m_bSlInitialized = false;
		return false;
	};
	result = m_pSl->setD3DDevice( m_pDevice );
	if ( result != sl::Result::eOk )
		return fail( "slSetD3DDevice failed", result );
	sl::AdapterInfo adapterInfo{};
	adapterInfo.deviceLUID = reinterpret_cast<uint8_t *>( &m_AdapterLuid );
	adapterInfo.deviceLUIDSizeInBytes = sizeof( m_AdapterLuid );
	// Reflex is mandatory (standalone and under DLSS-G); DLSS-G itself only demotes that provider.
	result = m_pSl->isFeatureSupported( sl::kFeatureReflex, adapterInfo );
	if ( result != sl::Result::eOk )
		return fail( "Reflex is not supported on this adapter", result );
	result = m_pSl->isFeatureSupported( sl::kFeatureDLSS_G, adapterInfo );
	if ( result != sl::Result::eOk )
	{
		m_Dlssg.available = false;
		m_Dlssg.reason.Format( "DLSS-G is not supported on this adapter/OS (hardware-accelerated GPU scheduling off?) (sl::Result %d)", static_cast<int>( result ) );
		Warning( "ShaderAPIDX12 framegen: %s\n", m_Dlssg.reason.Get() );
	}
	m_pSlDevice = m_pDevice;
	result = m_pSl->upgradeInterface( reinterpret_cast<void **>( m_pSlDevice.GetAddressOf() ) );
	if ( result != sl::Result::eOk )
		return fail( "slUpgradeInterface(device) failed", result );
	m_pSlFactory = m_pFactory;
	result = m_pSl->upgradeInterface( reinterpret_cast<void **>( m_pSlFactory.GetAddressOf() ) );
	if ( result != sl::Result::eOk )
		return fail( "slUpgradeInterface(factory) failed", result );
	void *pFunction = nullptr;

	const struct
	{
		sl::Feature feature;
		const char *name;
		void **slot;
	} functions[] = {
	    { sl::kFeatureDLSS_G, "slDLSSGSetOptions", reinterpret_cast<void **>( &m_pSl->dlssgSetOptions ) },
	    { sl::kFeatureDLSS_G, "slDLSSGGetState", reinterpret_cast<void **>( &m_pSl->dlssgGetState ) },
	    { sl::kFeatureReflex, "slReflexSetOptions", reinterpret_cast<void **>( &m_pSl->reflexSetOptions ) },
	    { sl::kFeatureReflex, "slReflexSleep", reinterpret_cast<void **>( &m_pSl->reflexSleep ) },
	    { sl::kFeatureReflex, "slReflexGetState", reinterpret_cast<void **>( &m_pSl->reflexGetState ) },
	    { sl::kFeaturePCL, "slPCLSetMarker", reinterpret_cast<void **>( &m_pSl->pclSetMarker ) },
	};

	for ( const auto &fn : functions )
	{
		if ( fn.feature == sl::kFeatureDLSS_G && !m_Dlssg.available )
			continue;
		pFunction = nullptr;
		result = m_pSl->getFeatureFunction( fn.feature, fn.name, pFunction );
		if ( result != sl::Result::eOk || !pFunction )
		{
			char szWhat[128];
			V_snprintf( szWhat, sizeof( szWhat ), "slGetFeatureFunction(%s) failed", fn.name );
			return fail( szWhat, result );
		}
		*fn.slot = pFunction;
	}
	m_bDlssgLoaded = m_Dlssg.available; // featuresToLoad loaded it at init when the adapter supports it
	Msg( "ShaderAPIDX12 framegen: Streamline initialised (manual hooking); Reflex and PCL loaded, DLSS-G %s\n", m_Dlssg.available ? "loaded" : m_Dlssg.reason.Get() );
	return true;
}

bool CFrameGenDX12::RecreateNativeQueue( ID3D12CommandQueue *&pQueue )
{
	D3D12_COMMAND_QUEUE_DESC desc{};
	desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	ID3D12CommandQueue *pNew = nullptr;
	const HRESULT hr = m_pDevice->CreateCommandQueue( &desc, IID_PPV_ARGS( &pNew ) );
	if ( FAILED( hr ) )
	{
		Fail( "CreateCommandQueue (native) failed (0x%08x)", static_cast<unsigned>( hr ) );
		return false;
	}
	pQueue = pNew;
	m_bQueueIsProxy = false;
	return true;
}

bool CFrameGenDX12::SelectDlssg( ID3D12CommandQueue *&pQueue )
{
	if ( !EnsureStreamline() )
		return false;
	if ( !m_Dlssg.available )
	{
		Fail( "%s", m_Dlssg.reason.Get() );
		return false;
	}
	if ( !m_bDlssgLoaded )
	{
		const sl::Result result = m_pSl->setFeatureLoaded( sl::kFeatureDLSS_G, true );
		if ( result != sl::Result::eOk )
		{
			Fail( "slSetFeatureLoaded(DLSS-G, true) failed (sl::Result %d)", static_cast<int>( result ) );
			return false;
		}
		m_bDlssgLoaded = true;
	}
	// The presenting queue must come from the proxy device so Streamline tracks it.
	D3D12_COMMAND_QUEUE_DESC desc{};
	desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	ID3D12CommandQueue *pNew = nullptr;
	const HRESULT hr = m_pSlDevice->CreateCommandQueue( &desc, IID_PPV_ARGS( &pNew ) );
	if ( FAILED( hr ) )
	{
		Fail( "CreateCommandQueue through the Streamline proxy failed (0x%08x)", static_cast<unsigned>( hr ) );
		return false;
	}
	pQueue = pNew;
	m_bQueueIsProxy = true;
	m_Kind = FrameGenKindDX12::DLSSG;
	// numFramesToGenerateMax is learned from slDLSSGGetState on the presenting thread (AfterPresent); until then the
	// request is the multiplier and the plugin clamps it itself.
	m_nGenerated = m_nDlssgMax ? MIN( m_nMultiplier - 1, m_nDlssgMax ) : m_nMultiplier - 1;
	m_bDlssgOptionsValid = false;
	m_bDlssgStatusLogged = false;
	ApplyLatency();
	Msg( "ShaderAPIDX12 framegen: DLSS-G selected, %u generated frame(s) per rendered frame requested\n", m_nGenerated );
	return true;
}

void CFrameGenDX12::ReleaseDlssg( ID3D12CommandQueue *&pQueue )
{
	if ( m_bSlInitialized )
	{
		if ( m_bDlssgOptionsValid )
			DlssgSetOptions( false, m_nDlssgWidth, m_nDlssgHeight );
		m_Kind = FrameGenKindDX12::None;
		ApplyLatency();
		m_pSl->freeResources( sl::kFeatureDLSS_G, sl::ViewportHandle( 0u ) );
		if ( m_bDlssgLoaded )
		{
			const sl::Result result = m_pSl->setFeatureLoaded( sl::kFeatureDLSS_G, false );
			if ( result != sl::Result::eOk )
				Warning( "ShaderAPIDX12 framegen: slSetFeatureLoaded(DLSS-G, false) failed (sl::Result %d)\n", static_cast<int>( result ) );
			m_bDlssgLoaded = false;
		}
	}
	m_bDlssgOptionsValid = false;
	if ( m_bQueueIsProxy )
		RecreateNativeQueue( pQueue );
}

bool CFrameGenDX12::DlssgSetOptions( bool bOn, uint32_t nWidth, uint32_t nHeight )
{
	sl::DLSSGOptions options{};
	options.mode = bOn ? sl::DLSSGMode::eOn : sl::DLSSGMode::eOff;
	options.numFramesToGenerate = MAX( 1u, m_nGenerated );
	options.flags = sl::DLSSGFlags::eRetainResourcesWhenOff;
	options.numBackBuffers = m_nDlssgBackBuffers;
	options.colorWidth = nWidth;
	options.colorHeight = nHeight;
	options.mvecDepthWidth = bOn ? m_nGuideWidth : nWidth;
	options.mvecDepthHeight = bOn ? m_nGuideHeight : nHeight;
	options.colorBufferFormat = m_PresentFormat;
	options.mvecBufferFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
	options.depthBufferFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
	options.hudLessBufferFormat = m_PresentFormat;
	options.onErrorCallback = DlssgError;
	const sl::Result result = m_pSl->dlssgSetOptions( sl::ViewportHandle( 0u ), options );
	if ( result != sl::Result::eOk )
	{
		Warning( "ShaderAPIDX12 framegen: slDLSSGSetOptions(%s) failed (sl::Result %d)\n", bOn ? "on" : "off", static_cast<int>( result ) );
		m_nRuntimeError = 1;
		return false;
	}
	m_bDlssgOptionsValid = true;
	m_bDlssgOn = bOn;
	m_nDlssgWidth = nWidth;
	m_nDlssgHeight = nHeight;
	m_nDlssgGenerated = m_nGenerated;
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: DLSS-G per-frame inputs (thread-safe Streamline calls on the recording thread)
//-----------------------------------------------------------------------------
bool CFrameGenDX12::SubmitDlssgFrame( const FrameGenDispatchDX12 &d )
{
	sl::FrameToken *pToken = nullptr;
	const uint32_t nId = ClampFrameId( d.frameId );
	if ( m_pSl->getNewFrameToken( pToken, &nId ) != sl::Result::eOk || !pToken )
		return false;
	const sl::ViewportHandle viewport( 0u );
	sl::Constants constants{};
	SetFloat4x4( constants.cameraViewToClip, d.camera.viewToClip );
	SetFloat4x4( constants.clipToCameraView, d.camera.clipToView );
	static const float s_Identity[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
	SetFloat4x4( constants.clipToLensClip, s_Identity );
	SetFloat4x4( constants.clipToPrevClip, d.camera.clipToPrevClip );
	SetFloat4x4( constants.prevClipToClip, d.camera.prevClipToClip );
	constants.jitterOffset = sl::float2( d.jitter[0], d.jitter[1] );
	// _rt_MotionVectors is in UV units (current - previous); Streamline normalises mvec * mvecScale, and its
	// pixel-space scale for NGX is mvecScale * size, i.e. the (-W, -H) the upscaler uses.
	constants.mvecScale = sl::float2( -1.f, -1.f );
	constants.cameraPinholeOffset = sl::float2( 0.f, 0.f );
	constants.cameraPos = sl::float3( d.camera.pos[0], d.camera.pos[1], d.camera.pos[2] );
	constants.cameraUp = sl::float3( d.camera.up[0], d.camera.up[1], d.camera.up[2] );
	constants.cameraRight = sl::float3( d.camera.right[0], d.camera.right[1], d.camera.right[2] );
	constants.cameraFwd = sl::float3( d.camera.fwd[0], d.camera.fwd[1], d.camera.fwd[2] );
	constants.cameraNear = d.camera.nearPlane;
	constants.cameraFar = d.camera.farPlane;
	constants.cameraFOV = d.camera.fovY;
	constants.cameraAspectRatio = d.camera.aspect;
	constants.motionVectorsInvalidValue = 0.f;
	constants.depthInverted = d.camera.inverted ? sl::Boolean::eTrue : sl::Boolean::eFalse;
	constants.cameraMotionIncluded = sl::Boolean::eTrue;
	constants.motionVectors3D = sl::Boolean::eFalse;
	constants.reset = d.reset ? sl::Boolean::eTrue : sl::Boolean::eFalse;
	constants.orthographicProjection = sl::Boolean::eFalse;
	constants.motionVectorsDilated = sl::Boolean::eFalse;
	constants.motionVectorsJittered = sl::Boolean::eFalse;
	sl::Result result = m_pSl->setConstants( constants, *pToken, viewport );
	if ( result != sl::Result::eOk )
	{
		Warning( "ShaderAPIDX12 framegen: slSetConstants failed (sl::Result %d)\n", static_cast<int>( result ) );
		return false;
	}
	sl::Extent guides{}, color{};
	guides.width = d.renderWidth;
	guides.height = d.renderHeight;
	color.width = d.width;
	color.height = d.height;
	sl::Resource depth( sl::ResourceType::eTex2d, d.depth, D3D12_RESOURCE_STATE_DEPTH_WRITE );
	sl::Resource motion( sl::ResourceType::eTex2d, d.motion, D3D12_RESOURCE_STATE_RENDER_TARGET );
	sl::Resource hudless( sl::ResourceType::eTex2d, d.hudless, kNpsr );
	sl::ResourceTag tags[3] = {
	    sl::ResourceTag( &depth, sl::kBufferTypeDepth, sl::ResourceLifecycle::eValidUntilPresent, &guides ),
	    sl::ResourceTag( &motion, sl::kBufferTypeMotionVectors, sl::ResourceLifecycle::eValidUntilPresent, &guides ),
	    sl::ResourceTag( &hudless, sl::kBufferTypeHUDLessColor, sl::ResourceLifecycle::eValidUntilPresent, &color ),
	};
	result = m_pSl->setTagForFrame( *pToken, viewport, tags, d.hudlessValid && d.hudless ? 3u : 2u, nullptr );
	if ( result != sl::Result::eOk )
	{
		Warning( "ShaderAPIDX12 framegen: slSetTagForFrame failed (sl::Result %d)\n", static_cast<int>( result ) );
		return false;
	}
	return true;
}

void CFrameGenDX12::SlMarker( uint32_t nMarker, uint32_t nFrameId )
{
	if ( !m_bSlInitialized || !m_pSl->pclSetMarker || !m_pSl->reflexSleep )
		return;
	sl::FrameToken *pToken = nullptr;
	const uint32_t nId = ClampFrameId( nFrameId );
	if ( m_pSl->getNewFrameToken( pToken, &nId ) != sl::Result::eOk || !pToken )
		return;
	switch ( nMarker )
	{
	case 1: // simulation start: Reflex sleeps here, then the marker
		m_pSl->reflexSleep( *pToken );
		m_pSl->pclSetMarker( sl::PCLMarker::eSimulationStart, *pToken );
		break;
	case 2:
		m_pSl->pclSetMarker( sl::PCLMarker::eSimulationEnd, *pToken );
		break;
	case 3:
		m_pSl->pclSetMarker( sl::PCLMarker::eRenderSubmitStart, *pToken );
		break;
	case 4:
		m_pSl->pclSetMarker( sl::PCLMarker::eRenderSubmitEnd, *pToken );
		break;
	case 5:
		m_pSl->pclSetMarker( sl::PCLMarker::ePresentStart, *pToken );
		break;
	case 6:
		m_pSl->pclSetMarker( sl::PCLMarker::ePresentEnd, *pToken );
		break;
	default:
		break;
	}
}

//-----------------------------------------------------------------------------
// FidelityFX frame generation
//-----------------------------------------------------------------------------
void CFrameGenDX12::LoadFfx()
{
	HMODULE hEffect = LoadProviderModule( m_szDir, L"amd_fidelityfx_framegeneration_dx12.dll" );
	if ( !hEffect )
	{
		m_Fsr.reason = "amd_fidelityfx_framegeneration_dx12.dll not installed beside the renderer";
		return;
	}
	HMODULE hLoader = LoadProviderModule( m_szDir, L"amd_fidelityfx_loader_dx12.dll" );
	if ( !hLoader )
	{
		FreeLibrary( hEffect );
		m_Fsr.reason = "amd_fidelityfx_loader_dx12.dll not installed beside the renderer";
		return;
	}
	FfxFgApi *pApi = new FfxFgApi;
	pApi->effect = hEffect;
	pApi->loader = hLoader;
	const auto fail = [&]( const char *pszReason )
	{
		FreeLibrary( pApi->loader );
		FreeLibrary( pApi->effect );
		delete pApi;
		m_Fsr.reason = pszReason;
	};
	if ( !ResolveExport( hLoader, "ffxCreateContext", pApi->createContext ) || !ResolveExport( hLoader, "ffxDestroyContext", pApi->destroyContext ) || !ResolveExport( hLoader, "ffxConfigure", pApi->configure ) ||
	    !ResolveExport( hLoader, "ffxQuery", pApi->query ) || !ResolveExport( hLoader, "ffxDispatch", pApi->dispatch ) )
		return fail( "amd_fidelityfx_loader_dx12.dll lacks a required FFX API export" );
	CUtlString fgNames, swapNames;
	if ( !SelectFfxVersion( pApi->query, m_pDevice, FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION, pApi->fgVersionId, fgNames ) )
		return fail( "no FFX frame-generation provider enumerated" );
	if ( !SelectFfxVersion( pApi->query, m_pDevice, FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_WRAP_DX12, pApi->swapChainVersionId, swapNames ) )
		return fail( "no FFX frame-interpolation swap-chain provider enumerated" );
	char szVersion[64];
	FileVersion( m_szDir, L"amd_fidelityfx_framegeneration_dx12.dll", szVersion, sizeof( szVersion ) );
	m_Fsr.version.Format( "%s; swap chain %s; runtime %s", fgNames.Get(), swapNames.Get(), szVersion );
	m_pFfx = pApi;
	m_Fsr.available = true;
}

void CFrameGenDX12::DestroyFfxContexts()
{
	if ( !m_pFfx )
		return;
	if ( m_pFfxFgContext )
	{
		m_pFfx->destroyContext( &m_pFfxFgContext, nullptr );
		m_pFfxFgContext = nullptr;
	}
	m_nFfxWidth = m_nFfxHeight = 0;
	m_bFfxEnabled = false;
}

bool CFrameGenDX12::CreateFfxFgContext( uint32_t nWidth, uint32_t nHeight, bool bInverted )
{
	if ( !m_pFfx )
		return false;
	ffxOverrideVersion override{};
	override.header.type = FFX_API_DESC_TYPE_OVERRIDE_VERSION;
	override.versionId = m_pFfx->fgVersionId;
	ffxCreateContextDescFrameGenerationHudless hudless{};
	hudless.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION_HUDLESS;
	hudless.hudlessBackBufferFormat = ffxApiGetSurfaceFormatDX12( m_PresentFormat );
	hudless.header.pNext = &override.header;
	ffxCreateContextDescFrameGenerationVersion version{};
	version.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION_VERSION;
	version.version = FFX_FRAMEGENERATION_VERSION;
	version.header.pNext = m_bHudless ? &hudless.header : &override.header;
	ffxCreateBackendDX12Desc backend{};
	backend.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12;
	backend.device = m_pDevice;
	backend.header.pNext = &version.header;
	ffxCreateContextDescFrameGeneration create{};
	create.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION;
	create.header.pNext = &backend.header;
	// Motion matches renderSize, including at 1:1. The output-sized allocation is only the upper bound.
	create.flags =
	    ( m_PresentFormat == DXGI_FORMAT_R16G16B16A16_FLOAT ? FFX_FRAMEGENERATION_ENABLE_HIGH_DYNAMIC_RANGE : 0 ) |
	    ( bInverted ? FFX_FRAMEGENERATION_ENABLE_DEPTH_INVERTED : 0 ) |
	    ( m_bVerbose ? FFX_FRAMEGENERATION_ENABLE_DEBUG_CHECKING : 0 );
	create.displaySize = { nWidth, nHeight };
	create.maxRenderSize = { nWidth, nHeight };
	create.backBufferFormat = hudless.hudlessBackBufferFormat;
	ffxContext context = nullptr;
	const ffxReturnCode_t created = m_pFfx->createContext( &context, &create.header, nullptr );
	if ( created != FFX_API_RETURN_OK || !context )
	{
		Fail( "ffxCreateContext(framegeneration) failed (%u) at %ux%u", created, nWidth, nHeight );
		return false;
	}
	m_pFfxFgContext = context;
	m_nFfxWidth = nWidth;
	m_nFfxHeight = nHeight;
	m_bFfxInverted = bInverted;
	m_bFfxEnabled = false;
	if ( m_bVerbose )
		Msg( "ShaderAPIDX12 framegen: FSR frame-generation context %ux%u inverted=%d\n", nWidth, nHeight, bInverted ? 1 : 0 );
	return true;
}

bool CFrameGenDX12::NeedsContext( uint32_t nWidth, uint32_t nHeight, bool bInverted ) const
{
	if ( m_Kind != FrameGenKindDX12::FSR )
		return false;
	return !m_pFfxFgContext || m_nFfxWidth != nWidth || m_nFfxHeight != nHeight || m_bFfxInverted != bInverted;
}

bool CFrameGenDX12::EnsureContext( uint32_t nWidth, uint32_t nHeight, bool bInverted )
{
	m_bInverted = bInverted;
	if ( !NeedsContext( nWidth, nHeight, bInverted ) )
		return true;
	DestroyFfxContexts();
	return CreateFfxFgContext( nWidth, nHeight, bInverted );
}

//-----------------------------------------------------------------------------
// XeSS-FG + XeLL
//-----------------------------------------------------------------------------
void CFrameGenDX12::LoadXefg()
{
	D3D12_FEATURE_DATA_SHADER_MODEL model{ D3D_SHADER_MODEL_6_4 };
	if ( FAILED( m_pDevice->CheckFeatureSupport( D3D12_FEATURE_SHADER_MODEL, &model, sizeof( model ) ) ) || model.HighestShaderModel < D3D_SHADER_MODEL_6_4 )
	{
		m_Xefg.reason = "XeSS-FG needs shader model 6.4";
		return;
	}
	if ( !m_pXell )
	{
		m_Xefg.reason = "libxell.dll not installed beside the renderer (or lacks a required export)";
		return;
	}
	HMODULE hXefg = LoadProviderModule( m_szDir, L"libxess_fg.dll" );
	if ( !hXefg )
	{
		m_Xefg.reason = "libxess_fg.dll not installed beside the renderer";
		return;
	}
	XefgApi *pApi = new XefgApi;
	pApi->xefg = hXefg;
	const auto fail = [&]( const char *pszReason )
	{
		FreeLibrary( pApi->xefg );
		delete pApi;
		m_Xefg.reason = pszReason;
	};
	if ( !ResolveExport( hXefg, "xefgSwapChainGetVersion", pApi->getVersion ) || !ResolveExport( hXefg, "xefgSwapChainD3D12CreateContext", pApi->createContext ) ||
	    !ResolveExport( hXefg, "xefgSwapChainD3D12GetProperties", pApi->getProperties ) || !ResolveExport( hXefg, "xefgSwapChainD3D12InitFromSwapChain", pApi->initFromSwapChain ) ||
	    !ResolveExport( hXefg, "xefgSwapChainD3D12GetSwapChainPtr", pApi->getSwapChainPtr ) || !ResolveExport( hXefg, "xefgSwapChainD3D12TagFrameResource", pApi->tagFrameResource ) ||
	    !ResolveExport( hXefg, "xefgSwapChainTagFrameConstants", pApi->tagFrameConstants ) || !ResolveExport( hXefg, "xefgSwapChainSetEnabled", pApi->setEnabled ) ||
	    !ResolveExport( hXefg, "xefgSwapChainSetPresentId", pApi->setPresentId ) || !ResolveExport( hXefg, "xefgSwapChainGetLastPresentStatus", pApi->getLastPresentStatus ) ||
	    !ResolveExport( hXefg, "xefgSwapChainSetLoggingCallback", pApi->setLoggingCallback ) || !ResolveExport( hXefg, "xefgSwapChainDestroy", pApi->destroy ) ||
	    !ResolveExport( hXefg, "xefgSwapChainSetLatencyReduction", pApi->setLatencyReduction ) || !ResolveExport( hXefg, "xefgSwapChainSetNumInterpolatedFrames", pApi->setNumInterpolatedFrames ) ||
	    !ResolveExport( hXefg, "xefgSwapChainSetUiCompositionState", pApi->setUiCompositionState ) )
		return fail( "libxess_fg.dll lacks a required export" );
	// Probe both contexts: XeLL is mandatory for XeFG.
	xell_context_handle_t hXellContext = nullptr;
	xell_result_t xellResult = m_pXell->createContext( m_pDevice, &hXellContext );
	if ( xellResult != XELL_RESULT_SUCCESS || !hXellContext )
	{
		char szReason[128];
		V_snprintf( szReason, sizeof( szReason ), "xellD3D12CreateContext failed (%d)", static_cast<int>( xellResult ) );
		return fail( szReason );
	}
	m_pXell->destroy( hXellContext );
	xefg_swapchain_handle_t hProbe = nullptr;
	const xefg_swapchain_result_t probe = pApi->createContext( m_pDevice, &hProbe );
	if ( probe != XEFG_SWAPCHAIN_RESULT_SUCCESS || !hProbe )
	{
		char szReason[128];
		V_snprintf( szReason, sizeof( szReason ), "xefgSwapChainD3D12CreateContext failed (%d)", static_cast<int>( probe ) );
		return fail( szReason );
	}
	pApi->destroy( hProbe );
	xefg_swapchain_version_t version{};
	xell_version_t xellVersion{};
	pApi->getVersion( &version );
	m_pXell->getVersion( &xellVersion );
	m_Xefg.version.Format( "XeFG %u.%u.%u, XeLL %u.%u.%u%s", version.major, version.minor, version.patch, xellVersion.major, xellVersion.minor, xellVersion.patch,
	    m_nVendor == 0x8086 ? "" : " (non-Intel adapter: one generated frame)" );
	m_pXefg = pApi;
	m_Xefg.available = true;
}

bool CFrameGenDX12::CreateXefgContext()
{
	AUTO_LOCK( m_MarkerMutex );
	if ( !EnsureXellContext() )
		return false;
	xefg_swapchain_handle_t hXefg = nullptr;
	const xefg_swapchain_result_t result = m_pXefg->createContext( m_pDevice, &hXefg );
	if ( result != XEFG_SWAPCHAIN_RESULT_SUCCESS || !hXefg )
	{
		Fail( "xefgSwapChainD3D12CreateContext failed (%d)", static_cast<int>( result ) );
		return false;
	}
	m_hXefg = hXefg;
	if ( m_bVerbose )
		m_pXefg->setLoggingCallback( hXefg, XEFG_SWAPCHAIN_LOGGING_LEVEL_DEBUG, XefgLog, this );
	const xefg_swapchain_result_t latency = m_pXefg->setLatencyReduction( hXefg, m_hXell );
	if ( latency != XEFG_SWAPCHAIN_RESULT_SUCCESS )
		Warning( "ShaderAPIDX12 framegen: xefgSwapChainSetLatencyReduction failed (%d)\n", static_cast<int>( latency ) );
	return true;
}

void CFrameGenDX12::DestroyXefgContext()
{
	if ( m_hXefg )
	{
		const xefg_swapchain_result_t result = m_pXefg->destroy( static_cast<xefg_swapchain_handle_t>( m_hXefg ) );
		if ( result != XEFG_SWAPCHAIN_RESULT_SUCCESS )
			Warning( "ShaderAPIDX12 framegen: xefgSwapChainDestroy failed (%d)\n", static_cast<int>( result ) );
		m_hXefg = nullptr;
		// The cross-vendor XeLL context retains timestamp queries from the previous proxy. Reusing it
		// resolves unwritten queries on the first present after a HUD mode or provider switch.
		if ( m_nVendor != 0x8086 )
		{
			AUTO_LOCK( m_MarkerMutex );
			DestroyXellContext();
		}
	}
	m_bXefgEnabled = false;
}

//-----------------------------------------------------------------------------
// Purpose: Kind switch at a GPU-idle boundary with no swap chain alive
//-----------------------------------------------------------------------------
bool CFrameGenDX12::Select( FrameGenKindDX12 kind, uint32_t nMultiplier, bool bHudless, ID3D12CommandQueue *&pQueue )
{
	AUTO_LOCK( m_MarkerMutex );
	m_LastError.Clear();
	// Tear down the previous kind (adopted chains were already released by the device).
	switch ( m_Kind )
	{
	case FrameGenKindDX12::DLSSG:
		ReleaseDlssg( pQueue );
		break;
	case FrameGenKindDX12::FSR:
		DestroyFfxContexts();
		break;
	case FrameGenKindDX12::XeFG:
		DestroyXefgContext();
		break;
	default:
		break;
	}
	m_pHudless.Reset();
	m_Kind = FrameGenKindDX12::None;
	m_nMultiplier = clamp( nMultiplier, 2u, 4u );
	m_bHudless = bHudless;
	m_nGenerated = 1;
	m_nPresented = 0;
	m_nRuntimeError = 0;
	bool bOk = true;
	switch ( kind )
	{
	case FrameGenKindDX12::DLSSG:
		bOk = m_Dlssg.available && SelectDlssg( pQueue );
		if ( !bOk && m_Kind == FrameGenKindDX12::DLSSG )
			ReleaseDlssg( pQueue );
		break;
	case FrameGenKindDX12::FSR:
		bOk = m_Fsr.available;
		if ( bOk )
		{
			m_Kind = FrameGenKindDX12::FSR; // contexts follow in AdoptSwapChain / EnsureContext
			Msg( "ShaderAPIDX12 framegen: FSR frame generation selected (1 generated frame per rendered frame)\n" );
		}
		break;
	case FrameGenKindDX12::XeFG:
		bOk = m_Xefg.available;
		if ( bOk )
		{
			m_Kind = FrameGenKindDX12::XeFG;
			m_bXefgWarned = false;
		}
		break;
	default:
		break;
	}
	if ( !bOk )
	{
		m_Kind = FrameGenKindDX12::None;
		if ( m_LastError.IsEmpty() )
			Fail( "%s is not available: %s", FrameGenKindNameDX12( kind ), UnavailableReason( kind ) );
	}
	else if ( m_Kind != FrameGenKindDX12::None && m_Kind != FrameGenKindDX12::XeFG )
	{
		// Frame generation adds a frame of latency: the vendor provider runs at least in low latency under it
		// (XeSS-FG brings XeLL itself).
		if ( EnsureLatencyProvider() )
			Msg( "ShaderAPIDX12 latency: %s low latency under %s\n", LatencyKindNameDX12( m_LatencyVendor ), FrameGenKindNameDX12( m_Kind ) );
		else
			Warning( "ShaderAPIDX12 latency: %s unavailable under %s: %s\n", LatencyKindNameDX12( m_LatencyVendor ), FrameGenKindNameDX12( m_Kind ), m_LatencyReason.Get() );
	}
	ApplyLatency();
	return bOk;
}

//-----------------------------------------------------------------------------
// Purpose: Takes over a fresh swap chain (no back-buffer references yet)
//-----------------------------------------------------------------------------
bool CFrameGenDX12::AdoptSwapChain( Microsoft::WRL::ComPtr<IDXGISwapChain3> &swap, ID3D12CommandQueue *pQueue, bool bInvertedDepth )
{
	if ( !swap )
		return false;
	DXGI_SWAP_CHAIN_DESC1 desc{};
	if ( FAILED( swap->GetDesc1( &desc ) ) )
	{
		Fail( "could not query the frame-generation swap chain" );
		return false;
	}
	m_PresentFormat = desc.Format;
	m_bInverted = bInvertedDepth;
	switch ( m_Kind )
	{
	case FrameGenKindDX12::DLSSG:
		m_nDlssgBackBuffers = desc.BufferCount;
		m_bDlssgOptionsValid = false;
		return true;
	case FrameGenKindDX12::FSR:
	{
		Microsoft::WRL::ComPtr<IDXGISwapChain4> chain4;
		if ( FAILED( swap.As( &chain4 ) ) )
		{
			Fail( "IDXGISwapChain4 unavailable for the FSR frame-interpolation wrap" );
			return false;
		}
		swap.Reset();
		// The wrap releases the application chain (it must be the only reference so the window frees it) and
		// creates the frame-interpolation chain for the same HWND/desc on its own present queue.
		IDXGISwapChain4 *pRaw = chain4.Detach();
		ffxOverrideVersion override{};
		override.header.type = FFX_API_DESC_TYPE_OVERRIDE_VERSION;
		override.versionId = m_pFfx->swapChainVersionId;
		ffxCreateContextDescFrameGenerationSwapChainVersionDX12 version{};
		version.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_VERSION_DX12;
		version.version = FFX_FRAMEGENERATION_SWAPCHAIN_DX12_VERSION;
		version.header.pNext = &override.header;
		ffxCreateContextDescFrameGenerationSwapChainWrapDX12 wrap{};
		wrap.header.type = FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_WRAP_DX12;
		wrap.header.pNext = &version.header;
		wrap.swapchain = &pRaw;
		wrap.gameQueue = pQueue;
		ffxContext context = nullptr;
		const ffxReturnCode_t created = m_pFfx->createContext( &context, &wrap.header, nullptr );
		if ( created != FFX_API_RETURN_OK || !context || !pRaw )
		{
			// The application chain was released inside the wrap; nothing is left to free.
			Fail( "ffxCreateContext(frame-interpolation swap chain) failed (%u)", created );
			return false;
		}
		m_pFfxSwapChainContext = context;
		swap.Attach( pRaw );
		return true;
	}
	case FrameGenKindDX12::XeFG:
	{
		if ( !CreateXefgContext() )
			return false;
		xefg_swapchain_d3d12_init_params_t params{};
		params.pApplicationSwapChain = swap.Detach(); // refcount 1; XeFG releases it
		params.initFlags = bInvertedDepth ? XEFG_SWAPCHAIN_INIT_FLAG_INVERTED_DEPTH : XEFG_SWAPCHAIN_INIT_FLAG_NONE;
		params.maxInterpolatedFrames = XEFG_SWAPCHAIN_USE_MAX_SUPPORTED_INTERPOLATED_FRAMES;
		params.creationNodeMask = 1;
		params.visibleNodeMask = 1;
		params.uiMode = XEFG_SWAPCHAIN_UI_MODE_AUTO;
		xefg_swapchain_handle_t hXefg = static_cast<xefg_swapchain_handle_t>( m_hXefg );
		xefg_swapchain_result_t result = m_pXefg->initFromSwapChain( hXefg, pQueue, &params );
		if ( result < XEFG_SWAPCHAIN_RESULT_SUCCESS )
		{
			Fail( "xefgSwapChainD3D12InitFromSwapChain failed (%d)", static_cast<int>( result ) );
			DestroyXefgContext();
			return false;
		}
		result = m_pXefg->getSwapChainPtr( hXefg, IID_PPV_ARGS( swap.ReleaseAndGetAddressOf() ) );
		if ( result < XEFG_SWAPCHAIN_RESULT_SUCCESS || !swap )
		{
			Fail( "xefgSwapChainD3D12GetSwapChainPtr failed (%d)", static_cast<int>( result ) );
			DestroyXefgContext();
			return false;
		}
		xefg_swapchain_properties_t properties{};
		uint32_t nMax = 1;
		if ( m_pXefg->getProperties( hXefg, nullptr, 0, 0, DXGI_FORMAT_UNKNOWN, &properties ) >= XEFG_SWAPCHAIN_RESULT_SUCCESS && properties.maxSupportedInterpolations )
			nMax = properties.maxSupportedInterpolations;
		// The paired XeLL context is now attached. Configure it even at x2 (the initial multiplier).
		{
			AUTO_LOCK( m_MarkerMutex );
			m_nGenerated = MIN( m_nMultiplier - 1, nMax );
			ApplyLatency();
		}
		result = m_pXefg->setNumInterpolatedFrames( hXefg, m_nGenerated );
		if ( result < XEFG_SWAPCHAIN_RESULT_SUCCESS )
			Warning( "ShaderAPIDX12 framegen: xefgSwapChainSetNumInterpolatedFrames(%u) failed (%d)\n", m_nGenerated, static_cast<int>( result ) );
		m_pXefg->setUiCompositionState( hXefg, m_bHudless ? XEFG_SWAPCHAIN_UI_COMPOSITION_STATE_ENABLED : XEFG_SWAPCHAIN_UI_COMPOSITION_STATE_DISABLED );
		m_bXefgEnabled = false; // the proxy starts disabled; BeforePresent enables it per frame
		m_nXefgBackBufferWidth = desc.Width;
		m_nXefgBackBufferHeight = desc.Height;
		Msg( "ShaderAPIDX12 framegen: XeSS-FG selected, %u generated frame(s) per rendered frame (max %u)\n", m_nGenerated, nMax );
		return true;
	}
	default:
		return true;
	}
}

void CFrameGenDX12::ReleaseSwapChain( Microsoft::WRL::ComPtr<IDXGISwapChain3> &swap )
{
	switch ( m_Kind )
	{
	case FrameGenKindDX12::FSR:
		if ( m_pFfx && m_pFfxFgContext && m_bFfxEnabled && swap )
		{
			ffxConfigureDescFrameGeneration config{};
			config.header.type = FFX_API_CONFIGURE_DESC_TYPE_FRAMEGENERATION;
			config.swapChain = swap.Get();
			config.frameGenerationEnabled = false;
			config.generationRect = { 0, 0, static_cast<int32_t>( m_nFfxWidth ), static_cast<int32_t>( m_nFfxHeight ) };
			m_pFfx->configure( &m_pFfxFgContext, &config.header );
			m_bFfxEnabled = false;
		}
		DestroyFfxContexts();
		swap.Reset();
		if ( m_pFfxSwapChainContext )
		{
			m_pFfx->destroyContext( &m_pFfxSwapChainContext, nullptr );
			m_pFfxSwapChainContext = nullptr;
		}
		break;
	case FrameGenKindDX12::XeFG:
		swap.Reset();
		DestroyXefgContext();
		break;
	default:
		swap.Reset();
		break;
	}
	m_pHudless.Reset();
	m_pPresentSwap = nullptr;
	m_pAntiLag2DataSwap = nullptr;
	m_bDlssgPresentCountValid = false;
}

void CFrameGenDX12::BeforeResize( IDXGISwapChain3 *pSwap )
{
	switch ( m_Kind )
	{
	case FrameGenKindDX12::DLSSG:
		// Streamline hooks ResizeBuffers itself; the next PrepareFrame re-sends the options for the new size (a
		// second slDLSSGSetOptions in the same frame is flagged as redundant by the plugin).
		m_bDlssgOptionsValid = false;
		break;
	case FrameGenKindDX12::FSR:
		// Interpolation off while the context still exists (the wrapper keeps calling the configured callback
		// otherwise); the context is recreated at the new display size by AfterResize.
		if ( m_pFfxFgContext && m_bFfxEnabled && pSwap )
		{
			ffxConfigureDescFrameGeneration config{};
			config.header.type = FFX_API_CONFIGURE_DESC_TYPE_FRAMEGENERATION;
			config.swapChain = pSwap;
			config.frameGenerationEnabled = false;
			config.generationRect = { 0, 0, static_cast<int32_t>( m_nFfxWidth ), static_cast<int32_t>( m_nFfxHeight ) };
			m_pFfx->configure( &m_pFfxFgContext, &config.header );
			m_bFfxEnabled = false;
		}
		DestroyFfxContexts();
		break;
	default:
		break;
	}
	m_pHudless.Reset();
}

bool CFrameGenDX12::AfterResize( uint32_t nWidth, uint32_t nHeight, DXGI_FORMAT format )
{
	m_PresentFormat = format;
	m_bDlssgPresentCountValid = false;
	switch ( m_Kind )
	{
	case FrameGenKindDX12::FSR:
		return CreateFfxFgContext( nWidth, nHeight, m_bInverted );
	case FrameGenKindDX12::XeFG:
		m_nXefgBackBufferWidth = nWidth;
		m_nXefgBackBufferHeight = nHeight;
		return true;
	default:
		return true;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Present-format HUD-less scene copy, created only when missing (replaced at idle boundaries)
//-----------------------------------------------------------------------------
bool CFrameGenDX12::EnsureHudless( uint32_t nWidth, uint32_t nHeight )
{
	const DXGI_FORMAT format = m_PresentFormat;
	if ( m_pHudless && m_nHudlessWidth == nWidth && m_nHudlessHeight == nHeight && m_HudlessFormat == format )
		return true;
	m_pHudless.Reset();
	D3D12_HEAP_PROPERTIES heap{};
	heap.Type = D3D12_HEAP_TYPE_DEFAULT;
	D3D12_RESOURCE_DESC desc{};
	desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	desc.Width = nWidth;
	desc.Height = nHeight;
	desc.DepthOrArraySize = 1;
	desc.MipLevels = 1;
	desc.Format = format;
	desc.SampleDesc.Count = 1;
	desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
	const HRESULT hr = CreateCommittedResourceDX12( m_pDevice, &heap, D3D12_HEAP_FLAG_NONE, &desc, kNpsr, nullptr, IID_PPV_ARGS( &m_pHudless ), "upscaler", "DX12 framegen hudless" );
	if ( FAILED( hr ) )
	{
		Fail( "hudless texture creation failed (0x%08x)", static_cast<unsigned>( hr ) );
		return false;
	}
	m_pHudless->SetName( L"ShaderAPIDX12 framegen hudless" );
	m_nHudlessWidth = nWidth;
	m_nHudlessHeight = nHeight;
	m_HudlessFormat = format;
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Records the per-frame provider work as one ExternalCommand
//-----------------------------------------------------------------------------
bool CFrameGenDX12::RecordDispatch( CCommandRecorderDX12 &recorder, const FrameGenDispatchDX12 &dispatch )
{
	FrameGenReplayPayloadDX12 payload{ this, dispatch };
	const bool resized = m_nGuideWidth != dispatch.renderWidth || m_nGuideHeight != dispatch.renderHeight;
	payload.dispatch.reset |= resized;
	switch ( m_Kind )
	{
	case FrameGenKindDX12::DLSSG:
		if ( !SubmitDlssgFrame( payload.dispatch ) )
			return false;
		break;
	case FrameGenKindDX12::FSR:
		if ( !m_pFfxFgContext || m_nFfxWidth != dispatch.width || m_nFfxHeight != dispatch.height || m_bFfxInverted != dispatch.camera.inverted )
			return false;
		break;
	case FrameGenKindDX12::XeFG:
		if ( !m_hXefg )
			return false;
		break;
	default:
		return false;
	}
	if ( resized )
	{
		m_nGuideWidth = dispatch.renderWidth;
		m_nGuideHeight = dispatch.renderHeight;
		m_bDlssgOptionsValid = false;
	}
	recorder.ExternalCommand( &CFrameGenDX12::ReplayThunk, payload );
	return true;
}

void CFrameGenDX12::ReplayThunk( ID3D12GraphicsCommandList *pList, ID3D12Device *, const void *pPayload ) noexcept
{
	FrameGenReplayPayloadDX12 payload;
	memcpy( &payload, pPayload, sizeof( payload ) );
	const FrameGenDispatchDX12 &d = payload.dispatch;
	const uint32_t nCode = payload.owner->Execute( pList, d );
	// `serial` is published last (each store is an interlocked exchange).
	d.result->code = nCode;
	d.result->frame = d.frame;
	d.result->serial = d.serial;
}

uint32_t CFrameGenDX12::Execute( ID3D12GraphicsCommandList *pList, const FrameGenDispatchDX12 &d ) noexcept
{
	// Motion is current - previous in UV. FSR and XeFG expect previous - current in render pixels.
	const float motionX = -float( d.renderWidth ), motionY = -float( d.renderHeight );
	switch ( m_Kind )
	{
	case FrameGenKindDX12::FSR:
	{
		if ( !m_pFfxFgContext )
			return kReplayNoContext;
		// Configure and prepare this frame together, in submission order with the
		// preceding Present. The recorder can replay before the next Present call.
		if ( !ConfigureFfxFrame( d.swap, d.hudless, d.presentSerial, d.width, d.height, true ) )
			return kReplayNoContext;
		Transition( pList, d.depth, d.depthBefore, kRead );
		Transition( pList, d.motion, d.motionBefore, kRead );
		ffxDispatchDescFrameGenerationPrepareV2 prepare{};
		prepare.header.type = FFX_API_DISPATCH_DESC_TYPE_FRAMEGENERATION_PREPARE_V2;
		prepare.frameID = d.presentSerial;
		prepare.flags = 0;
		prepare.commandList = pList;
		prepare.renderSize = { d.renderWidth, d.renderHeight };
		prepare.jitterOffset = { d.jitter[0], d.jitter[1] };
		prepare.motionVectorScale = { motionX, motionY };
		prepare.frameTimeDelta = d.frameTimeMs;
		prepare.reset = d.reset;
		prepare.cameraNear = d.camera.nearPlane;
		prepare.cameraFar = d.camera.farPlane;
		prepare.cameraFovAngleVertical = d.camera.fovY;
		prepare.viewSpaceToMetersFactor = kViewSpaceToMeters;
		prepare.depth = ffxApiGetResourceDX12( d.depth, FFX_API_RESOURCE_STATE_PIXEL_COMPUTE_READ );
		prepare.motionVectors = ffxApiGetResourceDX12( d.motion, FFX_API_RESOURCE_STATE_PIXEL_COMPUTE_READ );
		memcpy( prepare.cameraPosition, d.camera.pos, sizeof( prepare.cameraPosition ) );
		memcpy( prepare.cameraUp, d.camera.up, sizeof( prepare.cameraUp ) );
		memcpy( prepare.cameraRight, d.camera.right, sizeof( prepare.cameraRight ) );
		memcpy( prepare.cameraForward, d.camera.fwd, sizeof( prepare.cameraForward ) );
		ffxContext context = m_pFfxFgContext;
		const ffxReturnCode_t rc = m_pFfx->dispatch( &context, &prepare.header );
		Transition( pList, d.depth, kRead, D3D12_RESOURCE_STATE_DEPTH_WRITE );
		Transition( pList, d.motion, kRead, D3D12_RESOURCE_STATE_RENDER_TARGET );
		return rc == FFX_API_RETURN_OK ? 0u : ( 0x20000u | ( rc & 0xffffu ) );
	}
	case FrameGenKindDX12::XeFG:
	{
		if ( !m_hXefg )
			return kReplayNoContext;
		xefg_swapchain_handle_t hXefg = static_cast<xefg_swapchain_handle_t>( m_hXefg );
		const uint32_t nId = ClampFrameId( d.frameId );
		Transition( pList, d.depth, d.depthBefore, D3D12_RESOURCE_STATE_COPY_SOURCE );
		Transition( pList, d.motion, d.motionBefore, D3D12_RESOURCE_STATE_COPY_SOURCE );
		xefg_swapchain_d3d12_resource_data_t resource{};
		resource.validity = XEFG_SWAPCHAIN_RV_ONLY_NOW;
		resource.resourceBase = { 0, 0 };
		resource.resourceSize = { d.renderWidth, d.renderHeight };
		resource.incomingState = D3D12_RESOURCE_STATE_COPY_SOURCE;
		resource.type = XEFG_SWAPCHAIN_RES_DEPTH;
		resource.pResource = d.depth;
		xefg_swapchain_result_t worst = m_pXefg->tagFrameResource( hXefg, pList, nId, &resource );
		resource.type = XEFG_SWAPCHAIN_RES_MOTION_VECTOR;
		resource.pResource = d.motion;
		xefg_swapchain_result_t result = m_pXefg->tagFrameResource( hXefg, pList, nId, &resource );
		worst = MIN( worst, result );
		if ( d.hudlessValid && d.hudless )
		{
			resource.type = XEFG_SWAPCHAIN_RES_HUDLESS_COLOR;
			resource.resourceSize = { d.width, d.height };
			resource.validity = XEFG_SWAPCHAIN_RV_UNTIL_NEXT_PRESENT;
			resource.incomingState = kNpsr;
			resource.pResource = d.hudless;
			result = m_pXefg->tagFrameResource( hXefg, pList, nId, &resource );
			worst = MIN( worst, result );
		}
		xefg_swapchain_frame_constant_data_t constants{};
		memcpy( constants.viewMatrix, d.camera.view, sizeof( constants.viewMatrix ) );
		memcpy( constants.projectionMatrix, d.camera.proj, sizeof( constants.projectionMatrix ) );
		constants.jitterOffsetX = d.jitter[0];
		constants.jitterOffsetY = d.jitter[1];
		constants.motionVectorScaleX = motionX;
		constants.motionVectorScaleY = motionY;
		constants.resetHistory = d.reset ? 1u : 0u;
		constants.frameRenderTime = d.frameTimeMs;
		result = m_pXefg->tagFrameConstants( hXefg, nId, &constants );
		worst = MIN( worst, result );
		Transition( pList, d.depth, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE );
		Transition( pList, d.motion, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET );
		return worst >= XEFG_SWAPCHAIN_RESULT_SUCCESS ? 0u : ( 0x30000u | ( static_cast<uint32_t>( -static_cast<int>( worst ) ) & 0xffffu ) );
	}
	default:
		return 0; // DLSS-G: tags and constants went through Streamline at record time
	}
}

//-----------------------------------------------------------------------------
bool CFrameGenDX12::ConfigureFfxFrame( IDXGISwapChain3 *pSwap, ID3D12Resource *pHudless, uint64_t serial, uint32_t width, uint32_t height, bool active )
{
	ffxConfigureDescFrameGeneration config{};
	config.header.type = FFX_API_CONFIGURE_DESC_TYPE_FRAMEGENERATION;
	config.swapChain = pSwap;
	config.frameGenerationCallback = []( ffxDispatchDescFrameGeneration *pParams, void *pUserContext ) -> ffxReturnCode_t
	{
		CFrameGenDX12 *pSelf = static_cast<CFrameGenDX12 *>( pUserContext );
		ffxContext context = pSelf->m_pFfxFgContext;
		const auto result = context ? pSelf->m_pFfx->dispatch( &context, &pParams->header ) : FFX_API_RETURN_ERROR;
		if ( result == FFX_API_RETURN_OK )
			pSelf->m_nFfxGenerated = pParams->numGeneratedFrames;
		return result;
	};
	config.frameGenerationCallbackUserContext = this;
	config.frameGenerationEnabled = active;
	config.allowAsyncWorkloads = false;
	if ( pHudless )
		config.HUDLessColor = ffxApiGetResourceDX12( pHudless, FFX_API_RESOURCE_STATE_COMPUTE_READ );
	const int debug = r_framegen_debug.GetInt();
	if ( debug )
	{
		config.flags = FFX_FRAMEGENERATION_FLAG_DRAW_DEBUG_TEAR_LINES | FFX_FRAMEGENERATION_FLAG_DRAW_DEBUG_RESET_INDICATORS;
		if ( debug == 2 )
			config.flags |= FFX_FRAMEGENERATION_FLAG_DRAW_DEBUG_VIEW;
	}
	config.generationRect = { 0, 0, static_cast<int32_t>( width ), static_cast<int32_t>( height ) };
	config.frameID = serial;
	const ffxReturnCode_t rc = m_pFfx->configure( &m_pFfxFgContext, &config.header );
	if ( rc != FFX_API_RETURN_OK )
	{
		m_nRuntimeError = 1;
		Warning( "ShaderAPIDX12 framegen: ffxConfigure(framegeneration) failed (%u)\n", rc );
		return false;
	}
	m_bFfxEnabled = active;
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Per-present protocol on the recording owner (worker drained, Present op not yet enqueued)
//-----------------------------------------------------------------------------
void CFrameGenDX12::PrepareFrame( bool bActive, uint32_t nFrameId, uint64_t nPresentSerial, uint32_t nWidth, uint32_t nHeight, IDXGISwapChain3 *pSwap )
{
	m_pPresentSwap = pSwap; // the chain the Present op that follows will use (worker drained; released only at idle)
	switch ( m_Kind )
	{
	case FrameGenKindDX12::DLSSG:
	{
		if ( !m_bSlInitialized || !m_pSl->dlssgSetOptions )
			return;
		if ( m_nDlssgMax && m_nGenerated > m_nDlssgMax )
		{
			m_nGenerated = m_nDlssgMax;
			ApplyLatency(); // the displayed-rate limit follows the frames actually shown
		}
		if ( !m_bDlssgOptionsValid || m_bDlssgOn != bActive || m_nDlssgWidth != nWidth || m_nDlssgHeight != nHeight || m_nDlssgGenerated != m_nGenerated )
			DlssgSetOptions( bActive, nWidth, nHeight );
		break;
	}
	case FrameGenKindDX12::FSR:
	{
		// FSR paces DXGI presents asynchronously. Count the interpolation actually dispatched by
		// the proxy during Present instead of assuming every active frame produced an extra frame.
		m_nFfxGenerated = 0;
		if ( !m_pFfx || !pSwap )
			return;
		if ( m_pAntiLag2 )
			SetAntiLag2SwapData( pSwap );
		const bool bInterpolate = bActive && m_pFfxFgContext;
		if ( !bInterpolate && m_pFfxFgContext )
			ConfigureFfxFrame( pSwap, nullptr, nPresentSerial, nWidth, nHeight, false );
		break;
	}
	default:
		break;
	}
}

void CFrameGenDX12::BeforePresent( uint32_t nFrameId, bool bActive )
{
	// The worker drains before provider changes. Present markers must not wait on m_MarkerMutex:
	// the next simulation can already be sleeping under it, waiting for this present to finish.
	const LatencyKindDX12 sleeper = Sleeper();
	if ( sleeper == LatencyKindDX12::Reflex )
		SlMarker( 5, nFrameId );
	else if ( sleeper == LatencyKindDX12::AntiLag2 && m_Kind == FrameGenKindDX12::FSR )
	{
		// Every ExecuteCommandLists of this frame precedes its Present in the submission FIFO; the call belongs
		// right before the FSR Present (Anti-Lag 2 SDK README, "FSR 3 Frame Generation Support").
		AMD::AntiLag2DX12::MarkEndOfFrameRendering( m_pAntiLag2 );
	}
	else if ( sleeper == LatencyKindDX12::XeLL && !m_pXell->presenting )
	{
		// Don't send orphaned present markers for queued frames from before XeLL activation.
		// Interpolation itself follows the resources already tagged for this frame.
		const uint32_t first = m_pXell->firstSimulation;
		m_pXell->presenting = first && ( ( ClampFrameId( nFrameId ) - first ) & kFrameIdMask ) <= kFrameIdMask / 2;
	}
	if ( m_Kind == FrameGenKindDX12::XeFG && m_hXefg )
	{
		xefg_swapchain_handle_t hXefg = static_cast<xefg_swapchain_handle_t>( m_hXefg );
		if ( m_bXefgEnabled != bActive )
		{
			const xefg_swapchain_result_t result = m_pXefg->setEnabled( hXefg, bActive ? 1u : 0u );
			if ( result < XEFG_SWAPCHAIN_RESULT_SUCCESS )
				Warning( "ShaderAPIDX12 framegen: xefgSwapChainSetEnabled(%d) failed (%d)\n", bActive ? 1 : 0, static_cast<int>( result ) );
			m_bXefgEnabled = bActive;
		}
		m_pXefg->setPresentId( hXefg, ClampFrameId( nFrameId ) );
	}
	if ( sleeper == LatencyKindDX12::XeLL && m_pXell->presenting )
	{
		m_pXell->addMarkerData( static_cast<xell_context_handle_t>( m_hXell ), ClampFrameId( nFrameId ),
		    XELL_PRESENT_START );
	}
}

void CFrameGenDX12::AfterPresent( uint32_t nFrameId )
{
	const LatencyKindDX12 sleeper = Sleeper();
	if ( sleeper == LatencyKindDX12::Reflex )
	{
		SlMarker( 6, nFrameId );
		// Unlike tokens and PCL markers, slReflexGetState isn't thread safe. Defer this
		// diagnostic if the simulation is sleeping. Option changes drain this worker.
		if ( !m_pSl->reflexReported && m_pSl->reflexGetState && m_MarkerMutex.TryLock() )
		{
			m_pSl->ReportReflexLatency();
			m_MarkerMutex.Unlock();
		}
	}
	else if ( sleeper == LatencyKindDX12::XeLL && m_pXell->presenting )
	{
		m_pXell->addMarkerData( static_cast<xell_context_handle_t>( m_hXell ), ClampFrameId( nFrameId ),
		    XELL_PRESENT_END );
	}
	uint32_t shown = 1;
	switch ( m_Kind )
	{
	case FrameGenKindDX12::DLSSG:
	{
		// slDLSSGGetState belongs on the presenting thread; the recording owner only touches Streamline with the
		// worker drained, so the two never overlap.
		if ( !m_bSlInitialized || !m_pSl->dlssgGetState )
			break;
		sl::DLSSGState state{};
		if ( m_pSl->dlssgGetState( sl::ViewportHandle( 0u ), state, nullptr ) != sl::Result::eOk )
			break;
		shown = state.numFramesActuallyPresented;
		if ( m_bVerbose && m_pPresentSwap )
		{
			// Cross-check against DXGI's own count on the chain (the proxy forwards it to the native chain).
			UINT nCount = 0;
			if ( SUCCEEDED( m_pPresentSwap->GetLastPresentCount( &nCount ) ) )
			{
				if ( m_bDlssgPresentCountValid && ( ++m_nDlssgLogCounter % 30 ) == 0 )
					Msg( "ShaderAPIDX12 framegen: DLSS-G present %u: numFramesActuallyPresented %u, DXGI presents since last %u\n", nFrameId, state.numFramesActuallyPresented, nCount - m_nDlssgLastPresentCount );
				m_nDlssgLastPresentCount = nCount;
				m_bDlssgPresentCountValid = true;
			}
		}
		if ( state.status != sl::DLSSGStatus::eOk )
		{
			m_nRuntimeError = 1;
			if ( !m_bDlssgStatusLogged )
			{
				m_bDlssgStatusLogged = true;
				const uint32_t s = static_cast<uint32_t>( state.status );
				Warning( "ShaderAPIDX12 framegen: DLSS-G status 0x%x:%s%s%s%s%s\n", s, s & 1 ? " resolution too low" : "", s & 2 ? " Reflex not detected at runtime" : "", s & 4 ? " HDR format not supported" : "",
				    s & 8 ? " common constants invalid" : "", s & 16 ? " GetCurrentBackBufferIndex not called" : "" );
			}
		}
		else if ( m_bDlssgStatusLogged )
		{
			m_bDlssgStatusLogged = false;
			Msg( "ShaderAPIDX12 framegen: DLSS-G status ok again\n" );
		}
		if ( state.minWidthOrHeight && ( m_nDlssgWidth < state.minWidthOrHeight || m_nDlssgHeight < state.minWidthOrHeight ) )
			m_nRuntimeError = 1;
		if ( state.numFramesToGenerateMax )
			m_nDlssgMax = state.numFramesToGenerateMax;
		break;
	}
	case FrameGenKindDX12::FSR:
		shown += m_nFfxGenerated;
		break;
	case FrameGenKindDX12::XeFG:
	{
		if ( !m_hXefg )
			break;
		xefg_swapchain_present_status_t status{};
		if ( m_pXefg->getLastPresentStatus( static_cast<xefg_swapchain_handle_t>( m_hXefg ), &status ) >= XEFG_SWAPCHAIN_RESULT_SUCCESS )
		{
			shown = status.framesPresented;
			if ( status.frameGenResult < XEFG_SWAPCHAIN_RESULT_SUCCESS )
			{
				m_nRuntimeError = 1;
				if ( !m_bXefgWarned )
				{
					m_bXefgWarned = true;
					Warning( "ShaderAPIDX12 framegen: XeSS-FG present reported %d\n", static_cast<int>( status.frameGenResult ) );
				}
			}
			else if ( status.frameGenResult > XEFG_SWAPCHAIN_RESULT_SUCCESS && m_bVerbose )
				Msg( "ShaderAPIDX12 framegen: XeSS-FG present warning %d\n", static_cast<int>( status.frameGenResult ) );
		}
		break;
	}
	default:
		return;
	}
	m_nPresented = MAX( 1u, shown );
}

//-----------------------------------------------------------------------------
// Purpose: Client simulation and render-submit markers. Present markers run independently on the worker.
//-----------------------------------------------------------------------------
void CFrameGenDX12::Marker( uint32_t nMarker, uint32_t nFrameId )
{
	if ( nMarker < 1 || nMarker > 4 )
		return;
	AUTO_LOCK( m_MarkerMutex );
	switch ( Sleeper() )
	{
	case LatencyKindDX12::Reflex:
		SlMarker( nMarker, nFrameId );
		break;
	case LatencyKindDX12::AntiLag2:
		// Anti-Lag 2 has no markers: Update() is its sleep, "just before the input to the game is polled".
		if ( nMarker == SHADERAPIDX12_MARKER_SIMULATION_START )
			AMD::AntiLag2DX12::Update( m_pAntiLag2, true, m_nAntiLag2MaxFps );
		break;
	case LatencyKindDX12::XeLL:
	{
		xell_context_handle_t hXell = static_cast<xell_context_handle_t>( m_hXell );
		const uint32_t nId = ClampFrameId( nFrameId );
		static const xell_latency_marker_type_t s_Markers[] = { XELL_SIMULATION_START, XELL_SIMULATION_END, XELL_RENDERSUBMIT_START, XELL_RENDERSUBMIT_END };
		if ( m_pXell->sleepKey == ~0ull )
			break; // The swap chain is still being initialized.
		if ( nMarker == SHADERAPIDX12_MARKER_SIMULATION_START )
		{
			m_pXell->sleep( hXell, nId );
			m_pXell->addMarkerData( hXell, nId, XELL_SIMULATION_START );
			if ( !m_pXell->firstSimulation )
				m_pXell->firstSimulation = nId;
		}
		else if ( m_pXell->firstSimulation )
			m_pXell->addMarkerData( hXell, nId, s_Markers[nMarker - 1] );
		break;
	}
	default:
		break;
	}
}

void CFrameGenDX12::SetFpsLimit( float flFps )
{
	m_flFpsLimit = flFps > 0.f && flFps < 100000.f ? flFps : 0.f;
	AUTO_LOCK( m_MarkerMutex );
	ApplyLatency();
}

//-----------------------------------------------------------------------------
// Purpose: Releases tagged resources before the shader API destroys its input textures
//-----------------------------------------------------------------------------
void CFrameGenDX12::ReleaseFeatures()
{
	AUTO_LOCK( m_MarkerMutex );
	DestroyFfxContexts();
	if ( m_pFfxSwapChainContext )
	{
		m_pFfx->destroyContext( &m_pFfxSwapChainContext, nullptr );
		m_pFfxSwapChainContext = nullptr;
	}
	DestroyXefgContext();
	if ( m_bSlInitialized )
	{
		if ( m_bDlssgOptionsValid && m_bDlssgOn )
			DlssgSetOptions( false, m_nDlssgWidth, m_nDlssgHeight );
		m_Kind = FrameGenKindDX12::None;
		if ( m_bDlssgLoaded )
		{
			m_pSl->freeResources( sl::kFeatureDLSS_G, sl::ViewportHandle( 0u ) );
			m_pSl->setFeatureLoaded( sl::kFeatureDLSS_G, false );
			m_bDlssgLoaded = false;
		}
	}
	m_Kind = FrameGenKindDX12::None;
	ApplyLatency();
	m_pHudless.Reset();
	m_bDlssgOptionsValid = m_bDlssgOn = false;
}

//-----------------------------------------------------------------------------
// Purpose: Destroys every provider object (adopted chains and owning queue released, GPU idle)
//-----------------------------------------------------------------------------
void CFrameGenDX12::Shutdown()
{
	ReleaseFeatures();
	{
		AUTO_LOCK( m_MarkerMutex );
		if ( m_bSlInitialized )
		{
			m_pSlFactory.Reset();
			m_pSlDevice.Reset();
			m_pSl->shutdown();
			m_bSlInitialized = false;
		}
		DestroyXellContext();
		if ( m_pAntiLag2 )
		{
			AMD::AntiLag2DX12::DeInitialize( m_pAntiLag2 );
			delete m_pAntiLag2;
			m_pAntiLag2 = nullptr;
		}
	}
	m_bQueueIsProxy = false;
	if ( m_pXefg )
	{
		FreeLibrary( m_pXefg->xefg );
		delete m_pXefg;
		m_pXefg = nullptr;
	}
	if ( m_pXell )
	{
		FreeLibrary( m_pXell->module );
		delete m_pXell;
		m_pXell = nullptr;
	}
	if ( m_pFfx )
	{
		FreeLibrary( m_pFfx->loader );
		FreeLibrary( m_pFfx->effect );
		delete m_pFfx;
		m_pFfx = nullptr;
	}
	// sl.interposer.dll stays resident (see SlApi); the table is simply dropped.
	delete m_pSl;
	m_pSl = nullptr;
	m_Dlssg = Provider{};
	m_Fsr = Provider{};
	m_Xefg = Provider{};
	m_pDevice = nullptr;
	m_pFactory = nullptr;
	m_nGenerated = 1;
	m_nPresented = 0;
	m_nRuntimeError = 0;
	m_nLatencyMode = 0;
	m_LatencyVendor = LatencyKindDX12::None;
	m_LatencyReason.Clear();
	m_LastError.Clear();
}

} // namespace shaderapidx12
