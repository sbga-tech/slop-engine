// Explosion.h
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#ifndef EXPLOSION_H
#define EXPLOSION_H

enum ExplosionFxType
{
	EXPLOSION_FX_NONE,
	EXPLOSION_FX_GRENADE,	// fireball, scorch mark
	EXPLOSION_FX_BOOMER,	// fireball, scorch mark, screen shake
};

//--------------------------------------------------------------------------------------------------------
/**
 * Damages entities within innerRadius with the maximum damage, and lerps damage to 0 at outerRadius.
 */
void CreateExplosion( const CTakeDamageInfo &info, float innerRadius, float outerRadius, ExplosionFxType fxType );

#endif // EXPLOSION_H
