// Publish immutable draws and ordered changes to the material call queue.
#include "studio_internal.h"

#include "materialsystem/imesh.h"
#include "materialsystem/itexture.h"
#include "tier1/callqueue.h"
#include "winlite.h"

#include <new>

namespace studio
{
namespace
{
constexpr float kZeroFlexWeights[MAXSTUDIOFLEXDESC]{};

constexpr size_t kPacketAlignment = 32;
constexpr size_t kStudioSlabBytes = 1u << 20;
constexpr size_t kStudioReserveBytes = 64u << 20;
constexpr size_t kCommitAlignment = 64u << 10;

struct CStudioSlab
{
	CStudioSlab *m_pNext;
	size_t m_Capacity;
	CInterlockedInt m_Live{ 0 };
};

constexpr size_t kSlabHeaderBytes = ( sizeof( CStudioSlab ) + kPacketAlignment - 1 ) & ~( kPacketAlignment - 1 );

// Only the producer selects slabs and writes packets. Queue consumers only release slab pins.
// The material system still owns caller-locked bone/flex spans, not studio's command overhead.
class CStudioPacketPool
{
public:
	void Init() { Reserve( kStudioReserveBytes ); }

	void Shutdown()
	{
		for ( auto *pSlab = m_pSlabs; pSlab; pSlab = pSlab->m_pNext )
			Assert( !pSlab->m_Live );
		while ( m_pRegion )
		{
			auto *pRegion = m_pRegion;
			m_pRegion = pRegion->m_pPrevious;
			VirtualFree( pRegion, 0, MEM_RELEASE );
		}
		m_pSlabs = m_pCurrent = nullptr;
	}

	byte *Alloc( size_t bytes, CStudioSlab *&pSlab )
	{
		bytes = AlignValue( bytes, kPacketAlignment );
		if ( !m_pCurrent || m_pCurrent->m_Capacity - m_Used < bytes )
		{
			pSlab = m_pSlabs;
			while ( pSlab && ( pSlab->m_Capacity < bytes || !pSlab->m_Live.AssignIf( 0, 1 ) ) )
				pSlab = pSlab->m_pNext;
			if ( !pSlab )
			{
				pSlab = CommitSlab( bytes );
				++pSlab->m_Live;
			}
			m_pCurrent = pSlab;
			m_Used = 0;
		}
		else
		{
			pSlab = m_pCurrent;
			++pSlab->m_Live;
		}

		byte *pData = reinterpret_cast<byte *>( pSlab ) + kSlabHeaderBytes + m_Used;
		m_Used += bytes;
		return pData;
	}

private:
	struct CRegion
	{
		CRegion *m_pPrevious;
		size_t m_Used, m_Capacity;
	};

	void Reserve( size_t bytes )
	{
		void *pBase = VirtualAlloc( nullptr, bytes, MEM_RESERVE, PAGE_NOACCESS );
		if ( !pBase || !VirtualAlloc( pBase, kCommitAlignment, MEM_COMMIT, PAGE_READWRITE ) )
			Error( "Studio: could not reserve packet storage\n" );
		m_pRegion = new ( pBase ) CRegion{ m_pRegion, kCommitAlignment, bytes };
	}

	CStudioSlab *CommitSlab( size_t bytes )
	{
		const size_t size = Max( kStudioSlabBytes, AlignValue( kSlabHeaderBytes + bytes, kCommitAlignment ) );
		if ( m_pRegion->m_Capacity - m_pRegion->m_Used < size )
			Reserve( Max( kStudioReserveBytes, size + kCommitAlignment ) );
		byte *pBase = reinterpret_cast<byte *>( m_pRegion ) + m_pRegion->m_Used;
		if ( !VirtualAlloc( pBase, size, MEM_COMMIT, PAGE_READWRITE ) )
			Error( "Studio: could not commit packet storage\n" );
		m_pRegion->m_Used += size;
		m_pSlabs = new ( pBase ) CStudioSlab{ m_pSlabs, size - kSlabHeaderBytes };
		return m_pSlabs;
	}

	CRegion *m_pRegion = nullptr;
	CStudioSlab *m_pSlabs = nullptr;
	CStudioSlab *m_pCurrent = nullptr;
	size_t m_Used = 0;
};

CStudioPacketPool s_PacketPool;

template <typename T>
void Retain( T *p )
{
	if ( p )
		p->AddRef();
}

template <typename T>
void Release( T *p )
{
	if ( p )
		p->Release();
}

void ReleaseDecal( CStudioDecalHandle *pHandle )
{
	if ( pHandle && --pHandle->m_Refs == 0 )
	{
		DestroyDecalStorage( pHandle->m_pList );
		ReleaseModel( *pHandle->m_pModel );
		delete pHandle;
	}
}

void RetainShadow( const CStudioShadow &shadow )
{
	Retain( shadow.m_pMaterial );
	Retain( shadow.m_pDepthTexture );
	if ( shadow.m_IsFlashlight )
		Retain( shadow.m_Flashlight.m_pSpotlightTexture );
}

void ReleaseShadow( const CStudioShadow &shadow )
{
	if ( shadow.m_IsFlashlight )
		Release( shadow.m_Flashlight.m_pSpotlightTexture );
	Release( shadow.m_pDepthTexture );
	Release( shadow.m_pMaterial );
}

// Only queued packets need a releasable functor. The queue may execute it or just release it.
template <typename T>
class CStudioFunctor final : public CFunctor
{
public:
	template <typename U>
	CStudioFunctor( CStudioSlab &slab, const U &data ) : m_Slab( slab ), m_Data( data )
	{
	}

	int AddRef() override { return ++m_Refs; }

	int Release() override
	{
		const int refs = --m_Refs;
		if ( !refs )
		{
			auto &slab = m_Slab;
			this->~CStudioFunctor();
			--slab.m_Live;
		}
		return refs;
	}

	void operator()() override
	{
		CMatRenderContextPtr ctx( &Materials() );
		Assert( !ctx->GetCallQueue() );
		m_Data.Replay( *ctx );
	}

private:
	CInterlockedInt m_Refs{ 1 };
	CStudioSlab &m_Slab;
	T m_Data;
};

struct CDrawCommand
{
	explicit CDrawCommand( const CStudioPacket &draw ) : m_Draw( draw )
	{
		AddModelRef( *m_Draw.m_List.m_pModel );
		for ( int i = 0; i < m_Draw.m_InstanceCount; ++i )
		{
			if ( CStudioDecalHandle *pDecals = InstanceDecals( m_Draw, i ) )
				++pDecals->m_Refs;
			Retain( InstanceCubemap( m_Draw, i ) );
		}
		Retain( m_Draw.m_State.m_pForcedMaterial );
		if ( m_Draw.m_pProjection )
			Retain( m_Draw.m_pProjection->m_pMaterial );
	}

	~CDrawCommand()
	{
		if ( m_Draw.m_pProjection )
			Release( m_Draw.m_pProjection->m_pMaterial );
		Release( m_Draw.m_State.m_pForcedMaterial );
		for ( int i = 0; i < m_Draw.m_InstanceCount; ++i )
		{
			Release( InstanceCubemap( m_Draw, i ) );
			ReleaseDecal( InstanceDecals( m_Draw, i ) );
		}
		ReleaseModel( *m_Draw.m_List.m_pModel );
	}

	void Replay( IMatRenderContext &ctx ) const { ReplayDraw( ctx, m_Draw ); }

private:
	const CStudioPacket m_Draw;
};

struct CFrameCommand
{
	bool m_Begin;

	void Replay( IMatRenderContext &ctx ) const { ReplayStudioFrame( ctx, m_Begin ); }
};

struct CShadowCommand
{
	explicit CShadowCommand( const CStudioShadow &shadow ) : m_Shadow( shadow ) { RetainShadow( m_Shadow ); }

	CShadowCommand( const CShadowCommand &other ) : CShadowCommand( other.m_Shadow ) {}

	~CShadowCommand() { ReleaseShadow( m_Shadow ); }

	void Replay( IMatRenderContext &ctx ) const { ReplayStudioShadow( ctx, m_Shadow ); }

	CStudioShadow m_Shadow;
};

struct CClearShadowsCommand
{
	void Replay( IMatRenderContext &ctx ) const { ClearStudioShadows( ctx ); }
};

struct CRetireModelCommand
{
	// Takes the registry's reference, including if the command is discarded without replay.
	explicit CRetireModelCommand( const CPreparedModel &model ) : m_Model( model ) {}

	CRetireModelCommand( const CRetireModelCommand & ) = delete;

	~CRetireModelCommand() { ReleaseModel( m_Model ); }

	void Replay( IMatRenderContext &ctx ) const { ctx.Flush( false ); }

	const CPreparedModel &m_Model;
};

struct CDestroyDecalsCommand
{
	explicit CDestroyDecalsCommand( CStudioDecalHandle &handle ) : m_Handle( handle ) { ++handle.m_Refs; }

	CDestroyDecalsCommand( const CDestroyDecalsCommand &other ) : CDestroyDecalsCommand( other.m_Handle ) {}

	~CDestroyDecalsCommand() { ReleaseDecal( &m_Handle ); }

	void Replay( IMatRenderContext & ) const {} // Final release is the ordered operation, including on discard.

	CStudioDecalHandle &m_Handle;
};

// Align each span relative to the aligned packet base.
template <typename T>
size_t Reserve( size_t &size, size_t count = 1 )
{
	size = ( size + alignof( T ) - 1 ) & ~( alignof( T ) - 1 );
	const size_t offset = size;
	size += count * sizeof( T );
	return offset;
}

class CPacketStorage
{
public:
	explicit CPacketStorage( size_t size )
	{
		if ( size )
			m_pStorage = s_PacketPool.Alloc( size, m_pSlab );
	}

	~CPacketStorage()
	{
		if ( m_pSlab )
			--m_pSlab->m_Live;
	}

	CPacketStorage( const CPacketStorage & ) = delete;
	CPacketStorage &operator=( const CPacketStorage & ) = delete;

	template <typename T, typename U>
	void Enqueue( ICallQueue &queue, const U &data )
	{
		auto *pCommand = new ( m_pStorage ) CStudioFunctor<T>( *m_pSlab, data );
		m_pSlab = nullptr; // The queue retains the slab pin until replay or discard.
		queue.QueueFunctor( pCommand ); // The queue owns the reference; replay or discard releases it.
	}

	template <typename T>
	T *At( size_t offset ) const
	{
		return reinterpret_cast<T *>( m_pStorage + offset );
	}

private:
	CStudioSlab *m_pSlab = nullptr;
	byte *m_pStorage = nullptr;
};

template <typename T>
void SubmitCommand( const T &data )
{
	CMatRenderContextPtr ctx( &Materials() );
	if ( ICallQueue *pQueue = ctx->GetCallQueue() )
	{
		ctx->Flush( false );
		CPacketStorage storage( sizeof( CStudioFunctor<T> ) );
		storage.Enqueue<T>( *pQueue, data );
	}
	else
		data.Replay( *ctx );
}

// The SDK color cache protects the non-refcounted mesh through its ordered draw/unlock boundary.
// Only the per-group descriptors and lightmap references need to be retained here.
void CopyColors( const CPreparedList &list, CStudioColorMesh *pOut, const ColorMeshInfo_t *pSource )
{
	const auto &model = *list.m_pModel;
	V_memset( pOut, 0, sizeof( *pOut ) * model.m_ColorMeshCount );
	if ( !pSource )
		return;
	for ( int i = 0; i < model.m_BodyParts.Count(); ++i )
	{
		const auto range = list.Strips( i );
		int copied = -1;
		for ( int s = range.m_First; s < range.m_First + range.m_Count; ++s )
		{
			const int id = model.m_Strips[s].m_ColorMeshID;
			if ( id >= 0 && id != copied )
			{
				const ColorMeshInfo_t &color = pSource[id];
				pOut[id] = { color.m_pMesh, color.m_nVertOffsetInBytes, color.m_nNumVerts };
				copied = id;
			}
		}
	}
}

// Copies the caller's per-instance records and pose rows into packet storage. Lighting and decal pointers
// inside a record stay borrowed for the lifetime of a queued draw, as in 2019.
template <typename TSource, typename TConvert>
void SubmitArray( IMatRenderContext &ctx, CStudioPacket &draw, const TSource *pSource, int stride, TConvert convert )
{
	ICallQueue *pQueue = ctx.GetCallQueue();
	Assert( !pQueue || !draw.m_pImmediateProxyData );
	CMatRenderDataReference immediateReference;
	if ( !pQueue )
		immediateReference.Lock( &ctx );

	const auto &model = *draw.m_List.m_pModel;
	const int count = draw.m_InstanceCount;
	const int flexBytes = draw.m_FlexCount * static_cast<int>( sizeof( float ) );
	const int colorCount = model.m_ColorMeshCount ? model.m_ColorMeshCount * count : 0;

	size_t size = pQueue ? sizeof( CStudioFunctor<CDrawCommand> ) : 0;
	const size_t records = Reserve<CStudioInstance>( size, size_t( count ) );
	const size_t bones = Reserve<matrix3x4_t>( size, size_t( draw.m_BoneCount ) * count );
	const size_t flex = flexBytes ? Reserve<float>( size, size_t( draw.m_FlexCount ) * count ) : 0;
	const size_t delayed = flexBytes ? Reserve<float>( size, size_t( draw.m_FlexCount ) * count ) : 0;
	const size_t colors = colorCount ? Reserve<CStudioColorMesh>( size, colorCount ) : 0;

	if ( pQueue )
		ctx.Flush( false );
	CPacketStorage storage( size );
	auto *pRecords = storage.At<CStudioInstance>( records );
	auto *pPoses = storage.At<matrix3x4_t>( bones );
	auto *pFlex = flexBytes ? storage.At<float>( flex ) : nullptr;
	auto *pDelayed = flexBytes ? storage.At<float>( delayed ) : nullptr;
	auto *pColors = colorCount ? storage.At<CStudioColorMesh>( colors ) : nullptr;
	const int poseBytes = draw.m_BoneCount * static_cast<int>( sizeof( matrix3x4_t ) );
	for ( int i = 0; i < count; ++i )
	{
		pRecords[i] = convert( pSource, stride, i );
		V_memcpy( pPoses + i * draw.m_BoneCount, pRecords[i].m_pPose, poseBytes );
		pRecords[i].m_pPose = pPoses + i * draw.m_BoneCount;
		if ( flexBytes )
		{
			float *pRow = pFlex + i * draw.m_FlexCount;
			float *pLate = pDelayed + i * draw.m_FlexCount;
			if ( pRecords[i].m_pFlexWeights )
				V_memcpy( pRow, pRecords[i].m_pFlexWeights, flexBytes );
			else
				V_memset( pRow, 0, flexBytes );
			if ( pRecords[i].m_pFlexDelayedWeights && pRecords[i].m_pFlexDelayedWeights != pRecords[i].m_pFlexWeights )
				V_memcpy( pLate, pRecords[i].m_pFlexDelayedWeights, flexBytes );
			else
				V_memcpy( pLate, pRow, flexBytes );
			pRecords[i].m_pFlexWeights = pRow;
			pRecords[i].m_pFlexDelayedWeights = pLate;
		}
		if ( colorCount )
			CopyColors( draw.m_List, pColors + i * model.m_ColorMeshCount, pRecords[i].m_pColors );
	}
	draw.m_pInstanceData = pRecords;
	draw.m_pBones = pPoses;
	draw.m_pFlexWeights = pFlex;
	draw.m_pFlexDelayedWeights = pDelayed;
	draw.m_pColors = pColors;
	if ( pQueue )
		storage.Enqueue<CDrawCommand>( *pQueue, draw );
	else
		ReplayDraw( ctx, draw );
}
} // namespace

void InitStudioQueue()
{
	s_PacketPool.Init();
}

void ShutdownStudioQueue()
{
	s_PacketPool.Shutdown();
}

void AddModelRef( const CPreparedModel &model )
{
	++model.m_Refs;
}

void ReleaseModel( const CPreparedModel &model )
{
	if ( --model.m_Refs == 0 )
		delete &model;
}

void RetireModel( CPreparedModel &model )
{
	CMatRenderContextPtr ctx( &Materials() );
	if ( ICallQueue *pQueue = ctx->GetCallQueue() )
	{
		ctx->Flush( false );
		CPacketStorage storage( sizeof( CStudioFunctor<CRetireModelCommand> ) );
		storage.Enqueue<CRetireModelCommand>( *pQueue, model );
	}
	else
	{
		CRetireModelCommand retire( model );
		retire.Replay( *ctx );
	}
}

void SubmitDraw( const CStudioPacket &packet )
{
	CMatRenderContextPtr ctx( &Materials() );
	CStudioPacket draw = packet;
	SubmitDraw( *ctx, draw, nullptr );
}

void SubmitDraw( IMatRenderContext &ctx, CStudioPacket &draw, const ColorMeshInfo_t *pColors )
{
	ICallQueue *pQueue = ctx.GetCallQueue();
	Assert( !pQueue || !draw.m_pImmediateProxyData );
	Assert( !draw.m_pInstanceData );
	CMatRenderDataReference immediateReference;
	if ( !pQueue )
		immediateReference.Lock( &ctx );
	const bool copyBones = pQueue && !ctx.IsRenderData( draw.m_pBones );
	const bool copyFlex = pQueue && draw.m_pFlexWeights && !ctx.IsRenderData( draw.m_pFlexWeights );
	const bool aliasDelayed = !draw.m_pFlexDelayedWeights || draw.m_pFlexDelayedWeights == draw.m_pFlexWeights;
	const bool copyDelayed = pQueue && !aliasDelayed && !ctx.IsRenderData( draw.m_pFlexDelayedWeights );
	const int colorCount = pColors ? draw.m_List.m_pModel->m_ColorMeshCount : 0;

	size_t size = pQueue ? sizeof( CStudioFunctor<CDrawCommand> ) : 0;
	const size_t bones = copyBones ? Reserve<matrix3x4_t>( size, size_t( draw.m_BoneCount ) ) : 0;
	const size_t flex = copyFlex ? Reserve<float>( size, draw.m_FlexCount ) : 0;
	const size_t delayed = copyDelayed ? Reserve<float>( size, draw.m_FlexCount ) : 0;
	const size_t colors = colorCount ? Reserve<CStudioColorMesh>( size, colorCount ) : 0;
	const size_t projection = pQueue && draw.m_pProjection ? Reserve<CStudioDecalProjection>( size ) : 0;

	if ( pQueue )
		ctx.Flush( false );
	CPacketStorage storage( size );
	if ( copyBones )
	{
		V_memcpy( storage.At<byte>( bones ), draw.m_pBones,
		    static_cast<int>( sizeof( matrix3x4_t ) * draw.m_BoneCount ) );
		draw.m_pBones = storage.At<matrix3x4_t>( bones );
	}
	if ( copyFlex )
	{
		V_memcpy( storage.At<float>( flex ), draw.m_pFlexWeights, sizeof( float ) * draw.m_FlexCount );
		draw.m_pFlexWeights = storage.At<float>( flex );
	}
	else if ( !draw.m_pFlexWeights && draw.m_FlexCount )
		draw.m_pFlexWeights = kZeroFlexWeights;
	if ( copyDelayed )
	{
		V_memcpy( storage.At<float>( delayed ), draw.m_pFlexDelayedWeights, sizeof( float ) * draw.m_FlexCount );
		draw.m_pFlexDelayedWeights = storage.At<float>( delayed );
	}
	else if ( aliasDelayed )
		draw.m_pFlexDelayedWeights = draw.m_pFlexWeights;
	if ( colorCount )
	{
		auto *pDescriptors = storage.At<CStudioColorMesh>( colors );
		CopyColors( draw.m_List, pDescriptors, pColors );
		draw.m_pColors = pDescriptors;
	}
	if ( projection )
		draw.m_pProjection = new ( storage.At<CStudioDecalProjection>( projection ) )
		    CStudioDecalProjection( *draw.m_pProjection );
	if ( pQueue )
		storage.Enqueue<CDrawCommand>( *pQueue, draw );
	else
		ReplayDraw( ctx, draw );
}

void SubmitArrayDraw( IMatRenderContext &ctx, CStudioPacket &draw, const StudioArrayInstanceData_t *pInstances,
    int instanceStride )
{
	SubmitArray( ctx, draw, pInstances, instanceStride,
	    []( const StudioArrayInstanceData_t *pSource, int stride, int index )
	    {
		    const auto &src = *reinterpret_cast<const StudioArrayInstanceData_t *>(
		        reinterpret_cast<const byte *>( pSource ) + index * stride );
		    CStudioInstance instance{};
		    instance.m_pPose = src.m_pPoseToWorld;
		    instance.m_pFlexWeights = src.m_pFlexWeights;
		    instance.m_pFlexDelayedWeights = src.m_pDelayedFlexWeights;
		    instance.m_pColors = src.m_pColorMeshInfo;
		    instance.m_pDecals = reinterpret_cast<CStudioDecalHandle *>( src.m_Decals );
		    instance.m_pLightingState = src.m_pLightingState;
		    instance.m_pDecalLightingState = src.m_pDecalLightingState;
		    instance.m_pEnvCubemap = src.m_pEnvCubemapTexture;
		    instance.m_DiffuseModulation = src.m_DiffuseModulation;
		    instance.m_pWound = src.m_pWoundRenderData;
		    return instance;
	    } );
}

void SubmitStaticPropArrayDraw( IMatRenderContext &ctx, CStudioPacket &draw, const MeshInstanceData_t *pInstances,
    ColorMeshInfo_t **ppColorMeshes )
{
	SubmitArray( ctx, draw, pInstances, int( sizeof( MeshInstanceData_t ) ),
	    [ppColorMeshes]( const MeshInstanceData_t *pSource, int, int index )
	    {
		    const MeshInstanceData_t &src = pSource[index];
		    CStudioInstance instance{};
		    instance.m_pPose = src.m_pPoseToWorld;
		    instance.m_pColors = ppColorMeshes ? ppColorMeshes[index] : nullptr;
		    instance.m_pEnvCubemap = const_cast<ITexture *>( src.m_pEnvCubemap );
		    instance.m_DiffuseModulation = src.m_DiffuseModulation;
		    return instance;
	    } );
}

void SubmitStudioFrame( bool begin )
{
	SubmitCommand( CFrameCommand{ begin } );
}

void SubmitStudioShadow( CStudioShadow &shadow, void *pProxyData )
{
	CMatRenderContextPtr ctx( &Materials() );
	if ( ICallQueue *pQueue = ctx->GetCallQueue() )
	{
		// The proxy binds on the producer, before the shadow is queued.
		if ( shadow.m_pMaterial && shadow.m_pMaterial->HasProxy() )
			shadow.m_pMaterial->CallBindProxy( pProxyData, nullptr );
		ctx->Flush( false );
		CPacketStorage storage( sizeof( CStudioFunctor<CShadowCommand> ) );
		storage.Enqueue<CShadowCommand>( *pQueue, shadow );
	}
	else
	{
		shadow.m_pImmediateProxyData = pProxyData;
		ReplayStudioShadow( *ctx, shadow );
	}
}

void SubmitClearStudioShadows()
{
	SubmitCommand( CClearShadowsCommand{} );
}

void SubmitDestroyDecalList( CStudioDecalHandle &handle )
{
	SubmitCommand( CDestroyDecalsCommand( handle ) );
	ReleaseDecal( &handle );
}
} // namespace studio
