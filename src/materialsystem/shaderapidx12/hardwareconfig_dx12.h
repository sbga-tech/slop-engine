//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: DX12 implementation of IMaterialSystemHardwareConfig
//
//=============================================================================//

#ifndef HARDWARECONFIG_DX12_H
#define HARDWARECONFIG_DX12_H
#pragma once

#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "materialsystem/imaterialsystem.h"
#include "bitmap/imageformat.h"
#include "dxsupport_dx12.h"

namespace shaderapidx12
{

class IHardwareConfigInternal : public IMaterialSystemHardwareConfig
{
public:
	virtual const char *GetHWSpecificShaderDLLName() const = 0;
};

// Caps of the one device this renderer creates. A value belongs here only when the DX12 renderer really has it;
// 2019 caps that describe DX9-era hardware are resolved the way 2019's own PC implementation resolves them.
class CHardwareConfigDX12 final : public IHardwareConfigInternal
{
public:
	CHardwareConfigDX12();
	void SetAdapter( const MaterialAdapterInfo_t &adapter, uint64_t nDedicatedVideoMemory, bool bAaEnabled );
	void SetSupportCaps( bool bFastClipping, bool bCentroidHack );

	void SetResourceBindingTier( int tier ) { m_nResourceBindingTier = tier; }

	int ResourceBindingTier() const { return m_nResourceBindingTier; }

	const MaterialAdapterInfo_t &Adapter() const { return m_Adapter; }

	uint64_t DedicatedVideoMemory() const { return m_nDedicatedVideoMemory; }

	const char *GetHWSpecificShaderDLLName() const override { return "stdshader_dx12.dll"; }

	int GetFrameBufferColorDepth() const override;

	int GetSamplerCount() const override { return 16; }

	bool HasSetDeviceGammaRamp() const override { return true; }

	bool SupportsStaticControlFlow() const override { return true; }

	VertexCompressionType_t SupportsCompressedVertices() const override { return VERTEX_COMPRESSION_ON; }

	int MaximumAnisotropicLevel() const override { return 16; }

	int MaxTextureWidth() const override { return 16384; }

	int MaxTextureHeight() const override { return 16384; }

	int TextureMemorySize() const override;

	bool SupportsMipmappedCubemaps() const override { return true; }

	bool SupportsNPO2Textures() const override { return true; }

	// The legacy register files shaderapi_dx12.cpp writes dynamic constants into.
	int NumVertexShaderConstants() const override { return 256; }

	int NumPixelShaderConstants() const override { return 224; }

	int MaxNumLights() const override { return 4; }

	int MaxTextureAspectRatio() const override { return 16384; }

	int MaxVertexShaderBlendMatrices() const override { return 53; }

	int MaxUserClipPlanes() const override { return 6; }

	bool UseFastClipping() const override { return m_bFastClipping; }

	int GetDXSupportLevel() const override { return kSourceDXLevel; }

	const char *GetShaderDLLName() const override { return "stdshader_dx12"; }

	bool ReadPixelsFromFrontBuffer() const override { return false; }

	bool PreferDynamicTextures() const override { return false; }

	// Deprecated in 2019: its PC body returns false and GetHDRType() carries the answer.
	bool SupportsHDR() const override { return false; }

	bool NeedsAAClamp() const override { return false; }

	bool NeedsATICentroidHack() const override { return m_bCentroidHack; }

	int GetMaxDXSupportLevel() const override { return kSourceDXLevel; }

	bool SpecifiesFogColorInLinearSpace() const override { return true; }

	bool SupportsSRGB() const override { return true; }

	bool FakeSRGBWrite() const override { return false; }

	bool CanDoSRGBReadFromRTs() const override { return true; }

	bool SupportsGLMixedSizeTargets() const override { return false; }

	bool IsAAEnabled() const override { return m_bAaEnabled; }

	int GetVertexSamplerCount() const override { return 4; }

	int GetMaxVertexTextureDimension() const override { return 16384; }

	// Vertex textures are bound by their own 0..3 vertex sampler enum, as 2019's DX10 caps leave this at 0.
	int GetFirstVertexSampler() const override { return 0; }

	bool HasSharedVertexSamplers() const override { return false; }

	int MaxTextureDepth() const override { return 2048; }

	// Integer HDR only: shaderdevice_dx12.cpp pins mat_hdr_level to 2, so Source's float HDR mode is never selected.
	HDRType_t GetHDRType() const override { return m_bHdrEnabled && GetDXSupportLevel() >= 90 ? HDR_TYPE_INTEGER : HDR_TYPE_NONE; }

	HDRType_t GetHardwareHDRType() const override { return HDR_TYPE_INTEGER; }

	bool SupportsStreamOffset() const override { return !m_bStreamOffsetOverride || m_bStreamOffsetSupport; }

	int StencilBufferBits() const override { return 8; }

	int MaxViewports() const override { return 16; }

	void OverrideStreamOffsetSupport( bool bOverrideEnabled, bool bEnableSupport ) override
	{
		m_bStreamOffsetOverride = bOverrideEnabled;
		m_bStreamOffsetSupport = bEnableSupport;
	}

	// 2019's PC body answers SHADOWFILTERMODE_DEFAULT without shadow depth textures.
	ShadowFilterMode_t GetShadowFilterMode( bool /*bForceLowQualityShadows*/, bool /*bPS30*/ ) const override { return SHADOWFILTERMODE_DEFAULT; }

	// 2019's r_shader_srgb default (0) means the hardware does sRGB: no shader-side conversion.
	int NeedsShaderSRGBConversion() const override { return 0; }

	bool UsesSRGBCorrectBlending() const override { return true; }

	bool HasFastVertexTextures() const override { return true; }

	int MaxHWMorphBatchCount() const override { return 60; }

	bool SupportsHDRMode( HDRType_t nHDRMode ) const override
	{
		switch ( nHDRMode )
		{
		case HDR_TYPE_NONE:
			return true;
		case HDR_TYPE_INTEGER:
			return true;
		default:
			return false;
		}
	}

	bool GetHDREnabled() const override { return m_bHdrEnabled; }

	void SetHDREnabled( bool bEnable ) override { m_bHdrEnabled = bEnable; }

	bool SupportsBorderColor() const override { return true; }

	bool SupportsFetch4() const override { return false; }

	float GetShadowDepthBias() const override;

	float GetShadowSlopeScaleDepthBias() const override;

	bool PreferZPrepass() const override { return false; }

	bool SuppressPixelShaderCentroidHackFixup() const override { return false; }

	bool PreferTexturesInHWMemory() const override { return true; }

	bool PreferHardwareSync() const override { return true; }

	bool ActualHasFastVertexTextures() const override { return true; }

	// Mirrors CShaderAPIDX12::SupportsShadowDepthTextures and its depth format.
	bool SupportsShadowDepthTextures() const override { return true; }

	ImageFormat GetShadowDepthTextureFormat() const override { return IMAGE_FORMAT_NV_INTZ; }

	ImageFormat GetHighPrecisionShadowDepthTextureFormat() const override { return IMAGE_FORMAT_NV_INTZ; }

	ImageFormat GetNullTextureFormat() const override { return IMAGE_FORMAT_RGBA8888; }

	int GetMinDXSupportLevel() const override { return kSourceDXLevel; }

	bool IsUnsupported() const override { return false; }

	float GetLightMapScaleFactor() const override;

	bool SupportsCascadedShadowMapping() const override { return false; }

	CSMQualityMode_t GetCSMQuality() const override { return CSMQUALITY_VERY_LOW; }

	bool SupportsBilinearPCFSampling() const override { return true; }

	CSMShaderMode_t GetCSMShaderMode( CSMQualityMode_t nQualityLevel ) const override;

	bool GetCSMAccurateBlending() const override { return m_bCSMAccurateBlending; }

	void SetCSMAccurateBlending( bool bEnable ) override { m_bCSMAccurateBlending = bEnable; }

	// The DX12 renderer has no depth resolve path; mat_resolveFullFrameDepth=2 keeps its depth-only pass.
	bool SupportsResolveDepth() const override { return false; }

	bool HasFullResolutionDepthTexture() const override;

private:
	MaterialAdapterInfo_t m_Adapter{};
	uint64_t m_nDedicatedVideoMemory = 0;
	bool m_bAaEnabled = false;
	bool m_bHdrEnabled = false;
	bool m_bStreamOffsetOverride = false;
	bool m_bStreamOffsetSupport = true;
	bool m_bFastClipping = false;
	bool m_bCentroidHack = false;
	bool m_bCSMAccurateBlending = false;
	int m_nResourceBindingTier = 0;
};

extern CHardwareConfigDX12 *g_pHardwareConfigDX12;

} // namespace shaderapidx12

#endif // HARDWARECONFIG_DX12_H
