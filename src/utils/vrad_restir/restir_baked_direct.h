//========= Copyright Valve Corporation, All rights reserved. ============//
// The falloff of a runtime point or spot light as the runtime evaluates it; RuntimeCullRadius solves it for the
// distance where the light falls to the runtime cutoff.
#ifndef RESTIR_BAKED_DIRECT_H
#define RESTIR_BAKED_DIRECT_H
#pragma once

#include "restir_types.h"
#include <math.h>

// ShadowMap_StandardLightRadiance in native_src/shadowmap_lighting.hlsli.
// Manifest worldlight intensity is runtime linear radiance (the scene exporter
// divides VRAD intensity by 255). Returns unstyled VRAD units; neither visibility
// nor a receiver cosine is part of this function.
inline Vector ReSTIR_BakedLocalRadiance( const ShadowMapLightDiskV7 &disk,
	const Vector &position, Vector &L )
{
	const ShadowMapWorldLight_t &light = disk.light;
	const Vector offset = light.origin - position;
	const float distanceSquared = DotProduct( offset, offset );
	L.Init();
	const float distance = sqrtf( MAX( distanceSquared, 0.0f ) );
	const bool hardFade = disk.endFade > disk.startFade;
	if ( !( distanceSquared > 0.0f ) || ( light.radius > 0.0f && distance > light.radius ) ||
		( hardFade && distance > disk.endFade ) )
		return Vector( 0.0f, 0.0f, 0.0f );

	L = offset / distance;
	const float clampedDistance = MAX( distance, 1.0f );
	const float evaluationDistance = disk.capDist > 0.0f ? MIN( clampedDistance, disk.capDist ) : clampedDistance;
	const float denominator = light.constant_attn + evaluationDistance * light.linear_attn +
		evaluationDistance * evaluationDistance * light.quadratic_attn;
	float falloff = denominator > 0.0f ? 1.0f / denominator : 0.0f;
	if ( light.type == emit_spotlight )
	{
		const float coneDot = -DotProduct( L, light.normal );
		float cone = 1.0f;
		if ( coneDot <= light.stopdot )
		{
			cone = clamp( ( coneDot - light.stopdot2 ) / ( light.stopdot - light.stopdot2 ), 0.0f, 1.0f );
			if ( light.exponent != 0.0f && light.exponent != 1.0f )
				cone = powf( cone, light.exponent );
		}
		falloff = coneDot <= light.stopdot2 ? 0.0f : falloff * coneDot * cone;
	}
	if ( hardFade )
	{
		const float t = 1.0f - clamp( ( clampedDistance - disk.startFade ) /
			( disk.endFade - disk.startFade ), 0.0f, 1.0f );
		falloff *= t * t * t * ( t * ( t * 6.0f - 15.0f ) + 10.0f );
	}
	return light.intensity * ( 255.0f * falloff );
}

#endif // RESTIR_BAKED_DIRECT_H
