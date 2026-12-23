//===== Copyright 1996-2007, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $Revision: $
// $NoKeywords: $
//
// This file contains code to allow us to associate client data with bsp leaves.
//===========================================================================//

#include "cbase.h"
#include "clientleafsystem.h"
#include "utlbidirectionalset.h"
#include "model_types.h"
#include "ivrenderview.h"
#include "tier0/vprof.h"
#include "tier0/cache_hints.h"
#include "bsptreedata.h"
#include "detailobjectsystem.h"
#include "engine/istaticpropmgr.h"
#include "engine/ivdebugoverlay.h"
#include "vstdlib/jobthread.h"
#include "tier1/utllinkedlist.h"
#include "datacache/imdlcache.h"
#include "view.h"
#include "viewrender.h"
#include "clientalphaproperty.h"
#include "collisionutils.h"
#include "con_nprint.h"
#include "istudiorender.h"
#include "studio.h"
#include "bitvec.h"
#include "worldsize.h"
#include "gamebspfile.h"
#include "tier1/utlrbtree.h"
#include "materialsystem/imaterial.h"
#include "c_breakableprop.h"
#include "c_physicsprop.h"
#include "c_props.h"
#include "c_basedoor.h"
#if defined( L4D2 )
#include "c_func_brush.h"
#endif
#include <typeinfo>
#include "shadowmaps_dx12.h"
//#include "tier0/miniprofiler.h" 

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

class VMatrix;  // forward decl

//DLL_IMPORT CLinkedMiniProfiler *g_pOtherMiniProfilers;
//CLinkedMiniProfiler g_mpRecomputeLeaves("CClientLeafSystem::RecomputeRenderableLeaves", &g_pOtherMiniProfilers);
//CLinkedMiniProfiler g_mpComputeBounds("CClientLeafSystem::ComputeBounds", &g_pOtherMiniProfilers);
//CLinkedMiniProfiler g_mpCullRenderables("CClientLeafSystem::ExtractCulledRenderables", &g_pOtherMiniProfilers);
//CLinkedMiniProfiler g_mpComputeDistanceFade("CClientLeafSystem::g_mpComputeDistanceFade", &g_pOtherMiniProfilers);


static ConVar cl_drawleaf("cl_drawleaf", "-1", FCVAR_CHEAT );
static ConVar r_PortalTestEnts( "r_PortalTestEnts", "1", FCVAR_CHEAT, "Clip entities against portal frustums." );
static ConVar r_portalsopenall( "r_portalsopenall", "0", FCVAR_CHEAT, "Open all portals" );

static ConVar r_shadows_on_renderables_enable( "r_shadows_on_renderables_enable", "0", 0, "Support casting RTT shadows onto other renderables" );

static ConVar cl_leafsystemvis( "cl_leafsystemvis", "0", FCVAR_CHEAT );
static ConVar r_shadowmap_validate_casters( "r_shadowmap_validate_casters", "0", FCVAR_CHEAT, "Check shadow casters against a full scan" );
static ConVar r_shadowmap_incremental( "r_shadowmap_incremental", "1", FCVAR_CHEAT,
	"Reuse clean shadow registration bounds: 0 off, 1 on, 2 check against live bounds", true, 0, true, 2 );

// Only the render producer walks the dynamic sun order or reads these totals.
static struct ShadowBoundsStats_t
{
	uint64 queries, visited, reused, checked, mismatches;
} s_ShadowBoundsStats;

CON_COMMAND_F( r_shadowmap_incremental_stats, "Show incremental shadow bounds checks [reset]", FCVAR_CHEAT )
{
	if ( args.ArgC() > 1 && !V_stricmp( args[1], "reset" ) )
		s_ShadowBoundsStats = {};
	const auto &s = s_ShadowBoundsStats;
	Msg( "Shadow bounds: queries=%llu visited=%llu reused=%llu checked=%llu mismatches=%llu\n",
		s.queries, s.visited, s.reused, s.checked, s.mismatches );
}

DEFINE_FIXEDSIZE_ALLOCATOR( CClientRenderablesList, 1, CUtlMemoryPool::GROW_SLOW );

//-----------------------------------------------------------------------------
// Threading helpers
//-----------------------------------------------------------------------------

static void FrameLock()
{
	mdlcache->BeginLock();
}

static void FrameUnlock()
{
	mdlcache->EndLock();
}


//-----------------------------------------------------------------------------
// The client leaf system
//-----------------------------------------------------------------------------
class CClientLeafSystem : public IClientLeafSystem, public ISpatialLeafEnumerator, public IClientAlphaPropertyMgr
{
public:
	virtual char const *Name() { return "CClientLeafSystem"; }

	// constructor, destructor
	CClientLeafSystem();
	virtual ~CClientLeafSystem();

	// Methods of IClientSystem
	bool Init() { return true; }
	void PostInit() {}
	void Shutdown() {}

	virtual bool IsPerFrame() { return true; }

	void PreRender();
	void PostRender() { }
	void Update( float frametime ) { m_nDebugIndex = 0; }

	void LevelInitPreEntity();
	void LevelInitPostEntity() {}
	void LevelShutdownPreEntity();
	void LevelShutdownPostEntity();

	virtual void OnSave() {}
	virtual void OnRestore() {}
	virtual void SafeRemoveIfDesired() {}

// Methods of IClientAlphaPropertyMgr
public:
	virtual IClientAlphaProperty *CreateClientAlphaProperty( IClientUnknown *pUnknown );
	virtual void DestroyClientAlphaProperty( IClientAlphaProperty *pAlphaProperty );

// Methods of IClientLeafSystem
public:
	
	virtual void AddRenderable( IClientRenderable* pRenderable, bool bRenderWithViewModels, RenderableTranslucencyType_t nType, RenderableModelType_t nModelType, uint32 nSplitscreenEnabledFlags );
	virtual bool IsRenderableInPVS( IClientRenderable *pRenderable );
	virtual void CreateRenderableHandle( IClientRenderable* pRenderable, bool bRenderWithViewModels, RenderableTranslucencyType_t nType, RenderableModelType_t nModelType, uint32 nSplitscreenEnabled );
	virtual void RemoveRenderable( ClientRenderHandle_t handle );

	virtual void SetSubSystemDataInLeaf( int leaf, int nSubSystemIdx, CClientLeafSubSystemData *pData );
	virtual CClientLeafSubSystemData *GetSubSystemDataInLeaf( int leaf, int nSubSystemIdx );

	// FIXME: There's an incestuous relationship between DetailObjectSystem
	// and the ClientLeafSystem. Maybe they should be the same system?
	virtual void GetDetailObjectsInLeaf( int leaf, int& firstDetailObject, int& detailObjectCount );
 	virtual void SetDetailObjectsInLeaf( int leaf, int firstDetailObject, int detailObjectCount );
	virtual void DrawDetailObjectsInLeaf( int leaf, int frameNumber, int& nFirstDetailObject, int& nDetailObjectCount );
	virtual bool ShouldDrawDetailObjectsInLeaf( int leaf, int frameNumber );
	virtual void RenderableChanged( ClientRenderHandle_t handle );
	virtual void CollateViewModelRenderables( CViewModelRenderablesList *pList );
	virtual void BuildRenderablesList( const SetupRenderInfo_t &info );
	virtual void DrawStaticProps( bool enable );
	virtual void DrawSmallEntities( bool enable );
	virtual void EnableAlternateSorting( ClientRenderHandle_t handle, bool bEnable );
	virtual void RenderWithViewModels( ClientRenderHandle_t handle, bool bEnable );
	virtual bool IsRenderingWithViewModels( ClientRenderHandle_t handle ) const;
	virtual void SetTranslucencyType( ClientRenderHandle_t handle, RenderableTranslucencyType_t nType );
	virtual RenderableTranslucencyType_t GetTranslucencyType( ClientRenderHandle_t handle ) const;

	// The engine forwards CS:GO static prop flags here. L4D2's leaf system has no fast-reflection, CSM or
	// shadow-depth-skip passes, and L4D2 maps never set these flags, so they have no consumer.
	virtual void RenderInFastReflections( ClientRenderHandle_t handle, bool bRenderInFastReflections ) {}
	virtual void DisableShadowDepthRendering( ClientRenderHandle_t handle, bool bDisable ) {}
	virtual void DisableCSMRendering( ClientRenderHandle_t handle, bool bDisable ) {}

	virtual void SetModelType( ClientRenderHandle_t handle, RenderableModelType_t nType );
	virtual void EnableSplitscreenRendering( ClientRenderHandle_t handle, uint32 nFlags );
	virtual void EnableRendering( ClientRenderHandle_t handle, bool bEnable );
	virtual void EnableBloatedBounds( ClientRenderHandle_t handle, bool bEnable );
	virtual void DisableCachedRenderBounds( ClientRenderHandle_t handle, bool bDisable );

	// Adds a renderable to a set of leaves
	virtual void AddRenderableToLeaves( ClientRenderHandle_t handle, int nLeafCount, unsigned short *pLeaves );
	void AddRenderableToLeaves( ClientRenderHandle_t handle, int nLeafCount, unsigned short *pLeaves, bool bReceiveShadows );

	// The following methods are related to shadows...
	virtual ClientLeafShadowHandle_t AddShadow( ClientShadowHandle_t userId, unsigned short flags );
	virtual void RemoveShadow( ClientLeafShadowHandle_t h );

	virtual void ProjectShadow( ClientLeafShadowHandle_t handle, int nLeafCount, const int *pLeafList );
	virtual void ProjectFlashlight( ClientLeafShadowHandle_t handle, int nLeafCount, const int *pLeafList );

	// Find all shadow casters in a set of leaves
	virtual void EnumerateShadowsInLeaves( int leafCount, WorldListLeafData_t* pLeaves, IClientLeafShadowEnum* pEnum );
	virtual void EnumerateShadowCasters( const ShadowCasterVolume_t &volume, IShadowCasterSink &sink );
	virtual void EnumerateShadowCastersExhaustive( const ShadowCasterVolume_t &volume, IShadowCasterSink &sink );
	virtual uint64 StaticCasterRevision() const { return m_StaticCasterRevision; }
	virtual void EnumerateDynamicShadowCasters( const ShadowCasterVolume_t &volume, IShadowCasterSink &sink,
		const CUtlVector<ClientRenderHandle_t> &liveProps );
	virtual void GetShadowPropCandidates( CUtlVector<ClientRenderHandle_t> &props ) const;
	virtual void RecomputeRenderableLeaves();
	virtual void DisableLeafReinsertion( bool bDisable );

#ifdef TERROR
	virtual bool IsFrustumCulledForGlowEffect( ClientRenderHandle_t handle );
#endif

	// Assuming the renderable would be in a properly built render list, generate a render list entry
	virtual RenderGroup_t GenerateRenderListEntry( IClientRenderable *pRenderable, CClientRenderablesList::CEntry &entryOut );

	// methods of ISpatialLeafEnumerator
public:

	bool EnumerateLeaf( int leaf, intp context );

	// Adds a shadow to a leaf
	void AddShadowToLeaf( int leaf, ClientLeafShadowHandle_t handle, bool bFlashlight );

	// Fill in a list of the leaves this renderable is in.
	// Returns -1 if the handle is invalid.
	int GetRenderableLeaves( ClientRenderHandle_t handle, int leaves[128] );

	// Get leaves this renderable is in
	virtual bool GetRenderableLeaf ( ClientRenderHandle_t handle, int* pOutLeaf, const int* pInIterator = 0, int* pOutIterator = 0 );

	const char *InitShadowStaticProps();
	// Singleton instance...
	static CClientLeafSystem s_ClientLeafSystem;

private:
	enum
	{
		RENDER_FLAGS_DISABLE_RENDERING		= 0x01,
		RENDER_FLAGS_HASCHANGED				= 0x02,
		RENDER_FLAGS_ALTERNATE_SORTING		= 0x04,
		RENDER_FLAGS_RENDER_WITH_VIEWMODELS	= 0x08,
		RENDER_FLAGS_BLOAT_BOUNDS			= 0x10,
		RENDER_FLAGS_BOUNDS_VALID			= 0x20,
		RENDER_FLAGS_BOUNDS_ALWAYS_RECOMPUTE = 0x40,
		RENDER_FLAGS_PROP					= 0x80,	// C_BreakableProp: may cast native shadow depth despite EF_NOSHADOW
	};

	enum ShadowBoundsKind_t : uint8 { SHADOW_BOUNDS_LIVE, SHADOW_BOUNDS_BRUSH, SHADOW_BOUNDS_STUDIO };

	// All the information associated with a particular handle
	struct RenderableInfo_t
	{
		IClientRenderable*	m_pRenderable;
		CClientAlphaProperty *m_pAlphaProperty;
		int					m_EnumCount;				// Have I been added to a particular shadow yet?
		int					m_nRenderFrame;
		unsigned short		m_FirstShadow;				// The first shadow caster that cast on it
		unsigned short		m_LeafList;					// What leafs is it in?
		short				m_Area;						// -1 if the renderable spans multiple areas.
		uint16				m_Flags : 10;				// rendering flags
		uint16				m_nSplitscreenEnabled : 2;	// splitscreen rendering flags
		uint16				m_nTranslucencyType : 2;	// RenderableTranslucencyType_t
		uint16				m_nModelType : 2;			// RenderableModelType_t
		Vector				m_vecBloatedAbsMins;		// Use this for tree insertion
		Vector				m_vecBloatedAbsMaxs;
		Vector				m_vecAbsMins;			// NOTE: These members are not threadsafe!!
		Vector				m_vecAbsMaxs;			// They can be updated from any viewpoint (based on RENDER_FLAGS_BOUNDS_VALID)

		// Runtime shadow maps: query stamps and registration bookkeeping, independent of render frames
		int					m_FirstSunRank;				// One ordered sun entry regardless of leaf fan-out
		uint64				m_ShadowCasterTestStamp;
		uint64				m_ShadowCasterReportStamp;
		int					m_UnlinkedShadowCasterIndex;
		Vector				m_ShadowCasterMins, m_ShadowCasterMaxs;
		int					m_ShadowStaticPropIndex;
		bool				m_bShadowCasterBoundsValid;
		bool				m_bUpdatingShadowCasterBounds;
		bool				m_bShadowCasterBoundsDirty;
		ShadowBoundsKind_t	m_ShadowBoundsKind;
		const model_t		*m_pShadowBoundsModel;
		int					m_ShadowSequence;
	};

	// The leaf contains an index into a list of renderables
	struct ClientLeaf_t
	{
		unsigned short	m_FirstElement;
		unsigned short	m_FirstShadow;

		unsigned short	m_FirstDetailProp;
		unsigned short	m_DetailPropCount;
		int				m_DetailPropRenderFrame;
		CClientLeafSubSystemData *m_pSubSystemData[N_CLSUBSYSTEMS];
	};

	// Shadow information
	struct ShadowInfo_t
	{
		unsigned short	m_FirstLeaf;
		unsigned short	m_FirstRenderable;
		int				m_EnumCount;
		ClientShadowHandle_t	m_Shadow;
		unsigned short	m_Flags;
	};

	struct EnumResult_t
	{
		int leaf;
		EnumResult_t *pNext;
	};

	struct EnumResultList_t
	{
		EnumResult_t *pHead;
		ClientRenderHandle_t handle;
	};

	struct BuildRenderListInfo_t
	{
		Vector	m_vecMins;
		Vector	m_vecMaxs;
		float	m_flDistToCameraSq;
		int16	m_nArea;
		uint8	m_nAlpha;
		bool	m_bPerformOcclusionTest : 1;
		bool	m_bIgnoreZBuffer : 1;
	};

	struct AlphaInfo_t
	{
		CClientAlphaProperty *m_pAlphaProperty;
		Vector m_vecCenter;
		float m_flRadius;
		float m_flFadeFactor;
	};

private:
	// Adds a renderable to the list of renderables
	void AddRenderableToLeaf( int leaf, ClientRenderHandle_t handle, bool bReceiveShadows );

	void SortEntities( const Vector &vecRenderOrigin, const Vector &vecRenderForward, CClientRenderablesList::CEntry *pEntities, int nEntities );

	// Returns -1 if the renderable spans more than one area. If it's totally in one area, then this returns the leaf.
	short GetRenderableArea( ClientRenderHandle_t handle );

	// remove renderables from leaves
	void RemoveFromTree( ClientRenderHandle_t handle );
	void InsertIntoTree( ClientRenderHandle_t &handle, const Vector &absMins, const Vector &absMaxs );

	// Runtime shadow maps use their own stamps and registration bookkeeping.
	static bool IsStaticProp( const RenderableInfo_t &info ) { return info.m_nModelType == RENDERABLE_MODEL_STATIC_PROP; }
	void UpdateUnlinkedShadowCaster( ClientRenderHandle_t handle );
	void RemoveUnlinkedShadowCaster( ClientRenderHandle_t handle );
	void UpdateShadowCasterBounds( ClientRenderHandle_t handle );
	void RecordShadowCasterBounds( ClientRenderHandle_t handle, const Vector &mins, const Vector &maxs );
	bool IsEligibleShadowCaster( ClientRenderHandle_t handle );
	bool CanReuseShadowBounds( const RenderableInfo_t &info ) const;
	void CollectShadowCaster( ClientRenderHandle_t handle, const ShadowCasterVolume_t &volume, int incremental = 0 );
	bool EnumerateShadowCasterLeaf( int leaf, const ShadowCasterVolume_t &volume );
	void CollectOverhangingShadowProps( const ShadowCasterVolume_t &volume );
	void EnumerateSunCasterLeaves( const ShadowCasterVolume_t &volume );
	void UnlinkDynamicSunCaster( ClientRenderHandle_t handle );
	void ValidateShadowCasters( const ShadowCasterVolume_t &volume );
	void BeginShadowCasterQuery( const ShadowCasterVolume_t &volume );
	void EmitShadowCasters( IShadowCasterSink &sink );
	void InvalidateShadowCasterQuery()
	{
		if ( ++m_ShadowCasterGeneration == 0 )
			++m_ShadowCasterGeneration;
		m_CachedShadowCasterFrame = -1;
	}

	class CShadowCasterLeafEnumerator : public ISpatialLeafEnumerator
	{
	public:
		CShadowCasterLeafEnumerator( CClientLeafSystem &system, const ShadowCasterVolume_t &volume ) : m_System( system ), m_Volume( volume ) {}
		virtual bool EnumerateLeaf( int leaf, intp ) { return m_System.EnumerateShadowCasterLeaf( leaf, m_Volume ); }
	private:
		CClientLeafSystem &m_System;
		const ShadowCasterVolume_t &m_Volume;
	};

	// Adds, removes renderables from view model list
	void AddToViewModelList( ClientRenderHandle_t handle );
	void RemoveFromViewModelList( ClientRenderHandle_t handle );

	// Insert translucent renderables into list of translucent objects
	void InsertTranslucentRenderable( IClientRenderable* pRenderable,
		int& count, IClientRenderable** pList, float* pDist );

	// Adds a shadow to a leaf/removes shadow from renderable
	void AddShadowToRenderable( ClientRenderHandle_t renderHandle, ClientLeafShadowHandle_t shadowHandle );
	void RemoveShadowFromRenderables( ClientLeafShadowHandle_t handle );

	// Adds a shadow to a leaf/removes shadow from renderable
	bool ShouldRenderableReceiveShadow( ClientRenderHandle_t renderHandle, int nShadowFlags );

	// Adds a shadow to a leaf/removes shadow from leaf
	void RemoveShadowFromLeaves( ClientLeafShadowHandle_t handle );

	// Methods related to renderable list building
	int ExtractStaticProps( int nCount, RenderableInfo_t **ppRenderables );
	int ExtractSplitscreenRenderables( int nCount, RenderableInfo_t **ppRenderables );
	int ExtractTranslucentRenderables( int nCount, RenderableInfo_t **ppRenderables );
	int ExtractDuplicates( int nFrameNumber, int nCount, RenderableInfo_t **ppRenderables );
	void ComputeBounds( int nCount, RenderableInfo_t **ppRenderables, BuildRenderListInfo_t *pRLInfo );
	int ExtractCulledRenderables( const SetupRenderInfo_t &info, int nCount, RenderableInfo_t **ppRenderables, BuildRenderListInfo_t *pRLInfo );
	int ExtractOccludedRenderables( int nCount, RenderableInfo_t **ppRenderables, BuildRenderListInfo_t *pRLInfo );
	void AddRenderablesToRenderLists( const SetupRenderInfo_t &info, int nCount, RenderableInfo_t **ppRenderables, BuildRenderListInfo_t *pRLInfo, int nDetailCount, DetailRenderableInfo_t *pDetailInfo );
	void AddDependentRenderables( const SetupRenderInfo_t &info );

	int ComputeTranslucency( const SetupRenderInfo_t &info, int nFrameNumber, int nCount, RenderableInfo_t **ppRenderables, BuildRenderListInfo_t *pRLInfo );
	void ComputeDistanceFade( const SetupRenderInfo_t &info, int nCount, AlphaInfo_t *pAlphaInfo, BuildRenderListInfo_t *pRLInfo );
	void ComputeScreenFade( const ScreenSizeComputeInfo_t &info, float flMinScreenWidth, float flMaxScreenWidth, int nCount, AlphaInfo_t *pAlphaInfo );

	void CalcRenderableWorldSpaceAABB_Bloated( const RenderableInfo_t &info, Vector &absMin, Vector &absMax );

	// Methods associated with the various bi-directional sets
	static unsigned short& FirstRenderableInLeaf( int leaf ) 
	{ 
		return s_ClientLeafSystem.m_Leaf[leaf].m_FirstElement;
	}

	static unsigned short& FirstLeafInRenderable( unsigned short renderable ) 
	{ 
		return s_ClientLeafSystem.m_Renderables[renderable].m_LeafList;
	}

	static unsigned short& FirstShadowInLeaf( int leaf ) 
	{ 
		return s_ClientLeafSystem.m_Leaf[leaf].m_FirstShadow;
	}

	static unsigned short& FirstLeafInShadow( ClientLeafShadowHandle_t shadow ) 
	{ 
		return s_ClientLeafSystem.m_Shadows[shadow].m_FirstLeaf;
	}

	static unsigned short& FirstShadowOnRenderable( unsigned short renderable ) 
	{ 
		return s_ClientLeafSystem.m_Renderables[renderable].m_FirstShadow;
	}

	static unsigned short& FirstRenderableInShadow( ClientLeafShadowHandle_t shadow ) 
	{ 
		return s_ClientLeafSystem.m_Shadows[shadow].m_FirstRenderable;
	}

	void FrameLock()
	{
		mdlcache->BeginLock();
	}

	void FrameUnlock()
	{
		mdlcache->EndLock();
	}

	// Stores data associated with each leaf.
	CUtlVector< ClientLeaf_t >	m_Leaf;

	// Stores all unique non-detail renderables
	CUtlLinkedList< RenderableInfo_t, ClientRenderHandle_t, false, unsigned int >	m_Renderables;

	// Information associated with shadows registered with the client leaf system
	CUtlLinkedList< ShadowInfo_t, ClientLeafShadowHandle_t, false, unsigned int >	m_Shadows;

	// Maintains the list of all renderables in a particular leaf
	CBidirectionalSet< int, ClientRenderHandle_t, unsigned short, unsigned int >	m_RenderablesInLeaf;
	// Only the first BSP visit of each dynamic registration can emit a caster. Small sorted
	// bands bound the cost of moving a registration without touching the rest of the map.
	enum { SUN_RANK_BAND = 256 };
	struct SunEntry_t { ClientRenderHandle_t handle; uint8 offset; };
	CUtlVector< CUtlVector<SunEntry_t> > m_DynamicSunBands;
	uint64 m_SunOrderRevision = 0;
	uint64 m_StaticCasterRevision = 1;	// bumps whenever an engine static-prop registration could have changed


	// Maintains a list of all shadows in a particular leaf 
	CBidirectionalSet< int, ClientLeafShadowHandle_t, unsigned short, unsigned int >	m_ShadowsInLeaf;

	// Maintains a list of all shadows cast on a particular renderable
	CBidirectionalSet< ClientRenderHandle_t, ClientLeafShadowHandle_t, unsigned short, unsigned int >	m_ShadowsOnRenderable;

	// Dirty list of renderables
	CUtlVector< ClientRenderHandle_t >	m_DirtyRenderables;

	// Runtime shadow-map caster queries (main thread). Capacity is retained between lights; query results never use
	// render-list limits.
	CUtlVector< ClientRenderHandle_t >	m_UnlinkedShadowCasters;
	CUtlVector< ClientRenderHandle_t >	m_ShadowCasters[2];	// entities, then contiguous engine static props
	CUtlVector< IMaterial * >			m_ShadowCasterMaterials;
	// Validated sprp receiver identities, keyed by the engine's public collideables.
	CUtlRBTree< ICollideable *, int >	m_ShadowStaticProps;
	uint64								m_ShadowCasterQueryStamp;
	// Retain every first-visited registration, including ineligible casters. Reuse only spatial traversal:
	// eligibility, live bounds and sink content are evaluated again, since materials/opacity need not relink a handle.
	CUtlVector< ClientRenderHandle_t >	m_ShadowCasterCandidates;
	// Authored prop leaves cover the model, not necessarily every corner of its world render AABB.
	struct ShadowPropBounds_t
	{
		Vector mins, maxs;
		ClientRenderHandle_t handle;
	};
	CUtlVector<ShadowPropBounds_t> m_ShadowPropBounds;
	uint64 m_PropBoundsRevision = 0;
	// Map-wide sun probes always have the same BSP traversal order. Index occupancy by that order, not leaf number
	// (which would reorder draws).
	CUtlVector< int >					m_SunLeaves, m_SunLeafRanks;
	CLargeVarBitVec						m_OccupiedSunRanks;
	uint64								m_ShadowCasterGeneration, m_CachedShadowCasterGeneration;
	int									m_CachedShadowCasterFrame;
	ShadowCasterVolume_t				m_CachedShadowCasterVolume;
	bool								m_bRecordShadowCasterCandidates;

	// List of renderables in view model render groups
	CUtlVector< ClientRenderHandle_t >	m_ViewModels;

	// Should I draw static props?
	bool m_DrawStaticProps;
	bool m_DrawSmallObjects;
	bool m_bDisableLeafReinsertion;

	// A little enumerator to help us when adding shadows to renderables
	int	m_ShadowEnum;

	// Does anything use alternate sorting?
	int m_nAlternateSortCount;

	// Number of alpha properties out there
	int m_nAlphaPropertyCount;

	CUtlMemoryPool m_AlphaPropertyPool;

	int m_nDebugIndex;
};


//-----------------------------------------------------------------------------
// Methods of IClientAlphaPropertyMgr
//-----------------------------------------------------------------------------
IClientAlphaProperty *CClientLeafSystem::CreateClientAlphaProperty( IClientUnknown *pUnk )
{
	++m_nAlphaPropertyCount;
	CClientAlphaProperty *pProperty = (CClientAlphaProperty*)m_AlphaPropertyPool.Alloc( sizeof(CClientAlphaProperty) );
	Construct( pProperty );
	pProperty->Init( pUnk );
	return pProperty;
}

void CClientLeafSystem::DestroyClientAlphaProperty( IClientAlphaProperty *pAlphaProperty )
{
	if ( !pAlphaProperty )
		return;

	Destruct( static_cast<CClientAlphaProperty*>( pAlphaProperty ) );
	m_AlphaPropertyPool.Free( pAlphaProperty );
	Assert( m_nAlphaPropertyCount > 0 );
	if ( --m_nAlphaPropertyCount == 0 )
	{
		m_AlphaPropertyPool.Clear();
	}
}

	
//-----------------------------------------------------------------------------
// Expose IClientLeafSystem to the client dll.
//-----------------------------------------------------------------------------
CClientLeafSystem CClientLeafSystem::s_ClientLeafSystem;
IClientLeafSystem *g_pClientLeafSystem = &CClientLeafSystem::s_ClientLeafSystem;
IClientAlphaPropertyMgr *g_pClientAlphaPropertyMgr = &CClientLeafSystem::s_ClientLeafSystem;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CClientLeafSystem, IClientLeafSystem, CLIENTLEAFSYSTEM_INTERFACE_VERSION, CClientLeafSystem::s_ClientLeafSystem );
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CClientLeafSystem, IClientAlphaPropertyMgr, CLIENT_ALPHA_PROPERTY_MGR_INTERFACE_VERSION, CClientLeafSystem::s_ClientLeafSystem );

void CalcRenderableWorldSpaceAABB_Fast( IClientRenderable *pRenderable, Vector &absMin, Vector &absMax );


//-----------------------------------------------------------------------------
// Helper functions.
//-----------------------------------------------------------------------------
void DefaultRenderBoundsWorldspace( IClientRenderable *pRenderable, Vector &absMins, Vector &absMaxs )
{
	// Tracker 37433:  This fixes a bug where if the stunstick is being wielded by a combine soldier, the fact that the stick was
	//  attached to the soldier's hand would move it such that it would get frustum culled near the edge of the screen.
	C_BaseEntity *pEnt = pRenderable->GetIClientUnknown()->GetBaseEntity();
	if ( pEnt && ( pEnt->IsFollowingEntity() || ( pEnt->GetParentAttachment() > 0 ) ) )
	{
		C_BaseEntity *pParent = pEnt->GetMoveParent();
		if ( pParent )
		{
			// Get the parent's abs space world bounds.
			CalcRenderableWorldSpaceAABB_Fast( pParent, absMins, absMaxs );

			// Add the maximum of our local render bounds. This is making the assumption that we can be at any
			// point and at any angle within the parent's world space bounds.
			Vector vAddMins, vAddMaxs;
			pEnt->GetRenderBounds( vAddMins, vAddMaxs );
			// if our origin is actually farther away than that, expand again
			float radius = pEnt->GetLocalOrigin().Length();

			float flBloatSize = MAX( vAddMins.Length(), vAddMaxs.Length() );
			flBloatSize = MAX(flBloatSize, radius);
			absMins -= Vector( flBloatSize, flBloatSize, flBloatSize );
			absMaxs += Vector( flBloatSize, flBloatSize, flBloatSize );
			return;
		}
	}

	Vector mins, maxs;
	pRenderable->GetRenderBounds( mins, maxs );

	// FIXME: Should I just use a sphere here?
	// Another option is to pass the OBB down the tree; makes for a better fit
	// Generate a world-aligned AABB
	const QAngle& angles = pRenderable->GetRenderAngles();
	if (angles == vec3_angle)
	{
		const Vector& origin = pRenderable->GetRenderOrigin();
		VectorAdd( mins, origin, absMins );
		VectorAdd( maxs, origin, absMaxs );
	}
	else
	{
		TransformAABB( pRenderable->RenderableToWorldTransform(), mins, maxs, absMins, absMaxs );
	}
	Assert( absMins.IsValid() && absMaxs.IsValid() );
}

// Figure out a world space bounding box that encloses the entity's local render bounds in world space.
inline void CalcRenderableWorldSpaceAABB( 
	IClientRenderable *pRenderable, 
	Vector &absMins,
	Vector &absMaxs )
{
	pRenderable->GetRenderBoundsWorldspace( absMins, absMaxs );
}


// This gets an AABB for the renderable, but it doesn't cause a parent's bones to be setup.
// This is used for placement in the leaves, but the more expensive version is used for culling.
void CalcRenderableWorldSpaceAABB_Fast( IClientRenderable *pRenderable, Vector &absMin, Vector &absMax )
{
	C_BaseEntity *pEnt = pRenderable->GetIClientUnknown()->GetBaseEntity();
	if ( pEnt && ( pEnt->IsFollowingEntity() || ( pEnt->GetMoveParent() && ( pEnt->GetParentAttachment() > 0 ) ) ) )
	{
		C_BaseEntity *pParent = pEnt->GetMoveParent();
		Assert( pParent );

		// Get the parent's abs space world bounds.
		CalcRenderableWorldSpaceAABB_Fast( pParent, absMin, absMax );

		// Add the maximum of our local render bounds. This is making the assumption that we can be at any
		// point and at any angle within the parent's world space bounds.
		Vector vAddMins, vAddMaxs;
		pEnt->GetRenderBounds( vAddMins, vAddMaxs );
		// if our origin is actually farther away than that, expand again
		float radius = pEnt->GetLocalOrigin().Length();

		float flBloatSize = MAX( vAddMins.Length(), vAddMaxs.Length() );
		flBloatSize = MAX(flBloatSize, radius);
		absMin -= Vector( flBloatSize, flBloatSize, flBloatSize );
		absMax += Vector( flBloatSize, flBloatSize, flBloatSize );
	}
	else
	{
		// Start out with our own render bounds. Since we don't have a parent, this won't incur any nasty 
		CalcRenderableWorldSpaceAABB( pRenderable, absMin, absMax );
	}
}

//-----------------------------------------------------------------------------
// constructor, destructor
//-----------------------------------------------------------------------------
CClientLeafSystem::CClientLeafSystem() : m_ShadowStaticProps( DefLessFunc( ICollideable * ) ), m_ShadowCasterQueryStamp( 0 ),
	m_ShadowCasterGeneration( 0 ), m_CachedShadowCasterGeneration( 0 ), m_CachedShadowCasterFrame( -1 ),
	m_bRecordShadowCasterCandidates( false ), m_DrawStaticProps(true), m_DrawSmallObjects(true), 
	m_AlphaPropertyPool( sizeof( CClientAlphaProperty ), 1024, CUtlMemoryPool::GROW_SLOW, "CClientAlphaProperty" ) 
{
	// Set up the bi-directional lists...
	m_RenderablesInLeaf.Init( FirstRenderableInLeaf, FirstLeafInRenderable );
	m_ShadowsInLeaf.Init( FirstShadowInLeaf, FirstLeafInShadow ); 
	m_ShadowsOnRenderable.Init( FirstShadowOnRenderable, FirstRenderableInShadow );
	m_nAlternateSortCount = 0;
	m_bDisableLeafReinsertion = false;
}

CClientLeafSystem::~CClientLeafSystem()
{
}

//-----------------------------------------------------------------------------
// sprp arrays are count-prefixed. Check before advancing or multiplying, rather than trusting the engine's
// deserializer to validate authored caster metadata.
//-----------------------------------------------------------------------------
static bool ReadShadowStaticPropArray( const uint8 *bytes, int size, int &offset, int stride,
	int &count, const uint8 *&records )
{
	if ( offset > size || size - offset < (int)sizeof( int ) )
		return false;
	memcpy( &count, bytes + offset, sizeof( count ) );
	offset += sizeof( count );
	if ( count < 0 || count > ( size - offset ) / stride )
		return false;
	records = bytes + offset;
	offset += count * stride;
	return true;
}

// Every older sprp record is a prefix of StaticPropLump_t; the fields it lacks take the values
// CStaticPropMgr::UnserializeModels gives them, so the record matches the engine's own prop.
static void ReadShadowStaticPropRecord( int version, const uint8 *bytes, int stride, StaticPropLump_t &prop )
{
	memcpy( &prop, bytes, stride );
	if ( version < 5 )
		prop.m_flForcedFadeScale = 1.0f;
	if ( version < 8 )
		prop.m_nMinCPULevel = prop.m_nMaxCPULevel = prop.m_nMinGPULevel = prop.m_nMaxGPULevel = 0;
	if ( version < 7 )
		prop.m_DiffuseModulation.r = prop.m_DiffuseModulation.g = prop.m_DiffuseModulation.b = prop.m_DiffuseModulation.a = 255;
	if ( version < 9 )
		prop.m_bDisableX360 = false;
	if ( version < 10 )
		prop.m_FlagsEx = 0;
	if ( version < 11 )
		prop.m_flScale = 1.0f;
}

const char *CClientLeafSystem::InitShadowStaticProps()
{
	// A normal map can acquire enhanced lighting after the leaf system has already registered every prop.
	if ( m_ShadowStaticProps.Count() ) return nullptr;
	if ( !staticpropmgr )
		return SHADOWMAP_ERR_INVALID_METADATA ": static-prop manager unavailable for receiver registration";

	CUtlVector< ICollideable * > props;
	staticpropmgr->GetAllStaticProps( &props );
	const int size = engine->GameLumpSize( GAMELUMP_STATIC_PROPS );
	if ( size == 0 && props.Count() == 0 )
		return NULL;
	if ( size <= 0 )
		return SHADOWMAP_ERR_INVALID_METADATA ": missing sprp receiver data";

	// The engine reads every version as a prefix of StaticPropLump_t; Left 4 Dead 2's v8/v9 records have the same layout.
	const int version = engine->GameLumpVersion( GAMELUMP_STATIC_PROPS );
	int stride;
	switch ( version )
	{
	case 4: stride = sizeof( StaticPropLumpV4_t ); break;
	case 5: stride = sizeof( StaticPropLumpV5_t ); break;
	case 6: stride = sizeof( StaticPropLumpV6_t ); break;
	case 7: stride = sizeof( StaticPropLumpV7_t ); break;
	case 8: stride = sizeof( StaticPropLumpV8_t ); break;
	case 9: stride = sizeof( StaticPropLumpV9_t ); break;
	case 10: stride = sizeof( StaticPropLumpV10_t ); break;
	case 11: stride = sizeof( StaticPropLump_t ); break;
	default:
		return SHADOWMAP_ERR_INVALID_METADATA ": unsupported sprp version for receiver registration (supported: 4-11)";
	}

	CUtlMemory< uint8 > bytes;
	bytes.EnsureCapacity( size );
	if ( !engine->LoadGameLump( GAMELUMP_STATIC_PROPS, bytes.Base(), size ) )
		return SHADOWMAP_ERR_INVALID_METADATA ": cannot load engine-resolved sprp receiver data";

	int offset = 0, dictCount, leafCount, propCount;
	const uint8 *records;
	if ( !ReadShadowStaticPropArray( bytes.Base(), size, offset, sizeof( StaticPropDictLump_t ), dictCount, records ) ||
		!ReadShadowStaticPropArray( bytes.Base(), size, offset, sizeof( StaticPropLeafLump_t ), leafCount, records ) ||
		!ReadShadowStaticPropArray( bytes.Base(), size, offset, stride, propCount, records ) || offset != size )
		return SHADOWMAP_ERR_INVALID_METADATA ": malformed sprp arrays for receiver registration";
	if ( propCount != props.Count() )
		return SHADOWMAP_ERR_INVALID_METADATA ": sprp receiver and public static-prop counts differ";

	m_ShadowStaticProps.EnsureCapacity( propCount );
	for ( int i = 0; i < propCount; ++i )
	{
		StaticPropLump_t prop;
		ReadShadowStaticPropRecord( version, records + i * stride, stride, prop );
		if ( prop.m_PropType >= dictCount || prop.m_FirstLeaf > leafCount ||
			prop.m_LeafCount > leafCount - prop.m_FirstLeaf )
		{
			m_ShadowStaticProps.Purge();
			return SHADOWMAP_ERR_INVALID_METADATA ": malformed sprp record for receiver registration";
		}

		// Engine GetAllStaticProps enumerates the same disk-indexed vector as GetStaticPropByIndex. Compare the public
		// interfaces, never addresses inferred from private object strides, model names or positions.
		ICollideable *pProp = staticpropmgr->GetStaticPropByIndex( i );
		if ( !pProp || pProp != props[i] || m_ShadowStaticProps.Find( pProp ) != m_ShadowStaticProps.InvalidIndex() )
		{
			m_ShadowStaticProps.Purge();
			return SHADOWMAP_ERR_INVALID_METADATA ": public static-prop receiver identity mismatch";
		}
		m_ShadowStaticProps.Insert( pProp );
		ShadowMapsDX12_RegisterStaticPropReceiver( i, pProp, prop );
	}
	return NULL;
}

const char *ShadowMapsDX12_EnsureStaticProps()
{
	return CClientLeafSystem::s_ClientLeafSystem.InitShadowStaticProps();
}

//-----------------------------------------------------------------------------
// Activate, deactivate static props
//-----------------------------------------------------------------------------
void CClientLeafSystem::DrawStaticProps( bool enable )
{
	m_DrawStaticProps = enable;
}

void CClientLeafSystem::DrawSmallEntities( bool enable )
{
	m_DrawSmallObjects = enable;
}

void CClientLeafSystem::DisableLeafReinsertion( bool bDisable )
{
	m_bDisableLeafReinsertion = bDisable;
}


//-----------------------------------------------------------------------------
// Level init, shutdown
//-----------------------------------------------------------------------------
void CClientLeafSystem::LevelInitPreEntity()
{
	MEM_ALLOC_CREDIT();

	m_ShadowStaticProps.Purge();
	if ( ShadowMapsDX12_MapState().featureMap )
	{
		if ( const char *error = InitShadowStaticProps() ) ShadowMapsDX12_RejectMap( error );
	}

	m_Renderables.EnsureCapacity( 1024 );
	m_RenderablesInLeaf.EnsureCapacity( 1024 );
	m_ShadowsInLeaf.EnsureCapacity( 256 );
	m_ShadowsOnRenderable.EnsureCapacity( 256 );
	m_DirtyRenderables.EnsureCapacity( 256 );
	m_UnlinkedShadowCasters.EnsureCapacity( 1024 );
	m_ShadowCasters[0].EnsureCapacity( 1024 );
	m_ShadowCasters[1].EnsureCapacity( 1024 );
	m_ShadowCasterCandidates.EnsureCapacity( 1024 );
	m_ShadowPropBounds.EnsureCapacity( 1024 );

	// Add all the leaves we'll need
	int leafCount = engine->LevelLeafCount();
	m_Leaf.EnsureCapacity( leafCount );

	ClientLeaf_t newLeaf;
	newLeaf.m_FirstElement = m_RenderablesInLeaf.InvalidIndex();
	newLeaf.m_FirstShadow = m_ShadowsInLeaf.InvalidIndex();
	memset( newLeaf.m_pSubSystemData, 0, sizeof( newLeaf.m_pSubSystemData ) );
	newLeaf.m_FirstDetailProp = 0;
	newLeaf.m_DetailPropCount = 0;
	newLeaf.m_DetailPropRenderFrame = -1;
	while ( --leafCount >= 0 )
	{
		m_Leaf.AddToTail( newLeaf );
	}
}

void CClientLeafSystem::LevelShutdownPreEntity()
{
}

void CClientLeafSystem::LevelShutdownPostEntity()
{
	m_nAlternateSortCount = 0;
	m_ViewModels.Purge();
	m_Renderables.Purge();
	m_RenderablesInLeaf.Purge();
	m_DynamicSunBands.Purge();
	++m_StaticCasterRevision;
	m_Shadows.Purge();

	// delete subsystem data
	for( int i = 0; i < m_Leaf.Count() ; i++ )
	{
		for( int j = 0 ; j < ARRAYSIZE( m_Leaf[i].m_pSubSystemData ) ; j++ )
		{
			if ( m_Leaf[i].m_pSubSystemData[j] )
			{
				delete m_Leaf[i].m_pSubSystemData[j];
				m_Leaf[i].m_pSubSystemData[j] = NULL;
			}
		}
	}
	m_Leaf.Purge();
	m_ShadowsInLeaf.Purge();
	m_ShadowsOnRenderable.Purge();
	m_DirtyRenderables.Purge();
	m_UnlinkedShadowCasters.Purge();
	m_ShadowCasters[0].Purge();
	m_ShadowCasters[1].Purge();
	m_ShadowCasterMaterials.Purge();
	m_ShadowStaticProps.Purge();
	m_ShadowCasterQueryStamp = 0;
	m_ShadowCasterCandidates.Purge();
	m_ShadowPropBounds.Purge();
	m_PropBoundsRevision = 0;
	m_SunLeaves.Purge();
	m_SunLeafRanks.Purge();
	m_OccupiedSunRanks.Resize( 0 );
	InvalidateShadowCasterQuery();
	m_bRecordShadowCasterCandidates = false;
}


//-----------------------------------------------------------------------------
// Computes a bloated bounding box to reduce insertions into the tree
//-----------------------------------------------------------------------------
#define BBOX_GRANULARITY 32.0f
#define MIN_SHRINK_VOLUME ( 32.0f * 32.0f * 32.0f )

void CClientLeafSystem::CalcRenderableWorldSpaceAABB_Bloated( const RenderableInfo_t &info, Vector &absMin, Vector &absMax )
{
	CalcRenderableWorldSpaceAABB_Fast( info.m_pRenderable, absMin, absMax );

	// Bloat bounds to avoid reinsertion into tree
	absMin.x = floor( absMin.x / BBOX_GRANULARITY ) * BBOX_GRANULARITY;
	absMin.y = floor( absMin.y / BBOX_GRANULARITY ) * BBOX_GRANULARITY;
	absMin.z = floor( absMin.z / BBOX_GRANULARITY ) * BBOX_GRANULARITY;

	absMax.x = ceil( absMax.x / BBOX_GRANULARITY ) * BBOX_GRANULARITY;
	absMax.y = ceil( absMax.y / BBOX_GRANULARITY ) * BBOX_GRANULARITY;
	absMax.z = ceil( absMax.z / BBOX_GRANULARITY ) * BBOX_GRANULARITY;

	// Optimization to make particle systems not re-insert themselves
	if ( info.m_Flags & RENDER_FLAGS_BLOAT_BOUNDS )
	{
		Vector vecTempMin, vecTempMax;
		VectorMin( info.m_vecBloatedAbsMins, absMin, vecTempMin );
		VectorMax( info.m_vecBloatedAbsMaxs, absMax, vecTempMax );
		float flTempVolume = ComputeVolume( vecTempMin, vecTempMax );
		float flCurrVolume = ComputeVolume( absMin, absMax );

		if ( ( flTempVolume <= MIN_SHRINK_VOLUME ) || ( flCurrVolume * 2.0f >= flTempVolume ) )
		{
			absMin = vecTempMin;
			absMax = vecTempMax;
		}
	}
}


//-----------------------------------------------------------------------------
// This is what happens before rendering a particular view
//-----------------------------------------------------------------------------
void CClientLeafSystem::PreRender()
{
//	Assert( m_DirtyRenderables.Count() == 0 );

	// FIXME: This should never need to happen here!
	// At the moment, it's necessary because of the horrid viewmodel/combatweapon
	// confusion in the code where a combat weapon changes its rendering model
	// per view.
	RecomputeRenderableLeaves();
}

// Use this to make sure we're not adding the same renderables to the list while we're going through and re-inserting them into the clientleafsystem
static bool s_bIsInRecomputeRenderableLeaves = false;

void CClientLeafSystem::RecomputeRenderableLeaves()
{
	VPROF_BUDGET( "CClientLeafSystem::RecomputeRenderableLeaves", VPROF_BUDGETGROUP_CLIENTLEAFSYSTEM );

//	MiniProfilerGuard mpGuard(&g_mpRecomputeLeaves);
	int i;
	int nIterations = 0;

	bool bDebugLeafSystem = !IsX360() && cl_leafsystemvis.GetBool();

	Vector absMins, absMaxs;
	while ( m_DirtyRenderables.Count() )
	{
		if ( ++nIterations > 10 )
		{
			Warning( "Too many dirty renderables!\n" );
			break;
		}

		s_bIsInRecomputeRenderableLeaves = true;

		int nDirty = m_DirtyRenderables.Count();
		for ( i = nDirty; --i >= 0; )
		{
			ClientRenderHandle_t handle = m_DirtyRenderables[i];
			RenderableInfo_t &info = m_Renderables[ handle ];

			Assert( info.m_Flags & RENDER_FLAGS_HASCHANGED );

			// See note below
			info.m_Flags &= ~RENDER_FLAGS_HASCHANGED;

			if ( ( info.m_Flags & RENDER_FLAGS_RENDER_WITH_VIEWMODELS ) == 0 )
			{
				CalcRenderableWorldSpaceAABB_Bloated( info, absMins, absMaxs );
				if ( absMins != info.m_vecBloatedAbsMins || absMaxs != info.m_vecBloatedAbsMaxs )
				{
					// Update position in leaf system
					RemoveFromTree( handle );
					InsertIntoTree( m_DirtyRenderables[i], absMins, absMaxs );
					if ( bDebugLeafSystem )
					{
						debugoverlay->AddBoxOverlay( vec3_origin, absMins, absMaxs, QAngle( 0, 0, 0 ), 0, 255, 0, 0, 0 );
					}
				}
			}
			UpdateUnlinkedShadowCaster( handle );
			// Entity setters notify before committing their transform. Sample bounds
			// only at this flush or in the shadow query, never from the notification.
			UpdateShadowCasterBounds( handle );
		}

		s_bIsInRecomputeRenderableLeaves = false;

		// NOTE: If we get the following error displayed in the console spew
		//       "Re-entrancy found in CClientLeafSystem::RenderableChanged\n"
		//		 We'll have to reenable this code and remove the line that
		//		 removes the RENDER_FLAGS_HASCHANGED in the loop above.
		/*
		for ( i = nDirty; --i >= 0; )
		{
			// Cache off the area it's sitting in.
			ClientRenderHandle_t handle = m_DirtyRenderables[i];
			RenderableInfo_t& renderable = m_Renderables[ handle ];

			renderable.m_Flags &= ~RENDER_FLAGS_HASCHANGED;
		}
		*/

		m_DirtyRenderables.RemoveMultiple( 0, nDirty );
	}
}


//-----------------------------------------------------------------------------
// Creates a new renderable
//-----------------------------------------------------------------------------
void CClientLeafSystem::CreateRenderableHandle( IClientRenderable* pRenderable, bool bRenderWithViewModels, RenderableTranslucencyType_t nType, RenderableModelType_t nModelType, uint32 nSplitscreenEnabled )
{
	Assert( pRenderable );
	Assert( pRenderable->RenderHandle() == INVALID_CLIENT_RENDER_HANDLE );
	InvalidateShadowCasterQuery();
	ShadowMapsDX12_InvalidateCasterRegistration( pRenderable );

	ClientRenderHandle_t handle = m_Renderables.AddToTail();
	RenderableInfo_t &info = m_Renderables[handle];

	if ( nModelType == RENDERABLE_MODEL_UNKNOWN_TYPE )
	{
		int nType = modelinfo->GetModelType( pRenderable->GetModel() );
		switch( nType )
		{
		default: nModelType = RENDERABLE_MODEL_ENTITY; break;
		case mod_brush: nModelType = RENDERABLE_MODEL_BRUSH; break;
		case mod_studio: nModelType = RENDERABLE_MODEL_STUDIOMDL; break;
		}
	}

#ifdef _DEBUG
	// We need to know if it's a brush model for shadows
	int modelType = modelinfo->GetModelType( pRenderable->GetModel() );
	switch ( modelType )
	{
	case mod_brush: Assert( nModelType == RENDERABLE_MODEL_BRUSH ); break;
	case mod_studio: Assert( nModelType == RENDERABLE_MODEL_STUDIOMDL || nModelType == RENDERABLE_MODEL_STATIC_PROP ); break;
	case mod_sprite: default: Assert( nModelType == RENDERABLE_MODEL_ENTITY ); break;
	}
#endif

	info.m_pRenderable = pRenderable;
	info.m_pAlphaProperty = static_cast< CClientAlphaProperty* >( pRenderable->GetIClientUnknown()->GetClientAlphaProperty() );
	info.m_FirstShadow = m_ShadowsOnRenderable.InvalidIndex();
	info.m_LeafList = m_RenderablesInLeaf.InvalidIndex();
	info.m_Flags = 0;
	// The C++ prop identity is stable for this registration. Model type and visibility remain live, since networked
	// props can change both.
	C_BaseEntity *pEntity = pRenderable->GetIClientUnknown()->GetBaseEntity();
	if ( pEntity && dynamic_cast< C_BreakableProp * >( pEntity ) )
		info.m_Flags |= RENDER_FLAGS_PROP;
	// Only direct registrations with known bounds methods may opt in, never derived or custom draws.
	info.m_ShadowBoundsKind = SHADOW_BOUNDS_LIVE;
	info.m_pShadowBoundsModel = nullptr;
	if ( pEntity && static_cast<IClientRenderable *>( pEntity ) == pRenderable )
	{
		const std::type_info &type = typeid( *pEntity );
		if ( type == typeid( C_BaseAnimating ) || type == typeid( C_BreakableProp ) ||
			 type == typeid( C_DynamicProp ) || type == typeid( C_BasePropDoor ) || type == typeid( C_PhysicsProp ) )
			info.m_ShadowBoundsKind = SHADOW_BOUNDS_STUDIO;
		else if ( type == typeid( C_BaseEntity ) || type == typeid( C_BaseDoor )
#if defined( L4D2 )
			|| type == typeid( C_FuncBrush )
#endif
			)
			info.m_ShadowBoundsKind = SHADOW_BOUNDS_BRUSH;
	}
	info.m_nRenderFrame = -1;
	info.m_EnumCount = 0;
	info.m_nSplitscreenEnabled = nSplitscreenEnabled & 0x3;
	info.m_nTranslucencyType = nType;
	info.m_nModelType = nModelType;
	info.m_vecBloatedAbsMins.Init( FLT_MAX, FLT_MAX, FLT_MAX );
	info.m_vecBloatedAbsMaxs.Init( -FLT_MAX, -FLT_MAX, -FLT_MAX );
	info.m_vecAbsMins.Init();
	info.m_vecAbsMaxs.Init();
	info.m_FirstSunRank = -1;
	info.m_ShadowCasterTestStamp = 0;
	info.m_ShadowCasterReportStamp = 0;
	info.m_UnlinkedShadowCasterIndex = -1;
	info.m_ShadowStaticPropIndex = -1;
	info.m_bShadowCasterBoundsValid = false;
	info.m_bUpdatingShadowCasterBounds = false;
	info.m_bShadowCasterBoundsDirty = true;
	if ( nModelType == RENDERABLE_MODEL_STATIC_PROP )
		++m_StaticCasterRevision;

	pRenderable->RenderHandle() = handle;
	RenderWithViewModels( handle, bRenderWithViewModels );

	// Reserve at registration time, not once per light.
	int nRenderableCount = m_Renderables.Count();
	if ( nRenderableCount > m_ShadowCasters[0].NumAllocated() )
	{
		int nCapacity = MAX( nRenderableCount, MAX( 1024, m_ShadowCasters[0].NumAllocated() * 2 ) );
		m_UnlinkedShadowCasters.EnsureCapacity( nCapacity );
		m_ShadowCasters[0].EnsureCapacity( nCapacity );
		m_ShadowCasters[1].EnsureCapacity( nCapacity );
		m_ShadowCasterCandidates.EnsureCapacity( nCapacity );
		m_ShadowPropBounds.EnsureCapacity( nCapacity );
	}
	UpdateUnlinkedShadowCaster( handle );
}


//-----------------------------------------------------------------------------
// Call this if the model changes
//-----------------------------------------------------------------------------
void CClientLeafSystem::SetTranslucencyType( ClientRenderHandle_t handle, RenderableTranslucencyType_t nType )
{
	if ( handle == INVALID_CLIENT_RENDER_HANDLE )
		return;

	RenderableInfo_t &info = m_Renderables[handle];
	if ( info.m_nTranslucencyType != nType )
	{
		InvalidateShadowCasterQuery();
		if ( IsStaticProp( info ) )
			++m_StaticCasterRevision;
		ShadowMapsDX12_InvalidateCasterRegistration( info.m_pRenderable );
	}
	info.m_nTranslucencyType = nType;
}

RenderableTranslucencyType_t CClientLeafSystem::GetTranslucencyType( ClientRenderHandle_t handle ) const
{
	if ( handle == INVALID_CLIENT_RENDER_HANDLE )
		return RENDERABLE_IS_OPAQUE;

	const RenderableInfo_t &info = m_Renderables[handle];
	return (RenderableTranslucencyType_t)info.m_nTranslucencyType;
}


void CClientLeafSystem::EnableSplitscreenRendering( ClientRenderHandle_t handle, uint32 nFlags )
{
	if ( handle == INVALID_CLIENT_RENDER_HANDLE )
		return;

	RenderableInfo_t &info = m_Renderables[handle];
	info.m_nSplitscreenEnabled = nFlags & 0x3;
}

void CClientLeafSystem::SetModelType( ClientRenderHandle_t handle, RenderableModelType_t nModelType )
{
	if ( handle == INVALID_CLIENT_RENDER_HANDLE )
		return;

	RenderableInfo_t &info = m_Renderables[handle];
	if ( nModelType == RENDERABLE_MODEL_UNKNOWN_TYPE )
	{
		int nType = modelinfo->GetModelType( info.m_pRenderable->GetModel() );
		switch( nType )
		{
		default: nModelType = RENDERABLE_MODEL_ENTITY; break;
		case mod_brush: nModelType = RENDERABLE_MODEL_BRUSH; break;
		case mod_studio: nModelType = RENDERABLE_MODEL_STUDIOMDL; break;
		}
	}

	if ( info.m_nModelType != nModelType )
	{
		info.m_nModelType = nModelType;
		RenderableChanged( handle );
	}
}

void CClientLeafSystem::EnableRendering( ClientRenderHandle_t handle, bool bEnable )
{
	if ( handle == INVALID_CLIENT_RENDER_HANDLE )
		return;

	RenderableInfo_t &info = m_Renderables[handle];
	if ( bEnable )
	{
		info.m_Flags &= ~RENDER_FLAGS_DISABLE_RENDERING;
	}
	else
	{
		info.m_Flags |= RENDER_FLAGS_DISABLE_RENDERING;
	}
}

void CClientLeafSystem::EnableBloatedBounds( ClientRenderHandle_t handle, bool bEnable )
{
	if ( handle == INVALID_CLIENT_RENDER_HANDLE )
		return;

	RenderableInfo_t &info = m_Renderables[handle];
	if ( bEnable )
	{
		info.m_Flags |= RENDER_FLAGS_BLOAT_BOUNDS;
	}
	else
	{
		if ( info.m_Flags & RENDER_FLAGS_BLOAT_BOUNDS )
		{
			info.m_Flags &= ~RENDER_FLAGS_BLOAT_BOUNDS;

			// Necessary to generate unbloated bounds later
			RenderableChanged( handle );
		}
	}
}

void CClientLeafSystem::DisableCachedRenderBounds( ClientRenderHandle_t handle, bool bDisable )
{
	if ( handle == INVALID_CLIENT_RENDER_HANDLE )
		return;

	RenderableInfo_t &info = m_Renderables[handle];
	if ( bDisable )
	{
		info.m_Flags |= RENDER_FLAGS_BOUNDS_ALWAYS_RECOMPUTE;
		info.m_pShadowBoundsModel = nullptr;
	}
	else
	{
		info.m_Flags &= ~RENDER_FLAGS_BOUNDS_ALWAYS_RECOMPUTE;
	}
}


//-----------------------------------------------------------------------------
// Use alternate translucent sorting algorithm (draw translucent objects in the furthest leaf they lie in)
//-----------------------------------------------------------------------------
void CClientLeafSystem::EnableAlternateSorting( ClientRenderHandle_t handle, bool bEnable )
{
	RenderableInfo_t &info = m_Renderables[handle];
	if ( bEnable )
	{
		if ( ( info.m_Flags & RENDER_FLAGS_ALTERNATE_SORTING ) == 0 )
		{
			++m_nAlternateSortCount;
			info.m_Flags |= RENDER_FLAGS_ALTERNATE_SORTING;
		}
	}
	else
	{
		if ( ( info.m_Flags & RENDER_FLAGS_ALTERNATE_SORTING ) != 0 )
		{
			--m_nAlternateSortCount;
			info.m_Flags &= ~RENDER_FLAGS_ALTERNATE_SORTING; 
		}
	}
}


//-----------------------------------------------------------------------------
// Should this render with viewmodels?
//-----------------------------------------------------------------------------
void CClientLeafSystem::RenderWithViewModels( ClientRenderHandle_t handle, bool bEnable )
{
	if ( handle == INVALID_CLIENT_RENDER_HANDLE )
		return;

	RenderableInfo_t &info = m_Renderables[handle];
	if ( bEnable )
	{
		if ( ( info.m_Flags & RENDER_FLAGS_RENDER_WITH_VIEWMODELS ) == 0 )
		{
			info.m_Flags |= RENDER_FLAGS_RENDER_WITH_VIEWMODELS;
			AddToViewModelList( handle );
			RemoveFromTree( handle );
		}
	}
	else
	{
		if ( ( info.m_Flags & RENDER_FLAGS_RENDER_WITH_VIEWMODELS ) != 0 )
		{
			info.m_Flags &= ~RENDER_FLAGS_RENDER_WITH_VIEWMODELS; 
			RemoveFromViewModelList( handle );
			RenderableChanged( handle );
		}
	}
}


bool CClientLeafSystem::IsRenderingWithViewModels( ClientRenderHandle_t handle ) const
{
	if ( handle == INVALID_CLIENT_RENDER_HANDLE )
		return false;
	return ( m_Renderables[handle].m_Flags & RENDER_FLAGS_RENDER_WITH_VIEWMODELS ) != 0;
}



//-----------------------------------------------------------------------------
// Add/remove renderable
//-----------------------------------------------------------------------------
void CClientLeafSystem::AddRenderable( IClientRenderable* pRenderable, bool bRenderWithViewModels, RenderableTranslucencyType_t nType, RenderableModelType_t nModelType, uint32 nSplitscreenEnabled )
{
	// force a relink we we try to draw it for the first time
	CreateRenderableHandle( pRenderable, bRenderWithViewModels, nType, nModelType, nSplitscreenEnabled );
	ClientRenderHandle_t handle = pRenderable->RenderHandle();
	RenderableChanged( handle );
}

void CClientLeafSystem::RemoveRenderable( ClientRenderHandle_t handle )
{
	// This can happen upon level shutdown
	if (!m_Renderables.IsValidIndex(handle))
		return;
	InvalidateShadowCasterQuery();
	ShadowMapsDX12_InvalidateCasterRegistration( m_Renderables[handle].m_pRenderable );

	// Invalidate both the last observed bounds and the current bounds before unlinking.
	UpdateShadowCasterBounds( handle );

	// Reset the render handle in the entity.
	IClientRenderable *pRenderable = m_Renderables[handle].m_pRenderable;
	Assert( handle == pRenderable->RenderHandle() );
	pRenderable->RenderHandle() = INVALID_CLIENT_RENDER_HANDLE;

	int nFlags = m_Renderables[handle].m_Flags;
	if ( nFlags & RENDER_FLAGS_ALTERNATE_SORTING )
	{
		--m_nAlternateSortCount;
	}

	// Remove the renderable from the dirty list
	if ( nFlags & RENDER_FLAGS_HASCHANGED )
	{
		// NOTE: This isn't particularly fast (linear search),
		// but I'm assuming it's an unusual case where we remove 
		// renderables that are changing or that m_DirtyRenderables usually
		// only has a couple entries
		int i = m_DirtyRenderables.Find( handle );
		Assert( i != m_DirtyRenderables.InvalidIndex() );
		m_DirtyRenderables.FastRemove( i ); 
	}

	if ( IsRenderingWithViewModels( handle ) )
	{
		RemoveFromViewModelList( handle );
	}

	RemoveFromTree( handle );
	RemoveUnlinkedShadowCaster( handle );
	m_Renderables.Remove( handle );
}


int CClientLeafSystem::GetRenderableLeaves( ClientRenderHandle_t handle, int leaves[128] )
{
	if ( !m_Renderables.IsValidIndex( handle ) )
		return -1;

	RenderableInfo_t *pRenderable = &m_Renderables[handle];
	if ( pRenderable->m_LeafList == m_RenderablesInLeaf.InvalidIndex() )
		return -1;

	int nLeaves = 0;
	for ( int i=m_RenderablesInLeaf.FirstBucket( handle ); i != m_RenderablesInLeaf.InvalidIndex(); i = m_RenderablesInLeaf.NextBucket( i ) )
	{
		leaves[nLeaves++] = m_RenderablesInLeaf.Bucket( i );
		if ( nLeaves >= 128 )
			break;
	}
	return nLeaves;
}


//-----------------------------------------------------------------------------
// Retrieve leaf handles to leaves a renderable is in
// the pOutLeaf parameter is filled with the leaf the renderable is in.
// If pInIterator is not specified, pOutLeaf is the first leaf in the list.
// if pInIterator is specified, that iterator is used to return the next leaf
// in the list in pOutLeaf.
// the pOutIterator parameter is filled with the iterater which index to the pOutLeaf returned.
//
// Returns false on failure cases where pOutLeaf will be invalid. CHECK THE RETURN!
//-----------------------------------------------------------------------------
bool CClientLeafSystem::GetRenderableLeaf(ClientRenderHandle_t handle, int* pOutLeaf, const int* pInIterator /* = 0 */, int* pOutIterator /* = 0  */)
{
	// bail on invalid handle
	if ( !m_Renderables.IsValidIndex( handle ) )
		return false;

	// bail on no output value pointer
	if ( !pOutLeaf )
		return false;

	// an iterator was specified
	if ( pInIterator )
	{
		int iter = *pInIterator;

		// test for invalid iterator
		if ( iter == m_RenderablesInLeaf.InvalidIndex() )
			return false;

		int iterNext =  m_RenderablesInLeaf.NextBucket( iter );

		// test for end of list
		if ( iterNext == m_RenderablesInLeaf.InvalidIndex() )
			return false;

		// Give the caller the iterator used
		if ( pOutIterator )
		{
			*pOutIterator = iterNext;
		}
		
		// set output value to the next leaf
		*pOutLeaf = m_RenderablesInLeaf.Bucket( iterNext );

	}
	else // no iter param, give them the first bucket in the renderable's list
	{
		int iter = m_RenderablesInLeaf.FirstBucket( handle );

		if ( iter == m_RenderablesInLeaf.InvalidIndex() )
			return false;

		// Set output value to this leaf
		*pOutLeaf = m_RenderablesInLeaf.Bucket( iter );

		// give this iterator to caller
		if ( pOutIterator )
		{
			*pOutIterator = iter;
		}
		
	}
	
	return true;
}

bool CClientLeafSystem::IsRenderableInPVS( IClientRenderable *pRenderable )
{
	ClientRenderHandle_t handle = pRenderable->RenderHandle();
	int leaves[128];
	int nLeaves = GetRenderableLeaves( handle, leaves );
	if ( nLeaves == -1 )
		return false;

	// Ask the engine if this guy is visible.
	return render->AreAnyLeavesVisible( leaves, nLeaves );
}

void CClientLeafSystem::SetSubSystemDataInLeaf( int leaf, int nSubSystemIdx, CClientLeafSubSystemData *pData )
{
	assert( nSubSystemIdx < N_CLSUBSYSTEMS );
	if ( m_Leaf[leaf].m_pSubSystemData[nSubSystemIdx] )
		delete m_Leaf[leaf].m_pSubSystemData[nSubSystemIdx];
	m_Leaf[leaf].m_pSubSystemData[nSubSystemIdx] = pData;
}

CClientLeafSubSystemData *CClientLeafSystem::GetSubSystemDataInLeaf( int leaf, int nSubSystemIdx )
{
	assert( nSubSystemIdx < N_CLSUBSYSTEMS );
	return m_Leaf[leaf].m_pSubSystemData[nSubSystemIdx];
}

//-----------------------------------------------------------------------------
// Indicates which leaves detail objects are in
//-----------------------------------------------------------------------------
void CClientLeafSystem::SetDetailObjectsInLeaf( int leaf, int firstDetailObject,
											    int detailObjectCount )
{
	m_Leaf[leaf].m_FirstDetailProp = firstDetailObject;
	m_Leaf[leaf].m_DetailPropCount = detailObjectCount;
	if ( detailObjectCount )
		engine->SetLeafFlag( leaf, LEAF_FLAGS_CONTAINS_DETAILOBJECTS );	// for fast searches
}

//-----------------------------------------------------------------------------
// Returns the detail objects in a leaf
//-----------------------------------------------------------------------------
void CClientLeafSystem::GetDetailObjectsInLeaf( int leaf, int& firstDetailObject,
											    int& detailObjectCount )
{
	firstDetailObject = m_Leaf[leaf].m_FirstDetailProp;
	detailObjectCount = m_Leaf[leaf].m_DetailPropCount;
}


//-----------------------------------------------------------------------------
// Create/destroy shadows...
//-----------------------------------------------------------------------------
ClientLeafShadowHandle_t CClientLeafSystem::AddShadow( ClientShadowHandle_t userId, unsigned short flags )
{
	ClientLeafShadowHandle_t idx = m_Shadows.AddToTail();
	m_Shadows[idx].m_Shadow = userId;
	m_Shadows[idx].m_FirstLeaf = m_ShadowsInLeaf.InvalidIndex();
	m_Shadows[idx].m_FirstRenderable = m_ShadowsOnRenderable.InvalidIndex();
	m_Shadows[idx].m_EnumCount = 0;
	m_Shadows[idx].m_Flags = flags;
	return idx;
}

void CClientLeafSystem::RemoveShadow( ClientLeafShadowHandle_t handle )
{
	// Remove the shadow from all leaves + renderables...
	RemoveShadowFromLeaves( handle );
	RemoveShadowFromRenderables( handle );

	// Blow away the handle
	m_Shadows.Remove( handle );
}


//-----------------------------------------------------------------------------
// Adds a shadow to a leaf/removes shadow from renderable
//-----------------------------------------------------------------------------
inline bool CClientLeafSystem::ShouldRenderableReceiveShadow( ClientRenderHandle_t renderHandle, int nShadowFlags )
{
	RenderableInfo_t &renderable = m_Renderables[renderHandle];
	if ( renderable.m_nModelType == RENDERABLE_MODEL_ENTITY )
		return false;

	return renderable.m_pRenderable->ShouldReceiveProjectedTextures( nShadowFlags );
}


//-----------------------------------------------------------------------------
// Adds a shadow to a leaf/removes shadow from renderable
//-----------------------------------------------------------------------------
void CClientLeafSystem::AddShadowToRenderable( ClientRenderHandle_t renderHandle, 
										ClientLeafShadowHandle_t shadowHandle )
{
	// Check if this renderable receives the type of projected texture that shadowHandle refers to.
	int nShadowFlags = m_Shadows[shadowHandle].m_Flags;
	if ( !ShouldRenderableReceiveShadow( renderHandle, nShadowFlags ) )
		return;

	m_ShadowsOnRenderable.AddElementToBucket( renderHandle, shadowHandle );

	// Also, do some stuff specific to the particular types of renderables
#if 0
	// If the renderable is a brush model, then add this shadow to it
	IClientRenderable* pRenderable = m_Renderables[renderHandle].m_pRenderable;
	switch( m_Renderables[renderHandle].m_nModelType )
	{
	case RENDERABLE_MODEL_BRUSH:
		g_pClientShadowMgr->AddShadowToReceiver( m_Shadows[shadowHandle].m_Shadow,
			pRenderable, SHADOW_RECEIVER_BRUSH_MODEL );
		break;

	case RENDERABLE_MODEL_STATIC_PROP:
		g_pClientShadowMgr->AddShadowToReceiver( m_Shadows[shadowHandle].m_Shadow,
			pRenderable, SHADOW_RECEIVER_STATIC_PROP );
		break;

	case RENDERABLE_MODEL_STUDIOMDL:
		g_pClientShadowMgr->AddShadowToReceiver( m_Shadows[shadowHandle].m_Shadow,
			pRenderable, SHADOW_RECEIVER_STUDIO_MODEL );
		break;
	}
#else
	// Do AddShadowToReceiver to avoid branching
	static const byte arrRecvType[0x4] = {
		0,
		SHADOW_RECEIVER_STUDIO_MODEL,
		SHADOW_RECEIVER_STATIC_PROP,
		SHADOW_RECEIVER_BRUSH_MODEL
	};
	COMPILE_TIME_ASSERT( RENDERABLE_MODEL_STUDIOMDL == 1 );
	COMPILE_TIME_ASSERT( RENDERABLE_MODEL_STATIC_PROP == 2 );
	COMPILE_TIME_ASSERT( RENDERABLE_MODEL_BRUSH == 3 );

	RenderableInfo_t const &ri = m_Renderables[renderHandle];
	if ( ri.m_nModelType < ARRAYSIZE( arrRecvType ) )
	{
		g_pClientShadowMgr->AddShadowToReceiver(
			m_Shadows[shadowHandle].m_Shadow,
			ri.m_pRenderable,
			( ShadowReceiver_t ) arrRecvType[ ri.m_nModelType ] );
	}
#endif
}

void CClientLeafSystem::RemoveShadowFromRenderables( ClientLeafShadowHandle_t handle )
{
	m_ShadowsOnRenderable.RemoveElement( handle );
}


//-----------------------------------------------------------------------------
// Adds a shadow to a leaf/removes shadow from leaf
//-----------------------------------------------------------------------------
void CClientLeafSystem::AddShadowToLeaf( int leaf, ClientLeafShadowHandle_t shadow, bool bFlashlight )
{
	m_ShadowsInLeaf.AddElementToBucket( leaf, shadow ); 

	if ( !( bFlashlight || r_shadows_on_renderables_enable.GetBool() ) )
	{
		return;
	}

	// Add the shadow exactly once to all renderables in the leaf
	unsigned short i = m_RenderablesInLeaf.FirstElement( leaf );
	while ( i != m_RenderablesInLeaf.InvalidIndex() )
	{
		ClientRenderHandle_t renderable = m_RenderablesInLeaf.Element(i);
		RenderableInfo_t& info = m_Renderables[renderable];

		// Add each shadow exactly once to each renderable
		if (info.m_EnumCount != m_ShadowEnum)
		{
			AddShadowToRenderable( renderable, shadow );
			info.m_EnumCount = m_ShadowEnum;
		}

		i = m_RenderablesInLeaf.NextElement(i);
	}
}

void CClientLeafSystem::RemoveShadowFromLeaves( ClientLeafShadowHandle_t handle )
{
	m_ShadowsInLeaf.RemoveElement( handle );
}


//-----------------------------------------------------------------------------
// Adds a shadow to all leaves listed
//-----------------------------------------------------------------------------
void CClientLeafSystem::ProjectShadow( ClientLeafShadowHandle_t handle, int nLeafCount, const int *pLeafList )
{
	// Remove the shadow from any leaves it current exists in
	RemoveShadowFromLeaves( handle );
	RemoveShadowFromRenderables( handle );

	Assert( ( m_Shadows[handle].m_Flags & SHADOW_FLAGS_PROJECTED_TEXTURE_TYPE_MASK ) == SHADOW_FLAGS_SHADOW );

	// This will help us to avoid adding the shadow multiple times to a renderable
	++m_ShadowEnum;

	for ( int i = 0; i < nLeafCount; ++i )
	{
		AddShadowToLeaf( pLeafList[i], handle, false );
	}
}

void CClientLeafSystem::ProjectFlashlight( ClientLeafShadowHandle_t handle, int nLeafCount, const int *pLeafList )
{
	VPROF_BUDGET( "CClientLeafSystem::ProjectFlashlight", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );

	// Remove the shadow from any leaves it current exists in
	RemoveShadowFromLeaves( handle );
	RemoveShadowFromRenderables( handle );

	Assert( ( m_Shadows[handle].m_Flags & SHADOW_FLAGS_PROJECTED_TEXTURE_TYPE_MASK ) == SHADOW_FLAGS_FLASHLIGHT );
	
	// This will help us to avoid adding the shadow multiple times to a renderable
	++m_ShadowEnum;

	for ( int i = 0; i < nLeafCount; ++i )
	{
		AddShadowToLeaf( pLeafList[i], handle, true );
	}
}


//-----------------------------------------------------------------------------
// Find all shadow casters in a set of leaves
//-----------------------------------------------------------------------------
void CClientLeafSystem::EnumerateShadowsInLeaves( int leafCount, WorldListLeafData_t* pLeaves, IClientLeafShadowEnum* pEnum )
{
	if (leafCount == 0)
		return;

	// This will help us to avoid enumerating the shadow multiple times
	++m_ShadowEnum;

	for (int i = 0; i < leafCount; ++i)
	{
		int leaf = pLeaves[i].leafIndex;

		unsigned short j = m_ShadowsInLeaf.FirstElement( leaf );
		while ( j != m_ShadowsInLeaf.InvalidIndex() )
		{
			ClientLeafShadowHandle_t shadow = m_ShadowsInLeaf.Element(j);
			ShadowInfo_t& info = m_Shadows[shadow];

			if (info.m_EnumCount != m_ShadowEnum)
			{
				pEnum->EnumShadow(info.m_Shadow);
				info.m_EnumCount = m_ShadowEnum;
			}

			j = m_ShadowsInLeaf.NextElement(j);
		}
	}
}


//-----------------------------------------------------------------------------
// Adds a renderable to a leaf
//-----------------------------------------------------------------------------
void CClientLeafSystem::AddRenderableToLeaf( int leaf, ClientRenderHandle_t renderable, bool bReceiveShadows )
{
#ifdef VALIDATE_CLIENT_LEAF_SYSTEM
	m_RenderablesInLeaf.ValidateAddElementToBucket( leaf, renderable );
#endif
	m_RenderablesInLeaf.AddElementToBucket( leaf, renderable );
	InvalidateShadowCasterQuery();
	const bool isStatic = IsStaticProp( m_Renderables[renderable] );
	if ( isStatic )
		++m_StaticCasterRevision;
	if ( m_SunLeafRanks.Count() && m_SunLeafRanks[leaf] >= 0 )
	{
		const int rank = m_SunLeafRanks[leaf];
		m_OccupiedSunRanks.Set( rank );
		int &first = m_Renderables[renderable].m_FirstSunRank;
		if ( !isStatic && ( first < 0 || rank < first ) )
		{
			UnlinkDynamicSunCaster( renderable );
			first = rank;
			auto &band = m_DynamicSunBands[rank / SUN_RANK_BAND];
			const SunEntry_t entry = { renderable, uint8( rank % SUN_RANK_BAND ) };
			// AddElementToBucket prepends within a leaf, so insert before ties.
			int i = 0;
			while ( i < band.Count() && band[i].offset < entry.offset ) ++i;
			band.InsertBefore( i, entry );
			++m_SunOrderRevision;
		}
	}
	RemoveUnlinkedShadowCaster( renderable );

	bool bShadowsOnRenderables = r_shadows_on_renderables_enable.GetBool();

	if ( !bReceiveShadows )
	{
		return;
	}

	if ( bShadowsOnRenderables )
	{
		// skipping this code entirely is only safe with single-pass flashlight (i.e. on the 360)

		// Add all shadows in the leaf to the renderable...
		unsigned short i = m_ShadowsInLeaf.FirstElement( leaf );
		while ( i != m_ShadowsInLeaf.InvalidIndex() )
		{
			ClientLeafShadowHandle_t shadow = m_ShadowsInLeaf.Element(i);
			ShadowInfo_t& info = m_Shadows[shadow];

			// Add each shadow exactly once to each renderable
			if ( info.m_EnumCount != m_ShadowEnum )
			{
				AddShadowToRenderable( renderable, shadow );
				info.m_EnumCount = m_ShadowEnum;
			}

			i = m_ShadowsInLeaf.NextElement(i);
		}
	}
	else if ( /*!bShadowsOnRenderables &&*/ IsPC() )
	{
		// for non-singlepass flashlight (i.e. PC) we need to still add all flashlights to the renderable
		
		// Add all flashlights in the leaf to the renderable...
		unsigned short i = m_ShadowsInLeaf.FirstElement( leaf );
		while ( i != m_ShadowsInLeaf.InvalidIndex() )
		{
			ClientLeafShadowHandle_t shadow = m_ShadowsInLeaf.Element(i);
			ShadowInfo_t& info = m_Shadows[shadow];

			// Add each flashlight exactly once to each renderable
			if ( ( info.m_Flags & SHADOW_FLAGS_FLASHLIGHT ) && ( info.m_EnumCount != m_ShadowEnum ) )
			{
				AddShadowToRenderable( renderable, shadow );
				info.m_EnumCount = m_ShadowEnum;
			}

			i = m_ShadowsInLeaf.NextElement(i);
		}
	}
}


//-----------------------------------------------------------------------------
// Adds a renderable to a set of leaves
//-----------------------------------------------------------------------------
void CClientLeafSystem::AddRenderableToLeaves( ClientRenderHandle_t handle, int nLeafCount, unsigned short *pLeaves, bool bReceiveShadows )
{ 
	for (int j = 0; j < nLeafCount; ++j)
	{
		AddRenderableToLeaf( pLeaves[j], handle, bReceiveShadows ); 
	}

	m_Renderables[handle].m_Area = engine->GetLeavesArea( pLeaves, nLeafCount );
	UpdateUnlinkedShadowCaster( handle );
}

void CClientLeafSystem::AddRenderableToLeaves( ClientRenderHandle_t handle, int nLeafCount, unsigned short *pLeaves )
{ 
	bool bReceiveShadows = ShouldRenderableReceiveShadow( handle, SHADOW_FLAGS_PROJECTED_TEXTURE_TYPE_MASK );
	AddRenderableToLeaves( handle, nLeafCount, pLeaves, bReceiveShadows );
}


//-----------------------------------------------------------------------------
// Inserts an element into the tree
//-----------------------------------------------------------------------------
bool CClientLeafSystem::EnumerateLeaf( int leaf, intp context )
{
	EnumResultList_t *pList = (EnumResultList_t *)context;
	if ( ThreadInMainThread() )
	{
		bool bReceiveShadows = ShouldRenderableReceiveShadow( pList->handle, SHADOW_FLAGS_PROJECTED_TEXTURE_TYPE_MASK );
		AddRenderableToLeaf( leaf, pList->handle, bReceiveShadows );
	}
	else
	{
		EnumResult_t *p = new EnumResult_t;
		p->leaf = leaf;
		p->pNext = pList->pHead;
		pList->pHead = p;
	}
	return true;
}

void CClientLeafSystem::InsertIntoTree( ClientRenderHandle_t &handle, const Vector &absMins, const Vector &absMaxs )
{
	// NOTE: The render bounds here are relative to the renderable's coordinate system
	RenderableInfo_t &info = m_Renderables[handle];
	Assert( absMins.IsValid() && absMaxs.IsValid() );

	Assert( ( info.m_Flags & RENDER_FLAGS_RENDER_WITH_VIEWMODELS ) == 0 );
	Assert( ThreadInMainThread() );

	info.m_vecBloatedAbsMins = absMins;
	info.m_vecBloatedAbsMaxs = absMaxs;

	// When we insert into the tree, increase the shadow enumerator
	// to make sure each shadow is added exactly once to each renderable
	m_ShadowEnum++;
	unsigned short leafList[1024];
	ISpatialQuery* pQuery = engine->GetBSPTreeQuery();
	int leafCount = pQuery->ListLeavesInBox( absMins, absMaxs, leafList, ARRAYSIZE(leafList) );
	bool bReceiveShadows = ShouldRenderableReceiveShadow( handle, SHADOW_FLAGS_PROJECTED_TEXTURE_TYPE_MASK );

	if ( !IsX360() && cl_leafsystemvis.GetBool() )
	{
		char pTemp[256];
		const char *pClassName = "<unknown renderable>";
		C_BaseEntity *pEnt = info.m_pRenderable->GetIClientUnknown()->GetBaseEntity();
		if ( pEnt )
		{
			pClassName = pEnt->GetClassname();
		}
		else
		{
			CNewParticleEffect *pEffect = dynamic_cast< CNewParticleEffect*>( info.m_pRenderable );
			if ( pEffect )
			{
				Q_snprintf( pTemp, sizeof(pTemp), "ps: %s", pEffect->GetName() );
				pClassName = pTemp;
			}
			else if ( dynamic_cast< CParticleEffectBinding* >( info.m_pRenderable ) )
			{
				pClassName = "<old particle system>";
			}
		}

		con_nprint_t np;
		np.time_to_live = 0.1f;
		np.fixed_width_font = true;
		np.color[0] = 1.0;
		np.color[1] = 0.8;
		np.color[2] = 0.1;
		np.index = m_nDebugIndex++;

		engine->Con_NXPrintf( &np, "%s", pClassName );
	}

	AddRenderableToLeaves( handle, leafCount, leafList, bReceiveShadows );
	UpdateUnlinkedShadowCaster( handle );
	// Entity setters notify before committing their transform. Sample bounds
	// only at this flush or in the shadow query, never from the notification.
	UpdateShadowCasterBounds( handle );
}

//-----------------------------------------------------------------------------
// Removes an element from the tree
//-----------------------------------------------------------------------------
void CClientLeafSystem::RemoveFromTree( ClientRenderHandle_t handle )
{
	InvalidateShadowCasterQuery();
	if ( IsStaticProp( m_Renderables[handle] ) )
		++m_StaticCasterRevision;
	UnlinkDynamicSunCaster( handle );
	m_RenderablesInLeaf.RemoveElement( handle );
	UpdateUnlinkedShadowCaster( handle );

	// Remove all shadows cast onto the object
	m_ShadowsOnRenderable.RemoveBucket( handle );

	switch( m_Renderables[handle].m_nModelType )
	{
	case RENDERABLE_MODEL_BRUSH:
		g_pClientShadowMgr->RemoveAllShadowsFromReceiver( 
			m_Renderables[handle].m_pRenderable, SHADOW_RECEIVER_BRUSH_MODEL );
		break;

	case RENDERABLE_MODEL_STATIC_PROP:
		g_pClientShadowMgr->RemoveAllShadowsFromReceiver( 
			m_Renderables[handle].m_pRenderable, SHADOW_RECEIVER_STATIC_PROP );
		break;

	case RENDERABLE_MODEL_STUDIOMDL:
		g_pClientShadowMgr->RemoveAllShadowsFromReceiver( 
			m_Renderables[handle].m_pRenderable, SHADOW_RECEIVER_STUDIO_MODEL );
		break;
	}

}


//-----------------------------------------------------------------------------
// Call this when the renderable moves
//-----------------------------------------------------------------------------
void CClientLeafSystem::RenderableChanged( ClientRenderHandle_t handle )
{
	// This should not be called during view rendering
//	Assert( !m_bDisableLeafReinsertion );

	Assert ( handle != INVALID_CLIENT_RENDER_HANDLE );
	Assert( m_Renderables.IsValidIndex( handle ) );
	if ( !m_Renderables.IsValidIndex( handle ) )
		return;

	RenderableInfo_t &info = m_Renderables[handle]; 
	LOCAL_THREAD_LOCK();
	InvalidateShadowCasterQuery();
	if ( IsStaticProp( info ) )
		++m_StaticCasterRevision;
	info.m_Flags &= ~RENDER_FLAGS_BOUNDS_VALID;
	if ( ( info.m_Flags & RENDER_FLAGS_HASCHANGED ) == 0 )
	{
		info.m_Flags |= RENDER_FLAGS_HASCHANGED;
		m_DirtyRenderables.AddToTail( handle );
	}
//#if _DEBUG
	else
	{
		if ( s_bIsInRecomputeRenderableLeaves )
		{
			Warning( "------------------------------------------------------------\n" );
			Warning( "------------------------------------------------------------\n" );
			Warning( "------------------------------------------------------------\n" );
			Warning( "------------------------------------------------------------\n" );
			Warning( "Re-entrancy found in CClientLeafSystem::RenderableChanged\n" );
			Warning( "Contact Shanon or Brian\n" );
			Warning( "------------------------------------------------------------\n" );
			Warning( "------------------------------------------------------------\n" );
			Warning( "------------------------------------------------------------\n" );
			Warning( "------------------------------------------------------------\n" );
		}
		// It had better be in the list
		Assert( m_DirtyRenderables.Find( handle ) != m_DirtyRenderables.InvalidIndex() );
	}
//#endif
	UpdateUnlinkedShadowCaster( handle );
	// Sampling here can clear a parent's dirty absolute transform before its
	// setter commits the local value. Preserve pose-only changes for the flush.
	info.m_bShadowCasterBoundsDirty = true;
}

//-----------------------------------------------------------------------------
// Runtime shadow-map caster bookkeeping and spatial enumeration, independent of the camera render lists.
//-----------------------------------------------------------------------------
void CClientLeafSystem::RemoveUnlinkedShadowCaster( ClientRenderHandle_t handle )
{
	RenderableInfo_t &info = m_Renderables[handle];
	int index = info.m_UnlinkedShadowCasterIndex;
	if ( index < 0 )
		return;

	ClientRenderHandle_t tail = m_UnlinkedShadowCasters.Tail();
	m_UnlinkedShadowCasters.FastRemove( index );
	if ( index < m_UnlinkedShadowCasters.Count() )
	{
		m_Renderables[tail].m_UnlinkedShadowCasterIndex = index;
	}
	info.m_UnlinkedShadowCasterIndex = -1;
	InvalidateShadowCasterQuery();
}

void CClientLeafSystem::UpdateUnlinkedShadowCaster( ClientRenderHandle_t handle )
{
	RenderableInfo_t &info = m_Renderables[handle];
	if ( info.m_LeafList != m_RenderablesInLeaf.InvalidIndex() )
	{
		RemoveUnlinkedShadowCaster( handle );
	}
	else if ( info.m_UnlinkedShadowCasterIndex < 0 )
	{
		info.m_UnlinkedShadowCasterIndex = m_UnlinkedShadowCasters.AddToTail( handle );
		InvalidateShadowCasterQuery();
	}
}

void CClientLeafSystem::UpdateShadowCasterBounds( ClientRenderHandle_t handle )
{
	if ( !ShadowMapsDX12_PacketsActive() )
		return;
	if ( !m_Renderables[handle].m_bShadowCasterBoundsDirty && m_Renderables[handle].m_bShadowCasterBoundsValid )
		return;
	if ( !IsEligibleShadowCaster( handle ) )
		return;

	// Following actors can set up their parent's bones while obtaining world bounds.
	// A nested RenderableChanged still marks the registration dirty, but must not recurse.
	if ( m_Renderables[handle].m_bUpdatingShadowCasterBounds )
		return;

	IClientRenderable *pRenderable = m_Renderables[handle].m_pRenderable;
	m_Renderables[handle].m_bUpdatingShadowCasterBounds = true;
	// A nested notification must survive this sample for a later refresh.
	m_Renderables[handle].m_bShadowCasterBoundsDirty = false;
	Vector newMins, newMaxs;
	CalcRenderableWorldSpaceAABB( pRenderable, newMins, newMaxs );

	// World-bound callbacks may allocate registrations. Do not retain a linked-list
	// element reference across them (its backing storage can move).
	if ( !m_Renderables.IsValidIndex( handle ) || m_Renderables[handle].m_pRenderable != pRenderable )
		return;
	m_Renderables[handle].m_bUpdatingShadowCasterBounds = false;
	RecordShadowCasterBounds( handle, newMins, newMaxs );
}

void CClientLeafSystem::RecordShadowCasterBounds( ClientRenderHandle_t handle, const Vector &mins, const Vector &maxs )
{
	if ( !ShadowMapsDX12_PacketsActive() )
		return;
	InvalidateShadowCasterQuery();

	RenderableInfo_t &info = m_Renderables[handle];
	Vector oldMins = info.m_bShadowCasterBoundsValid ? info.m_ShadowCasterMins : mins;
	Vector oldMaxs = info.m_bShadowCasterBoundsValid ? info.m_ShadowCasterMaxs : maxs;
	info.m_ShadowCasterMins = mins;
	info.m_ShadowCasterMaxs = maxs;
	info.m_bShadowCasterBoundsValid = true;
	info.m_pShadowBoundsModel = nullptr;
	// Deliberately notify even for identical bounds: animation/alpha changes can
	// alter a silhouette without altering the root's bounding box.
	ShadowMapsDX12_OnCasterMoved( info.m_pRenderable, oldMins, oldMaxs, mins, maxs );
}

bool CClientLeafSystem::IsEligibleShadowCaster( ClientRenderHandle_t handle )
{
	if ( handle == DETAIL_PROP_RENDER_HANDLE || !m_Renderables.IsValidIndex( handle ) )
		return false;

	const RenderableInfo_t &info = m_Renderables[handle];
	IClientRenderable *pRenderable = info.m_pRenderable;
	const int flags = info.m_Flags;
	if ( !pRenderable || pRenderable->RenderHandle() == DETAIL_PROP_RENDER_HANDLE || ( flags & RENDER_FLAGS_RENDER_WITH_VIEWMODELS ) )
		return false;

	IClientUnknown *pUnknown = pRenderable->GetIClientUnknown();
	C_BaseEntity *pEntity = pUnknown ? pUnknown->GetBaseEntity() : NULL;
	if ( pEntity && pEntity->IsEffectActive( EF_NODRAW ) )
		return false;
	if ( ( flags & RENDER_FLAGS_PROP ) && ( flags & RENDER_FLAGS_DISABLE_RENDERING ) )
		return false;

	const bool bStaticProp = IsStaticProp( info );
	const model_t *pModel = pRenderable->GetModel();
	// Ignore authored EF_NOSHADOW only for native depth and only for studio
	// props. Brush models and non-prop entities retain authored eligibility.
	if ( pEntity && pEntity->IsEffectActive( EF_NOSHADOW ) &&
		( !( flags & RENDER_FLAGS_PROP ) || !pModel || modelinfo->GetModelType( pModel ) != mod_studio ||
		  !ShadowMapsDX12_PacketsActive() ) )
		return false;

	if ( bStaticProp && ShadowMapsDX12_MapState().featureMap )
	{
		ICollideable *pCollideable = pUnknown ? pUnknown->GetCollideable() : NULL;
		// All static props can cast regardless of STATIC_PROP_NO_SHADOW.
		// Keep validating the live identity against the admitted receiver table.
		int index = info.m_ShadowStaticPropIndex;
		if ( !m_ShadowStaticProps.IsValidIndex( index ) || m_ShadowStaticProps.Element( index ) != pCollideable )
		{
			index = m_ShadowStaticProps.Find( pCollideable );
			m_Renderables[handle].m_ShadowStaticPropIndex = index;
		}
		if ( index == m_ShadowStaticProps.InvalidIndex() )
		{
			ShadowMapsDX12_RejectMap( SHADOWMAP_ERR_INVALID_METADATA ": static-prop caster identity is not in the admitted sprp table" );
			return false;
		}
	}

	if ( info.m_nTranslucencyType == RENDERABLE_IS_TWO_PASS )
		return true;

	// Do not use the ordinary render list or alpha fades here: distance-faded engine static props can be in the
	// translucent list while their materials are opaque.
	bool bTranslucent = pModel && modelinfo->IsTranslucent( pModel );
	if ( !bStaticProp )
		bTranslucent = bTranslucent || info.m_nTranslucencyType != RENDERABLE_IS_OPAQUE;
	if ( !bTranslucent )
		return true;

	// Most eligible registrations are opaque. Only resolve the additional
	// two-pass exceptions if the ordinary opaque test didn't admit this one.
	const int modelType = pModel ? modelinfo->GetModelType( pModel ) : mod_bad;
	if ( ( modelType == mod_studio || modelType == mod_brush ) && modelinfo->IsTranslucentTwoPass( pModel ) )
		return true;

	// Actual cutout materials have a depth path even if the registration is marked translucent. In particular,
	// ShadowCastType()==SHADOWS_NONE does not disqualify brush models; their ordinary brush depth draw does not use
	// projected shadows.
	if ( !pModel )
		return false;
	int nMaterials = modelinfo->GetModelMaterialCount( pModel );
	if ( nMaterials )
	{
		m_ShadowCasterMaterials.SetCount( nMaterials );
		modelinfo->GetModelMaterials( pModel, nMaterials, m_ShadowCasterMaterials.Base() );
	}
	else if ( modelType == mod_studio && ( bStaticProp || ( flags & RENDER_FLAGS_PROP ) ) && ShadowMapsDX12_PacketsActive() )
	{
		// The model-info count can be zero for a studio model whose
		// materials are all translucent, including alpha-tested fences.
		studiohdr_t *pStudio = modelinfo->GetStudiomodel( pModel );
		if ( pStudio && pStudio->numtextures > 0 )
		{
			m_ShadowCasterMaterials.SetCount( pStudio->numtextures );
			nMaterials = g_pStudioRender->GetMaterialListFromBodyAndSkin( modelinfo->GetCacheHandle( pModel ),
				pRenderable->GetSkin(), pRenderable->GetBody(), m_ShadowCasterMaterials.Count(), m_ShadowCasterMaterials.Base() );
		}
	}
	for ( int i = 0; i < nMaterials; ++i )
	{
		IMaterial *pMaterial = m_ShadowCasterMaterials[i];
		if ( pMaterial && !pMaterial->GetMaterialVarFlag( MATERIAL_VAR_NO_DRAW ) && pMaterial->IsAlphaTested() )
			return true;
	}
	return false;
}

static bool ShadowCasterIntersectsVolume( const Vector &mins, const Vector &maxs, const ShadowCasterVolume_t &volume )
{
	for ( int axis = 0; axis < 3; ++axis )
	{
		if ( maxs[axis] < volume.m_vecMins[axis] || mins[axis] > volume.m_vecMaxs[axis] )
			return false;
	}
	for ( int i = 0; i < volume.m_nPlaneCount; ++i )
	{
		const VPlane &plane = volume.m_Planes[i];
		Vector positiveVertex;
		for ( int axis = 0; axis < 3; ++axis )
		{
			positiveVertex[axis] = plane.m_Normal[axis] >= 0.0f ? maxs[axis] : mins[axis];
		}
		// Inward normals: only a box whose furthest vertex is behind the plane
		// is fully outside. Touching boxes and plane-straddling boxes participate.
		if ( plane.DistTo( positiveVertex ) < 0.0f )
			return false;
	}
	return true;
}

// Position and rotation changes dirty the leaf registration via InvalidatePhysicsRecursive.
// Scale can change independently. Hitbox bounds, ragdolls, attachments and cutouts stay live.
bool CClientLeafSystem::CanReuseShadowBounds( const RenderableInfo_t &info ) const
{
	const model_t *model = info.m_pShadowBoundsModel;
	if ( !model || info.m_bShadowCasterBoundsDirty || ( info.m_Flags & RENDER_FLAGS_HASCHANGED ) )
		return false;
	auto *entity = static_cast<C_BaseEntity *>( info.m_pRenderable );
	if ( entity->GetMoveParent() || entity->GetModel() != model ) return false;
	if ( info.m_ShadowBoundsKind == SHADOW_BOUNDS_STUDIO )
	{
		auto *anim = static_cast<C_BaseAnimating *>( entity );
		if ( anim->IsRagdoll() || anim->GetModelScale() != 1.f || anim->GetSequence() != info.m_ShadowSequence )
			return false;
	}
	return true;
}

void CClientLeafSystem::CollectShadowCaster( ClientRenderHandle_t handle, const ShadowCasterVolume_t &volume, int incremental )
{
	if ( handle == DETAIL_PROP_RENDER_HANDLE || !m_Renderables.IsValidIndex( handle ) )
		return;
	if ( m_Renderables[handle].m_ShadowCasterTestStamp == m_ShadowCasterQueryStamp )
		return;
	m_Renderables[handle].m_ShadowCasterTestStamp = m_ShadowCasterQueryStamp;
	if ( m_bRecordShadowCasterCandidates )
		m_ShadowCasterCandidates.AddToTail( handle );
	if ( !IsEligibleShadowCaster( handle ) )
		return;

	// Reuse only exact bounds. Eligibility, material checks and rigid draw proofs stay live.
	const bool reuse = incremental && CanReuseShadowBounds( m_Renderables[handle] );
	if ( reuse && incremental == 1 )
	{
		++s_ShadowBoundsStats.reused;
		RenderableInfo_t &cached = m_Renderables[handle];
		if ( ShadowCasterIntersectsVolume( cached.m_ShadowCasterMins, cached.m_ShadowCasterMaxs, volume ) )
		{
			cached.m_ShadowCasterReportStamp = m_ShadowCasterQueryStamp;
			m_ShadowCasters[0].AddToTail( handle );
		}
		return;
	}

	IClientRenderable *pRenderable = m_Renderables[handle].m_pRenderable;
	Vector mins, maxs;
	// Consume this notification once, even if the silhouette changes without
	// changing bounds. Nested notifications remain pending for the next query.
	bool boundsDirty = m_Renderables[handle].m_bShadowCasterBoundsDirty;
	m_Renderables[handle].m_bShadowCasterBoundsDirty = false;
	// Cold walks and exhaustive validation always sample the current world bounds.
	CalcRenderableWorldSpaceAABB( pRenderable, mins, maxs );
	if ( !m_Renderables.IsValidIndex( handle ) || m_Renderables[handle].m_pRenderable != pRenderable )
		return;
	if ( reuse )
	{
		++s_ShadowBoundsStats.checked;
		if ( m_Renderables[handle].m_ShadowCasterMins != mins || m_Renderables[handle].m_ShadowCasterMaxs != maxs )
			++s_ShadowBoundsStats.mismatches;
	}
	if ( boundsDirty || !m_Renderables[handle].m_bShadowCasterBoundsValid ||
		m_Renderables[handle].m_ShadowCasterMins != mins || m_Renderables[handle].m_ShadowCasterMaxs != maxs )
	{
		// Include transforms committed after RenderableChanged, even when this query
		// precedes the ordinary flush. This also invalidates the light the caster left.
		RecordShadowCasterBounds( handle, mins, maxs );
	}
	RenderableInfo_t &info = m_Renderables[handle];
	if ( info.m_ShadowBoundsKind != SHADOW_BOUNDS_LIVE && !info.m_pShadowBoundsModel &&
		info.m_bShadowCasterBoundsValid && !info.m_bShadowCasterBoundsDirty &&
		!( info.m_Flags & RENDER_FLAGS_BOUNDS_ALWAYS_RECOMPUTE ) )
	{
		auto *entity = static_cast<C_BaseEntity *>( pRenderable );
		const model_t *model = entity->GetModel();
		if ( model && !entity->GetMoveParent() )
		{
			if ( info.m_ShadowBoundsKind == SHADOW_BOUNDS_BRUSH )
			{
				if ( modelinfo->GetModelType( model ) == mod_brush )
					info.m_pShadowBoundsModel = model;
			}
			else if ( modelinfo->GetModelType( model ) == mod_studio )
			{
				auto *anim = static_cast<C_BaseAnimating *>( entity );
				CStudioHdr *hdr = anim->GetModelPtr();
				if ( hdr && hdr->SequencesAvailable() && !anim->IsRagdoll() && anim->GetModelScale() == 1.f )
				{
					info.m_ShadowSequence = anim->GetSequence();
					info.m_pShadowBoundsModel = model;
				}
			}
		}
	}
	if ( !ShadowCasterIntersectsVolume( mins, maxs, volume ) )
		return;

	m_Renderables[handle].m_ShadowCasterReportStamp = m_ShadowCasterQueryStamp;
	int group = IsStaticProp( m_Renderables[handle] ) ? 1 : 0;
	m_ShadowCasters[group].AddToTail( handle );
}

void CClientLeafSystem::UnlinkDynamicSunCaster( ClientRenderHandle_t handle )
{
	int &rank = m_Renderables[handle].m_FirstSunRank;
	if ( rank < 0 ) return;
	auto &band = m_DynamicSunBands[rank / SUN_RANK_BAND];
	for ( int i = 0; i < band.Count(); ++i )
	{
		if ( band[i].handle != handle ) continue;
		band.Remove( i );
		rank = -1;
		++m_SunOrderRevision;
		return;
	}
	Assert( false );
}

void CClientLeafSystem::EnumerateSunCasterLeaves( const ShadowCasterVolume_t &volume )
{
	if ( !m_SunLeafRanks.Count() )
	{
		class CLeafOrder : public ISpatialLeafEnumerator
		{
		public:
			CLeafOrder( CUtlVector< int > &leaves ) : m_Leaves( leaves ) {}
			virtual bool EnumerateLeaf( int leaf, intp ) { m_Leaves.AddToTail( leaf ); return true; }
		private:
			CUtlVector< int > &m_Leaves;
		} order( m_SunLeaves );
		engine->GetBSPTreeQuery()->EnumerateLeavesInBox( volume.m_vecMins, volume.m_vecMaxs, &order, 0 );
		m_SunLeafRanks.SetCount( m_Leaf.Count() );
		m_SunLeafRanks.FillWithValue( -1 );
		m_OccupiedSunRanks.Resize( m_SunLeaves.Count(), true );
		m_DynamicSunBands.SetCount( ( m_SunLeaves.Count() + SUN_RANK_BAND - 1 ) / SUN_RANK_BAND );
		for ( int i = 0; i < m_SunLeaves.Count(); ++i )
		{
			int leaf = m_SunLeaves[i];
			// Shared solid leaves keep their first rank for relinks. Later occurrences
			// remain live in a full walk in case a callback inserts a new handle.
			if ( m_SunLeafRanks[leaf] >= 0 )
			{
				m_OccupiedSunRanks.Set( i );
				continue;
			}
			m_SunLeafRanks[leaf] = i;
			if ( m_RenderablesInLeaf.FirstElement( leaf ) != m_RenderablesInLeaf.InvalidIndex() )
				m_OccupiedSunRanks.Set( i );
			for ( unsigned short link = m_RenderablesInLeaf.FirstElement( leaf );
				link != m_RenderablesInLeaf.InvalidIndex(); link = m_RenderablesInLeaf.NextElement( link ) )
			{
				const ClientRenderHandle_t handle = m_RenderablesInLeaf.Element( link );
				RenderableInfo_t &info = m_Renderables[handle];
				if ( IsStaticProp( info ) || info.m_FirstSunRank >= 0 ) continue;
				info.m_FirstSunRank = i;
				m_DynamicSunBands[i / SUN_RANK_BAND].AddToTail( SunEntry_t{ handle, uint8( i % SUN_RANK_BAND ) } );
			}
		}
	}
	// Adds set the bit immediately; removals can only leave a false positive.
	// Read the next bit after callbacks so a relink into a later leaf is visible.
	for ( int i = m_OccupiedSunRanks.FindNextSetBit( 0 ); i >= 0; i = m_OccupiedSunRanks.FindNextSetBit( i + 1 ) )
	{
		int leaf = m_SunLeaves[i];
		if ( m_RenderablesInLeaf.FirstElement( leaf ) == m_RenderablesInLeaf.InvalidIndex() )
		{
			if ( m_SunLeafRanks[leaf] == i )
				m_OccupiedSunRanks.Clear( i );
		}
		else
		{
			EnumerateShadowCasterLeaf( leaf, volume );
		}
	}
}

bool CClientLeafSystem::EnumerateShadowCasterLeaf( int leaf, const ShadowCasterVolume_t &volume )
{
	for ( unsigned short index = m_RenderablesInLeaf.FirstElement( leaf );
		index != m_RenderablesInLeaf.InvalidIndex(); index = m_RenderablesInLeaf.NextElement( index ) )
	{
		CollectShadowCaster( m_RenderablesInLeaf.Element( index ), volume );
	}
	return true;
}

void CClientLeafSystem::ValidateShadowCasters( const ShadowCasterVolume_t &volume )
{
	int nTested = 0, nExpected = 0, nMismatches = 0;
	for ( ClientRenderHandle_t handle = m_Renderables.Head(); handle != m_Renderables.InvalidIndex(); handle = m_Renderables.Next( handle ) )
	{
		++nTested;
		bool bExpected = IsEligibleShadowCaster( handle );
		Vector mins, maxs;
		CalcRenderableWorldSpaceAABB( m_Renderables[handle].m_pRenderable, mins, maxs );
		bExpected = bExpected && ShadowCasterIntersectsVolume( mins, maxs, volume );
		bool bReported = m_Renderables[handle].m_ShadowCasterReportStamp == m_ShadowCasterQueryStamp;
		if ( bExpected )
			++nExpected;
		if ( bExpected != bReported )
		{
			++nMismatches;
			Warning( "ShadowMapCasterValidationMismatch: handle=%u expected=%d reported=%d mins=(%g,%g,%g) maxs=(%g,%g,%g)\n",
				(unsigned int)handle, (int)bExpected, (int)bReported, mins.x, mins.y, mins.z, maxs.x, maxs.y, maxs.z );
		}
	}
	int nReported = m_ShadowCasters[0].Count() + m_ShadowCasters[1].Count();
	Msg( "ShadowMapCasterValidation: testedCount=%d reportedCount=%d exhaustiveCount=%d mismatchCount=%d exceeds4096=%d\n",
		nTested, nReported, nExpected, nMismatches, (int)( nReported > 4096 ) );
	Assert( nMismatches == 0 );
}

void CClientLeafSystem::CollectOverhangingShadowProps( const ShadowCasterVolume_t &volume )
{
	// A narrow light can touch only a prop's overhang. Supplement (never change) the camera's authored
	// leaf links. The static index is rebuilt on registration or bounds changes, not per light or frame.
	if ( m_PropBoundsRevision != m_StaticCasterRevision )
	{
		m_ShadowPropBounds.RemoveAll();
		for ( auto h = m_Renderables.Head(); h != m_Renderables.InvalidIndex(); h = m_Renderables.Next( h ) )
		{
			const RenderableInfo_t &info = m_Renderables[h];
			if ( !IsStaticProp( info ) ) continue;
			ShadowPropBounds_t &box = m_ShadowPropBounds[m_ShadowPropBounds.AddToTail()];
			box.handle = h;
			info.m_pRenderable->GetRenderBoundsWorldspace( box.mins, box.maxs );
		}
		m_ShadowPropBounds.Sort( []( const ShadowPropBounds_t *a, const ShadowPropBounds_t *b )
		{
			if ( a->mins.x != b->mins.x ) return a->mins.x < b->mins.x ? -1 : 1;
			return int( a->handle ) - int( b->handle );
		} );
		m_PropBoundsRevision = m_StaticCasterRevision;
	}
	for ( const auto &box : m_ShadowPropBounds )
	{
		if ( box.mins.x > volume.m_vecMaxs.x ) break;
		if ( ShadowCasterIntersectsVolume( box.mins, box.maxs, volume ) )
			CollectShadowCaster( box.handle, volume );
	}
}

void CClientLeafSystem::EnumerateShadowCasters( const ShadowCasterVolume_t &volume, IShadowCasterSink &sink )
{
	VPROF_BUDGET( "EnumerateShadowCasters", VPROF_BUDGETGROUP_SHADOW_DEPTH_TEXTURING );

	// A stable registration/leaf generation proves the same first-visit order. Do not cache eligibility or bounds:
	// even unnotified material changes are observed by CollectShadowCaster and EmitShadowCasters on every receiver.
	const uint64 generation = m_ShadowCasterGeneration;
	// Only the ordered candidate handles are reused. Dynamic bounds and live material eligibility still run below on
	// every query.
	bool sameVolume = m_CachedShadowCasterFrame >= 0 &&
		m_CachedShadowCasterGeneration == generation &&
		m_CachedShadowCasterVolume.m_vecMins == volume.m_vecMins &&
		m_CachedShadowCasterVolume.m_vecMaxs == volume.m_vecMaxs &&
		m_CachedShadowCasterVolume.m_nPlaneCount == volume.m_nPlaneCount;
	for ( int p = 0; sameVolume && p < volume.m_nPlaneCount; ++p )
		sameVolume = m_CachedShadowCasterVolume.m_Planes[p].m_Normal == volume.m_Planes[p].m_Normal &&
			m_CachedShadowCasterVolume.m_Planes[p].m_Dist == volume.m_Planes[p].m_Dist;
	bool reused = false;
	if ( sameVolume && !r_shadowmap_validate_casters.GetBool() )
	{
		VPROF_BUDGET( "EnumerateShadowCasters.ReuseSpatialQuery", "Shadowmaps" );
		BeginShadowCasterQuery( volume );
		for ( int i = 0; i < m_ShadowCasterCandidates.Count(); ++i )
			CollectShadowCaster( m_ShadowCasterCandidates[i], volume );
		// Bounds callbacks can register/relink casters while being queried.
		// Restart normal spatial enumeration if that proof changed mid-query.
		reused = m_ShadowCasterGeneration == generation;
	}
	if ( !reused )
	{
		m_ShadowCasterCandidates.RemoveAll();
		m_bRecordShadowCasterCandidates = true;
		{
			VPROF_BUDGET( "EnumerateShadowCasters.BeginQuery", "Shadowmaps" );
			BeginShadowCasterQuery( volume );
		}
		{
			VPROF_BUDGET( "EnumerateShadowCasters.SpatialQuery", "Shadowmaps" );
			// Local shadow cones can extend a sun query beyond the world. The BSP leaf order is
			// still the whole tree; CollectShadowCaster tests the actual, possibly larger box.
			Vector worldMins( MIN_COORD_FLOAT, MIN_COORD_FLOAT, MIN_COORD_FLOAT );
			Vector worldMaxs( MAX_COORD_FLOAT, MAX_COORD_FLOAT, MAX_COORD_FLOAT );
			if ( worldMins.WithinAABox( volume.m_vecMins, volume.m_vecMaxs ) &&
				worldMaxs.WithinAABox( volume.m_vecMins, volume.m_vecMaxs ) )
			{
				EnumerateSunCasterLeaves( volume );
			}
			else
			{
				CShadowCasterLeafEnumerator enumerator( *this, volume );
				engine->GetBSPTreeQuery()->EnumerateLeavesInBox( volume.m_vecMins, volume.m_vecMaxs, &enumerator, 0 );
				CollectOverhangingShadowProps( volume );
			}
		}

		// Callers flush ordinary registrations before querying, but the ten-iteration
		// warning and registrations/moves after that flush cannot authorize an omission.
		{
			VPROF_BUDGET( "EnumerateShadowCasters.DirtyAndUnlinked", "Shadowmaps" );
			for ( int i = 0; i < m_DirtyRenderables.Count(); ++i )
			{
				CollectShadowCaster( m_DirtyRenderables[i], volume );
			}
			for ( int i = 0; i < m_UnlinkedShadowCasters.Count(); ++i )
			{
				CollectShadowCaster( m_UnlinkedShadowCasters[i], volume );
			}
		}
		if ( r_shadowmap_validate_casters.GetBool() )
		{
			VPROF_BUDGET( "EnumerateShadowCasters.Validate", "Shadowmaps" );
			ValidateShadowCasters( volume );
		}
		m_bRecordShadowCasterCandidates = false;
		m_CachedShadowCasterVolume = volume;
		m_CachedShadowCasterGeneration = generation;
		m_CachedShadowCasterFrame = gpGlobals->framecount;
	}

	{
		VPROF_BUDGET( "EnumerateShadowCasters.Emit", "Shadowmaps" );
		EmitShadowCasters( sink );
	}
}

void CClientLeafSystem::GetShadowPropCandidates( CUtlVector< ClientRenderHandle_t > &props ) const
{
	props.RemoveAll();
	for ( int i = 0; i < m_ShadowCasterCandidates.Count(); ++i )
	{
		ClientRenderHandle_t h = m_ShadowCasterCandidates[i];
		if ( m_Renderables.IsValidIndex( h ) && IsStaticProp( m_Renderables[h] ) )
			props.AddToTail( h );
	}
}

void CClientLeafSystem::EnumerateDynamicShadowCasters( const ShadowCasterVolume_t &volume, IShadowCasterSink &sink,
	const CUtlVector< ClientRenderHandle_t > &liveProps )
{
	VPROF_BUDGET( "EnumerateDynamicShadowCasters", "Shadowmaps" );
	BeginShadowCasterQuery( volume );
	const int incremental = r_shadowmap_incremental.GetInt();
	++s_ShadowBoundsStats.queries;
	// If a callback changes the ordered index, restart; stamps skip previously sampled handles.
	uint64 revision;
	do
	{
		revision = m_SunOrderRevision;
		for ( const auto &band : m_DynamicSunBands )
		{
			s_ShadowBoundsStats.visited += band.Count();
			for ( int i = 0; i < band.Count(); ++i )
			{
#if defined( _WIN64 )
				if ( i + 6 < band.Count() )
				{
					const auto &next = m_Renderables[band[i + 6].handle];
					PREFETCH_64_PC( next.m_pRenderable, 0 );
					PREFETCH_64_PC( &next.m_ShadowCasterTestStamp, 0 );
				}
#endif
				CollectShadowCaster( band[i].handle, volume, incremental );
				if ( revision != m_SunOrderRevision ) break;
			}
			if ( revision != m_SunOrderRevision ) break;
		}
	} while ( revision != m_SunOrderRevision );
	for ( int i = 0; i < m_DirtyRenderables.Count(); ++i )
	{
		if ( !IsStaticProp( m_Renderables[m_DirtyRenderables[i]] ) )
			CollectShadowCaster( m_DirtyRenderables[i], volume );
	}
	for ( int i = 0; i < m_UnlinkedShadowCasters.Count(); ++i )
	{
		if ( !IsStaticProp( m_Renderables[m_UnlinkedShadowCasters[i]] ) )
			CollectShadowCaster( m_UnlinkedShadowCasters[i], volume );
	}
	{
		VPROF_BUDGET( "EnumerateDynamicShadowCasters.LiveProps", "Shadowmaps" );
		for ( int i = 0; i < liveProps.Count(); ++i )
			CollectShadowCaster( liveProps[i], volume );
	}
	{
		VPROF_BUDGET( "EnumerateDynamicShadowCasters.Emit", "Shadowmaps" );
		EmitShadowCasters( sink );
	}
}

void CClientLeafSystem::EnumerateShadowCastersExhaustive( const ShadowCasterVolume_t &volume, IShadowCasterSink &sink )
{
	BeginShadowCasterQuery( volume );
	// Deliberately bypass leaves, dirty lists, unlinked lists and all camera state.
	for ( ClientRenderHandle_t handle = m_Renderables.Head(); handle != m_Renderables.InvalidIndex(); handle = m_Renderables.Next( handle ) )
	{
		CollectShadowCaster( handle, volume );
	}
	EmitShadowCasters( sink );
}

void CClientLeafSystem::BeginShadowCasterQuery( const ShadowCasterVolume_t &volume )
{
	Assert( volume.m_nPlaneCount >= 0 && volume.m_nPlaneCount <= ARRAYSIZE( volume.m_Planes ) );
	// This stamp is unrelated to camera render/detail frames or projected shadows.
	if ( ++m_ShadowCasterQueryStamp == 0 )
	{
		for ( ClientRenderHandle_t handle = m_Renderables.Head(); handle != m_Renderables.InvalidIndex(); handle = m_Renderables.Next( handle ) )
		{
			m_Renderables[handle].m_ShadowCasterTestStamp = 0;
			m_Renderables[handle].m_ShadowCasterReportStamp = 0;
		}
		++m_ShadowCasterQueryStamp;
	}
	m_ShadowCasters[0].RemoveAll();
	m_ShadowCasters[1].RemoveAll();
}

void CClientLeafSystem::EmitShadowCasters( IShadowCasterSink &sink )
{
	// Static registrations are contiguous, so consumers can issue their existing
	// 512-prop batches. Neither vector truncates when there are more than 4096.
	for ( int group = 0; group < ARRAYSIZE( m_ShadowCasters ); ++group )
	{
		for ( int i = 0; i < m_ShadowCasters[group].Count(); ++i )
		{
			ClientRenderHandle_t handle = m_ShadowCasters[group][i];
			if ( m_Renderables.IsValidIndex( handle ) )
			{
				// CollectShadowCaster just sampled these exact bounds. A later callback may have dirtied them.
				const RenderableInfo_t &info = m_Renderables[handle];
				IClientRenderable *renderable = info.m_pRenderable;
				Vector mins, maxs;
				if ( info.m_bShadowCasterBoundsValid && !info.m_bShadowCasterBoundsDirty )
				{
					mins = info.m_ShadowCasterMins;
					maxs = info.m_ShadowCasterMaxs;
				}
				else
				{
					CalcRenderableWorldSpaceAABB( renderable, mins, maxs );
					if ( !m_Renderables.IsValidIndex( handle ) || m_Renderables[handle].m_pRenderable != renderable )
						continue;
				}
				sink.Add( renderable, group == 1, mins, maxs );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Adds, removes renderables from view model list
//-----------------------------------------------------------------------------
void CClientLeafSystem::AddToViewModelList( ClientRenderHandle_t handle )
{
	MEM_ALLOC_CREDIT();
	Assert( m_ViewModels.Find( handle ) == m_ViewModels.InvalidIndex() );
	m_ViewModels.AddToTail( handle );
}

void CClientLeafSystem::RemoveFromViewModelList( ClientRenderHandle_t handle )
{
	int i = m_ViewModels.Find( handle );
	Assert( i != m_ViewModels.InvalidIndex() );
	m_ViewModels.FastRemove( i );
}


//-----------------------------------------------------------------------------
// Detail system marks 
//-----------------------------------------------------------------------------
void CClientLeafSystem::DrawDetailObjectsInLeaf( int leaf, int nFrameNumber, int& nFirstDetailObject, int& nDetailObjectCount )
{
	ClientLeaf_t &leafInfo = m_Leaf[leaf];
	leafInfo.m_DetailPropRenderFrame = nFrameNumber;
	nFirstDetailObject = leafInfo.m_FirstDetailProp;
	nDetailObjectCount = leafInfo.m_DetailPropCount;
}


//-----------------------------------------------------------------------------
// Are we close enough to this leaf to draw detail props *and* are there any props in the leaf?
//-----------------------------------------------------------------------------
bool CClientLeafSystem::ShouldDrawDetailObjectsInLeaf( int leaf, int frameNumber )
{
	ClientLeaf_t &leafInfo = m_Leaf[leaf];
	return ( (leafInfo.m_DetailPropRenderFrame == frameNumber ) &&
			 ( ( leafInfo.m_DetailPropCount != 0 ) || ( leafInfo.m_pSubSystemData[CLSUBSYSTEM_DETAILOBJECTS] ) ) );
}


//-----------------------------------------------------------------------------
// Compute which leaf the translucent renderables should render in
//-----------------------------------------------------------------------------
#define LeafToMarker( leaf ) reinterpret_cast<RenderableInfo_t *>(( (leaf) << 1 ) | 1)
#define IsLeafMarker( p ) (bool)((reinterpret_cast<size_t>(p)) & 1)
#define MarkerToLeaf( p ) (int)((reinterpret_cast<size_t>(p)) >> 1)


//-----------------------------------------------------------------------------
// Adds a renderable to the list of renderables to render this frame
//-----------------------------------------------------------------------------
inline void AddRenderableToRenderList( CClientRenderablesList &renderList, IClientRenderable *pRenderable, 
	int iLeaf, RenderGroup_t group,	int nModelType, uint8 nAlphaModulation, bool bTwoPass = false )
{
#ifdef _DEBUG
	if (cl_drawleaf.GetInt() >= 0)
	{
		if (iLeaf != cl_drawleaf.GetInt())
			return;
	}
#endif

	Assert( group >= 0 && group < RENDER_GROUP_COUNT );
	
	int &curCount = renderList.m_RenderGroupCounts[group];
	if ( curCount < CClientRenderablesList::MAX_GROUP_ENTITIES )
	{
		Assert( (iLeaf >= 0) && (iLeaf <= 65535) );

		CClientRenderablesList::CEntry *pEntry = &renderList.m_RenderGroups[group][curCount];
		pEntry->m_pRenderable = pRenderable;
		pEntry->m_iWorldListInfoLeaf = iLeaf;
		pEntry->m_nModelType = nModelType;
		pEntry->m_TwoPass = bTwoPass;
		pEntry->m_InstanceData.m_nAlpha = nAlphaModulation;
		curCount++;
	}
	else
	{
		engine->Con_NPrintf( 10, "Warning: overflowed CClientRenderablesList group %d", group );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : renderList - 
//			renderGroup - 
//-----------------------------------------------------------------------------
void CClientLeafSystem::CollateViewModelRenderables( CViewModelRenderablesList *pList )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlotMask = 1 << GET_ACTIVE_SPLITSCREEN_SLOT();

	CViewModelRenderablesList::RenderGroups_t &opaqueList = pList->m_RenderGroups[ CViewModelRenderablesList::VM_GROUP_OPAQUE ];
	CViewModelRenderablesList::RenderGroups_t &translucentList = pList->m_RenderGroups[ CViewModelRenderablesList::VM_GROUP_TRANSLUCENT ];

	for ( int i = m_ViewModels.Count()-1; i >= 0; --i )
	{
		ClientRenderHandle_t handle = m_ViewModels[i];
		RenderableInfo_t& renderable = m_Renderables[handle];

		// leave out anything we don't draw for this spitscreen client.	
		if ( ( renderable.m_nSplitscreenEnabled & nSlotMask ) == 0 )
		{
			continue;
		}
		
		int nAlpha = renderable.m_pAlphaProperty ? renderable.m_pAlphaProperty->ComputeRenderAlpha( ) : 255;
		bool bIsTransparent = ( nAlpha != 255 ) || ( renderable.m_nTranslucencyType != RENDERABLE_IS_OPAQUE );

		// That's why we need to test RENDER_GROUP_OPAQUE_ENTITY - it may have changed in ComputeFXBlend()
		if ( !bIsTransparent )
		{
			int i = opaqueList.AddToTail();
			CViewModelRenderablesList::CEntry *pEntry = &opaqueList[i];
			pEntry->m_pRenderable = renderable.m_pRenderable;
			pEntry->m_InstanceData.m_nAlpha = 255;
		}
		else
		{
			int i = translucentList.AddToTail();
			CViewModelRenderablesList::CEntry *pEntry = &translucentList[i];
			pEntry->m_pRenderable = renderable.m_pRenderable;
			pEntry->m_InstanceData.m_nAlpha = nAlpha;

			if ( renderable.m_nTranslucencyType == RENDERABLE_IS_TWO_PASS )
			{
				int i = opaqueList.AddToTail();
				CViewModelRenderablesList::CEntry *pEntry = &opaqueList[i];
				pEntry->m_pRenderable = renderable.m_pRenderable;
				pEntry->m_InstanceData.m_nAlpha = 255;
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Sort entities in a back-to-front ordering
//-----------------------------------------------------------------------------
void CClientLeafSystem::SortEntities( const Vector &vecRenderOrigin, const Vector &vecRenderForward, CClientRenderablesList::CEntry *pEntities, int nEntities )
{
	// Don't sort if we only have 1 entity
	if ( nEntities <= 1 )
		return;

	float dists[CClientRenderablesList::MAX_GROUP_ENTITIES];

	// First get a distance for each entity.
	int i;
	for( i=0; i < nEntities; i++ )
	{
		IClientRenderable *pRenderable = pEntities[i].m_pRenderable;

		// Compute the center of the object (needed for translucent brush models)
		Vector boxcenter;
		Vector mins,maxs;
		pRenderable->GetRenderBounds( mins, maxs );
		VectorAdd( mins, maxs, boxcenter );
		VectorMA( pRenderable->GetRenderOrigin(), 0.5f, boxcenter, boxcenter );

		// Compute distance...
		Vector delta;
		VectorSubtract( boxcenter, vecRenderOrigin, delta );
		dists[i] = DotProduct( delta, vecRenderForward );
	}

	// H-sort.
	int stepSize = 4;
	while( stepSize )
	{
		int end = nEntities - stepSize;
		for( i=0; i < end; i += stepSize )
		{
			if( dists[i] > dists[i+stepSize] )
			{
				V_swap( pEntities[i], pEntities[i+stepSize] );
				V_swap( dists[i], dists[i+stepSize] );

				if( i == 0 )
				{
					i = -stepSize;
				}
				else
				{
					i -= stepSize << 1;
				}
			}
		}

		stepSize >>= 1;
	}
}


//-----------------------------------------------------------------------------
// Extracts static props from the list of renderables
//-----------------------------------------------------------------------------
int CClientLeafSystem::ExtractStaticProps( int nCount, RenderableInfo_t **ppRenderables )
{
	if ( m_DrawStaticProps )
		return nCount;

	int nUniqueCount = 0;
	for ( int i = 0; i < nCount; ++i )
	{
		RenderableInfo_t *pInfo = ppRenderables[i];

		if ( !IsLeafMarker( pInfo ) )
		{
			// Early out on static props if we don't want to render them
			if ( pInfo->m_nModelType == RENDERABLE_MODEL_STATIC_PROP )
			{
				// Necessary for dependent models to be grabbed
				pInfo->m_nRenderFrame--;
				continue;
			}
		}
		ppRenderables[nUniqueCount++] = pInfo;
	}
	return nUniqueCount;
}


//-----------------------------------------------------------------------------
// Extracts renderables that are excluded in splitscreen
//-----------------------------------------------------------------------------
int CClientLeafSystem::ExtractSplitscreenRenderables( int nCount, RenderableInfo_t **ppRenderables )
{
	if ( !IsSplitScreenSupported() )
		return nCount;

	if ( !engine->IsSplitScreenActive() )
		return nCount;

	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlotMask = 1 << GET_ACTIVE_SPLITSCREEN_SLOT();

	int nUniqueCount = 0;
	for ( int i = 0; i < nCount; ++i )
	{
		RenderableInfo_t *pInfo = ppRenderables[i];

		if ( !IsLeafMarker( pInfo ) )
		{
			// Early out on splitscreen renderables if we don't want to render them
			if ( ( pInfo->m_nSplitscreenEnabled & nSlotMask ) == 0 )
			{
				// Necessary for dependent models to be grabbed
				pInfo->m_nRenderFrame--;
				continue;
			}
		}
		ppRenderables[nUniqueCount++] = pInfo;
	}
	return nUniqueCount;
}


//-----------------------------------------------------------------------------
// Extracts duplicates
//-----------------------------------------------------------------------------
int CClientLeafSystem::ExtractDuplicates( int nFrameNumber, int nCount, RenderableInfo_t **ppRenderables )
{
	// NOTE: We don't know whether these renderables are translucent or not
	// but we do know if they participate in alternate sorting, which is all we need.
	int nUniqueCount = 0;
	int nLeaf = 0;

	// For better sorting, we're gonna choose the leaf that is closest to the camera.
	// The leaf list passed in here is sorted front to back

	// FIXME: This algorithm won't work in a threaded context since it stores state in renderableinfo_t
	if ( m_nAlternateSortCount == 0 )
	{
		// I expect this is the typical case; nothing needs alternate sorting
		for ( int i = 0; i < nCount; ++i )
		{
			RenderableInfo_t *pInfo = ppRenderables[i];
			if ( !IsLeafMarker( pInfo ) )
			{
				// Skip these bad boys altogether
				if ( pInfo->m_Flags & ( RENDER_FLAGS_RENDER_WITH_VIEWMODELS | RENDER_FLAGS_DISABLE_RENDERING ) )
					continue;

				// If we've seen this already, then we don't need to add it 
				if ( pInfo->m_nRenderFrame == nFrameNumber )
					continue;

				pInfo->m_nRenderFrame = nFrameNumber;
			}
			ppRenderables[nUniqueCount++] = pInfo;
		}
		return nUniqueCount;
	}

	// Here, we have to worry about alternate sorting. I'm not sure if I
	// can do better than 2n unless I cache off counts of each renderable 
	// in the first loop in BuildRenderablesListV2. I'm doing it this way
	// because I don't believe we'll ever use this path.
	int nAlternateSortCount = 0;
	for ( int i = 0; i < nCount; ++i )
	{
		RenderableInfo_t *pInfo = ppRenderables[i];
		if ( !IsLeafMarker( pInfo ) )
		{
			// If we've seen this already, then we don't need to add it 
			if ( ( pInfo->m_Flags & RENDER_FLAGS_ALTERNATE_SORTING ) == 0 )
			{
				if( pInfo->m_nRenderFrame == nFrameNumber )
					continue;
				pInfo->m_nRenderFrame = nFrameNumber;
			}
			else
			{
				// A little convoluted, but I don't want to store any unnecessary state
				// Basically, the render frame will == frame number + duplication count by the end
				// NOTE: This will produce a problem for a few frames every 4 billion frames when wraparound happens
				// tough noogies
				++nAlternateSortCount;
				if( pInfo->m_nRenderFrame < nFrameNumber )
					pInfo->m_nRenderFrame = nFrameNumber + 1;
				else
					++pInfo->m_nRenderFrame;
			}
		}
		ppRenderables[nUniqueCount++] = pInfo;
	}

	if ( nAlternateSortCount )
	{
		// Extract out the renderables which use alternate sorting
		nCount = nUniqueCount;
		nUniqueCount = 0;
		nLeaf = 0;
		for ( int i = 0; i < nCount; ++i )
		{
			RenderableInfo_t *pInfo = ppRenderables[i];
			if ( !IsLeafMarker( pInfo ) )
			{
				if ( pInfo->m_Flags & RENDER_FLAGS_ALTERNATE_SORTING )
				{
					// Add in the last one we encountered
					if( --pInfo->m_nRenderFrame != nFrameNumber )
						continue;
				}
			}

			ppRenderables[nUniqueCount++] = pInfo;
		}
	}

	return nUniqueCount;
}


//-----------------------------------------------------------------------------
// Extracts static props from the list of renderables
//-----------------------------------------------------------------------------
int CClientLeafSystem::ExtractTranslucentRenderables( int nCount, RenderableInfo_t **ppRenderables )
{
	int nUniqueCount = 0;
	for ( int i = 0; i < nCount; ++i )
	{
		RenderableInfo_t *pInfo = ppRenderables[i];

		if ( !IsLeafMarker( pInfo ) )
		{
			if ( pInfo->m_nTranslucencyType == RENDERABLE_IS_TRANSLUCENT )
			{
				// Necessary for dependent models to be grabbed
				pInfo->m_nRenderFrame--;
				continue;
			}
		}
		ppRenderables[nUniqueCount++] = pInfo;
	}
	return nUniqueCount;
}


//-----------------------------------------------------------------------------
// Computes translucency for all renderables
//-----------------------------------------------------------------------------
void CClientLeafSystem::ComputeDistanceFade( const SetupRenderInfo_t &info, int nCount, AlphaInfo_t *pAlphaInfo, BuildRenderListInfo_t *pRLInfo )
{
//	CMiniProfilerGuard mpGuard( &g_mpComputeDistanceFade );

	// Distance fade computations
	float flDistFactorSq = 1.0f;
	C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
	if ( pLocal )
	{
		flDistFactorSq = pLocal->GetFOVDistanceAdjustFactor();
		flDistFactorSq *= flDistFactorSq;
	}

	// Force a fade for the final N% of the way
	#define RENDER_FADE_PERCENT 0.05f
	float flDistFadeRenderEndSq = info.m_flRenderDistSq;
	float flDistFadeRenderStartSq = ( 1.0f - RENDER_FADE_PERCENT ) * ( 1.0f - RENDER_FADE_PERCENT ) * flDistFadeRenderEndSq;
	float flOORenderFadeDistSq = 1.0f / ( flDistFadeRenderEndSq - flDistFadeRenderStartSq );

	for ( int i = 0; i < nCount; ++i )
	{
		CClientAlphaProperty *pAlphaProp = pAlphaInfo[i].m_pAlphaProperty;
		if ( !pAlphaProp )
			continue;

		float flCurrentDistanceSq = flDistFactorSq * pRLInfo[i].m_flDistToCameraSq;
		
		bool bUsingStandardFades = true;
		float flDistFadeStartSq = flDistFadeRenderStartSq;
		float flDistFadeEndSq = flDistFadeRenderEndSq;
		if ( pAlphaProp->m_nDistFadeEnd != 0 )
		{
			float flDistFadeSq = pAlphaProp->m_nDistFadeStart;
			flDistFadeSq *= flDistFadeSq;
			if ( flDistFadeStartSq > flDistFadeSq )
			{
				bUsingStandardFades = false;
				flDistFadeStartSq = flDistFadeSq;
			}

			flDistFadeSq = pAlphaProp->m_nDistFadeEnd;
			flDistFadeSq *= flDistFadeSq;
			if ( flDistFadeEndSq > flDistFadeSq )
			{
				bUsingStandardFades = false;
				flDistFadeEndSq = flDistFadeSq;
			}
		}

		if ( flCurrentDistanceSq <= flDistFadeStartSq )
			continue;

		if ( flCurrentDistanceSq >= flDistFadeEndSq )
		{
			pAlphaInfo[i].m_flFadeFactor = 0.0f;
			continue;
		}

		// NOTE: Because of the if-checks above, flDistFadeEndSq != flDistFadeStartSq here
		if ( bUsingStandardFades )
		{
			pAlphaInfo[i].m_flFadeFactor = ( flDistFadeEndSq - flCurrentDistanceSq ) * flOORenderFadeDistSq;
		}
		else
		{
			pAlphaInfo[i].m_flFadeFactor = ( flDistFadeEndSq - flCurrentDistanceSq ) / ( flDistFadeEndSq - flDistFadeStartSq );
		}
	}
}

float ComputeScreenSize( const Vector &vecOrigin, float flRadius, const ScreenSizeComputeInfo_t& info )
{
	// This is sort of faked, but it's faster that way
	// FIXME: Also, there's a much faster way to do this with similar triangles
	// but I want to make sure it exactly matches the current matrices, so
	// for now, I do it this conservative way
	/*
	Vector4D testPoint1, testPoint2;
	VectorMA( vecOrigin, flRadius, info.m_vecViewUp, testPoint1.AsVector3D() );
	VectorMA( vecOrigin, -flRadius, info.m_vecViewUp, testPoint2.AsVector3D() );
	testPoint1.w = testPoint2.w = 1.0f;

	Vector4D clipPos1, clipPos2;
	Vector4DMultiply( info.m_matViewProj, testPoint1, clipPos1 );
	Vector4DMultiply( info.m_matViewProj, testPoint2, clipPos2 );
	if (clipPos1.w >= 0.001f)
	{
		clipPos1.y /= clipPos1.w;
	}
	else
	{
		clipPos1.y *= 1000;
	}
	if (clipPos2.w >= 0.001f)
	{
		clipPos2.y /= clipPos2.w;
	}
	else
	{
		clipPos2.y *= 1000;
	}

	// The divide-by-two here is because y goes from -1 to 1 in projection space
	return info.m_nViewportHeight * fabs( clipPos2.y - clipPos1.y ) * 0.5f;
	*/

	// NOTE: Optimized version of the above algorithm, which only uses y and w components of clip
	// Can also optimize based on clipPos = a +/- b * r
	const float *pViewProjY	= info.m_matViewProj[1];
	const float *pViewProjW	= info.m_matViewProj[3];
	float flODotY		= pViewProjY[0] * vecOrigin.x			+ pViewProjY[1] * vecOrigin.y			+ pViewProjY[2] * vecOrigin.z			+ pViewProjY[3];
	float flViewDotY	= pViewProjY[0] * info.m_vecViewUp.x	+ pViewProjY[1] * info.m_vecViewUp.y	+ pViewProjY[2] * info.m_vecViewUp.z;  
	flViewDotY			*= flRadius;
	float flODotW		= pViewProjW[0] * vecOrigin.x			+ pViewProjW[1] * vecOrigin.y			+ pViewProjW[2] * vecOrigin.z			+ pViewProjW[3];
	float flViewDotW	= pViewProjW[0] * info.m_vecViewUp.x	+ pViewProjW[1] * info.m_vecViewUp.y	+ pViewProjW[2] * info.m_vecViewUp.z;
	flViewDotW			*= flRadius;
	float y0			= flODotY + flViewDotY;
	float w0			= flODotW + flViewDotW;
	y0					*= ( w0 >= 0.001f ) ? ( 1.0f / w0 ) : 1000.0f;
	float y1			= flODotY - flViewDotY;
	float w1			= flODotW - flViewDotW;
	y1					*= ( w1 >= 0.001f ) ? ( 1.0f / w1 ) : 1000.0f;

	// The divide-by-two here is because y goes from -1 to 1 in projection space
	return info.m_nViewportHeight * fabs( y1 - y0 ) * 0.5f;
}

void ComputeScreenSizeInfo( ScreenSizeComputeInfo_t *pInfo )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	VMatrix viewMatrix, projectionMatrix;
	pRenderContext->GetMatrix( MATERIAL_VIEW, &viewMatrix );
	pRenderContext->GetMatrix( MATERIAL_PROJECTION, &projectionMatrix );
	MatrixMultiply( projectionMatrix, viewMatrix, pInfo->m_matViewProj );

	int x, y, w, h;
	pRenderContext->GetViewport( x, y, w, h );
	pInfo->m_nViewportHeight = h;

	pRenderContext->GetWorldSpaceCameraVectors( NULL, NULL, &pInfo->m_vecViewUp );
}

void CClientLeafSystem::ComputeScreenFade( const ScreenSizeComputeInfo_t &info, float flMinScreenWidth, float flMaxScreenWidth, int nCount, AlphaInfo_t *pAlphaInfo )
{	
	if ( flMaxScreenWidth <= flMinScreenWidth )
	{
		flMaxScreenWidth = flMinScreenWidth;
	}
	if ( flMinScreenWidth <= 0 ) 
		return;

	float flFalloffFactor;
	if ( flMaxScreenWidth != flMinScreenWidth )
	{
		flFalloffFactor = 1.0f / ( flMaxScreenWidth - flMinScreenWidth );
	}
	else
	{
		flFalloffFactor = 1.0f;
	}
									    
	for ( int i = 0; i < nCount; ++i )
	{
		CClientAlphaProperty *pAlphaProp = pAlphaInfo[i].m_pAlphaProperty;
		if ( !pAlphaProp )
			continue;

		// Fade is inactive in this case
		if ( pAlphaProp->m_flFadeScale <= 0.0f )
			continue;

		float flPixelWidth = ComputeScreenSize( pAlphaInfo[i].m_vecCenter, pAlphaInfo[i].m_flRadius, info ) / pAlphaProp->m_flFadeScale;

		// NOTE: This is to account for an error in the original screen computations years ago
		flPixelWidth *= 2.0f;

		float flAlpha = 0.0f;
		if ( flPixelWidth > flMinScreenWidth )
		{
			if ( ( flMaxScreenWidth >= 0) && ( flPixelWidth < flMaxScreenWidth ) )
			{
				flAlpha = flFalloffFactor * (flPixelWidth - flMinScreenWidth );
			}
			else
			{
				flAlpha = 1.0f;
			}
		}

		pAlphaInfo[i].m_flFadeFactor = MIN( pAlphaInfo[i].m_flFadeFactor, flAlpha );
	}
}

extern ConVar cl_leveloverview;
#ifdef _DEBUG
extern ConVar r_FadeProps;
#endif

int CClientLeafSystem::ComputeTranslucency( const SetupRenderInfo_t &info, int nFrameNumber, int nCount, RenderableInfo_t **ppRenderables, BuildRenderListInfo_t *pRLInfo )
{
	AlphaInfo_t *pAlphaInfo = (AlphaInfo_t*)stackalloc( nCount * sizeof(AlphaInfo_t) );
	for ( int i = 0; i < nCount; ++i )
	{
		RenderableInfo_t *pInfo = ppRenderables[i];
		if ( IsLeafMarker( pInfo ) )
		{
			pAlphaInfo[i].m_pAlphaProperty = NULL;
			continue;
		}

		Vector vecCenter;
		VectorAdd( pRLInfo[i].m_vecMaxs, pRLInfo[i].m_vecMins, vecCenter );
		vecCenter *= 0.5f;
		pAlphaInfo[i].m_vecCenter = vecCenter;
		pAlphaInfo[i].m_flRadius = vecCenter.DistTo( pRLInfo[i].m_vecMaxs );
		pAlphaInfo[i].m_pAlphaProperty = pInfo->m_pAlphaProperty;
		pAlphaInfo[i].m_flFadeFactor = 1.0f;
	}

	for ( int i = 0; i < nCount; ++i )
	{
		// FIXME: Computing the base alpha could potentially be sorted by renderfx type
		CClientAlphaProperty *pAlphaProp = pAlphaInfo[i].m_pAlphaProperty;
		if ( pAlphaProp )
		{
			pRLInfo[i].m_nAlpha = pAlphaProp->ComputeRenderAlpha( );
			pRLInfo[i].m_bIgnoreZBuffer = pAlphaProp->IgnoresZBuffer();
		}
		else
		{
			pRLInfo[i].m_nAlpha = 255;
			pRLInfo[i].m_bIgnoreZBuffer = false;
		}
	}

	// If we're taking devshots, don't fade props at all
	bool bFadeProps = true;
#ifdef _DEBUG
	bFadeProps = r_FadeProps.GetBool();
#endif

	if ( info.m_nViewID == VIEW_3DSKY )
	{
		bFadeProps = false;
	}

	if ( !g_MakingDevShots && !cl_leveloverview.GetInt() && bFadeProps )
	{
		ComputeDistanceFade( info, nCount, pAlphaInfo, pRLInfo );

		ScreenSizeComputeInfo_t info;
		ComputeScreenSizeInfo( &info );

		float flMinLevelFadeArea, flMaxLevelFadeArea;
		modelinfo->GetLevelScreenFadeRange( &flMinLevelFadeArea, &flMaxLevelFadeArea );
		ComputeScreenFade( info, flMinLevelFadeArea, flMaxLevelFadeArea, nCount, pAlphaInfo );

		float flMinViewFadeArea, flMaxViewFadeArea;
		view->GetScreenFadeDistances( &flMinViewFadeArea, &flMaxViewFadeArea );
		ComputeScreenFade( info, flMinViewFadeArea, flMaxViewFadeArea, nCount, pAlphaInfo );

		for ( int i = 0; i < nCount; ++i )
		{
			if ( !pAlphaInfo[i].m_pAlphaProperty )
				continue;

			float flAlpha = pRLInfo[i].m_nAlpha * pAlphaInfo[i].m_flFadeFactor;
			int nAlpha = (int)flAlpha;
			pRLInfo[i].m_nAlpha = clamp( nAlpha, 0, 255 );
		}
	}

	// Update shadows
	for ( int i = 0; i < nCount; ++i )
	{
		CClientAlphaProperty *pAlphaProp = pAlphaInfo[i].m_pAlphaProperty;
		if ( !pAlphaProp || ( pAlphaInfo[i].m_pAlphaProperty->m_hShadowHandle == CLIENTSHADOW_INVALID_HANDLE ) )
			continue;

		int nAlpha = pRLInfo[i].m_nAlpha;
		if ( pAlphaProp->m_bShadowAlphaOverride )
		{
			nAlpha = pAlphaProp->m_pOuter->GetClientRenderable()->OverrideShadowAlphaModulation( nAlpha );
			nAlpha = clamp( nAlpha, 0, 255 );
		}
		g_pClientShadowMgr->SetFalloffBias( pAlphaInfo[i].m_pAlphaProperty->m_hShadowHandle, (255 - nAlpha) );
	}

	// Strip invisible ones out
	int nUniqueCount = 0;
	for ( int i = 0; i < nCount; ++i )
	{
		if ( !IsLeafMarker( ppRenderables[i] ) && ( !pRLInfo[i].m_nAlpha ) )
		{
			// Necessary for dependent models to be grabbed
			ppRenderables[i]->m_nRenderFrame--;
			continue;
		}

		ppRenderables[nUniqueCount] = ppRenderables[i];
		pRLInfo[nUniqueCount] = pRLInfo[i];
		++nUniqueCount;
	}
	return nUniqueCount;
}


//-----------------------------------------------------------------------------
// Computes bounds for all renderables
//-----------------------------------------------------------------------------
void CClientLeafSystem::ComputeBounds( int nCount, RenderableInfo_t **ppRenderables, BuildRenderListInfo_t *pRLInfo )
{
//	MiniProfilerGuard mpGuard(&g_mpComputeBounds);

	for ( int i = 0; i < nCount; ++i )
	{
		RenderableInfo_t *pInfo = ppRenderables[i];
		if ( IsLeafMarker( pInfo ) )
			continue;

		// UNDONE: Investigate speed tradeoffs of occlusion culling brush models too?
		pRLInfo[i].m_bPerformOcclusionTest = ( pInfo->m_nModelType == RENDERABLE_MODEL_STATIC_PROP || pInfo->m_nModelType == RENDERABLE_MODEL_STUDIOMDL ); 
		pRLInfo[i].m_nArea = pInfo->m_Area;
		pRLInfo[i].m_nAlpha = 255;	// necessary to set for shadow depth rendering

		// NOTE: This is inherently not threadsafe!!
		if ( ( pInfo->m_Flags & RENDER_FLAGS_BOUNDS_VALID ) == 0 )
		{
			CalcRenderableWorldSpaceAABB( pInfo->m_pRenderable, pInfo->m_vecAbsMins, pInfo->m_vecAbsMaxs );
			if ( ( pInfo->m_Flags & RENDER_FLAGS_BOUNDS_ALWAYS_RECOMPUTE ) == 0 )
			{
				C_BaseEntity *pEnt = pInfo->m_pRenderable->GetIClientUnknown()->GetBaseEntity();
				if ( !pEnt || !pEnt->GetMoveParent() )
				{
					pInfo->m_Flags |= RENDER_FLAGS_BOUNDS_VALID;
				}
			}
		}
#ifdef _DEBUG
		else
		{
			// If these assertions trigger, it means there's some state that GetRenderBounds
			// depends on which, on change, doesn't call ClientLeafSystem::RenderableChanged().
			Vector vecTestMins, vecTestMaxs;
			CalcRenderableWorldSpaceAABB( pInfo->m_pRenderable, vecTestMins, vecTestMaxs );
			Assert( VectorsAreEqual( vecTestMins, pInfo->m_vecAbsMins, 1e-3 ) );
			Assert( VectorsAreEqual( vecTestMaxs, pInfo->m_vecAbsMaxs, 1e-3 ) );
		}
#endif

		pRLInfo[i].m_vecMins = pInfo->m_vecAbsMins;
		pRLInfo[i].m_vecMaxs = pInfo->m_vecAbsMaxs;
	}
}


//-----------------------------------------------------------------------------
// Culls renderables based on view frustum + areaportals
//-----------------------------------------------------------------------------

int CClientLeafSystem::ExtractCulledRenderables( const SetupRenderInfo_t &info, int nCount, RenderableInfo_t **ppRenderables, BuildRenderListInfo_t *pRLInfo )
{
//	CMiniProfilerGuard mpGuard(&g_mpCullRenderables);
	bool bPortalTestEnts = r_PortalTestEnts.GetBool() && !r_portalsopenall.GetBool();

	// FIXME: sort by area and inline cull. Should make it a bunch faster
	int nUniqueCount = 0;
	if ( bPortalTestEnts )
	{
		Frustum_t *list[MAX_MAP_AREAS];
		engine->GetFrustumList( list, ARRAYSIZE(list) );

		fltx4 f4Center = LoadUnalignedSIMD( &info.m_vecRenderOrigin.x );
		fltx4 f4RadiusSq = ReplicateX4( info.m_flRenderDistSq ); 
		for ( int i = 0; i < nCount; ++i )
		{
			RenderableInfo_t *pInfo = ppRenderables[i];
			BuildRenderListInfo_t &rlInfo = pRLInfo[i];
			if ( !IsLeafMarker( pInfo ) )
			{
				int frustumIndex = rlInfo.m_nArea + 1;
				if ( list[frustumIndex]->CullBox( rlInfo.m_vecMins, rlInfo.m_vecMaxs ) )
				{
					// Necessary for dependent models to be grabbed
					pInfo->m_nRenderFrame--;
					continue;
				}

				// Checks if box is intersecting sphere; we don't use IsBoxIntersectingSphere
				// because we want to cache off the sq distance for fade computations
				fltx4 f4Mins = LoadUnalignedSIMD( &rlInfo.m_vecMins.x );
				fltx4 f4Maxs = LoadUnalignedSIMD( &rlInfo.m_vecMaxs.x );
				// L4D2's collisionutils.h has a SIMD CalcSqrDistanceToAABB; 2019's has only the Vector version, with the
				// same body inlined into IsBoxIntersectingSphere. Expand L4D2's helper here so both stay one formula.
				fltx4 f4MinDelta = SubSIMD( f4Mins, f4Center );
				fltx4 f4MaxDelta = SubSIMD( f4Center, f4Maxs );
				f4MinDelta = MaxSIMD( f4MinDelta, Four_Zeros );
				f4MaxDelta = MaxSIMD( f4MaxDelta, Four_Zeros );
				fltx4 f4Delta = AddSIMD( f4MinDelta, f4MaxDelta );
				fltx4 f4DistSq = Dot3SIMD( f4Delta, f4Delta );
				if ( !IsAllGreaterThan( f4RadiusSq, f4DistSq ) )
				{
					// Necessary for dependent models to be grabbed
					pInfo->m_nRenderFrame--;
					continue;
				}

				// Cache off the dist to camera sq
				rlInfo.m_flDistToCameraSq = SubFloat( f4DistSq, 0 );
			}
			pRLInfo[nUniqueCount] = rlInfo;
			ppRenderables[nUniqueCount] = pInfo;
			++nUniqueCount;
		}

		return nUniqueCount;
	}

	// Debug mode, doesn't need to be fast
	for ( int i = 0; i < nCount; ++i )
	{
		RenderableInfo_t *pInfo = ppRenderables[i];
		BuildRenderListInfo_t &rlInfo = pRLInfo[i];
		if ( !IsLeafMarker( pInfo ) )
		{
			// cull with main frustum
			if ( engine->CullBox( rlInfo.m_vecMins, rlInfo.m_vecMaxs ) )
			{
				// Necessary for dependent models to be grabbed
				pInfo->m_nRenderFrame--;
				continue;
			}
			rlInfo.m_flDistToCameraSq = 0.0f;
		}
		pRLInfo[nUniqueCount] = rlInfo;
		ppRenderables[nUniqueCount] = pInfo;
		++nUniqueCount;
	}
	return nUniqueCount;
}

//-----------------------------------------------------------------------------
// Culls renderables based on occlusion
//-----------------------------------------------------------------------------
int CClientLeafSystem::ExtractOccludedRenderables( int nCount, RenderableInfo_t **ppRenderables, BuildRenderListInfo_t *pRLInfo )
{
	static ConVarRef r_occlusion("r_occlusion");

	// occlusion is off, just return
	if ( !r_occlusion.GetBool() )
		return nCount;

	// The engine keeps occlusion per view; test against the view being built
	const int nOcclusionViewId = engine->GetOcclusionViewId();
	int nUniqueCount = 0;
	for ( int i = 0; i < nCount; ++i )
	{
		RenderableInfo_t *pInfo = ppRenderables[i];
		BuildRenderListInfo_t &rlInfo = pRLInfo[i];
		if ( !IsLeafMarker( pInfo ) )
		{
			if ( rlInfo.m_bPerformOcclusionTest )
			{
				// test to see if this renderable is occluded by the engine's occlusion system
				if ( engine->IsOccluded( nOcclusionViewId, rlInfo.m_vecMins, rlInfo.m_vecMaxs ) )
				{
					// Necessary for dependent models to be grabbed
					pInfo->m_nRenderFrame--;
					continue;
				}
			}
		}
		pRLInfo[nUniqueCount] = rlInfo;
		ppRenderables[nUniqueCount] = pInfo;
		++nUniqueCount;
	}

	return nUniqueCount;
}


//-----------------------------------------------------------------------------
// Adds renderables into their final lists
//-----------------------------------------------------------------------------
void CClientLeafSystem::AddDependentRenderables( const SetupRenderInfo_t &info )
{
	// NOTE: This turns out to have non-zero cost.
	// Remove early out if we actually end up needing to use this
	return;

	CClientRenderablesList *pRenderList = info.m_pRenderList;
	pRenderList->m_nBoneSetupDependencyCount = 0;
	for ( int i = 0; i < RENDER_GROUP_COUNT; ++i )
	{
		int nCount = pRenderList->m_RenderGroupCounts[i];
		for ( int j = 0; j < nCount; ++j )
		{
			IClientRenderable *pRenderable = pRenderList->m_RenderGroups[i][j].m_pRenderable;
			C_BaseEntity *pEnt = pRenderable->GetIClientUnknown()->GetBaseEntity();
			if ( !pEnt )
				continue;

			while ( pEnt->IsFollowingEntity() || ( pEnt->GetMoveParent() && pEnt->GetParentAttachment() > 0 ) )
			{
				pEnt = pEnt->GetMoveParent();
				ClientRenderHandle_t hParent = pEnt->GetRenderHandle();
				Assert( hParent != INVALID_CLIENT_RENDER_HANDLE );
				if ( hParent == INVALID_CLIENT_RENDER_HANDLE )
					continue;
				RenderableInfo_t &parentInfo = m_Renderables[hParent];
				if ( parentInfo.m_nRenderFrame != info.m_nRenderFrame )
				{
					parentInfo.m_nRenderFrame = info.m_nRenderFrame;
					pRenderList->m_pBoneSetupDependency[ pRenderList->m_nBoneSetupDependencyCount++ ] = pEnt->GetClientRenderable();
				}
			}
		}
	}
}



//-----------------------------------------------------------------------------
// Adds renderables into their final lists
//-----------------------------------------------------------------------------
void CClientLeafSystem::AddRenderablesToRenderLists( const SetupRenderInfo_t &info, int nCount, RenderableInfo_t **ppRenderables, BuildRenderListInfo_t *pRLInfo, int nDetailCount, DetailRenderableInfo_t *pDetailInfo )
{
	CClientRenderablesList::CEntry *pTranslucentEntries = info.m_pRenderList->m_RenderGroups[RENDER_GROUP_TRANSLUCENT];
	int &nTranslucentEntries = info.m_pRenderList->m_RenderGroupCounts[RENDER_GROUP_TRANSLUCENT];
	int nTranslucent = 0;
	int nCurDetail = 0;
	int nWorldListLeafIndex = -1;
	for ( int i = 0; i < nCount; ++i )
	{
		RenderableInfo_t *pInfo = ppRenderables[i];
		if ( IsLeafMarker( pInfo ) )
		{
			// Add detail props for this leaf
			for( ; nCurDetail < nDetailCount; ++nCurDetail )
			{
				DetailRenderableInfo_t &detailInfo = pDetailInfo[nCurDetail];
				if ( detailInfo.m_nLeafIndex > nWorldListLeafIndex )
					break;
				Assert( detailInfo.m_nLeafIndex == nWorldListLeafIndex );
				AddRenderableToRenderList( *info.m_pRenderList, detailInfo.m_pRenderable, 
					nWorldListLeafIndex, detailInfo.m_nRenderGroup, RENDERABLE_MODEL_ENTITY, detailInfo.m_InstanceData.m_nAlpha );
			}

			int nNewTranslucent = nTranslucentEntries - nTranslucent;
			if( ( nNewTranslucent != 0 ) && info.m_bDrawTranslucentObjects )
			{
				// Sort the new translucent entities.
				SortEntities( info.m_vecRenderOrigin, info.m_vecRenderForward, &pTranslucentEntries[nTranslucent], nNewTranslucent );
			}
			nTranslucent = nTranslucentEntries;
			nWorldListLeafIndex++;
			continue;
		}

		bool bIsTranslucent = ( pRLInfo[i].m_nAlpha != 255 ) || ( pInfo->m_nTranslucencyType != RENDERABLE_IS_OPAQUE ); 
		if ( !bIsTranslucent )
		{
			AddRenderableToRenderList( *info.m_pRenderList, pInfo->m_pRenderable, 
				nWorldListLeafIndex, RENDER_GROUP_OPAQUE, pInfo->m_nModelType, pRLInfo[i].m_nAlpha );
			continue;
		}

		// FIXME: Remove call to GetFXBlend
		bool bIsTwoPass = ( pInfo->m_nTranslucencyType == RENDERABLE_IS_TWO_PASS ) && ( pRLInfo[i].m_nAlpha == 255 );	// Two pass?

		// Add to appropriate list if drawing translucent objects (shadow depth mapping will skip this)
		if ( info.m_bDrawTranslucentObjects ) 
		{
			RenderGroup_t group = pRLInfo[i].m_bIgnoreZBuffer ? RENDER_GROUP_TRANSLUCENT_IGNOREZ : RENDER_GROUP_TRANSLUCENT;

			AddRenderableToRenderList( *info.m_pRenderList, pInfo->m_pRenderable, 
				nWorldListLeafIndex, group, pInfo->m_nModelType, pRLInfo[i].m_nAlpha, bIsTwoPass );
		}

		if ( bIsTwoPass )	// Also add to opaque list if it's a two-pass model... 
		{
			AddRenderableToRenderList( *info.m_pRenderList, pInfo->m_pRenderable, 
				nWorldListLeafIndex, RENDER_GROUP_OPAQUE, pInfo->m_nModelType, 255, bIsTwoPass );
		}
	}

	// Add detail props for this leaf
	for( ; nCurDetail < nDetailCount; ++nCurDetail )
	{
		DetailRenderableInfo_t &detailInfo = pDetailInfo[nCurDetail];
		if ( detailInfo.m_nLeafIndex > nWorldListLeafIndex )
			break;
		Assert( detailInfo.m_nLeafIndex == nWorldListLeafIndex );
		AddRenderableToRenderList( *info.m_pRenderList, detailInfo.m_pRenderable, 
			nWorldListLeafIndex, detailInfo.m_nRenderGroup, RENDERABLE_MODEL_ENTITY, detailInfo.m_InstanceData.m_nAlpha );
	}

	int nNewTranslucent = nTranslucentEntries - nTranslucent;
	if( ( nNewTranslucent != 0 ) && info.m_bDrawTranslucentObjects )
	{
		// Sort the new translucent entities.
		SortEntities( info.m_vecRenderOrigin, info.m_vecRenderForward, &pTranslucentEntries[nTranslucent], nNewTranslucent );
	}

	AddDependentRenderables( info );
}

static ConVar r_drawallrenderables( "r_drawallrenderables", "0", FCVAR_CHEAT, "Draw all renderables, even ones inside solid leaves." );

//-----------------------------------------------------------------------------
// Main entry point to build renderable lists
//-----------------------------------------------------------------------------
void CClientLeafSystem::BuildRenderablesList( const SetupRenderInfo_t &info )
{
	ASSERT_NO_REENTRY();

	// Deal with detail objects
	CUtlVectorFixedGrowable< DetailRenderableInfo_t, 2048 > detailRenderables( 2048 );

	// Get the fade information for detail objects
	float flDetailDist = g_pDetailObjectSystem->ComputeDetailFadeInfo( &info.m_pRenderList->m_DetailFade );
	g_pDetailObjectSystem->BuildRenderingData( detailRenderables, info, flDetailDist, info.m_pRenderList->m_DetailFade );

	// First build a non-unique list of renderables, separated by special leaf markers
	CUtlVectorFixedGrowable< RenderableInfo_t *, 2048 > orderedList( 2048 );

	if ( info.m_nViewID != VIEW_3DSKY && r_drawallrenderables.GetBool() )
	{
		// HACK - treat all renderables as being in first visible leaf
		int leaf = info.m_pWorldListInfo->m_pLeafDataList[ 0 ].leafIndex;
		orderedList.AddToTail( LeafToMarker( leaf ) );

		for ( int i = m_Renderables.Head(); i != m_Renderables.InvalidIndex(); i = m_Renderables.Next( i ) )
		{
			orderedList.AddToTail( &m_Renderables[ i ] );
		}
	}
	else
	{
		int leaf = 0;
		for ( int i = 0; i < info.m_pWorldListInfo->m_LeafCount; ++i )
		{
			leaf = info.m_pWorldListInfo->m_pLeafDataList[i].leafIndex;
			orderedList.AddToTail( LeafToMarker( leaf ) );

			// iterate over all elements in this leaf
			unsigned short idx = m_RenderablesInLeaf.FirstElement(leaf);
			for ( ; idx != m_RenderablesInLeaf.InvalidIndex(); idx = m_RenderablesInLeaf.NextElement( idx ) )
			{
				orderedList.AddToTail( &m_Renderables[ m_RenderablesInLeaf.Element(idx) ] );
			}
		}
	}

	// Debugging
	int nCount = orderedList.Count();
	RenderableInfo_t **ppRenderables = orderedList.Base();
	nCount = ExtractDuplicates( info.m_nRenderFrame, nCount, ppRenderables );
	nCount = ExtractStaticProps( nCount, ppRenderables );
	nCount = ExtractSplitscreenRenderables( nCount, ppRenderables );

	if ( !info.m_bDrawTranslucentObjects )
	{
		nCount = ExtractTranslucentRenderables( nCount, ppRenderables );
	}

	CUtlVectorFixedGrowable< BuildRenderListInfo_t, 2048 > RLInfo;
	RLInfo.SetCount( nCount );
	ComputeBounds( nCount, ppRenderables, RLInfo.Base() );

	nCount = ExtractCulledRenderables( info, nCount, ppRenderables, RLInfo.Base() );

	if ( info.m_bDrawTranslucentObjects )
	{
		nCount = ComputeTranslucency( info, gpGlobals->framecount /*info.m_nRenderFrame*/, nCount, ppRenderables, RLInfo.Base() );
	}

	nCount = ExtractOccludedRenderables( nCount, ppRenderables, RLInfo.Base() );

	AddRenderablesToRenderLists( info, nCount, ppRenderables, RLInfo.Base(), detailRenderables.Count(), detailRenderables.Base() );
}


#ifdef TERROR

//-----------------------------------------------------------------------------
// NOTE: This is expensive!! Added as a hack for L4D. Don't use this!
//-----------------------------------------------------------------------------
bool CClientLeafSystem::IsFrustumCulledForGlowEffect( ClientRenderHandle_t handle )
{
	// NOTE: This is TERROR only because we're close to ship and we should
	// come up with a better, less slow way of doing this
	if ( handle == INVALID_CLIENT_RENDER_HANDLE )
		return false;

	RenderableInfo_t &info = m_Renderables[ handle ];
	if ( ( info.m_Flags & RENDER_FLAGS_BOUNDS_VALID ) == 0 )
	{
		CalcRenderableWorldSpaceAABB( info.m_pRenderable, info.m_vecAbsMins, info.m_vecAbsMaxs );
		if ( ( info.m_Flags & RENDER_FLAGS_BOUNDS_ALWAYS_RECOMPUTE ) == 0 )
		{
			C_BaseEntity *pEnt = info.m_pRenderable->GetIClientUnknown()->GetBaseEntity();
			if ( !pEnt || !pEnt->GetMoveParent() )
			{
				info.m_Flags |= RENDER_FLAGS_BOUNDS_VALID;
			}
		}
	}

	return engine->CullBox( info.m_vecAbsMins, info.m_vecAbsMaxs );
}

#endif

RenderGroup_t CClientLeafSystem::GenerateRenderListEntry( IClientRenderable *pRenderable, CClientRenderablesList::CEntry &entryOut )
{
	ClientRenderHandle_t iter = m_Renderables.Head();
	while( m_Renderables.IsValidIndex( iter ) )
	{
		RenderableInfo_t &info = m_Renderables.Element( iter );
		if( info.m_pRenderable == pRenderable )
		{			
			int nAlpha = info.m_pAlphaProperty ? info.m_pAlphaProperty->ComputeRenderAlpha( ) : 255;
			bool bIsTranslucent = ( nAlpha != 255 ) || ( info.m_nTranslucencyType != RENDERABLE_IS_OPAQUE ); 

			entryOut.m_pRenderable = pRenderable;
			entryOut.m_iWorldListInfoLeaf = 0; //info.m_RenderLeaf;			
			entryOut.m_TwoPass = ( info.m_nTranslucencyType == RENDERABLE_IS_TWO_PASS );
			entryOut.m_nModelType = info.m_nModelType;
			entryOut.m_InstanceData.m_nAlpha = nAlpha;
			if ( !bIsTranslucent )
				return RENDER_GROUP_OPAQUE;
			return info.m_pAlphaProperty->IgnoresZBuffer() ? RENDER_GROUP_TRANSLUCENT_IGNOREZ : RENDER_GROUP_TRANSLUCENT;
		}
		iter = m_Renderables.Next( iter );
	}

	entryOut.m_pRenderable = NULL;
	entryOut.m_iWorldListInfoLeaf = 0;
	entryOut.m_TwoPass = false;
	entryOut.m_nModelType = RENDERABLE_MODEL_ENTITY;
	entryOut.m_InstanceData.m_nAlpha = 255;

	return RENDER_GROUP_COUNT;
}
