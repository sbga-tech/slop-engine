// Light entities as the DX12 renderer consumes them: the photometry of VRAD's light keys and the conversion to runtime
// lights. Shared by the in-game light editor and Hammer's lighting preview, so both show one light the same way.
#ifndef MAP_LIGHT_H
#define MAP_LIGHT_H
#ifdef _WIN32
#pragma once
#endif

#include "bspfile.h"
#include "mathlib/vector.h"
#include "shaderapi/ishaderapidx12lighting.h"
#include "tier1/strtools.h"

class KeyValues;

// Authored map lights in Hammer units, with camera-space angles for interactive aiming.
struct EditorLight_t
{
	int id;				// BSP ordinal including worldspawn, followed by editor-created lights.
	int hammerId;
	bool enabled;
	char classname[32];
	Vector origin;
	QAngle angles;
	Vector color;		// sRGB 0..255
	float brightness;	// Effective HDR brightness after _lightscaleHDR.
	float radius;		// Zero uses the map falloff.
	float innerCone, outerCone;
	int volumetric, shadow;	// -1 keeps the map property; 0 off, 1 on.
	char cookie[MAX_PATH];

	bool IsBeam() const;
	bool IsSpot() const { return !V_stricmp( classname, "light_spot" ); }
	bool IsDirectional() const
	{
		return !V_stricmp( classname, "light_environment" ) || !V_stricmp( classname, "light_directional" );
	}
};

// A runtime light of the DX12 forward renderer.
struct DeferredLight_t
{
	Vector origin;
	QAngle angles;
	Vector color;		// linear 0..1
	float intensity;	// radiance = color * intensity
	float radius;
	float innerCone;	// degrees, half-angle (spot)
	float outerCone;	// degrees, half-angle (spot)
	bool spot;
	bool shadow;
	bool volumetric;
	char cookie[MAX_PATH];	// Projected instead of also emitting an untextured spot.
	bool directional;
	bool omit, primarySun;
	float runtimeRadius;
	Vector attenuation;		// Constant, linear and quadratic.
	float exponent;
	float startFade, endFade, capDist;
	int id;				// unique per map, assigned by the manager
};

namespace MapLight
{
struct Source
{
	EditorLight_t original;
	Vector attenuation;
	float scale, exponent, startFade, endFade, capDist;
	bool volumetric, shadow, added;
};

// An enabled light with no properties read yet.
void Init( Source &src, int id, const char *classname );
// The origin, angles, color and cone keys that are present; others keep their values.
void ReadProperties( KeyValues *keys, EditorLight_t &light );
// Every key of a light entity. target is the origin of the entity it aims at, or NULL.
void ReadEntity( KeyValues *keys, const Vector *target, Source &src );
// The complete runtime light. src supplies what the editable light leaves to the map.
void ToRuntime( const EditorLight_t &light, const Source &src, DeferredLight_t &dst );
// The renderer's records of a local (not directional) runtime light.
void WriteRecords( const DeferredLight_t &src, dworldlight_t &world, DX12LightingSelectedLight &selected );
} // namespace MapLight

#endif // MAP_LIGHT_H
