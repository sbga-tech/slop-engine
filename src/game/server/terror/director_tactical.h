// Director.h
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef DIRECTOR_TACTICAL_H
#define DIRECTOR_TACTICAL_H

// #include "cs_weapon_parse.h"		// for csweaponid
// 
#include "director.h"
#include "terrornav.h"
// #include "terrorshared.h"
// #include "survivorrescue.h"
// #include "gameeventlistener.h"
// #include "vscript/ivscript.h"
// #include "fmtstr.h"

extern bool g_bIsVisibleCallLock;

enum VisibilityModifierType
{
	VMT_NO_MODIFIERS		= 0x000,
	VMT_DISREGARD_FOV		= 0x001,
	VMT_DISREGARD_LIGHT		= 0x002,
	VMT_DISREGARD_OBSCURED	= 0x004,
};

class CDirectorTacticalServices
{
	DECLARE_CLASS_NOBASE( CDirectorTacticalServices )
public:
	CTerrorPlayer *GetRandomSurvivor( void ) const;						// return a random living survivor
	CTerrorPlayer *GetHighestFlowSurvivor( TerrorNavArea::FlowType flowType = TerrorNavArea::INCREASING_TOWARD_GOAL ) const;				// return the living survivor furthest along in the map
	CTerrorPlayer *GetLowestFlowSurvivor( void ) const;					// return the living survivor least far along in the map, who has left the starting safe area

	static const bool INCLUDE_INCAPACITATED = true;
	static const bool IGNORE_INCAPACITATED = false;
	static const bool IGNORE_ON_RESCUE_VEHICLE = false;
	CTerrorPlayer *GetClosestSurvivor( const Vector &pos, bool includeIncap = true, bool includeOnRescueVehicle = true ) const;		// return the closest living survivor
	CTerrorPlayer *GetClosestSurvivor( const CBaseCombatCharacter *actor, bool includeIncap = true, bool includeOnRescueVehicle = true ) const;		// return the closest living survivor
	CBaseCombatCharacter *GetClosestCharacterWhoIsIT( const CBaseCombatCharacter *actor ) const;		// return the closest living actor who is IT

	// Return Survivor that can reach 'teammate' the fastest, and passes the given filter
	template < typename FilterFunctor >
	CTerrorPlayer *GetSurvivorAbleToReachEntityFirst( CBaseEntity *item, const FilterFunctor &filter, float *travelDistance = NULL ) const; // Return Survivor that can reach 'teammate' the fastest, and passes the given filter

	// implementation with no filter
	FORCEINLINE CTerrorPlayer *GetSurvivorAbleToReachEntityFirst( CBaseEntity *item, float *travelDistance = NULL ) const
	{
		AlwaysTruePlayerRelationshipFilter myfilter;
		return GetSurvivorAbleToReachEntityFirst( item, myfilter, travelDistance );
	}

	bool IsSpawnLocationVisibleToTeam( const Vector &spawnPos, int team, int modifiers, TerrorNavArea *targetArea, float characterWidth, float characterHeight ) const; // return true if a character spawned at the given position is visible to anyone on the team
	bool IsVisibleToTeam( const Vector &target, int team, int modifiers = VMT_NO_MODIFIERS, float maxRange = 0.0f, TerrorNavArea *targetArea = NULL, const CBaseEntity *entityToIgnore = NULL ) const;	// return true if the given position is visible to anyone on the given team taking into account fog, smoke, etc
	bool IsVisibleToTeam( const CBaseEntity *target, int team, int modifiers = VMT_NO_MODIFIERS, float maxRange = 0.0f, TerrorNavArea *targetArea = NULL ) const;	// return true if the given position is visible to anyone on the given team taking into account fog, smoke, etc

	int GetCommonInfectedCount( CommonInfectedCountType type = CICT_ALL_COMMON_INFECTED ) const;	// return number of active common Infected exist in the environment
	float GetRangeToClosestZombie( bool ignoreSpecials, CBaseEntity *entity ) const;
	int GetZombiesInRange( float maxDist, CUtlVector< float > &distList, CUtlVector< Infected * > &CIList, CBaseEntity *entity, CommonInfectedCountType type) const;
	int GetSpecialZombiesInRange( float maxDist, CUtlVector< float> &distList, CUtlVector< CTerrorPlayer * > &PZList, CBaseEntity *entity) const;

	// Starting from 'startArea', find the closest area (by travel distance) in which 'lookAtArea' is visible
	TerrorNavArea *FindClosestVantagePoint( CBaseCombatCharacter *viewer, TerrorNavArea *lookAtArea, float maxRangeToLookAtArea = -1.0f, float maxSearchRange = -1.0f );


};

#endif // DIRECTOR_TACTICAL_H
