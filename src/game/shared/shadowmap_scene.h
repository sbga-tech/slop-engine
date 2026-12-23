//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Shared (client + server) metadata and projection math for runtime
//          shadow maps: guard-expanded projections, cube faces, cascade splits
//          and conservative light influence volumes. Pure functions over the
//          validated 'rshd' records and the original worldlights; no renderer
//          or entity dependencies, so the server can build the same caster
//          transmission volumes the client uses for caster queries.
//
//          Conventions (plan step 6): light travel is light -> receiver; sun
//          receiverToLight = -travel. worldToShadow = P_render * V, row-major,
//          HLSL mul(matrix, float4(world,1)). D3D depth [0,1], uv = (0.5*x/w+0.5,
//          0.5-0.5*y/w). Matrices already contain the guard expansion.
//
//=============================================================================//
#ifndef SHADOWMAP_SCENE_H
#define SHADOWMAP_SCENE_H
#ifdef _WIN32
#pragma once
#endif

#include "mathlib/vector.h"
#include "mathlib/vmatrix.h"
#include "mathlib/vplane.h"
#include "bspfile.h"
#include "shadowmap_bsp.h"
#include "shaderapi/ishaderapidx12lighting.h"
#include "tier1/interface.h"

// Listen server only. Build the new caster volumes before committing the renderer's lighting.
namespace hlight { struct ManifestViewV7; }
#define SHADOWMAP_TRANSMIT_RELOAD_VERSION "ShadowMapTransmitReload001"
abstract_class IShadowMapTransmitReload : public IBaseInterface
{
public:
	virtual bool Stage( const hlight::ManifestViewV7 &manifest ) = 0;
	virtual void Finish( bool commit ) = 0;
};

//-----------------------------------------------------------------------------
// Guard policy: fit the nominal receiver coverage into the useful square U = S - 36 and render the full S.
//-----------------------------------------------------------------------------
inline float ShadowMapScene_GuardScale( int S, int U )				{ return (float)S / (float)U; }
inline float ShadowMapScene_RenderedTanHalfFov( float nominalTanHalfFov, int S, int U )	{ return nominalTanHalfFov * ShadowMapScene_GuardScale( S, U ); }
inline float ShadowMapScene_RenderedOrthoHalfExtent( float nominalHalfExtent, int S, int U )	{ return nominalHalfExtent * ShadowMapScene_GuardScale( S, U ); }

// Wide spots (stopdot2 <= cos 89deg) and points use six faces; narrow spots one expanded perspective.
inline bool ShadowMapScene_IsWideSpot( float stopdot2 )				{ return stopdot2 <= 0.017452406f; }
inline float ShadowMapScene_NarrowSpotTanHalfFov( float stopdot2 )	{ float c = clamp( stopdot2, 0.017452406f, 1.0f ); return sqrtf( MAX( 0.0f, 1.0f - c * c ) ) / c; } // tan(acos(stopdot2))

// Cube faces: +X,-X,+Y,-Y,+Z,-Z with up vectors +Z,+Z,+Z,+Z,-Y,+Y, nominal 90deg FOV.
// Shadow cameras use the client's r_shadowmap_local_near; influence volumes keep DX12_SHADOW_CUBE_NEAR.
void ShadowMapScene_CubeFaceBasis( int face, Vector &forward, Vector &up, Vector &right );
// Major-axis face selection (ties X, then Y, then Z) of a light-relative direction.
int ShadowMapScene_SelectCubeFace( const Vector &lightToPoint );

// World->view (right-handed, looking down +forward, D3D clip conventions) and projections. All projections are
// normal (non-reversed) depth in [0,1].
void ShadowMapScene_BuildViewMatrix( const Vector &origin, const Vector &forward, const Vector &up, VMatrix &worldToView );
void ShadowMapScene_BuildPerspective( float tanHalfFov, float zNear, float zFar, VMatrix &proj );
void ShadowMapScene_BuildOrtho( float halfWidth, float halfHeight, float zNear, float zFar, VMatrix &proj );

// Orthographic sun chart over [lo, hi] along travel, centered on center in the light-space plane and guard-expanded from
// halfExtent. depth receives the chart's near, far, world units per texel and 0. Returns the chart camera's origin.
Vector ShadowMapScene_SunChart( float lo, float hi, const Vector &center, float halfExtent, const Vector &travel,
	const Vector &basisX, const Vector &basisY, int S, int U, VMatrix &worldToView, VMatrix &proj, VMatrix &worldToClip, float depth[4] );

// Stable light-space basis for a sun travel direction (basisX/basisY orthonormal, independent of the camera).
void ShadowMapScene_SunBasis( const Vector &travel, Vector &basisX, Vector &basisY );

//-----------------------------------------------------------------------------
// Conservative influence volumes for illumination lists and client/server caster queries, independent of
// the client's shadow-camera near setting. The near stays DX12_SHADOW_CUBE_NEAR (.1), including spots.
// A local volume covers the guard-expanded frusta (one narrow spot or six cube faces), bounded by far.
// `far` for an unbounded light encloses the world bounds from the light (never an invented illumination
// radius). planeCount is 0 for a cube (AABB only: the six faces cover all directions).
//-----------------------------------------------------------------------------
struct ShadowMapInfluenceVolume_t
{
	Vector	mins, maxs;
	VPlane	planes[6];
	int		planeCount;
	float	zNear, zFar;
	bool	cube;				// six faces
	float	tanRenderedHalfFov;	// per face (cube) or the narrow spot's expanded tan
};

// The 2019 dworldlight_t carries shadow_cast_offset ahead of the fields the 88-byte disk record stores.
inline dworldlight_t ShadowMapToWorldLight( const ShadowMapWorldLight_t &disk )
{
	dworldlight_t light;
	light.origin = disk.origin; light.intensity = disk.intensity; light.normal = disk.normal;
	light.shadow_cast_offset = vec3_origin;
	light.cluster = disk.cluster; light.type = disk.type; light.style = disk.style;
	light.stopdot = disk.stopdot; light.stopdot2 = disk.stopdot2; light.exponent = disk.exponent; light.radius = disk.radius;
	light.constant_attn = disk.constant_attn; light.linear_attn = disk.linear_attn; light.quadratic_attn = disk.quadratic_attn;
	light.flags = disk.flags; light.texinfo = disk.texinfo; light.owner = disk.owner;
	return light;
}

float ShadowMapScene_LocalFar( const dworldlight_t &light, const Vector &worldMins, const Vector &worldMaxs );
// Engine ComputeLightRadius (gl_drawlights.cpp). radius >= 1 is kept. radius < 1 is solved from
// attenuation so intensity*falloff equals 0.03 (0.015 in HDR) in VRAD units. Disk intensity is already
// /255, so the cutoff on the shader's radiance is that value over 255, under 1/255 of output.
float ShadowMapScene_EffectiveRadius( const dworldlight_t &light, bool hdr );
void ShadowMapScene_LocalInfluence( const dworldlight_t &light, const Vector &worldMins, const Vector &worldMaxs, ShadowMapInfluenceVolume_t &out );
// Map-wide selected-sun domain: the whole world AABB (every public entity inside it is sun-eligible).
void ShadowMapScene_SunDomain( const Vector &worldMins, const Vector &worldMaxs, ShadowMapInfluenceVolume_t &out );
bool ShadowMapScene_VolumeIntersectsBox( const ShadowMapInfluenceVolume_t &volume, const Vector &mins, const Vector &maxs );

// Per-face view/projection for a cube light or the single narrow-spot face. `faceIndex` 0..5 (cube) or 0.
// zNear/zFar are shadow-camera coverage, not the shared influence near or an illumination cutoff.
void ShadowMapScene_LocalFaceMatrices( const dworldlight_t &light, int faceIndex, float zNear, float zFar, int S, int U,
	VMatrix &worldToView, VMatrix &proj, VMatrix &worldToClip, float &tanRenderedHalfFov );

// Light record conversion (shared so client packets and server volumes agree on units): `record.light` supplies
// every photometric/cone/attenuation field (radiance = intensity, already /255 linear), `lightIndex` is the
// record's index in the mode's rshd list (= lightId), startFade/endFade/capDist are 0 (dworldlight_t carries
// none; attenuation uses radius + coefficients), shadow radii come from the record. Type mapped to
// DX12_SHADOW_LIGHT_*; false for unsupported types (surface/quake/skyambient are never selected).
bool ShadowMapScene_SelectedLightFromWorldLight( const ShadowMapLightDiskV7 &record, uint32 lightIndex, DX12LightingSelectedLight &out );

#endif // SHADOWMAP_SCENE_H
