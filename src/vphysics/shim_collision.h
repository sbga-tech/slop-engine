// 2019 IPhysicsCollision in front of the stock one: the stock slots through a fixed remap, and
// the 2019-only methods built from stock calls. Ray_t and trace_t are copied to and from the
// stock layouts on every trace.

#ifndef VPHYSICS_SHIM_COLLISION_H
#define VPHYSICS_SHIM_COLLISION_H
#ifdef _WIN32
#pragma once
#endif

#include "shim_common.h"
#include "shim_object.h"
#include "shim_wrappers.h"

namespace vps
{

class CPhysicsCollisionShim : public IPhysicsCollision
{
public:
	explicit CPhysicsCollisionShim( stock::IPhysicsCollision *pCollision = NULL ) : m_pStock( pCollision ) {}

	void Attach( stock::IPhysicsCollision *pCollision ) { m_pStock = pCollision; }

	stock::IPhysicsCollision *StockCollision() const { return m_pStock; }

	virtual CPhysConvex *ConvexFromVerts( Vector **pVerts, int vertCount ) override
	{
		return FromStock( m_pStock->ConvexFromVerts( pVerts, vertCount ) );
	}

	virtual CPhysConvex *ConvexFromPlanes( float *pPlanes, int planeCount, float mergeDistance ) override
	{
		return FromStock( m_pStock->ConvexFromPlanes( pPlanes, planeCount, mergeDistance ) );
	}

	virtual float ConvexVolume( CPhysConvex *pConvex ) override
	{
		return m_pStock->ConvexVolume( ToStock( pConvex ) );
	}

	virtual float ConvexSurfaceArea( CPhysConvex *pConvex ) override
	{
		return m_pStock->ConvexSurfaceArea( ToStock( pConvex ) );
	}

	virtual void SetConvexGameData( CPhysConvex *pConvex, unsigned int gameData ) override
	{
		m_pStock->SetConvexGameData( ToStock( pConvex ), gameData );
	}

	virtual void ConvexFree( CPhysConvex *pConvex ) override { m_pStock->ConvexFree( ToStock( pConvex ) ); }

	virtual CPhysConvex *BBoxToConvex( const Vector &mins, const Vector &maxs ) override
	{
		return FromStock( m_pStock->BBoxToConvex( mins, maxs ) );
	}

	virtual CPhysConvex *ConvexFromConvexPolyhedron( const CPolyhedron &convexPolyhedron ) override
	{
		return FromStock( m_pStock->ConvexFromConvexPolyhedron(
		    *reinterpret_cast<const stock::CPolyhedron *>( &convexPolyhedron ) ) );
	}

	virtual void ConvexesFromConvexPolygon( const Vector &vPolyNormal, const Vector *pPoints, int iPointCount,
	    CPhysConvex **pOutput ) override;

	virtual CPhysPolysoup *PolysoupCreate() override
	{
		return reinterpret_cast<CPhysPolysoup *>( m_pStock->PolysoupCreate() );
	}

	virtual void PolysoupDestroy( CPhysPolysoup *pSoup ) override
	{
		m_pStock->PolysoupDestroy( reinterpret_cast<stock::CPhysPolysoup *>( pSoup ) );
	}

	virtual void PolysoupAddTriangle( CPhysPolysoup *pSoup, const Vector &a, const Vector &b, const Vector &c,
	    int materialIndex7bits ) override
	{
		m_pStock->PolysoupAddTriangle( reinterpret_cast<stock::CPhysPolysoup *>( pSoup ), a, b, c,
		    materialIndex7bits );
	}

	virtual CPhysCollide *ConvertPolysoupToCollide( CPhysPolysoup *pSoup, bool useMOPP ) override
	{
		return FromStock( m_pStock->ConvertPolysoupToCollide(
		    reinterpret_cast<stock::CPhysPolysoup *>( pSoup ), useMOPP ) );
	}

	virtual CPhysCollide *ConvertConvexToCollide( CPhysConvex **pConvex, int convexCount ) override;
	virtual CPhysCollide *ConvertConvexToCollideParams( CPhysConvex **pConvex, int convexCount,
	    const convertconvexparams_t &convertParams ) override;

	virtual void DestroyCollide( CPhysCollide *pCollide ) override { m_pStock->DestroyCollide( ToStock( pCollide ) ); }

	virtual int CollideSize( CPhysCollide *pCollide ) override { return m_pStock->CollideSize( ToStock( pCollide ) ); }

	virtual int CollideWrite( char *pDest, CPhysCollide *pCollide, bool bSwap = false ) override
	{
		return m_pStock->CollideWrite( pDest, ToStock( pCollide ), bSwap );
	}

	virtual CPhysCollide *UnserializeCollide( char *pBuffer, int size, int index ) override
	{
		return FromStock( m_pStock->UnserializeCollide( pBuffer, size, index ) );
	}

	virtual float CollideVolume( CPhysCollide *pCollide ) override
	{
		return m_pStock->CollideVolume( ToStock( pCollide ) );
	}

	virtual float CollideSurfaceArea( CPhysCollide *pCollide ) override
	{
		return m_pStock->CollideSurfaceArea( ToStock( pCollide ) );
	}

	virtual Vector CollideGetExtent( const CPhysCollide *pCollide, const Vector &collideOrigin,
	    const QAngle &collideAngles, const Vector &direction ) override
	{
		return m_pStock->CollideGetExtent( ToStock( pCollide ), collideOrigin, collideAngles, direction );
	}

	virtual void CollideGetAABB( Vector *pMins, Vector *pMaxs, const CPhysCollide *pCollide,
	    const Vector &collideOrigin, const QAngle &collideAngles ) override
	{
		m_pStock->CollideGetAABB( pMins, pMaxs, ToStock( pCollide ), collideOrigin, collideAngles );
	}

	virtual void CollideGetMassCenter( CPhysCollide *pCollide, Vector *pOutMassCenter ) override
	{
		m_pStock->CollideGetMassCenter( ToStock( pCollide ), pOutMassCenter );
	}

	virtual void CollideSetMassCenter( CPhysCollide *pCollide, const Vector &massCenter ) override
	{
		m_pStock->CollideSetMassCenter( ToStock( pCollide ), massCenter );
	}

	virtual Vector CollideGetOrthographicAreas( const CPhysCollide *pCollide ) override
	{
		return m_pStock->CollideGetOrthographicAreas( ToStock( pCollide ) );
	}

	virtual void CollideSetOrthographicAreas( CPhysCollide *pCollide, const Vector &areas ) override
	{
		m_pStock->CollideSetOrthographicAreas( ToStock( pCollide ), areas );
	}

	virtual int CollideIndex( const CPhysCollide *pCollide ) override
	{
		return m_pStock->CollideIndex( ToStock( pCollide ) );
	}

	virtual CPhysCollide *BBoxToCollide( const Vector &mins, const Vector &maxs ) override
	{
		return FromStock( m_pStock->BBoxToCollide( mins, maxs ) );
	}

	virtual int GetConvexesUsedInCollideable( const CPhysCollide *pCollideable, CPhysConvex **pOutputArray,
	    int iOutputArrayLimit ) override;

	virtual void TraceBox( const Vector &start, const Vector &end, const Vector &mins, const Vector &maxs,
	    const CPhysCollide *pCollide, const Vector &collideOrigin, const QAngle &collideAngles,
	    trace_t *ptr ) override;
	virtual void TraceBox( const Ray_t &ray, const CPhysCollide *pCollide, const Vector &collideOrigin,
	    const QAngle &collideAngles, trace_t *ptr ) override;
	virtual void TraceBox( const Ray_t &ray, unsigned int contentsMask, IConvexInfo *pConvexInfo,
	    const CPhysCollide *pCollide, const Vector &collideOrigin, const QAngle &collideAngles,
	    trace_t *ptr ) override;
	virtual void TraceCollide( const Vector &start, const Vector &end, const CPhysCollide *pSweepCollide,
	    const QAngle &sweepAngles, const CPhysCollide *pCollide, const Vector &collideOrigin,
	    const QAngle &collideAngles, trace_t *ptr ) override;

	virtual bool IsBoxIntersectingCone( const Vector &boxAbsMins, const Vector &boxAbsMaxs,
	    const truncatedcone_t &cone ) override
	{
		return m_pStock->IsBoxIntersectingCone( boxAbsMins, boxAbsMaxs,
		    *reinterpret_cast<const stock::truncatedcone_t *>( &cone ) );
	}

	virtual void VCollideLoad( vcollide_t *pOutput, int solidCount, const char *pBuffer, int size,
	    bool swap = false ) override;
	virtual void VCollideUnload( vcollide_t *pVCollide ) override;
	virtual IVPhysicsKeyParser *VPhysicsKeyParserCreate( const char *pKeyData ) override;
	virtual IVPhysicsKeyParser *VPhysicsKeyParserCreate( vcollide_t *pVCollide ) override;
	virtual void VPhysicsKeyParserDestroy( IVPhysicsKeyParser *pParser ) override;

	virtual int CreateDebugMesh( const CPhysCollide *pCollisionModel, Vector **outVerts ) override
	{
		return m_pStock->CreateDebugMesh( ToStock( pCollisionModel ), outVerts );
	}

	virtual void DestroyDebugMesh( int vertCount, Vector *outVerts ) override
	{
		m_pStock->DestroyDebugMesh( vertCount, outVerts );
	}

	virtual ICollisionQuery *CreateQueryModel( CPhysCollide *pCollide ) override
	{
		return reinterpret_cast<ICollisionQuery *>( m_pStock->CreateQueryModel( ToStock( pCollide ) ) );
	}

	virtual void DestroyQueryModel( ICollisionQuery *pQuery ) override
	{
		m_pStock->DestroyQueryModel( reinterpret_cast<stock::ICollisionQuery *>( pQuery ) );
	}

	virtual IPhysicsCollision *ThreadContextCreate() override
	{
		return new CPhysicsCollisionShim( m_pStock->ThreadContextCreate() );
	}

	virtual void ThreadContextDestroy( IPhysicsCollision *pThreadContext ) override
	{
		CPhysicsCollisionShim *pShim = static_cast<CPhysicsCollisionShim *>( pThreadContext );
		m_pStock->ThreadContextDestroy( pShim->StockCollision() );
		delete pShim;
	}

	virtual CPhysCollide *CreateVirtualMesh( const virtualmeshparams_t &params ) override;

	virtual bool SupportsVirtualMesh() override { return m_pStock->SupportsVirtualMesh(); }

	virtual bool GetBBoxCacheSize( int *pCachedSize, int *pCachedCount ) override
	{
		return m_pStock->GetBBoxCacheSize( pCachedSize, pCachedCount );
	}

	virtual CPolyhedron *PolyhedronFromConvex( CPhysConvex *const pConvex, bool bUseTempPolyhedron ) override
	{
		return reinterpret_cast<CPolyhedron *>(
		    m_pStock->PolyhedronFromConvex( ToStock( pConvex ), bUseTempPolyhedron ) );
	}

	virtual void OutputDebugInfo( const CPhysCollide *pCollide ) override
	{
		m_pStock->OutputDebugInfo( ToStock( pCollide ) );
	}

	virtual unsigned int ReadStat( int statID ) override { return m_pStock->ReadStat( statID ); }

	// 2019-only methods, with the behaviour the plan's table gives.
	virtual float CollideGetRadius( const CPhysCollide *pCollide ) override;
	virtual void *VCollideAllocUserData( vcollide_t *pVCollide, size_t userDataSize ) override;
	virtual void VCollideFreeUserData( vcollide_t *pVCollide ) override;

	virtual void VCollideCheck( vcollide_t *pVCollide, const char *pName ) override {}

	virtual bool TraceBoxAA( const Ray_t &ray, const CPhysCollide *pCollide, trace_t *ptr ) override;
	virtual void DuplicateAndScale( vcollide_t *pOut, const vcollide_t *pIn, float flScale ) override;

private:
	// VCollideUnload must free a DuplicateAndScale result with the shim's allocator: its solids
	// array is shim memory even though each solid belongs to the stock module.
	bool IsScaledCollide( const vcollide_t *pVCollide ) const;
	bool RemoveScaledCollide( vcollide_t *pVCollide );

	stock::IPhysicsCollision *m_pStock;
	CUtlVector<vcollide_t *> m_ScaledCollides;
};

} // namespace vps

#endif // VPHYSICS_SHIM_COLLISION_H
