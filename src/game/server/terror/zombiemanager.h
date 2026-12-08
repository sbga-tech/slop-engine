// ZombieManager.h
// The ZombieManager updates all Zombies
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef _ZOMBIE_MANAGER_H_
#define _ZOMBIE_MANAGER_H_

#include "terrorplayer.h"

extern ConVar ZombieDebug;
extern ConVar ZombieSpawnRange;
extern ConVar ZombieNavDebug;
extern ConVar ZombieNestMultiplier;
extern ConVar ZombieShowFlowDistance;

extern ConVar ZombieSpeed;
extern ConVar ZombieExplodingSpeed;
extern ConVar SurvivorSpeed;

extern ConVar ZombieHealth;
extern ConVar ZombieExplodingHealth;

extern const bool z_jimmy_time;
extern const int z_jimmy_cycle;

extern bool g_IsZombieSpawnMobRush;
extern ZombieClassType g_ZombieClass;

// script helper for zspawn
extern CBaseEntity *g_pLastZSpawnedEnt;
extern bool Script_ZSpawn( HSCRIPT hZSpawnTable );
enum {
	ZSPAWN_CONTINUE = NUM_ZOMBIE_CLASSES,
	ZSPAWN_MOB,
	ZSPAWN_WITCHBRIDE,
	ZSPAWN_MUDMEN,
};

//------------------------------------------------------------------------------------------------------------
//
// The Zombie Manager
//

// network vars need to be in memory that has been zero'd so the initial memcmp works
// ALL entities do this automatically but ZombieManager isn't an entity so override new
// to enforce zeroing.

class ZombieManager : public CMemZeroOnNew
{
	DECLARE_CLASS_NOBASE( ZombieManager );

public:
	ZombieManager( void );
	virtual ~ZombieManager();

	void ServerActivate( void );

	void RestartRound( void );						// (EXTEND) invoked when a new round begins
	void StartFrame( void );						// (EXTEND) called each frame

	void OnChangelevelStart( void );

	void OnFinaleStart( void );

	void OnFlowDistancesInitialized( TerrorNavArea *zeroFlowArea );		// invoked when the TerrorNavMesh initializes flow distances
	void OnFlowDistancesRecomputed( TerrorNavArea *zeroFlowArea );		// invoked when the TerrorNavMesh recomputes flow distances during gameplay

	void OnPlayerNavAreaChanged( CTerrorPlayer *player, CNavArea *enteredArea, CNavArea *leftArea );	// invoked when given player has moved into a new nav area
	void OnNavAreaVacated( TerrorNavArea *area );						// this nav area has left the active set of all survivors
	void OnNavAreaRemoved( TerrorNavArea *area );

	// Helps newly-spawned common infected figure out what they're supposed to be doing.
	enum CommonInfectedSpawnDirective
	{
		DIRECTIVE_NONE = 0,
		DIRECTIVE_MOB_RUSH,
		DIRECTIVE_AMBIENT_MOB,
	};

	CBaseCombatCharacter *SpawnCommonZombie( TerrorNavArea *spawnArea, const Vector &spot, CommonInfectedSpawnDirective spawnDirective );

	void SpawnMob( int count );
	void SpawnITMob( int count );
	void SpawnMegaMob( void );
	void SpawnAmbientMob( int count );
	void GiveUpOnAmbientMob();

	bool IsSpaceForZombieHere( const Vector &spot ) const;
	CBaseCombatCharacter *SpawnWitch( const TerrorNavArea *area, const QAngle &angles, bool bTryCenterFirst = false );
	CBaseCombatCharacter *SpawnWitch( const Vector &pos, const QAngle &angles );
	CBaseCombatCharacter *SpawnWitchBride( const Vector &pos, const QAngle &angles );
	CTerrorPlayer *SpawnTank( const TerrorNavArea *area, const QAngle &angles, bool bTryCenterFirst = false );
	CTerrorPlayer *SpawnTank( const Vector &pos, const QAngle &angles );

	CTerrorPlayer *SpawnSpecial( ZombieClassType type, const TerrorNavArea *area, const QAngle &angles );
	CTerrorPlayer *SpawnSpecial( ZombieClassType type, const Vector &pos, const QAngle &angles );

	bool ReplaceTank( CTerrorPlayer *oldTank, CTerrorPlayer *replacementTank );		// attempt to relocate a human tank that has frustrated out.  Returns true if the PZ has been successfully replaced.
	bool IsReplacingTank( void ) const;

	bool RelocateZombie( CTerrorPlayer *zombie );		// attempt to relocate a PZ that is too far from the survivors.  Returns true if the PZ has been successfully relocated.
	
	enum MobLocationType
	{
		NO_PREFERENCE = -1,
		ANYWHERE = 0,
		BEHIND_SURVIVORS,
		NEAR_IT_VICTIM,
		SPECIALS_IN_FRONT_OF_SURVIVORS,
		SPECIALS_ANYWHERE,
		FAR_AWAY_FROM_SURVIVORS,
		ABOVE_SURVIVORS,
		IN_FRONT_OF_SURVIVORS,
		VERSUS_FINALE_DISTANCE,
		LARGE_VOLUME,
		NEAR_POSITION,

		NUM_LOCATION_TYPES
	};

	// VSCRIPT hooks
	MobLocationType GetPreferredMobDirection( void ) const;
	MobLocationType GetPreferredSpecialDirection( void ) const;
	Vector GetPreferredMobPosition( void ) const;
	float GetPreferredMobPositionRange( void ) const;
	float GetZombieSpawnRange( void ) const;

	const NavAreaVector &CollectSpawnAreas( MobLocationType location, ZombieClassType zombieType ) const;	// collect list of potential spawn areas

	bool GetRandomPZSpawnPosition( ZombieClassType zombieClass, int numTries, CTerrorPlayer *zombie, Vector *pos ) const;

	bool IsMobWaitingToSpawn( void ) const;				// return true if pending mob members are waiting for a slot to spawn (ie: too many zombies and/or wanderers)
	int GetPendingMobCount( void ) const;				// return number of mob zombies yet to spawn in
	void ValidatePendingMobCount( void );			// confirm that a challenge mode hasn't overridden the pending count
	void ClearPendingMobCount( void );					// zero any pending mobbers
	void SetPendingMobCount( int num );					// set pending mobbers to specified numbers
	int NumMobSpawnAreas() const { return m_mobSpawnAreas.Count(); }
	TerrorNavArea *GetMobSpawnArea( int i ) const;			// get area where mob is coming from
	
	int GetTotalSpecialsSpawnedCount( void ) const { return m_iSpecialsSpawned; }
	void ClearPerWaveSpecialsCount( void ) { V_memset( m_iSpecialIndexsSpawnedThisWave, 0, sizeof(m_iSpecialIndexsSpawnedThisWave) ); m_iSpecialsSpawnedThisWave = 0; }
	int GetSpecialsSpawnedThisWave( int iZIndex ) const { return m_iSpecialIndexsSpawnedThisWave[iZIndex]; }   // Index is the 0-N for specials only, not all zombie types
	int GetTotalSpecialsSpawnedThisWave( void ) const { return m_iSpecialsSpawnedThisWave; }

	int GetPendingAmbientMobCount( void ) const;

	int GetPopulationCounter( void ) const;				// for debugging - return the number of infected spawned since counter was last reset
	void ResetPopulationCounter( void );
	void CollateNavAreas( void );
	void MarkNavAttributesChanged( void );
	void OnNavAttributesChanged( void );

	bool CanZombieSpawnHere( const Vector &spot, TerrorNavArea *area, ZombieClassType zombieClass, bool isMobRush, CBaseCombatCharacter *characterToIgnore ) const;	// return true if given spot is unobstructed.  Modifies zombieClass based on distance to survivors (no close-range boomers).  SIDE EFFECT: sets g_IsZombieSpawnMobRush and g_ZombieClass.

	// A single spawn position used when a player takes over a special, or a tank is passed between players
	void SetZombieSpawnPos( const Vector &pos );
	Vector GetZombieSpawnPos( void ) const;
	void ClearZombieSpawnPos( void );
	bool IsZombieSpawnPosValid( void ) const;

	void SetSpawnDirectionFilter( int iDirMask ) { m_iSpawnDirectionFilter = iDirMask; }

	void AddToPositionalSpawnSet( bool bClear, const Vector & vCenter, float fRad );

	// New Fallen logic - spawning suppressed while one is alive, and for some time after one is killed
	void OnFallenSurvivorSpawned( void );
	void OnFallenSurvivorRemoved( bool bKilled );
	bool IsFallenSurvivorAllowed() const;

	bool IsItJimmyTime();

	bool IsValidDayForJimmy();
	bool IsValidMapForJimmy();

	bool HasSpawnedJimmy();
	void SetJimmySpawned( bool bValue );

	void StartJimmyTimer();

	CommonInfectedSpawnDirective GetCommonInfectedSpawnDirective() { return m_commonInfectedSpawnDirective; }

private:
	bool FindValidSpawnPosition( const TerrorNavArea *area, int numRetries, Vector *spawnPosition, bool bTryCenterFirst = false );

	void BuildEscapeRoute( TerrorNavArea *zeroFlowArea ) const;

	void DebugSpawnAreas( void );

	bool m_isSpawningAllowed;
	bool m_isReplacingTank;
	
	int m_iFallenSurvivorCount;
	CountdownTimer m_FallenSurvivorSuppressTimer;

	bool m_bJimmySpawned;
	CountdownTimer m_jimmyTimer;

	bool m_isMobPending;
	CHandle< CTerrorPlayer > m_causeOfMob;
	CountdownTimer m_megaMobDelayTimer;
	Vector m_mobTarget;
	int m_mobCount;
	int m_iSpecialsSpawned;
	int m_iSpecialIndexsSpawnedThisWave[NUM_SPECIAL_ZOMBIES];
	int m_iSpecialsSpawnedThisWave;

	int m_iSpawnDirectionFilter;

	void AccumulateSpawnAreaCollection( const NavAreaVector & currentSet, MobLocationType location, ZombieClassType zombieClass, float limitFlowDistance, NavAreaVector *spawnSet, bool isDebugSpawnSet, bool bUseZombieBorders ) const;
	void AccumulateSurvivorActiveSet( MobLocationType location, ZombieClassType zombieType, float limitDistance, NavAreaVector *spawnSet, bool isDebugSpawnSet ) const;

	mutable NavAreaVector m_spawnSet[ NUM_LOCATION_TYPES ];
	mutable CountdownTimer m_spawnSetTimer[ NUM_LOCATION_TYPES ];

	void ChooseMobSpawnAreas( void );
	TerrorNavArea *ChooseAdjacentMobSpawnArea( TerrorNavArea *startArea );	// Given a start area, find an adjacent area that hasn't been used for spawning recently
	CUtlVector< TerrorNavArea * > m_recentMobSpawnAreas;	// track recent spawn areas to avoid re-using them

	struct MobSpawnArea_t
	{
		TerrorNavArea *pArea;
		int nRemainingPopulation;
	};

	CUtlVector< MobSpawnArea_t > m_mobSpawnAreas;
	CountdownTimer m_mobSpawnAreaTimer;		// how long to keep using the mob spawn area

	CountdownTimer m_pendingMobTimer;
	int m_pendingMobCount;
	MobLocationType m_pendingMobLocation;
	Vector m_preferredMobPosition;
	float m_preferredMobPositionRange;

	CountdownTimer	m_ambientMobTimer;
	int				m_nPendingAmbientMobCount;
	TerrorNavArea	*m_pAmbientMobSpawnArea;

	NavAreaVector m_finaleSpawnSet;			// set of FINALE marked nav areas for finale spawns
	NavAreaVector m_battlefieldSpawnSet;	// set of BATTLEFIELD marked nav areas for battlefield spawns
	NavAreaVector m_positionalSpawnSet;       // set of SCRIPTED (i.e. dynamically built) nav areas for scripted mode

	mutable int m_populationCounter;

	Vector m_vecZombieSpawnPos;
	bool m_bSpawnPosValid;
	bool m_bNavAttributesChanged;

	mutable CommonInfectedSpawnDirective m_commonInfectedSpawnDirective;
};

inline void ZombieManager::SetZombieSpawnPos( const Vector &pos )
{
	m_vecZombieSpawnPos = pos;
	m_bSpawnPosValid = true;
}

inline Vector ZombieManager::GetZombieSpawnPos( void ) const
{
	return m_vecZombieSpawnPos;
}

inline void ZombieManager::ClearZombieSpawnPos( void )
{
	m_bSpawnPosValid = false;
}

inline bool ZombieManager::IsZombieSpawnPosValid( void ) const
{
	return m_bSpawnPosValid;
}

inline bool ZombieManager::IsItJimmyTime()
{
	// Cannot spawn unless we're on the proper map
	if ( !IsValidMapForJimmy() )
		return false;

	return ( IsValidDayForJimmy() && m_jimmyTimer.HasStarted() && m_jimmyTimer.IsElapsed() );
}

inline bool ZombieManager::IsValidDayForJimmy()
{
	if ( z_jimmy_time )
		return true;

	int day, month, year;
	GetCurrentDate( &day, &month, &year );

	int yday;
	GetCurrentDayOfTheYear( &yday );
	
	const int kSaturdayAfterBlackFriday = 331;

	if ( ( year > 2009 ) || ( yday >= kSaturdayAfterBlackFriday ) )
	{
		int nDaySinceFirstDay = ( ( year - 2009 ) * 365) + yday - kSaturdayAfterBlackFriday;

		if ( ( nDaySinceFirstDay % z_jimmy_cycle ) == 0 )
		{
			return true;
		}
	}

	return false;
}

inline bool ZombieManager::IsValidMapForJimmy()
{
	return FStrEq( STRING( gpGlobals->mapname ), "c1m4_atrium" );
}

inline bool ZombieManager::HasSpawnedJimmy()
{
	return m_bJimmySpawned;
}

inline void ZombieManager::SetJimmySpawned( bool bValue )
{
	m_bJimmySpawned = bValue;
}

inline TerrorNavArea *ZombieManager::GetMobSpawnArea( int i ) const
{
	if ( i < m_mobSpawnAreas.Count())
		return m_mobSpawnAreas[i].pArea;
	return NULL;
}

inline int ZombieManager::GetPopulationCounter( void ) const
{
	return m_populationCounter;
}

inline void ZombieManager::ResetPopulationCounter( void )
{
	m_populationCounter = 0;
}

inline void ZombieManager::MarkNavAttributesChanged( void )
{
	m_bNavAttributesChanged = true;
}

inline bool ZombieManager::IsReplacingTank( void ) const
{
	return m_isReplacingTank;
}

inline int ZombieManager::GetPendingMobCount( void ) const
{
	return m_pendingMobCount;
}

inline void ZombieManager::ValidatePendingMobCount( void )
{
	// If the common limit is zero, the pending mobs will never spawn
	if ( TheDirector->GetCommonInfectedLimit() <= 0 )
	{
		ClearPendingMobCount();
	}
}

inline void ZombieManager::ClearPendingMobCount( void )
{
	m_pendingMobCount = 0;
	UTIL_LogPrintf( "%3.2f: ZombieManager::ClearPendingMobCount: All mobs cleared.\n", gpGlobals->curtime );
}

inline void ZombieManager::SetPendingMobCount( int num )
{
	m_pendingMobCount = num;
	UTIL_LogPrintf( "%3.2f: ZombieManager::SetPendingMobCount: Pending mob set to %d.\n", gpGlobals->curtime, num );
}

inline int ZombieManager::GetPendingAmbientMobCount( void ) const
{
	return m_nPendingAmbientMobCount;
}

// global singleton to spawn zombies
extern ZombieManager *TheZombieManager;


#endif // _ZOMBIE_MANAGER_H_
