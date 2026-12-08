// Terror.h
// Data types and declarations for survival horror game
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef _TERROR_H_
#define _TERROR_H_

#include "terror/terrorshared.h"

extern void TransitionedPlayerCount( int *totalTransitioned, int *alreadyTransitioned, int teamNumber );	///< Count the total players on the given team coming across a map transition

bool AreAllSurvivorsInTheFinaleArea( void );

extern ConVar ZombieSurvivorLimit;
extern ConVar ZombieMaxPlayerZombies;

extern ConVar SurvivorSpeed;

// Normal Zombie
extern ConVar ZombieHealth;
extern ConVar ZombieSpeed;
extern ConVar ZombieChance;
extern ConVar ZombieFinaleChance;
extern ConVar ZombieVisionRange;
extern ConVar ZombieVisionRangeObscured;
extern ConVar ZombieVisionRangeAlert;

// Tank
extern ConVar ZombieTankThrowForce;
extern ConVar ZombieTankAttackInterval;

// Exploding
extern ConVar ZombieExplodingSpeed;
extern ConVar ZombieExplodingHealth;
extern ConVar z_boomer_limit;

// Gas
extern ConVar ZombieGasSpeed;
extern ConVar z_smoker_limit;
extern ConVar ZombieGasHealth;

// Witch
extern ConVar ZombieWitchSpeed;
extern ConVar ZombieWitchHealth;
extern ConVar ZombieWitchDamage;
extern ConVar ZombieWitchMinThreatTime;
extern ConVar ZombieWitchMaxThreatTime;
extern ConVar ZombieWitchBerserkRange;

// Hunter
extern ConVar ZombieHunterHealth;
extern ConVar ZombieHunterSpeed;
extern ConVar z_hunter_limit;

//Spitter
extern ConVar z_spitter_health;

// Jockey
extern ConVar z_jockey_health;
extern ConVar z_jockey_limit;
// Charger
extern ConVar z_charger_health;
extern ConVar z_charger_limit;

extern ConVar ZombieDoorPoundDamage;


#endif // _TERROR_H_
