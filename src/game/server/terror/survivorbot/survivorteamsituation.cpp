// SurvivorTeamSituation.cpp
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "zoneswitches.h"

#include "terrorplayer.h"
#include "survivorbot.h"
#include "l4d_gamestats.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar SurvivorBotNeighborRange( "sb_neighbor_range", "300", FCVAR_CHEAT, "How close a friend needs to be to feel safe" );
ConVar SurvivorBotDebugBuddy( "sb_debug_buddy", "0", FCVAR_CHEAT );
ConVar SurvivorBotMinOrphanTimeToCover( "sb_min_orphan_time_to_cover", "1", FCVAR_CHEAT );

//----------------------------------------------------------------------------------------------------------
SurvivorTeamSituation::SurvivorTeamSituation( SurvivorBot *me )
{
	m_me = me;
	Reset();
}


//----------------------------------------------------------------------------------------------------------
void SurvivorTeamSituation::Reset( void )
{
	m_pathCount = 0;
	m_visCount = 0;
	m_coverageCount = 0;
	m_orphan = NULL;

	// clear everything else
	OnBeginIteration();
}


//----------------------------------------------------------------------------------------------------------
/**
 * Invoked once before iteration begins
 */
void SurvivorTeamSituation::OnBeginIteration( void )
{
	m_down = NULL;
	m_downHealth = FLT_MAX;
	m_downHuman = NULL;
	m_downHumanHealth = FLT_MAX;

	m_mostInjured = NULL;
	m_mostInjuredHealth = 200.0f;

	m_mostInjuredHuman = NULL;
	m_mostInjuredHumanHealth = 200.0f;

	m_closest = NULL;
	m_closeRange = FLT_MAX;

	m_closestHuman = NULL;
	m_closeHumanRange = FLT_MAX;

	m_closestInCombat = NULL;
	m_closeInCombatRange = FLT_MAX;

	m_closestVisible = NULL;
	m_closestVisibleRange = FLT_MAX;

	m_farthest = NULL;
	m_farRange = -1.0f;

	m_leader = NULL;
	m_leaderHuman = NULL;
	m_leaderHumanFlow = -1.0f;
	m_leaderBot = NULL;
	m_leaderBotFlow = -1.0f;

	m_rearGuard = NULL;
	m_rearFlow = FLT_MAX;

	m_rearGuardHuman = NULL;
	m_rearHumanFlow = FLT_MAX;

	m_closestAheadOfMe = NULL;
	m_closestAheadOfMeFlow = FLT_MAX;

	m_closestBehindMe = NULL;
	m_closestBehindMeFlow = FLT_MAX;

	m_friendCount = 0;
	m_coverageCount = 0;

	m_tongueVictim = NULL;
	m_pounceVictim = NULL;
	m_pummelVictim = NULL;
	m_jockeyVictim = NULL;

	m_nNumMeleeWeapons = 0;
}


//----------------------------------------------------------------------------------------------------------
bool SurvivorTeamSituation::operator() ( CTerrorPlayer *survivor )
{
	int iMyTeam = m_me->GetTeamNumber();

	Assert( IsASurvivorTeam( iMyTeam ) );

	if ( !survivor->IsAlive() || 
		 survivor->GetTeamNumber() != iMyTeam ||
		 survivor->GetLastKnownArea() == NULL )
	{
		return true;
	}

	// track who is being pulled by the Smoker
	if ( survivor->IsTongueVictim() )
	{
		m_tongueVictim = survivor;
	}

	// track who is being Pounced by a Hunter
	if ( survivor->IsPounceVictim() )
	{
		m_pounceVictim = survivor;
	}

	if ( survivor->IsPummelVictim() )
	{
		m_pummelVictim = survivor;
	}

	if ( survivor->IsJockeyVictim() )
	{
		m_jockeyVictim = survivor;
	}

	// track when the team is shooting at something
	if ( survivor->IsFiringWeapon() )
	{
		const float firingTime = 3.0f;
		m_teamFiringWeaponTimer.Start( firingTime );
	}

	bool bComputedReachability = false;
	bool bIsReachable = false;

	// track the most injured survivor
	if ( !survivor->IsIncapacitated() && survivor->GetHealth() + survivor->GetHealthBuffer() < m_mostInjuredHealth )
	{
		bIsReachable = m_me->IsReachable( survivor );
		if ( bIsReachable )
		{
			m_mostInjured = survivor;
			m_mostInjuredHealth = survivor->GetHealth() + survivor->GetHealthBuffer();
		}
	}

	// track the most injured HUMAN survivor		
	if ( !survivor->IsIncapacitated() && !survivor->IsFakeClient() && survivor->GetHealth() + survivor->GetHealthBuffer() < m_mostInjuredHumanHealth )
	{
		if ( !bComputedReachability )
		{
			bIsReachable = m_me->IsReachable( survivor );
			bComputedReachability = true;
		}
		if ( bIsReachable )
		{
			m_mostInjuredHuman = survivor;
			m_mostInjuredHumanHealth = survivor->GetHealth() + survivor->GetHealthBuffer();
		}
	}

	// track "leader" - highest flow
	float flow = survivor->GetFlowDistance();
	if ( flow <= 0.0f )
	{
		flow = 1.0f;
	}

	// break ties
	flow += survivor->GetCharacter();

	if ( survivor->IsFakeClient() )
	{
		if ( flow > m_leaderBotFlow )
		{
			m_leaderBot = survivor;
			m_leaderBotFlow = flow;
		}
	}
	else if ( flow > m_leaderHumanFlow )
	{
		m_leaderHuman = survivor;
		m_leaderHumanFlow = flow;
	}
	

	if ( survivor->GetFlowDistance() < m_rearFlow )
	{
		m_rearGuard = survivor;
		m_rearFlow = survivor->GetFlowDistance();

		if ( !survivor->IsFakeClient() )
		{
			m_rearGuardHuman = survivor;
			m_rearHumanFlow = survivor->GetFlowDistance();
		}
	}

	if ( survivor->GetFlowDistance() > m_me->GetFlowDistance() )
	{
		if ( survivor->GetFlowDistance() < m_closestAheadOfMeFlow )
		{
			m_closestAheadOfMe = survivor;
			m_closestAheadOfMeFlow = survivor->GetFlowDistance();
		}
	}
	else
	{
		if ( survivor->GetFlowDistance() < m_closestBehindMeFlow )
		{
			m_closestBehindMe = survivor;
			m_closestBehindMeFlow = survivor->GetFlowDistance();
		}
	}

	// Keep track of the number of survivors carrying melee weapons.
	if( survivor->OwnsWeaponOfType( WEAPONTYPE_MELEE ) )
	{
		m_nNumMeleeWeapons++;
	}

	// the rest of these values do not apply to myself
	if ( m_me->IsSelf( survivor ) )
	{
		return true;
	}

	// track incapacitated friends, giving preference to those with lower health or who are being attacked
	if ( survivor->IsIncapacitatedRevivable() && !survivor->IsBeingRevived() )
	{
		if ( !bComputedReachability )
		{
			bIsReachable = m_me->IsReachable( survivor );
			bComputedReachability = true;
		}
		if ( bIsReachable )
		{
			// if downed survivor is under attack, prefer them by scaling their health
			float effectiveHealth = ( ( survivor->GetTimeSinceAttackedByEnemy() < 3.0f ) ? 0.1f : 1.0f ) * survivor->GetHealth();

			if ( effectiveHealth < m_downHealth )
			{
				m_down = survivor;
				m_downHealth = effectiveHealth;
			}

			if ( !survivor->IsFakeClient() )
			{
				if ( effectiveHealth < m_downHumanHealth )
				{
					m_downHuman = survivor;
					m_downHumanHealth = effectiveHealth;
				}
			}
		}
		else
		{
			Vector vecMePos = m_me->GetAbsOrigin();
			Vector vecSurvivorPos = survivor->GetAbsOrigin();
			if ( g_ZoneServer.ShowMessage( 23 ) )
				Msg("SURVIVORBOT (%s, [%f %f %f]) will not help incap (%s,[%f %f %f]): UNREACHABLE via NAV\n",
					m_me->GetDebugName(), vecMePos.x, vecMePos.y, vecMePos.z, survivor->GetDebugName(), vecSurvivorPos.x, vecSurvivorPos.y, vecSurvivorPos.z );

			CL4D_GameStats.SurvivorBotNotHelpIncap( m_me, survivor );
		}
	}

	// track position of friends
	//const Path *path = GetPathToFriend( survivor );

	// causing lots of race conditions - just use euclidean distance
	//float range = path ? path->GetLength() : m_me->GetDistanceBetween( survivor );

	Vector to = survivor->GetAbsOrigin() - m_me->GetAbsOrigin();
	float range = to.NormalizeInPlace();

	if ( range < m_closeRange )
	{
		m_closest = survivor;
		m_closeRange = range;
	}

	// track closest human
	if ( !survivor->IsFakeClient() )
	{
		if ( range < m_closeHumanRange )
		{
			m_closestHuman = survivor;
			m_closeHumanRange = range;
		}
	}

	if ( range < m_closeInCombatRange )
	{
		const float combatTime = 2.0f;
		if ( survivor->GetTimeSinceLastFiredWeapon() < combatTime || survivor->GetTimeSinceAttackedByEnemy() < combatTime )
		{
			m_closestInCombat = survivor;
			m_closeInCombatRange = range;
		}
	}

	// track visibility of friends
	bool isVisible = m_me->GetVisionInterface()->IsAbleToSee( survivor, IVision::DISREGARD_FOV );

	if ( isVisible )
	{
		MarkFriendAsVisible( survivor );
	}

	if ( range < m_closestVisibleRange && isVisible )
	{
		m_closestVisible = survivor;
		m_closestVisibleRange = range;
	}

	// keep track of the number of friends close enough to keep me safe
	if ( range < SurvivorBotNeighborRange.GetFloat() && isVisible )
	{
		++m_coverageCount;
	}

	if ( range > m_farRange )
	{
		m_farthest = survivor;
		m_farRange = range;
	}

	// keep a set of friends for easy access
	if ( m_friendCount < NUM_SURVIVOR_CHARACTERS-1 )
	{
		m_friend[ m_friendCount ] = survivor;
		m_friendRange[ m_friendCount ] = range;
		m_friendTo[ m_friendCount ] = to;
		++m_friendCount;
	}

	return true;
}


//----------------------------------------------------------------------------------------------------------
void SurvivorTeamSituation::FindOrphan( void )
{
	if ( !m_orphanTimer.IsElapsed() )
	{
		return;
	}

	m_orphanTimer.Start( RandomFloat( 1.0f, 2.0f ) );

	// find the closest "orphan" friend that I am closer to than anyone else
	m_orphan = NULL;
	float orphanRange = FLT_MAX;
	SurvivorBotPathCost cost( m_me, SurvivorBotPathCost::IS_REACHABILITY_TEST );

	for( int i=0; i<m_friendCount; ++i )
	{
		CTerrorPlayer *orphan = m_friend[i];

		if ( orphan->GetOrphanDuration() > SurvivorBotMinOrphanTimeToCover.GetFloat() )
		{
			// found an orphan - who is closest?

			const Path *pathToOrphan = GetPathToFriend( orphan );
			if ( pathToOrphan == NULL )
			{
				// orphan unreachable to me
				continue;
			}

			// break ties in the even we are in the same nav area
			float myDistance = pathToOrphan->GetLength() + m_me->GetCharacter();
			if ( myDistance > orphanRange )
			{
				// we already know of a closer orphan we are responsible for
				continue;
			}

			// compare other friends travel distance to mine
			int j;
			for( j=0; j<m_friendCount; ++j )
			{
				if ( i == j )
				{
					// skip orphan himself
					continue;
				}

				CTerrorPlayer *them = m_friend[j];

				const float maxOrphanTravelDistance = 2000.0f;
				float distance = NavAreaTravelDistance( them->GetLastKnownArea(), orphan->GetLastKnownArea(), cost, maxOrphanTravelDistance );
				if ( distance < 0.0f )
				{
					// orphan unreachable/too far for this friend to deal with
					continue;
				}

				// break ties in the even we are in the same nav area
				distance += them->GetCharacter();

				if ( distance < myDistance )
				{
					// someone else is closer than me, they "own" this orphan
					return;
				}
			}

			// we are the closest to this orphan
			m_orphan = orphan;
			orphanRange = myDistance;
		}
	}
}


//----------------------------------------------------------------------------------------------------------
// invoked once after iteration is complete whether successful or not
void SurvivorTeamSituation::OnEndIteration( bool allElementsIterated )
{
	if ( m_leaderHuman )	
	{
		if ( m_leaderBot )
		{
			m_leader = ( m_leaderHumanFlow >= m_leaderBotFlow ) ? m_leaderHuman : m_leaderBot;
		}
		else
		{
			m_leader = m_leaderHuman;
		}
	}
	else if ( m_leaderBot )
	{
		m_leader = m_leaderBot;
	}
	else
	{
		m_leader = m_me;
	}

	FindOrphan();

	if ( SurvivorBotDebugBuddy.GetBool() && m_orphan != NULL )
	{
		NDebugOverlay::HorzArrow( m_me->GetAbsOrigin(), m_orphan->GetAbsOrigin(), 5.0f, 255, 255, 0, 255, true, 0.2f );
	}
}


//----------------------------------------------------------------------------------------------------------
const Path *SurvivorTeamSituation::GetPathToFriend( CTerrorPlayer *buddy ) const
{
	VPROF_BUDGET( "SurvivorTeamSituation::GetPathToFriend", "NextBot" );

	if ( buddy && buddy->IsAlive() && m_me->IsReachable( buddy ) )
	{
		SurvivorBotPathCost cost( m_me );
		const float maxPathLength = 1500.0f;
		const float repathInterval = 1.0f;
		const float maxError = 100.0f;

		for( int i=0; i<m_pathCount; ++i )
		{
			CBaseCombatCharacter *who = m_pathToFriend[i].GetSubject();

			if ( who && who->entindex() == buddy->entindex() )
			{
				// found existing path to buddy
				if ( m_pathToFriend[i].GetAge() > repathInterval && 
					 ( m_pathToFriend[i].GetEndPosition() - who->GetAbsOrigin() ).IsLengthGreaterThan( maxError ) )
				{
					m_pathToFriend[i].Compute( m_me, who, cost, maxPathLength );
				}

				return &m_pathToFriend[i];
			}
		}

		// no path to this buddy yet - build one
		if ( m_pathCount < NUM_SURVIVOR_CHARACTERS-1 )
		{
			m_pathToFriend[ m_pathCount ].Compute( m_me, buddy, cost, maxPathLength );
			return &m_pathToFriend[ m_pathCount++ ];
		}
	}

	return NULL;
}


//----------------------------------------------------------------------------------------------------------
bool SurvivorTeamSituation::IsFriendVisible( CTerrorPlayer *buddy ) const
{
	const FriendVisibilityInfo *info = GetFriendVisibilityInfo( buddy );
	return ( info && info->m_hiddenInterval.GetElapsedTime() < 0.01f );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Is friend hidden and has been for at least the given duration
 */
bool SurvivorTeamSituation::IsFriendHidden( CTerrorPlayer *buddy, float minHiddenDuration ) const
{
	const FriendVisibilityInfo *info = GetFriendVisibilityInfo( buddy );
	return ( !info || info->m_hiddenInterval.GetElapsedTime() >= minHiddenDuration );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return seconds that was have not had line of sight to this friend
 */
float SurvivorTeamSituation::GetTimeSinceFriendVisible( CTerrorPlayer *buddy ) const
{
	const FriendVisibilityInfo *info = GetFriendVisibilityInfo( buddy );
	return info ? info->m_hiddenInterval.GetElapsedTime() : 9999999.9f;
}


//----------------------------------------------------------------------------------------------------------
/**
 * How long has it been since we've had line of sight to any friend
 */
float SurvivorTeamSituation::GetTimeSinceAnyFriendVisible( void ) const
{
	float minTime = 999999999.9f;

	for( int i=0; i<m_visCount; ++i )
	{
		if ( m_vis[i].m_friend != NULL && m_vis[i].m_hiddenInterval.GetElapsedTime() < minTime )
		{
			minTime = m_vis[i].m_hiddenInterval.GetElapsedTime();
		}
	}

	return minTime;
}


//----------------------------------------------------------------------------------------------------------
void SurvivorTeamSituation::MarkFriendAsVisible( CTerrorPlayer *buddy )
{
	if ( buddy == NULL )
	{
		return;
	}


	int i;

	for( i=0; i<m_visCount; ++i )
	{
		if ( m_vis[i].m_friend != NULL && m_vis[i].m_friend->entindex() == buddy->entindex() )
		{
			// existing friend - restart timer
			m_vis[i].m_hiddenInterval.Start();
			return;
		}
	}

	if ( m_visCount < NUM_SURVIVOR_CHARACTERS-1 )
	{
		// append new friend
		m_vis[ m_visCount ].m_friend = buddy;
		m_vis[ m_visCount ].m_hiddenInterval.Start();
		++m_visCount;
		return;
	}

	// replace expired friend
	for( i=0; i<m_visCount; ++i )
	{
		if ( m_vis[i].m_friend == NULL || m_vis[i].m_friend->GetTeamNumber() != m_me->GetTeamNumber() )
		{
			// take over this slot
			m_vis[i].m_friend = buddy;
			m_vis[i].m_hiddenInterval.Start();
		}
	}
}


//----------------------------------------------------------------------------------------------------------
const SurvivorTeamSituation::FriendVisibilityInfo *SurvivorTeamSituation::GetFriendVisibilityInfo( CTerrorPlayer *buddy ) const
{
	if ( buddy == NULL )
	{
		return NULL;
	}

	for( int i=0; i<m_visCount; ++i )
	{
		if ( m_vis[i].m_friend != NULL && m_vis[i].m_friend->entindex() == buddy->entindex() )
		{
			return &m_vis[i];
		}
	}

	return NULL;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return teammate closest to the given object
 * TODO: Check actual reachability.
 */
CTerrorPlayer *SurvivorTeamSituation::GetFriendClosestTo( CBaseEntity *object, CloseFriendType type ) const
{
	if ( object == NULL )
	{
		return NULL;
	}

	const float maxDistanceToArea = 200.0f;
	CNavArea *objectArea = TheNavMesh->GetNearestNavArea( object->WorldSpaceCenter(), true, maxDistanceToArea, true );

	float closeRangeSq = 999999.9f;
	CTerrorPlayer *close = NULL;

	for( int i=0; i<m_friendCount; ++i )
	{
		if ( ( type & ABLE_TO_MOVE ) && !m_friend[i]->IsAbleToMove() )
		{
			// this friend can't move to help me
			continue;
		}

		if ( ( type & VISIBLE ) && m_vis[i].m_hiddenInterval.IsGreaterThen( 0.1f ) )
		{
			// I don't have a clear line of sight to this friend
			continue;
		}

		float rangeSq = ( m_friend[i]->WorldSpaceCenter() - object->WorldSpaceCenter() ).LengthSqr();
		if ( rangeSq < closeRangeSq )
		{
			if ( objectArea && m_me->IsReachable( m_friend[i]->GetLastKnownArea(), objectArea ) )
			{
				closeRangeSq = rangeSq;
				close = m_friend[i];
			}
		}
	}

	// check myself
	if ( !( type & ABLE_TO_MOVE ) || m_me->IsAbleToMove() )
	{
		// I can move
		if ( !( type & VISIBLE ) || m_me->IsAbleToSee( object, CBaseCombatCharacter::DISREGARD_FOV ) )
		{
			// I can see the object
			float rangeSq = ( m_me->WorldSpaceCenter() - object->WorldSpaceCenter() ).LengthSqr();
			if ( rangeSq < closeRangeSq )
			{
				if ( m_me->IsReachable( object ) )
				{
					// I'm closest
					return m_me;
				}
			}
		}
	}

	return close;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return distance between us and this friend
 */
float SurvivorTeamSituation::GetDistanceToFriend( CTerrorPlayer *teammate ) const
{
	for( int i=0; i<m_friendCount; ++i )
	{
		if ( m_friend[i] == teammate )
		{
			return m_friendRange[i];
		}
	}

	return 99999999.9f;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if all living Survivors are bots
 */
bool SurvivorTeamSituation::IsSurvivingTeamAllBots( void ) const
{
	for( int i=0; i<m_friendCount; ++i )
	{
		if ( m_friend[i]->IsAlive() && !m_friend[i]->IsBot() )
		{
			return false;
		}
	}

	return true;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return a random friend who is visible to us
 */
CTerrorPlayer *SurvivorTeamSituation::GetRandomVisibleFriend( void ) const
{
	for( int retryCount=0; retryCount<4; ++retryCount )
	{
		int which = RandomInt( 0, m_visCount-1 );

		const float minTime = 0.5f;
		if ( m_vis[ which ].m_friend != NULL && m_vis[ which ].m_hiddenInterval.GetElapsedTime() < minTime )
		{
			return m_vis[ which ].m_friend;
		}
	}
	
	return NULL;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if anyone on the team is near the checkpoint
 */
bool SurvivorTeamSituation::IsAnyTeammateNearCheckpoint( void ) const
{
	if ( m_me->IsNearCheckpoint() )
	{
		return true;
	}

	const Checkpoint *checkpoint = TheTerrorNavMesh()->GetLastCheckpoint();
	if ( checkpoint == NULL )
	{
		return false;
	}

	// this is a bit of a hack so bots don't try to enter locked checkpoints
	if ( checkpoint->IsLocked() )
	{
		return false;
	}

	const TerrorNavArea *checkpointArea = checkpoint->GetLargestArea();
	if ( checkpointArea == NULL )
	{
		return false;
	}

	for( int i=0; i<m_friendCount; ++i )
	{
		if ( m_friend[i]->IsAlive() )
		{
			const TerrorNavArea *area = m_friend[i]->GetLastKnownArea();

			const float closeRange = 1500.0f;
			if ( area && checkpointArea->GetFlowDistance() - area->GetFlowDistance() < closeRange )
			{
				return true;
			}
		}
	}

	return false;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return friend who is closest to me via travel distance and is actually reachable
 */
CTerrorPlayer *SurvivorTeamSituation::GetClosestReachableFriend( void ) const
{
	CTerrorPlayer *close = NULL;
	float closeLength = FLT_MAX;

	for( int i=0; i<m_friendCount; ++i )
	{
		const Path *path = GetPathToFriend( m_friend[i] );

		if ( path && path->GetLength() < closeLength )
		{
			close = m_friend[i];
			closeLength = path->GetLength();
		}
	}

	return close;
}




