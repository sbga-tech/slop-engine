//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Runtime reflection checks for the native shader lighting ABI.
//
//=============================================================================//
#include "lighting_dx12.h"
#include "shader_reflect_dx12.h"
#include "native_engine_cbuffers_dx12.h"
#include "shaderapi/scene_constants_dx12.h"
#include "tier1/strtools.h"
#include "tier1/utlstring.h"
#include <wrl/client.h>

namespace shaderapidx12
{

// Element struct of a structured-buffer binding (a single struct, not an array); null when the reflection shape is unexpected.
static ID3D12ShaderReflectionType *StructuredElementType( ID3D12ShaderReflection *reflection, const D3D12_SHADER_INPUT_BIND_DESC &binding, D3D12_SHADER_TYPE_DESC &type )
{
	auto *buffer = reflection->GetConstantBufferByName( binding.Name );
	D3D12_SHADER_BUFFER_DESC bd{};
	if ( !buffer || FAILED( buffer->GetDesc( &bd ) ) || bd.Type != D3D_CT_RESOURCE_BIND_INFO || bd.Variables != 1 )
		return nullptr;
	auto *element = buffer->GetVariableByIndex( 0 );
	auto *elementType = element ? element->GetType() : nullptr;
	return elementType && SUCCEEDED( elementType->GetDesc( &type ) ) && !type.Elements ? elementType : nullptr;
}

// Matches the authored layout, including row-major matrices and arrays.
static bool MatchStructuredMembers( ID3D12ShaderReflectionType *elementType, const D3D12_SHADER_TYPE_DESC &type, const char *typeName,
    const dx12native::LightingStructuredMemberDX12 *members, UINT memberCount )
{
	if ( type.Class != D3D_SVC_STRUCT || !type.Name || V_strcmp( type.Name, typeName ) || type.Members != memberCount )
		return false;
	for ( UINT member = 0; member < memberCount; ++member )
	{
		const auto &expected = members[member];
		const char *name = elementType->GetMemberTypeName( member );
		auto *memberType = elementType->GetMemberTypeByIndex( member );
		D3D12_SHADER_TYPE_DESC memberDesc{};
		if ( !name || V_strcmp( name, expected.name ) || !memberType ||
		    FAILED( memberType->GetDesc( &memberDesc ) ) || memberDesc.Offset != expected.offset ||
		    UINT( memberDesc.Class ) != expected.valueClass || UINT( memberDesc.Type ) != expected.scalarType ||
		    memberDesc.Rows != expected.rows || memberDesc.Columns != expected.columns ||
		    memberDesc.Elements != expected.elements )
			return false;
	}
	return true;
}

// ABI 7 space-2 structured buffers: t4 records, t5 shadow slots, t6 z-bins, t7 tile words.
static bool ValidateLightingStructuredType( ID3D12ShaderReflection *reflection, const D3D12_SHADER_INPUT_BIND_DESC &binding )
{
	D3D12_SHADER_TYPE_DESC type{};
	auto *elementType = StructuredElementType( reflection, binding, type );
	if ( !elementType )
		return false;
	if ( binding.BindPoint == DX12_LIGHTING_V7_T_RECORDS )
		return MatchStructuredMembers( elementType, type, "PBRLightRecord", dx12native::kPBRLightRecordMembers, UINT( ARRAYSIZE( dx12native::kPBRLightRecordMembers ) ) );
	if ( binding.BindPoint == DX12_LIGHTING_V7_T_SHADOW_SLOTS )
		return MatchStructuredMembers( elementType, type, "PBRShadowSlot", dx12native::kPBRShadowSlotMembers, UINT( ARRAYSIZE( dx12native::kPBRShadowSlotMembers ) ) );
	return type.Type == D3D_SVT_UINT && type.Rows == 1 && type.Columns == 1 && type.Class == D3D_SVC_SCALAR;
}

// Space 5 (PBR projected lights): every retained binding must be exactly the declared register, count and
// type; unused resources may be absent, and no cbuffer exists in this space. pbrSeen collects one bit per resource.
static bool ValidatePbrSpotBinding( ID3D12ShaderReflection *reflection, const D3D12_SHADER_INPUT_BIND_DESC &binding, unsigned &pbrSeen )
{
	unsigned bit = 0;
	bool valid = false;
	if ( !V_strcmp( binding.Name, "ProjectedLightTable" ) )
	{
		bit = 1;
		D3D12_SHADER_TYPE_DESC type{};
		auto *elementType = StructuredElementType( reflection, binding, type );
		valid = binding.Type == D3D_SIT_STRUCTURED && binding.Dimension == D3D_SRV_DIMENSION_BUFFER && binding.BindPoint == DX12_PBR_T_LIGHTS &&
		    binding.BindCount == 1 && binding.NumSamples == sizeof( DX12ProjectedLightDesc ) && elementType &&
		    MatchStructuredMembers( elementType, type, "PBRSpotGpu", dx12native::kPBRSpotGpuMembers, UINT( ARRAYSIZE( dx12native::kPBRSpotGpuMembers ) ) );
	}
	else if ( !V_strcmp( binding.Name, "ProjectedLightCookie" ) || !V_strcmp( binding.Name, "ProjectedLightDepth" ) )
	{
		const bool depth = !V_strcmp( binding.Name, "ProjectedLightDepth" );
		bit = depth ? 4 : 2;
		valid = binding.Type == D3D_SIT_TEXTURE && binding.Dimension == D3D_SRV_DIMENSION_TEXTURE2D && binding.ReturnType == D3D_RETURN_TYPE_FLOAT &&
		    binding.BindPoint == UINT( depth ? DX12_PBR_T_DEPTH_FIRST : DX12_PBR_T_COOKIE_FIRST ) && binding.BindCount == DX12_PBR_MAX_PROJECTED_LIGHTS &&
		    ( binding.uFlags & D3D_SIF_TEXTURE_COMPONENTS ) == ( depth ? 0u : UINT( D3D_SIF_TEXTURE_COMPONENTS ) );
	}
	else if ( !V_strcmp( binding.Name, "g_CookieSampler" ) || !V_strcmp( binding.Name, "g_ProjectedCmpSampler" ) )
	{
		const bool comparison = !V_strcmp( binding.Name, "g_ProjectedCmpSampler" );
		bit = comparison ? 16 : 8;
		valid = binding.Type == D3D_SIT_SAMPLER && binding.BindPoint == UINT( comparison ? DX12_PBR_S_COMPARISON : DX12_PBR_S_LINEAR ) &&
		    binding.BindCount == 1 && ( ( binding.uFlags & D3D_SIF_COMPARISON_SAMPLER ) != 0 ) == comparison;
	}
	if ( !valid || ( pbrSeen & bit ) )
		return false;
	pbrSeen |= bit;
	return true;
}

// Space 4 (ambient probes, pixel stage): the DX12ProbeConstantsV1 block at b0, ProbeIndirection t0 (Texture3D<uint>), ProbeDC t1
// (float3), ProbeBands t2..t7 (array of six float4), ProbeValidity t8 (float), ProbeFreeDistance t9 (uint4) and the non-comparison
// sampler ProbeLinear s0. Unused textures may be absent, but every retained binding must match exactly. probeSeen collects one bit per name.
static bool ValidateProbeBinding( ID3D12ShaderReflection *reflection, const D3D12_SHADER_INPUT_BIND_DESC &binding, unsigned &probeSeen )
{
	struct Texture
	{
		const char *name;
		UINT reg, count, components;
		D3D_RESOURCE_RETURN_TYPE returnType;
	};

	static const Texture textures[] = {
	    { "ProbeIndirection", DX12_PROBE_T_INDIRECTION, 1, 1, D3D_RETURN_TYPE_UINT },
	    { "ProbeDC", DX12_PROBE_T_DC, 1, 3, D3D_RETURN_TYPE_FLOAT },
	    { "ProbeBands", DX12_PROBE_T_BANDS_FIRST, DX12_PROBE_T_VALIDITY - DX12_PROBE_T_BANDS_FIRST, 4, D3D_RETURN_TYPE_FLOAT },
	    { "ProbeValidity", DX12_PROBE_T_VALIDITY, 1, 1, D3D_RETURN_TYPE_FLOAT },
	    { "ProbeFreeDistance", DX12_PROBE_T_FREE_DISTANCE, 1, 4, D3D_RETURN_TYPE_UINT },
	};
	unsigned bit = 0;
	bool valid = false;
	if ( !V_strcmp( binding.Name, "DX12ProbeConstantsV1" ) )
	{
		bit = 1;
		const dx12native::EngineCBufferLayoutDX12 &layout = dx12native::kProbeCBufferLayouts[0];
		auto *buffer = reflection->GetConstantBufferByName( binding.Name );
		D3D12_SHADER_BUFFER_DESC bd{};
		valid = binding.Type == D3D_SIT_CBUFFER && binding.BindPoint == layout.shaderRegister && binding.BindCount == 1 &&
		    buffer && SUCCEEDED( buffer->GetDesc( &bd ) ) && bd.Type == D3D_CT_CBUFFER && bd.Size == layout.byteSize && bd.Variables == layout.memberCount;
		for ( UINT member = 0; valid && member < layout.memberCount; ++member )
		{
			// cProbeOrigin and cProbeAtlas are float4, cProbeBricks and cProbeAtlasBricks uint4.
			D3D12_SHADER_VARIABLE_DESC vd{};
			D3D12_SHADER_TYPE_DESC type{};
			auto *variable = buffer->GetVariableByIndex( member );
			valid = variable && SUCCEEDED( variable->GetDesc( &vd ) ) && vd.Name && !V_strcmp( vd.Name, layout.members[member].name ) &&
			    vd.StartOffset == layout.members[member].offset && vd.Size == layout.members[member].size &&
			    variable->GetType() && SUCCEEDED( variable->GetType()->GetDesc( &type ) ) && type.Class == D3D_SVC_VECTOR &&
			    type.Rows == 1 && type.Columns == 4 && !type.Elements && type.Type == ( member & 1 ? D3D_SVT_UINT : D3D_SVT_FLOAT );
		}
	}
	else if ( !V_strcmp( binding.Name, "ProbeLinear" ) )
	{
		bit = 1u << 6;
		valid = binding.Type == D3D_SIT_SAMPLER && binding.BindPoint == DX12_PROBE_S_LINEAR && binding.BindCount == 1 &&
		    !( binding.uFlags & D3D_SIF_COMPARISON_SAMPLER );
	}
	else
	{
		for ( unsigned i = 0; i < ARRAYSIZE( textures ); ++i )
			if ( !V_strcmp( binding.Name, textures[i].name ) )
			{
				bit = 2u << i;
				valid = binding.Type == D3D_SIT_TEXTURE && binding.Dimension == D3D_SRV_DIMENSION_TEXTURE3D &&
				    binding.ReturnType == textures[i].returnType && binding.BindPoint == textures[i].reg &&
				    binding.BindCount == textures[i].count &&
				    ( binding.uFlags & D3D_SIF_TEXTURE_COMPONENTS ) == ( ( textures[i].components - 1 ) << 2 );
			}
	}
	if ( !valid || ( probeSeen & bit ) )
		return false;
	probeSeen |= bit;
	return true;
}

// The pixel-only scene space is filled by reflected names. Validate register ranges and resource shapes.
static bool ValidateScreenSpaceBinding( ID3D12ShaderReflection *reflection, const D3D12_SHADER_INPUT_BIND_DESC &binding, unsigned &screenSeen )
{
	if ( !binding.BindCount )
		return false;
	unsigned mask = 0;
	if ( binding.Type == D3D_SIT_CBUFFER )
	{
		if ( binding.BindPoint >= 4 || binding.BindCount != 1 )
			return false;
		auto *buffer = reflection->GetConstantBufferByName( binding.Name );
		D3D12_SHADER_BUFFER_DESC desc{};
		if ( !buffer || FAILED( buffer->GetDesc( &desc ) ) || desc.Type != D3D_CT_CBUFFER || !desc.Size ||
		    desc.Size > SceneConstantLimitDX12( binding.BindPoint ) )
			return false;
		mask = 1u << binding.BindPoint;
	}
	else
	{
		if ( binding.BindPoint >= DX12_SCREENSPACE_TABLE_COUNT ||
		    binding.BindCount > DX12_SCREENSPACE_TABLE_COUNT - binding.BindPoint )
			return false;
		if ( binding.Type != D3D_SIT_STRUCTURED && binding.Type != D3D_SIT_BYTEADDRESS &&
		    ( binding.Type != D3D_SIT_TEXTURE ||
		        ( binding.Dimension != D3D_SRV_DIMENSION_TEXTURE2D && binding.Dimension != D3D_SRV_DIMENSION_TEXTURE2DMS ) ) )
			return false;
		mask = ( ( 1u << binding.BindCount ) - 1 ) << ( 4 + binding.BindPoint );
	}
	if ( screenSeen & mask )
		return false;
	screenSeen |= mask;
	return true;
}

// Optimized shaders retain only the resources they use. The view block is the ABI marker; every retained
// space-2 binding must match ABI 7, but unused resources may disappear.
bool ValidateLightingShaderDX12( const D3D12_SHADER_BYTECODE &bytecode, bool pixelStage, bool *lightingAbi, CUtlString &error, bool *pbrSpots, bool *probeAbi )
{
	if ( lightingAbi )
		*lightingAbi = false;
	if ( pbrSpots )
		*pbrSpots = false;
	if ( probeAbi )
		*probeAbi = false;
	Microsoft::WRL::ComPtr<ID3D12ShaderReflection> reflection;
	D3D12_SHADER_DESC desc{};
	if ( !bytecode.pShaderBytecode || !bytecode.BytecodeLength ||
	    FAILED( ReflectShaderDX12( bytecode.pShaderBytecode, bytecode.BytecodeLength, &reflection ) ) ||
	    FAILED( reflection->GetDesc( &desc ) ) )
	{
		error = "lighting shader reflection failed";
		return false;
	}
	// A compute shader reads the per-view lighting spaces; ABI 7 has no per-draw resource in them.
	const bool compute = D3D12_SHVER_GET_TYPE( desc.Version ) == D3D12_SHVER_COMPUTE_SHADER;
	if ( !compute && !ValidateHighresShaderResourcesDX12( reflection.Get(), desc, pixelStage, nullptr, error ) )
		return false;
	bool marker = false, space2 = false;
	unsigned seen = 0, pbrSeen = 0, probeSeen = 0, screenSeen = 0;
	const bool pixel = pixelStage && D3D12_SHVER_GET_TYPE( desc.Version ) == D3D12_SHVER_PIXEL_SHADER;
	const bool vertex = !pixelStage && D3D12_SHVER_GET_TYPE( desc.Version ) == D3D12_SHVER_VERTEX_SHADER;
	for ( UINT i = 0; i < desc.BoundResources; ++i )
	{
		D3D12_SHADER_INPUT_BIND_DESC binding{};
		if ( FAILED( reflection->GetResourceBindingDesc( i, &binding ) ) || !binding.Name )
		{
			error = "lighting resource binding reflection failed";
			return false;
		}
		if ( compute && binding.Space == 3 )
		{
			error = CUtlString( "highres lightmap pages (space 3) are bound per draw, not to compute shaders: " ) +
			    binding.Name;
			return false;
		}
		if ( binding.Space == DX12_SCREENSPACE_REGISTER_SPACE )
		{
			// Backend-owned screen-space inputs (pixel stage): exact named camera, volume, sun-mask and scene bindings.
			if ( !pixel || !ValidateScreenSpaceBinding( reflection.Get(), binding, screenSeen ) )
			{
				error = CUtlString( "screen-space (space 6) resource binding/layout mismatch: " ) + binding.Name;
				return false;
			}
			continue;
		}
		if ( binding.Space == DX12_PBR_REGISTER_SPACE || binding.Space == DX12_PROBE_REGISTER_SPACE )
		{
			// Detail vertex lighting reads the projected table and cookies, never projected depth.
			const bool stageOk = pixel || compute || ( vertex && ( binding.Space == DX12_PROBE_REGISTER_SPACE ||
			    ( V_strcmp( binding.Name, "ProjectedLightDepth" ) && V_strcmp( binding.Name, "g_ProjectedCmpSampler" ) ) ) );
			if ( !stageOk || !( binding.Space == DX12_PBR_REGISTER_SPACE ? ValidatePbrSpotBinding( reflection.Get(), binding, pbrSeen ) : ValidateProbeBinding( reflection.Get(), binding, probeSeen ) ) )
			{
				error = CUtlString( "PBR/probe resource binding/layout mismatch: " ) + binding.Name;
				return false;
			}
			continue;
		}
		const dx12native::EngineCBufferLayoutDX12 *layout = nullptr;
		for ( const auto &candidate : dx12native::kLightingCBufferLayouts )
			if ( !V_strcmp( binding.Name, candidate.name ) )
				layout = &candidate;
		if ( binding.Space != DX12_LIGHTING_REGISTER_SPACE && !layout )
			continue;
		space2 = true;
		unsigned slot = 0;
		bool valid = ( pixel || vertex || compute ) && binding.Space == DX12_LIGHTING_REGISTER_SPACE;
		if ( layout )
		{
			slot = 0;
			auto *buffer = reflection->GetConstantBufferByName( binding.Name );
			D3D12_SHADER_BUFFER_DESC bd{};
			valid = valid && binding.Type == D3D_SIT_CBUFFER &&
			    binding.BindPoint == layout->shaderRegister && binding.BindCount == 1 &&
			    buffer && SUCCEEDED( buffer->GetDesc( &bd ) ) && bd.Type == D3D_CT_CBUFFER &&
			    bd.Name && !V_strcmp( bd.Name, layout->name ) &&
			    bd.Size == layout->byteSize && bd.Variables == layout->memberCount;
			if ( valid )
			{
				for ( UINT member = 0; member < layout->memberCount; ++member )
				{
					const auto &expected = layout->members[member];
					D3D12_SHADER_VARIABLE_DESC vd{};
					auto *variable = buffer->GetVariableByIndex( member );
					if ( !variable || FAILED( variable->GetDesc( &vd ) ) || !vd.Name ||
					    V_strcmp( vd.Name, expected.name ) || vd.StartOffset != expected.offset || vd.Size != expected.size )
					{
						valid = false;
						break;
					}
				}
			}
			marker = valid;
		}
		else if ( binding.Type == D3D_SIT_SAMPLER )
		{
			const bool comparison = ( binding.uFlags & D3D_SIF_COMPARISON_SAMPLER ) != 0;
			const bool shadow = comparison && binding.BindPoint == DX12_LIGHTING_S_COMPARISON && !V_strcmp( binding.Name, "g_ShadowCmpSampler" );
			valid = valid && binding.BindCount == 1 && shadow;
			slot = 15;
		}
		else if ( binding.Type == D3D_SIT_TEXTURE )
		{
			// t0 static atlas, t1 work page, t2 cascade atlas, t3 static sun. The deferred/forward writers name
			// them; the table only requires the register and the shape.
			const unsigned channels = binding.uFlags & D3D_SIF_TEXTURE_COMPONENTS;
			const bool history = binding.BindPoint == DX12_LIGHTING_V7_T_STATIC_ATLAS &&
			    channels == D3D_SIF_TEXTURE_COMPONENTS;
			valid = valid && binding.BindPoint <= DX12_LIGHTING_V7_T_STATIC_SUN && binding.BindCount == 1 &&
			    binding.Dimension == D3D_SRV_DIMENSION_TEXTURE2D && binding.ReturnType == D3D_RETURN_TYPE_FLOAT &&
			    ( !channels || history );
			slot = 1 + binding.BindPoint;
		}
		else
		{
			static const char *const names[] = { "g_LightRecords", "g_LightShadowSlots", "g_LightZBins", "g_LightTileWords" };
			int index = -1;
			for ( int n = 0; n < 4; ++n )
				if ( !V_strcmp( binding.Name, names[n] ) )
					index = n;
			const uint32 strides[4] = { sizeof( DX12LightRecordV1 ), sizeof( DX12ShadowSlotV1 ), sizeof( uint32 ), sizeof( uint32 ) };
			valid = valid && index >= 0 && binding.Type == D3D_SIT_STRUCTURED &&
			    binding.BindPoint == DX12_LIGHTING_V7_T_RECORDS + uint32( index ) && binding.BindCount == 1 &&
			    binding.Dimension == D3D_SRV_DIMENSION_BUFFER && binding.NumSamples == strides[index] &&
			    ValidateLightingStructuredType( reflection.Get(), binding );
			slot = 5 + ( index < 0 ? 0 : index );
		}
		if ( !valid || ( seen & ( 1u << slot ) ) )
		{
			error = CUtlString( "lighting ABI 7 binding/layout mismatch: " ) + binding.Name;
			return false;
		}
		seen |= 1u << slot;
	}
	if ( space2 && !marker )
	{
		error = "space-2 resources require DX12LightingViewConstantsV1";
		return false;
	}
	// Probe textures and the sampler read the probe block's enable word; the block alone (a shader that never samples) is
	// legal. Space 4 selects the lighting root signature by itself.
	if ( probeSeen && !( probeSeen & 1 ) )
	{
		error = "space-4 resources require DX12ProbeConstantsV1";
		return false;
	}
	if ( lightingAbi )
		*lightingAbi = marker || probeSeen != 0;
	if ( pbrSpots )
		*pbrSpots = pbrSeen != 0;
	if ( probeAbi )
		*probeAbi = probeSeen != 0;
	return true;
}
} // namespace shaderapidx12
