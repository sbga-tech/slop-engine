//============ Copyright (c) Valve Corporation, All rights reserved. ============
// Player performance report card

#ifndef _PLAYER_REPORT_H_
#define _PLAYER_REPORT_H_

#include "award.h"
#include "gameeventlistener.h"

class CTerrorPlayer;

enum AwardLevelType
{
	AWARD_NONE,
	AWARD_EASY,
	AWARD_NORMAL,
	AWARD_HARD,
	AWARD_EXPERT,
	
	NUM_AWARD_LEVELS
};

struct Award
{
	Award( void )
	{
		type = AWARD_NONE;
		survivorCount = 0;
	}
	
	AwardLevelType type;						// rank of this award
	int survivorCount;					// size of survivor team when award was earned (1-4)
	// when award was issued?
	// number of times award was received?
};

#define MAX_REPORT_FILE_NAME_SIZE 64


//-----------------------------------------------------------------------------------------------
/**
 * A PlayerReport is a collection of data about a player's performance
 */
class PlayerReport
{
public:
	PlayerReport( int userid, int reportid, int team );
	~PlayerReport();

	int GetUserID( void ) const;							// return userid of player this report is about
	unsigned int GetReportID( void ) const;					// return report ID for player this report is about
	const char *GetName( void ) const;						// return name of player this report is about

	int GetAccuracy( void ) const;							// return player's accuracy (0 - 100)
	int GetHeadshotAccuracy( void ) const;
	int	GetTotalDamageTaken( void ) const;

	void Print( CBasePlayer *reader, const char *title ) const; // display this report to the given users console

	const char *PrintInjuries( const char *prefix ) const;
	const char *PrintVictims( const char *prefix ) const;
	const char *PrintDeath( const char *prefix ) const;
	const char *PrintMedic( const char *prefix ) const;
	const char *PrintSkill( const char *prefix ) const;
	
	CTerrorPlayer *GetPlayer( void ) const;					// return actual player associated with this record

	void ApplyShotResult( CTerrorPlayer *attacker ); //See ApplyShotResult() in PlayerReporter

public:
	int m_userid;									// The player we are attached to.
	int m_reportid;									// matches the report id of the player we are attached to
		
	void OnScenarioStarted( void );
	void OnScenarioFinished( void );
	void OnCheckpointReached( void );
	void OnFinaleWon( void );
	void OnDeath( CTerrorPlayer *attacker );		// player who this report represents has died
	void OnDefibrillated( CTerrorPlayer *player );

	// current player state -------------------------------------
	bool m_isAlive;
	int m_team;
	bool m_enterStartAreaLatch;				// to track game start (there's got to be a better way)
	bool m_transitionLatch;					// to track spawn after transition
	
	// collected event history ----------------------------------
	int m_zombiesKilled[ NUM_ZOMBIE_CLASSES ];
	int m_survivorsKilled;
	int m_awardsRecieved[ AWARD_TYPE_COUNT ];

	int m_damageFromZombie[ NUM_ZOMBIE_CLASSES ];	// for survivors - total damage from this class
	int m_selfKills;					// number of times killed self
	int m_selfDamage;					// damage dealt to yourself
	int m_damageFromFriends;			// total damage taken from friends
	
	Award m_survivorAward;				// survived entire scenario without dying
	Award m_teamSurvivorAward;			// entire team made it through the scenario without dying
	Award m_heroAward;					// respawned team as last survivor standing
	Award m_zombieSlayer[ NUM_ZOMBIE_CLASSES ];	// for killing each type of zombie
	Award m_witchHunter;				// for killing every witch in a scenario

	int m_firstAidKitsUsedOnSelf;
	int m_firstAidKitsUsedOnFriends;
	int m_painPillsUsed;
	int m_adrenalinesUsed;
	int m_defibrillatorsUsed;

	int m_grenadesThrown;
	int m_molotovsThrown;
	int m_boomerBilesThrown;

	int m_roundsFired;
	int m_roundsHit;
	int m_roundsHitHead;
	int m_meleeKills;
	
	int m_revivedFriendCount;			// number of times you revived an incapacitated friend
	int m_incapacitatedCount;			// number of times you became incapacitated	
	int m_deathCount;					// number of times you died

	AwardTemplateList m_awardTemplates;	// All of the little trackers that monitor events and trigger awards.
	int m_teamAwardTemplatesAreFor;		// What team were we when we made the award templates.

	bool m_bHitAnyEnemy; //For use with ApplyShotResult()
	bool m_bGotAnyHeadshot;
};

typedef CUtlLinkedList< PlayerReport * > PlayerReportList;

inline int PlayerReport::GetUserID( void ) const
{
	return m_userid;
}

inline unsigned int PlayerReport::GetReportID( void ) const
{
	return m_reportid;
}


//-----------------------------------------------------------------------------------------------
/**
 * The PlayerReporter collects events about players and constructs reports
 */
class PlayerReporter : public CGameEventListener
{
public:
	PlayerReporter( void );
	~PlayerReporter();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );
	
	void Reset( void );					// reset to initial state
	void Update( void );				// invoked each frame

	/**
	 * Invoke functor for each current report
	 */
	template < typename T >
	void ForEachCurrentReport( T func ) const
	{
		FOR_EACH_LL( m_currentList, it )
		{
			const PlayerReport *report = m_currentList[ it ];
			
			func( report );
		}	
	}

	void CreateAwardTemplatesForPlayer( CTerrorPlayer *player );// Game code calls after team changes, since templates are team specific
	
	void OnGameOver( CTerrorPlayer *player ); // invoked when this player is done playing the current mission
	void OnFirstSpawnForMission( CTerrorPlayer *player ); // invoked when this player spawns for the first time in a mission
	void OnPlayerDisconnected( CTerrorPlayer *player ); // invoked when a player leaves the server
	void OnMissionStarted( CTerrorPlayer *player );
	void OnMissionAborted( CTerrorPlayer *player );

	void ApplyShotResult( CTerrorPlayer *player ); //Tells the report to apply the result of collected information about bullets fired, useful for 
												 //dealing with guns that can shoot more than one bullet at a time or that can hit more than one target.

protected:
	friend class CL4DGameStats;
	friend class CTerrorPlayer;
	PlayerReportList m_currentList;

	PlayerReport *CreateOrFindCurrentReport( CTerrorPlayer *player );	// find existing or else create new mutable report	
	
	// Fixes a memory leak with survivor bots having different userid's after a map transition.
	// The CL4DGameStats system uses the bot reports so that it doesn't have to duplicate tracking.
	void RemoveBotReports(); 												
};

extern PlayerReporter *ThePlayerReporter;

#endif // _PLAYER_REPORT_H_

