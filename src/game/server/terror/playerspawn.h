// PlayerSpawn.h
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef PLAYER_SPAWN_H
#define PLAYER_SPAWN_H

#include "terrorshared.h"
#include "terrornav.h"

// 
// Player spawn system
//
extern bool GetPlayerSpawnPosition( SurvivorCharacterType survivor, Vector *spawnPosition, QAngle *spawnAngles = NULL, TerrorNavArea **spawnArea = NULL );		///< return a valid spawn point

#endif // PLAYER_SPAWN_H
