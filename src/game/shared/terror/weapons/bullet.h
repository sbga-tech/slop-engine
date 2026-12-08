// Bullet.h
// Bullet firing code for L4D
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef BULLET_H
#define BULLET_H

#include "cs_weapon_parse.h" // csweaponid

//--------------------------------------------------------------------------------------------------------
/**
 * Entry point for firing bullet(s).
 * This runs on both the client and the server.
 * On the server, it only does the damage calculations.
 * On the client, it does all the effects.
 */
void FireTerrorBullets( int iPlayerIndex,
					   const Vector &vOrigin,
					   const QAngle &vAngles,
					   CSWeaponID weaponID,
					   int iMode,
					   int iSeed,
					   float flSoundTime );


#endif // BULLET_H
