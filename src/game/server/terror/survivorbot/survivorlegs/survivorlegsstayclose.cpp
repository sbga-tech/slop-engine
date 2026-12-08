// SurvivorLegsStayClose.cpp	
// Author: Michael Booth, December 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "func_elevator.h"

#include "survivorbot/survivorbot.h"
#include "survivorlegsstayclose.h"
#include "survivorbot/survivorlegs/survivorlegsstayclose.h"
#include "survivorbot/survivorlegs/survivorlegsmoveup.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"
#include "survivorbot/survivorlegs/survivorlegsretreat.h"
#include "survivorbot/survivorlegs/survivorlegswait.h"
#include "survivorbot/survivorlegs/survivorlegsbattlestations.h"
#include "survivorbot/survivorlegs/survivorlegsenterrescuevehicle.h"
#include "nextbot/behavior/behaviorbackup.h"
#include "checkpoint.h"
#include "nextbotchasepath.h"
#include "terrorgamerules.h"
#include "director_session.h"
#include "director_scriptedevents.h"
#include "world.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar SurvivorBotNeighborRange;
extern ConVar ZombieWitchThreatHostileRange;

ConVar SurvivorBotSeparationRange( "sb_separation_range", "200", FCVAR_CHEAT, "Desired distance between Survivors" );
ConVar SurvivorBotSeparationDangerMinRange( "sb_separation_danger_min_range", "200", FCVAR_CHEAT, "A Survivor teammate this far away is straying from the group" );
ConVar SurvivorBotSeparationDangerMaxRange( "sb_separation_danger_max_range", "600", FCVAR_CHEAT, "A Survivor teammate this far away needs to be gathered back into the group" );

ConVar SurvivorBotAllowLeading( "sb_allow_leading", "0", FCVAR_NONE, "If nonzero, SurvivorBots can take the lead and won't always wait behind the lead human player" );

ConVar SurvivorBotPathLookAheadRange( "sb_path_lookahead_range", "200", FCVAR_CHEAT );

ConVar SurvivorBotDebugTeamMovement( "sb_debug_team_avoidance", "0", FCVAR_CHEAT );


//---------------------------------------------------------
//---------------------------------------------------------
float GetDesiredDangerMinSeparationRange( SurvivorBot *me )
{
	return SurvivorBotSeparationDangerMinRange.GetFloat() + 10.0f * me->GetCharacter();
}

//-----------------------------------------------------------------------------------------------------------------
/**
 * Move towards next checkpoint
 */
class SurvivorLegsMoveOn : public SurvivorAction
{
public:
	virtual ~SurvivorLegsMoveOn() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );
	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const;

	virtual const char *GetName( void ) const	{ return "SurvivorLegsMoveOn"; }

private:
	void MoveTowardsNextCheckpoint( SurvivorBot *me );
	void ApproachEscape( SurvivorBot *me );

	CountdownTimer m_attendFriendsTimer;
	CountdownTimer m_attendMovingFriendsTimer;
	CountdownTimer m_battlestationCheckTimer;

	void Wait( void );
	bool IsWaiting( void ) const
	{
		return m_waitTimer.HasStarted() && !m_waitTimer.IsElapsed();
	}

	bool m_isApproachingLadder;
	CountdownTimer m_waitTimer;
};


//-----------------------------------------------------------------------------------------------------------------
/**
 * Move next to far away teammate
 */
class SurvivorLegsRegroup : public SurvivorAction
{
public:
	SurvivorLegsRegroup( CTerrorPlayer *who = NULL )
	{
		m_who = who;
	}

	virtual ~SurvivorLegsRegroup() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const	{ return &m_path; }

	virtual const char *GetName( void ) const	{ return "SurvivorLegsRegroup"; }

private:
	CTerrorPlayerHandle m_who;
	ChasePath m_path;
	IntervalTimer m_durationTimer;
};


//-----------------------------------------------------------------------------------------------------------------
/**
 * Move into position to provide cover for friend who is all alone
 */
class SurvivorLegsCoverOrphan : public SurvivorAction
{
public:
	SurvivorLegsCoverOrphan( CTerrorPlayer *orphan );
	virtual ~SurvivorLegsCoverOrphan() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );
	virtual SurvivorEventDesiredResult OnMoveToFailure( SurvivorBot *me, const Path *path, MoveToFailureType reason );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const	{ return &m_path; }

	virtual const char *GetName( void ) const	{ return "SurvivorLegsCoverOrphan"; }

private:
	CHandle< CTerrorPlayer > m_orphan;		// need to store orphan, because it can change as we move, causing behavior dithering
	ChasePath m_path;
	IntervalTimer m_durationTimer;
};


//-----------------------------------------------------------------------------------------------------------------
/**
 * Move into position to assist friend who is in combat
 */
class SurvivorLegsCoverFriendInCombat : public SurvivorAction
{
public:
	SurvivorLegsCoverFriendInCombat( CTerrorPlayer *orphan );
	virtual ~SurvivorLegsCoverFriendInCombat() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const	{ return &m_path; }

	virtual const char *GetName( void ) const	{ return "SurvivorLegsCoverFriendInCombat"; }

private:
	CHandle< CTerrorPlayer > m_buddy;		// friend who needs help
	ChasePath m_path;
	IntervalTimer m_durationTimer;
};


//-----------------------------------------------------------------------------------------------------------------
/**
 * Move to a vantage point where we can see the given actor
 */
class SurvivorLegsMoveToVantagePoint : public SurvivorAction
{
public:
	SurvivorLegsMoveToVantagePoint( CBaseCombatCharacter *subject );
	virtual ~SurvivorLegsMoveToVantagePoint() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const	{ return &m_path; }

	virtual const char *GetName( void ) const	{ return "SurvivorLegsMoveToVantagePoint"; }

private:
	CHandle< CBaseCombatCharacter > m_subject;		// actor who we need to be able to see

	PathFollower m_path;
	bool UpdatePath( SurvivorBot *me );
	CountdownTimer m_repathTimer;
};


//-----------------------------------------------------------------------------------------------------------------
/**
 * Get onto the elevator with our leader
 */
class SurvivorLegsApproachElevator : public SurvivorAction
{
public:
	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const	{ return &m_path; }

	virtual const char *GetName( void ) const	{ return "SurvivorLegsApproachElevator"; }

private:
	ChasePath m_path;
};



//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsMoveOn::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
 	me->GetEscapePath().SetMinLookAheadDistance( SurvivorBotPathLookAheadRange.GetFloat() );
	me->GetEscapePath().Invalidate();

	m_battlestationCheckTimer.Invalidate();

	m_isApproachingLadder = false;
	m_waitTimer.Invalidate();
	
	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
class FindBattlestationScan
{
public:
	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		if ( !area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD | TerrorNavArea::SPAWN_FINALE ) )
		{
			return false;
		}

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLESTATION ) )
		{
			m_battlestationVector.AddToTail( area );
		}

		return true;
	}

	CUtlVector< TerrorNavArea * > m_battlestationVector;
};


//-----------------------------------------------------------------------------------------------------------------
void SurvivorLegsMoveOn::ApproachEscape( SurvivorBot *me )
{
	// continue towards the next checkpoint
	me->GetEscapePath().Update( me );
}


//-----------------------------------------------------------------------------------------------------------------
const Path *SurvivorLegsMoveOn::QueryCurrentPath( const INextBot *me ) const
{
	SurvivorBot *bot = (SurvivorBot *)me->GetEntity();

	return &( bot->GetEscapePath() );
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsMoveOn::Update( SurvivorBot *me, float interval )
{
	const SurvivorTeamSituation &team = me->GetTeamSituation();

	// prepare for battle if we've entered a BATTLEFIELD or FINALE
	if ( !TheDirector->GetScriptedEventManager()->IsBattlefieldWon() && m_battlestationCheckTimer.IsElapsed() && !TheDirector->IsTankInPlay() )
	{
		// check periodically in case there is no valid battlestation at the moment
		m_battlestationCheckTimer.Start( RandomFloat( 3.0f, 5.0f ) );

		TerrorNavArea *myArea = me->GetLastKnownArea();
		if ( myArea && myArea->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD | TerrorNavArea::SPAWN_FINALE ) )
		{
			// move to a battlestation if we're near one
			FindBattlestationScan scan;
			const float nearBattlestationRange = 500.0f;
			SearchSurroundingAreas( myArea, me->GetPosition(), scan, nearBattlestationRange );

			for( int i=0; i<scan.m_battlestationVector.Count(); ++i )
			{
				if ( scan.m_battlestationVector[i]->GetFlowDistance() <= me->GetFlowDistance() )
				{
					return SuspendFor( new SurvivorLegsBattleStations, "I've entered a battlefield" );
				}
			}
		}
	}

	// wait until we're on solid ground to change what we're doing
	if ( team.m_friendCount && !me->GetLocomotionInterface()->IsScrambling() )
	{
		// if we're available and a friend is in combat, move near them and help out
		if ( me->IsAvailable() )
		{
			// find closest friend in trouble, in case there is more than one
			CTerrorPlayer *buddyInTrouble = NULL;
			float buddyRange = FLT_MAX;

			for( int i=0; i<team.m_friendCount; ++i )
			{
				if ( team.m_friend[i]->IsInCombat( true ) && !me->IsAbleToCoverFriend( team.m_friend[i] ) )
				{
					// they are in combat, and we can't currently cover them
					const Path *pathToBuddy = team.GetPathToFriend( team.m_friend[i] );

					if ( pathToBuddy )
					{
						if ( pathToBuddy->GetLength() < buddyRange )
						{
							buddyRange = pathToBuddy->GetLength();
							buddyInTrouble = team.m_friend[i];
						}
					}
					else if ( me->IsDebugging( NEXTBOT_ERRORS ) )
					{
						DevMsg( "%3.2f: ERROR SurvivorBot %s can't move to help %s - no path\n", gpGlobals->curtime, me->GetDebugIdentifier(), team.m_friend[i]->GetPlayerName() );
					}
				}
			}

			// We have to also check reachability here to avoid behavior loop
			// apparently GetPathToFriend is not entirely reliable.
			// If we're rushing to the exit, don't worry about bot friends in trouble.
			// Also, don't pick any behavior that could cause us to stop moving in Scavenge mode. Just rely on SurvivorAttack
			if ( !CTerrorGameRules::IsScavengeMode() && !CTerrorGameRules::IsVersusMode() )
			{
				if ( buddyInTrouble )
				{
					if ( !buddyInTrouble->IsBot() || ( !team.IsAnyTeammateNearCheckpoint() && !TheDirector->IsFinaleVehicleReady() ) )
					{
						if ( me->IsReachable( buddyInTrouble ) )
						{
							// they are in combat, and we can't currently cover them - move to assist!
							return SuspendFor( new SurvivorLegsCoverFriendInCombat( buddyInTrouble ), "A friend is in combat and I'm not - moving to assist" );
						}
					}
				}

				// if a human is alone, and we're closest, move to cover them
				if ( team.GetNearestOrphan() != NULL && team.GetNearestOrphan()->GetOrphanDuration() > 3.0f && !team.GetNearestOrphan()->IsBot() && !me->IsEscortingHumanPlayers() )
				{
					return SuspendFor( new SurvivorLegsCoverOrphan( team.GetNearestOrphan() ), "A friend is orphaned, and I'm the closest to him" );
				}
			}

			// if we are very far from the nearest human, get close to them
			float flMaxSeparationRange = SurvivorBotSeparationDangerMaxRange.GetFloat();

			if( me->IsEscortingHumanPlayers() )
			{
				flMaxSeparationRange = me->GetEscortRange() + 48.0f;
			}

			if ( team.m_closestHuman && team.m_closeHumanRange > flMaxSeparationRange && me->IsReachable( team.m_closestHuman ) )
			{
				return SuspendFor( new SurvivorLegsRegroup( team.m_closestHuman ), "I'm too far away from the closest human survivor" );
			}
		}

		// if we've strayed too far from everyone, regroup
		const float worryTime = 3.0f;
		if ( team.GetTimeSinceAnyFriendVisible() > worryTime && team.GetClosestReachableFriend() )
		{
			return SuspendFor( new SurvivorLegsRegroup, "I've lost sight of the team" );
		}

		// if leader is on an elevator, get on it, too
		if ( team.m_leader )
		{
			CBaseEntity *pLeaderPlatform = team.m_leader->GetMovingPlatform();
			if ( pLeaderPlatform )
			{
				CBaseEntity *pMyPlatform = me->GetMovingPlatform();
				if ( pMyPlatform != pLeaderPlatform )
				{
					return SuspendFor( new SurvivorLegsApproachElevator, "Joining team leader on a platform" );
				}
			}
		}
	}

	// get desired Pace
	switch( me->GetPace() )
	{
	case SurvivorBot::STOP:
		{
			me->GetLocomotionInterface()->ClearStuckStatus( "Pace == STOP" );
			return Continue();
		}

	case SurvivorBot::WALK:
		me->PressWalkButton();
		break;
	}


	// the team is together - keep moving towards the next checkpoint
	if( !me->IsEscortingHumanPlayers() || me->AreAnyHumanSurvivorsInCheckpoint() )
	{
		MoveTowardsNextCheckpoint( me );
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsMoveOn::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	// need to repath since we may have moved far from where we were
	me->GetEscapePath().Invalidate();

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsMoveOn::OnStuck( SurvivorBot *me )
{
	// we're stuck - warp us to our goal
	me->ResolveStuckSituation( &( me->GetEscapePath() ) );

	return TryToSustain( RESULT_TRY );
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * How long to pause our escape run, usually to wait for a lagging friend
 */
void SurvivorLegsMoveOn::Wait( void )
{
	if ( CTerrorGameRules::HasPlayerControlledZombies() || SurvivorBotAllowLeading.GetBool() )
	{
		// never wait - just stay in the general vicinity
		return;
	}

	m_waitTimer.Start( RandomFloat( 1.0f, 2.0f ) );
}


//-----------------------------------------------------------------------------------------------------------------
void SurvivorLegsMoveOn::MoveTowardsNextCheckpoint( SurvivorBot *me )
{
	const SurvivorTeamSituation &team = me->GetTeamSituation();

	// wait for humans in the checkpoint before taking off
	if ( team.m_leaderHuman && !team.m_leaderHuman->HasDoneOnLeavingCheckpoint() )
	{
		Wait();
		return;
	}

	// wait for the team to be ready
	if ( TheDirector->GetSessionManager()->IsWaitingForTeamReady() )
	{
		Wait();
		return;
	}

	// if we're really far behind our closest teammate, get moving - don't stop or walk, RUN
	if ( team.m_closest && me->IsBehind( team.m_closest ) && me->IsDistanceBetweenGreaterThan( team.m_closest, SurvivorBotSeparationDangerMaxRange.GetFloat() ) )
	{
		// move towards checkpoint
		ApproachEscape( me );
		return;
	}

	// if anyone is close to the next checkpoint - RUN in there
	if ( team.IsAnyTeammateNearCheckpoint() )
	{
		// get into the checkpoint!
		ApproachEscape( me );
		return;
	}

	// if the rescue vehicle is here - RUUUN!
	if ( TheDirector->IsFinale() && TheDirector->IsFinaleVehicleReady() )
	{
		ApproachEscape( me );
		return;
	}

	// a teammate is very far behind - wait
	if ( team.m_farthest && me->IsAheadOf( team.m_farthest ) && me->IsDistanceBetweenGreaterThan( team.m_farthest, SurvivorBotSeparationDangerMaxRange.GetFloat() ) )
	{
		// don't wait for hopelessly unreachable friends
		if ( !team.m_farthest->IsIncapacitated() || me->IsReachable( team.m_farthest ) )
		{
			// wait
			Wait();
			return;
		}
	}


	if ( !CTerrorGameRules::IsVersusMode() && me->GetIntentionInterface()->ShouldHurry( me ) != ANSWER_YES && m_attendFriendsTimer.IsElapsed() )
	{
		// stand still while shooting at enemies if we're near friends
		if ( me->GetTimeSinceLastFiredWeapon() < 1.0f )
		{
			if ( team.m_friendCount == 0 )
			{
				// all alone - don't rush into trouble
				Wait();
			}

			if ( team.m_closest && me->IsDistanceBetweenLessThan( team.m_closest, SurvivorBotSeparationRange.GetFloat() ) )
			{
				// we're near at least one friend
				if ( !team.m_leader || me->IsDistanceBetweenLessThan( team.m_leader, SurvivorBotSeparationDangerMaxRange.GetFloat() ) ) 
				{
					// the leader isn't too far away
					Wait();
				}
			}
		}

		// if we're near friends who are in combat, wait
		if ( team.m_closestInCombat && me->IsDistanceBetweenLessThan( team.m_closestInCombat, SurvivorBotSeparationRange.GetFloat() ) )
		{
			// don't rush thru, stay with my friend in trouble
			Wait();
		}

		// check periodically to simulate reaction times
		m_attendFriendsTimer.Start( RandomFloat( 0.25f, 1.0f ) );
	}

	// follow behind the lead human and any humans near him
	CTerrorPlayer *vanguard = team.m_leaderHuman;
	if ( vanguard )
	{
		float vanguardFlow = vanguard->GetFlowDistance();

		// if we're near a Witch, don't stop near her to wait behind leader - keep going
		if ( me->GetFlowDistance() < vanguardFlow )
		{
			const RecognizedActor *threat = me->GetIntentionInterface()->GetThreat();
			if ( threat && threat->GetActor() && threat->GetActor()->IsA( ZOMBIE_WITCH ) && threat->IsHiddenLessThan( 3.0f ) )
			{
				if ( !threat->GetActor()->MyNextBotPointer()->GetBodyInterface()->IsArousal( IBody::INTENSE ) )
				{
					if ( me->IsRangeLessThan( threat->GetActor(), ZombieWitchThreatHostileRange.GetFloat() ) )
					{
						// move right along!
						ApproachEscape( me );
						return;
					}
				}
			}
		}

		const float nearVanguard = 150.0f;

		// if other humans are near the vanguard, follow them, too
		for( int i=0; i<team.m_friendCount; ++i )
		{
			CTerrorPlayer *buddy = team.m_friend[i];
			if ( buddy == vanguard || buddy->IsFakeClient() )
			{
				continue;
			}

			if ( ( buddy->GetAbsOrigin() - vanguard->GetAbsOrigin() ).IsLengthLessThan( nearVanguard ) )
			{
				// this friend is close to the vanguard, track the lowest flow human near the vanguard
				if ( buddy->GetFlowDistance() < vanguardFlow )
				{
					vanguardFlow = buddy->GetFlowDistance();
				}
			}
		}

		float separation = 100.0f;
		if ( me->GetFlowDistance() + separation >= vanguardFlow )
		{
			// wait and follow behind the vanguard
			Wait();
		}
	}


	if ( !IsWaiting() )
	{
		// actually move towards checkpoint
		ApproachEscape( me );
	}
}


//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
/**
 * Get back together with the team.  We couldve been far behind, far ahead, or out of sight too long.
 */
SurvivorActionResult SurvivorLegsRegroup::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_path.SetMinLookAheadDistance( SurvivorBotPathLookAheadRange.GetFloat() );

	me->SpeakIfAllowed( "SurvivorBotRegroupWithTeam", SPEECH_PRIORITY_NORMAL );
	m_durationTimer.Start();

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsRegroup::Update( SurvivorBot *me, float interval )
{
	const SurvivorTeamSituation &team = me->GetTeamSituation();

	CTerrorPlayer *them = m_who;

	if ( them == NULL )
	{
		them = team.GetClosestReachableFriend();
	}

	if ( them == NULL )
	{
		return Done( "No reachable teammates left alive" );
	}

	// wait until we're on solid ground to change what we're doing
	if ( !me->GetLocomotionInterface()->IsAscendingOrDescendingLadder() && me->GetLocomotionInterface()->IsOnGround() )
	{
		float flDesiredDist = GetDesiredDangerMinSeparationRange( me );
		if( me->IsEscortingHumanPlayers() )
		{
			flDesiredDist = me->GetEscortRange();
		}
		if ( me->IsDistanceBetweenLessThan( them, flDesiredDist ) && team.GetTimeSinceAnyFriendVisible() < 0.5f )
		{
			// we're near them now
			if( !me->IsEscortingHumanPlayers() )
			{
				// We're running Regroup often in this mode. Don't talk about it.
				CFmtStr modifiers( "TimeToReunite:%f", m_durationTimer.GetElapsedTime() );
				me->SpeakIfAllowed( "SurvivorBotHasRegroupedWithTeam", SPEECH_PRIORITY_NORMAL, modifiers );
			}

			return Done( "Near our team again" );
		}
	}

	// chase them down
	SurvivorBotPathCost cost( me );
	m_path.Update( me, them, cost );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsRegroup::OnStuck( SurvivorBot *me )
{
	// we're stuck - warp us to our goal
	me->ResolveStuckSituation( &m_path );

	return TryToSustain( RESULT_TRY );
}


//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
/**
 * Move into position to provide cover for friend who is all alone
 */
SurvivorLegsCoverOrphan::SurvivorLegsCoverOrphan( CTerrorPlayer *orphan )
{
	m_orphan = orphan;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsCoverOrphan::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_path.SetMinLookAheadDistance( SurvivorBotPathLookAheadRange.GetFloat() );
	m_durationTimer.Start();

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsCoverOrphan::Update( SurvivorBot *me, float interval )
{
	if ( m_orphan.Get() == NULL )
	{
		return Done( "Orphan is gone" );
	}

	if ( !m_orphan->IsAlive() )
	{
		CFmtStr modifiers( "Subject:%s,TimeToReunite:%f", SurvivorCharacterName( m_orphan->GetCharacter() ), m_durationTimer.GetElapsedTime() );
		me->SpeakIfAllowed( "SurvivorBotOrphanedFriendDiedBeforeReunite", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "Orphan is dead" );
	}
	
	if ( !me->GetLocomotionInterface()->IsScrambling() && m_orphan->GetOrphanDuration() < 0.5f && me->IsAbleToCoverFriend( m_orphan ) )
	{
		CFmtStr modifiers( "Subject:%s,TimeToReunite:%f", SurvivorCharacterName( m_orphan->GetCharacter() ), m_durationTimer.GetElapsedTime() );
		me->SpeakIfAllowed( "SurvivorBotReunitedWithOrphanedFriend", SPEECH_PRIORITY_NORMAL, modifiers );

		me->GetBodyInterface()->AimHeadTowards( m_orphan, IBody::INTERESTING, 1.0f, NULL, "Looking at orphan I've just reunited with" );

		return Done( "Reunited with orphaned friend" );
	}

	if ( m_orphan->GetOrphanDuration() < 0.1f )
	{
		return Done( "The orphan is no longer an orphan" );
	}

	if ( !me->IsReachable( m_orphan ) )
	{
		CFmtStr modifiers( "Subject:%s,TimeToReunite:%f", SurvivorCharacterName( m_orphan->GetCharacter() ), m_durationTimer.GetElapsedTime() );
		me->SpeakIfAllowed( "SurvivorBotOrphanedFriendBecameUnreachable", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "The orphan is no longer reachable" );
	}

	// chase them down
	SurvivorBotPathCost cost( me );
	m_path.Update( me, m_orphan, cost );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsCoverOrphan::OnStuck( SurvivorBot *me )
{
	// we're stuck - warp us to our goal
	me->ResolveStuckSituation( &m_path );

	return TryToSustain( RESULT_TRY );
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsCoverOrphan::OnMoveToFailure( SurvivorBot *me, const Path *path, MoveToFailureType reason )
{
	return TryDone( RESULT_CRITICAL, "Unreachable" );
}



//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
/**
 * Move to help friend who is in combat
 */
SurvivorLegsCoverFriendInCombat::SurvivorLegsCoverFriendInCombat( CTerrorPlayer *buddy )
{
	m_buddy = buddy;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsCoverFriendInCombat::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_path.SetMinLookAheadDistance( SurvivorBotPathLookAheadRange.GetFloat() );

// 	if ( m_buddy.Get() != NULL )
// 	{
// 		CFmtStr modifiers( "Subject:%s", SurvivorCharacterName( m_buddy->GetCharacter() ) );
// 		me->SpeakIfAllowed( "SurvivorBotMovingToSupportFriend", SPEECH_PRIORITY_NORMAL, modifiers );
// 	}

	m_durationTimer.Start();

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsCoverFriendInCombat::Update( SurvivorBot *me, float interval )
{
	if ( m_buddy.Get() == NULL )
	{
		return Done( "Friend is gone" );
	}

	if ( !m_buddy->IsAlive() )
	{
		CFmtStr modifiers( "Subject:%s,TimeToReunite:%f", SurvivorCharacterName( m_buddy->GetCharacter() ), m_durationTimer.GetElapsedTime() );
		me->SpeakIfAllowed( "SurvivorBotFriendDiedBeforeSupportArrived", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "Friend is dead" );
	}

	if ( !m_buddy->IsInCombat( true ) )
	{
		return Done( "Friend is no longer in combat" );
	}

	if ( !me->IsReachable( m_buddy ) )
	{
		CFmtStr modifiers( "Subject:%s,TimeToReunite:%f", SurvivorCharacterName( m_buddy->GetCharacter() ), m_durationTimer.GetElapsedTime() );
		me->SpeakIfAllowed( "SurvivorBotCantSupportUnreachableFriend", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "Friend is not reachable" );
	}
	
	if ( !me->GetLocomotionInterface()->IsScrambling() && me->IsAbleToCoverFriend( m_buddy ) )
	{
// 		CFmtStr modifiers( "Subject:%s,TimeToReunite:%f", SurvivorCharacterName( m_buddy->GetCharacter() ), m_durationTimer.GetElapsedTime() );
// 		me->SpeakIfAllowed( "SurvivorBotSupportHasArrived", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "In position to assist friend in combat" );
	}

	const float veryCloseRange = 75.0f;
	if ( me->IsRangeGreaterThan( m_buddy, veryCloseRange ) )
	{
		// chase them down
		SurvivorBotPathCost cost( me );
		m_path.Update( me, m_buddy, cost );
	}
	else
	{
		// we're very close to our friend but can't see any threats (or we'd be able to cover him)
		// aim head in same direction as our friend who is in combat, so we can see his threats
		Vector buddyView;
		m_buddy->EyeVectors( &buddyView );

		me->GetBodyInterface()->AimHeadTowards( m_buddy->EyePosition() + 1000.0f * buddyView, IBody::INTERESTING, 0.5f, NULL, "Supporting friend in combat" );
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsCoverFriendInCombat::OnStuck( SurvivorBot *me )
{
	// we're stuck - warp us to our goal
	me->ResolveStuckSituation( &m_path );

	return TryToSustain( RESULT_TRY );
}


//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
/**
 * Move to a vantage point where we can see the given actor
 */
SurvivorLegsMoveToVantagePoint::SurvivorLegsMoveToVantagePoint( CBaseCombatCharacter *subject )
{
	m_subject = subject;
}


//-----------------------------------------------------------------------------------------------------------------
bool SurvivorLegsMoveToVantagePoint::UpdatePath( SurvivorBot *me )
{
	if ( !m_repathTimer.IsElapsed() || me->GetLocomotionInterface()->IsScrambling() )
	{
		return true;
	}

	m_repathTimer.Start( RandomFloat( 0.3f, 0.5f ) );


	// find closest area where we can see the subject
	const float maxRangeToTank = 1000.0f;
	TerrorNavArea *vantageArea = TheDirector->GetTacticalServices()->FindClosestVantagePoint( me, (TerrorNavArea *)m_subject->GetLastKnownArea(), maxRangeToTank );

	if ( vantageArea )
	{
		SurvivorBotPathCost cost( me );

		if ( vantageArea == me->GetLastKnownArea() )
		{
			if ( !me->GetVisionInterface()->IsAbleToSee( m_subject, IVision::DISREGARD_FOV ) )
			{
				// I'm already in the vantage area, but can't see my subject
				// Just move directly towards him.
				return m_path.Compute( me, m_subject->GetAbsOrigin(), cost );
			}
		}

		return m_path.Compute( me, vantageArea->GetCorner( (NavCornerType)RandomInt( 0, NUM_CORNERS-1 ) ), cost );
	}

	m_path.Invalidate();

	return false;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsMoveToVantagePoint::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_path.SetMinLookAheadDistance( SurvivorBotPathLookAheadRange.GetFloat() );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsMoveToVantagePoint::Update( SurvivorBot *me, float interval )
{
	if ( m_subject.Get() == NULL || !m_subject->IsAlive() )
	{
		return Done( "Subject is dead or gone" );
	}

	if ( me->GetVisionInterface()->IsAbleToSee( m_subject, IVision::DISREGARD_FOV ) )
	{
		return Done( "Our subject is visible from here" );
	}

	// maintain a path that gets us in sight of the subject quickly
	if ( UpdatePath( me ) == false )
	{
		return Done( "I can't reach any vantage point" );
	}

	// move to the vantage point
	m_path.Update( me );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsMoveToVantagePoint::OnStuck( SurvivorBot *me )
{
	// we're stuck - warp us to our goal
	me->ResolveStuckSituation( &m_path );

	return TryToSustain( RESULT_TRY );
}


//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsApproachElevator::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsApproachElevator::Update( SurvivorBot *me, float interval )
{
	const SurvivorTeamSituation &team = me->GetTeamSituation();

	// if leader is on an elevator, keep moving until we are, too
	if ( team.m_leader == NULL )
	{
		return Done( "No leader" );
	}

	CBaseEntity *pLeaderPlatform = team.m_leader->GetMovingPlatform();
	if ( !pLeaderPlatform )
	{
		return Done( "Leader not on an elevator" );
	}

	CBaseEntity *pMyPlatform = me->GetMovingPlatform();
	if ( pMyPlatform == pLeaderPlatform )
	{
		return Done( "I'm on the elevator with the team leader" );
	}

	// approach leader who is on the elevator
	SurvivorBotPathCost cost( me );
	m_path.Update( me, team.m_leader, cost );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsApproachElevator::OnStuck( SurvivorBot *me )
{
	// we're stuck - warp us to our goal
	me->ResolveStuckSituation( &m_path );

	return TryToSustain( RESULT_TRY );
}


//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
SurvivorLegsStayClose::SurvivorLegsStayClose( void )
{
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorAction *SurvivorLegsStayClose::InitialContainedAction( SurvivorBot *me )
{
	// We don't do this anymore. We leave it to the human players to initiate all
	// forward movement. We do support playing against an all-bot survivor team(sjb June2010)
	if( TheDirector->IsAllBotSurvivorTeam() )
	{
		return new SurvivorLegsMoveOn;
	}

	return new SurvivorLegsWait;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsStayClose::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_checkpointTimer.Invalidate();
	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsStayClose::Update( SurvivorBot *me, float interval )
{
	if ( me->IsProgressBarActive() )
	{
		// we are healing or reviving - hold still
		return Continue();
	}

	const SurvivorTeamSituation &team = me->GetTeamSituation();

	// if anyone is close to the next checkpoint - RUN in there
	if ( team.IsAnyTeammateNearCheckpoint() )
	{
		// get into the checkpoint!
		return ChangeTo( new SurvivorLegsMoveOn );
	}

	// stay away from active pipe bombs!
	if ( TheDirector->IsActivePipeBombInPlay() )
	{
		CBaseEntity *bomb = TheDirector->GetClosestActivePipeBomb( me->GetAbsOrigin() );

		if( bomb != NULL )
		{
			const float safeRange = 1.5f * me->GetAvoidRange( bomb );
			if ( !me->IsDistanceBetweenGreaterThan( bomb, safeRange ) )
			{
				return SuspendFor( new SurvivorLegsRetreat( bomb ), "Retreating from nearby pipe bomb!" );
			}
		}
	}

	if ( TheDirector->IsFinale() && TheDirector->GetScriptedEventManager()->IsBattlefieldWon() )
	{
		// move to where the escape vehicle will arrive
		if( me->IsAllowedToMoveToRescueVehicle() )
		{
			return ChangeTo( new SurvivorLegsMeetRescueVehicleArrival, "Moving to meet the incoming rescue vehicle" );
		}
	}

	if ( TheDirector->IsFinale() && TheDirector->IsFinaleVehicleReady() )
	{
		// get to the chopper/boat/airplane/APC/etc
		if( me->IsAllowedToMoveToRescueVehicle() )
		{
			return ChangeTo( new SurvivorLegsEnterRescueVehicle, "The rescue vehicle is here!!!" );
		}
	}

	const RecognizedActor *threat = me->GetIntentionInterface()->GetThreat();

	// if leader is on an elevator, get on it, too
	if ( team.m_leader )
	{
		CBaseEntity *pLeaderPlatform = team.m_leader->GetMovingPlatform();
		if ( pLeaderPlatform )
		{
			CBaseEntity *pMyPlatform = me->GetMovingPlatform();
			if ( pMyPlatform != pLeaderPlatform )
			{
				return SuspendFor( new SurvivorLegsApproachElevator, "Joining team leader on a platform" );
			}
		}
	}

	if ( threat && threat->GetActor() && threat->GetActor()->IsAlive() )
	{
		// if a Tank is active, move to keep him in our sights
// 		if ( TheDirector->IsTankInPlay() && m_checkVantageInterval.IsElapsed() )
// 		{
// 			if ( threat->GetActor()->IsA( ZOMBIE_TANK ) && threat->WasEverVisible() && !threat->IsVisible() )
// 			{
// 				m_checkVantageInterval.Start( 3.0f );
// 				return SuspendFor( new SurvivorLegsMoveToVantagePoint( threat->GetActor() ), "Lost sight of the Tank - moving to where we can see him" );
// 			}
// 		}

		// walk around calm witches, but try to run past wandering ones.
		if ( threat->GetActor()->IsA( ZOMBIE_WITCH ) && threat->IsHiddenLessThan( 3.0f ) )
		{
			if ( !threat->GetActor()->MyNextBotPointer()->GetBodyInterface()->IsArousal( IBody::INTENSE ) )
			{
				bool bIsWanderingWitch = IsTimeOfDayBetween( TIME_MORNING, TIME_DUSK );

				if( !bIsWanderingWitch )
				{
					// walk quietly!
					me->PressWalkButton();
				}
			}
		}

		// check if we need to retreat from a nearby threat
		if ( me->GetIntentionInterface()->IsImmediatelyDangerousTo( me, threat->GetActor() ) && 
			 threat->IsVisible() && 
			 me->IsDistanceBetweenLessThan( threat->GetActor(), me->GetAvoidRange( threat->GetActor() ) ) )
		{
			// do not retreat from common zombies if we're trying to rush to the exit	
			if ( !threat->GetActor()->IsA( ZOMBIE_NORMAL ) || ( !team.IsAnyTeammateNearCheckpoint() && !TheDirector->IsFinaleVehicleReady() ) )
			{
				// retreat
				return SuspendFor( new SurvivorLegsRetreat( threat->GetActor() ), "Retreating from dangerous threat!" );
			}
		}
	}

	if ( false && me->IsDebugging( NEXTBOT_PATH ) )
	{
		for( int i=0; i<team.m_friendCount; ++i )
		{
			const Path *path = team.GetPathToFriend( team.m_friend[i] );
			if ( path )
			{
				path->Draw();
			}
		}
	}

	if( !me->GetLocomotionInterface()->IsAttemptingToMove() )
	{
		if ( team.m_closestHuman && team.m_closeHumanRange > GetDesiredDangerMinSeparationRange( me ) && me->IsReachable( team.m_closestHuman ) )
		{
			return SuspendFor( new SurvivorLegsRegroup( team.m_closestHuman ), "I'm too far away from the closest human survivor" );
		}

		if ( !CTerrorGameRules::IsScavengeMode() )
		{
			// Move to help a human in combat if I'm not in combat and they are not very, very close already.
			if ( me->IsAvailable() && team.m_closestHuman && team.m_closeHumanRange > 36.0f && team.m_closestHuman->IsInCombat() && !me->IsInCombat() )
			{
				if ( !team.IsAnyTeammateNearCheckpoint() && !TheDirector->IsFinaleVehicleReady() )
				{
					if ( me->IsReachable( team.m_closestHuman ) )
					{
						// Move to assist a human in combat!
						return SuspendFor( new SurvivorLegsCoverFriendInCombat( team.m_closestHuman ), "Moving to assist human in combat" );
					}
				}
			}
		}
	}

	if ( SurvivorBotDebugTeamMovement.GetBool() )
	{
		if ( me->GetLocomotionInterface()->IsStuck() )
		{
			NDebugOverlay::Circle( me->GetPosition(), 10.0f, 255, 0, 0, 255, true, 0.1f );
		}
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLegsStayClose::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsStayClose::OnStuck( SurvivorBot *me )
{
// 	if ( mover->GetStuckDuration() > 3.0f )
// 	{
// 		Vector justAhead = mover->GetFeet() + 10.0f * RandomVector( -1.0f, 1.0f ); // mover->GetMotionVector();
// 		return TrySuspendFor( new BehaviorBackUp< SurvivorBot >( justAhead ), RESULT_CRITICAL, "Backing up because I'm stuck" );
// 	}


	return TryContinue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsStayClose::OnNavAreaChanged( SurvivorBot *me, CNavArea *newArea, CNavArea *oldArea )
{
	TerrorNavArea *area = (TerrorNavArea *)newArea;

	if ( area )
	{
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_PLAYER_START | TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			// in a checkpoint
			if ( !m_checkpointTimer.HasStarted() )
			{
				m_checkpointTimer.Start();

				if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
				{
					DevMsg( "%3.2f: %s entered a checkpoint\n", gpGlobals->curtime, me->GetDebugIdentifier() );
				}
			}
		}
		else
		{
			if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) && m_checkpointTimer.HasStarted() )
			{
				DevMsg( "%3.2f: %s left a checkpoint\n", gpGlobals->curtime, me->GetDebugIdentifier() );
			}

			m_checkpointTimer.Invalidate();
		}
	}

	return TryContinue();
}

//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsStayClose::OnCommandRetreat( SurvivorBot *me, CBaseEntity *threat, float range )
{
	return TrySuspendFor( new SurvivorLegsRetreat( threat ), RESULT_CRITICAL, "Retreating from threat" );		
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLegsStayClose::OnCommandPause( SurvivorBot *me, float duration )
{
	return TrySuspendFor( new SurvivorLegsWait, RESULT_CRITICAL, "Standing still..." );
}



