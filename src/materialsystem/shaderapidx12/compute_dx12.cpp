//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Record ordered compute dispatches with explicit texture and buffer views.
//
//=============================================================================//
#include "shaderapi_dx12.h"
#include "shader_reflect_dx12.h"
#include "shaderdevice_dx12.h"
#include "command_recorder_dx12.h"
#include "render_alloc_stats_dx12.h"
#include "../mod_impl/mod_dx12_host.h"
#include "tier0/dbg.h"
#include <cstring>

namespace shaderapidx12
{
namespace
{
constexpr UINT kComputeDescriptorCount = ResolvedComputeBindingsDX12::kMaxSRVs + ResolvedComputeBindingsDX12::kMaxUAVs;
constexpr UINT kNativeBarrierBatch = 32;
constexpr UINT kComputeRetainCount = kComputeDescriptorCount + 2; // bound resources, indirect arguments and the PSO
constexpr UINT kComputeAlignment = D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;
constexpr UINT kComputeLightingParameter = 3; // follows b0, the SRV table and the UAV table

// Root parameter types of the lighting slots: written with the compute roots, before the first dispatch is
// recorded, and read by the submission thread afterwards.
D3D12_ROOT_PARAMETER_TYPE s_ComputeLightingTypes[LightingRootLayoutDX12::kSlotCount];

struct NativeComputePayloadDX12
{
	ID3D12RootSignature *root;
	ID3D12PipelineState *pso;
	ID3D12DescriptorHeap *heap;
	D3D12_GPU_DESCRIPTOR_HANDLE srvTable, uavTable;
	D3D12_GPU_VIRTUAL_ADDRESS constants;
	uint64 lighting[LightingRootLayoutDX12::kSlotCount]; // zero: not referenced by the shader, left unset
	ID3D12CommandSignature *signature;                   // null: a direct dispatch of groups
	ID3D12Resource *arguments;
	uint64 argumentOffset;
	GroupCount groups;
};

void NativeComputeReplay( ID3D12GraphicsCommandList *list, ID3D12Device *, const void *bytes ) noexcept
{
	NativeComputePayloadDX12 pass;
	memcpy( &pass, bytes, sizeof( pass ) );
	list->SetDescriptorHeaps( 1, &pass.heap );
	list->SetComputeRootSignature( pass.root );
	list->SetPipelineState( pass.pso );
	if ( pass.constants )
		list->SetComputeRootConstantBufferView( 0, pass.constants );
	list->SetComputeRootDescriptorTable( 1, pass.srvTable );
	list->SetComputeRootDescriptorTable( 2, pass.uavTable );
	for ( UINT slot = 0; slot < ARRAYSIZE( pass.lighting ); ++slot )
	{
		if ( !pass.lighting[slot] )
			continue;
		const UINT parameter = kComputeLightingParameter + slot;
		switch ( s_ComputeLightingTypes[slot] )
		{
		case D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE:
			list->SetComputeRootDescriptorTable( parameter, { pass.lighting[slot] } );
			break;
		case D3D12_ROOT_PARAMETER_TYPE_CBV:
			list->SetComputeRootConstantBufferView( parameter, pass.lighting[slot] );
			break;
		case D3D12_ROOT_PARAMETER_TYPE_SRV:
			list->SetComputeRootShaderResourceView( parameter, pass.lighting[slot] );
			break;
		default:
			list->SetComputeRootUnorderedAccessView( parameter, pass.lighting[slot] );
			break;
		}
	}
	if ( pass.signature )
		list->ExecuteIndirect( pass.signature, 1, pass.arguments, pass.argumentOffset, nullptr, 0 );
	else
		list->Dispatch( pass.groups.x, pass.groups.y, pass.groups.z );
}

size_t NativeComputePacketBytes( uint32 barriers )
{
	return CCommandRecorderDX12::ExternalPacketBytes( sizeof( NativeComputePayloadDX12 ) ) +
	    ( barriers / kNativeBarrierBatch ) * CCommandRecorderDX12::BarrierPacketBytes( kNativeBarrierBatch ) +
	    CCommandRecorderDX12::BarrierPacketBytes( barriers % kNativeBarrierBatch );
}

void WarnComputeOnce( const char *pszName, const char *pszReason )
{
	static CUtlVector<CUtlString> warned;
	for ( int i = 0; i < warned.Count(); ++i )
	{
		if ( !V_stricmp( warned[i].Get(), pszName ? pszName : "" ) )
			return;
	}
	warned.AddToTail( pszName ? pszName : "" );
	Warning( "ShaderAPIDX12 compute %s: %s\n", pszName ? pszName : "<null>", pszReason ? pszReason : "invalid dispatch" );
}

D3D12_CPU_DESCRIPTOR_HANDLE Offset( D3D12_CPU_DESCRIPTOR_HANDLE handle, UINT index, UINT stride )
{
	handle.ptr += static_cast<SIZE_T>( index ) * stride;
	return handle;
}

D3D12_GPU_DESCRIPTOR_HANDLE Offset( D3D12_GPU_DESCRIPTOR_HANDLE handle, UINT index, UINT stride )
{
	handle.ptr += static_cast<UINT64>( index ) * stride;
	return handle;
}

DXGI_FORMAT NullComputeFormat( D3D_RESOURCE_RETURN_TYPE type )
{
	switch ( type )
	{
	case D3D_RETURN_TYPE_UINT:
		return DXGI_FORMAT_R32_UINT;
	case D3D_RETURN_TYPE_SINT:
		return DXGI_FORMAT_R32_SINT;
	case D3D_RETURN_TYPE_UNORM:
		return DXGI_FORMAT_R8G8B8A8_UNORM;
	case D3D_RETURN_TYPE_SNORM:
		return DXGI_FORMAT_R8G8B8A8_SNORM;
	default:
		return DXGI_FORMAT_R32_FLOAT;
	}
}

D3D12_SHADER_RESOURCE_VIEW_DESC NullComputeSRV( const D3D12_SHADER_INPUT_BIND_DESC &slot )
{
	D3D12_SHADER_RESOURCE_VIEW_DESC view{};
	view.Format = NullComputeFormat( slot.ReturnType );
	view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	switch ( slot.Dimension )
	{
	case D3D_SRV_DIMENSION_BUFFER:
		view.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
		view.Buffer.NumElements = 1;
		if ( slot.Type == D3D_SIT_BYTEADDRESS )
		{
			view.Format = DXGI_FORMAT_R32_TYPELESS;
			view.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_RAW;
		}
		else
		{
			view.Format = DXGI_FORMAT_UNKNOWN;
			view.Buffer.StructureByteStride = 4;
		}
		break;
	case D3D_SRV_DIMENSION_TEXTURECUBE:
		view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
		view.TextureCube.MipLevels = 1;
		break;
	case D3D_SRV_DIMENSION_TEXTURE3D:
		view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
		view.Texture3D.MipLevels = 1;
		break;
	case D3D_SRV_DIMENSION_TEXTURE2DMS:
		view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DMS;
		break;
	default:
		view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		view.Texture2D.MipLevels = 1;
		break;
	}
	return view;
}

D3D12_UNORDERED_ACCESS_VIEW_DESC NullComputeUAV( const D3D12_SHADER_INPUT_BIND_DESC &slot )
{
	D3D12_UNORDERED_ACCESS_VIEW_DESC view{};
	if ( slot.Dimension == D3D_SRV_DIMENSION_BUFFER )
	{
		view.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
		view.Buffer.NumElements = 1;
		if ( slot.Type == D3D_SIT_UAV_RWBYTEADDRESS )
		{
			view.Format = DXGI_FORMAT_R32_TYPELESS;
			view.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
		}
		else
			view.Buffer.StructureByteStride = 4;
	}
	else
	{
		view.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
		view.Format = NullComputeFormat( slot.ReturnType );
	}
	return view;
}

// The dispatch's own bindings: b0 space1, t0-t15, u0-u7 and s0-s1 in space 0. The lighting spaces were validated by
// ValidateLightingShaderDX12; of those only the space-5 SRVs are collected, by their published scene names.
bool ReflectNativeCompute( D3D12_SHADER_BYTECODE bytecode, uint32 &constantBytes,
    D3D12_SHADER_INPUT_BIND_DESC *srvs, D3D12_SHADER_INPUT_BIND_DESC *uavs,
    CUtlVector<ShaderRecordDX12::SceneResourceBinding> &projected )
{
	Microsoft::WRL::ComPtr<ID3D12ShaderReflection> reflection;
	D3D12_SHADER_DESC shader{};
	if ( FAILED( ReflectShaderDX12( bytecode.pShaderBytecode, bytecode.BytecodeLength, &reflection ) ) ||
	    FAILED( reflection->GetDesc( &shader ) ) )
		return false;
	for ( UINT i = 0; i < shader.BoundResources; ++i )
	{
		D3D12_SHADER_INPUT_BIND_DESC binding{};
		if ( FAILED( reflection->GetResourceBindingDesc( i, &binding ) ) )
			return false;
		if ( binding.Space == DX12_LIGHTING_REGISTER_SPACE || binding.Space == DX12_PROBE_REGISTER_SPACE ||
		    binding.Space == DX12_PBR_REGISTER_SPACE )
		{
			uint32 unusedMask = 0;
			if ( binding.Space == DX12_PBR_REGISTER_SPACE && binding.Type != D3D_SIT_SAMPLER )
				AppendProjectedSceneBindingsDX12( binding, projected, unusedMask );
			continue;
		}
		if ( binding.Type == D3D_SIT_CBUFFER )
		{
			if ( binding.BindPoint || binding.Space != 1 || binding.BindCount != 1 || constantBytes )
				return false;
			auto *buffer = reflection->GetConstantBufferByName( binding.Name );
			D3D12_SHADER_BUFFER_DESC desc{};
			if ( !buffer || FAILED( buffer->GetDesc( &desc ) ) || desc.Size > ConstantBytes::kMaxBytes )
				return false;
			constantBytes = desc.Size;
			continue;
		}
		if ( binding.Space )
			return false;
		if ( binding.Type == D3D_SIT_SAMPLER )
		{
			if ( binding.BindPoint >= 2 || binding.BindCount > 2 - binding.BindPoint )
				return false;
			continue;
		}
		const bool readBuffer = binding.Type == D3D_SIT_STRUCTURED || binding.Type == D3D_SIT_BYTEADDRESS;
		const bool readTexture = binding.Type == D3D_SIT_TEXTURE &&
		    ( binding.Dimension == D3D_SRV_DIMENSION_TEXTURE2D || binding.Dimension == D3D_SRV_DIMENSION_TEXTURE2DMS ||
		        binding.Dimension == D3D_SRV_DIMENSION_TEXTURE3D || binding.Dimension == D3D_SRV_DIMENSION_TEXTURECUBE );
		const bool writeBuffer = binding.Type == D3D_SIT_UAV_RWSTRUCTURED || binding.Type == D3D_SIT_UAV_RWBYTEADDRESS;
		const bool writeTexture = binding.Type == D3D_SIT_UAV_RWTYPED && binding.Dimension == D3D_SRV_DIMENSION_TEXTURE2D;
		if ( !( readBuffer || readTexture || writeBuffer || writeTexture ) )
			return false;
		const bool writable = writeBuffer || writeTexture;
		const uint32 count = writable ? ResolvedComputeBindingsDX12::kMaxUAVs : ResolvedComputeBindingsDX12::kMaxSRVs;
		if ( binding.BindPoint >= count || binding.BindCount > count - binding.BindPoint )
			return false;
		auto *slots = writable ? uavs : srvs;
		binding.Name = nullptr;
		if ( readBuffer || writeBuffer )
			binding.Dimension = D3D_SRV_DIMENSION_BUFFER;
		for ( UINT slot = binding.BindPoint; slot < binding.BindPoint + binding.BindCount; ++slot )
			slots[slot] = binding;
	}
	return true;
}

bool ContainsSubresource( const ResolvedComputeViewDX12 &view, UINT subresource )
{
	if ( view.wholeResource || subresource == D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES )
		return true;
	if ( subresource < view.firstSubresource )
		return false;
	const UINT offset = subresource - view.firstSubresource;
	return offset / view.arrayStride < view.arrayCount && offset % view.arrayStride < view.mipCount;
}

template <typename Fn>
void ForComputeSubresources( const ResolvedComputeViewDX12 &view, Fn fn )
{
	if ( view.wholeResource )
		fn( D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, 0 );
	else
		for ( UINT slice = 0; slice < view.arrayCount; ++slice )
			for ( UINT mip = 0; mip < view.mipCount; ++mip )
			{
				const UINT subresource = view.firstSubresource + slice * view.arrayStride + mip;
				fn( subresource, subresource );
			}
}
} // namespace

//-----------------------------------------------------------------------------
// Purpose: Borrows one VCS combo while creating its native pipeline.
//-----------------------------------------------------------------------------
D3D12_SHADER_BYTECODE CShaderAPIDX12::ResolveComputeShader( const char *pszName, int nStaticIndex, int nDynamicIndex )
{
	if ( !g_pShaderDeviceMgrDX12 || !g_pShaderDeviceMgrDX12->HostFileSystem() || !pszName || !*pszName || nStaticIndex < 0 || nDynamicIndex < 0 )
		return {};
	CUtlString fileKey( "c:" );
	fileKey.Append( pszName );
	UtlHashHandle_t fileHandle = m_NamedShaderFiles.Find( fileKey.String() );
	if ( fileHandle == m_NamedShaderFiles.InvalidHandle() )
	{
		ShaderVcsFile *file = new ShaderVcsFile;
		CUtlString error;
		if ( !file->Open( *g_pShaderDeviceMgrDX12->HostFileSystem(), pszName, VcsStage::Compute, error ) )
		{
			delete file;
			m_NamedShaderFiles.Insert( fileKey.String(), nullptr );
			WarnComputeOnce( pszName, error.Get() );
			return {};
		}
		fileHandle = m_NamedShaderFiles.Insert( fileKey.String(), file );
	}
	ShaderVcsFile *file = m_NamedShaderFiles[fileHandle];
	if ( !file )
		return {};
	if ( static_cast<uint32_t>( nDynamicIndex ) >= file->DynamicComboCount() )
		return {};
	CUtlString error;
	if ( !file->LoadStaticCombo( static_cast<uint32_t>( nStaticIndex ), error ) )
		return {};
	const VcsPayload *payload = file->DynamicPayload( static_cast<uint32_t>( nStaticIndex ), static_cast<uint32_t>( nDynamicIndex ) );
	if ( !payload || payload->tokens.Count() < 4 || memcmp( payload->tokens.Base(), "DXBC", 4 ) != 0 )
		return {};
	return { payload->tokens.Base(), static_cast<size_t>( payload->tokens.Count() ) };
}

//-----------------------------------------------------------------------------
// Purpose: The compute roots: CBV b0 space1, SRV t0..t15, UAV u0..u7, s0 point and s1 linear clamp, and for the
//          lighting root the shared layout of the lighting spaces 2-5 after them. Also the one command signature
//          of an indirect dispatch.
//-----------------------------------------------------------------------------
bool CShaderAPIDX12::EnsureComputeRootSignature()
{
	if ( m_pComputeRoot )
		return true;
	if ( !m_pDevice || !m_pDevice->NativeDevice() )
		return false;
	auto *device = m_pDevice->NativeDevice();
	using Lighting = LightingRootLayoutDX12;
	const Lighting lighting( true );
	D3D12_DESCRIPTOR_RANGE ranges[2]{};
	ranges[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	ranges[0].NumDescriptors = ResolvedComputeBindingsDX12::kMaxSRVs;
	ranges[0].RegisterSpace = 0;
	ranges[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
	ranges[1].NumDescriptors = ResolvedComputeBindingsDX12::kMaxUAVs;
	ranges[1].RegisterSpace = 0;
	D3D12_ROOT_PARAMETER parameters[kComputeLightingParameter + Lighting::kSlotCount]{};
	parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	parameters[0].Descriptor.ShaderRegister = 0;
	parameters[0].Descriptor.RegisterSpace = 1;
	parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	parameters[1].DescriptorTable.NumDescriptorRanges = 1;
	parameters[1].DescriptorTable.pDescriptorRanges = &ranges[0];
	parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	parameters[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	parameters[2].DescriptorTable.NumDescriptorRanges = 1;
	parameters[2].DescriptorTable.pDescriptorRanges = &ranges[1];
	parameters[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	for ( UINT slot = 0; slot < Lighting::kSlotCount; ++slot )
	{
		parameters[kComputeLightingParameter + slot] = lighting.params[slot];
		s_ComputeLightingTypes[slot] = lighting.params[slot].ParameterType;
	}
	D3D12_STATIC_SAMPLER_DESC samplers[2 + Lighting::kSamplerCount]{};
	for ( int i = 0; i < 2; ++i )
	{
		samplers[i].ShaderRegister = static_cast<UINT>( i );
		samplers[i].Filter = i == 0 ? D3D12_FILTER_MIN_MAG_MIP_POINT : D3D12_FILTER_MIN_MAG_MIP_LINEAR;
		samplers[i].AddressU = samplers[i].AddressV = samplers[i].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
		samplers[i].MaxLOD = D3D12_FLOAT32_MAX;
		samplers[i].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	}
	memcpy( samplers + 2, lighting.samplers, sizeof( lighting.samplers ) );
	D3D12_ROOT_SIGNATURE_DESC desc{};
	desc.NumParameters = kComputeLightingParameter;
	desc.pParameters = parameters;
	desc.NumStaticSamplers = 2;
	desc.pStaticSamplers = samplers;
	D3D12_INDIRECT_ARGUMENT_DESC argument{};
	argument.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH;
	D3D12_COMMAND_SIGNATURE_DESC signature{};
	signature.ByteStride = sizeof( D3D12_DISPATCH_ARGUMENTS );
	signature.NumArgumentDescs = 1;
	signature.pArgumentDescs = &argument;
	Microsoft::WRL::ComPtr<ID3DBlob> serialized, errors;
	Microsoft::WRL::ComPtr<ID3D12RootSignature> root;
	if ( FAILED( D3D12SerializeRootSignature( &desc, D3D_ROOT_SIGNATURE_VERSION_1, &serialized, &errors ) ) ||
	    FAILED( device->CreateRootSignature( 0, serialized->GetBufferPointer(), serialized->GetBufferSize(),
	        IID_PPV_ARGS( &root ) ) ) ||
	    FAILED( device->CreateCommandSignature( &signature, nullptr, IID_PPV_ARGS( &m_pDispatchSignature ) ) ) )
		return false;
	argument.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED;
	signature.ByteStride = sizeof( D3D12_DRAW_INDEXED_ARGUMENTS );
	if ( FAILED( device->CreateCommandSignature( &signature, nullptr, IID_PPV_ARGS( &m_pDrawIndexedSignature ) ) ) )
		return false;
	// The 1024-descriptor atlas range needs the binding tier the graphics lighting root is gated on.
	if ( m_Pipeline.LightingRootAvailable() )
	{
		desc.NumParameters = ARRAYSIZE( parameters );
		desc.NumStaticSamplers = ARRAYSIZE( samplers );
		serialized.Reset();
		errors.Reset();
		const HRESULT hr = D3D12SerializeRootSignature( &desc, D3D_ROOT_SIGNATURE_VERSION_1, &serialized, &errors );
		if ( FAILED( hr ) || FAILED( device->CreateRootSignature( 0, serialized->GetBufferPointer(),
		                         serialized->GetBufferSize(), IID_PPV_ARGS( &m_pComputeLightingRoot ) ) ) )
			Warning( "ShaderAPIDX12: compute lighting root signature creation failed: %s\n",
			    errors ? static_cast<const char *>( errors->GetBufferPointer() ) : "device error" );
	}
	m_pComputeRoot = root;
	return true;
}

CShaderAPIDX12::NativeComputeShaderDX12 *CShaderAPIDX12::FindOrCreateComputePipeline( InternedNameDX12 name,
    int staticIndex, int dynamicIndex )
{
	if ( name.empty() )
		return nullptr;
	for ( auto *shader : m_NativeComputeShaders )
		if ( shader->staticIndex == staticIndex && shader->dynamicIndex == dynamicIndex && shader->name == name )
			return shader;
	if ( !EnsureComputeRootSignature() )
		return nullptr;
	const auto bytecode = ResolveComputeShader( name.c_str(), staticIndex, dynamicIndex );
	if ( !bytecode.pShaderBytecode )
	{
		WarnComputeOnce( name.c_str(), "shader combo unavailable" );
		return nullptr;
	}
	// Load-time validation: every reflected binding has to fit the root the dispatch will bind.
	CUtlString error;
	bool lightingView = false, probes = false;
	auto *shader = new NativeComputeShaderDX12;
	if ( ValidateLightingShaderDX12( bytecode, false, &lightingView, error, nullptr, &probes ) )
	{
		if ( !ReflectNativeCompute( bytecode, shader->constantBytes, shader->srv, shader->uav, shader->projected ) )
			error = "bindings outside the compute root: b0 space1, t0-t15, u0-u7 and s0-s1 of space 0, "
			        "lighting spaces 2, 4 and 5";
		else if ( ( lightingView || shader->projected.Count() ) && !m_pComputeLightingRoot )
			error = "reads the lighting spaces, which need resource binding tier 2";
	}
	if ( !error.IsEmpty() )
	{
		delete shader;
		WarnComputeOnce( name.c_str(), error.Get() );
		return nullptr;
	}
	shader->lightingView = lightingView;
	shader->probes = probes;
	shader->root = lightingView || shader->projected.Count() ? m_pComputeLightingRoot : m_pComputeRoot;
	auto *device = m_pDevice->NativeDevice();
	D3D12_COMPUTE_PIPELINE_STATE_DESC pso{};
	pso.pRootSignature = shader->root.Get();
	pso.CS = bytecode;
	D3D12_DESCRIPTOR_HEAP_DESC heap{};
	heap.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
	heap.NumDescriptors = kComputeDescriptorCount;
	if ( FAILED( device->CreateComputePipelineState( &pso, IID_PPV_ARGS( &shader->pso ) ) ) ||
	    FAILED( device->CreateDescriptorHeap( &heap, IID_PPV_ARGS( &shader->nullViews ) ) ) )
	{
		delete shader;
		WarnComputeOnce( name.c_str(), "pipeline creation failed" );
		return nullptr;
	}
	const UINT stride = device->GetDescriptorHandleIncrementSize( heap.Type );
	const auto start = shader->nullViews->GetCPUDescriptorHandleForHeapStart();
	for ( UINT i = 0; i < ResolvedComputeBindingsDX12::kMaxSRVs; ++i )
	{
		const auto nullView = NullComputeSRV( shader->srv[i] );
		device->CreateShaderResourceView( nullptr, &nullView, Offset( start, i, stride ) );
	}
	for ( UINT i = 0; i < ResolvedComputeBindingsDX12::kMaxUAVs; ++i )
	{
		const auto nullView = NullComputeUAV( shader->uav[i] );
		device->CreateUnorderedAccessView( nullptr, nullptr, &nullView,
		    Offset( start, ResolvedComputeBindingsDX12::kMaxSRVs + i, stride ) );
	}
	shader->name = name;
	shader->staticIndex = staticIndex;
	shader->dynamicIndex = dynamicIndex;
	m_NativeComputeShaders.AddToTail( shader );
	return shader;
}

bool CShaderAPIDX12::IsComputeSnapshot( StateSnapshot_t snapshot ) const
{
	return m_Snapshots.IsValidIndex( snapshot ) && !m_Snapshots[snapshot].computeShaderName.empty();
}

ResolvedComputeViewDX12 &CShaderAPIDX12::MaterialComputeStateDX12::Bind( uint32 slot, bool uav )
{
	auto &count = uav ? uavCount : srvCount;
	auto *views = uav ? uavs : srvs;
	while ( count < slot )
		views[count++] = {};
	count = Max( count, slot + 1 );
	views[slot] = {};
	return views[slot];
}

void CShaderAPIDX12::SetComputeShaderIndex( int dynamicIndex )
{
	m_MaterialCompute.dynamicIndex = dynamicIndex;
}

void CShaderAPIDX12::BindComputeTexture( uint32 slot, bool uav, ITexture *texture, const TextureViewDX12 &view )
{
	Assert( slot < ( uav ? ResolvedComputeBindingsDX12::kMaxUAVs : ResolvedComputeBindingsDX12::kMaxSRVs ) );
	auto &out = m_MaterialCompute.Bind( slot, uav );
	if ( texture )
		m_MaterialCompute.valid &= m_pMaterialHost->ResolveTextureView( texture, view, uav, out );
}

void CShaderAPIDX12::BindComputeBuffer( uint32 slot, bool uav, const ComputeBufferView &view )
{
	Assert( slot < ( uav ? ResolvedComputeBindingsDX12::kMaxUAVs : ResolvedComputeBindingsDX12::kMaxSRVs ) );
	auto &out = m_MaterialCompute.Bind( slot, uav );
	if ( view.buffer )
		m_MaterialCompute.valid &= ResolveComputeBuffer( view, uav, out );
}

void CShaderAPIDX12::BindComputeSceneTexture( uint32 slot, CUtlStringToken name, const TextureViewDX12 &view )
{
	TextureViewDX12 published;
	ITexture *texture = m_pMaterialHost->GetSceneTexture( name, published );
	const bool overrideView = view.firstMip || view.mipCount || view.format != DXGI_FORMAT_UNKNOWN || view.plane ||
	    view.srgb || view.frame;
	BindComputeTexture( slot, false, texture, overrideView ? view : published );
}

void CShaderAPIDX12::BindComputeSceneBuffer( uint32 slot, CUtlStringToken name )
{
	BindComputeBuffer( slot, false, m_pMaterialHost->GetSceneBuffer( name ) );
}

void CShaderAPIDX12::BindComputeSceneBufferUAV( uint32 slot, CUtlStringToken name )
{
	BindComputeBuffer( slot, true, m_pMaterialHost->GetSceneBuffer( name ) );
}

void CShaderAPIDX12::SetComputeShaderConstants( const void *data, uint32 size )
{
	Assert( size <= ConstantBytes::kMaxBytes );
	m_MaterialCompute.constantBytes = size;
	if ( size )
		memcpy( m_MaterialCompute.constants, data, size );
}

// Space-5 table of one dispatch: the shader's reflected names resolved against the published scene, typed nulls
// elsewhere, as PrepareMaterialSceneBindings builds it for a pixel shader.
bool CShaderAPIDX12::PrepareComputeProjectedTable( const NativeComputeShaderDX12 &shader, DescriptorRangeDX12 &table )
{
	table = m_Pipeline.AllocateTransientResources( DX12_PBR_TABLE_COUNT, m_pDevice->NextFenceValue() );
	if ( table.count != DX12_PBR_TABLE_COUNT )
		return false;
	auto *device = m_pDevice->NativeDevice();
	constexpr auto heap = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
	const UINT stride = device->GetDescriptorHandleIncrementSize( heap );
	D3D12_SHADER_RESOURCE_VIEW_DESC nullLights{};
	nullLights.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
	nullLights.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	nullLights.Buffer.StructureByteStride = sizeof( DX12ProjectedLightDesc );
	device->CreateShaderResourceView( nullptr, &nullLights, Offset( table.cpu, DX12_PBR_T_LIGHTS, stride ) );
	const auto nullView = m_Pipeline.NullShaderResourceView();
	for ( UINT slot = DX12_PBR_T_COOKIE_FIRST; slot < DX12_PBR_TABLE_COUNT; ++slot )
		device->CopyDescriptorsSimple( 1, Offset( table.cpu, slot, stride ), nullView, heap );
	auto &list = *m_pDevice->CommandList();
	bool stateChanged = false;
	for ( const auto &binding : shader.projected )
	{
		ResolvedComputeViewDX12 view;
		if ( binding.buffer )
		{
			const ComputeBufferView published = m_pMaterialHost->GetSceneBuffer( binding.name );
			if ( published.buffer && !ResolveComputeBuffer( published, false, view ) )
				return false;
		}
		else
		{
			TextureViewDX12 published;
			ITexture *texture = m_pMaterialHost->GetSceneTexture( binding.name, published );
			if ( texture && !m_pMaterialHost->ResolveTextureView( texture, published, false, view ) )
				return false;
		}
		if ( !view.resource )
			continue;
		ForComputeSubresources( view, [&]( UINT sub, UINT stateIndex )
		    {
			    auto &actual = view.states[stateIndex];
			    if ( ( actual & view.readState ) == view.readState )
				    return;
			    CResourceStateRefDX12( view.resource, sub, actual ).Transition( list, view.readState );
			    if ( view.sampledStateValid )
				    *view.sampledStateValid = false;
			    stateChanged = true;
		    } );
		device->CreateShaderResourceView( view.resource, &view.srv, Offset( table.cpu, binding.slot, stride ) );
		m_pDevice->RetainResource( view.resource );
	}
	if ( stateChanged )
		++m_nTextureStateEpoch;
	return true;
}

// Lighting root arguments of the current view, from the same per-fence tables and constants graphics draws bind.
// Every table it returns lives in the current descriptor heap: all are reserved before the first is taken.
bool CShaderAPIDX12::PrepareComputeLighting( const NativeComputeShaderDX12 &shader, uint64 *lighting )
{
	using Lighting = LightingRootLayoutDX12;
	CPipelineCacheDX12::BindingInputDX12 input( m_DrawBindingNull );
	DescriptorRangeDX12 projected;
	if ( !m_Pipeline.ReserveResourceDescriptors( DX12_LIGHTING_V7_TABLE_COUNT + DX12_PROBE_TABLE_COUNT + DX12_PBR_TABLE_COUNT,
	         m_pDevice->NextFenceValue() ) ||
	    ( shader.lightingView && !m_pDevice->Lighting().PrepareViewDraw( input ) ) ||
	    ( shader.probes && !m_pDevice->Highres().PrepareProbeDraw( input ) ) ||
	    ( shader.projected.Count() && !PrepareComputeProjectedTable( shader, projected ) ) )
		return false;
	if ( shader.lightingView )
	{
		lighting[Lighting::LightingView] = input.lightingViewTable.gpu.ptr;
		lighting[Lighting::LightingViewConstants] = input.lightingViewConstants;
	}
	if ( shader.probes )
	{
		lighting[Lighting::ProbeTable] = input.probeTable.gpu.ptr;
		lighting[Lighting::ProbeConstants] = input.probeConstants;
	}
	if ( shader.projected.Count() )
		lighting[Lighting::PbrSpots] = projected.gpu.ptr;
	return true;
}

void CShaderAPIDX12::DispatchMaterialPass( const ComputeDispatchDX12 &dispatch )
{
	auto &compute = m_MaterialCompute;
	if ( !compute.valid || !m_pDevice->CommandList() )
		return;
	const COwnerRenderAllocScopeDX12 allocationScope( RenderAllocDispatchDX12 );
	auto *shader = FindOrCreateComputePipeline( m_ActiveSnapshot.computeShaderName,
	    m_ActiveSnapshot.staticComputeIndex, compute.dynamicIndex );
	if ( !shader )
		return;
	ComputeDispatchInputsDX12 inputs;
	ResolvedComputeViewDX12 arguments;
	if ( dispatch.arguments )
	{
		if ( !ResolveIndirectArguments( dispatch.arguments, dispatch.argumentOffset, sizeof( GroupCount ), arguments ) )
		{
			AssertMsg( false, "Indirect arguments are three uint32 at a 4-byte offset inside a CreateBuffer buffer" );
			return;
		}
		inputs.arguments = &arguments;
		inputs.argumentOffset = dispatch.argumentOffset;
	}
	// One descriptor heap is bound per dispatch, so the lighting tables and the dispatch's own tables have to share
	// it: a reservation left in an older heap is taken again, and lighting tables stranded by that are rebuilt.
	const bool lighting = shader->root == m_pComputeLightingRoot;
	if ( lighting )
	{
		if ( !PrepareComputeLighting( *shader, inputs.lighting ) )
			return;
		if ( m_ComputeRecording.heapGeneration != m_Pipeline.ResourceHeapGeneration() )
			m_ComputeRecording.dispatches = 0;
	}
	const uint64 lightingHeap = m_Pipeline.ResourceHeapGeneration();
	if ( !ReserveMaterialComputeDispatch( compute.constantBytes ) )
		return;
	if ( lighting && lightingHeap != m_Pipeline.ResourceHeapGeneration() &&
	    ( !PrepareComputeLighting( *shader, inputs.lighting ) ||
	        m_ComputeRecording.heapGeneration != m_Pipeline.ResourceHeapGeneration() ) )
		return;
	uint32 barriers = dispatch.arguments ? 1 : 0;
	for ( uint32 i = 0; i < compute.srvCount; ++i )
		if ( compute.srvs[i].resource )
			barriers += compute.srvs[i].arrayCount * compute.srvs[i].mipCount;
	for ( uint32 i = 0; i < compute.uavCount; ++i )
		if ( compute.uavs[i].resource )
			barriers += compute.uavs[i].arrayCount * compute.uavs[i].mipCount;
	PrepareComputeRecorder( barriers );
	ExecuteDispatch( shader, { compute.srvs, compute.uavs, compute.srvCount, compute.uavCount },
	    { compute.constants, compute.constantBytes }, dispatch.groups, inputs );
}

namespace
{
struct ExternalMaterialCommandDX12
{
	ExternalCommandFnDX12 callback;
	uint32 count;
};

void PlayExternalMaterialCommandDX12( ID3D12GraphicsCommandList *list, ID3D12Device *device,
    const void *payload ) noexcept
{
	const auto &command = *static_cast<const ExternalMaterialCommandDX12 *>( payload );
	const auto *textures = reinterpret_cast<ID3D12Resource *const *>( &command + 1 );
	command.callback( list, device, textures, command.count, textures + command.count );
}
} // namespace

void CShaderAPIDX12::RecordExternalCommand( ExternalCommandFnDX12 callback,
    const ExternalTextureDX12 *textures, uint32 count, const void *payload, uint32 size )
{
	if ( !m_pDevice->CommandList() )
		return;
	ResolvedComputeViewDX12 views[kMaxExternalTexturesDX12];
	for ( uint32 i = 0; i < count; ++i )
	{
		if ( textures[i].texture && ( !m_pMaterialHost->ResolveTextureView( textures[i].texture, {}, false, views[i] ) || !views[i].resource ) )
			return;
	}
	// The recording owner knows the actual provider selected by Auto, native AA and RR fallback.
	const char *scope = nullptr;
	if ( callback == &CUpscalerDX12::ReplayTemporal )
	{
		const auto &feature = m_Upscaler.Feature();
		const bool scaled = feature.renderWidth < feature.width || feature.renderHeight < feature.height;
		switch ( feature.kind )
		{
		case UpscalerKindDX12::DLSS:
			scope = scaled ? "DLSS Super Resolution" : "DLAA";
			break;
		case UpscalerKindDX12::FSR:
			scope = scaled ? "AMD FSR upscaling" : "AMD FSR native AA";
			break;
		case UpscalerKindDX12::XeSS:
			scope = scaled ? "Intel XeSS upscaling" : "Intel XeSS native AA";
			break;
		case UpscalerKindDX12::RayReconstruction:
			scope = "DLSS Ray Reconstruction";
			break;
		default:
			break;
		}
	}
	else if ( callback == &CUpscalerDX12::ReplayNeural )
	{
		scope = "DLSS NR inference";
	}
	if ( scope )
		m_pDevice->BeginGpuPIXEvent( scope );
	auto &list = *m_pDevice->CommandList();
	ID3D12Resource *resources[kMaxExternalTexturesDX12];
	constexpr auto writes = D3D12_RESOURCE_STATE_UNORDERED_ACCESS | D3D12_RESOURCE_STATE_COPY_DEST |
	    D3D12_RESOURCE_STATE_RESOLVE_DEST | D3D12_RESOURCE_STATE_RENDER_TARGET | D3D12_RESOURCE_STATE_DEPTH_WRITE;
	for ( uint32 i = 0; i < count; ++i )
	{
		auto &view = views[i];
		resources[i] = view.resource;
		if ( !view.resource )
			continue;
		const auto state = static_cast<D3D12_RESOURCE_STATES>( textures[i].state );
		const UINT subresources = view.arrayCount * view.arrayStride;
		const UINT planes = view.resource->GetDesc().Format == DXGI_FORMAT_R24G8_TYPELESS ? 2u : 1u;
		for ( UINT sub = 0; sub < subresources * planes; ++sub )
			CResourceStateRefDX12( view.resource, sub, view.states[sub] ).Transition( list, state );
		if ( view.sampledStateValid )
			*view.sampledStateValid = false;
		if ( view.gpuAuthoritative && ( state & writes ) )
			memset( view.gpuAuthoritative, 1, subresources );
		m_pDevice->RetainResource( view.resource );
	}
	const auto textureBytes = static_cast<uint32>( count * sizeof( resources[0] ) );
	const auto bytes = static_cast<uint32>( sizeof( ExternalMaterialCommandDX12 ) ) + textureBytes + size;
	auto *out = list.BeginExternalCommand( PlayExternalMaterialCommandDX12, bytes, true );
	const ExternalMaterialCommandDX12 command{ callback, count };
	memcpy( out, &command, sizeof( command ) );
	if ( count )
		memcpy( out + sizeof( command ), resources, textureBytes );
	if ( size )
		memcpy( out + sizeof( command ) + textureBytes, payload, size );
	if ( scope )
		m_pDevice->EndGpuPIXEvent();
	++m_nTextureStateEpoch;
	m_Pipeline.InvalidateGraphicsBindings();
}

void CShaderAPIDX12::ReleaseNativeCompute()
{
	for ( auto *shader : m_NativeComputeShaders )
		delete shader;
	m_NativeComputeShaders.RemoveAll();
	m_ComputeRecording = {};
}

bool CShaderAPIDX12::PrepareComputeDispatches( uint32 dispatchCount, uint32 uploadBytes )
{
	if ( !m_pDevice || !m_pDevice->IsRecordingOwner() || !m_pDevice->CommandList() || !dispatchCount ||
	    dispatchCount > INT_MAX / kComputeRetainCount || uploadBytes % kComputeAlignment )
		return false;
	const uint64 fence = m_pDevice->NextFenceValue();
	const UINT descriptorCount = dispatchCount * kComputeDescriptorCount;
	const auto range = m_Pipeline.AllocateTransientResources( descriptorCount, fence );
	ID3D12Resource *upload = nullptr;
	size_t offset = 0;
	unsigned char *mapped = nullptr;
	if ( range.count != descriptorCount ||
	    ( uploadBytes && !m_Pipeline.ReserveTextureUpload( uploadBytes, fence, &upload, offset, &mapped ) ) )
		return false;
	m_ComputeRecording = { fence, m_Pipeline.ResourceDescriptorHeap(), range.cpu, range.gpu,
	    upload ? upload->GetGPUVirtualAddress() + offset : 0, mapped, dispatchCount, uploadBytes,
	    m_pDevice->NativeDevice()->GetDescriptorHandleIncrementSize( D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV ),
	    m_pDevice->ReserveRetainedResources( static_cast<int>( dispatchCount * kComputeRetainCount ) ),
	    range.generation };
	return true;
}

bool CShaderAPIDX12::ReserveMaterialComputeDispatch( uint32 uploadBytes )
{
	if ( !m_pDevice->CommandList() )
		return false;
	if ( m_ComputeRecording.fence == m_pDevice->NextFenceValue() && m_ComputeRecording.dispatches &&
	    m_ComputeRecording.uploadBytes >= ( ( uploadBytes + kComputeAlignment - 1 ) & ~( kComputeAlignment - 1 ) ) )
		return true;

	// Budget one full view's native effects, including both bloom chains and all flare levels.
	// Refresh when recording crosses a submission fence (slices retire with that fence).
	constexpr uint32 kViewDispatches = 96;
	const uint64 uploadPages = m_Pipeline.Stats().uploadPagesCreated;
	const auto *heap = m_Pipeline.ResourceDescriptorHeap();
	const int retains = m_pDevice->RetainedResourceCapacity();
	const bool reserved = PrepareComputeDispatches( kViewDispatches, kViewDispatches * ConstantBytes::kMaxBytes );
	if ( uploadBytes )
		m_nNativeComputeGrowth += ( m_Pipeline.Stats().uploadPagesCreated - uploadPages ) +
		    ( m_Pipeline.ResourceDescriptorHeap() != heap ) + ( m_pDevice->RetainedResourceCapacity() != retains );
	return reserved;
}

void CShaderAPIDX12::PrepareComputeRecorder( uint32 barrierUpperBound )
{
	const size_t bytes = NativeComputePacketBytes( barrierUpperBound );
	Assert( bytes <= CCommandRecorderDX12::kChunkBytes );
	const int chunks = m_pDevice->RecordingChunkCount();
	m_pDevice->CommandList()->PrepareBytes( bytes );
	m_nNativeComputeGrowth += m_pDevice->RecordingChunkCount() - chunks;
}

bool CShaderAPIDX12::ExecuteDispatch( const NativeComputeShaderDX12 *combo, const ResolvedComputeBindingsDX12 &bindings,
    ConstantBytes constants, GroupCount groups, const ComputeDispatchInputsDX12 &inputs )
{
	Assert( m_pDevice && m_pDevice->IsRecordingOwner() );
	constexpr UINT kMaxGroups = D3D12_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION;
	const auto *arguments = inputs.arguments;
	if ( constants.size > ConstantBytes::kMaxBytes || ( constants.size && !constants.data ) ||
	    ( ( constants.size + 15 ) & ~15u ) != combo->constantBytes ||
	    ( !arguments && ( !groups.x || !groups.y || !groups.z || groups.x > kMaxGroups || groups.y > kMaxGroups ||
	                        groups.z > kMaxGroups ) ) ||
	    bindings.srvCount > ResolvedComputeBindingsDX12::kMaxSRVs || bindings.uavCount > ResolvedComputeBindingsDX12::kMaxUAVs )
	{
		AssertMsg( false, "Invalid native compute dispatch" );
		return false;
	}
	const COwnerRenderAllocScopeDX12 allocationScope( RenderAllocDispatchDX12 );
	auto &recording = m_ComputeRecording;
	const uint64 fence = m_pDevice->NextFenceValue();
	const uint32 cbvBytes = ( constants.size + kComputeAlignment - 1 ) & ~( kComputeAlignment - 1 );
	auto *list = m_pDevice->CommandList();
	// A structured view carries the element size the shader reflects; raw and typed slots have none.
	const auto strideMatches = []( const D3D12_SHADER_INPUT_BIND_DESC &slot, UINT stride )
	{
		const bool structured = slot.Type == D3D_SIT_STRUCTURED || slot.Type == D3D_SIT_UAV_RWSTRUCTURED;
		return !structured || slot.NumSamples == stride;
	};
	UINT barrierUpperBound = arguments ? 1 : 0;
	for ( UINT i = 0; i < bindings.srvCount; ++i )
	{
		const auto &view = bindings.srvs[i];
		if ( !view.resource )
			continue;
		if ( combo->srv[i].Dimension != D3D_SRV_DIMENSION_UNKNOWN )
		{
			const auto expected = NullComputeSRV( combo->srv[i] );
			if ( expected.ViewDimension != view.srv.ViewDimension ||
			    ( expected.ViewDimension == D3D12_SRV_DIMENSION_BUFFER &&
			        ( expected.Buffer.Flags != view.srv.Buffer.Flags ||
			            !strideMatches( combo->srv[i], view.srv.Buffer.StructureByteStride ) ) ) )
			{
				AssertMsg( false, "Compute SRV differs from the reflected view shape" );
				return false;
			}
		}
		barrierUpperBound += view.arrayCount * view.mipCount;
	}
	for ( UINT i = 0; i < bindings.uavCount; ++i )
	{
		const auto &view = bindings.uavs[i];
		if ( !view.resource )
			continue;
		if ( arguments && arguments->resource == view.resource )
		{
			AssertMsg( false, "Indirect arguments are bound for writing by their own dispatch" );
			return false;
		}
		if ( combo->uav[i].Dimension != D3D_SRV_DIMENSION_UNKNOWN )
		{
			const auto expected = NullComputeUAV( combo->uav[i] );
			if ( expected.ViewDimension != view.uav.ViewDimension ||
			    ( expected.ViewDimension == D3D12_UAV_DIMENSION_BUFFER &&
			        ( expected.Buffer.Flags != view.uav.Buffer.Flags ||
			            !strideMatches( combo->uav[i], view.uav.Buffer.StructureByteStride ) ) ) )
			{
				AssertMsg( false, "Compute UAV differs from the reflected view shape" );
				return false;
			}
		}
		bool conflicts = false;
		ForComputeSubresources( view, [&]( UINT sub, UINT )
		    {
			    for ( UINT srv = 0; srv < bindings.srvCount; ++srv )
				    if ( bindings.srvs[srv].resource == view.resource && ContainsSubresource( bindings.srvs[srv], sub ) )
					    conflicts = true;
		    } );
		if ( conflicts )
		{
			AssertMsg( false, "Compute SRV overlaps a UAV of the same dispatch" );
			return false;
		}
		barrierUpperBound += view.arrayCount * view.mipCount;
	}
	if ( !list || !recording.dispatches || recording.fence != fence || recording.uploadBytes < cbvBytes ||
	    !list->HasBytes( NativeComputePacketBytes( barrierUpperBound ) ) )
	{
		AssertMsg( false, "Dispatch must fit its recording, descriptor and upload reservations" );
		return false;
	}

	const int chunksBefore = m_pDevice->RecordingChunkCount();
	const uint64 uploadPagesBefore = m_Pipeline.Stats().uploadPagesCreated;
	const auto *heapBefore = m_Pipeline.ResourceDescriptorHeap();
	const int retainsBefore = m_pDevice->RetainedResourceCapacity();
	D3D12_RESOURCE_BARRIER barriers[kNativeBarrierBatch];
	UINT count = 0, hazardCount = 0;
	ID3D12Resource *hazards[ResolvedComputeBindingsDX12::kMaxUAVs];
	bool textureStateChanged = false;
	const auto append = [&]() -> D3D12_RESOURCE_BARRIER &
	{
		if ( count == kNativeBarrierBatch )
		{
			list->ResourceBarrier( count, barriers );
			count = 0;
		}
		auto &barrier = barriers[count++];
		barrier = {};
		return barrier;
	};
	auto *device = m_pDevice->NativeDevice();
	device->CopyDescriptorsSimple( kComputeDescriptorCount, recording.cpu,
	    combo->nullViews->GetCPUDescriptorHandleForHeapStart(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV );
	int retain = recording.retainIndex;
	if ( arguments )
	{
		// Every read state at once: the same dispatch may also bind the buffer as an SRV.
		constexpr auto needed = D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT |
		    D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
		auto &actual = *arguments->states;
		if ( !( actual & D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT ) )
		{
			auto &barrier = append();
			barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
			barrier.Transition = { arguments->resource, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, actual, needed };
			actual = needed;
			textureStateChanged = true;
		}
		m_pDevice->RetainReservedResource( retain++, arguments->resource );
	}
	const auto writeTable = [&]( const ResolvedComputeViewDX12 *views, UINT used, UINT first, bool writable )
	{
		for ( UINT i = 0; i < used; ++i )
		{
			const auto &view = views[i];
			if ( !view.resource )
				continue;
			const auto descriptor = Offset( recording.cpu, first + i, recording.stride );
			if ( writable )
				device->CreateUnorderedAccessView( view.resource, nullptr, &view.uav, descriptor );
			else
				device->CreateShaderResourceView( view.resource, &view.srv, descriptor );
			bool firstUse = true;
			for ( UINT j = 0; j < i; ++j )
				firstUse = firstUse && views[j].resource != view.resource;
			if ( writable )
				for ( UINT j = 0; j < bindings.srvCount; ++j )
					firstUse = firstUse && bindings.srvs[j].resource != view.resource;
			if ( firstUse )
				m_pDevice->RetainReservedResource( retain++, view.resource );
			ForComputeSubresources( view, [&]( UINT sub, UINT stateIndex )
			    {
				    auto &actual = view.states[stateIndex];
				    const auto needed = writable ? D3D12_RESOURCE_STATE_UNORDERED_ACCESS : view.readState;
				    if ( !writable && ( actual & needed ) == needed )
					    return;
				    if ( writable && view.gpuAuthoritative )
					    view.gpuAuthoritative[stateIndex] = 1;
				    if ( writable && actual == needed )
				    {
					    for ( UINT j = 0; j < i; ++j )
						    if ( views[j].resource == view.resource && ContainsSubresource( views[j], sub ) )
							    return; // another slot in this dispatch, not a previous pass
					    for ( UINT j = 0; j < hazardCount; ++j )
						    if ( hazards[j] == view.resource )
							    return;
					    hazards[hazardCount++] = view.resource;
					    auto &barrier = append();
					    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
					    barrier.UAV.pResource = view.resource;
					    return;
				    }
				    auto &barrier = append();
				    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
				    barrier.Transition = { view.resource, sub, actual, needed };
				    actual = needed;
				    if ( view.sampledStateValid )
					    *view.sampledStateValid = false;
				    textureStateChanged = true;
			    } );
		}
	};
	writeTable( bindings.srvs, bindings.srvCount, 0, false );
	writeTable( bindings.uavs, bindings.uavCount, ResolvedComputeBindingsDX12::kMaxSRVs, true );
	list->ResourceBarrier( count, barriers );
	if ( textureStateChanged )
		++m_nTextureStateEpoch;
	if ( constants.size )
	{
		memcpy( recording.mapped, constants.data, constants.size );
		memset( recording.mapped + constants.size, 0, cbvBytes - constants.size );
	}
	// The device retains the shared root and command signatures until all recordings have drained.
	m_pDevice->RetainReservedResource( retain, combo->pso.Get() );
	NativeComputePayloadDX12 pass{ combo->root.Get(), combo->pso.Get(), recording.heap, recording.gpu,
	    Offset( recording.gpu, ResolvedComputeBindingsDX12::kMaxSRVs, recording.stride ),
	    cbvBytes ? recording.cbv : 0 };
	memcpy( pass.lighting, inputs.lighting, sizeof( pass.lighting ) );
	if ( arguments )
	{
		pass.signature = m_pDispatchSignature.Get();
		pass.arguments = arguments->resource;
		pass.argumentOffset = inputs.argumentOffset;
	}
	else
		pass.groups = groups;
	list->ExternalCommand( NativeComputeReplay, pass, false );
	recording.cpu = Offset( recording.cpu, kComputeDescriptorCount, recording.stride );
	recording.gpu = Offset( recording.gpu, kComputeDescriptorCount, recording.stride );
	if ( cbvBytes )
	{
		recording.cbv += cbvBytes;
		recording.mapped += cbvBytes;
		recording.uploadBytes -= cbvBytes;
	}
	recording.retainIndex += kComputeRetainCount;
	--recording.dispatches;
	m_Pipeline.InvalidateGraphicsBindings();
	++m_nNativeComputeDispatches;
	CountOwnerAllocPacketDX12( RenderAllocDispatchDX12 );
	m_nNativeComputeGrowth += ( m_pDevice->RecordingChunkCount() - chunksBefore ) +
	    ( m_Pipeline.Stats().uploadPagesCreated - uploadPagesBefore ) +
	    ( m_Pipeline.ResourceDescriptorHeap() != heapBefore ) +
	    ( m_pDevice->RetainedResourceCapacity() != retainsBefore );
	return true;
}
} // namespace shaderapidx12
