//========= Copyright Valve Corporation, All rights reserved. ============//
#include "lighting_dx12.h"
#include "shader_reflect_dx12.h"
#include "shaderapi_dx12.h"
#include "shaderdevice_dx12.h"
#include "hardwareconfig_dx12.h"
#include "shader_vcs_dx12.h"
#include "materialsystem/mod_impl/mod_dx12_host.h"
#include "shadowmap_bsp.h"
#include "filesystem.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/itexture.h"
#include "tier2/tier2.h"
#include "tier1/callqueue.h"
#include "tier1/utlmap.h"
#include "tier1/strtools.h"
#include <atomic>
#include <climits>
#include <d3dcompiler.h>
#include <d3d12shader.h>
#include <algorithm>
#include <cfloat>
#include <memory>

namespace shaderapidx12
{
namespace
{
enum LightingOp
{
	View,
	EndScope,
	Unload
};

const char *const kPacketError = "Shadowmaps: invalid lighting packet";

// Static props with baked vertex lighting are drawn without an engine lighting origin, so the renderer takes the
// prop's own (the client's CStaticProp::Init value) for its mapped cubemap and ambient cube.
static ConVar r_dx12_prop_lighting_origin( "r_dx12_prop_lighting_origin", "1", FCVAR_CHEAT,
    "Use each baked prop's own lighting position" );

D3D12_CPU_DESCRIPTOR_HANDLE Offset( D3D12_CPU_DESCRIPTOR_HANDLE handle, UINT index, UINT stride )
{
	handle.ptr += SIZE_T( index ) * stride;
	return handle;
}

bool RectFits( int x, int y, int width, int height, int fullWidth, int fullHeight )
{
	return x >= 0 && y >= 0 && width > 0 && height > 0 && width <= fullWidth && height <= fullHeight && x <= fullWidth - width && y <= fullHeight - height;
}

template <typename T>
bool ShadowValuesZero( const T *values, size_t count )
{
	for ( size_t i = 0; i < count; ++i )
		if ( values[i] != T( 0 ) )
			return false;
	return true;
}

bool PowerOfTwo( uint32 value )
{
	return value && !( value & ( value - 1 ) );
}

struct LightingStatusDX12
{
	DX12LightingStatus state = DX12_LIGHTING_STATUS_PENDING;
	bool completed = false;
	CUtlString error;
};

bool CpuHeap( ID3D12Device *device, D3D12_DESCRIPTOR_HEAP_TYPE type, UINT count, Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> &heap )
{
	D3D12_DESCRIPTOR_HEAP_DESC desc{};
	desc.Type = type;
	desc.NumDescriptors = count;
	return SUCCEEDED( device->CreateDescriptorHeap( &desc, IID_PPV_ARGS( &heap ) ) );
}

// Space-2 null table of ABI 7: four float textures (t0..t3) and four typed-null buffers (t4..t7).
bool LightingNullTable( ID3D12Device *device, Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> &table )
{
	if ( !CpuHeap( device, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, DX12_LIGHTING_V7_TABLE_COUNT, table ) )
		return false;
	const UINT stride = device->GetDescriptorHandleIncrementSize( D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV );
	D3D12_SHADER_RESOURCE_VIEW_DESC texture{};
	texture.Format = DXGI_FORMAT_R32_FLOAT;
	texture.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	texture.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	texture.Texture2D.MipLevels = 1;
	for ( UINT i = DX12_LIGHTING_V7_T_STATIC_ATLAS; i <= DX12_LIGHTING_V7_T_STATIC_SUN; ++i )
		device->CreateShaderResourceView( nullptr, &texture, Offset( table->GetCPUDescriptorHandleForHeapStart(), i, stride ) );
	const uint32 strides[4] = { sizeof( DX12LightRecordV1 ), sizeof( DX12ShadowSlotV1 ), sizeof( uint32 ), sizeof( uint32 ) };
	for ( UINT i = 0; i < 4; ++i )
	{
		D3D12_SHADER_RESOURCE_VIEW_DESC buffer{};
		buffer.Format = DXGI_FORMAT_UNKNOWN;
		buffer.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
		buffer.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		buffer.Buffer.NumElements = 1;
		buffer.Buffer.StructureByteStride = strides[i];
		device->CreateShaderResourceView( nullptr, &buffer, Offset( table->GetCPUDescriptorHandleForHeapStart(), DX12_LIGHTING_V7_T_RECORDS + i, stride ) );
	}
	return true;
}

bool NativeLogicalAvailable( IFileSystem &filesystem, const char *name, bool pixel )
{
	ShaderVcsFile file;
	CUtlString error;
	if ( !file.Open( filesystem, name, pixel ? VcsStage::Pixel : VcsStage::Vertex, error ) )
		return false;
	if ( pixel && V_strstr( name, "_highres_" ) &&
	    ( !file.HighresAbi() || !file.SamplerRolesReady() || !file.LightmapSamplerMask() ) )
		return false;
	uint32 index = 0;
	for ( size_t ordinal = 0; file.StaticComboIndex( ordinal, index ); ++ordinal )
	{
		if ( !file.LoadStaticCombo( index, error ) )
			return false;
		for ( uint32 dynamic = 0; dynamic < file.DynamicComboCount(); ++dynamic )
		{
			const VcsPayload *payload = file.DynamicPayload( index, dynamic );
			if ( !payload )
				continue;
			if ( payload->tokens.Count() < 4 || memcmp( payload->tokens.Base(), "DXBC", 4 ) )
				return false;
			bool lighting = false;
			if ( !ValidateLightingShaderDX12( { payload->tokens.Base(), SIZE_T( payload->tokens.Count() ) }, pixel, &lighting, error ) )
				return false;
			if ( !pixel && !V_strcmp( name, "depthwrite_instanced_vs51" ) &&
			    !ValidateInstancedCasterShaderDX12( { payload->tokens.Base(), SIZE_T( payload->tokens.Count() ) } ) )
				return false;
			// Replay/unlit combos can legally precede the first actual receiver.
			return true;
		}
	}
	return false;
}
} // namespace

bool ValidateInstancedCasterShaderDX12( const D3D12_SHADER_BYTECODE &bytecode )
{
	Microsoft::WRL::ComPtr<ID3D12ShaderReflection> reflection;
	if ( FAILED( ReflectShaderDX12( bytecode.pShaderBytecode, bytecode.BytecodeLength, &reflection ) ) )
		return false;
	D3D12_SHADER_DESC shader{};
	if ( FAILED( reflection->GetDesc( &shader ) ) || ( ( shader.Version >> 16 ) & 0xffffu ) != D3D12_SHVER_VERTEX_SHADER )
		return false;
	bool rows = false;
	for ( UINT i = 0; i < shader.BoundResources; ++i )
	{
		D3D12_SHADER_INPUT_BIND_DESC binding{};
		if ( FAILED( reflection->GetResourceBindingDesc( i, &binding ) ) )
			return false;
		// Engine cbuffers are validated against kEngineCBufferLayouts by the record loader; nothing else may be bound.
		if ( binding.Type == D3D_SIT_CBUFFER )
			continue;
		if ( rows || binding.Type != D3D_SIT_STRUCTURED || binding.Space != DX12_INSTANCE_REGISTER_SPACE || binding.BindPoint != DX12_INSTANCE_T_MODEL_ROWS ||
		    binding.BindCount != 1 || binding.NumSamples != DX12_INSTANCE_ROW_STRIDE || binding.Dimension != D3D_SRV_DIMENSION_BUFFER ||
		    V_strcmp( binding.Name, "g_InstanceModelRows" ) )
			return false;
		rows = true;
	}
	return rows;
}

// Reusable reference-counted receiver packet. Arrays keep capacity when recycled.
struct LightingPacketDX12 final : CFunctor
{
	CLightingDX12 *owner = nullptr;
	std::atomic<int> references{ 1 };
	int operation = 0;
	bool valid = true;
	DX12LightingMapDescV2 map{};
	DX12LightingViewPacketV2 view{};
	CUtlVector<DX12LightRecordV1> records;
	CUtlVector<DX12ShadowSlotV1> slots;
	CUtlVector<uint32> zbins, tileWords;
	CUtlVector<uint8> slotTargets; // per slot: bit 0 static atlas, bit 1 work page
	CUtlVector<ITexture *> leases; // static atlas, work page, cascade atlas, static sun
	CUtlVector<ResolvedComputeViewDX12> atlasViews;
	uint32 tileWordCount = 0;

	int AddRef() override { return ++references; }

	int Release() override
	{
		const int count = --references;
		if ( !count )
			owner->Recycle( this );
		return count;
	}

	void operator()() override { owner->Execute( this ); }

	void Clear()
	{
		operation = 0;
		valid = true;
		map = {};
		view = {};
		records.RemoveAll();
		slots.RemoveAll();
		zbins.RemoveAll();
		tileWords.RemoveAll();
		slotTargets.RemoveAll();
		leases.RemoveAll();
		atlasViews.RemoveAll();
		tileWordCount = 0;
	}
};

// One lighting view scope: its packet reference and the fence-scoped descriptor table built from it.
struct LightingViewStateDX12
{
	LightingPacketDX12 *packet = nullptr;
	uint64_t fence = 0, heap = 0;
	DescriptorRangeDX12 table{};
	D3D12_GPU_VIRTUAL_ADDRESS constants = 0;
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> nullTable;
	ID3D12Resource *structured[4]{};
	uint64_t structuredOffsets[4]{};
	bool cheapAuxiliary = false;
	// The packet failed validation: the view keeps its stack slot, and its draws take the neutral packet instead of
	// being skipped.
	bool neutralized = false;
};

struct CLightingDX12::Impl
{
	CShaderDeviceDX12 *device = nullptr;
	CShaderAPIDX12 *api = nullptr;
	CThreadFastMutex mutex;
	std::atomic<uint32> receiverGeneration{ 0 };
	CUtlVector<LightingPacketDX12 *> freePackets;
	CUtlMap<uint64_t, LightingStatusDX12, uint32_t> statuses{ DefLessFunc( uint64_t ) };
	std::atomic<uint32> activeMap{ 0 };
	bool highresMap = false;
	uint64 nativeMapGeneration = 0;
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> mapNullTable;

	// Per-draw render state the lighting ABI does not carry: a static prop's own lighting origin, keyed by the mesh
	// token its draw uses and the prop's rigid matrix.
	struct PropOriginEntry
	{
		float pose[12], origin[3];
	};

	struct PropOriginPublish
	{
		float pose[12];
		std::vector<uint64> meshes;
	};

	std::map<uint64, std::vector<PropOriginEntry>> propOrigins; // mesh token -> registered poses
	std::map<uint64, PropOriginPublish> propOriginTokens;       // renderable token -> what it published
	std::atomic<uint64> propOriginRevision{ 1 };

	struct PropOriginMemo
	{
		uint64 meshToken = 0, revision = 0;
		float pose[12]{}, origin[3]{};
		bool found = false;
	};

	std::array<PropOriginMemo, 8192> propOriginMemos{};

	void ClearPropOrigins()
	{
		propOrigins.clear();
		propOriginTokens.clear();
		propOriginRevision.store( propOriginRevision.load( std::memory_order_relaxed ) + 1, std::memory_order_relaxed );
	}

	// Replaces one prop instance's published origin; a token re-registered at a new pose drops its previous entries.
	void RegisterPropOrigin( uint64 renderableToken, const float modelToWorld[12], const float origin[3],
	    const uint64 *meshTokens, uint32 meshCount )
	{
		AUTO_LOCK( mutex );
		const auto previous = propOriginTokens.find( renderableToken );
		if ( previous != propOriginTokens.end() )
		{
			for ( uint64 mesh : previous->second.meshes )
			{
				const auto list = propOrigins.find( mesh );
				if ( list == propOrigins.end() )
					continue;
				auto &entries = list->second;
				entries.erase( std::remove_if( entries.begin(), entries.end(), [&]( const PropOriginEntry &entry )
				    {
					    return !memcmp( entry.pose, previous->second.pose, sizeof( entry.pose ) );
				    } ),
				    entries.end() );
				if ( entries.empty() )
					propOrigins.erase( list );
			}
			propOriginTokens.erase( previous );
		}
		if ( renderableToken && meshCount && meshTokens )
		{
			PropOriginPublish publish;
			memcpy( publish.pose, modelToWorld, sizeof( publish.pose ) );
			publish.meshes.assign( meshTokens, meshTokens + meshCount );
			for ( uint32 i = 0; i < meshCount; ++i )
			{
				auto &entries = propOrigins[meshTokens[i]];
				bool present = false;
				for ( const auto &entry : entries )
					if ( !memcmp( entry.pose, modelToWorld, sizeof( entry.pose ) ) )
					{
						present = true;
						break;
					}
				if ( present )
					continue;
				PropOriginEntry entry{};
				memcpy( entry.pose, modelToWorld, sizeof( entry.pose ) );
				memcpy( entry.origin, origin, sizeof( entry.origin ) );
				entries.push_back( entry );
			}
			propOriginTokens.emplace( renderableToken, std::move( publish ) );
		}
		propOriginRevision.store( propOriginRevision.load( std::memory_order_relaxed ) + 1, std::memory_order_relaxed );
	}

	using ViewState = LightingViewStateDX12;
	CUtlVector<ViewState *> views, freeViews;
	ViewState neutral;
	LightingPacketDX12 neutralPacket;

	uint64_t Key( uint32 map, uint32 view ) const { return ( uint64_t( map ) << 32 ) | view; }

	void Status( uint32 map, uint32 view, DX12LightingStatus status, const char *error = nullptr )
	{
		AUTO_LOCK( mutex );
		const uint64_t key = Key( map, view );
		uint32_t index = statuses.Find( key );
		if ( index == statuses.InvalidIndex() )
			index = statuses.Insert( key );
		LightingStatusDX12 &entry = statuses[index];
		if ( !view )
			entry.completed = true;
		if ( entry.state == DX12_LIGHTING_STATUS_FAILED )
			return;
		entry.state = status;
		if ( error )
			entry.error = error;
	}

	void Fail( const char *error, uint32 map = 0, uint32 view = 0 )
	{
		if ( device && device->Highres().EnhancedMap() )
			device->Highres().DisableMap( error );
		if ( !map )
			map = activeMap.load() ? activeMap.load() : receiverGeneration.load();
		if ( !view && views.Count() && views.Tail()->packet->view.mapGeneration == map )
			view = views.Tail()->packet->view.viewGeneration;
		Status( map, view, DX12_LIGHTING_STATUS_FAILED, error );
		Status( map, 0, DX12_LIGHTING_STATUS_FAILED, error );
		const uint32 active = activeMap.load();
		if ( active && active != map )
			Status( active, 0, DX12_LIGHTING_STATUS_FAILED, error );
	}

	// One view's packet failed validation: only that view's status fails; the map and its enhanced lighting continue.
	void FailView( const char *error, uint32 map, uint32 view )
	{
		Status( map, view, DX12_LIGHTING_STATUS_FAILED, error );
	}

	// The innermost view that draws with its own packet; null inside a neutralized view or outside any view.
	ViewState *Scope() { return views.Count() && !views.Tail()->neutralized ? views.Tail() : nullptr; }

	bool Failed( uint32 map, uint32 view = 0 )
	{
		AUTO_LOCK( mutex );
		uint32_t i = statuses.Find( Key( map, 0 ) );
		if ( i != statuses.InvalidIndex() && statuses[i].state == DX12_LIGHTING_STATUS_FAILED )
			return true;
		i = statuses.Find( Key( map, view ) );
		return i != statuses.InvalidIndex() && statuses[i].state == DX12_LIGHTING_STATUS_FAILED;
	}
};

CLightingDX12::CLightingDX12() : m_Impl( new Impl ) {}

CLightingDX12::~CLightingDX12()
{
	Shutdown();
	for ( LightingPacketDX12 *packet : m_Impl->freePackets )
		delete packet;
	for ( Impl::ViewState *view : m_Impl->freeViews )
		delete view;
	delete m_Impl;
}

void CLightingDX12::Initialize( CShaderDeviceDX12 *device, CShaderAPIDX12 *api )
{
	AUTO_LOCK( m_Impl->mutex );
	m_Impl->device = device;
	m_Impl->api = api;
	m_Impl->neutralPacket.view.constants.cShadowViewport[2] = 1.f;
	m_Impl->neutralPacket.view.constants.cShadowViewport[3] = 1.f;
	m_Impl->neutral.packet = &m_Impl->neutralPacket;
}

void CLightingDX12::Shutdown()
{
	Impl &s = *m_Impl;
	while ( s.views.Count() )
	{
		Impl::ViewState *view = s.views.Tail();
		view->packet->Release();
		s.views.RemoveMultipleFromTail( 1 );
		delete view;
	}
	AUTO_LOCK( s.mutex );
	s.statuses.RemoveAll();
	s.ClearPropOrigins();
	s.mapNullTable.Reset();
	s.neutral = {};
	s.neutral.packet = &s.neutralPacket;
	s.activeMap = 0;
	s.highresMap = false;
	s.nativeMapGeneration = 0;
	s.receiverGeneration.store( 0 );
	s.api = nullptr;
	s.device = nullptr;
}

bool CLightingDX12::ValidateMap( const DX12LightingMapDescV2 &map, char *error, int errorBytes )
{
	Impl &s = *m_Impl;
	AUTO_LOCK( s.mutex );
	const char *failure = nullptr;
	if ( map.shaderAbi != DX12_LIGHTING_SHADER_ABI )
		failure = SHADOWMAP_ERR_SHADER_UNAVAILABLE;
	else if ( !s.device || !s.device->NativeDevice() || !g_pHardwareConfigDX12 || g_pHardwareConfigDX12->ResourceBindingTier() < 2 )
		failure = SHADOWMAP_ERR_REQUIRES_DX12;
	else if ( !s.api || !s.api->m_Pipeline.LightingRootAvailable() )
		failure = SHADOWMAP_ERR_SHADER_UNAVAILABLE;
	else if ( !map.mapGeneration || map.mode >= SHADOWMAP_MODE_COUNT || map.selectedLightCount > 8192 ||
	    ( map.selectedLightCount && !map.selectedLights ) || map.sunLightIndex < -1 ||
	    ( map.sunLightIndex >= 0 && uint32( map.sunLightIndex ) >= map.selectedLightCount ) )
		failure = SHADOWMAP_ERR_INVALID_METADATA;
	bool sunFound = map.sunLightIndex == -1;
	for ( int axis = 0; !failure && axis < 3; ++axis )
		if ( !ShadowMap_IsFiniteFloat( map.worldMins[axis] ) || !ShadowMap_IsFiniteFloat( map.worldMaxs[axis] ) || map.worldMins[axis] > map.worldMaxs[axis] )
			failure = SHADOWMAP_ERR_INVALID_METADATA;
	for ( uint32 i = 0; !failure && i < map.selectedLightCount; ++i )
	{
		const DX12LightingSelectedLight &light = map.selectedLights[i];
		if ( light.type > DX12_SHADOW_LIGHT_SPOT || light.style < 0 || light.style >= 256 || light.lightId != i )
		{
			failure = SHADOWMAP_ERR_INVALID_METADATA;
			break;
		}
		const float *floats = light.origin;
		for ( size_t f = 0; f < ( sizeof( light ) - offsetof( DX12LightingSelectedLight, origin ) ) / sizeof( float ); ++f )
			if ( !ShadowMap_IsFiniteFloat( floats[f] ) )
				failure = SHADOWMAP_ERR_INVALID_METADATA;
		if ( !ShadowMap_IsFiniteFloat( light.shadowSourceRadius ) || !ShadowMap_IsFiniteFloat( light.shadowSunAngularRadius ) || light.shadowSourceRadius < 0.f || light.shadowSunAngularRadius < 0.f || light.shadowSunAngularRadius >= SHADOWMAP_MAX_SUN_ANGULAR_RADIUS )
			failure = SHADOWMAP_ERR_INVALID_EMITTER_SIZE;
		if ( light.type == DX12_SHADOW_LIGHT_SUN )
		{
			if ( sunFound || int32( light.lightId ) != map.sunLightIndex )
				failure = SHADOWMAP_ERR_INVALID_METADATA;
			sunFound = true;
		}
	}
	if ( !failure && !sunFound )
		failure = SHADOWMAP_ERR_INVALID_METADATA;
	// An enhanced map's asset and native domain were admitted by the highres loader; the lighting map must agree.
	if ( !failure && map.nativeMapGeneration )
	{
		DX12HighresMapStatus status{};
		char reason[512];
		s.device->Highres().GetStatus( status, reason, sizeof( reason ) );
		if ( status.nativeMapGeneration != map.nativeMapGeneration ||
		    ( status.state != DX12_HIGHRES_READY && status.state != DX12_HIGHRES_PENDING ) ||
		    status.lightingLump != uint32( map.mode == SHADOWMAP_MODE_HDR ? LUMP_LIGHTING_HDR : LUMP_LIGHTING ) )
			failure = SHADOWMAP_ERR_INVALID_METADATA;
	}
	if ( !failure && map.nativeMapGeneration )
		return ValidateEnhancedShaders( error, errorBytes );
	if ( error && errorBytes > 0 )
		V_strncpy( error, failure ? failure : "", errorBytes );
	return !failure;
}

// A lighting-only swap keeps the existing view generation, null table and prop registrations.
void CLightingDX12::AdoptHighresMap( uint64 nativeMapGeneration )
{
	Impl &s = *m_Impl;
	AUTO_LOCK( s.mutex );
	Assert( s.activeMap && !s.views.Count() && nativeMapGeneration );
	s.highresMap = true;
	s.nativeMapGeneration = nativeMapGeneration;
}

bool CLightingDX12::ValidateEnhancedShaders( char *error, int errorBytes )
{
	const char *failure = nullptr;
	// ABI 7 feature writers are native shaders: the enhanced route names the ones it binds, and a missing one must not
	// surface as a draw failure after level load.
	{
		IFileSystem *filesystem = g_pShaderDeviceMgrDX12 ? g_pShaderDeviceMgrDX12->HostFileSystem() : nullptr;
		const char *const names[] = {
		    "lightmappedgeneric_highres_vs51", "lightmappedgeneric_highres_ps51",
		    "worldtwotextureblend_highres_ps51", "lightmappedgeneric_decal_highres_vs51",
		    "lightmappedgeneric_decal_highres_ps51", "lightmappedreflective_highres_vs51",
		    "lightmappedreflective_highres_ps51", "water_highres_vs51", "water_highres_ps51",
		    "shatteredglass_highres_vs51", "shatteredglass_highres_ps51",
		    "worldvertextransition_editor_highres_vs51", "worldvertextransition_editor_highres_ps51" };
		if ( !filesystem )
			failure = SHADOWMAP_ERR_SHADER_UNAVAILABLE;
		for ( size_t i = 0; !failure && i < ARRAYSIZE( names ); ++i )
		{
			const bool pixel = V_strstr( names[i], "ps51" ) != nullptr;
			if ( !NativeLogicalAvailable( *filesystem, names[i], pixel ) )
				failure = SHADOWMAP_ERR_SHADER_UNAVAILABLE;
		}
	}
	if ( error && errorBytes > 0 )
		V_strncpy( error, failure ? failure : "", errorBytes );
	return !failure;
}

DX12LightingStatus CLightingDX12::GetStatus( uint32 map, uint32 view, char *error, int errorBytes )
{
	Impl &s = *m_Impl;
	AUTO_LOCK( s.mutex );
	const uint32_t viewIndex = s.statuses.Find( s.Key( map, view ) );
	uint32_t index = viewIndex;
	if ( view && index == s.statuses.InvalidIndex() )
	{
		const uint32_t mapIndex = s.statuses.Find( s.Key( map, 0 ) );
		const char *failure = mapIndex != s.statuses.InvalidIndex() && s.statuses[mapIndex].state == DX12_LIGHTING_STATUS_FAILED ?
		    s.statuses[mapIndex].error.Get() :
		    SHADOWMAP_ERR_INVALID_METADATA;
		if ( error && errorBytes > 0 )
			V_strncpy( error, failure, errorBytes );
		return DX12_LIGHTING_STATUS_FAILED;
	}
	if ( view && !s.statuses[index].completed )
	{
		if ( error && errorBytes > 0 )
			error[0] = 0;
		return DX12_LIGHTING_STATUS_PENDING;
	}
	const uint32_t mapIndex = s.statuses.Find( s.Key( map, 0 ) );
	if ( mapIndex != s.statuses.InvalidIndex() && s.statuses[mapIndex].state == DX12_LIGHTING_STATUS_FAILED )
		index = mapIndex;
	if ( error && errorBytes > 0 )
		V_strncpy( error, index != s.statuses.InvalidIndex() ? s.statuses[index].error.Get() : "", errorBytes );
	const DX12LightingStatus result = index != s.statuses.InvalidIndex() ? s.statuses[index].state : DX12_LIGHTING_STATUS_PENDING;
	if ( view && viewIndex != s.statuses.InvalidIndex() && result != DX12_LIGHTING_STATUS_PENDING )
		s.statuses.RemoveAt( viewIndex );
	return result;
}

void CLightingDX12::SetReceiverFeatureGeneration( uint32 generation )
{
	m_Impl->receiverGeneration.store( generation, std::memory_order_relaxed );
}

uint32 CLightingDX12::ReceiverFeatureGeneration()
{
	return m_Impl->receiverGeneration.load( std::memory_order_relaxed );
}

void CLightingDX12::RejectUnsupportedLitShader( const char *name )
{
	char error[256];
	V_snprintf( error, sizeof( error ), "%s: %s", SHADOWMAP_ERR_SHADER_UNAVAILABLE, name ? name : "<unknown>" );
	if ( m_Impl->device && m_Impl->device->Highres().EnhancedMap() )
	{
		m_Impl->device->Highres().DisableMap( error );
		return;
	}
	const uint32 generation = ReceiverFeatureGeneration();
	if ( generation )
		m_Impl->Status( generation, 0, DX12_LIGHTING_STATUS_FAILED, error );
}

LightingPacketDX12 *CLightingDX12::Packet( int operation )
{
	AUTO_LOCK( m_Impl->mutex );
	LightingPacketDX12 *packet;
	if ( m_Impl->freePackets.Count() )
	{
		packet = m_Impl->freePackets.Tail();
		m_Impl->freePackets.RemoveMultipleFromTail( 1 );
		packet->references.store( 1 );
	}
	else
		packet = new LightingPacketDX12;
	packet->owner = this;
	packet->Clear();
	packet->operation = operation;
	return packet;
}

void CLightingDX12::Recycle( LightingPacketDX12 *packet )
{
	for ( ITexture *target : packet->leases )
		if ( target )
			target->Release();
	packet->Clear();
	AUTO_LOCK( m_Impl->mutex );
	m_Impl->freePackets.AddToTail( packet );
}

void CLightingDX12::Enqueue( LightingPacketDX12 *packet )
{
	if ( g_pMaterialSystem )
	{
		CMatRenderContextPtr context( g_pMaterialSystem );
		// Scope changes must follow the material command stream, even when this
		// thread temporarily owns the device. Drain buffered draws before the
		// marker; this is not a GPU wait or lifecycle quiescence operation.
		context->Flush( false );
		if ( ICallQueue *queue = context->GetCallQueue() )
		{
			// The queue takes over our reference; the replay releases it.
			queue->QueueFunctor( packet );
			return;
		}
	}

	( *packet )();
	packet->Release();
}

void CLightingDX12::PrepareMap( const DX12LightingMapDescV2 &map )
{
	Impl &s = *m_Impl;
	char error[256];
	s.Status( map.mapGeneration, 0, DX12_LIGHTING_STATUS_PENDING );
	if ( !ValidateMap( map, error, sizeof( error ) ) )
	{
		s.Status( map.mapGeneration, 0, DX12_LIGHTING_STATUS_FAILED, error );
		return;
	}
	AUTO_LOCK( s.mutex );
	ID3D12Device *device = s.device->NativeDevice();
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> nullTable;
	const bool success = SUCCEEDED( device->GetDeviceRemovedReason() ) && LightingNullTable( device, nullTable );
	uint32_t status = s.statuses.Find( s.Key( map.mapGeneration, 0 ) );
	if ( status == s.statuses.InvalidIndex() )
		status = s.statuses.Insert( s.Key( map.mapGeneration, 0 ) );
	if ( s.statuses[status].state == DX12_LIGHTING_STATUS_FAILED )
		return;
	if ( !success )
	{
		s.statuses[status].state = DX12_LIGHTING_STATUS_FAILED;
		s.statuses[status].error = SHADOWMAP_ERR_RESIDENCY;
		return;
	}
	if ( s.activeMap.load() != map.mapGeneration )
		s.ClearPropOrigins();
	// The map itself owns no GPU storage in ABI 7: records, slots and culling tables arrive per view.
	s.mapNullTable = nullTable;
	s.highresMap = map.nativeMapGeneration != 0;
	s.nativeMapGeneration = map.nativeMapGeneration;
	s.activeMap.store( map.mapGeneration );
	s.statuses[status].state = DX12_LIGHTING_STATUS_READY;
}

void CLightingDX12::RegisterStaticPropLightingOrigin( uint64 renderableToken, const float modelToWorld[12],
    const float lightingOrigin[3], const uint64 *meshTokens, uint32 meshCount )
{
	m_Impl->RegisterPropOrigin( renderableToken, modelToWorld, lightingOrigin, meshTokens, meshCount );
}

// Recording owner: the origin of the static prop this mesh draws at this pose, false when there is none.
bool CLightingDX12::StaticPropLightingOrigin( uint64 meshToken, const float modelToWorld[12], Vector &origin )
{
	if ( !r_dx12_prop_lighting_origin.GetBool() )
		return false;
	Impl &s = *m_Impl;
	const uint64 revision = s.propOriginRevision.load( std::memory_order_relaxed );
	uint32 bits[3];
	for ( int i = 0; i < 3; ++i )
	{
		const float value = modelToWorld[3 + i * 4] == 0.f ? 0.f : modelToWorld[3 + i * 4]; // either signed zero
		memcpy( &bits[i], &value, 4 );
	}
	Impl::PropOriginMemo &memo = s.propOriginMemos[Mix32HashFunctor()( uint32( meshToken >> 4 ) ^ bits[0] ^ bits[1] * 31u ^ bits[2] * 131u ) % s.propOriginMemos.size()];
	if ( memo.meshToken != meshToken || memo.revision != revision || memcmp( memo.pose, modelToWorld, sizeof( memo.pose ) ) )
	{
		memo.meshToken = meshToken;
		memo.revision = revision;
		memo.found = false;
		memcpy( memo.pose, modelToWorld, sizeof( memo.pose ) );
		AUTO_LOCK( s.mutex );
		const auto found = s.propOrigins.find( meshToken );
		if ( found != s.propOrigins.end() )
			for ( const auto &entry : found->second )
				if ( !memcmp( entry.pose, modelToWorld, sizeof( entry.pose ) ) )
				{
					memcpy( memo.origin, entry.origin, sizeof( memo.origin ) );
					memo.found = true;
					break;
				}
	}
	if ( memo.found )
		origin.Init( memo.origin[0], memo.origin[1], memo.origin[2] );
	return memo.found;
}

void CLightingDX12::BeginView( const DX12LightingViewPacketV2 &view )
{
	// Acceptance establishes Pending before queue replay; unknown/consumed IDs are not pending work.
	m_Impl->Status( view.mapGeneration, view.viewGeneration, DX12_LIGHTING_STATUS_PENDING );
	LightingPacketDX12 *packet = Packet( View );
	packet->view = view;
	const uint32 words = ( view.recordCount + 31 ) / 32;
	packet->tileWordCount = uint64( view.tileCount ) * words > UINT_MAX ? 0 : view.tileCount * words;
	packet->valid = view.recordCount <= DX12_LIGHT_MAX_VIEW_LIGHTS && view.shadowSlotCount < DX12_LIGHT_SLOT_NONE &&
	    view.tileCount <= INT_MAX / 2 && uint64( view.tileCount ) * words <= UINT_MAX &&
	    ( !view.recordCount || view.records ) && ( !view.shadowSlotCount || view.shadowSlots ) &&
	    ( !view.recordCount || view.zbins ) && ( !packet->tileWordCount || view.tileWords );
	if ( packet->valid )
	{
		packet->records.CopyArray( view.records, view.recordCount );
		packet->slots.CopyArray( view.shadowSlots, view.shadowSlotCount );
		packet->zbins.CopyArray( view.zbins, view.recordCount ? DX12_LIGHT_ZBIN_COUNT : 0 );
		packet->tileWords.CopyArray( view.tileWords, packet->tileWordCount );
		packet->leases.AddToTail( view.staticAtlasTarget );
		packet->leases.AddToTail( view.workPageTarget );
		packet->leases.AddToTail( view.cascadeAtlasTarget );
		packet->leases.AddToTail( view.staticSunTarget );
		for ( ITexture *target : packet->leases )
			if ( target )
				target->AddRef();
	}
	packet->view.records = packet->records.Base();
	packet->view.shadowSlots = packet->slots.Base();
	packet->view.zbins = packet->zbins.Base();
	packet->view.tileWords = packet->tileWords.Base();
	Enqueue( packet );
}

void CLightingDX12::EndView()
{
	Enqueue( Packet( EndScope ) );
}

void CLightingDX12::UnloadMap( uint32 generation )
{
	LightingPacketDX12 *packet = Packet( Unload );
	packet->map.mapGeneration = generation;
	Enqueue( packet );
}

void CLightingDX12::Execute( LightingPacketDX12 *packet )
{
	Impl &s = *m_Impl;
	if ( !s.device || !s.api || !s.device->CommandList() )
	{
		s.Fail( kPacketError, packet->operation == View ? packet->view.mapGeneration : packet->map.mapGeneration, packet->view.viewGeneration );
		return;
	}
	const uint64_t fence = s.device->NextFenceValue();
	if ( packet->operation == View )
	{
		// Profile on material-queue replay, not when the caller merely enqueues the view.
		s.device->BeginGpuReceiverView( packet->view.viewportWidth, packet->view.viewportHeight );
		Impl::ViewState *scope;
		if ( s.freeViews.Count() )
		{
			scope = s.freeViews.Tail();
			s.freeViews.RemoveMultipleFromTail( 1 );
			*scope = {};
		}
		else
			scope = new Impl::ViewState;
		scope->packet = packet;
		packet->AddRef();
		{
			AUTO_LOCK( s.mutex );
			scope->nullTable = s.mapNullTable;
		}
		s.views.AddToTail( scope );
		const DX12LightingViewPacketV2 &v = packet->view;
		const bool unshadowed = ( v.constants.cShadowView1[3] & DX12_SHADOW_VIEW_UNSHADOWED ) != 0;
		const bool deferred = ( v.constants.cShadowView1[3] & DX12_SHADOW_VIEW_DEFERRED ) != 0;
		if ( v.highresRoute )
			s.device->Highres().BeginView( v.nativeMapGeneration, v.styles );
		const uint32 words = ( v.recordCount + 31 ) / 32;
		float binsPerUnit;
		memcpy( &binsPerUnit, &v.constants.cSunIdentity[3], sizeof( binsPerUnit ) );
		const char *failure = nullptr;
		if ( !packet->valid || !v.viewGeneration || v.mapGeneration != s.activeMap || v.viewportWidth <= 0 || v.viewportHeight <= 0 ||
		    v.constants.cShadowView0[0] != v.mapGeneration || v.constants.cShadowView0[1] != v.viewGeneration ||
		    v.constants.cShadowView1[2] != v.recordCount || v.constants.cShadowView0[2] > DX12_SHADOW_FILTER_PCSS ||
		    v.constants.cShadowView0[3] > DX12_SHADOW_DEBUG_PCSS_RADIUS ||
		    uint64_t( v.constants.cShadowView1[0] ) * v.constants.cShadowView1[1] != v.tileCount ||
		    v.constants.cShadowView1[0] != ( uint32( v.viewportWidth ) + 15 ) / 16 ||
		    v.constants.cShadowView1[1] != ( uint32( v.viewportHeight ) + 15 ) / 16 ||
		    v.constants.cSunIdentity[2] != words || !ShadowMap_IsFiniteFloat( binsPerUnit ) || binsPerUnit <= 0.f )
			failure = kPacketError;
		if ( !failure && ( v.highresRoute != uint32( s.highresMap ) || v.nativeMapGeneration != s.nativeMapGeneration ) )
			failure = kPacketError;
		if ( !failure && unshadowed && ( v.staticAtlasTarget || v.workPageTarget || v.cascadeAtlasTarget || v.staticSunTarget || ( v.constants.cShadowView1[3] & ( DX12_SHADOW_VIEW_CSM_VALID | DX12_SHADOW_VIEW_STATIC_SUN_VALID ) ) ) )
			failure = kPacketError;
		if ( !failure && ( ( v.constants.cShadowView1[3] & DX12_SHADOW_VIEW_CSM_VALID ) && !v.cascadeAtlasTarget || ( v.constants.cShadowView1[3] & DX12_SHADOW_VIEW_STATIC_SUN_VALID ) && !v.staticSunTarget ) )
			failure = SHADOWMAP_ERR_RESIDENCY;
		const float *viewFloats = v.constants.cShadowViewport;
		for ( size_t i = 0; !failure && i < ( offsetof( DX12LightingViewConstantsV1, cCascadeRects ) - offsetof( DX12LightingViewConstantsV1, cShadowViewport ) ) / sizeof( float ); ++i )
			if ( !ShadowMap_IsFiniteFloat( viewFloats[i] ) )
				failure = kPacketError;
		const bool csmValid = ( v.constants.cShadowView1[3] & DX12_SHADOW_VIEW_CSM_VALID ) != 0;
		uint32 initializedCascades = 0;
		uint32 csmSlot = 0, csmExtent = 0;
		if ( !failure && ( csmValid || deferred ) )
		{
			for ( uint32 i = 0; !failure && i < DX12_SHADOW_CSM_CASCADES; ++i )
			{
				const uint32 *rect = v.constants.cCascadeRects[i];
				const float *depth = v.constants.cShadowDepthRecords[i];
				const bool emptyRect = ShadowValuesZero( rect, 4 );
				const bool emptyDepth = ShadowValuesZero( depth, 4 );
				const bool emptyMatrix = ShadowValuesZero( v.constants.cSunWorldToClip[i], 16 );
				// Wholly zero is an absent cascade: a deferred warm-up chart, or one no receiver of the view reaches.
				if ( emptyRect && emptyDepth && emptyMatrix )
					continue;
				if ( !csmSlot )
					csmSlot = rect[2];
				const uint32 atlas = csmSlot * 2;
				if ( !csmValid || !csmSlot || emptyMatrix || rect[2] != csmSlot || rect[3] ||
				    ( rect[0] != 0 && rect[0] != csmSlot ) || ( rect[1] != 0 && rect[1] != csmSlot ) ||
				    !RectFits( rect[0], rect[1], rect[2], rect[2], atlas, atlas ) ||
				    depth[1] <= depth[0] || depth[2] <= 0 || depth[3] < 0 || depth[3] > 1 )
					failure = kPacketError;
				else
				{
					++initializedCascades;
					csmExtent = MAX( csmExtent, MAX( rect[0], rect[1] ) + rect[2] );
				}
			}
			if ( !failure && csmValid && !initializedCascades )
				failure = kPacketError;
			// Cascade 0's contact layer occupies the lower-right tile, but is not
			// a cascade that the distance selector may visit independently.
			const float contactStart = v.constants.cSunBasisY[3];
			if ( !failure && contactStart != 0.f )
			{
				if ( !csmValid || contactStart <= 0.f || contactStart >= 1.f ||
				    !v.constants.cCascadeRects[0][2] || v.constants.cCascadeRects[DX12_SHADOW_CSM_CASCADES - 1][2] )
					failure = kPacketError;
				csmExtent = 2 * csmSlot;
			}
		}
		const bool staticSunValid = ( v.constants.cShadowView1[3] & DX12_SHADOW_VIEW_STATIC_SUN_VALID ) != 0;
		uint32 staticSize = 0;
		if ( !failure && ( staticSunValid || deferred ) )
		{
			const uint32 *rect = v.constants.cStaticSunRect;
			const float *depth = v.constants.cShadowDepthRecords[4];
			const bool emptyChart = ShadowValuesZero( rect, 4 ) && ShadowValuesZero( depth, 4 ) &&
			    ShadowValuesZero( v.constants.cStaticSunWorldToClip, 16 );
			if ( staticSunValid )
			{
				staticSize = rect[2];
				if ( emptyChart || ShadowValuesZero( v.constants.cStaticSunWorldToClip, 16 ) || rect[0] || rect[1] ||
				    !staticSize || rect[3] || depth[1] <= depth[0] || depth[2] <= 0 || depth[3] )
					failure = kPacketError;
			}
			else if ( !emptyChart )
				failure = kPacketError;
		}
		// The two shadow textures of the packet: a square chart atlas and a square work page, each power-of-two sided.
		for ( int i = 0; !failure && i < 2; ++i )
		{
			ITexture *target = packet->leases[i];
			if ( !target )
				continue; // a record that points at it fails below
			const int width = target->GetActualWidth(), height = target->GetActualHeight();
			if ( width != height || !PowerOfTwo( uint32( width ) ) || width > DX12_SHADOW_MAX_ATLAS_SIZE || height <= 0 )
				failure = kPacketError;
		}
		if ( !failure )
		{
			for ( int i = 2; i < 4; ++i )
			{
				ITexture *target = packet->leases[i];
				if ( !target )
					continue;
				const int width = target->GetActualWidth(), height = target->GetActualHeight();
				// The static sun chart may carry its sun-sky tile, a quarter of its side, in rows below it.
				const bool sizeValid = i == 2 ?
				    csmSlot && width == height && ( width == int( csmSlot ) || width == int( csmSlot * 2 ) ) && width >= int( csmExtent ) :
				    staticSize && width == int( staticSize ) && ( height == int( staticSize ) || height == int( staticSize + staticSize / 4 ) );
				if ( !sizeValid )
					failure = kPacketError;
			}
		}
		packet->slotTargets.SetCount( packet->slots.Count() );
		memset( packet->slotTargets.Base(), 0, packet->slotTargets.Count() );
		// Records are sorted by the view depth of the range sphere's nearest point, which is what makes a z-bin a
		// contiguous index range. A different order would silently drop lights.
		float previousNear = -FLT_MAX;
		for ( int i = 0; !failure && i < packet->records.Count(); ++i )
		{
			const DX12LightRecordV1 &record = packet->records[i];
			const float *values = &record.origin[0];
			for ( size_t f = 0; f < sizeof( record ) / sizeof( float ) - 1; ++f )
				if ( !ShadowMap_IsFiniteFloat( values[f] ) )
					failure = kPacketError;
			const bool point = record.outerConeCos == float( DX12_LIGHT_POINT_OUTER_CONE );
			// Enhanced previews retain the highres route; only ordinary previews use the direct-only flag.
			const bool directional = record.cullRadius == 0.f &&
				( v.highresRoute || ( v.constants.cShadowView1[3] & DX12_SHADOW_VIEW_EDITOR_PREVIEW ) );
			if ( failure || ( !directional && !( record.cullRadius > 0.f ) ) || !( record.capDist > 0.f ) ||
			    record.exponent < 0.f ||
			    ( !point && ( record.outerConeCos < -1.f || record.outerConeCos > 1.f || record.innerConeCos < record.outerConeCos || record.innerConeCos > 1.f ) ) )
			{
				failure = kPacketError;
				break;
			}
			float nearDepth = -FLT_MAX;
			if ( !directional )
			{
				nearDepth = -record.cullRadius;
				for ( int axis = 0; axis < 3; ++axis )
					nearDepth += ( record.origin[axis] - v.constants.cEyePosition[axis] ) *
						v.constants.cViewForward[axis];
			}
			if ( i && nearDepth < previousNear - 0.01f * MAX( 1.f, fabsf( previousNear ) ) )
			{
				failure = kPacketError;
				break;
			}
			previousNear = nearDepth;
			const uint32 staticSlot = record.slots & DX12_LIGHT_SLOT_STATIC_MASK;
			const uint32 overlaySlot = ( record.slots >> DX12_LIGHT_SLOT_OVERLAY_SHIFT ) & DX12_LIGHT_SLOT_STATIC_MASK;
			const uint32 unknown = record.slots & ~( DX12_LIGHT_SLOT_STATIC_MASK |
			    ( DX12_LIGHT_SLOT_STATIC_MASK << DX12_LIGHT_SLOT_OVERLAY_SHIFT ) | DX12_LIGHT_SLOT_CUBE |
			    DX12_LIGHT_SLOT_VOLUMETRIC | DX12_LIGHT_SLOT_VOLUMETRIC_BEAM | DX12_LIGHT_SLOT_PROJECTED );
			if ( directional && ( !point || staticSlot != DX12_LIGHT_SLOT_NONE || overlaySlot != DX12_LIGHT_SLOT_NONE ||
			    ( record.slots & ( DX12_LIGHT_SLOT_CUBE | DX12_LIGHT_SLOT_PROJECTED | DX12_LIGHT_SLOT_VOLUMETRIC_BEAM ) ) ) )
				failure = kPacketError;
			if ( ( record.slots & DX12_LIGHT_SLOT_PROJECTED ) && ( staticSlot != DX12_LIGHT_SLOT_NONE ||
			    ( record.slots & ( DX12_LIGHT_SLOT_CUBE | DX12_LIGHT_SLOT_VOLUMETRIC_BEAM ) ) ||
			    record.fadeStart < 0 || record.fadeStart >= DX12_PBR_MAX_PROJECTED_LIGHTS ||
			    record.fadeStart != floorf( record.fadeStart ) ) )
			{
				failure = kPacketError;
				break;
			}
			const uint32 faces = ( record.slots & DX12_LIGHT_SLOT_CUBE ) ? DX12_SHADOW_MAX_FACES : 1;
			if ( unknown || ( staticSlot != DX12_LIGHT_SLOT_NONE && uint64( staticSlot ) + faces > uint64( packet->slots.Count() ) ) ||
			    ( overlaySlot != DX12_LIGHT_SLOT_NONE && uint64( overlaySlot ) + faces > uint64( packet->slots.Count() ) ) )
			{
				failure = kPacketError;
				break;
			}
			for ( uint32 face = 0; face < faces; ++face )
			{
				if ( staticSlot != DX12_LIGHT_SLOT_NONE )
					packet->slotTargets[staticSlot + face] |= 1;
				if ( overlaySlot != DX12_LIGHT_SLOT_NONE )
					packet->slotTargets[overlaySlot + face] |= 2;
			}
		}
		for ( int i = 0; !failure && i < packet->slots.Count(); ++i )
		{
			const DX12ShadowSlotV1 &slot = packet->slots[i];
			const float *floats = slot.worldToClip;
			for ( int f = 0; f < 16; ++f )
				if ( !ShadowMap_IsFiniteFloat( floats[f] ) )
					failure = kPacketError;
			const bool validSize = slot.rect[2] == DX12_SHADOW_MEDIUM_SLOT_SIZE || PowerOfTwo( slot.rect[2] );
			if ( failure || ShadowValuesZero( floats, 16 ) || !validSize || !slot.rect[2] || slot.rect[3] ||
			    !ShadowMap_IsFiniteFloat( slot.depthNear ) || !ShadowMap_IsFiniteFloat( slot.depthFar ) ||
			    !( slot.depthFar > slot.depthNear ) || !( slot.planeToTexel > 0.f ) || slot.weight < 0.f || slot.weight > 1.f )
			{
				failure = kPacketError;
				break;
			}
			// A chart must fit the texture its records point at, including non-power-of-two Medium tiles.
			const uint8 targets = packet->slotTargets[i];
			if ( !targets && ( slot.rect[2] < DX12_SHADOW_STATIC_SLOT_MIN || slot.rect[2] > DX12_SHADOW_STATIC_SLOT_MAX ) )
				failure = kPacketError;
			for ( int t = 0; !failure && t < 2; ++t )
			{
				if ( !( targets & ( 1u << t ) ) )
					continue;
				ITexture *target = packet->leases[t];
				if ( !target )
				{
					failure = SHADOWMAP_ERR_RESIDENCY;
					break;
				}
				const uint32 side = uint32( target->GetActualWidth() );
				const uint32 largest = t == 0 ? uint32( DX12_SHADOW_STATIC_SLOT_MAX ) : side;
				if ( slot.rect[2] < uint32( DX12_SHADOW_STATIC_SLOT_MIN ) || slot.rect[2] > largest ||
				    !RectFits( int( slot.rect[0] ), int( slot.rect[1] ), int( slot.rect[2] ), int( slot.rect[2] ), int( side ), int( side ) ) )
					failure = kPacketError;
			}
		}
		// Z-bins: first | last << 16 inclusive record indices, empty holding DX12_LIGHT_ZBIN_EMPTY.
		for ( uint32 i = 0; !failure && i < uint32( packet->zbins.Count() ); ++i )
		{
			const uint32 first = packet->zbins[i] & 0xffffu, last = packet->zbins[i] >> 16;
			const bool empty = first == ( DX12_LIGHT_ZBIN_EMPTY & 0xffffu );
			if ( ( empty && last != ( DX12_LIGHT_ZBIN_EMPTY >> 16 ) ) || ( !empty && ( first > last || last >= v.recordCount ) ) )
				failure = kPacketError;
		}
		if ( !failure )
		{
			packet->atlasViews.SetCount( 4 );
			for ( int i = 0; i < 4; ++i )
			{
				auto &resolved = packet->atlasViews[i];
				ITexture *target = packet->leases[i];
				if ( target && !s.api->m_pMaterialHost->ResolveTextureView( target, {}, false, resolved ) )
				{
					failure = SHADOWMAP_ERR_RESIDENCY;
					break;
				}
			}
		}
		if ( failure )
		{
			s.FailView( failure, v.mapGeneration, v.viewGeneration );
			scope->neutralized = true;
		}
		else
		{
			CPipelineCacheDX12::BindingInputDX12 input( s.api->m_Pipeline.NullShaderResourceView() );
			input.retireFence = fence;
			PrepareReceiverDraw( true, input, false );
		}
		return;
	}
	if ( packet->operation == EndScope )
	{
		if ( !s.views.Count() )
		{
			s.Fail( kPacketError );
			return;
		}
		Impl::ViewState *scope = s.views.Tail();
		const uint32 map = scope->packet->view.mapGeneration;
		const uint32 view = scope->packet->view.viewGeneration;
		if ( scope->packet->view.highresRoute )
			s.device->Highres().EndView();
		s.views.RemoveMultipleFromTail( 1 );
		scope->packet->Release();
		scope->packet = nullptr;
		scope->nullTable.Reset();
		s.freeViews.AddToTail( scope );
		s.api->m_Pipeline.InvalidateGraphicsBindings();
		s.Status( map, view, DX12_LIGHTING_STATUS_READY );
		{
			AUTO_LOCK( s.mutex );
			const uint32_t status = s.statuses.Find( s.Key( map, view ) );
			s.statuses[status].completed = true;
		}
		s.device->EndGpuReceiverView();
		return;
	}
	if ( packet->operation == Unload )
	{
		s.api->ClearStudioCasters();
		const uint32 map = packet->map.mapGeneration;
		AUTO_LOCK( s.mutex );
		if ( s.activeMap == map )
		{
			s.activeMap = 0;
			s.highresMap = false;
			s.nativeMapGeneration = 0;
			s.ClearPropOrigins();
		}
	}
}

bool CLightingDX12::PresentationBlocked()
{
	// Client rejection handles the enhanced route; never latch its errors into old Present.
	if ( m_Impl->device && m_Impl->device->Highres().EnhancedMap() )
		return false;
	const uint32 generation = ReceiverFeatureGeneration();
	const uint32 active = m_Impl->activeMap.load();
	return ( generation && m_Impl->Failed( generation ) ) || ( active && m_Impl->Failed( active ) );
}

void CLightingDX12::FailRecording( const char *error )
{
	m_Impl->Fail( error );
}

void CLightingDX12::GetSunVisibilityStats( uint32, DX12LightingSunVisibilityStats &stats )
{
	// ABI 7 has no per-face sun receiver mapping: faces take their baked scalar directly from the lightmap asset.
	stats = {};
}

// Space-2 tables, view constants and structured buffers of one view state, rebuilt per recording fence / heap
// generation. A caller binding further tables with this one reserved them all beforehand.
bool CLightingDX12::PrepareViewTables( LightingViewStateDX12 &scope, bool cheapAuxiliary, CPipelineCacheDX12::BindingInputDX12 &input )
{
	Impl &s = *m_Impl;
	const DX12LightingViewPacketV2 &view = scope.packet->view;
	CPipelineCacheDX12 &pipeline = s.api->m_Pipeline;
	const uint64_t fence = s.device->NextFenceValue();
	const uint64_t heapGeneration = pipeline.ResourceHeapGeneration();
	ID3D12Device *device = s.device->NativeDevice();
	const UINT stride = device->GetDescriptorHandleIncrementSize( D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV );
	if ( scope.fence != fence || scope.heap != heapGeneration || scope.cheapAuxiliary != cheapAuxiliary )
	{
		scope.cheapAuxiliary = cheapAuxiliary;
		scope.table = pipeline.AllocateTransientResources( DX12_LIGHTING_V7_TABLE_COUNT, fence );
		if ( scope.table.count != DX12_LIGHTING_V7_TABLE_COUNT )
		{
			s.Fail( SHADOWMAP_ERR_RESIDENCY );
			return false;
		}
		DX12LightingViewConstantsV1 viewConstants = view.constants;
		if ( cheapAuxiliary )
			viewConstants.cShadowView1[3] |= DX12_SHADOW_VIEW_UNSHADOWED;
		if ( !pipeline.UploadTransient( &viewConstants, sizeof( viewConstants ), 768, 256, fence, scope.constants ) )
		{
			s.Fail( SHADOWMAP_ERR_RESIDENCY );
			return false;
		}
		if ( scope.fence != fence )
		{
			const uint32 counts[4] = { uint32( scope.packet->records.Count() ), uint32( scope.packet->slots.Count() ),
			    uint32( scope.packet->zbins.Count() ), scope.packet->tileWordCount };
			const uint32 sizes[4] = { sizeof( DX12LightRecordV1 ), sizeof( DX12ShadowSlotV1 ), sizeof( uint32 ), sizeof( uint32 ) };
			const void *data[4] = { scope.packet->records.Base(), scope.packet->slots.Base(), scope.packet->zbins.Base(), scope.packet->tileWords.Base() };
			for ( UINT i = 0; i < 4; ++i )
			{
				scope.structured[i] = nullptr;
				scope.structuredOffsets[i] = 0;
				if ( counts[i] && !pipeline.UploadStructured( data[i], size_t( counts[i] ) * sizes[i], sizes[i], fence, &scope.structured[i], &scope.structuredOffsets[i] ) )
				{
					s.Fail( SHADOWMAP_ERR_RESIDENCY );
					return false;
				}
			}
		}
		const Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> &nullTable = scope.nullTable;
		if ( !nullTable )
		{
			s.Fail( SHADOWMAP_ERR_RESIDENCY );
			return false;
		}
		device->CopyDescriptorsSimple( DX12_LIGHTING_V7_TABLE_COUNT, scope.table.cpu,
		    nullTable->GetCPUDescriptorHandleForHeapStart(), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV );
		if ( !cheapAuxiliary )
		{
			for ( int i = 0; i < scope.packet->atlasViews.Count(); ++i )
			{
				const auto &texture = scope.packet->atlasViews[i];
				if ( !texture.resource )
					continue;
				pipeline.RetainExternalResource( texture.resource, fence );
				device->CreateShaderResourceView( texture.resource, &texture.srv, Offset( scope.table.cpu, DX12_LIGHTING_V7_T_STATIC_ATLAS + i, stride ) );
			}
		}
		for ( UINT i = 0; i < 4; ++i )
		{
			const uint32 count = i == 0 ? uint32( scope.packet->records.Count() ) : i == 1 ? uint32( scope.packet->slots.Count() ) :
			    i == 2                                                                     ? uint32( scope.packet->zbins.Count() ) :
			                                                                                 scope.packet->tileWordCount;
			const uint32 size = i == 0 ? sizeof( DX12LightRecordV1 ) : i == 1 ? sizeof( DX12ShadowSlotV1 ) :
			                                                                    sizeof( uint32 );
			D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
			srv.Format = DXGI_FORMAT_UNKNOWN;
			srv.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
			srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
			srv.Buffer.FirstElement = uint32( scope.structuredOffsets[i] / size );
			srv.Buffer.NumElements = MAX( 1u, count );
			srv.Buffer.StructureByteStride = size;
			device->CreateShaderResourceView( scope.structured[i], &srv, Offset( scope.table.cpu, DX12_LIGHTING_V7_T_RECORDS + i, stride ) );
		}
		scope.fence = fence;
		scope.heap = scope.table.generation;
	}
	// Returning to a parent whose depth was used in an intervening pass requires transitions, but not descriptor copies.
	if ( !cheapAuxiliary )
		for ( const auto &texture : scope.packet->atlasViews )
			if ( texture.resource )
				CResourceStateRefDX12( texture.resource, texture.firstSubresource, *texture.states ).Transition( *s.device->CommandList(), texture.readState );
	input.lightingViewTable = scope.table;
	input.lightingViewConstants = scope.constants;
	return true;
}

// The space-2 table and constants of the current lighting view, or of the neutral state outside one: everything a
// receiver draw binds, and all that a compute dispatch reads.
bool CLightingDX12::PrepareViewDraw( CPipelineCacheDX12::BindingInputDX12 &input, bool cheapAuxiliary )
{
	Impl &s = *m_Impl;
	Impl::ViewState &scope = s.Scope() ? *s.Scope() : s.neutral;
	if ( &scope == &s.neutral && !scope.nullTable )
	{
		if ( !LightingNullTable( s.device->NativeDevice(), scope.nullTable ) )
		{
			s.Fail( SHADOWMAP_ERR_RESIDENCY );
			return false;
		}
	}
	const DX12LightingViewPacketV2 &view = scope.packet->view;
	if ( &scope != &s.neutral && s.Failed( view.mapGeneration, view.viewGeneration ) )
		return false;
	if ( !PrepareViewTables( scope, cheapAuxiliary, input ) )
		return false;
	return !s.highresMap || !s.device->Highres().Rejected();
}

bool CLightingDX12::PrepareReceiverDraw( bool lightingAbi, CPipelineCacheDX12::BindingInputDX12 &input, bool cheapAuxiliary )
{
	input.lightingAbi = lightingAbi;
	if ( !lightingAbi )
		return true;
	return PrepareViewDraw( input, cheapAuxiliary );
}
} // namespace shaderapidx12
