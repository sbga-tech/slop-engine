// Types and struct translation shared by the vphysics shim. The 2019 interface headers are the
// outside shape; `stock/` holds the SDK 2013 headers the loaded binary was built against, and
// every struct that differs between the two is converted here, once.

#ifndef VPHYSICS_SHIM_COMMON_H
#define VPHYSICS_SHIM_COMMON_H
#ifdef _WIN32
#pragma once
#endif

#include "tier0/platform.h"
#include "tier0/dbg.h"
#include "tier1/interface.h"
#include "tier1/strtools.h"
#include "tier1/utlvector.h"

// 2019 shape, outward to the engine and the game
#include "mathlib/vmatrix.h"
#include "cmodel.h"
#include "gametrace.h"

#include "vphysics_interface.h"
#include "vcollide_parse.h"
#include "vphysics/constraints.h"
#include "vphysics/vehicles.h"
#include "vphysics/player_controller.h"
#include "vphysics/friction.h"
#include "vphysics/collision_set.h"
#include "vphysics/object_hash.h"
#include "vphysics/performance.h"
#include "vphysics/stats.h"
#include "vphysics/virtualmesh.h"

// SDK 2013 shape, inward to the stock binary
#include "stock/stock_trace.h"
#include "stock/vcollide_parse.h"
#include "stock/vphysics/constraints.h"
#include "stock/vphysics/vehicles.h"
#include "stock/vphysics/player_controller.h"
#include "stock/vphysics/friction.h"
#include "stock/vphysics/collision_set.h"
#include "stock/vphysics/object_hash.h"
#include "stock/vphysics/performance.h"
#include "stock/vphysics/stats.h"
#include "stock/vphysics/virtualmesh.h"

#define VPHYSICS_SHIM_STOCK_SUBDIR "\\sdk2013"
#define VPHYSICS_SHIM_STOCK_PHYSICS "sdk2013\\vphysics.dll"
#define VPHYSICS_SHIM_STOCK_TIER0 "sdk2013\\tier0.dll"

namespace vps
{

class CPhysicsShim;
class CPhysicsEnvironmentShim;
class CPhysicsObjectShim;
class CPhysicsCollisionShim;
class CPhysicsSurfacePropsShim;
class CPhysicsConstraintShim;
class CPhysicsConstraintGroupShim;
class CPhysicsSpringShim;
class CPhysicsMotionControllerShim;
class CPhysicsPlayerControllerShim;
class CPhysicsVehicleControllerShim;
class CPhysicsFrictionSnapshotShim;
class CVPhysicsKeyParserShim;

// Layouts that must match byte for byte, because the value is copied across and never touched by
// the other side. A mismatch here means a wrong build, not a runtime condition.
static_assert( sizeof( stock::CGameTrace ) == sizeof( trace_t ), "CGameTrace layouts differ" );
static_assert( offsetof( stock::CGameTrace, m_pEnt ) == offsetof( trace_t, m_pEnt ), "CGameTrace m_pEnt differs" );
static_assert( offsetof( stock::CGameTrace, hitbox ) == offsetof( trace_t, hitbox ), "CGameTrace hitbox differs" );
static_assert( sizeof( stock::Ray_t ) == sizeof( Ray_t ), "Ray_t layouts differ" );
static_assert( sizeof( stock::objectparams_t ) == sizeof( objectparams_t ), "objectparams_t differs" );
static_assert( sizeof( stock::fluidparams_t ) == sizeof( fluidparams_t ), "fluidparams_t differs" );
static_assert( sizeof( stock::springparams_t ) == sizeof( springparams_t ), "springparams_t differs" );
static_assert( sizeof( stock::vcollisionevent_t ) == sizeof( vcollisionevent_t ), "vcollisionevent_t differs" );
static_assert( sizeof( stock::physics_performanceparams_t ) == sizeof( physics_performanceparams_t ),
    "physics_performanceparams_t differs" );
static_assert( sizeof( stock::physics_stats_t ) == sizeof( physics_stats_t ), "physics_stats_t differs" );
static_assert( sizeof( stock::virtualmeshparams_t ) == sizeof( virtualmeshparams_t ), "virtualmeshparams_t differs" );

// The pointer types differ only by namespace: the collide itself is always stock memory.
inline stock::CPhysCollide *ToStock( const CPhysCollide *pCollide )
{
	return reinterpret_cast<stock::CPhysCollide *>( const_cast<CPhysCollide *>( pCollide ) );
}

inline CPhysCollide *FromStock( stock::CPhysCollide *pCollide )
{
	return reinterpret_cast<CPhysCollide *>( pCollide );
}

inline const CPhysCollide *FromStock( const stock::CPhysCollide *pCollide )
{
	return reinterpret_cast<const CPhysCollide *>( pCollide );
}

inline stock::CPhysConvex *ToStock( CPhysConvex *pConvex )
{
	return reinterpret_cast<stock::CPhysConvex *>( pConvex );
}

inline CPhysConvex *FromStock( stock::CPhysConvex *pConvex )
{
	return reinterpret_cast<CPhysConvex *>( pConvex );
}

inline void RayToStock( const Ray_t &ray, stock::Ray_t &stockRay )
{
	stockRay.m_Start = ray.m_Start;
	stockRay.m_Delta = ray.m_Delta;
	stockRay.m_StartOffset = ray.m_StartOffset;
	stockRay.m_Extents = ray.m_Extents;
	stockRay.m_IsRay = ray.m_IsRay;
	stockRay.m_IsSwept = ray.m_IsSwept;
}

// CGameTrace and the 2019 trace_t share every member; the 2019 worldSurfaceIndex sits in the
// padding the stock layout has before m_pEnt.
inline void TraceToStock( const trace_t &trace, stock::CGameTrace &stockTrace )
{
	memcpy( &stockTrace, &trace, sizeof( stockTrace ) );
}

inline void TraceFromStock( const stock::CGameTrace &stockTrace, trace_t &trace )
{
	memcpy( &trace, &stockTrace, sizeof( trace ) );
	trace.worldSurfaceIndex = 0;
}

inline void VCollideToStock( const vcollide_t &collide, stock::vcollide_t &stockCollide )
{
	stockCollide.solidCount = collide.solidCount;
	stockCollide.isPacked = collide.isPacked;
	stockCollide.descSize = collide.descSize;
	stockCollide.solids = reinterpret_cast<stock::CPhysCollide **>( collide.solids );
	stockCollide.pKeyValues = collide.pKeyValues;
}

inline void VCollideFromStock( const stock::vcollide_t &stockCollide, vcollide_t &collide )
{
	collide.solidCount = stockCollide.solidCount;
	collide.isPacked = stockCollide.isPacked;
	collide.descSize = stockCollide.descSize;
	collide.solids = reinterpret_cast<CPhysCollide **>( stockCollide.solids );
	collide.pKeyValues = stockCollide.pKeyValues;
}

inline void ObjectParamsToStock( const objectparams_t &params, stock::objectparams_t &stockParams )
{
	stockParams.massCenterOverride = params.massCenterOverride;
	stockParams.mass = params.mass;
	stockParams.inertia = params.inertia;
	stockParams.damping = params.damping;
	stockParams.rotdamping = params.rotdamping;
	stockParams.rotInertiaLimit = params.rotInertiaLimit;
	stockParams.pName = params.pName;
	stockParams.pGameData = params.pGameData;
	stockParams.volume = params.volume;
	stockParams.dragCoefficient = params.dragCoefficient;
	stockParams.enableCollisions = params.enableCollisions;
}

inline void ObjectParamsFromStock( const stock::objectparams_t &stockParams, objectparams_t &params )
{
	params.massCenterOverride = stockParams.massCenterOverride;
	params.mass = stockParams.mass;
	params.inertia = stockParams.inertia;
	params.damping = stockParams.damping;
	params.rotdamping = stockParams.rotdamping;
	params.rotInertiaLimit = stockParams.rotInertiaLimit;
	params.pName = stockParams.pName;
	params.pGameData = stockParams.pGameData;
	params.volume = stockParams.volume;
	params.dragCoefficient = stockParams.dragCoefficient;
	params.enableCollisions = stockParams.enableCollisions;
}

inline void FluidParamsToStock( const fluidparams_t &params, stock::fluidparams_t &stockParams )
{
	Vector4DCopy( params.surfacePlane, stockParams.surfacePlane );
	VectorCopy( params.currentVelocity, stockParams.currentVelocity );
	stockParams.damping = params.damping;
	stockParams.torqueFactor = params.torqueFactor;
	stockParams.viscosityFactor = params.viscosityFactor;
	stockParams.pGameData = params.pGameData;
	stockParams.useAerodynamics = params.useAerodynamics;
	stockParams.contents = params.contents;
}

inline void SpringParamsToStock( const springparams_t &params, stock::springparams_t &stockParams )
{
	stockParams.constant = params.constant;
	stockParams.naturalLength = params.naturalLength;
	stockParams.damping = params.damping;
	stockParams.relativeDamping = params.relativeDamping;
	VectorCopy( params.startPosition, stockParams.startPosition );
	VectorCopy( params.endPosition, stockParams.endPosition );
	stockParams.useLocalPositions = params.useLocalPositions;
	stockParams.onlyStretch = params.onlyStretch;
}

inline void ConvexParamsToStock( const convertconvexparams_t &params, stock::convertconvexparams_t &stockParams )
{
	stockParams.buildOuterConvexHull = params.buildOuterConvexHull;
	stockParams.buildDragAxisAreas = params.buildDragAxisAreas;
	stockParams.buildOptimizedTraceTables = params.buildOptimizedTraceTables;
	stockParams.dragAreaEpsilon = params.dragAreaEpsilon;
	stockParams.pForcedOuterHull = ToStock( params.pForcedOuterHull );
}

inline void VirtualMeshParamsToStock( const virtualmeshparams_t &params, stock::virtualmeshparams_t &stockParams )
{
	// IVirtualMeshEvent is game-owned and passed through: same object, same vtable.
	stockParams.pMeshEventHandler = reinterpret_cast<stock::IVirtualMeshEvent *>( params.pMeshEventHandler );
	stockParams.userData = params.userData;
	stockParams.buildOuterHull = params.buildOuterHull;
}

} // namespace vps

#endif // VPHYSICS_SHIM_COMMON_H
