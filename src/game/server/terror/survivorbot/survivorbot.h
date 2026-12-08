// SurvivorBot.h
// An AI controlled Survivor based on the NextBot technology
// Author: Michael Booth, November 2005
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_BOT_H_
#define _SURVIVOR_BOT_H_

#include "gameinterface.h"

#include "nextbotplayer.h"
#include "survivorlocomotion.h"
#include "survivorvision.h"
#include "survivorbody.h"
#include "survivorteamsituation.h"

#include "terrorplayer.h"

class SurvivorBot;

/**
 * SurvivorBot behavior actions
 */
typedef ActionResult< SurvivorBot > SurvivorActionResult;
typedef EventDesiredResult< SurvivorBot > SurvivorEventDesiredResult;
typedef Action< SurvivorBot > SurvivorAction;


#include "survivorintention.h"


// macro for behavior fragments
#define PERFORM( attempt ) { SurvivorActionResult result = me->attempt( this ); if ( result.IsRequestingChange() ) return result;  }
#define PERFORM_WITH_1_ARG( attempt, arg1 ) { SurvivorActionResult result = me->attempt( this, arg1 ); if ( result.IsRequestingChange() ) return result;  }

//--------------------------------------------------------------------------------------------------
class SurvivorBot : public NextBotPlayer< CTerrorPlayer >
{
	typedef CTerrorPlayer PlayerType;		// tricky hack to make DECLARE_CLASS work with templatized base class
	DECLARE_CLASS( SurvivorBot, NextBotPlayer< CTerrorPlayer > );
	DECLARE_DATADESC();
	DECLARE_NETWORKCLASS();
	
	SurvivorBot( void );
	virtual ~SurvivorBot();

	virtual SurvivorBot *MySurvivorBotPointer() const { return const_cast<SurvivorBot *>(this); }

	virtual void InitialSpawn( void );
	virtual void Spawn( void );
	virtual void PhysicsSimulate( void );
	virtual void OnTeamChanged( int oldTeam );
	virtual void OnPlayerDisconnected( CTerrorPlayer *gone );					// invoked when a player disconnects from the server
	virtual void Event_Killed( const CTakeDamageInfo &info );

	virtual	bool Weapon_Switch( CBaseCombatWeapon *pWeapon, int viewmodelindex = 0 );		// Switch to given weapon if has ammo (false if failed)
	float GetTimeSinceSwitchedWeapons( void ) const;							// how long since we've changed our active weapon

	bool SetHumanSpectator( CTerrorPlayer *player );							// A human wishes to spectate me with the intent to take over
	bool SetHumanSpectatorByUserID( int userID, const char *playerName );		// A human changing levels wishes to spectate me with the intent to take over
	void ResetHumanSpectator( void );
	int GetHumanSpectatorUserID( void ) const;									// returns the user ID of the human spectator
	bool HasAHumanSpectator( void ) const;									// returns true if this bot is playing because a human player "took a break"

	virtual void OnBeginChangeLevel( const char *nextMapName );	// save data before a changelevel
	friend class SurvivorBotSaveData;

	virtual void OnAwardEarned( AwardType type, CBaseEntity *subject = NULL );	// invoked when we earn an award/demerit

	void OnFavorGiven( CTerrorPlayer *them );									// we just did a favor (gift, revive, etc) for this friend
	bool IsFriendInMyDebt( CTerrorPlayer *them ) const;							// did we do this friend a favor recently?

	// allocate a survivor bot and bind it to the edict
	static CBasePlayer *AllocatePlayerEntity( edict_t *edict, const char *playerName );

	const SurvivorTeamSituation &GetTeamSituation( void ) const;				// return current team situation data
	bool IsAheadOf( CTerrorPlayer *teammate ) const;							// return true if we are ahead of our teammate along the path to the next checkpoint
	bool IsBehind( CTerrorPlayer *teammate ) const;								// return true if we are behind our teammate along the path to the next checkpoint

	TerrorNavArea *GetVisibleFarAheadArea( void ) const;						// return the area farthest along the path towards the next checkpoint that we can see
	TerrorNavArea *GetVisibleFarBehindArea( void ) const;						// return the area farthest behind us away from the next checkpoint that we can see

	void SetReadyToLeaveCheckpoint( bool isReady );								// Are we ready to move out?

	bool CheckIfReadyToLeaveCheckpoint( void );									// Bad name, but this function determines if we have collected enough equipment to leave.
	bool IsReadyToLeaveCheckpoint( void ) const;								// return true if we have healed and rearmed and are ready to leave the checkpoint.
	bool IsNearCheckpoint( void ) const;										// return true if we are very close to a Checkpoint (and should hurry up and get into it)
	bool IsInNarrowCorridor( void ) const;										// return true if we're in a narrow corridor/hallway to tight for others to pass by
	bool IsAvailable( void ) const;												// return true if we're not being immediately attacked and are available to do something
	bool IsPathInFire( const Path &path, Vector *where = NULL ) const;			// return true if path cuts through fire, return earliest point on path in fire in "where"
	bool IsAbleToCoverFriend( CTerrorPlayer *buddy ) const;						// return true if we are positioned to protect given friend from incoming enemies
	bool IsPlaceholderForLoadingHuman( void ) const;							// return true if a human is loading and we are a placeholder for them

	void ResolveStuckSituation( Path *path );									// teleport this SurvivorBot to a valid place and get him un-stuck

	bool ShouldLeaveSaferoomToHelpTeammates();

	bool IsEscortingHumanPlayers();
	bool AreAnyHumanSurvivorsInCheckpoint();
	float GetEscortRange();

	/**
	 * These two queries return true if we can move to the given target.
	 * It is here (instead of the locomotor or path) because it needs
	 * BOTH a locomotion method and a pathfinder to solve
	 */								  
	bool IsReachable( CTerrorPlayer *player ) const;
	bool IsReachable( CBaseEntity *item ) const;
	bool IsReachable( const Vector &pos ) const;
	bool IsReachable( CNavArea *fromArea, CNavArea *toArea ) const;

	PathFollower &GetEscapePath( void );										// return path to next checkpoint/finale area

	CBaseEntity *FindScavengeItem( float maxTravelRange = 1500.0f ) const;		// return closest interesting item we might we to go collect

	CUtlVector< TerrorNavArea * > &GetThreatAreaVector( void );					// return current vector of threatening, uncleared, areas

	void Maintain( void );														// do lightweight maintenance behaviors every frame

	enum PaceType
	{
		STOP, WALK, RUN
	};
	PaceType GetPace( void ) const;												// return recommended movement rate based on threat exposure

	void LookAround( void );
	void LookAtRandomSpot( void );
	void MaintainWeaponry( void );												// reload, weapon selection, etc
	void EquipWeapon( void );													// equip our primary weapon (or pistol(s) if we're out of ammo)
	void InhibitFlashlight( float duration );									// shut off flashlight for this long

	bool TryGivePillsToPatient( CTerrorPlayer *patient, float nearbyTravelDistance );

	// reusable behavior elements
	SurvivorActionResult UseHealingItems( SurvivorAction *currentAction );
	SurvivorActionResult ScavengeNearbyItems( SurvivorAction *currentAction );
	SurvivorActionResult SaveFriendsInImmediateTrouble( SurvivorAction *currentAction );
	SurvivorActionResult RescueImmobilizedFriends( SurvivorAction *currentAction );
	SurvivorActionResult TryLeaveCheckpoint( SurvivorAction *currentAction );
	SurvivorActionResult InteractWithUsables( SurvivorAction *currentAction );

	SurvivorActionResult L4D1_ScavengeNearbyItems( SurvivorAction *currentAction );
	SurvivorActionResult L4D1_InteractWithUsables( SurvivorAction *currentAction );

	enum SayPriorityType
	{
		SAY_BORING,
		SAY_INTERESTING,
		SAY_IMPORTANT,
		SAY_CRITICAL
	};
	void Say( const char *concept, SayPriorityType priority = SAY_BORING, float delay = 0.0f, CBaseCombatCharacter *subject = NULL );		// vocalize something in the future, possibly talking to "subject"

	float GetAvoidRange( CBaseEntity *threat ) const;							// return threat-dependent range we want to keep away

	void DebugMoveToTarget( const Vector &target );

	// Response system -----------------------------------------------------------------------------------
	virtual void ModifyOrAppendCriteria( AI_CriteriaSet& set );

	//------------------------------------------------------------------------
	// Event hooks into NextBot system 
	virtual void OnNavAreaChanged( CNavArea *enteredArea, CNavArea *leftArea );	// invoked (by UpdateLastKnownArea) when we enter a new nav area (or it is reset to NULL)

public:
	// begin INextBot ------------------------------------------------------------------------------------------------------------------
	virtual void Update( void );							///< (EXTEND) update internal state

	virtual SurvivorBot *		GetEntity( void ) const					{ return const_cast< SurvivorBot * >( this ); }

	virtual SurvivorLocomotion *GetLocomotionInterface( void ) const	{ return m_locomotor; }
	virtual SurvivorBody *		GetBodyInterface( void ) const			{ return m_body; }
	virtual SurvivorIntention *	GetIntentionInterface( void ) const 	{ return m_intention; }
	virtual SurvivorVision *	GetVisionInterface( void ) const		{ return m_vision; }

	virtual bool IsEnemy( const CBaseCombatCharacter *them ) const;

	virtual bool IsAbleToBreak( const CBaseEntity *object ) const;

	virtual const char *GetDebugIdentifier( void ) const;	// return the name of this bot for debugging purposes

	bool IsAllowedToMoveToRescueVehicle();

	bool IsAnyWitchCloserThan( float flDist );

	bool m_bPrimaryWeaponLowOnAmmo;

protected:
	bool TestPosition( const Vector &vecPosition, CBaseEntity *pIgnoreEntity );

protected:
	CNetworkVar( int, m_humanSpectatorUserID );		// User ID of the human who wants to take over this bot
	CNetworkVar( int, m_humanSpectatorEntIndex );	// Entity index of the human who is idle
	CNetworkString( m_loadingPlayerName, MAX_PLAYER_NAME_LENGTH );
	CNetworkVar( int, m_loadingProgress );
	bool m_loadingPlayerNeedsUpgrade;
	bool m_isHumanSpectatorLoading;
	IntervalTimer m_connectedToServerTimer;

	SurvivorLocomotion *m_locomotor;
	SurvivorBody *m_body;
	SurvivorIntention *m_intention;
	SurvivorVision *m_vision;
	
	PathFollower m_path;									// current path
	CountdownTimer m_repathTimer;
	Vector m_debugMoveToTarget;								// for debugging

	CountdownTimer m_lookAroundTimer;
	IntervalTimer m_clearingExposedAreaTimer;

	CountdownTimer m_inhibitFlashlightTimer;

	enum StateType
	{
		IDLE,
		FOLLOWING,
		MOVE_TO_DEBUG_TARGET
	};
	StateType m_state;

	mutable SurvivorTeamSituation m_situation;				// current situation of teammates
	void UpdateTeamSituation( void );

	PathFollower m_escapePath;								// path to the next checkpoint/finale
	CountdownTimer m_escapePathTimer;
	void UpdateEscapePath( void );	

	CUtlVector< TerrorNavArea * > m_threatAreaVector;		// set of areas that we are exposed to
	TerrorNavArea *m_farAheadArea;
	TerrorNavArea *m_farBehindArea;

	// a cache of recently reachability-checked areas
	struct IsReachableCacheInfo
	{
		CNavArea *m_fromArea;
		CNavArea *m_toArea;
		bool m_isReachable;
		float m_timestamp;									// when last pathfind occurred
	};

	enum { REACHABILITY_CACHE_SIZE = 96 };

	// shared LRU cache for all SurvivorBots
	static IsReachableCacheInfo m_isReachableCache[ REACHABILITY_CACHE_SIZE ];

	enum ReachableCacheResultType
	{
		CACHED_REACHABLE,
		CACHED_UNREACHABLE,
		NOT_CACHED_FOR_REACHABILITY
	};

	ReachableCacheResultType QueryReachableCache( CNavArea *fromArea, CNavArea *toArea ) const;
	ReachableCacheResultType QueryReachableCacheNeighbor( CNavArea *fromArea, CNavArea *toArea ) const;
	bool IsReachableNeighbor( CNavArea *pTestArea, CNavArea *pCachedArea, bool bFromTestToCached ) const;
	void CacheReachability( CNavArea *fromArea, CNavArea *toArea, int nInsertionPoint, bool bIsReachable, float flTimeStamp ) const;

	bool m_isReadyToTaunt;
	bool m_isInNarrowCorridor;
	bool m_isReadyToLeaveCheckpoint;

	const char *m_vocalizeConcept;							// what we are saying
	SayPriorityType m_vocalizePriority;						// how important what we are saying is
	CountdownTimer m_vocalizeTimer;							// when to say it
	CHandle< CBaseCombatCharacter > m_vocalizeSubject;		// who we are talking to

	// keep track of the last few things said to avoid rapidly repeating ourselves
	enum { VOCALIZE_HISTORY_COUNT = 8 };
	struct VocalizeHistoryInfo
	{
		const char *m_concept;				// what was said
		float m_timestamp;					// when it was said
	};
	VocalizeHistoryInfo m_vocalizeHistory[ VOCALIZE_HISTORY_COUNT ];
	int m_vocalizeHistoryIndex;
	int m_vocalizeHistoryCount;

	CountdownTimer m_acknowledgeTimer;		// to throttle responses to being looked at
	void AcknowledgeFriendsAttention( void );

	CountdownTimer m_favorTimer[ NUM_SURVIVOR_CHARACTERS_INCL_L4D1 ];		// if not elapsed, we've done a favor for the given character recently

	CountdownTimer m_scavengeTimer;
	CountdownTimer m_checkUsablesTimer;
	CountdownTimer m_lowFrequencyBehaviorTimer;
	IntervalTimer m_weaponSwitchTimer;

	bool m_fireButtonToggle;

	CTerrorPlayerHandle m_looker;			// who is looking at me
	IntervalTimer m_lookerTimer;			// how long have they been looking at me
	IntervalTimer m_inTeamFOVTimer;			// for hammer teleportation - time that we have been in any human teammate's FOV

	void EnforceProximityToHumans( void );
	bool m_needsMindWipe;
};


inline bool SurvivorBot::IsPlaceholderForLoadingHuman( void ) const
{
	return m_isHumanSpectatorLoading;
}


inline float SurvivorBot::GetTimeSinceSwitchedWeapons( void ) const
{
	return m_weaponSwitchTimer.GetElapsedTime();
}


inline PathFollower &SurvivorBot::GetEscapePath( void )
{
	UpdateEscapePath();

	return m_escapePath;
}

inline CUtlVector< TerrorNavArea * > &SurvivorBot::GetThreatAreaVector( void )
{
	return m_threatAreaVector;
}

inline TerrorNavArea *SurvivorBot::GetVisibleFarAheadArea( void ) const
{
	return m_farAheadArea;
}

inline TerrorNavArea *SurvivorBot::GetVisibleFarBehindArea( void ) const
{
	return m_farBehindArea;
}

inline bool SurvivorBot::IsInNarrowCorridor( void ) const
{
	return m_isInNarrowCorridor;
}

inline bool SurvivorBot::IsReadyToLeaveCheckpoint( void ) const
{
	return m_isReadyToLeaveCheckpoint;
}

inline void SurvivorBot::SetReadyToLeaveCheckpoint( bool isReady )
{
	m_isReadyToLeaveCheckpoint = isReady;
}

inline void SurvivorBot::OnFavorGiven( CTerrorPlayer *them )
{
	// remember we did this character a favor
	if ( them && them->IsOnASurvivorTeam() )
	{
		int c = them->GetCharacter();
		if ( c >= 0 && c < NUM_SURVIVOR_CHARACTERS_INCL_L4D1 )
		{
			m_favorTimer[ c ].Start( 10.0f );
		}
	}
}

inline bool SurvivorBot::IsFriendInMyDebt( CTerrorPlayer *them ) const
{
	if ( them && them->IsOnASurvivorTeam() )
	{
		int c = them->GetCharacter();
		if ( c >= 0 && c < NUM_SURVIVOR_CHARACTERS_INCL_L4D1 )
		{
			return m_favorTimer[ c ].HasStarted() && !m_favorTimer[ c ].IsElapsed();
		}
	}

	return false;
}

inline int SurvivorBot::GetHumanSpectatorUserID( void ) const
{
	return m_humanSpectatorUserID.Get();
}

inline bool SurvivorBot::HasAHumanSpectator( void ) const
{
	return ( m_humanSpectatorUserID.Get() > 0 );
}




//--------------------------------------------------------------------------------------------------------------
/**
 * Pathfinding cost functor for Survivor Bot navigation
 */
class SurvivorBotPathCost : public IPathCost
{
public:
	static const bool IS_REACHABILITY_TEST = true;
	SurvivorBotPathCost( const INextBot *me, bool isReachabilityTest = false )
	{
		m_me = me;
		m_mover = me->GetLocomotionInterface();

		// ShouldHurry is not needed for reachability, and causes re-entrancy issues if it is
		m_isHurrying = isReachabilityTest ? false : ( ( me->GetIntentionInterface()->ShouldHurry( me ) != ANSWER_NO ) ? true : false );

		m_isReachabilityTest = isReachabilityTest;
	}

	float operator() ( CNavArea *baseArea, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length ) const
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >( baseArea );

		// check if we can use this area
		if ( !m_mover->IsAreaTraversable( area ) )
		{
			return -1.0f;
		}

		// if we're not in a hurry, don't walk into fire
		if ( !m_isReachabilityTest && area->IsDamaging() && !m_isHurrying )
		{
			return -1.0f;
		}

		if ( fromArea == NULL )
		{
			// first area in path, no cost
			return 0.0f;
		}
		else
		{
			// compute distance traveled along path so far
			float range;

			if ( ladder )
			{
				// only traverse ladders that survivors can use
				if ( !ladder->IsUsableByTeam( TEAM_SURVIVOR ) )
					return -1;

				const float ladderCostFactor = 2.0f;
				range = ladderCostFactor * ladder->m_length;
			}
			else
			{
				// Assert( length < 0.0 || fabs( (area->GetCenter() - fromArea->GetCenter()).Length() - length ) < .1 );
				range = ( length > 0.0f ) ? length : ( area->GetCenter() - fromArea->GetCenter() ).Length();

				if ( elevator == NULL )
				{
					float deltaZ = fromArea->GetZDeltaAtEdgeToArea( *area );

					// add step height fudge to allow for slop in nav area vs actual ground
					// since missing a jump that humans actually make results in unreachable players
					if ( deltaZ > m_mover->GetMaxJumpHeight() + m_mover->GetStepHeight() )
					{
						// too high to jump
						return -1.0f;
					}
					else if ( -deltaZ > m_mover->GetDeathDropHeight() )
					{
						// too far down to drop
						return -1.0f;
					}

					if ( !m_isReachabilityTest )
					{
						if ( deltaZ > m_mover->GetStepHeight() )
						{
							if ( deltaZ > m_mover->GetMaxJumpHeight() )
							{
								// Heavily penalize higher-than-maxjump connections, since most of them
								// are actually too high to use and would cause a stuck-teleport, and 
								// a lower jump-up is very nearby.
								// However, if this connection is the only way to make it to our goal
								// we need to still use it.
								range *= 100.0f;
							}
							else
							{
								// jumping costs time
								range *= 2.0f;
							}
						}
						else if ( deltaZ < -m_mover->GetStepHeight() )
						{
							const float farFall = 100.0f;
							const float fall = -deltaZ;
							const float farFallCost = 2.0f;

							// potentially far fall
							range *= 1.0f + ( farFallCost - 1.0f ) * ( fall - m_mover->GetStepHeight() )/( farFall - m_mover->GetStepHeight() );
						}
					}
				}

				if ( m_isReachabilityTest )
				{
					// we are only testing whether a path exists, not how hard it is to get there
					return range + fromArea->GetCostSoFar();
				}

				// avoid the dark
				const float maxDarkCost = 3.0f;
				const float darkLevel = 0.4f;

				float darkFactor = 1.0f;
				float light = area->GetAverageLightIntensity();
				if ( light < darkLevel )
				{
					darkFactor = 1.0f + ( maxDarkCost - 1.0f ) * ( darkLevel - light ) / darkLevel;
				}

				// avoid areas that can damage us
				float damageFactor = area->IsDamaging() ? 100.0f : 1.0f;

				// avoid areas that have obstacles
				float obstacleAvoidanceFactor = 1.0f;
				if ( area->HasAvoidanceObstacle() )
				{
					// Scale avoidance by obstacle height - easier to jump over a small box than a parked car
					float height = area->GetAvoidanceObstacleHeight();
					if ( height >= m_mover->GetMaxJumpHeight() )
					{
						obstacleAvoidanceFactor = 100.0f;	// try hard to avoid areas that will stop us cold
					}
					else
					{
						obstacleAvoidanceFactor = RemapVal( height, m_mover->GetStepHeight(), m_mover->GetMaxJumpHeight(), 10.0f, 20.0f );
					}
				}

				// stay in sight of humans on the team (bots will choose similar paths naturally)
				const SurvivorTeamSituation &team = static_cast< const SurvivorBot * >( m_me->GetEntity() )->GetTeamSituation();
				float sightFactor = 1.0f;
				int i;
				for( i=0; i<team.m_friendCount; ++i )
				{
					if ( !team.m_friend[i]->IsFakeClient() && area->IsCompletelyVisibleToSurvivor( team.m_friend[i]->GetCharacter() ) )
					{
						// at least one human can potentially see this area
						break;
					}
				}

				if ( team.m_friendCount && i == team.m_friendCount )
				{
					// this area is out of sight of all Survivors - costly
					const float strayDanger = 10.0f;
					sightFactor = strayDanger;
				}

				float penalty = MAX( sightFactor, MAX( damageFactor, MAX( obstacleAvoidanceFactor, darkFactor ) ) );

				// add a random penalty unique to this character so they choose different routes to the same place
				penalty += 10.0f * ( 1.0f + FastCos( (float)m_me->GetEntity()->entindex() * (float)(area->GetID()) ) );			

				range *= penalty;
			}

			float cost = range + fromArea->GetCostSoFar();

			return cost;
		}
	}

private:
	const INextBot *m_me;
	ILocomotion *m_mover;
	bool m_isHurrying;
	bool m_isReachabilityTest;
};


//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
class NumHumansInRescueVehicleScan
{
public:
	NumHumansInRescueVehicleScan()	{ m_nCount = 0; }
	bool operator () (CTerrorPlayer *pPlayer)
	{
		if( !pPlayer->IsBot() )
		{
			TerrorNavArea *area = static_cast< TerrorNavArea * >(pPlayer->GetLastKnownArea());
			if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
			{
				m_nCount++;
			}
			else if ( TheTerrorNavMesh()->GetRescueVehicleArea() )
			{
				// See how far I am from the rescue area. If I'm within 40 feet, I should
				// be counted as in the rescue vehicle. (sjb) this is because so many human
				// players move near to, but not inside of the rescue vehicle, they turn to see
				// what the bots are doing.
				Vector vecSpot = TheTerrorNavMesh()->GetRescueVehicleArea()->GetCenter();
				float flDistSqr = vecSpot.DistToSqr( pPlayer->GetAbsOrigin() );
				if( flDistSqr < Square( 40.0f * 12.0f ) )
				{
					m_nCount++;
				}
			}
		}

		// Keep iterating.
		return true;
	}

	int GetCount()	{ return m_nCount; }

private:
	int m_nCount;
};

//----------------------------------------------------------------------------------------------
/**
 * Useful replies
 */
class SurvivorBotUseOnReply : public INextBotReply
{
public:
	virtual void OnSuccess( INextBot *bot )
	{
		SurvivorBot *me = static_cast< SurvivorBot * >( bot );
		me->PressUseButton();
	}
};
extern SurvivorBotUseOnReply g_SurvivorBotUseOnReply;


//----------------------------------------------------------------------------------------------
class SurvivorBotMeleeOnReply : public INextBotReply
{
public:
	virtual void OnSuccess( INextBot *bot )
	{
		SurvivorBot *me = static_cast< SurvivorBot * >( bot );
		me->PressMeleeButton();
	}
};

extern SurvivorBotMeleeOnReply g_SurvivorBotMeleeOnReply;

//----------------------------------------------------------------------------------------------
class SurvivorBotAttackOnReply : public INextBotReply
{
public:
	virtual void OnSuccess( INextBot *bot )
	{
		SurvivorBot *me = static_cast< SurvivorBot * >( bot );
		me->PressFireButton();
	}
};

extern SurvivorBotAttackOnReply g_SurvivorBotAttackOnReply;
// TODO: Move this somewhere more general
extern const char *DescribeSubject( CBaseEntity *subject );

extern ConVar survivorbot_max_team_melee_weapons;


#endif // _SURVIVOR_BOT_H_
