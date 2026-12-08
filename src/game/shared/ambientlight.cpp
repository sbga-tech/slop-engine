// AmbientLight.cpp
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef CLIENT_DLL
#include "debugoverlay_shared.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


ConVar ZombieAddedLightMin( "z_added_light_min", "0.025", FCVAR_REPLICATED );
ConVar ZombieAddedLightMax( "z_added_light_max", "0.25", FCVAR_REPLICATED );
#ifdef CLIENT_DLL
ConVar ZombieAddedLightDebug( "z_added_light_debug", "0", FCVAR_CHEAT );
ConVar ZombieAddedLightScale( "z_added_light_scale", "0.2", FCVAR_NONE, "Scales added light after min/max clamping", true, 0.0f, true, 1.0f );
#endif


//--------------------------------------------------------------------------------------------------------
bool GetTerrainAmbientLightAtPoint( const Vector &pos, Vector *color, CBaseAnimating *entity )
{
	Vector light;
#ifdef CLIENT_DLL
	light = engine->GetLightForPoint( pos, true );
	int debugLine = 0;
	if ( entity )
		debugLine = entity->entindex();
#else
	if ( !engine->GetLightForPointListenServerOnly( pos, true, &light ) )
	{
		return false;
	}
#endif

	const float brightnessMultiplier = 3.0f;	// scale to reduce added ambient
	float actualBrightness = MAX( light.x, light.y );
	actualBrightness = MAX( light.z, actualBrightness );
	actualBrightness = MIN( 1, actualBrightness * brightnessMultiplier );

	Vector diffuse;
	Vector base;

	// Try and look at the ground texture's brightness and nudge the player's brightness in that direction
	Vector start = pos;
	Vector end = pos + Vector( 0, 0, -150 );
#ifdef CLIENT_DLL
	engine->TraceLineMaterialAndLighting( start, end, diffuse, base );
#else
	if ( !engine->TraceLightingListenServerOnly( start, end, &diffuse, &base ) )
		return false;
#endif
	const float tolerance = 0.000001f;
	if ( diffuse.IsZero( tolerance ) )
	{
		for ( int x=-1; x<=1; ++x )
		{
			for ( int y=-1; y<=1; ++y )
			{
				if ( x == 0 && y == 0 )
					continue;

				const float dist = 16.0f;
				Vector newStart( start.x + x*dist, start.y + y*dist, start.z );
				Vector newEnd( end.x + x*dist, end.y + y*dist, end.z );
#ifdef CLIENT_DLL
				engine->TraceLineMaterialAndLighting( newStart, newEnd, diffuse, base );
#else
				if ( !engine->TraceLightingListenServerOnly( newStart, newEnd, &diffuse, &base ) )
					continue;
#endif
				if ( !diffuse.IsZero( tolerance ) )
					break;
			}
		}

	}

	float baseBrightness = base.Length();
	baseBrightness = MAX( baseBrightness, 0.25f );	// standing on a black texture should still pick up some of the light falling on it.
	baseBrightness = MIN( baseBrightness, 0.75f );	// standing on a black texture should still pick up some of the light falling on it.
	color->Init( diffuse.x * baseBrightness, diffuse.y * baseBrightness, diffuse.z * baseBrightness );
	(*color) *= 15.0f;	// Multiplier to bring it up to visibility

	color->x = clamp( color->x, ZombieAddedLightMin.GetFloat(), ZombieAddedLightMax.GetFloat() );
	color->y = clamp( color->y, ZombieAddedLightMin.GetFloat(), ZombieAddedLightMax.GetFloat() );
	color->z = clamp( color->z, ZombieAddedLightMin.GetFloat(), ZombieAddedLightMax.GetFloat() );

	(*color) *= (1.0f - actualBrightness);

	// Re-clamp after to prevent going under ZombieAddedLightMin
	color->x = clamp( color->x, ZombieAddedLightMin.GetFloat(), ZombieAddedLightMax.GetFloat() );
	color->y = clamp( color->y, ZombieAddedLightMin.GetFloat(), ZombieAddedLightMax.GetFloat() );
	color->z = clamp( color->z, ZombieAddedLightMin.GetFloat(), ZombieAddedLightMax.GetFloat() );

#ifdef CLIENT_DLL
	(*color) *= ZombieAddedLightScale.GetFloat();
#endif

#ifdef CLIENT_DLL
	if ( ZombieAddedLightDebug.GetBool() )
	{
		engine->Con_NPrintf( debugLine++, "%f: %f %f %f", actualBrightness, color->x, color->y, color->z );
	}
#endif

	return true;
}


//--------------------------------------------------------------------------------------------------------
