//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: DX12 implementation of IMaterialSystemHardwareConfig
//
//=============================================================================//

#include "hardwareconfig_dx12.h"
#include "tier1/strtools.h"
#include "tier1/convar.h"
#include "mathlib/mathlib.h"
#include <climits>

namespace shaderapidx12
{

CHardwareConfigDX12 *g_pHardwareConfigDX12 = nullptr;

// 2019 dropped the shadow-map bias from MaterialSystem_Config_t: its getters read these two convars, whose PC
// defaults are shaderdevicedx8.cpp's. The DX12 depth bias conversion in shaderapi_dx12.cpp takes the slope
// directly and the depth bias in depth units, which is the form they are authored in.
ConVar mat_slopescaledepthbias_shadowmap( "mat_slopescaledepthbias_shadowmap", "3", FCVAR_CHEAT );
ConVar mat_depthbias_shadowmap( "mat_depthbias_shadowmap", ".000025", FCVAR_CHEAT );

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CHardwareConfigDX12::CHardwareConfigDX12()
{
	memset( &m_Adapter, 0, sizeof( m_Adapter ) );
	V_strncpy( m_Adapter.m_pDriverName, "Native DirectX 12", sizeof( m_Adapter.m_pDriverName ) );
	m_Adapter.m_nDXSupportLevel = kSourceDXLevel;
	m_Adapter.m_nMaxDXSupportLevel = kSourceDXLevel;
}

//-----------------------------------------------------------------------------
// Purpose: Stores the adapter description chosen by the device manager
//-----------------------------------------------------------------------------
void CHardwareConfigDX12::SetAdapter( const MaterialAdapterInfo_t &adapter, uint64_t nDedicatedVideoMemory, bool bAaEnabled )
{
	m_Adapter = adapter;
	m_nDedicatedVideoMemory = nDedicatedVideoMemory;
	m_bAaEnabled = bAaEnabled;
	m_Adapter.m_nDXSupportLevel = kSourceDXLevel;
	m_Adapter.m_nMaxDXSupportLevel = kSourceDXLevel;
}

//-----------------------------------------------------------------------------
// Purpose: Stores the dxsupport.cfg capability overrides
//-----------------------------------------------------------------------------
void CHardwareConfigDX12::SetSupportCaps( bool bFastClipping, bool bCentroidHack )
{
	m_bFastClipping = bFastClipping;
	m_bCentroidHack = bCentroidHack;
}

//-----------------------------------------------------------------------------
// Purpose: Dedicated video memory in bytes, saturated to INT_MAX
//-----------------------------------------------------------------------------
int CHardwareConfigDX12::TextureMemorySize() const
{
	return m_nDedicatedVideoMemory > static_cast<uint64_t>( INT_MAX ) ? INT_MAX : static_cast<int>( m_nDedicatedVideoMemory );
}

//-----------------------------------------------------------------------------
// Purpose: 2019's PC body reports the back buffer format's byte size; the back buffer the DX12 material system
//          reports is the FP16 scene colour (CShaderDeviceDX12::kSceneImageFormat), four half floats
//-----------------------------------------------------------------------------
int CHardwareConfigDX12::GetFrameBufferColorDepth() const
{
	return 8;
}

//-----------------------------------------------------------------------------
// Purpose: 2019's getters read the convars directly
//-----------------------------------------------------------------------------
float CHardwareConfigDX12::GetShadowDepthBias() const
{
	return mat_depthbias_shadowmap.GetFloat();
}

float CHardwareConfigDX12::GetShadowSlopeScaleDepthBias() const
{
	return mat_slopescaledepthbias_shadowmap.GetFloat();
}

//-----------------------------------------------------------------------------
// Purpose: Integer HDR light maps are scaled by MAX_HDR_OVERBRIGHT, float HDR is unscaled, gamma light maps are
//          scaled into linear space; the same values CShaderAPIDX12::GetLightMapScaleFactor reports
//-----------------------------------------------------------------------------
float CHardwareConfigDX12::GetLightMapScaleFactor() const
{
	switch ( GetHDRType() )
	{
	case HDR_TYPE_FLOAT:
		return 1.0f;

	case HDR_TYPE_INTEGER:
		return 16.0f;

	case HDR_TYPE_NONE:
	default:
		return GammaToLinearFullRange( 2.0f );
	}
}

//-----------------------------------------------------------------------------
// Purpose: The CSM static combo for a configured quality level; unused while CSM is off, kept at 2019's values
//-----------------------------------------------------------------------------
CSMShaderMode_t CHardwareConfigDX12::GetCSMShaderMode( CSMQualityMode_t nQualityLevel ) const
{
	if ( !SupportsBilinearPCFSampling() )
		return CSMSHADERMODE_ATIFETCH4;

	int nMode = static_cast<int>( nQualityLevel ) - 1;
	if ( nMode < CSMSHADERMODE_LOW_OR_VERY_LOW )
		nMode = CSMSHADERMODE_LOW_OR_VERY_LOW;
	else if ( nMode > CSMSHADERMODE_HIGH )
		nMode = CSMSHADERMODE_HIGH;

	return static_cast<CSMShaderMode_t>( nMode );
}

//-----------------------------------------------------------------------------
// Purpose: 2019's body: a resolve trick or the forced extra depth-only pass yields a full resolution depth texture
//-----------------------------------------------------------------------------
bool CHardwareConfigDX12::HasFullResolutionDepthTexture() const
{
	static ConVarRef mat_resolveFullFrameDepth( "mat_resolveFullFrameDepth" );
	return SupportsResolveDepth() || mat_resolveFullFrameDepth.GetInt() == 2;
}

} // namespace shaderapidx12
