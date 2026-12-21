//========= Copyright c 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Physics2 interfaces to vphysics DLL
//
// $NoKeywords: $
//=============================================================================//

#ifndef VPHYSICS2_INTERFACE_HDR
#define VPHYSICS2_INTERFACE_HDR

#include "tier0/platform.h"
#include "datalinker_interface.h"
#include "mathlib/ssemath.h"
#include "mathlib/vector4d.h"
#include "appframework/iappsystem.h"
#include "vphysics/constraints.h"
#include "vphysics2/actor_interface.h"
#include "vphysics2/shape_interface.h"
#include "tier1/strtools.h"

#define PHYSICS2_ENABLE_DEBUG_CONTEXT 1

#if PHYSICS2_ENABLE_DEBUG_CONTEXT
#define PHYSICS2_DEBUG_CONTEXT() CPhysics2AutoDebugContext autoDebugContext##__LINE__(__FILE__,__LINE__);
#define PHYSICS2_DEBUG_CONTEXT_FUNCTION() CPhysics2AutoDebugContext autoDebugContext##__LINE__(__FUNCTION__,0);
#else
#define PHYSICS2_DEBUG_CONTEXT()
#define PHYSICS2_DEBUG_CONTEXT_FUNCTION()
#endif


class Vector4DAligned;
struct mesh_simplifyparams_t;
class CCommand;
struct Physics2VCollide_t;
struct objectparams_t;

class CPhysics2Shape: public IPhysics2Shape {};
class CPhysics2Polytope: public CPhysics2Shape {}; // maps to CPhysics2PolytopeShape
class CPhysics2Polysoup: public CPhysics2Shape {}; // maps to CPhysics2PolysoupShape (hkpSimpleMeshShape)
class CPhysics2Sphere: public CPhysics2Shape {};
class CPhysics2Capsule: public CPhysics2Shape {};
class CPhysics2Box: public CPhysics2Shape {};
class CPhysics2Compound: public CPhysics2Shape {};
class CPhysics2Mopp: public CPhysics2Shape {};     // includes Mopp and vertex, triangle and convex data
abstract_class IPhysics2Actor;	  // maps to hkpRigidBody
class CPhysics2Inertia {};  // maps to hkpMassProperties
class IPhysics2Constraint: public IPhysicsConstraint
{
public:
	virtual class NxJoint * GetNxJoint() = 0;
	virtual void Slowdown( float flHowMuch ) = 0;
	virtual IPhysics2Constraint * GetPhysics2Constraint() { return this; }
};

struct Ray_t;
class ITraceFilter;

namespace Physics2
{
inline const Vector ToVector( const fltx4 & f4 )
{
	return Vector( SubFloat( f4, 0 ), SubFloat( f4, 1 ), SubFloat( f4, 2 ) );
}

inline const Vector ToVector ( const Vector4D &v4 )
{
	return v4.AsVector3D();
}


inline const fltx4 ToFloat4( const Vector &v )
{
	return LoadUnaligned3SIMD( &v );
}

struct ALIGN16 Bbox_t
{
	::Vector4D mins, maxs;
	void Join( const Vector4D & other )
	{
		fltx4 f4Other = LoadUnalignedSIMD(&other);
		fltx4 f4Mins = LoadAlignedSIMD(&mins);
		fltx4 f4Maxs = LoadAlignedSIMD(&maxs);
		StoreAlignedSIMD(&mins.x, MinSIMD( f4Mins, f4Other ) );
		StoreAlignedSIMD(&maxs.x, MaxSIMD( f4Maxs, f4Other ) );
	}

	void Join( const Bbox_t & other )
	{
		Join( other.mins );
		Join( other.maxs );
	}
	
	void InitEmpty()
	{
		mins.Init( FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX );
		maxs.Init( -FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX );
	}
};
}

// raycast structure
struct ALIGN16 Physics2Raycast1_t
{
	Vector m_origin;
	uint32 m_filterInfo;
	Vector m_target;
	float m_hitFraction;
	Vector m_hitPoint; // [OUT] where the object was hit
	float m_pad4;
	Vector m_hitNormal; // [OUT]
	IPhysics2Actor *m_hitActor; // [OUT] NULL if nothing was hit, the hit actor if it was hit
};


///////////////////////////////////////////////////////////////////////////
// This interface is used both as input to and output from IPhysics2
// It's because we sometimes have to cook some meshes and then supply them
// as input to cook aggregate meshes. It's tool-time thing, so there's no deep
// reason behind using this interface both as result value and callback.
// It's possible to implement a few methods in IPhysics2 that would take/return
// raw triangle and vertex data.
//
abstract_class IPhysics2CookedMeshBase
{
public:
	virtual uint GetType()const = 0;
	virtual uint NumVertices() = 0;
	virtual uint NumTriangles() = 0;
	virtual void GetVertices( float *pVertsOut, uint nByteStride, const float factor = 1.0f ) = 0;
	virtual void GetTriangles( int32 *__restrict pTrisOut, uint nByteStride ) = 0;
	virtual uint GetSizeOf() = 0;
	virtual void*Serialize( DataLinker::IStream *pStream ) = 0;
	virtual CPhysics2Shape *GetShape() = 0;
	virtual void Validate() = 0;
	virtual uint GetSizeOfRuntime() {return 0;}
	// reserved virtual table entries
	virtual void DetachShape( ) {}
	virtual void GetSurfaceProps( int *pSurfacePropsOut ) { GetShape()->GetSurfaceProps( pSurfacePropsOut );/*Q_memset( pSurfacePropsOut, 0, sizeof( *pSurfacePropsOut ) * NumTriangles() );*/ }
	virtual void SetSurfaceProps( const int *pSurfaceProps ) { GetShape()->BindSurfaceProp( pSurfaceProps ); }
	virtual float GetSkinWidth( ) { return 0.0f; }
};

// incomplete implementation of IPhysics2CookedMeshBase is ok in some cases
class CPhysics2CustomMeshBase: public IPhysics2CookedMeshBase
{
public:
	//virtual uint GetType()const {return PHYSICS2_MESH_TYPE_CUSTOM;}
	uint GetSizeOf()
	{
		return 0;
	}
	virtual uint GetSizeOfRuntime()const 
	{
		return 0;
	}
	virtual void*Serialize( DataLinker::IStream *pStream )const
	{
		return NULL;
	};
	CPhysics2Shape *GetShape()
	{
		return NULL;
	}
	void Validate()
	{
	}
};

abstract_class IPhysics2CookedPolytope :
public IPhysics2CookedMeshBase
{
public:
	virtual CPhysics2Polytope* GetPolytope() = 0;
protected:
	virtual ~IPhysics2CookedPolytope() {}
};

abstract_class IPhysics2CookedPolysoup :
public IPhysics2CookedMeshBase
{
public:
	virtual CPhysics2Polysoup* GetPolysoup() = 0;
	virtual void ExportObj( const char *szPath ) = 0;
protected:
	virtual ~IPhysics2CookedPolysoup() {}
};

abstract_class IPhysics2CookedCompound :
public IPhysics2CookedMeshBase
{
public:
	virtual CPhysics2Compound* GetCompound() = 0;
	virtual int Reserved0(int) {return 0;}
protected:
	virtual ~IPhysics2CookedCompound() {}
};

abstract_class IPhysics2CookedCapsule :
public IPhysics2CookedMeshBase
{
public:
	virtual CPhysics2Capsule* GetCapsule() = 0;
	virtual matrix3x4_t GetLocalTransform() = 0;
	virtual float GetRadius() = 0;
	virtual float GetHeight() = 0;
protected:
	virtual ~IPhysics2CookedCapsule() {}
};

abstract_class IPhysics2CookedMopp:
public IPhysics2CookedMeshBase
{
public:
	virtual CPhysics2Mopp* GetMopp()const = 0;
protected:
	virtual ~IPhysics2CookedMopp() {}
};


abstract_class IPhysics2CookedInertia
{
public:
	virtual const CPhysics2Inertia* GetInertia()const = 0;
	virtual void *Serialize( DataLinker::IStream *pStream )const = 0;
	virtual void SetMass( float flMass ) = 0;
	virtual float GetMass() = 0;
protected:
	virtual ~IPhysics2CookedInertia() {}
};


abstract_class IPhysics2Level
{
public:
	virtual bool HasMopp() = 0;
	virtual int NumMeshes() = 0;
	virtual int GetSizeOfRuntime() = 0;
};



// the color has ARGB format. In little-endian memory layout , it's {b,g,r,a}

// Used to store a single point and colour for debug rendering.
struct Physics2DebugPoint_t
{
	Vector p;
	uint32 color;
};

//Used to store a single line and colour for debug rendering.
struct Physics2DebugLine_t
{
	Vector p0;
	Vector p1;
	uint32 color;
};

// Used to store a single triangle and colour for debug rendering.
struct Physics2DebugTriangle_t
{
	Vector p0;
	Vector p1;
	Vector p2;
	uint32 color;
};


struct Physics2DebugRenderableData_t
{
	Physics2DebugRenderableData_t(): m_nVersion ( sizeof( Physics2DebugRenderableData_t ) )  {}

	uint32 m_nVersion;

	uint32 m_nPointCount;
	uint32 m_nLineCount;
	uint32 m_nTriangleCount;

	const Physics2DebugPoint_t* m_pPoints;
	const Physics2DebugLine_t* m_pLines;
	const Physics2DebugTriangle_t* m_pTriangles;

	float m_flScale;
};


abstract_class IPhysics2DebugRenderable
{
public:
	virtual void Release() = 0;
	virtual uint GetPointCount() = 0;
	virtual const Physics2DebugPoint_t * GetPoints() = 0;
	virtual uint GetLineCount() = 0;
	virtual const Physics2DebugLine_t * GetLines() = 0;
	virtual uint GetTriangleCount() = 0;
	virtual const Physics2DebugTriangle_t * GetTriangles() = 0;
};

//
// all flags to these interfaces are located in vphysics2_interface_flags.h
// so it's easy to change/add flags without recompiling everything
//
abstract_class IPhysics2Cook;
abstract_class IPhysics2World;
abstract_class IPhysics2ResourceManager;
abstract_class IPhysics2Collision;
abstract_class IPhysicsEnvironment;

// interfaces/interfaces.h still names v0.3; whoever includes this header has always got v0.5.
#undef VPHYSICS2_INTERFACE_VERSION
#define VPHYSICS2_INTERFACE_VERSION	"Physics2 Interface v0.5"
enum { PHYSICS2_COOK_VERSION = 1};

abstract_class IPhysics2:
public IAppSystem
{
public:
	virtual IPhysics2World* CreateWorld( uint flags = 0, IPhysicsEnvironment *pEnv = NULL, IPhysicsObject *pWorldProxy = NULL ) = 0; // NewWorld ?
	virtual int NumWorlds() = 0;
	virtual IPhysics2World * GetWorld( int nWorld ) = 0;
	virtual void Destroy( IPhysics2World *pWorld ) = 0; // Free? Release? Delete? Destruct?

	virtual IPhysics2Cook *GetCook( int nVersion = PHYSICS2_COOK_VERSION ) = 0;
	virtual IPhysics2ResourceManager *GetResourceManager() = 0;
	virtual IPhysics2Collision *GetCollision() = 0;

	// what version of binary data does this build generate?
	virtual int GetSerializeVersion() = 0;
	virtual int NumThreads() = 0;

	virtual void DestroyOrphan( IPhysics2Actor*pActor ) = 0;

	virtual IPhysics2World* AttachWorld( class NxScene *pScene, uint nFlags = 0 ) = 0;
	virtual void EnableVisualDebugger( bool bEnable ) = 0;

	virtual void PushDebugContext( const char *pFile, int nLine ) = 0;
	virtual void PopDebugContext() = 0;

	virtual bool FileSave( const char *szFileName ) = 0;
	virtual bool FileLoad( const char *szFileName ) = 0;

	virtual const char * GetCapsCStr() = 0;
	virtual void SetDebugFlags( bool bValveDlls, bool bDebugDlls ) = 0;

	virtual int GetSupportLevel( int nFeature = 0 ) = 0; // this is largerly arbitrary number for testing new features.

	virtual void HintCamera( const Vector &origin, const Vector &forward, const Vector &up ) = 0;

	virtual bool SetUseHardware( bool bUse ) = 0;
	
	virtual void DumpState( const CCommand & args ) = 0;

	enum BuildEnum { PHYSX_SYSTEM, PHYSX_LOCAL_RUNTIME, PHYSX_LOCAL_TOOLS };
	virtual bool SetUseBuild( BuildEnum nBuild ) = 0;

	virtual bool IsModelExcluded( const char *pRelativePath ) = 0;
	virtual void SetInGame( bool bInGame ) = 0; // hint Physics2 that it is being run inside the game, not inside tools
	virtual bool IsInGame() = 0;
	
	virtual void OnFrameEvent( int nEvent, void *pData = NULL ) = 0;
};



// safe conversion
inline IPhysicsObject * GetPhysicsObject( IPhysics2Actor * pActor )
{
	return pActor ? pActor->GetPhysicsObject() : NULL ;
}

inline IPhysicsObject * GetPhysicsObjectUnmutable( IPhysics2Actor * pActor )
{
	return pActor ? pActor->GetPhysicsObjectUnmutable() : NULL ;
}


abstract_class IPhysics2Collision
{
public:
	virtual void Login( IPhysics2Level* ) = 0;

	//virtual IPhysics2Level* Login(struct dphyslevelV0_t *pRoot) = 0; // Unserialize() then Login()
	virtual void Logout( IPhysics2Level* ) = 0; // Logout() then Release()

	// static collision queries may go here, like in old physics
	// but it's probably better to keep them all in World and just have a flag to do...
	//virtual void Raytrace(...){}
	//virtual void SphereCast(...){}

	enum OverlapResult_t
	{
		OVERLAP_HIT,
		OVERLAP_NO_HIT,
		OVERLAP_NOT_IMPLEMENTED
	};
	virtual int GetOverlap( const CPhysics2Shape *pShape0, const matrix3x4_t &xform0, const CPhysics2Shape *pShape1, const matrix3x4_t &xform1, float flMinSeparation = 0.0f ) = 0;
};


abstract_class IPhysics2Collection
{
public:
	virtual ~IPhysics2Collection() {}
	virtual bool Add( IPhysics2Actor *pActor ) = 0;
	virtual bool Add( IPhysics2Constraint *pConstraint ) = 0;
	virtual bool SaveFile( const char *szFilePath ) = 0;
};

struct Physics2AirDrag_t
{
	int m_nSizeOfThis;
	Physics2AirDrag_t()
	{
		m_nSizeOfThis = sizeof(*this);
	}
	Vector m_vecDragBase, m_vecAngDragBase;
};


// heavy-cooking interface, should not be used at runtime
abstract_class IPhysics2Cook
{
public:
	virtual void SetSkinWidth( float skinWidth ) = 0; // sets default skin/envelope/convex radius width

	// produce a convex element from planes (csg of planes). ax+by+cz-d==0, the normal (a,b,c) points OUTSIDE the polytope
	virtual IPhysics2CookedPolytope *CookPolytopeFromPlanes( const Vector4DAligned*pPlanes, int planeCount ) = 0;
	virtual IPhysics2CookedPolytope *CookPolytopeFromVertices( const Vector4DAligned*pVertices, int vertexCount ) = 0;

	// this cooking function takes IPhysics2CookedMeshBase as input. You should implement the NumVertices() and GetVertices() of that interface to supply
	// this cooking function with input data. NumTriangles() and GetTriangles() are used to filter out vertices not referenced by triangles
	// if you want, you can add a flag here that will not use triangles at all
	virtual IPhysics2CookedPolytope *CookPolytope( IPhysics2CookedMeshBase *pMesh ) = 0;

	// this cooking function takes IPhysics2CookedMeshBase as input. You should implement the main methods of that interface to supply
	// this cooking function with input data
	virtual IPhysics2CookedPolytope *CookPolytopeFromMeshes( IPhysics2CookedMeshBase *const* ppMeshes, int numMeshes ) = 0;
	//virtual void* Serialize(const CPhysics2Polytope *pShape, DataLinker::IStream *pStream) = 0;
	virtual void Destroy( IPhysics2CookedPolytope *pShape, unsigned flags = 0 ) = 0; // Cook and World interfaces may use different memory pools, so Release/Destroy methods are separate for both

	virtual IPhysics2CookedPolysoup *CookPolysoupFromMeshes( IPhysics2CookedMeshBase *const* ppMeshes, int numMeshes ) = 0;
	//virtual void* Serialize(const CPhysics2Polysoup *pPolysoup, DataLinker::IStream *pStream) = 0;
	virtual void Destroy( IPhysics2CookedPolysoup * ) = 0;

	virtual IPhysics2CookedInertia *CookInertia( const CPhysics2Shape *pShape ) = 0;
	virtual void* Serialize( const CPhysics2Inertia *pInertia, DataLinker::IStream *pStream ) = 0;
	virtual void Destroy( IPhysics2CookedInertia *pInertia, unsigned flags = 0 ) = 0;

	virtual IPhysics2CookedMopp *CookMopp( IPhysics2CookedMeshBase *const*ppMeshes, int numMeshes ) = 0;
	//virtual void* Serialize(const CPhysics2Mopp *pMopp, DataLinker::IStream *pStream) = 0;
	virtual void Destroy( IPhysics2CookedMopp *, uint flags = 0 ) = 0;

	virtual void Destroy( IPhysics2CookedMeshBase *, uint flags = 0 ) = 0;

	virtual void ExportObj( const char *szFileName, IPhysics2CookedMeshBase *const*ppMeshes, int numMeshes ) = 0;

	virtual IPhysics2CookedInertia *CookInertia( const CPhysics2Shape *pShape, float flDensityMultiplier ) = 0;

	virtual IPhysics2Collection * CreateCollection( const char *pCollectionId = NULL, const char * pUserProperties = NULL ) = 0;
	virtual IPhysics2Collection * LoadCollection( const char *szFilePath ) = 0;
	virtual void DestroyCollection( IPhysics2Collection *, uint nReserved = 0 ) = 0;

	virtual IPhysics2CookedCapsule * CookCapsule( IPhysics2CookedMeshBase * pMesh ) = 0;
	virtual IPhysics2CookedCapsule * CookCapsule( CPhysics2Polytope * pPolytope ) = 0;

	virtual void SetCapsuleRadiusMul( float flCapsuleRadiusMul ) = 0;
	virtual void SetCapsuleHeightMul( float flCapsuleHeightMul ) = 0;

	enum PlatformEnum_t
	{
		PLATFORM_PC,
		PLATFORM_XENON,
		PLATFORM_PLAYSTATION3
	};
	virtual void SetTargetPlatform( PlatformEnum_t nPlatform ) = 0;
	virtual void* SerializeShape ( CPhysics2Shape *pShape, DataLinker::IStream *pStream ) = 0;

	// if params are NULL, no mesh simplification is to take place
	// the params are copied into internal storage, so there's no need to keep them around
	virtual IPhysics2CookedPolytope* CookSimplifiedPolytope( IPhysics2CookedPolytope *pPolytopeIn, mesh_simplifyparams_t& pParams ) = 0;

	virtual IPhysics2CookedPolysoup* CookSimplifiedPolysoup( IPhysics2CookedPolysoup *pPolysoupIn, mesh_simplifyparams_t& pParams ) = 0;

	virtual IPhysics2CookedMeshBase* CookProxy( CPhysics2Shape *pShape, const matrix3x4_t &xform ) = 0;

	virtual uint CookSplitMesh( IPhysics2CookedMeshBase *pMesh, IPhysics2CookedMeshBase **ppLeafs, uint nMaxLeafCount ) = 0;

	virtual void SetSurfacePropsFromPlanes( IPhysics2CookedMeshBase *pMesh, const Vector4DAligned*pPlanes, int planeCount, const int *pSurfaceProps ) = 0;

	virtual void SetOption( int nOption, int nValue, void *pParameters = NULL ) = 0;

	virtual float GetSkinWidth() = 0;
	virtual void PushSkinWidth() = 0;
	virtual void PushSkinWidth( float flSkinWidth ) = 0;
	virtual float PopSkinWidth() = 0;

	virtual IPhysics2CookedMeshBase* CookBbox( CPhysics2Shape **ppShapes, uint numShapes, const matrix3x4_t& xform, uint nFlags = 0 ) = 0;
	virtual IPhysics2CookedMeshBase* CookBbox( IPhysics2CookedMeshBase **ppMeshes, uint numShapes, const matrix3x4_t& xform, uint nFlags = 0 ) = 0;
	virtual IPhysics2CookedCompound* CookCompound( IPhysics2CookedMeshBase **ppMeshes, uint numShapes, uint nFlags = 0 ) = 0;
	virtual bool ComputeAirDragBase( const CPhysics2Shape *const *const ppShapes, uint nShapeCount, float epsilon, Physics2AirDrag_t *pOut ) = 0;
};



//
//  all Unserialize () functions retain pointers to the original buffer, which must exist until final release of the object created
//  all new objects are created with refCount == 1; you must release them when you are done with them. When you add them to the worlds, they add their refCounts.
// Release() has a flag that allows you to Assert if it does NOT actually free the object
//
abstract_class IPhysics2ResourceManager // Data? Manager?
{
public:
	virtual CPhysics2Polytope *UnserializePolytope( const void *pBuffer/*, unsigned nSize*/ ) = 0;

	// pBuffer may be NULL
	virtual CPhysics2Inertia *UnserializeInertia( const void *pBuffer ) = 0;
	// pInertia may be NULL
	virtual void Release( CPhysics2Inertia *pInertia, unsigned flag = 0 ) = 0;

	virtual CPhysics2Polysoup *UnserializePolysoup( const void* pBuffer ) = 0;
	virtual CPhysics2Mopp *UnserializeMopp( const void* pBuffer ) = 0;
	virtual CPhysics2Shape *UnserializeShape( uint nType, const void *pBuffer ) = 0;

	virtual CPhysics2Sphere *CreateSphereShape( float radius ) = 0;
	virtual CPhysics2Capsule *CreateCapsuleShape( float radius, float height ) = 0;
	virtual CPhysics2Box *CreateBoxShape( const Vector& halfSize ) = 0;

	virtual void Release( CPhysics2Shape* pShape, unsigned flag = 0 ) = 0;

	virtual IPhysics2Level* UnserializeLevel( const struct dphyslevelV0_t *pRoot ) = 0;
	virtual void Release( IPhysics2Level* ) = 0;


	virtual CPhysics2Shape *GetStockShape( uint nShape ) = 0; // there's no need to release the stock shapes

	virtual void ByteswapShape( uint nType, void *pBuffer, class CByteswap &byteswap ) = 0;
	virtual void ByteswapInertia( void *pBuffer, class CByteswap &byteswap ) = 0;
	virtual CPhysics2Capsule *UnserializeCapsule( const void *pBuffer ) = 0;

	virtual int GetShapeScalingSupport( uint nType, void *pBuffer )	= 0;
	virtual int GetShapeScalingSupport( CPhysics2Shape *pShape )	= 0;

	// Old interface: creates a list of verts from a collision mesh; verts define a set of triangles
	virtual int	CreateDebugMesh( CPhysics2Shape *pCollisionModel, Vector **ppOutVerts ) = 0;
	// destroy the list of verts created by CreateDebugMesh
	virtual void DestroyDebugMesh( int nVertCount, Vector *pOutVerts ) = 0;

	virtual void ValidateShape( CPhysics2Shape *pShape ) = 0;

	virtual void SetContext(const char *pContext ) = 0;
	virtual const char* GetContext( ) = 0;

	virtual int GetSizeOfRuntime( CPhysics2Shape *pShape ) = 0;

	virtual void GetBbox( CPhysics2Shape *pShape, Physics2::Bbox_t * pBbox )  = 0;

	virtual CPhysics2Box *CreateBboxShape( Physics2::Bbox_t * pBbox ) = 0;

	virtual void BindSurfaceProp( CPhysics2Shape *pShape, const char *pSurfaceProp ) = 0;
	virtual void BindSurfaceProp( CPhysics2Shape *pShape, int nSurfaceProp ) = 0;
	virtual void BindSurfaceProp( CPhysics2Shape *pShape, const int *pSurfacePropMap ) = 0;

	virtual float GetCombinedMass( CPhysics2Inertia **ppInertias, uint nShapeCount ) = 0;

	virtual void CollideGetAABB( Vector *pMins, Vector *pMaxs, const Physics2VCollide_t *pCollision, const Vector &collideOrigin, const QAngle &collideAngles ) = 0;
	virtual void CollideGetAABB( Vector *pMins, Vector *pMaxs, const CPhysics2Shape *const *const ppShapes, uint nShapeCount, const Vector &collideOrigin, const QAngle &collideAngles ) = 0;
	
	virtual float ComputeVolume( CPhysics2Shape *pShape ) = 0; // return 0 if it's triangle mesh
	virtual CPhysics2Shape *UnserializeShape2( const void *pBuffer ) = 0;
	
	virtual void ComputeAirDragBase( const CPhysics2Shape *const *const ppShapes, uint nShapeCount, const Vector& areaFractions, const Vector& vecInertiaTensor, float flOverrideMass, Physics2AirDrag_t *pOut ) = 0;
};

abstract_class IPhysics2ActorEnumerator
{
public:
	// return true to continue enumeration , false to abort
	virtual bool EnumActor( IPhysics2Actor *pActor ) = 0;
};



abstract_class IPhysics2OneSecondSimulateListener
{
public:
	virtual void Physics2AfterOneSecondSimulate() = 0;
};


abstract_class IPhysics2Callback
{
public:
	enum ExecTypeEnum_t { EXEC_DEFERRED, EXEC_IMMEDIATE };
	virtual void Execute( ExecTypeEnum_t nType ) = 0;
};


// interface to individual worlds, there may be multiple worlds at the same time (e.g. client and server)
abstract_class IPhysics2World
{
public:
	// pInertia may be NULL - especially when flags make the actor static
	virtual IPhysics2Actor* AddActor( const CPhysics2Shape *pShape, const CPhysics2Inertia *pInertia, uint flags = 0 ) = 0;
	virtual IPhysics2Actor* AddActor( const CPhysics2Shape *pShape, const CPhysics2Inertia *pInertia, uint flags, int materialIndex, const Vector& position, const QAngle& angles, struct objectparams_t *pParams ) = 0;
	virtual void Destroy( IPhysics2Actor* ) = 0;
	virtual int NumActors() = 0;
	virtual int GetActiveActors( IPhysics2Actor **ppActors ) = 0;

	virtual void Reset() = 0; // I don't know what this should do yet - look at PhysicsReset() in physics.cpp
	virtual void Simulate ( float flDeltaTime ) = 0;

	///--- Rearrange the following methods

	virtual float GetSimulationTime() const = 0;
	// this is mimicking CPhysicsEnvironment.CreatePolyObject(...) with non-SIMD parameters

	virtual IPhysics2Constraint *CreateRagdollConstraint( IPhysics2Actor *pChild, IPhysics2Actor *pParent, const struct constraint_ragdollparams_t &constraint, uint nFlags = 0 ) = 0;
	virtual void Destroy( IPhysics2Constraint * ) = 0;

	virtual bool Raycast( Physics2Raycast1_t *pRays, uint numRays = 1, uint sizeofRaycast = sizeof( Physics2Raycast1_t ) ) = 0;
	virtual uint GetCreateFlags() = 0;

	virtual const char *GetDeviceName() = 0;

	// computes the inertia from the shapes on the fly (natural for PhysX; would change in Havok or Bullet)
	virtual IPhysics2Actor* AddActor( CPhysics2Shape *const*ppShapes, uint numShapes, uint nFlags = 0 ) = 0;
	virtual IPhysics2Actor* AddActor( CPhysics2Shape *const*ppShapes, uint numShapes, const Vector &vecPosition, const QAngle &angles, uint nFlags = 0 ) = 0;

	virtual class NxScene* GetScene() = 0; // this is to connect external viewer/testbed to vphysics.dll
	virtual bool FileSave( const char *szFileName ) = 0;
	virtual bool FileLoad( const char *szFileName ) = 0;
	virtual bool InstantiateCollection( IPhysics2Collection *pCollection, const matrix3x4_t *xform = NULL ) = 0;
	virtual int StepFetch ( float flDeltaTime, IPhysics2Actor **pActors ) = 0;
	virtual void StepCommit( float flDeltaTime ) = 0;
	virtual IPhysics2Actor* AddActor2( const CPhysics2Shape *pShape, const matrix3x4_t &tm, float flScale, uint nFlags, void *pParams0 = NULL, void * pParams1 = NULL ) = 0;

	virtual uint DisableCollisionPair( IPhysics2Actor *pActor0, IPhysics2Actor *pActor1 ) = 0;
	virtual void Wait() = 0;

	virtual IPhysics2DebugRenderable * CreateDebugRenderable( int nVersion = 0 ) = 0;
	virtual bool GetDebugRenderableData( Physics2DebugRenderableData_t *pData ) = 0;
	virtual void Destroy( IPhysics2DebugRenderable * pRenderable ) = 0;

	virtual int GetSupportLevel( int nFeature = 0 ) = 0; // this is largerly arbitrary number for testing new features.

	virtual void EnumerateElementsAlongRay( const Ray_t &ray, bool bCoarseTest, IPhysics2ActorEnumerator *pCallback ) = 0;
	virtual void TraceRay( const Ray_t &ray, unsigned int fMask, ITraceFilter *pTraceFilter, trace_t *pTrace ) = 0;

	virtual IPhysicsConstraint *CreateHingeConstraint( IPhysics2Actor *pReferenceObject, IPhysics2Actor *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_hingeparams_t &hinge, uint nFlags = 0 ) = 0;
	virtual void EnableContact( IPhysics2Actor *pActor0, IPhysics2Actor *pActor1, bool bEnable ) = 0;

	virtual IPhysics2Actor* AddActor3( CPhysics2Shape *const*ppShapes, const CPhysics2Inertia*ppInertias, uint numShapes, const Vector &vecPosition, const QAngle &angles, uint nFlags = 0 ) = 0;
	virtual bool HasActor( IPhysics2Actor * pActor ) = 0;
	virtual IPhysics2Actor* AddActor4( CPhysics2Shape *const*ppShapes, float flCombinedMass, uint numShapes, const Vector &vecPosition, const QAngle &angles, uint nFlags = 0 ) = 0;
	virtual void Connect( IPhysicsEnvironment *pEnv, IPhysicsObject *pWorldProxy, void *pGameData ) = 0;

	virtual IPhysics2Constraint *CreateFixedConstraint( IPhysics2Actor *pReferenceObject, IPhysics2Actor *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_fixedparams_t &fixed, uint nFlags = 0 ) = 0;
	virtual IPhysics2Constraint *CreateLengthConstraint( IPhysics2Actor *pReferenceObject, IPhysics2Actor *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_lengthparams_t &fixed, uint nFlags = 0 ) = 0;

	virtual void DumpState( const CCommand & args ) = 0;

	virtual void RegisterSimulateListener( IPhysics2OneSecondSimulateListener *pListener ) = 0;
	virtual void UnregisterSimulateListener( IPhysics2OneSecondSimulateListener *pListener ) = 0;
	
	virtual IPhysics2Actor* AddActor5( const CPhysCollide*pCollide, const Vector &vecPosition, const QAngle &angles, uint nFlags = 0, objectparams_t *pParams = NULL ) = 0;
	virtual IPhysics2Actor* AddActor5( const Physics2VCollide_t *pCollide2, const Vector &vecPosition, const QAngle &angles, uint nFlags = 0, objectparams_t *pParams = NULL ) = 0;
	virtual CPhysCollide* BboxToCollide( const Vector &minsIn, const Vector &maxsIn ) = 0;
	
	virtual float GetSimulationTime() = 0;
	virtual float GetSimulationTimestep() = 0;
	virtual float GetNextFrameTime() = 0;
	virtual void ResetSimulationClock() = 0;
	
	virtual bool TrySynchronize() = 0;
	virtual bool IsSynchronized() = 0; // if this returns false, many calls will generate a spike
 	virtual void AddSyncCallback( IPhysics2Callback *pCallback ) = 0; // 
 	virtual void RemoveSyncCallback( IPhysics2Callback *pCallback ) = 0; 
};



extern IPhysics2 *g_pPhysics2; // this is extern from tier1
extern IPhysics2ResourceManager *g_pPhysics2ResourceManager;



class CPhysics2AutoDebugContext
{
public:
	CPhysics2AutoDebugContext( const char *pFile, int nLine )
	{
		if ( g_pPhysics2 )
		{
			g_pPhysics2->PushDebugContext( pFile, nLine );
		}
	}
	~CPhysics2AutoDebugContext()
	{
		if ( g_pPhysics2 )
		{
			g_pPhysics2->PopDebugContext();
		}

	}
};


class CPhysics2AutoResourceManagerContext
{
public:
	const char *m_pPrevContext;
public:
	CPhysics2AutoResourceManagerContext( const char *pContext )
	{
		if( g_pPhysics2ResourceManager )
		{
			m_pPrevContext = g_pPhysics2ResourceManager->GetContext();
			g_pPhysics2ResourceManager->SetContext( pContext );
		}
	}
	~CPhysics2AutoResourceManagerContext()
	{
		if( g_pPhysics2ResourceManager )
		{
			g_pPhysics2ResourceManager->SetContext( m_pPrevContext );
		}
	}
};

#define PHYSICS2_RESOURCE_MANAGER_CONTEXT(STRING) CPhysics2AutoResourceManagerContext autoResMgrContext##__LINE__(STRING)





/*
inline void IPhysics2CookedMeshBase::Validate()
{
	g_pPhysics2ResourceManager->ValidateShape( this->GetShape() );
}
*/


#define VPHYSICS2_DISABLER_INTERFACE_VERSION	"Physics2 Disabler Interface v1"

// the mere act of requesting this interface will disable all subsequent creation of IPhysics2 interfaces
// use this to disable loading PhysX (e.g. in Maya when used with BlastCode which uses its own incompatible version of PhysX)
abstract_class IPhysics2Disabler:
public IAppSystem
{
public:
	virtual void Enable( bool bEnable ) = 0; // call Enable(true) to enable IPhysics2
	virtual IPhysics2 * GetCreatedPhysics2() = 0; // if IPhysics2 interface WAS EVER created in this instance, this will return it;
};

class CPhysics2AutoSkinWidth
{
private:
	IPhysics2Cook *m_pCook;
public:
	CPhysics2AutoSkinWidth( float flSkinWidth )
	{
		m_pCook = g_pPhysics2->GetCook();
		m_pCook->PushSkinWidth( flSkinWidth );
	}
	~CPhysics2AutoSkinWidth()
	{
		m_pCook->PopSkinWidth();
	}
};

#endif
