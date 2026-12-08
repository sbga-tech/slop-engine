// SurvivorTeamSituation.h
// A survey of important information about the Survivor team's current state
// Author: Michael Booth, April 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_TEAM_SITUATION_H_
#define _SURVIVOR_TEAM_SITUATION_H_

class SurvivorBot;

//----------------------------------------------------------------------------------------------
/**
 * The current situation and configuration of the Survivor team
 * from one SurvivorBot's point of view
 */
class SurvivorTeamSituation : public ITerrorPlayerFunctor
{
public:
	SurvivorTeamSituation( SurvivorBot *me );

	void Reset( void );
	
	virtual void OnBeginIteration( void );					// invoked once before iteration begins
	virtual bool operator() ( CTerrorPlayer *survivor );	// invoked for each player
	virtual void OnEndIteration( bool allElementsIterated );// invoked once after iteration is complete whether successful or not

	SurvivorBot *m_me;

	CTerrorPlayerHandle m_down;
	float m_downHealth;
	CTerrorPlayerHandle m_downHuman;
	float m_downHumanHealth;

	CTerrorPlayerHandle m_mostInjured;
	float m_mostInjuredHealth;

	CTerrorPlayerHandle m_mostInjuredHuman;
	float m_mostInjuredHumanHealth;

	CTerrorPlayerHandle m_closest;				// who is closest to me
	float m_closeRange;

	CTerrorPlayerHandle m_closestHuman;			// which human is closest to me
	float m_closeHumanRange;

	CTerrorPlayerHandle m_closestInCombat;		// who is closest to me and is actively fighting
	float m_closeInCombatRange;

	CTerrorPlayerHandle m_closestVisible;		// who is closest to me and I have line of sight to
	float m_closestVisibleRange;

	CTerrorPlayerHandle m_farthest;				// who is farthest away
	float m_farRange;

	CTerrorPlayerHandle m_leader;				// who is closest to the next checkpoint

	CTerrorPlayerHandle m_leaderHuman;			// which human is closest to the next checkpoint
	float m_leaderHumanFlow;

	CTerrorPlayerHandle m_leaderBot;				// which bot is closest to the next checkpoint
	float m_leaderBotFlow;

	CTerrorPlayerHandle m_rearGuard;				// who is farthest away from the next checkpoint
	float m_rearFlow;

	CTerrorPlayerHandle m_rearGuardHuman;		// which human is farthest away from the next checkpoint
	float m_rearHumanFlow;

	CTerrorPlayerHandle m_closestAheadOfMe;		// the next guy in line
	float m_closestAheadOfMeFlow;

	CTerrorPlayerHandle m_closestBehindMe;		// the previous guy in line
	float m_closestBehindMeFlow;

	int					m_nNumMeleeWeapons;		// Number of melee weapons across the whole team.

	bool AreAnyFriendsDominated( void ) const;

	CTerrorPlayer *GetTongueVictim( void ) const;
	CTerrorPlayer *GetPounceVictim( void ) const;
	CTerrorPlayer *GetPummelVictim( void ) const;
	CTerrorPlayer *GetJockeyVictim( void ) const;

	CTerrorPlayerHandle m_friend[ NUM_SURVIVOR_CHARACTERS-1 ];
	float m_friendRange[ NUM_SURVIVOR_CHARACTERS-1 ];
	Vector m_friendTo[ NUM_SURVIVOR_CHARACTERS-1 ];	// unit vector from me toward this friend
	int m_friendCount;						// how many teammates do we have

	const Path *GetPathToFriend( CTerrorPlayer *buddy ) const;

	bool IsFriendVisible( CTerrorPlayer *buddy ) const;				// is friend visible right now
	bool IsFriendHidden( CTerrorPlayer *buddy, float minHiddenDuration = 0.1f ) const;	// is friend hidden and has been for at least the given duration
	float GetTimeSinceFriendVisible( CTerrorPlayer *buddy ) const;	// return seconds that was have not had line of sight to this friend
	float GetTimeSinceAnyFriendVisible( void ) const;				// how long has it been since we've had line of sight to any friend

	enum CloseFriendType
	{
		ANY = 0x00,				// unrestricted
		ABLE_TO_MOVE = 0x01,	// only friends that are mobile
		VISIBLE = 0x02,			// only friend that are visible to me
	};
	CTerrorPlayer *GetFriendClosestTo( CBaseEntity *object, CloseFriendType type = ANY ) const;	// return teammate closest to the given object
	float GetDistanceToFriend( CTerrorPlayer *teammate ) const;		// return distance between us and this friend
	int GetCoverageCount( void ) const;								// return number of friends within "neighbor" range and with clear LOS

	CTerrorPlayer *GetNearestOrphan( void ) const;					// return closest "orphaned" friend who closer to us than anyone else
	CTerrorPlayer *GetRandomVisibleFriend( void ) const;			// return a random friend who is visible to us

	bool IsAnyTeammateInCombat( void ) const;		// return true if any member of the team is current in combat
	bool IsSurvivingTeamAllBots( void ) const;		// return true if all living Survivors are bots
	bool IsAnyTeammateNearCheckpoint( void ) const;	// return true if anyone on the team is near the checkpoint

	CTerrorPlayer *GetClosestReachableFriend( void ) const;			// return friend who is closest to me via travel distance and is actually reachable

private:
	mutable Path m_pathToFriend[ NUM_SURVIVOR_CHARACTERS-1 ];	
	mutable int m_pathCount;

	struct FriendVisibilityInfo
	{
		CTerrorPlayerHandle m_friend;
		IntervalTimer m_hiddenInterval;
	};
	mutable FriendVisibilityInfo m_vis[ NUM_SURVIVOR_CHARACTERS-1 ];
	mutable int m_visCount;
	int m_coverageCount;
	void MarkFriendAsVisible( CTerrorPlayer *buddy );
	const FriendVisibilityInfo *GetFriendVisibilityInfo( CTerrorPlayer *buddy ) const;

	CTerrorPlayerHandle m_tongueVictim;			// if non-NULL, someone is being pulled by a Smoker tongue
	CTerrorPlayerHandle m_pounceVictim;			// if non-NULL, someone is being pounced by a Hunter
	CTerrorPlayerHandle m_pummelVictim;			// if non-NULL, someone is being drubbed by a Charger
	CTerrorPlayerHandle m_jockeyVictim;			// if non-NULL, someone is being ridden by a Jockey

	CTerrorPlayerHandle m_orphan;
	CountdownTimer m_orphanTimer;			// to throttle how often we check for orphans
	void FindOrphan( void );

	CountdownTimer m_teamFiringWeaponTimer;	// active if any member of the team fired their weapon recently
};

//---------------------------------------------------------
// Return TRUE if anyone on my team is being held by some
// sort of Special infected attack and cannot help themselves
//---------------------------------------------------------
inline bool SurvivorTeamSituation::AreAnyFriendsDominated( void ) const
{
	if( GetTongueVictim() != NULL || GetPounceVictim() != NULL || GetPummelVictim() != NULL )
	{
		return true;
	}

	return false;
}

inline CTerrorPlayer *SurvivorTeamSituation::GetTongueVictim( void ) const
{
	return m_tongueVictim;
}

inline CTerrorPlayer *SurvivorTeamSituation::GetPounceVictim( void ) const
{
	return m_pounceVictim;
}

inline CTerrorPlayer *SurvivorTeamSituation::GetPummelVictim( void ) const
{
	return m_pummelVictim;
}

inline CTerrorPlayer *SurvivorTeamSituation::GetJockeyVictim( void ) const
{
	return m_jockeyVictim;
}

inline bool SurvivorTeamSituation::IsAnyTeammateInCombat( void ) const
{
	return !m_teamFiringWeaponTimer.IsElapsed();
}

inline int SurvivorTeamSituation::GetCoverageCount( void ) const
{
	return m_coverageCount;
}

inline CTerrorPlayer *SurvivorTeamSituation::GetNearestOrphan( void ) const
{
	return m_orphan;
}


#endif // _SURVIVOR_TEAM_SITUATION_H_
