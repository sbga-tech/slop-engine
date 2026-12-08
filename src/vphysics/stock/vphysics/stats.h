// SDK 2013 physics header, private copy for the vphysics shim.
// Everything here is namespace stock; the shim translates to and from it.
//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef STOCK_STATS_H
#define STOCK_STATS_H
#ifdef _WIN32
#pragma once
#endif

// internal counters to measure cost of physics simulation
namespace stock
{
struct physics_stats_t
{
	float	maxRescueSpeed;
	float	maxSpeedGain;
	
	int		impactSysNum;
	int		impactCounter;
	int		impactSumSys;
	int		impactHardRescueCount;
	int		impactRescueAfterCount;
	int		impactDelayedCount;
	int		impactCollisionChecks;
	int		impactStaticCount;

	double	totalEnergyDestroyed;
	int		collisionPairsTotal;
	int		collisionPairsCreated;
	int		collisionPairsDestroyed;

	int		potentialCollisionsObjectVsObject;
	int		potentialCollisionsObjectVsWorld;

	int		frictionEventsProcessed;
};


} // namespace stock
#endif // STOCK_STATS_H
