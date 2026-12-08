// Collision wrapper: slot remap through the stock type, Ray_t/trace_t copies, and the 2019-only
// methods built on stock calls.

#include <stdlib.h>

#include "shim_collision.h"

namespace vps
{

CPhysCollide *CPhysicsCollisionShim::ConvertConvexToCollide( CPhysConvex **pConvex, int convexCount )
{
	return FromStock( m_pStock->ConvertConvexToCollide(
	    reinterpret_cast<stock::CPhysConvex **>( pConvex ), convexCount ) );
}

CPhysCollide *CPhysicsCollisionShim::ConvertConvexToCollideParams( CPhysConvex **pConvex, int convexCount,
    const convertconvexparams_t &convertParams )
{
	stock::convertconvexparams_t stockParams;
	ConvexParamsToStock( convertParams, stockParams );

	return FromStock( m_pStock->ConvertConvexToCollideParams(
	    reinterpret_cast<stock::CPhysConvex **>( pConvex ), convexCount, stockParams ) );
}

void CPhysicsCollisionShim::ConvexesFromConvexPolygon( const Vector &vPolyNormal, const Vector *pPoints,
    int iPointCount, CPhysConvex **pOutput )
{
	m_pStock->ConvexesFromConvexPolygon( vPolyNormal, pPoints, iPointCount,
	    reinterpret_cast<stock::CPhysConvex **>( pOutput ) );
}

int CPhysicsCollisionShim::GetConvexesUsedInCollideable( const CPhysCollide *pCollideable,
    CPhysConvex **pOutputArray, int iOutputArrayLimit )
{
	return m_pStock->GetConvexesUsedInCollideable( ToStock( pCollideable ),
	    reinterpret_cast<stock::CPhysConvex **>( pOutputArray ), iOutputArrayLimit );
}

void CPhysicsCollisionShim::TraceBox( const Vector &start, const Vector &end, const Vector &mins,
    const Vector &maxs, const CPhysCollide *pCollide, const Vector &collideOrigin,
    const QAngle &collideAngles, trace_t *ptr )
{
	stock::CGameTrace stockTrace;
	m_pStock->TraceBox( start, end, mins, maxs, ToStock( pCollide ), collideOrigin, collideAngles, &stockTrace );
	TraceFromStock( stockTrace, *ptr );
}

void CPhysicsCollisionShim::TraceBox( const Ray_t &ray, const CPhysCollide *pCollide,
    const Vector &collideOrigin, const QAngle &collideAngles, trace_t *ptr )
{
	stock::Ray_t stockRay;
	RayToStock( ray, stockRay );

	stock::CGameTrace stockTrace;
	m_pStock->TraceBox( stockRay, ToStock( pCollide ), collideOrigin, collideAngles, &stockTrace );
	TraceFromStock( stockTrace, *ptr );
}

void CPhysicsCollisionShim::TraceBox( const Ray_t &ray, unsigned int contentsMask, IConvexInfo *pConvexInfo,
    const CPhysCollide *pCollide, const Vector &collideOrigin, const QAngle &collideAngles, trace_t *ptr )
{
	stock::Ray_t stockRay;
	RayToStock( ray, stockRay );

	// IConvexInfo is game-owned and passed through: same object, same vtable.
	stock::CGameTrace stockTrace;
	m_pStock->TraceBox( stockRay, contentsMask, reinterpret_cast<stock::IConvexInfo *>( pConvexInfo ),
	    ToStock( pCollide ), collideOrigin, collideAngles, &stockTrace );
	TraceFromStock( stockTrace, *ptr );
}

void CPhysicsCollisionShim::TraceCollide( const Vector &start, const Vector &end,
    const CPhysCollide *pSweepCollide, const QAngle &sweepAngles, const CPhysCollide *pCollide,
    const Vector &collideOrigin, const QAngle &collideAngles, trace_t *ptr )
{
	stock::CGameTrace stockTrace;
	m_pStock->TraceCollide( start, end, ToStock( pSweepCollide ), sweepAngles, ToStock( pCollide ),
	    collideOrigin, collideAngles, &stockTrace );
	TraceFromStock( stockTrace, *ptr );
}

CPhysCollide *CPhysicsCollisionShim::CreateVirtualMesh( const virtualmeshparams_t &params )
{
	stock::virtualmeshparams_t stockParams;
	VirtualMeshParamsToStock( params, stockParams );
	return FromStock( m_pStock->CreateVirtualMesh( stockParams ) );
}

void CPhysicsCollisionShim::VCollideLoad( vcollide_t *pOutput, int solidCount, const char *pBuffer, int size,
    bool swap )
{
	stock::vcollide_t stockCollide;
	m_pStock->VCollideLoad( &stockCollide, solidCount, pBuffer, size, swap );
	VCollideFromStock( stockCollide, *pOutput );
	pOutput->pUserData = NULL;
}

bool CPhysicsCollisionShim::IsScaledCollide( const vcollide_t *pVCollide ) const
{
	return m_ScaledCollides.Find( const_cast<vcollide_t *>( pVCollide ) ) != m_ScaledCollides.InvalidIndex();
}

bool CPhysicsCollisionShim::RemoveScaledCollide( vcollide_t *pVCollide )
{
	int index = m_ScaledCollides.Find( pVCollide );
	if ( index == m_ScaledCollides.InvalidIndex() )
	{
		return false;
	}

	m_ScaledCollides.FastRemove( index );
	return true;
}

void CPhysicsCollisionShim::VCollideUnload( vcollide_t *pVCollide )
{
	if ( RemoveScaledCollide( pVCollide ) )
	{
		// Shipped by DuplicateAndScale: shim array, stock solids.
		for ( int i = 0; i < pVCollide->solidCount; i++ )
		{
			if ( pVCollide->solids[i] )
			{
				m_pStock->DestroyCollide( ToStock( pVCollide->solids[i] ) );
			}
		}
		free( pVCollide->solids );
	}
	else
	{
		stock::vcollide_t stockCollide;
		VCollideToStock( *pVCollide, stockCollide );
		m_pStock->VCollideUnload( &stockCollide );
	}

	free( pVCollide->pUserData );
	pVCollide->pUserData = NULL;
	pVCollide->solids = NULL;
}

IVPhysicsKeyParser *CPhysicsCollisionShim::VPhysicsKeyParserCreate( const char *pKeyData )
{
	stock::IVPhysicsKeyParser *pParser = m_pStock->VPhysicsKeyParserCreate( pKeyData );
	return pParser ? new CVPhysicsKeyParserShim( m_pStock, pParser ) : NULL;
}

IVPhysicsKeyParser *CPhysicsCollisionShim::VPhysicsKeyParserCreate( vcollide_t *pVCollide )
{
	Assert( pVCollide && pVCollide->pKeyValues );
	return VPhysicsKeyParserCreate( pVCollide->pKeyValues );
}

void CPhysicsCollisionShim::VPhysicsKeyParserDestroy( IVPhysicsKeyParser *pParser )
{
	if ( pParser )
	{
		static_cast<CVPhysicsKeyParserShim *>( pParser )->Destroy();
	}
}

float CPhysicsCollisionShim::CollideGetRadius( const CPhysCollide *pCollide )
{
	// Sphere objects can carry no collide at all; there is no radius to take from bounds.
	if ( !pCollide )
	{
		return 0.0f;
	}

	Vector mins, maxs;
	m_pStock->CollideGetAABB( &mins, &maxs, ToStock( pCollide ), vec3_origin, vec3_angle );

	Vector extents = maxs - mins;
	if ( extents.x <= 0.0f )
	{
		return 0.0f;
	}

	if ( fabsf( extents.x - extents.y ) > 0.01f || fabsf( extents.x - extents.z ) > 0.01f )
	{
		return 0.0f;
	}

	// A cube's bounds are not a sphere: the volume tells them apart.
	float radius = extents.x * 0.5f;
	float sphereVolume = 4.0f * 3.14159265f * radius * radius * radius / 3.0f;
	float volume = m_pStock->CollideVolume( ToStock( pCollide ) );
	if ( fabsf( volume - sphereVolume ) > sphereVolume * 0.02f )
	{
		return 0.0f;
	}

	return radius;
}

void *CPhysicsCollisionShim::VCollideAllocUserData( vcollide_t *pVCollide, size_t userDataSize )
{
	Assert( pVCollide );
	Assert( !pVCollide->pUserData );

	pVCollide->pUserData = malloc( userDataSize );
	return pVCollide->pUserData;
}

void CPhysicsCollisionShim::VCollideFreeUserData( vcollide_t *pVCollide )
{
	if ( pVCollide )
	{
		free( pVCollide->pUserData );
		pVCollide->pUserData = NULL;
	}
}

bool CPhysicsCollisionShim::TraceBoxAA( const Ray_t &ray, const CPhysCollide *pCollide, trace_t *ptr )
{
	stock::Ray_t stockRay;
	RayToStock( ray, stockRay );

	stock::CGameTrace stockTrace;
	m_pStock->TraceBox( stockRay, ToStock( pCollide ), vec3_origin, vec3_angle, &stockTrace );
	TraceFromStock( stockTrace, *ptr );
	return ptr->fraction < 1.0f;
}

void CPhysicsCollisionShim::DuplicateAndScale( vcollide_t *pOut, const vcollide_t *pIn, float flScale )
{
	int nSolidCount = pIn->solidCount;

	pOut->solidCount = nSolidCount;
	pOut->isPacked = pIn->isPacked;
	pOut->descSize = pIn->descSize;
	pOut->pKeyValues = pIn->pKeyValues;
	pOut->pUserData = NULL;
	pOut->solids = nSolidCount
		? reinterpret_cast<CPhysCollide **>( malloc( sizeof( CPhysCollide * ) * nSolidCount ) ) : NULL;

	CUtlVector<Vector> verts;
	CUtlVector<Vector *> vertPointers;
	CUtlVector<stock::CPhysConvex *> convexes;

	for ( int i = 0; i < nSolidCount; i++ )
	{
		stock::ICollisionQuery *pQuery = m_pStock->CreateQueryModel( ToStock( pIn->solids[i] ) );
		if ( !pQuery )
		{
			pOut->solids[i] = NULL;
			continue;
		}

		convexes.RemoveAll();
		int nConvexCount = pQuery->ConvexCount();
		for ( int convex = 0; convex < nConvexCount; convex++ )
		{
			verts.RemoveAll();
			vertPointers.RemoveAll();

			int nTriangleCount = pQuery->TriangleCount( convex );
			for ( int triangle = 0; triangle < nTriangleCount; triangle++ )
			{
				Vector triangleVerts[3];
				pQuery->GetTriangleVerts( convex, triangle, triangleVerts );
				for ( int v = 0; v < 3; v++ )
				{
					verts.AddToTail( triangleVerts[v] * flScale );
				}
			}

			if ( verts.Count() < 3 )
			{
				continue;
			}

			vertPointers.EnsureCapacity( verts.Count() );
			for ( int v = 0; v < verts.Count(); v++ )
			{
				vertPointers.AddToTail( &verts[v] );
			}

			stock::CPhysConvex *pConvex = m_pStock->ConvexFromVerts( vertPointers.Base(), vertPointers.Count() );
			if ( pConvex )
			{
				convexes.AddToTail( pConvex );
			}
		}

		m_pStock->DestroyQueryModel( pQuery );

		if ( convexes.Count() )
		{
			stock::CPhysCollide *pCollide = m_pStock->ConvertConvexToCollide( convexes.Base(), convexes.Count() );
			pOut->solids[i] = FromStock( pCollide );
		}
		else
		{
			pOut->solids[i] = NULL;
		}
	}

	m_ScaledCollides.AddToTail( pOut );
}

} // namespace vps
