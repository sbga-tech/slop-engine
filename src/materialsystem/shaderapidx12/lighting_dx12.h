//========= Copyright Valve Corporation, All rights reserved. ============//
#ifndef LIGHTING_DX12_H
#define LIGHTING_DX12_H
#pragma once

#include "shaderapi/ishaderapidx12lighting.h"
#include "pipeline_dx12.h"
#include "textures_dx12.h"
#include "tier1/utlstring.h"

namespace shaderapidx12
{
class CShaderAPIDX12;
class CShaderDeviceDX12;
struct LightingPacketDX12;
struct LightingViewStateDX12;
struct ShaderRecordDX12;
bool ValidateLightingShaderDX12( const D3D12_SHADER_BYTECODE &bytecode, bool pixelStage, bool *lightingAbi, CUtlString &error, bool *pbrSpots = nullptr, bool *probeAbi = nullptr );
bool ValidateInstancedCasterShaderDX12( const D3D12_SHADER_BYTECODE &bytecode );

// Device-owned control plane; mutable GPU recording state belongs exclusively to the recording owner.
class CLightingDX12 final : public IShaderAPIDX12LightingV2
{
public:
	CLightingDX12();
	~CLightingDX12();
	void Initialize( CShaderDeviceDX12 *device, CShaderAPIDX12 *api );
	void Shutdown();
	bool ValidateMap( const DX12LightingMapDescV2 &map, char *error, int errorBytes ) override;
	bool ValidateEnhancedShaders( char *error, int errorBytes );
	void AdoptHighresMap( uint64 nativeMapGeneration );
	void PrepareMap( const DX12LightingMapDescV2 &map ) override;
	DX12LightingStatus GetStatus( uint32 mapGeneration, uint32 viewGeneration, char *error, int errorBytes ) override;
	void GetSunVisibilityStats( uint32 mapGeneration, DX12LightingSunVisibilityStats &stats ) override;
	void BeginView( const DX12LightingViewPacketV2 &view ) override;
	void EndView() override;
	void UnloadMap( uint32 mapGeneration ) override;
	void SetReceiverFeatureGeneration( uint32 mapGeneration ) override;
	uint32 ReceiverFeatureGeneration() override;
	void RejectUnsupportedLitShader( const char *shaderName ) override;

	// The client's CStaticProp::Init lighting origin, published per prop instance: the mesh-token draws under
	// modelToWorld take their mapped cubemap and ambient cube there instead of at a stale origin. Per-draw render
	// state, independent of the lighting ABI.
	void RegisterStaticPropLightingOrigin( uint64 renderableToken, const float modelToWorld[12],
	    const float lightingOrigin[3], const uint64 *meshTokens, uint32 meshCount );
	bool StaticPropLightingOrigin( uint64 meshToken, const float modelToWorld[12], Vector &origin );

	bool PrepareReceiverDraw( bool lightingAbi, CPipelineCacheDX12::BindingInputDX12 &input, bool cheapAuxiliary = false );
	bool PrepareViewDraw( CPipelineCacheDX12::BindingInputDX12 &input, bool cheapAuxiliary = false );
	bool PresentationBlocked();
	void FailRecording( const char *error );
	void Execute( LightingPacketDX12 *packet );
	void Recycle( LightingPacketDX12 *packet );

private:
	LightingPacketDX12 *Packet( int operation );
	void Enqueue( LightingPacketDX12 *packet );
	bool PrepareViewTables( LightingViewStateDX12 &scope, bool cheapAuxiliary, CPipelineCacheDX12::BindingInputDX12 &input );
	struct Impl;
	Impl *m_Impl;
};
} // namespace shaderapidx12
#endif // LIGHTING_DX12_H
