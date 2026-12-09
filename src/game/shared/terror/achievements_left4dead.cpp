//====== Copyright � 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "achievementmgr.h"
#include "baseachievement.h"

#ifdef CLIENT_DLL
#include "clientterrorplayer.h"
#include "c_l4d_gamestats.h"
#else
#include "terrorplayer.h"
#include "weapon_csbase.h"
#endif

#include "terror/weapons/terrormeleeweapon.h"
#include "terrorgamerules.h"
#include "matchmaking/left4dead/imatchext_l4d.h"
#include "matchmaking/imatchframework.h"
#include "matchmaking/mm_helpers.h"

#include "filesystem.h"

#if defined( NO_STEAM ) && defined( CLIENT_DLL )
#include "cegclient.h"
#endif



// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


#ifdef CLIENT_DLL
CAchievementMgr g_AchievementMgrL4D;	// global achievement mgr for Left4Dead

//-----------------------------------------------------------------------------
// Purpose: Indicates the game mode the achievement is for.
//-----------------------------------------------------------------------------
enum eAchGameMode
{
	ACH_GAME_MODE_COOP,
	ACH_GAME_MODE_SURVIVAL,
	ACH_GAME_MODE_VERSUS,
	ACH_GAME_MODE_SCAVENGE,
	ACH_GAME_MODE_ASSET,
	ACH_GAME_MODE_DLC1,
	ACH_GAME_MODE_DLC2,
	ACH_GAME_MODE_DLC3,
};

//-----------------------------------------------------------------------------
// Purpose: Indicates the game mode the achievement is for.
//-----------------------------------------------------------------------------
enum eAchDLCRequired
{
	ACH_DLC_REQUIRED_BASE = 0, // Shipped with the base game
	ACH_DLC_REQUIRED_DLC1 = 1,
	ACH_DLC_REQUIRED_DLC2 = 2,
	ACH_DLC_REQUIRED_DLC3 = 3,
	//....
};

//-----------------------------------------------------------------------------
// Purpose: Enum of Gamerscore totals to make the achievement declarations more readable
//-----------------------------------------------------------------------------
enum eGamerScore
{
	GAMERSCORE_0  = 0,
	GAMERSCORE_10 = 10,
	GAMERSCORE_15 = 15,
	GAMERSCORE_20 = 20,
	GAMERSCORE_25 = 25,
	GAMERSCORE_30 = 30,
	GAMERSCORE_35 = 35,
	GAMERSCORE_50 = 50
};

//-----------------------------------------------------------------------------
// Purpose: Base class that handles messaging and logic related to detecting
//			the start and end of levels and campagins. Subclasses 
//			Subclasses need only
//			listen to game events salient to the achievement they are interested
//			and overrride OnEvent(), OnLocalPlayerEvent(), OnLevelBegin(), 
//			OnLevelEnd(), OnCampaignBegin(), and OnCampaignEnd().
//-----------------------------------------------------------------------------
class CLeft4DeadAchievement : public CBaseAchievement
{
	DECLARE_CLASS( CLeft4DeadAchievement, CBaseAchievement );

public:

	CLeft4DeadAchievement() : m_pszEventNames( NULL ), m_iNumEvents( 0 ), m_iTeam( -1 ), m_iGameMode( -1 ), m_bFailed( false ), m_eDLCRequired( ACH_DLC_REQUIRED_BASE ) {}

	//-----------------------------------------------------------------------------
	// Purpose: Initializes the base state variables.
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
	}

	//-----------------------------------------------------------------------------
	// Listens for events specified in Init as well as the basics for all achievements.
	//-----------------------------------------------------------------------------
	virtual void ListenForEvents()
	{
		if ( m_pszEventNames )
		{
			for ( int i = 0; i < m_iNumEvents; i++ )
			{
				ListenForGameEvent( m_pszEventNames[i] );
			}
		}
		else
		{
			DevWarning( "Achievement with no custom events defined: %s", GetName() );
		}

		// Also listen for events that signal duration
		ListenForGameEvent( "map_transition" );
		ListenForGameEvent( "finale_win" );
		ListenForGameEvent( "difficulty_changed" );
		ListenForGameEvent( "vote_passed" );
		ListenForGameEvent( "round_end" );

		// ListenForEvents() is called each time the level is initialized
		OnLevelBegin();
		CheckCampaignBegin();
	}

	virtual bool IsAvailable()
	{
#ifndef _X360
		return true;
#else
		// Check to see if we require a DLC and we're not available if its not present
		if ( m_eDLCRequired == ACH_DLC_REQUIRED_BASE )
		{
			return true;
		}

		return filesystem->IsSpecificDLCPresent( (unsigned int)m_eDLCRequired );
#endif
	}

	// We're only active if we're available
	virtual bool IsActive()
	{
		if ( !IsAvailable() )
		{
			return false;
		}
		return BaseClass::IsActive();
	}


	int GetGameMode() const { return m_iGameMode; }
	void SetGameMode( int iGameMode ) { m_iGameMode = iGameMode; }

	eAchDLCRequired GetDLCRequired() const { return m_eDLCRequired; }
	void SetDLCRequired( eAchDLCRequired eDLCRequired ) { m_eDLCRequired = eDLCRequired; }

	//-----------------------------------------------------------------------------
	// Purpose: Used by sub-classes to get the team associated with an
	//          achievement.
	//-----------------------------------------------------------------------------
	int GetTeam() const { return m_iTeam; }

	//-----------------------------------------------------------------------------
	// Purpose: Used by sub-classes to specify the team associated with an
	//          achievement.
	//-----------------------------------------------------------------------------
	void SetTeam( int iTeam ) { m_iTeam = iTeam; }

	//-----------------------------------------------------------------------------
	// Purpose: Clears achievement data
	//-----------------------------------------------------------------------------
	void ClearAchievementData()
	{
		BaseClass::ClearAchievementData();
		SetFailed( false );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Writes achievement-specific data for debugging
	//-----------------------------------------------------------------------------
	void PrintAdditionalStatus()
	{
		if ( IsFailed() )
		{
			Msg( "%-20s", "FAILED" );
		}
	}		

	//-----------------------------------------------------------------------------
	// Purpose: Writes achievement-specific data for debugging
	//-----------------------------------------------------------------------------
	const char *GetIconPath()
	{ 
		static char szIconPath[MAX_PATH];

		if ( IsAchieved() )
		{
			V_strncpy( szIconPath, "achievements/", sizeof( szIconPath ) );
			V_strncat( szIconPath, GetName(), sizeof( szIconPath ) );
		}
		else
		{
			switch ( GetGameMode() )
			{
			case ACH_GAME_MODE_COOP:
				V_strncpy( szIconPath, "achievements/ACH_COOP_LOCKED", sizeof( szIconPath ) );
				break;
			case ACH_GAME_MODE_VERSUS:
				V_strncpy( szIconPath, "achievements/ACH_VERSUS_LOCKED", sizeof( szIconPath ) );
				break;
			case ACH_GAME_MODE_SURVIVAL:
				V_strncpy( szIconPath, "achievements/ACH_COOP_LOCKED", sizeof( szIconPath ) );
				break;
			case ACH_GAME_MODE_SCAVENGE:
				V_strncpy( szIconPath, "achievements/ACH_SCAVENGE_LOCKED", sizeof( szIconPath ) );
				break;
			case ACH_GAME_MODE_ASSET:
				V_strncpy( szIconPath, "achievements/ASSET_LOCKED", sizeof( szIconPath ) );
				break;
			case ACH_GAME_MODE_DLC1:
				V_strncpy( szIconPath, "achievements/ASSET_DLC1_LOCKED", sizeof( szIconPath ) );
				break;
			case ACH_GAME_MODE_DLC2:
				V_strncpy( szIconPath, "achievements/ASSET_DLC2_LOCKED", sizeof( szIconPath ) );
				break;
			}
		}

		return szIconPath;
	}

protected:

	//-----------------------------------------------------------------------------
	// Purpose: Overrrides CBaseAchievement::IncrementCount() to check ensure 
	//          player is playing on the correct team and is not a bot.
	//-----------------------------------------------------------------------------
	virtual void IncrementCount( void )
	{
#if !defined(NO_STEAM) && defined(USE_CEG)
		Steamworks_TestSecret() ; 
#endif
		C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		if ( MustBeAliveToEarn() && ( pLocalPlayer->IsObserver() || !pLocalPlayer->IsAlive() ) )
			return;
		
		if ( pLocalPlayer && ( pLocalPlayer->GetTeamNumber() == GetTeam() || GetTeam() == TEAM_UNASSIGNED ) && !pLocalPlayer->IsBot() )
		{
			BaseClass::IncrementCount();
		}
	}

	virtual bool MustBeAliveToEarn( void )
	{
		return false;
	}

	//-----------------------------------------------------------------------------
	// Purpose: Receives raw game events from the CBaseAchievement. Handles general
	//			cases and calls appropriate overridable function.
	//-----------------------------------------------------------------------------
	virtual void FireGameEvent_Internal( IGameEvent *event )
	{
		const char *name = event->GetName();

		// Look for the events we've asked for
		if ( m_pszEventNames )
		{
			for ( int i = 0; i < m_iNumEvents; i++ )
			{
				if ( !Q_stricmp( name, m_pszEventNames[i] ) )
				{
					if ( GetFlags() & ACH_FILTER_LOCAL_PLAYER_EVENTS )
					{
						C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
						if ( localPlayer && ( event->GetInt( "userid" ) == localPlayer->GetUserID() ) )
						{
							OnLocalPlayerEvent( localPlayer, name, event );
						}
					}

					// Call the general event handler
					OnEvent( name, event );
				}
			}
		}

		// Detect and dispatch begin/end events
		if ( 0 == Q_strcmp( name, "map_transition" ) ) 
		{
			OnLevelEnd();
			m_CompletedMaps.AddToTail( CUtlString( engine->GetLevelNameShort() ) );
		}
		else if ( 0 == Q_strcmp( name, "difficulty_changed" ) ) 
		{
			OnDifficultyChanged( event->GetInt( "newDifficulty" ), event->GetInt( "oldDifficulty" ) );
		}
		else if ( 0 == Q_strcmp( name, "finale_win" ) )
		{
			OnLevelEnd();

			// Don't call the OnCampaignEnd() function if the campaign wasn't played in its entireity
			if ( IsCampaignIntact() )
			{
				OnCampaignEnd( event->GetString( "map_name" ), event->GetInt( "difficulty" ) );
			}

			// Finished the campaign so we can get rid of the maps
			m_CompletedMaps.RemoveAll();
		}
		else if ( 0 == Q_strcmp( name, "vote_passed" ) ) 
		{
			// This is to handle the case where we vote to restart a campaign which bypasses the level init code we
			// rely on for checking for the begining of a campaign when the campaign is restarted while on the first
			// map.

			// Need to get the details of the vote 
			const char *pszVoteDetails = event->GetString( "details", "" );

			// See what we just voted on
			if ( !Q_stricmp( "#L4D_vote_passed_restart_game", pszVoteDetails ) || !Q_stricmp( "#L4D_vote_passed_return_to_lobby", pszVoteDetails ) )
			{
				OnCampaignBegin();

				// Clear the list of achievements earned during this game
				g_AchievementMgrL4D.ResetAchievedDuringCurrentGame( m_nUserSlot );
			}
		}
		else if ( 0 == Q_strcmp( name, "round_end" ) ) 
		{
			int iReason = event->GetInt( "reason" );
			if ( iReason == SCENARIO_VERSUS_FLIP && TerrorGameRules() && TerrorGameRules()->InSecondHalfOfRound() )
			{
				OnLevelEnd();

				CUtlString mapName( engine->GetLevelNameShort() );

				// If this is the final map, then call OnCampaignEnd
				if ( CTerrorGameRules::IsMissionFinalMap() )
				{
					// Don't call the OnCampaignEnd() function if the campaign wasn't played in its entireity
					if ( IsCampaignIntact() )
					{
						OnCampaignEnd( mapName.String(), 0 );
					}

					// Finished the campaign so we can get rid of the maps
					m_CompletedMaps.RemoveAll();
				}
				else
				{
					// In versus mode "round_end" gets called many times so we'll only want to add the completed map once
					if ( m_CompletedMaps.Find( mapName ) == m_CompletedMaps.InvalidIndex() )
						m_CompletedMaps.AddToTail( mapName );
				}
			}
		}
	}

	//-----------------------------------------------------------------------------
	// Purpose: Checks for whether we are at the begining of a campaign and sets up
	//			achievement appropriately.
	//-----------------------------------------------------------------------------
	virtual void CheckCampaignBegin()
	{
		KeyValues *pMissionInfo = NULL;
		KeyValues *pChapterInfo = CTerrorGameRules::GetMissionCurrentMap( &pMissionInfo );

		// Make sure that this message comes at the beginning of a campaign by checking the map name
		if ( pMissionInfo && pChapterInfo &&
			pMissionInfo->GetBool( "BuiltIn" ) &&		// built-in mission, check "dlcmask" flag if need to distinguish
			1 == pChapterInfo->GetInt( "chapter" ) )	// first chapter
		{
			OnCampaignBegin();

			// Clear the list of achievements earned during this game
			g_AchievementMgrL4D.ResetAchievedDuringCurrentGame( m_nUserSlot );
		}
	}

	//-----------------------------------------------------------------------------
	// Purpose: Default implementation of function called when an event of occurs.
	//			that is relevant to the local player. This function only gets 
	//			called when the achievement is created with the 
	//			ACH_FILTER_LOCAL_PLAYER_EVENTS flag.
	//
	//			This implementation simplu increments the goal count to handle 
	//			the most common achievement pattern: "Player receives event x times" 
	//-----------------------------------------------------------------------------
	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char *eventName, IGameEvent *eventObj )
	{
		IncrementCount();
	}

	//-----------------------------------------------------------------------------
	// Purpose: Stub implementation of function called when a subscribed event
	//			is received. 
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char *eventName, IGameEvent *eventObj ) {}

	//-----------------------------------------------------------------------------
	// Purpose: Stub implementation of function called when a campaign begins. 
	//          Subclasses should call this implementation in their override to
	//			ensure that their OnLevelBegin() is called at the begining of a
	//			campaign.
	//-----------------------------------------------------------------------------
	virtual void OnCampaignBegin() { SetFailed( false ); m_CompletedMaps.RemoveAll(); }

	//-----------------------------------------------------------------------------
	// Purpose: Stub implementation of function called when a level begins.
	//-----------------------------------------------------------------------------
	virtual void OnLevelBegin() {}

	//-----------------------------------------------------------------------------
	// Purpose: Stub implementation of function called when a level ends.
	//-----------------------------------------------------------------------------
	virtual void OnLevelEnd() {}

	//-----------------------------------------------------------------------------
	// Purpose: Stub implementation of function called when a campaign ends.
	//-----------------------------------------------------------------------------
	virtual void OnCampaignEnd( const char *pcMapName, int nDifficulty ) {}

	//-----------------------------------------------------------------------------
	// Purpose: Stub implementation of function called when the game difficulty is
	//			changed.
	//-----------------------------------------------------------------------------
	virtual void OnDifficultyChanged( int iNewDifficulty, int oldDifficulty  ) {}

	//-----------------------------------------------------------------------------
	// Purpose: Used by sub-classes to determine if the achievement criteria
	//			have not been met.
	//-----------------------------------------------------------------------------
	bool IsFailed() const { return m_bFailed; }

	//-----------------------------------------------------------------------------
	// Purpose: Used by sub-classes to determine if the achievement criteria
	//			have not been met.
	//-----------------------------------------------------------------------------
	void SetFailed( bool bFailed ) { m_bFailed = bFailed; }

	//-----------------------------------------------------------------------------
	// Purpose: TRUE if the player has begun play on the first map of a campaign.
	//-----------------------------------------------------------------------------
	bool IsCampaignIntact() const 
	{ 
		KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
		if ( !pGameSettings )
			return false;

		KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

		KeyValues *pMissionInfo = NULL;
		KeyValues *pChapterInfo = g_pMatchExtL4D->GetMapInfo( pGameSettings, &pMissionInfo );

		if ( !pMissionInfo || !pChapterInfo )
			return false;

		// Is the current map from one of the Valve official campaigns?
		if ( !pMissionInfo->GetBool( "BuiltIn" ) ) // check "dlcmask" flag if need to distinguish
			return false;

		// Check that there's no next map in the campaign
		int nChapter = pGameSettings->GetInt( "Game/chapter" );
		pGameSettings->SetInt( "Game/chapter", 1 + nChapter );
		KeyValues *pNextMapInfo = g_pMatchExtL4D->GetMapInfo( pGameSettings );
		if ( pNextMapInfo )
			return false;	// there's a next map in this campaign

		// Check if previous maps were completed
		if ( m_CompletedMaps.Count() < nChapter - 1 )
			return false;

		// We use this to make sure that the player has completed the maps sequentially.
		// Are the last 4 completed maps from the same campaign as the current one?
		for ( int i = m_CompletedMaps.Count() - 1, nChapterRequired = nChapter - 1;
			i >= m_CompletedMaps.Count() - nChapter + 1;
			-- i, -- nChapterRequired )
		{
			const char *pcMapName = m_CompletedMaps[i].Get();

			pGameSettings->SetInt( "Game/chapter", nChapterRequired );
			KeyValues *pRequiredChapterInfo = g_pMatchExtL4D->GetMapInfo( pGameSettings );
			if ( !pRequiredChapterInfo )
				return false;	// previous chapter doesn't exist

			if ( Q_stricmp( pRequiredChapterInfo->GetString( "map" ), pcMapName ) )
				return false;	// played a different map
		}

		// Great success!
		return true;
	}

	//-----------------------------------------------------------------------------
	// Purpose: Store the achievement's progress.
	//-----------------------------------------------------------------------------
	bool WriteProgress( IPlayerLocal* pPlayer )
	{
		return true;
	}

	//-----------------------------------------------------------------------------
	// Purpose: Restore the achievement's progress from steam.
	//-----------------------------------------------------------------------------
	void ReadProgress( IPlayerLocal *pPlayer )
	{
		EvaluateIsAlreadyAchieved();
	}

	// Achievements must initialize m_pszEventNames in Init()!
	const char **m_pszEventNames;		// Events to listen for in ListenForEvents
	int m_iNumEvents;					// # of events to listen for
	int m_iTeam;						// Team to which this achievement is relevant (TEAM_SURVIVOR or TEAM_ZOMBIE)
	int m_iGameMode;
	eAchDLCRequired m_eDLCRequired;

	// Note: In Left4Dead2 achievements need to use TEAM_UNASSIGNED if you want them to work in Scavenger, because teams swap roles but not ids during a round.

private:

	bool m_bFailed;
	CUtlVector< CUtlString > m_CompletedMaps;
};

//-----------------------------------------------------------------------------
// Purpose: Controls access to VS & Scavenge achievements.
//-----------------------------------------------------------------------------
class CLeft4DeadCompetitiveAchievement : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CLeft4DeadCompetitiveAchievement, CLeft4DeadAchievement );

protected:
	virtual void Init()
	{
		ResetState();
	}

	virtual void ListenForEvents() 
	{
		ListenForGameEvent( "start_score_animation" );
		ListenForGameEvent( "scavenge_round_start" );
		ListenForGameEvent( "versus_round_start" );

		BaseClass::ListenForEvents();

		ResetState();
	}

	virtual void FireGameEvent_Internal( IGameEvent *event )
	{
		if ( !CTerrorGameRules::IsVersusMode() && !CTerrorGameRules::IsScavengeMode() )
			return;

		BaseClass::FireGameEvent_Internal( event );

		const char *name = event->GetName();

		if ( !Q_strcmp( name, "start_score_animation" ) ) 
		{
			RoundEnd();
		}
		else if ( !Q_strcmp( name, "scavenge_round_start" ) || !Q_strcmp( name, "versus_round_start" ) )
		{
			RoundStart();
		}
	}

	virtual void IncrementCount( void )
	{
		if ( !IsFailed() )
		{
			BaseClass::IncrementCount();
		}
	}

	virtual void RoundEnd()
	{
		ResetState();
		SetFailed( true );
	}

	virtual void RoundStart()
	{
		ResetState();
		SetFailed( false );
	}

	virtual void ResetState() {}
};

#define DECLARE_L4D_ACHIEVEMENT_( className, achievementID, achievementName, iGoalCount, iPointValue, iDisplayOrder, assetAwardName, flags, iTeam, iGameMode, dlcRequired, bHidden ) \
	static CBaseAchievement *Create_##className( void )					\
{																			\
	CLeft4DeadAchievement *pAchievement = new className();					\
	pAchievement->SetAchievementID( achievementID );						\
	pAchievement->SetDisplayOrder( iDisplayOrder );							\
	pAchievement->SetName( achievementName );								\
	pAchievement->SetPointValue( iPointValue );								\
	pAchievement->SetHideUntilAchieved( bHidden );							\
	pAchievement->SetGoal( iGoalCount );									\
	pAchievement->SetFlags( flags );										\
	pAchievement->SetGameDirFilter( "left4dead2" );							\
	pAchievement->SetTeam( iTeam );											\
	pAchievement->SetGameMode( iGameMode );									\
	pAchievement->SetAssetAward( assetAwardName );							\
	pAchievement->SetDLCRequired( dlcRequired );							\
	return pAchievement;													\
};																			\
	static CBaseAchievementHelper g_##className##_Helper( Create_##className );

#define DECLARE_L4D_ACHIEVEMENT( className, achievementID, achievementName, iGoalCount, iPointValue, iDisplayOrder, assetAwardName, flags, iTeam, iGameMode, dlcRequired )	\
	DECLARE_L4D_ACHIEVEMENT_( className, achievementID, achievementName, iGoalCount, iPointValue, iDisplayOrder, assetAwardName, flags, iTeam, iGameMode, dlcRequired, false )

//-----------------------------------------------------------------------------
// Survive Campaign Base Class
//-----------------------------------------------------------------------------
class CAchievementSurviveCampaign : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementSurviveCampaign, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "finale_win" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Called when a campaign has been completed
	// Input  : *pcMapName - name of finishing map
	//			nDifficulty - level of difficulty
	//-----------------------------------------------------------------------------
	virtual void OnCampaignEnd( const char *pcMapName, int nDifficulty )
	{
		C_TerrorPlayer *pTerrorPlayer = ToTerrorPlayer( C_BasePlayer::GetLocalPlayer() );

		if ( !CTerrorGameRules::IsGenericCooperativeMode() )
			return;

		if ( ( 0 == V_strncmp( pcMapName, m_strFinaleMapName , V_strlen( m_strFinaleMapName ) ) ) && !IsFailed() && pTerrorPlayer && !pTerrorPlayer->IsIncapacitated() && pTerrorPlayer->IsAlive() )
		{
			IncrementCount();
		}
	}

	virtual void CheckAssetAwards( int nSlotId )
	{
		if ( IsPC() )
			return;

		if ( IsAchieved() )
		{
			// If we are achieved, but our med kit progress was lost, set the correct component bits on the med kit.
			CBaseAchievement* pAchievement = m_pAchievementMgr->GetAchievementByID( ACHIEVEMENT_L4D_BEAT_CAMPAIGNS_ANY_MODE, nSlotId );
			if ( pAchievement && !pAchievement->IsAchieved() )
			{
				m_pAchievementMgr->CheckSignInState( false ); // Local user isn't resolvable, but we know we are signed in (our caller checks).
				pAchievement->OnComponentEvent( m_strFinaleMapName );
				m_pAchievementMgr->CheckSignInState( true );
			}
		}
	}

	virtual bool MustBeAliveToEarn( void )
	{
		return true;
	}

protected:
	const char* m_strFinaleMapName;
};

//-----------------------------------------------------------------------------
// Survive Campaign 1
//-----------------------------------------------------------------------------
class CAchievementSurviveMall : public CAchievementSurviveCampaign
{
	DECLARE_CLASS( CAchievementSurviveMall, CAchievementSurviveCampaign );

public:
	CAchievementSurviveMall()
	{
		m_strFinaleMapName = "c1m4_atrium";
	}

	virtual void Init() 
	{
		BaseClass::Init();
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementSurviveMall, ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_MALL, "ACH_SURVIVE_MALL", 
1, GAMERSCORE_20, 1, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Survive Campaign 2
//-----------------------------------------------------------------------------
class CAchievementSurviveRoad : public CAchievementSurviveCampaign
{
	DECLARE_CLASS( CAchievementSurviveRoad, CAchievementSurviveCampaign );

public:
	CAchievementSurviveRoad()
	{
		m_strFinaleMapName = "c2m5_concert";
	}

	virtual void Init() 
	{
		BaseClass::Init();
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementSurviveRoad, ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_ROAD, "ACH_SURVIVE_ROAD", 
1, GAMERSCORE_20, 2, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Survive Campaign 3
//-----------------------------------------------------------------------------
class CAchievementSurviveSwamp : public CAchievementSurviveCampaign
{
	DECLARE_CLASS( CAchievementSurviveSwamp, CAchievementSurviveCampaign );

public:
	CAchievementSurviveSwamp()
	{
		m_strFinaleMapName = "c3m4_plantation";
	}

	virtual void Init() 
	{
		BaseClass::Init();
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementSurviveSwamp, ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_SWAMP, "ACH_SURVIVE_SWAMP", 
1, GAMERSCORE_20, 3, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Survive Campaign 4
//-----------------------------------------------------------------------------
class CAchievementSurviveTown : public CAchievementSurviveCampaign
{
	DECLARE_CLASS( CAchievementSurviveTown, CAchievementSurviveCampaign );

public:
	CAchievementSurviveTown()
	{
		m_strFinaleMapName = "c4m5_milltown_escape";
	}

	virtual void Init() 
	{
		BaseClass::Init();
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementSurviveTown, ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_TOWN, "ACH_SURVIVE_TOWN", 
1, GAMERSCORE_20, 4, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Survive Campaign 5
//-----------------------------------------------------------------------------
class CAchievementSurviveBridge : public CAchievementSurviveCampaign
{
	DECLARE_CLASS( CAchievementSurviveBridge, CAchievementSurviveCampaign );

public:
	CAchievementSurviveBridge()
	{
		m_strFinaleMapName = "c5m5_bridge";
	}

	virtual void Init() 
	{
		BaseClass::Init();
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementSurviveBridge, ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_BRIDGE, "ACH_SURVIVE_BRIDGE", 
	1, GAMERSCORE_20, 5, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: Base class for "complete all campaigns on X difficulty level"
//-----------------------------------------------------------------------------
class CBaseAchievementSurviveAllAtDifficulty : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CBaseAchievementSurviveAllAtDifficulty, CLeft4DeadAchievement );

protected:

	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "finale_win" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );

		// We hardcode the map names here, instead of reading them out of the campaign files, so that 
		// the achievements don't change when we ship new campaigns.
		static const char *szComponents[] =
		{
			"c1m4_atrium", "c2m5_concert", "c3m4_plantation", "c4m5_milltown_escape", "c5m5_bridge"
		};		

		static const char *szComponentDisplay[] =
		{
			"#L4D360UI_CampaignName_C1", "#L4D360UI_CampaignName_C2", "#L4D360UI_CampaignName_C3", "#L4D360UI_CampaignName_C4", "L4D360UI_CampaignName_C5"
		};

		m_pszComponentNames = szComponents;
		m_pszComponentDisplayNames = szComponentDisplay;
		m_iNumComponents = ARRAYSIZE( szComponents );
		SetGoal( m_iNumComponents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Called when the game difficulty is changed.
	// Input  : iNewDifficulty - New difficulty setting
	// Input  : iOldDifficulty - Old difficulty setting
	//-----------------------------------------------------------------------------
	virtual void OnDifficultyChanged( int iNewDifficulty, int oldDifficulty  ) 
	{
		SetFailed( true );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Called when a campaign has been completed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnCampaignEnd( const char *pcMapName, int nDifficulty )
	{
		if ( !TerrorGameRules()->IsGenericCooperativeMode() )
			return;

		C_TerrorPlayer *pTerrorPlayer = ToTerrorPlayer( C_BasePlayer::GetLocalPlayer() );

		if ( ( m_iDifficulty == nDifficulty ) && !IsFailed() && pTerrorPlayer && !pTerrorPlayer->IsIncapacitated() && pTerrorPlayer->IsAlive() )
		{
			OnComponentEvent( pcMapName );
		}
	}

	virtual bool MustBeAliveToEarn( void )
	{
		return true;
	}

protected:
	int		m_iDifficulty;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CAchievementSurviveAllExpert : public CBaseAchievementSurviveAllAtDifficulty
{
	DECLARE_CLASS( CAchievementSurviveAllExpert, CBaseAchievementSurviveAllAtDifficulty );
public:
	virtual void Init() 
	{
		m_iDifficulty = DIFFICULTY_IMPOSSIBLE;
		BaseClass::Init();
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountBeatCampaignsExpertMode );
		SetComponentBits( pTitleData->iCompBeatCampaignsExpertMode );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountBeatCampaignsExpertMode = GetCount();
		tdNew.iCompBeatCampaignsExpertMode = GetComponentBits();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_BEAT_CAMPAIGNS_EXPERT_MODE" ), &tdNew.iCountBeatCampaignsExpertMode, sizeof( tdNew.iCountBeatCampaignsExpertMode ) );
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COMP.ACH_BEAT_CAMPAIGNS_EXPERT_MODE" ), &tdNew.iCompBeatCampaignsExpertMode, sizeof( tdNew.iCompBeatCampaignsExpertMode ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementSurviveAllExpert, ACHIEVEMENT_L4D_BEAT_CAMPAIGNS_EXPERT_MODE, "ACH_BEAT_CAMPAIGNS_EXPERT_MODE", 
	5, GAMERSCORE_35, 6, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_HAS_COMPONENTS, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Survive a campaign on Expert difficulty with Realism mode enabled.
//-----------------------------------------------------------------------------
class CAchievementSurviveExpertRealism : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementSurviveExpertRealism, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "finale_win" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnDifficultyChanged( int iNewDifficulty, int oldDifficulty  ) 
	{
		SetFailed( true );
	}

	virtual void OnCampaignEnd( const char *pcMapName, int nDifficulty )
	{
		if ( !TerrorGameRules()->IsRealismMode() )
			return;

		C_TerrorPlayer *pTerrorPlayer = ToTerrorPlayer( C_BasePlayer::GetLocalPlayer() );

		if ( ( DIFFICULTY_IMPOSSIBLE == nDifficulty ) && !IsFailed() && pTerrorPlayer && !pTerrorPlayer->IsIncapacitated() && pTerrorPlayer->IsAlive() )
		{
			IncrementCount();
		}
	}

	virtual bool MustBeAliveToEarn( void )
	{
		return true;
	}

protected:

};
DECLARE_L4D_ACHIEVEMENT( CAchievementSurviveExpertRealism, ACHIEVEMENT_L4D_SURVIVE_EXPERT_REALISM, "ACH_SURVIVE_EXPERT_REALISM", 
	1, GAMERSCORE_35, 7, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Survive a campaign using only melee weapons.
//-----------------------------------------------------------------------------
class CAchievementMeleeOnly : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementMeleeOnly, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "non_melee_fired" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char* eventName, IGameEvent *eventObj )
	{
		// They fired a gun: FAIL
		SetFailed( true );
	}

	virtual void OnCampaignEnd( const char *pcMapName, int nDifficulty )
	{
		if ( !IsFailed() )
		{
			IncrementCount();
		}
	}

	virtual bool MustBeAliveToEarn( void )
	{
		return true;
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementMeleeOnly, ACHIEVEMENT_L4D_FINISH_CAMPAIGN_MELEE_ONLY, "ACH_FINISH_CAMPAIGN_MELEE_ONLY", 
	1, GAMERSCORE_30, 8, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: Decapitate (Hit in low violence) 200 zombies with a melee weapon
//-----------------------------------------------------------------------------
class CAchievementHitHeadsWithMelee : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementHitHeadsWithMelee, CLeft4DeadAchievement );
public:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "infected_decapitated" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char *eventName, IGameEvent *eventObj )
	{
		IncrementCount();
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountCutOffHeadsMelee );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountCutOffHeadsMelee = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_CUT_OFF_HEADS_MELEE" ), &tdNew.iCountCutOffHeadsMelee, sizeof( tdNew.iCountCutOffHeadsMelee ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementHitHeadsWithMelee, ACHIEVEMENT_L4D_CUT_OFF_HEADS_MELEE, "ACH_CUT_OFF_HEADS_MELEE",
	200, GAMERSCORE_15, 9, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Use every melee weapon to kill common infected.
//-----------------------------------------------------------------------------
class CAchievementKillWithEveryMelee : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementKillWithEveryMelee, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "infected_death" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );

		static const char *szComponents[] =
		{
			"cricket_bat", "crowbar", "electric_guitar", "fireaxe", "frying_pan", "katana", "machete", "tonfa"
		};		

		static const char *szComponentDisplay[] =
		{
			"#L4D_Melee_Cricket_Bat",
			"#L4D_Melee_Crowbar",
			"#L4D_Melee_Electric_Guitar",
			"#L4D_Melee_FireAxe",
			"#L4D_Melee_Frying_Pan",
			"#L4D_Melee_Katana",
			"#L4D_Melee_Machete",
			"#L4D_Melee_Tonfa",
		};

		m_pszComponentNames = szComponents;
		m_pszComponentDisplayNames = szComponentDisplay;
		m_iNumComponents = ARRAYSIZE( szComponents );
		SetGoal( m_iNumComponents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		const int nAttackerId = eventObj->GetInt( "attacker" );
		const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

		// We only care about this if we made the kill - we know that this is an Infected 
		if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nAttackerId ) )
		{
			const int nWeaponId = eventObj->GetInt( "weapon_id" );
			if ( nWeaponId != WEAPON_MELEE )
				return;

			const CTerrorPlayer* pPlayer = ToTerrorPlayer( pLocalPlayer );
			if ( !pPlayer )
				return;

			CTerrorWeapon* pWeapon = pPlayer->GetActiveTerrorWeapon();
			if ( !pWeapon || pWeapon->GetWeaponID() != WEAPON_MELEE )
				return;

			CTerrorMeleeWeapon* pTerrorWeapon = ToTerrorMeleeWeapon( pWeapon );
			if ( !pTerrorWeapon || !pTerrorWeapon->GetMeleeWeaponInfo() )
				return;

			OnComponentEvent( pTerrorWeapon->GetMeleeWeaponInfo()->GetWeaponName() );
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountKillWithEveryMelee );
		SetComponentBits( pTitleData->iCompKillWithEveryMelee );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountKillWithEveryMelee = GetCount();
		tdNew.iCompKillWithEveryMelee = GetComponentBits();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_KILL_WITH_EVERY_MELEE" ), &tdNew.iCountKillWithEveryMelee, sizeof( tdNew.iCountKillWithEveryMelee ) );
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COMP.ACH_KILL_WITH_EVERY_MELEE" ), &tdNew.iCompKillWithEveryMelee, sizeof( tdNew.iCompKillWithEveryMelee ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementKillWithEveryMelee, ACHIEVEMENT_L4D_KILL_WITH_EVERY_MELEE, "ACH_KILL_WITH_EVERY_MELEE",
	8, GAMERSCORE_15, 10, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_HAS_COMPONENTS, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Kill 100 common infected with the chainsaw.
//-----------------------------------------------------------------------------
class CAchievementKillInfectedWithChainsaw : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementKillInfectedWithChainsaw, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "infected_death" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		const int nAttacker = eventObj->GetInt( "attacker" );
		const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

		if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nAttacker ) )
		{
			int iWeaponID = eventObj->GetInt( "weapon_id" );
			if ( iWeaponID != WEAPON_CHAINSAW )
				return;

			IncrementCount();
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountKillInfectedWithChainsaw );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountKillInfectedWithChainsaw = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_KILL_INFECTED_WITH_CHAINSAW" ), &tdNew.iCountKillInfectedWithChainsaw, sizeof( tdNew.iCountKillInfectedWithChainsaw ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementKillInfectedWithChainsaw, ACHIEVEMENT_L4D_KILL_INFECTED_WITH_CHAINSAW, "ACH_KILL_INFECTED_WITH_CHAINSAW", 
	100, GAMERSCORE_15, 11, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Kill a tank with melee weapons.
//-----------------------------------------------------------------------------
class CAchievementKillTankMeleeOnly : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementKillTankMeleeOnly, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "tank_killed" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( eventObj->GetBool( "melee_only" ) )
		{
			int nAttacker = eventObj->GetInt( "attacker" );
			CTerrorPlayer* pPlayer = ToTerrorPlayer( UTIL_PlayerByUserId( nAttacker ) );
			if ( pPlayer )
			{
				IncrementCount();
			}
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementKillTankMeleeOnly, ACHIEVEMENT_L4D_KILL_TANK_MELEE_ONLY, "ACH_KILL_TANK_MELEE_ONLY",
	1, GAMERSCORE_30, 12, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Revive 10 survivors with the defibrillator.
//-----------------------------------------------------------------------------
class CAchievementResSurvivorsWithDefib : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementResSurvivorsWithDefib, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "defibrillator_used", "player_death" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Called when a campaign is begun
	//-----------------------------------------------------------------------------
	virtual void OnLevelBegin()
	{
		m_KilledByTeammate.RemoveAll();
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

		// No local player? Game over.
		if ( !pLocalPlayer )
		{
			return;
		}

		if ( !Q_strcmp( eventName, "defibrillator_used" ) && ( pLocalPlayer->GetUserID() == eventObj->GetInt( "userid" ) ) )
		{
			const int iIndex = m_KilledByTeammate.Find( eventObj->GetInt( "subject" ) );
			if ( iIndex == m_KilledByTeammate.InvalidIndex() )
			{
				IncrementCount();
			}
		}
		else if ( !Q_strcmp( eventName, "player_death" ) )
		{
			CTerrorPlayer *pAttacker = ToTerrorPlayer( UTIL_PlayerByUserId( eventObj->GetInt( "attacker" ) ) );
			if ( pAttacker && ( TEAM_SURVIVOR == pAttacker->GetTeamNumber() ) )
			{
				// This person was killed by a teammate! No achievement for this kill.
				if ( m_KilledByTeammate.InvalidIndex() == m_KilledByTeammate.Find( eventObj->GetInt( "userid" ) ) )
				{
					m_KilledByTeammate.AddToTail( eventObj->GetInt( "userid" ) );
				}
			}
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountResSurvivorsWithDefib );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountResSurvivorsWithDefib = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_RES_SURVIVORS_WITH_DEFIB" ), &tdNew.iCountResSurvivorsWithDefib, sizeof( tdNew.iCountResSurvivorsWithDefib ) );
		return BaseClass::WriteProgress( pPlayer );
	}

private:
	CUtlVector<int> m_KilledByTeammate;

};
DECLARE_L4D_ACHIEVEMENT( CAchievementResSurvivorsWithDefib, ACHIEVEMENT_L4D_RES_SURVIVORS_WITH_DEFIB, "ACH_RES_SURVIVORS_WITH_DEFIB", 
	10, GAMERSCORE_30, 13, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Revive 10 incapacitated survivors while under the speed boosting effects of adrenaline.
//-----------------------------------------------------------------------------
class CAchievementSpeedReviveWithAdrenaline : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementSpeedReviveWithAdrenaline, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "revive_success", "player_incapacitated" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Called when a campaign is begun
	//-----------------------------------------------------------------------------
	virtual void OnLevelBegin()
	{
		m_IncapByTeammate.RemoveAll();
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

		// No local player? Game over.
		if ( !pLocalPlayer )
		{
			return;
		}

		if ( !Q_strcmp( eventName, "revive_success" ) && ( pLocalPlayer->GetUserID() == eventObj->GetInt( "userid" ) ) )
		{
			CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer( pLocalPlayer );
			const int iIndex = m_IncapByTeammate.Find( eventObj->GetInt( "subject" ) );
			if ( iIndex == m_IncapByTeammate.InvalidIndex() && pTerrorPlayer && pTerrorPlayer->IsAdrenalineActive() )
			{
				IncrementCount();
			}
		}
		else if ( !Q_strcmp( eventName, "player_incapacitated" ) )
		{
			CTerrorPlayer *pAttacker = ToTerrorPlayer( UTIL_PlayerByUserId( eventObj->GetInt( "attacker" ) ) );
			if ( pAttacker && ( TEAM_SURVIVOR == pAttacker->GetTeamNumber() ) )
			{
				// This person was killed by a teammate! No achievement for this kill.
				if ( m_IncapByTeammate.InvalidIndex() == m_IncapByTeammate.Find( eventObj->GetInt( "userid" ) ) )
				{
					m_IncapByTeammate.AddToTail( eventObj->GetInt( "userid" ) );
				}
			}
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountSpeedReviveWithAdrenaline );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountSpeedReviveWithAdrenaline = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_SPEED_REVIVE_WITH_ADRENALINE" ), &tdNew.iCountSpeedReviveWithAdrenaline, sizeof( tdNew.iCountSpeedReviveWithAdrenaline ) );
		return BaseClass::WriteProgress( pPlayer );
	}

private:
	CUtlVector<int> m_IncapByTeammate;

};
DECLARE_L4D_ACHIEVEMENT( CAchievementSpeedReviveWithAdrenaline, ACHIEVEMENT_L4D_SPEED_REVIVE_WITH_ADRENALINE, "ACH_SPEED_REVIVE_WITH_ADRENALINE", 
	10, GAMERSCORE_30, 14, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Deploy an ammo upgrade & have your team use it.
//-----------------------------------------------------------------------------
class CAchievementDeployAmmoUpgrade : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementDeployAmmoUpgrade, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "upgrade_pack_used", "upgrade_pack_added" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
		m_iUpgradeID = -1;
	}

	//-----------------------------------------------------------------------------
	// Purpose: New level 
	//-----------------------------------------------------------------------------
	virtual void OnLevelBegin()
	{
		m_survivorIDs.RemoveAll();
		m_iUpgradeID = -1;
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "upgrade_pack_added" ) )
		{
			if ( m_iUpgradeID == eventObj->GetInt( "upgradeid" ) )
			{
				const int nUserId = eventObj->GetInt( "userid" );
				if ( m_survivorIDs.Find(nUserId) == -1 )
				{
					// A new survivor used our upgrade.
					m_survivorIDs.AddToTail( nUserId );
				}
				if ( m_survivorIDs.Count() == 4 )
				{
					IncrementCount();
				}
			}
		}
		else if ( !Q_stricmp( eventName, "upgrade_pack_used" ) )
		{
			const int nUserId = eventObj->GetInt( "userid" );
			const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nUserId ) )
			{
				// We dropped this upgrade.
				m_iUpgradeID = eventObj->GetInt( "upgradeid" );
				m_survivorIDs.RemoveAll();
			}
		}
	}

private:
	int	m_iUpgradeID;
	CUtlVector<int> m_survivorIDs;

};
DECLARE_L4D_ACHIEVEMENT( CAchievementDeployAmmoUpgrade, ACHIEVEMENT_L4D_DEPLOY_AMMO_UPGRADE, "ACH_DEPLOY_AMMO_UPGRADE", 
	1, GAMERSCORE_15, 15, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );


//-----------------------------------------------------------------------------
// Ignite 50 infected with incendiary ammo.
//-----------------------------------------------------------------------------
class CAchievementIgniteInfectedFireAmmo : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementIgniteInfectedFireAmmo, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "zombie_ignited" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char *eventName, IGameEvent *eventObj )
	{
		const char* strVictimName = eventObj->GetString( "victimname" );
		if ( !Q_stricmp( strVictimName, "Infected" ) && eventObj->GetBool( "fire_ammo" ) )
		{
			IncrementCount();
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountIgniteInfectedFireAmmo );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountIgniteInfectedFireAmmo = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_IGNITE_INFECTED_FIRE_AMMO" ), &tdNew.iCountIgniteInfectedFireAmmo, sizeof( tdNew.iCountIgniteInfectedFireAmmo ) );
		return BaseClass::WriteProgress( pPlayer );
	}

};
DECLARE_L4D_ACHIEVEMENT( CAchievementIgniteInfectedFireAmmo, ACHIEVEMENT_L4D_IGNITE_INFECTED_FIRE_AMMO, "ACH_IGNITE_INFECTED_FIRE_AMMO", 
	50, GAMERSCORE_15, 16, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Kill x zombies w/ a single grenade launcher blast
//-----------------------------------------------------------------------------
class CAchievementKillZombiesGrenadeBlast : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementKillZombiesGrenadeBlast, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "infected_death" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
		m_fNextBlastTime = 0.0f;
		m_iNumBlastedAtOnce = 0;
	}

	//-----------------------------------------------------------------------------
	// Purpose: New level 
	//-----------------------------------------------------------------------------
	virtual void OnLevelBegin()
	{
		m_fNextBlastTime = 0.0f;
		m_iNumBlastedAtOnce = 0;
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		const int nAttacker = eventObj->GetInt( "attacker" );
		const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

		if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nAttacker ) )
		{
			int iWeaponID = eventObj->GetInt( "weapon_id" );
			if ( iWeaponID != WEAPON_GRENADE_LAUNCHER )
				return;

			if ( eventObj->GetBool( "blast" ) )
			{
				const float fCurrentTime = gpGlobals->curtime;

				// If this blast came 1 seconds or more after the last one then we have a new blast event
				if ( fCurrentTime >= m_fNextBlastTime  )
				{
					m_iNumBlastedAtOnce = 1;
					m_fNextBlastTime = fCurrentTime + 1.0f;
				}
				else
				{
					++m_iNumBlastedAtOnce;

					if ( m_iNumBlastedAtOnce >= 15 )
					{
						IncrementCount();
					}
				}
			}
		}
	}

	int m_iNumBlastedAtOnce;
	float m_fNextBlastTime;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementKillZombiesGrenadeBlast, ACHIEVEMENT_L4D_KILL_ZOMBIES_GRENADE_BLAST, "ACH_KILL_ZOMBIES_GRENADE_BLAST", 
	1, GAMERSCORE_20, 17, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Use a bile bomb on a tank.
//-----------------------------------------------------------------------------
class CAchievementBileTank : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementBileTank, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "vomit_bomb_tank" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		const int nAttacker = eventObj->GetInt( "userid" );
		const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

		if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nAttacker ) )
		{
			IncrementCount();
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementBileTank, ACHIEVEMENT_L4D_BILE_A_TANK, "ACH_BILE_A_TANK", 
	1, GAMERSCORE_15, 18, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Kill each uncommon infected.
//-----------------------------------------------------------------------------
class CAchievementKillEveryUncommonInfected : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementKillEveryUncommonInfected, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "infected_death" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );

		static const char *szComponents[] =
		{
			"ceda", "crawler", "undistractable", "clown"
		};		

		static const char *szComponentDisplay[] =
		{
			"#L4D_Gender_CEDA",
			"#L4D_Gender_Crawler",
			"#L4D_Gender_Undistractable",
			"#L4D_Gender_Clown"
		};

		m_pszComponentNames = szComponents;
		m_pszComponentDisplayNames = szComponentDisplay;
		m_iNumComponents = ARRAYSIZE( szComponents );
		SetGoal( m_iNumComponents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		const int nAttackerId = eventObj->GetInt( "attacker" );
		const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

		// We only care about this if we made the kill - we know that this is an Infected 
		if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nAttackerId ) )
		{
			const int nGender = eventObj->GetInt( "gender" );
			const char * pszGenderName = UncommonGenderToString( (gender_t) nGender );
			OnComponentEvent( pszGenderName );
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountKillEveryUncommonInfected );
		SetComponentBits( pTitleData->iCompKillEveryUncommonInfected );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountKillEveryUncommonInfected = GetCount();
		tdNew.iCompKillEveryUncommonInfected = GetComponentBits();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_KILL_EVERY_UNCOMMON_INFECTED" ), &tdNew.iCountKillEveryUncommonInfected, sizeof( tdNew.iCountKillEveryUncommonInfected ) );
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COMP.ACH_KILL_EVERY_UNCOMMON_INFECTED" ), &tdNew.iCompKillEveryUncommonInfected, sizeof( tdNew.iCompKillEveryUncommonInfected ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementKillEveryUncommonInfected, ACHIEVEMENT_L4D_KILL_EVERY_UNCOMMON_INFECTED, "ACH_KILL_EVERY_UNCOMMON_INFECTED",
	4, GAMERSCORE_20, 19, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_HAS_COMPONENTS, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Kill 20 submerged mud men.
//-----------------------------------------------------------------------------
class CAchievementKillSubmergedMudMen : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementKillSubmergedMudMen, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "infected_death" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "infected_death" ) )
		{
			const int nAttackerId = eventObj->GetInt( "attacker" );
			const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

			// We only care about this if we made the kill - we know that this is an Infected 
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nAttackerId ) )
			{
				const bool nSubmerged = eventObj->GetBool( "submerged" );
				const int nGender = eventObj->GetInt( "gender" );
				if ( GENDER_CRAWLER == nGender && nSubmerged )
				{
					IncrementCount();
				}
			}
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountKillSubmergedMudmen );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountKillSubmergedMudmen = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_KILL_SUBMERGED_MUDMEN" ), &tdNew.iCountKillSubmergedMudmen, sizeof( tdNew.iCountKillSubmergedMudmen ) );
		return BaseClass::WriteProgress( pPlayer );
	}

private:

};
DECLARE_L4D_ACHIEVEMENT( CAchievementKillSubmergedMudMen, ACHIEVEMENT_L4D_KILL_SUBMERGED_MUDMEN, "ACH_KILL_SUBMERGED_MUDMEN",
	10, GAMERSCORE_20, 20, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Collect 10 vials of Boomer vomit from infected CEDA agents.
//-----------------------------------------------------------------------------
class CAchievementCollectCEDAVials : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementCollectCEDAVials, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "weapon_pickup" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: New level 
	//-----------------------------------------------------------------------------
	virtual void OnLevelBegin()
	{
		m_agentIDs.RemoveAll();
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "weapon_pickup" ) )
		{
			const int nWeaponID = eventObj->GetInt( "weaponid" );
			if ( nWeaponID != WEAPON_VOMITJAR )
				return;
			if ( eventObj->GetInt( "dropped_by_infected" ) == GENDER_CEDA )
			{
				IncrementCount();
			}
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountCollectCEDAVials );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountCollectCEDAVials = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_COLLECT_CEDA_VIALS" ), &tdNew.iCountCollectCEDAVials, sizeof( tdNew.iCountCollectCEDAVials ) );
		return BaseClass::WriteProgress( pPlayer );
	}

private:
	CUtlVector<int> m_agentIDs;

};
DECLARE_L4D_ACHIEVEMENT( CAchievementCollectCEDAVials, ACHIEVEMENT_L4D_COLLECT_CEDA_VIALS, "ACH_COLLECT_CEDA_VIALS",
	10, GAMERSCORE_15, 21, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );
	
//-----------------------------------------------------------------------------
// Honk a clown's nose.
//-----------------------------------------------------------------------------
class CAchievementHonkAClownsNose : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementHonkAClownsNose, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init()
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "punched_clown" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char* eventName, IGameEvent *eventObj )
	{
		IncrementCount();
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountHonkAClownsNose );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountHonkAClownsNose = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_HONK_A_CLOWNS_NOSE" ), &tdNew.iCountHonkAClownsNose, sizeof( tdNew.iCountHonkAClownsNose ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementHonkAClownsNose, ACHIEVEMENT_L4D_HONK_A_CLOWNS_NOSE, "ACH_HONK_A_CLOWNS_NOSE", 
	10, GAMERSCORE_15, 22, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Using a Molotov, burn a clown leading at least 10 common infected. 
//-----------------------------------------------------------------------------
class CAchievementIncendiaryClownPosse : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementIncendiaryClownPosse, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "molotov_thrown", "zombie_ignited" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );

		m_iNumIgnited = 0;
		m_bClownIgnited = false;
		m_flThrowTime = -30;
	}

	//-----------------------------------------------------------------------------
	// Purpose: New level 
	//-----------------------------------------------------------------------------
	virtual void OnLevelBegin()
	{
		m_iNumIgnited = 0;
		m_bClownIgnited = false;
		m_flThrowTime = -30;
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char *eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "molotov_thrown" ) )
		{
			m_flThrowTime = gpGlobals->curtime;
			m_iNumIgnited = 0;
			m_bClownIgnited = false;
		}
		else if ( !Q_stricmp( eventName, "zombie_ignited" ) )
		{
			if ( !Q_stricmp( eventObj->GetString( "victimname" ), "Infected" ) ) 
			{
				if ( gpGlobals->curtime - m_flThrowTime < 30 )
				{
					// Within 30 seconds of our last molotov throw.
					if ( eventObj->GetInt( "gender" ) == GENDER_CLOWN )
					{
						m_bClownIgnited = true;
					}
					m_iNumIgnited++;
					if ( m_iNumIgnited == 11 && m_bClownIgnited )
					{
						IncrementCount();
					}
				}
			}
		}
	}

public:
	int m_iNumIgnited;
	bool m_bClownIgnited;
	float m_flThrowTime;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementIncendiaryClownPosse, ACHIEVEMENT_L4D_INCENDIARY_CLOWN_POSSE, "ACH_INCENDIARY_CLOWN_POSSE", 
	1, GAMERSCORE_15, 23, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Melee a charger to death while it's charging.
//-----------------------------------------------------------------------------
class CAchievementMeleeACharger : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementMeleeACharger, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "charger_killed" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_strcmp( eventName, "charger_killed" ) )
		{
			int attackerid = eventObj->GetInt( "attacker" );
			C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

			if ( pLocalPlayer && eventObj->GetBool( "melee" ) &&
				 eventObj->GetBool( "charging" ) && ( pLocalPlayer->GetUserID() == attackerid ) )
			{
				IncrementCount();
			}
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementMeleeACharger, ACHIEVEMENT_L4D_MELEE_A_CHARGER, "ACH_MELEE_A_CHARGER", 
	1, GAMERSCORE_15, 24, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Kill a spitter before she spits.
//-----------------------------------------------------------------------------
class CAchievementKillSpitterFast : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementKillSpitterFast, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "spitter_killed", "ability_use"  };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnLevelBegin()
	{
		m_spitterIDs.RemoveAll();
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "ability_use" ) )
		{
			int userid = eventObj->GetInt( "userid" );
			const char* szAbility = eventObj->GetString( "ability" );
			if ( !Q_stricmp( szAbility, "ability_spit" ) )
			{
				if ( m_spitterIDs.Find( userid ) == -1 )
				{
					m_spitterIDs.AddToTail( userid );
				}
			}
		}
		else if ( !Q_stricmp( eventName, "spitter_killed" ) )
		{
			int spitterid = eventObj->GetInt( "userid" );
			int attackerid = eventObj->GetInt( "attacker" );
			C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == attackerid ) )
			{
				if ( m_spitterIDs.Find( spitterid ) == -1 )
				{
					IncrementCount();
				}
			}
			m_spitterIDs.FindAndRemove( spitterid );
		}
	}

public:
	CUtlVector<int> m_spitterIDs;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementKillSpitterFast, ACHIEVEMENT_L4D_KILL_SPITTER_FAST, "ACH_KILL_SPITTER_FAST", 
	1, GAMERSCORE_15, 25, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Save a player from a jockey in a short period of time.
//-----------------------------------------------------------------------------
class CAchievementSavePlayerFromJockeyFast : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementSavePlayerFromJockeyFast, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "jockey_ride_end" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "jockey_ride_end" ) )
		{
			int rescuerid = eventObj->GetInt( "rescuer" );
			C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			float ride_length = eventObj->GetFloat( "ride_length" );
			if ( pLocalPlayer && ( ride_length > 0 ) && ( ride_length <= 2 ) && ( pLocalPlayer->GetUserID() == rescuerid ) )
			{
				IncrementCount();
			}
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementSavePlayerFromJockeyFast, ACHIEVEMENT_L4D_SAVE_PLAYER_FROM_JOCKEY_FAST, "ACH_SAVE_PLAYER_FROM_JOCKEY_FAST",
	1, GAMERSCORE_15, 26, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Campaign 2 Special Achievement
// Beat the stash whacker game.
//-----------------------------------------------------------------------------
class CAchievementStashWhacker : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementStashWhacker, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "stashwhacker_game_won" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "stashwhacker_game_won" ) )
		{
			C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer )
			{
				IncrementCount();
			}
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementStashWhacker, ACHIEVEMENT_L4D_STASH_WHACKER, "ACH_STASH_WHACKER",
	1, GAMERSCORE_15, 27, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Campaign 2 Special Achievement
// TODO: This achievement still needs to be implemented.
//-----------------------------------------------------------------------------
class CAchievementStrongmanGame : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementStrongmanGame, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "strongman_bell_knocked_off" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "strongman_bell_knocked_off" ) )
		{
			int userid = eventObj->GetInt( "userid" );
			C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == userid ) )
			{
				IncrementCount();
			}
		}	
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementStrongmanGame, ACHIEVEMENT_L4D_STRONGMAN_GAME, "ACH_STRONGMAN_GAME",
	1, GAMERSCORE_15, 28, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );


//-----------------------------------------------------------------------------
// Campaign 3 Special Achievement
// Defend yourself at the crashed airliner without any survivors taking damage.
//-----------------------------------------------------------------------------
class CAchievementAirlineFinaleNoDamage : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementAirlineFinaleNoDamage, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "player_hurt_concise", "create_panic_event", "panic_event_finished" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
		m_bEventCreated = false;
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !CTerrorGameRules::IsGenericCooperativeMode() )
			return;

		bool bLevel = !Q_stricmp( m_pAchievementMgr->GetMapName(), "c3m2_swamp" );
		if ( !bLevel || IsFailed() )
			return;

		if ( !Q_stricmp( eventName, "create_panic_event" ) )
		{
			m_bEventCreated = true;
		}
		else if ( !Q_stricmp( eventName, "player_hurt_concise" ) )
		{
			C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
			if ( m_bEventCreated && localPlayer && ( eventObj->GetInt( "userid" ) == localPlayer->GetUserID() ) )
			{
				SetFailed( true );
			}
		}
		else if ( !Q_stricmp( eventName, "panic_event_finished" ) )
		{
			if ( m_bEventCreated && !IsFailed() )
			{
				IncrementCount();
			}
		}
	}

	void OnLevelBegin()
	{
		m_bEventCreated = false;
	}

	virtual bool MustBeAliveToEarn( void )
	{
		return true;
	}

private:
	bool m_bEventCreated;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementAirlineFinaleNoDamage, ACHIEVEMENT_L4D_AIRLINE_FINALE_NO_DAMAGE, "ACH_AIRLINE_FINALE_NO_DAMAGE",
	1, GAMERSCORE_30, 30, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Campaign 4 Special Achievement
// Navigate witch town without killing any witches.
//-----------------------------------------------------------------------------
class CAchievementWitchTownNoWitchKills : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementWitchTownNoWitchKills, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "witch_killed", "player_entered_checkpoint", "round_end" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !CTerrorGameRules::IsGenericCooperativeMode() )
			return;

		bool bLevel = !Q_stricmp( m_pAchievementMgr->GetMapName(), "c4m2_sugarmill_a" );
		if ( !bLevel )
			return;

		if ( !Q_stricmp( eventName, "witch_killed" ) )
		{
			SetFailed( true );
		}
		else if ( !IsFailed() && !Q_strcmp( eventName, "player_entered_checkpoint" ) && !Q_strcmp( "checkpoint_entrance", eventObj->GetString( "doorname" ) ) )
		{
			C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( pLocalPlayer && (pLocalPlayer->GetUserID() == eventObj->GetInt( "userid" )) )
			{
				IncrementCount();
			}
		}
		else if ( !Q_stricmp( eventName, "round_end" ) )
		{
			SetFailed( false );
		}
	}

	virtual void OnLevelBegin()
	{
		SetFailed( false );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementWitchTownNoWitchKills, ACHIEVEMENT_L4D_WITCH_TOWN_NO_WITCH_KILLS, "ACH_WITCH_TOWN_NO_WITCH_KILLS",
	1, GAMERSCORE_30, 31, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Campaign 5 Special Achievement
// Navigate the impound lot without tripping any alarms.
//-----------------------------------------------------------------------------
class CAchievementImpoundLotNoAlarms : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementImpoundLotNoAlarms, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "triggered_car_alarm", "player_entered_checkpoint", "round_end" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !CTerrorGameRules::IsGenericCooperativeMode() )
			return;

		bool bLevel = !Q_stricmp( m_pAchievementMgr->GetMapName(), "c5m3_cemetery" );
		if ( !bLevel )
			return;

		if ( !Q_stricmp( eventName, "triggered_car_alarm" ) )
		{
			SetFailed( true );
		}
		else if ( !IsFailed() && !Q_stricmp( eventName, "player_entered_checkpoint" ) && !Q_stricmp( "checkpoint_entrance", eventObj->GetString( "doorname" ) ) )
		{
			C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( pLocalPlayer && (pLocalPlayer->GetUserID() == eventObj->GetInt( "userid" )) )
			{
				IncrementCount();
			}
		}
		else if ( !Q_stricmp( eventName, "round_end" ) )
		{
			SetFailed( false );
		}
	}

	virtual void OnLevelBegin()
	{
		SetFailed( false );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementImpoundLotNoAlarms, ACHIEVEMENT_L4D_IMPOUND_LOT_NO_ALARMS, "ACH_IMPOUND_LOT_NO_ALARMS",
	1, GAMERSCORE_30, 32, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Campaign 5 Special Achievement
// Cross the bridge in 3 minutes.
//-----------------------------------------------------------------------------
class CAchievementBridgeTimedRun : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementBridgeTimedRun, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "gauntlet_finale_start", "finale_win", "mission_lost" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );

		ResetState();
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !CTerrorGameRules::IsGenericCooperativeMode() )
			return;

		bool bBridgeLevel = !Q_stricmp( m_pAchievementMgr->GetMapName(), "c5m5_bridge" );
		if ( !bBridgeLevel )
			return;

		if ( IsFailed() )
			return;

		if ( !Q_stricmp( eventName, "gauntlet_finale_start" ) )
		{
			m_flFinaleStartTime = gpGlobals->curtime;
		}
		else if ( !Q_stricmp( eventName, "finale_win" ) )
		{
			if ( gpGlobals->curtime - m_flFinaleStartTime < 180.f )
			{
				IncrementCount();
			}
			ResetState();
		}
		else if ( !Q_stricmp( eventName, "mission_lost" ) )
		{
			ResetState();
		}
	}

	virtual void OnLevelBegin()
	{
		ResetState();
	}

	void ResetState()
	{
		m_flFinaleStartTime = 0.f;
		SetFailed( false );
	}

	virtual bool MustBeAliveToEarn( void )
	{
		return true;
	}

private:
	float	m_flFinaleStartTime;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementBridgeTimedRun, ACHIEVEMENT_L4D_BRIDGE_TIMED_RUN, "ACH_BRIDGE_TIMED_RUN",
	1, GAMERSCORE_30, 33, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: Implements the achievement for leaving a saferoom, rescuing a fellow
//          Survivor and returning to the saferoom: 
//              ACHIEVEMENT_L4D_VS_LEAVE_SAFE_ROOM_DEFIB_TEAMMATE
//-----------------------------------------------------------------------------
class CAchievementLeaveSaferoomToDefib : public CLeft4DeadCompetitiveAchievement
{
	DECLARE_CLASS( CAchievementLeaveSaferoomToDefib, CLeft4DeadCompetitiveAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "defibrillator_used", "player_entered_checkpoint", "player_death" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void ResetState()
	{
		m_bEnteredSaferoom = false;
		m_KilledByTeammate.RemoveAll();
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !CTerrorGameRules::IsVersusMode() )
			return;

		C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

		// No local player? Game over.
		if ( !pLocalPlayer )
		{
			return;
		}

		// Only count it when the they enter the end checkpoint. Check the door name.
		if ( !Q_strcmp( eventName, "player_entered_checkpoint" ) && !Q_strcmp( "checkpoint_entrance", eventObj->GetString( "doorname" ) ) )
		{
			if ( pLocalPlayer->GetUserID() == eventObj->GetInt( "userid" ) )
			{
				// Mark that we entered the saferoom
				m_bEnteredSaferoom = true;
			}
		}
		else if ( !Q_strcmp( eventName, "defibrillator_used" ) && m_bEnteredSaferoom && ( pLocalPlayer->GetUserID() == eventObj->GetInt( "userid" ) ) )
		{
			// If the survivor we defibbed isn't someone killed by a team mate, grant the achievement.
			const int iIndex = m_KilledByTeammate.Find( eventObj->GetInt( "subject" ) );
			if ( iIndex == m_KilledByTeammate.InvalidIndex() )
			{
				IncrementCount();
			}
		}
		else if ( !Q_strcmp( eventName, "player_death" ) )
		{
			CTerrorPlayer *pAttacker = ToTerrorPlayer( UTIL_PlayerByUserId( eventObj->GetInt( "attacker" ) ) );

			if ( pAttacker && ( TEAM_SURVIVOR == pAttacker->GetTeamNumber() ) )
			{
				// This person was killed by a teammate so they will not get added to the revived list if they are revived later
				if ( m_KilledByTeammate.InvalidIndex() == m_KilledByTeammate.Find( eventObj->GetInt( "userid" ) ) )
				{
					m_KilledByTeammate.AddToTail( eventObj->GetInt( "userid" ) );
				}
			}
		}
	}

	bool m_bEnteredSaferoom;
	CUtlVector<int> m_KilledByTeammate;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementLeaveSaferoomToDefib, ACHIEVEMENT_L4D_VS_LEAVE_SAFE_ROOM_DEFIB_TEAMMATE, "ACH_VS_LEAVE_SAFE_ROOM_DEFIB_TEAMMATE", 
	1, GAMERSCORE_20, 34, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_VERSUS, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CAchievementWinATeamVsTeamGame : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementWinATeamVsTeamGame, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "scavenge_match_finished", "versus_match_finished" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !TerrorGameRules()->IsTeamOnTeamMode() )
			return;

		C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !pLocalPlayer )
			return;

		int iTeam = pLocalPlayer->GetVersusTeam();
		int iWinners = eventObj->GetInt("winners");
		if ( iTeam == iWinners ) 
		{
			IncrementCount();
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementWinATeamVsTeamGame, ACHIEVEMENT_L4D_VS_FORM_PARTY_AND_WIN_4V4, "ACH_VS_FORM_PARTY_AND_WIN_4V4", 
	1, GAMERSCORE_15, 35, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_VERSUS, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: As the Jockey, ride another player for more than 12 seconds.
//-----------------------------------------------------------------------------
class CAchievementVsJockeyLongRide : public CLeft4DeadCompetitiveAchievement
{
	DECLARE_CLASS( CAchievementVsJockeyLongRide, CLeft4DeadCompetitiveAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "jockey_ride", "jockey_ride_end" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void ResetState()
	{
		m_flRideStart = 0;
	}

	virtual void RoundEnd()
	{
		// If the scoreboard starts and we're still riding check to see if we got it.
		if ( (m_flRideStart > 0) && ((gpGlobals->curtime-m_flRideStart) >= 12) )
		{
			IncrementCount();
		}

		BaseClass::RoundEnd();
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : *event - Game event.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "jockey_ride" ) )
		{
			int jockey_id = eventObj->GetInt( "userid" );
			C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == jockey_id ) )
			{
				m_flRideStart = gpGlobals->curtime;
			}
		}
		else if ( !Q_stricmp( eventName, "jockey_ride_end" ) )
		{
			// If the ride ends before the match ends...
			int jockey_id = eventObj->GetInt( "userid" );
			C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

			float ride_length = eventObj->GetFloat( "ride_length" );
			if ( pLocalPlayer && ( ride_length >= 12 ) && ( pLocalPlayer->GetUserID() == jockey_id ) )
			{
				IncrementCount();
			}
			ResetState();
		}
	}

	float m_flRideStart;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementVsJockeyLongRide, ACHIEVEMENT_L4D_VS_JOCKEY_LONG_RIDE, "ACH_VS_JOCKEY_LONG_RIDE", 
	1, GAMERSCORE_15, 36, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_VERSUS, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: As the Jockey, ride the survivors twice in a single life.
//-----------------------------------------------------------------------------
class CAchievementVsJockeyTwoPlayers : public CLeft4DeadCompetitiveAchievement
{
	DECLARE_CLASS( CAchievementVsJockeyTwoPlayers, CLeft4DeadCompetitiveAchievement );

protected:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "jockey_ride", "jockey_killed" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void ResetState()
	{
		m_iRides = 0;
	}

	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char *eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "jockey_killed" ) )
		{
			ResetState();
		}
		else if ( !Q_stricmp( eventName, "jockey_ride" ) )
		{
			m_iRides++;

			if ( m_iRides == 2 )
			{
				IncrementCount();
			}
		}
	}

int	m_iRides;

};
DECLARE_L4D_ACHIEVEMENT( CAchievementVsJockeyTwoPlayers, ACHIEVEMENT_L4D_VS_JOCKEY_TWO_PLAYERS, "ACH_VS_JOCKEY_TWO_PLAYERS", 
	1, GAMERSCORE_15, 37, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_UNASSIGNED, ACH_GAME_MODE_VERSUS, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: As the Jockey, ride another player and steer them into a Spitter's acid patch.
//-----------------------------------------------------------------------------
class CAchievementVsJockeyIntoAcid : public CLeft4DeadCompetitiveAchievement
{
	DECLARE_CLASS( CAchievementVsJockeyIntoAcid, CLeft4DeadCompetitiveAchievement );

protected:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "jockey_ride", "jockey_ride_end", "entered_spit" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void ResetState()
	{
		m_iRidingVictim = -1;
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "jockey_ride" ) )
		{
			int jockey_id = eventObj->GetInt( "userid" );
			C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == jockey_id ) )
			{
				m_iRidingVictim = eventObj->GetInt( "victim" );
			}
		}
		else if ( !Q_stricmp( eventName, "jockey_ride_end" ) )
		{
			int jockey_id = eventObj->GetInt( "userid" );
			C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == jockey_id ) )
			{
				ResetState();
			}
		}
		else if ( !Q_stricmp( eventName, "entered_spit" ) )
		{
			int victim_id = eventObj->GetInt( "userid" );
			if ( victim_id == m_iRidingVictim )
			{
				IncrementCount();
			}
		}
	}

int	m_iRidingVictim;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementVsJockeyIntoAcid, ACHIEVEMENT_L4D_VS_JOCKEY_INTO_ACID, "ACH_VS_JOCKEY_INTO_ACID", 
	1, GAMERSCORE_20, 38, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_VERSUS, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: As the Spitter, hit every survivor with a single acid patch.
//-----------------------------------------------------------------------------
class CAchievementVsSpitOnEnemyTeam : public CLeft4DeadCompetitiveAchievement
{
	DECLARE_CLASS( CAchievementVsSpitOnEnemyTeam, CLeft4DeadCompetitiveAchievement );

protected:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "spit_burst", "entered_spit" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "spit_burst" ) )
		{
			int spitter_id = eventObj->GetInt( "userid" );
			C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == spitter_id ) )
			{
				ResetState();
				bLocalSpit = true;
			}
			else
			{
				bLocalSpit = false;
			}
		}
		else if ( !Q_stricmp( eventName, "entered_spit" ) && bLocalSpit )
		{
			int victim_id = eventObj->GetInt( "userid" );
			if ( !m_survivorIDs.HasElement( victim_id ) )
			{
				m_survivorIDs.AddToTail( victim_id );
			}
			if ( m_survivorIDs.Count() == 4 )
			{
				IncrementCount();
			}
		}
	}

	virtual void ResetState()
	{
		bLocalSpit = false;
		m_survivorIDs.RemoveAll();
	}

	bool			bLocalSpit;
	CUtlVector<int> m_survivorIDs;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementVsSpitOnEnemyTeam, ACHIEVEMENT_L4D_VS_SPIT_ON_ENEMY_TEAM, "ACH_VS_SPIT_ON_ENEMY_TEAM", 
	1, GAMERSCORE_15, 39, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_VERSUS, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: As the Spitter, spit on a survivor being choked by a smoker.
//-----------------------------------------------------------------------------
class CAchievementVsSpitOnSmokeredPlayer : public CLeft4DeadCompetitiveAchievement
{
	DECLARE_CLASS( CAchievementVsSpitOnSmokeredPlayer, CLeft4DeadCompetitiveAchievement );

protected:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "spit_burst", "entered_spit", "choke_start", "choke_end" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void ResetState()
	{
		m_chokedIDs.RemoveAll();
		bLocalSpit = false;
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "choke_start" ) )
		{
			int victim_id = eventObj->GetInt( "victim" );
			if ( m_chokedIDs.Find( victim_id ) == -1 )
			{
				m_chokedIDs.AddToTail( victim_id );
			}
		}
		else if ( !Q_stricmp( eventName, "choke_end" ) )
		{
			int victim_id = eventObj->GetInt( "victim" );
			m_chokedIDs.FindAndRemove( victim_id );
		}
		else if ( !Q_stricmp( eventName, "spit_burst" ) )
		{
			int spitter_id = eventObj->GetInt( "userid" );
			C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == spitter_id ) )
			{
				bLocalSpit = true;
			}
			else
			{
				bLocalSpit = false;
			}
		}
		else if ( !Q_stricmp( eventName, "entered_spit" ) && bLocalSpit )
		{
			int victim_id = eventObj->GetInt( "userid" );
			if ( m_chokedIDs.Find( victim_id ) != -1 )
			{
				IncrementCount();
			}
		}
	}

	bool			bLocalSpit;
	CUtlVector<int> m_chokedIDs;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementVsSpitOnSmokeredPlayer, ACHIEVEMENT_L4D_VS_SPIT_ON_SMOKERED_PLAYER, "ACH_VS_SPIT_ON_SMOKERED_PLAYER", 
	1, GAMERSCORE_15, 40, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_VERSUS, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: As the Charger, bowl through the entire enemy team in a single charge.
//-----------------------------------------------------------------------------
class CAchievementVsBowlEnemyTeam : public CLeft4DeadCompetitiveAchievement
{
	DECLARE_CLASS( CAchievementVsBowlEnemyTeam, CLeft4DeadCompetitiveAchievement );

protected:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "charger_charge_start", "charger_carry_start", "charger_impact" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void ResetState()
	{
		m_survivorIDs.RemoveAll();
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "charger_charge_start" ) )
		{
			const int nChargerId = eventObj->GetInt( "userid" );
			const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nChargerId ) )
			{
				m_survivorIDs.RemoveAll();
			}
		}
		else if ( !Q_stricmp( eventName, "charger_impact" ) || !Q_stricmp( eventName, "charger_carry_start" ) )
		{
			const int nChargerId = eventObj->GetInt( "userid" );
			const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nChargerId ) )
			{
				const int nVictimId = eventObj->GetInt( "victim" );
				if ( m_survivorIDs.Find(nVictimId) == -1 )
				{
					m_survivorIDs.AddToTail( nVictimId );
				}
				if ( m_survivorIDs.Count() == 4 )
				{
					IncrementCount();
				}
			}
		}
	}

private:
	CUtlVector<int> m_survivorIDs;

};
DECLARE_L4D_ACHIEVEMENT( CAchievementVsBowlEnemyTeam, ACHIEVEMENT_L4D_VS_BOWL_ENEMY_TEAM, "ACH_VS_BOWL_ENEMY_TEAM", 
	1, GAMERSCORE_20, 41, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_VERSUS, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: As the Charger, grab a Survivor and smash them into the ground for a solid 15 seconds.
//-----------------------------------------------------------------------------
class CAchievementVsChargerGroundSmash : public CLeft4DeadCompetitiveAchievement
{
	DECLARE_CLASS( CAchievementVsChargerGroundSmash, CLeft4DeadCompetitiveAchievement );

protected:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "charger_pummel_start", "charger_pummel_end" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void ResetState()
	{
		m_victimID = -1;
		m_flPummelStartTime = 0;
	}

	virtual void RoundEnd()
	{
		const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
		if ( pLocalPlayer && (m_victimID > -1) && (m_flPummelStartTime > 0) )
		{
			// We were pummeling when the round ended.
			if ( !IsFailed() && (gpGlobals->curtime - m_flPummelStartTime > 15.f) )
			{
				IncrementCount();
				return;
			}
		}

		BaseClass::RoundEnd();
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "charger_pummel_start" ) )
		{
			const int nChargerId = eventObj->GetInt( "userid" );
			const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nChargerId ) )
			{
				m_flPummelStartTime = gpGlobals->curtime;
				m_victimID = eventObj->GetInt( "victim" );
			}
		}
		else if ( !Q_stricmp( eventName, "charger_pummel_end" ) )
		{
			const int nChargerId = eventObj->GetInt( "userid" );
			const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nChargerId ) )
			{
				if ( !IsFailed() && (m_victimID == eventObj->GetInt( "victim" )) && (gpGlobals->curtime - m_flPummelStartTime > 15.f) )
				{
					IncrementCount();
				}
				ResetState();
			}
		}
	}

private:
	int m_victimID;
	float m_flPummelStartTime;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementVsChargerGroundSmash, ACHIEVEMENT_L4D_VS_CHARGER_GROUND_SMASH, "ACH_VS_CHARGER_GROUND_SMASH", 
	1, GAMERSCORE_20, 42, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_VERSUS, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: As the Charger, grab a Survivor and carry them 30 yards.
//-----------------------------------------------------------------------------
class CAchievementVsChargerLongCarry : public CLeft4DeadCompetitiveAchievement
{
	DECLARE_CLASS( CAchievementVsChargerLongCarry, CLeft4DeadCompetitiveAchievement );

protected:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "charger_carry_start", "charger_carry_end" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void ResetState()
	{
		m_victimID = -1;
		m_vecCarryStart = Vector(0,0,0);
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "charger_carry_start" ) )
		{
			const int nChargerId = eventObj->GetInt( "userid" );
			const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nChargerId ) )
			{
				m_vecCarryStart = pLocalPlayer->GetAbsOrigin();
				m_victimID = eventObj->GetInt( "victim" );
			}
		}
		else if ( !Q_stricmp( eventName, "charger_carry_end" ) )
		{
			const int nChargerId = eventObj->GetInt( "userid" );
			const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nChargerId ) && !IsFailed() )
			{
				if ( m_victimID == eventObj->GetInt( "victim" ) )
				{
					Vector vecCarry = m_vecCarryStart - pLocalPlayer->GetAbsOrigin();
					float flDist = vecCarry.Length2D();
					if ( flDist > 1000 )
					{
						IncrementCount();
					}
				}
			}
		}
	}

private:
	int m_victimID;
	Vector m_vecCarryStart;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementVsChargerLongCarry, ACHIEVEMENT_L4D_VS_CHARGER_LONG_CARRY, "ACH_VS_CHARGER_LONG_CARRY", 
	1, GAMERSCORE_15, 43, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_VERSUS, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: Implements the achievement for getting at least one bronze medal
//			L4D_ACHIEVEMENT_GET_ONE_BRONZE
//-----------------------------------------------------------------------------
class CAchievementGetMedalWithOnlyMelee : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementGetMedalWithOnlyMelee, CLeft4DeadAchievement );

protected:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "survival_goal_reached", "non_melee_fired", "survival_round_start" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual bool MustBeAliveToEarn( void )
	{
		return true;
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !TerrorGameRules()->IsSurvivalMode() )
			return;

		if ( !Q_stricmp( eventName, "survival_round_start" ) )
		{
			SetFailed( false );
			return;
		}
	}

	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char* eventName, IGameEvent *eventObj )
	{
		if ( !TerrorGameRules()->IsSurvivalMode() )
			return;

		if ( !Q_stricmp( eventName, "non_melee_fired" ) )
		{
			// They fired a non-melee weapon. We're done.
			SetFailed( true );
			return;
		}

		if ( !Q_stricmp( eventName, "survival_goal_reached" ) )
		{
			C_TerrorPlayer *pLocalTerrorPlayer = (C_TerrorPlayer*)localPlayer;
			if ( !pLocalTerrorPlayer || !pLocalTerrorPlayer->WasPresentAtSurvivalStart() )
				return;

			if ( IsFailed() )
				return;

			// Removed the medal requirement. Just have to reach the bronze timer.
			const char *pszGoalName = eventObj->GetString( "goalname" );
			if ( !Q_stricmp( pszGoalName, "nomedal" ) || !Q_stricmp( pszGoalName, "medal" ) )
			{
				IncrementCount();
			}
		}	
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementGetMedalWithOnlyMelee, ACHIEVEMENT_L4D_SURVIVAL_GET_MEDAL_MELEE_ONLY, "ACH_SURVIVAL_GET_MEDAL_MELEE_ONLY", 
	1, GAMERSCORE_15, 44, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_SURVIVAL, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CAchievementWinAScavengeGame : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementWinAScavengeGame, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "scavenge_match_finished" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !pLocalPlayer )
			return;

		int iTeam = pLocalPlayer->GetVersusTeam();
		int iWinners = eventObj->GetInt("winners");
		if ( iTeam == iWinners ) 
		{
			IncrementCount();
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementWinAScavengeGame, ACHIEVEMENT_L4D_SCAVENGE_WIN_A_GAME, "ACH_SCAVENGE_WIN_A_GAME", 
	1, GAMERSCORE_15, 45, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_SCAVENGE, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Cap X gas cans in Scavenge
//-----------------------------------------------------------------------------
class CAchievementScavengeCapGrind : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementScavengeCapGrind, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "gascan_pour_completed" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char* eventName, IGameEvent *eventObj )
	{
		if ( !CTerrorGameRules::IsScavengeMode() )
			return;

		if ( !Q_stricmp( eventName, "gascan_pour_completed" ) )
		{
			IncrementCount();
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountScavengeCollectCanGrind );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountScavengeCollectCanGrind = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_SCAVENGE_COLLECT_CAN_GRIND" ), &tdNew.iCountScavengeCollectCanGrind, sizeof( tdNew.iCountScavengeCollectCanGrind ) );
		return BaseClass::WriteProgress( pPlayer );
	}

private:

};
DECLARE_L4D_ACHIEVEMENT( CAchievementScavengeCapGrind, ACHIEVEMENT_L4D_SCAVENGE_COLLECT_CAN_GRIND, "ACH_SCAVENGE_COLLECT_CAN_GRIND",
	100, GAMERSCORE_20, 46, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_UNASSIGNED, ACH_GAME_MODE_SCAVENGE, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Collect every gas can in a Scavenge match.
//-----------------------------------------------------------------------------
class CAchievementScavengeCollectAllCans : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementScavengeCollectAllCans, CLeft4DeadAchievement );

public:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "scavenge_round_start", "gascan_pour_completed" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
		m_iCansCapped = 0;
	}

	virtual void OnLevelBegin()
	{
		m_iCansCapped = 0;
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !pLocalPlayer )
			return;

		if ( !CTerrorGameRules::IsScavengeMode() )
			return;

		if ( !Q_stricmp( eventName, "scavenge_round_start" ) )
		{
			m_iCansCapped = 0;
		}
		else if ( !Q_stricmp( eventName, "gascan_pour_completed" ) )
		{
			CTerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByUserId( eventObj->GetInt( "userid" ) ) );
			if ( pPlayer && (pPlayer->GetTeamNumber() == pLocalPlayer->GetTeamNumber()) )
			{
				m_iCansCapped++;
				if ( m_iCansCapped == 15 )
				{
					IncrementCount();
				}
			}
		}
	}

private:
	int	m_iCansCapped;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementScavengeCollectAllCans, ACHIEVEMENT_L4D_SCAVENGE_COLLECT_ALL_CANS, "ACH_SCAVENGE_COLLECT_ALL_CANS",
	1, GAMERSCORE_20, 47, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_SCAVENGE, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Prevent the enemy team from collecting any cans in a game of Scavenge.
//-----------------------------------------------------------------------------
class CAchievementScavengeShutOut : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementScavengeShutOut, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "scavenge_round_start", "scavenge_round_finished", "scavenge_round_halftime", "scavenge_match_finished", "gascan_pour_completed" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !pLocalPlayer )
			return;

		if ( !CTerrorGameRules::IsScavengeMode() )
			return;

		if ( !Q_stricmp( eventName, "gascan_pour_completed" ) )
		{
			// Can't get the achievement if the enemy team capped a can.
			SetFailed( true );
		}
		else if ( !Q_stricmp( eventName, "scavenge_round_start" ) )
		{
			if ( pLocalPlayer->GetTeamNumber() == TEAM_SURVIVOR )
			{
				SetFailed( true );
			}
			else
			{
				SetFailed( false );
			}
		}
		else if ( !IsFailed() && (!Q_stricmp( eventName, "scavenge_round_finished" ) || !Q_stricmp( eventName, "scavenge_round_halftime" ) || !Q_stricmp( eventName, "scavenge_match_finished" )) )
		{
			IncrementCount();
		}
	}

	virtual void OnCampaignBegin() 
	{
		BaseClass::OnCampaignBegin();
		SetFailed( true );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementScavengeShutOut, ACHIEVEMENT_L4D_SCAVENGE_SHUT_OUT, "ACH_SCAVENGE_SHUT_OUT",
	1, GAMERSCORE_15, 48, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_SCAVENGE, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// As an Infected, make a survivor drop a can can during overtime.
//-----------------------------------------------------------------------------
class CAchievementScavengeMakeSurvivorDropCan : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementScavengeMakeSurvivorDropCan, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "scavenge_round_start", "begin_scavenge_overtime", "gas_can_forced_drop", "scavenge_round_finished", "scavenge_round_halftime" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
		m_bIsOvertime = false;
	}

	virtual void OnLevelBegin()
	{
		m_bIsOvertime = false;
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !pLocalPlayer )
			return;

		if ( !CTerrorGameRules::IsScavengeMode() )
			return;

		if ( m_bIsOvertime && !Q_stricmp( eventName, "gas_can_forced_drop" ) )
		{
			if ( eventObj->GetInt( "userid" ) == pLocalPlayer->GetUserID() )
			{
				IncrementCount();
			}
		}
		else if ( !Q_stricmp( eventName, "begin_scavenge_overtime" ) )
		{
			m_bIsOvertime = true;
		}
		else if ( !Q_stricmp( eventName, "scavenge_round_finished" ) || !Q_stricmp( eventName, "scavenge_round_start" ) || !Q_stricmp( eventName, "scavenge_round_halftime" ) )
		{
			m_bIsOvertime = false;
		}
	}
private:
	bool	m_bIsOvertime;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementScavengeMakeSurvivorDropCan, ACHIEVEMENT_L4D_SCAVENGE_MAKE_SURVIVOR_DROP_CAN, "ACH_SCAVENGE_MAKE_SURVIVOR_DROP_CAN",
	1, GAMERSCORE_15, 49, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_SCAVENGE, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// As an Infected, make the Survivors to drop gas cans 25 times.
//-----------------------------------------------------------------------------
class CAchievementScavengeCanDropGrind : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementScavengeCanDropGrind, CLeft4DeadAchievement );

public:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "gas_can_forced_drop" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char* eventName, IGameEvent *eventObj )
	{
		if ( !CTerrorGameRules::IsScavengeMode() )
			return;

		IncrementCount();
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountScavengeCanDropGrind );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountScavengeCanDropGrind = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_SCAVENGE_CAN_DROP_GRIND" ), &tdNew.iCountScavengeCanDropGrind, sizeof( tdNew.iCountScavengeCanDropGrind ) );
		return BaseClass::WriteProgress( pPlayer );
	}

};
DECLARE_L4D_ACHIEVEMENT( CAchievementScavengeCanDropGrind, ACHIEVEMENT_L4D_SCAVENGE_CAN_DROP_GRIND, "ACH_SCAVENGE_CAN_DROP_GRIND",
	25, GAMERSCORE_20, 50, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_UNASSIGNED, ACH_GAME_MODE_SCAVENGE, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: ASSET ACHIEVEMENT FOR THE MED KIT
// Survive every campaign on any skill level.
//-----------------------------------------------------------------------------
class CAchievementSurviveAllAnyDifficulty : public CBaseAchievementSurviveAllAtDifficulty
{
	DECLARE_CLASS( CAchievementSurviveAllAnyDifficulty, CBaseAchievementSurviveAllAtDifficulty );
public:
	virtual void Init() 
	{
		m_iDifficulty = DIFFICULTY_NORMAL;
		BaseClass::Init();
	}

	virtual void OnDifficultyChanged( int iNewDifficulty, int oldDifficulty  ) 
	{
		// Allow difficulty changes for this achievement.
	}

	virtual void OnCampaignEnd( const char *pcMapName, int nDifficulty )
	{
		if ( !TerrorGameRules()->IsGenericCooperativeMode() )
			return;

		C_TerrorPlayer *pTerrorPlayer = ToTerrorPlayer( C_BasePlayer::GetLocalPlayer() );

		if ( !IsFailed() && pTerrorPlayer && !pTerrorPlayer->IsIncapacitated() && pTerrorPlayer->IsAlive() )
		{
			OnComponentEvent( pcMapName );
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		// This is now sync'd by other achievements.
		/*
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountBeatCampaignsAnyMode );
		SetComponentBits( pTitleData->iCompBeatCampaignsAnyMode );
		*/
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountBeatCampaignsAnyMode = GetCount();
		tdNew.iCompBeatCampaignsAnyMode = GetComponentBits();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ASSET_MED_KIT" ), &tdNew.iCountBeatCampaignsAnyMode, sizeof( tdNew.iCountBeatCampaignsAnyMode ) );
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COMP.ASSET_MED_KIT" ), &tdNew.iCompBeatCampaignsAnyMode, sizeof( tdNew.iCompBeatCampaignsAnyMode ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementSurviveAllAnyDifficulty, ACHIEVEMENT_L4D_BEAT_CAMPAIGNS_ANY_MODE, "ASSET_MED_KIT", 
	5, GAMERSCORE_0, 51, "MEDKIT", ACH_SAVE_GLOBAL | ACH_HAS_COMPONENTS, TEAM_SURVIVOR, ACH_GAME_MODE_ASSET, ACH_DLC_REQUIRED_BASE );


//-----------------------------------------------------------------------------
// Purpose: ASSET ACHIEVEMENT FOR THE ZOMBIE HAND SHIRT
// Kill 10,000 zombies.
//-----------------------------------------------------------------------------
class CAchievementKillThenThousandZombies : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementKillThenThousandZombies, CLeft4DeadAchievement );
public:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "infected_death" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "infected_death" ) )
		{
			const int nAttackerId = eventObj->GetInt( "attacker" );
			const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

			// We only care about this if we made the kill - we know that this is an Infected 
			if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == nAttackerId ) )
			{
				IncrementCount();
			}
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountKillTenThousandZombies );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountKillTenThousandZombies = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ASSET_PIPE_BOMB" ), &tdNew.iCountKillTenThousandZombies, sizeof( tdNew.iCountKillTenThousandZombies ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementKillThenThousandZombies, ACHIEVEMENT_L4D_KILL_TEN_THOUSAND_ZOMBIES, "ASSET_ZOMBIE_HAND_SHIRT", 
	10000, GAMERSCORE_0, 52, "ZOMBIEHANDSHIRT", ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_ASSET, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: ASSET ACHIEVEMENT FOR THE DEPECHE MODE SHIRT
// Rescue Gnome Chompski.
//-----------------------------------------------------------------------------
class CAchievementGnomeRescueAsset : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementGnomeRescueAsset, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "finale_win" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !CTerrorGameRules::IsGenericCooperativeMode() )
			return;

		if ( !!Q_stricmp( eventName, "finale_win" ) )
			return;

		C_TerrorPlayer *pTerrorPlayer = ToTerrorPlayer( C_BasePlayer::GetLocalPlayer() );
		if ( ( 0 == V_strncmp( m_pAchievementMgr->GetMapName(), "c2m5_concert", V_strlen( "c2m5_concert" ) ) ) && !IsFailed() && pTerrorPlayer )
		{
			// Does one of the players have the gnome?
			for ( int i=0; i < MAX_PLAYERS; i++ )
			{
				CTerrorPlayer *pTPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
				if ( !pTPlayer )
					continue;

				CTerrorWeapon *pTWeapon = pTPlayer->GetActiveTerrorWeapon();
				if ( !pTWeapon )
					continue;

				if ( pTWeapon->GetWeaponID() == WEAPON_GNOME )
				{
					IncrementCount();
					return;
				}
			}
		}
	}
	
public:
	void AwardIncrement()
	{
		IncrementCount();
	}
	
};
DECLARE_L4D_ACHIEVEMENT( CAchievementGnomeRescueAsset, ACHIEVEMENT_L4D_GNOME_RESCUE_ASSET, "ASSET_DEPECHE_MODE_SHIRT",
	1, GAMERSCORE_0, 53, "DEPECHEMODESHIRT", ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_ASSET, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Campaign 2 Special Achievement
// Rescue Gnome Chompski from the carnival.
//-----------------------------------------------------------------------------
class CAchievementGnomeRescue : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementGnomeRescue, CLeft4DeadAchievement );
	
protected:
	
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "finale_win" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}
	
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !CTerrorGameRules::IsGenericCooperativeMode() )
			return;
		
		if ( !!Q_stricmp( eventName, "finale_win" ) )
			return;
		
		C_TerrorPlayer *pTerrorPlayer = ToTerrorPlayer( C_BasePlayer::GetLocalPlayer() );
		if ( ( 0 == V_strncmp( m_pAchievementMgr->GetMapName(), "c2m5_concert", V_strlen( "c2m5_concert" ) ) ) && !IsFailed() && pTerrorPlayer )
		{
			// Does one of the players have the gnome?
			for ( int i=0; i < MAX_PLAYERS; i++ )
			{
				CTerrorPlayer *pTPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
				if ( !pTPlayer )
					continue;
				
				CTerrorWeapon *pTWeapon = pTPlayer->GetActiveTerrorWeapon();
				if ( !pTWeapon )
					continue;
				
				if ( pTWeapon->GetWeaponID() == WEAPON_GNOME )
				{
					IncrementCount();
					return;
				}
			}
		}
	}
	
	virtual void CheckAssetAwards( int nSlotId )
	{
		if ( IsPC() )
			return;
		
		if ( IsAchieved() )
		{
			// If we are achieved, but the gnome award isn't, then set the gnome award as having been achieved.
			CBaseAchievement* pAchievement = m_pAchievementMgr->GetAchievementByID( ACHIEVEMENT_L4D_GNOME_RESCUE_ASSET, nSlotId );
			if ( pAchievement && !pAchievement->IsAchieved() )
			{
				m_pAchievementMgr->CheckSignInState( false ); // Local user isn't resolvable, but we know we are signed in (our caller checks).
				((CAchievementGnomeRescueAsset *)pAchievement)->AwardIncrement();
				m_pAchievementMgr->CheckSignInState( true );
			}
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementGnomeRescue, ACHIEVEMENT_L4D_GNOME_RESCUE, "ACH_GNOME_RESCUE",
						1, GAMERSCORE_30, 29, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );


//-----------------------------------------------------------------------------
// Purpose: ASSET ACHIEVEMENT FOR THE BULL SHIFTERS SHIRT
// Win 10 games of Versus.
//-----------------------------------------------------------------------------
class CAchievementWin10Versus : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementWin10Versus, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "versus_match_finished" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !pLocalPlayer )
			return;

		int iTeam = pLocalPlayer->GetVersusTeam();
		int iWinners = eventObj->GetInt("winners");
		if ( iTeam == iWinners ) 
		{
			IncrementCount();
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountWinVersusMatches );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountWinVersusMatches = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ASSET_FRYING_PAN" ), &tdNew.iCountWinVersusMatches, sizeof( tdNew.iCountWinVersusMatches ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementWin10Versus, ACHIEVEMENT_L4D_WIN_10_VERSUS, "ASSET_BULL_SHIFTERS_SHIRT", 
	10, GAMERSCORE_0, 54, "BULLSHIFTERSSHIRT", ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_ASSET, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Purpose: ASSET ACHIEVEMENT FOR THE LEFT 4 DEAD 2 SHIRT
// Win 10 games of Scavenge.
//-----------------------------------------------------------------------------
class CAchievementWin10ScavengeAsset : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementWin10ScavengeAsset, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "scavenge_match_finished" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !pLocalPlayer )
			return;

		int iTeam = pLocalPlayer->GetVersusTeam();
		int iWinners = eventObj->GetInt("winners");
		if ( iTeam == iWinners ) 
		{
			IncrementCount();
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountWinScavengerMatches );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountWinScavengerMatches = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ASSET_GAS_CAN" ), &tdNew.iCountWinScavengerMatches, sizeof( tdNew.iCountWinScavengerMatches ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementWin10ScavengeAsset, ACHIEVEMENT_L4D_WIN_10_SCAVENGE, "ASSET_LEFT_4_DEAD_2_SHIRT", 
	10, GAMERSCORE_0, 55, "LEFT4DEAD2SHIRT", ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_ASSET, ACH_DLC_REQUIRED_BASE );


//=============================================================================
// DLC 1 Achievements
//=============================================================================

//-----------------------------------------------------------------------------
// Survive Campaign 6
//-----------------------------------------------------------------------------
class CAchievementSurviveThePassing : public CAchievementSurviveCampaign
{
	DECLARE_CLASS( CAchievementSurviveThePassing, CAchievementSurviveCampaign );

public:
	CAchievementSurviveThePassing()
	{
		m_strFinaleMapName = "c6m3_port";
	}

	virtual void CheckAssetAwards( int nSlotId )
	{
		// Don't mess with the medkit fixup happening in CAchievementSurviveCampaign
		return;
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementSurviveThePassing, ACHIEVEMENT_L4D_SURVIVE_THE_PASSING, "ACH_SURVIVE_THE_PASSING", 
	1, GAMERSCORE_20, 56, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_DLC1, ACH_DLC_REQUIRED_DLC1 );


//-----------------------------------------------------------------------------
// Purpose: As the Charger, carry a player through some number of chairs in c6m1
//-----------------------------------------------------------------------------
class CAchievementVsChargeThroughChairs : public CLeft4DeadCompetitiveAchievement
{
	DECLARE_CLASS( CAchievementVsChargeThroughChairs, CLeft4DeadCompetitiveAchievement );

protected:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "charger_carry_start", "charger_carry_end", "chair_charged" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );

		m_iChairsCharged = 0;
		m_bCarrying = false;
	}

	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "charger_carry_start" ) )
		{
			m_bCarrying = true;
			m_iChairsCharged = 0;
		}
		else if ( !Q_stricmp( eventName, "charger_carry_end" ) )
		{
			m_bCarrying = false;
		}
		else if ( !Q_stricmp( eventName, "chair_charged" ) )
		{
			if ( m_bCarrying )
			{
				if ( ++m_iChairsCharged >= CHAIRS_REQUIRED )
				{
					IncrementCount();
				}
			}
		}
	}

	virtual void ResetState()
	{
		m_iChairsCharged = 0;
		m_bCarrying = false;
	}

private:
	int m_iChairsCharged;
	bool m_bCarrying;

	static const int CHAIRS_REQUIRED = 8;
};

DECLARE_L4D_ACHIEVEMENT( CAchievementVsChargeThroughChairs, ACHIEVEMENT_L4D_VS_CHARGE_THROUGH_CHAIRS, "ACH_VS_CHARGE_THROUGH_CHAIRS", 
	1, GAMERSCORE_30, 57, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_ZOMBIE, ACH_GAME_MODE_DLC1, ACH_DLC_REQUIRED_DLC1);

//-----------------------------------------------------------------------------
// Purpose: Complete the Dead Air Versus campaign.
//-----------------------------------------------------------------------------
class CAchievementVsCompleteDeadAir : public CAchievementSurviveCampaign
{
	DECLARE_CLASS( CAchievementVsCompleteDeadAir, CAchievementSurviveCampaign );

public:
	CAchievementVsCompleteDeadAir()
	{
		m_strFinaleMapName = "c11m5_runway";
	}

	virtual void CheckAssetAwards( int nSlotId )
	{
		// Don't mess with the medkit fixup happening in CAchievementSurviveCampaign
		return;
	}

	//-----------------------------------------------------------------------------
	// Purpose: Called when a campaign has been completed
	// Input  : *pcMapName - name of finishing map
	//			nDifficulty - level of difficulty
	//-----------------------------------------------------------------------------
	virtual void OnCampaignEnd( const char *pcMapName, int nDifficulty )
	{
		if ( !CTerrorGameRules::IsVersusMode() )
			return;

		if ( ( 0 == V_strncmp( pcMapName, m_strFinaleMapName , V_strlen( m_strFinaleMapName ) ) ) && !IsFailed() )
		{
			IncrementCount();
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementVsCompleteDeadAir, ACHIEVEMENT_L4D_ACHIEVEMENT_COMPLETE_DEAD_AIR, "ACH_VS_COMPLETE_DEAD_AIR", 
	1, GAMERSCORE_15, 37, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_UNASSIGNED, ACH_GAME_MODE_DLC3, ACH_DLC_REQUIRED_DLC3 );

//-----------------------------------------------------------------------------
// Purpose: Kill some number of enemies with WEAPON_RIFLE_M60 without letting go of the trigger
//-----------------------------------------------------------------------------
class CAchievementKillManyWithM60 : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementKillManyWithM60, CLeft4DeadAchievement );

public:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "infected_death", "m60_streak_ended" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );

		m_iKilledInStreak = 0;
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "infected_death" ) )
		{
			int weaponID = eventObj->GetInt( "weapon_id" );
			if ( weaponID == WEAPON_RIFLE_M60 )
			{
				const C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer();

				if ( pLocalPlayer && ( pLocalPlayer->GetUserID() == eventObj->GetInt( "attacker" ) ) )
				{
					if ( ++m_iKilledInStreak >= 25 )
					{
						IncrementCount();
					}
				}
			}
		}
		else if ( !Q_stricmp( eventName, "m60_streak_ended" ) )
		{
			m_iKilledInStreak = 0;
		}
	}

private:
	int m_iKilledInStreak;

};
DECLARE_L4D_ACHIEVEMENT( CAchievementKillManyWithM60, ACHIEVEMENT_L4D_KILLS_WITH_M60, "ACH_KILLS_WITH_M60",
	1, GAMERSCORE_20, 58, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_DLC1, ACH_DLC_REQUIRED_DLC1 );


//-----------------------------------------------------------------------------
// Collect N items dropped by a fallen survivor
//-----------------------------------------------------------------------------
class CAchievementScavengeFromFallenSurvivor : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementScavengeFromFallenSurvivor, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "weapon_pickup" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_stricmp( eventName, "weapon_pickup" ) )
		{
			if ( eventObj->GetInt( "dropped_by_infected" ) == GENDER_FALLEN )
			{
				IncrementCount();
			}
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountCollectFallenSurvivorItems );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountCollectFallenSurvivorItems = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_SCAVENGE_FALLEN_SURVIVOR" ), &tdNew.iCountCollectFallenSurvivorItems, sizeof( tdNew.iCountCollectFallenSurvivorItems ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};

DECLARE_L4D_ACHIEVEMENT( CAchievementScavengeFromFallenSurvivor, ACHIEVEMENT_L4D_SCAVENGE_FALLEN_SURVIVOR, "ACH_SCAVENGE_FALLEN_SURVIVOR",
	10, GAMERSCORE_25, 59, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_DLC1, ACH_DLC_REQUIRED_DLC1 );


//-----------------------------------------------------------------------------
// Complete N challenge modes
//-----------------------------------------------------------------------------
class CAchievementCompleteChallengeModes : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementCompleteChallengeModes, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "player_spawn" };	
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );

		static const char *szComponentDisplay[] =
		{
			"#L4D360UI_Mutation1_Component",
			"#L4D360UI_Mutation2_Component",
			"#L4D360UI_Mutation3_Component",
			"#L4D360UI_Mutation4_Component",
			"#L4D360UI_Mutation5_Component",
			"#L4D360UI_Mutation6_Component",
			"#L4D360UI_Mutation7_Component",
			"#L4D360UI_Mutation8_Component",
			"#L4D360UI_Mutation9_Component",
			"#L4D360UI_Mutation10_Component",
			"#L4D360UI_Mutation11_Component",
			"#L4D360UI_Mutation14_Component",
			"#L4D360UI_Mutation13_Component",
			"#L4D360UI_Mutation12_Component",
			"#L4D360UI_Mutation15_Component",
			"#L4D360UI_Mutation16_Component",
			"#L4D360UI_Mutation17_Component",
			"#L4D360UI_Mutation18_Component",
			"#L4D360UI_Mutation19_Component",
			"#L4D360UI_Mutation20_Component",
		};

		m_pszComponentDisplayNames = szComponentDisplay;
		m_iNumComponents = ARRAYSIZE( szComponentDisplay );

		// No! The goal is fewer than the number of potential components
		//SetGoal( m_iNumComponents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char* eventName, IGameEvent *eventObj )
	{
		// ACHTODO:  This only sets when we spawn each challenge, not when we "win" - define "win" per challenge ?
		if ( !Q_stricmp( eventName, "player_spawn" ) )
		{
			if ( TerrorGameRules() && TerrorGameRules()->IsChallengeModeActive() )
			{
				int slot = TerrorGameRules()->GetChallengeModeAchievementSlot();
				if ( slot >= 0 )
				{
					EnsureComponentBitSetAndEvaluate( slot );	// updates the count if this is a new bit set
				}
			}
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountBeatChallengeModes );
		SetComponentBits( pTitleData->iCompBeatChallengeModes );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountBeatChallengeModes = GetCount();
		tdNew.iCompBeatChallengeModes = GetComponentBits();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_COMPLETE_CHALLENGE_MODES" ), &tdNew.iCountBeatChallengeModes, sizeof( tdNew.iCountBeatChallengeModes ) );
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COMP.ACH_COMPLETE_CHALLENGE_MODES" ), &tdNew.iCompBeatChallengeModes, sizeof( tdNew.iCompBeatChallengeModes ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};

DECLARE_L4D_ACHIEVEMENT( CAchievementCompleteChallengeModes, ACHIEVEMENT_L4D_COMPLETE_CHALLENGE_MODES, "ACH_COMPLETE_CHALLENGE_MODES",
	6, GAMERSCORE_30, ACHIEVEMENT_L4D_COMPLETE_CHALLENGE_MODES, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_HAS_COMPONENTS | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_DLC1, ACH_DLC_REQUIRED_DLC1 );

#ifdef _X360

//-----------------------------------------------------------------------------
// Purpose: Identical to the above, but awards the gnome
//-----------------------------------------------------------------------------
class CAchievementChallengeModeGnomeAward : public CAchievementCompleteChallengeModes
{
	DECLARE_CLASS( CAchievementChallengeModeGnomeAward, CAchievementCompleteChallengeModes );

	// read and write the Title data in both this and the above achievement
};

DECLARE_L4D_ACHIEVEMENT( CAchievementChallengeModeGnomeAward, ACHIEVEMENT_L4D_CHALLENGE_MODE_GNOME, "ASSET_GNOME",
	6, GAMERSCORE_0, ACHIEVEMENT_L4D_CHALLENGE_MODE_GNOME, "GNOME", ACH_SAVE_GLOBAL | ACH_HAS_COMPONENTS | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_ASSET, ACH_DLC_REQUIRED_DLC1 );

//-----------------------------------------------------------------------------
// Purpose: Free hat when running the game with DLC1
//-----------------------------------------------------------------------------
class CAchievementDLC1FreeHat : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementDLC1FreeHat, CLeft4DeadAchievement );

public:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "player_spawn" };	
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Processes a game event to which we subscribed
	// Input  : eventName - Name of game event
	//			eventObj - Game event object.
	//-----------------------------------------------------------------------------
	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char* eventName, IGameEvent *eventObj )
	{
		if ( !V_strncmp( m_pAchievementMgr->GetMapName(), "c6m", 3 ) )
		{
			IncrementCount();
		}		
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountL4D2Hat );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountL4D2Hat = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ASSET_L4D2_HAT" ), &tdNew.iCountL4D2Hat, sizeof( tdNew.iCountL4D2Hat ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};

DECLARE_L4D_ACHIEVEMENT( CAchievementDLC1FreeHat, ACHIEVEMENT_L4D_DLC1_FREE_HAT, "ASSET_L4D2_HAT",
	1, GAMERSCORE_0, ACHIEVEMENT_L4D_DLC1_FREE_HAT, "L4D2HAT", ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_UNASSIGNED, ACH_GAME_MODE_ASSET, ACH_DLC_REQUIRED_DLC1 );

#endif	// _X360

//-----------------------------------------------------------------------------
// Purpose: Decapitate (Hit in low violence) 18 zombie heads with the golf club
//-----------------------------------------------------------------------------
class CAchievementGolfClubHeads : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementGolfClubHeads, CLeft4DeadAchievement );
public:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "infected_decapitated" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char *eventName, IGameEvent *eventObj )
	{
		const char *pszWeaponName = eventObj->GetString( "weapon" );

		if ( !Q_stricmp( pszWeaponName, "golfclub" ) )
		{
			IncrementCount();
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountHeadsWithGolfClub );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountHeadsWithGolfClub = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_HEADS_WITH_GOLF_CLUB" ), &tdNew.iCountHeadsWithGolfClub, sizeof( tdNew.iCountHeadsWithGolfClub ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementGolfClubHeads, ACHIEVEMENT_L4D_HEADS_WITH_GOLF_CLUB, "ACH_HEADS_WITH_GOLF_CLUB",
	18, GAMERSCORE_25, ACHIEVEMENT_L4D_HEADS_WITH_GOLF_CLUB, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_DLC1, ACH_DLC_REQUIRED_DLC1 );


//-----------------------------------------------------------------------------
// Purpose: Hear the new Midnight Riders song on the jukebox ( in coop, in c6m2 )
//-----------------------------------------------------------------------------
class CAchievementHearBallad : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementHearBallad, CLeft4DeadAchievement );

public:
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "song_played" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		const char *pszMapName = m_pAchievementMgr->GetMapName();

		if ( pszMapName && !V_strncmp( pszMapName, "c6m", 3 ) )
		{
			IncrementCount();
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementHearBallad, ACHIEVEMENT_L4D_HEAR_BALLAD, "ACH_HEAR_BALLAD",
	1, GAMERSCORE_20, ACHIEVEMENT_L4D_HEAR_BALLAD, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_DLC1, ACH_DLC_REQUIRED_DLC1 );


//-----------------------------------------------------------------------------
// Have the L4D1 survivors completely kill a tank, new survivors do no damage
//-----------------------------------------------------------------------------
class CAchievementKillTankL4D1Only : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementKillTankL4D1Only, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "tank_killed" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !m_pAchievementMgr->IsCurrentMap( "c6m3_port" ) )
			return;

		if ( eventObj->GetBool( "l4d1_only" ) )
		{
			IncrementCount();
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementKillTankL4D1Only, ACHIEVEMENT_L4D_KILL_TANK_L4D1_ONLY, "ACH_KILL_TANK_L4D1_ONLY",
	1, GAMERSCORE_30, ACHIEVEMENT_L4D_KILL_TANK_L4D1_ONLY, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_DLC1, ACH_DLC_REQUIRED_DLC1 );


//-----------------------------------------------------------------------------
// Open N foot lockers
//-----------------------------------------------------------------------------
class CAchievementOpenFootLockers : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementOpenFootLockers, CLeft4DeadAchievement );

public:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "foot_locker_opened" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char *eventName, IGameEvent *eventObj )
	{
		IncrementCount();
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountOpenFootLockers );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountOpenFootLockers = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_OPEN_FOOT_LOCKERS" ), &tdNew.iCountOpenFootLockers, sizeof( tdNew.iCountOpenFootLockers ) );
		return BaseClass::WriteProgress( pPlayer );
	}
};

DECLARE_L4D_ACHIEVEMENT( CAchievementOpenFootLockers, ACHIEVEMENT_L4D_OPEN_FOOT_LOCKERS, "ACH_OPEN_FOOT_LOCKERS",
	5, GAMERSCORE_20, ACHIEVEMENT_L4D_OPEN_FOOT_LOCKERS, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_DLC1, ACH_DLC_REQUIRED_DLC1 );


//-----------------------------------------------------------------------------
// Purpose: Play the new scavenge map 5 times
//-----------------------------------------------------------------------------
class CAchievementPlayC6FinaleScavenge : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementPlayC6FinaleScavenge, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "scavenge_round_start", "scavenge_match_finished" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );

		m_bInEligibleGame = false;
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !m_pAchievementMgr->IsCurrentMap( "c6m3_port" ) )
			return;

		if ( !Q_stricmp( eventName, "scavenge_round_start" ) )
		{
			// you must be present for the opening bell to get credit as present for the game
			if ( eventObj->GetInt( "round" ) == 1 && eventObj->GetBool( "firsthalf" ) )
			{
				m_bInEligibleGame = true;
			}			
		}
		else if ( m_bInEligibleGame && !Q_stricmp( eventName, "scavenge_match_finished" ) )
		{
			IncrementCount();
		}
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountPlayC6Scavenge );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountPlayC6Scavenge = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_SCAVENGE_PLAY_C6_FINALE" ), &tdNew.iCountPlayC6Scavenge, sizeof( tdNew.iCountPlayC6Scavenge ) );
		return BaseClass::WriteProgress( pPlayer );
	}

private:
	bool m_bInEligibleGame;

};
DECLARE_L4D_ACHIEVEMENT( CAchievementPlayC6FinaleScavenge, ACHIEVEMENT_L4D_SCAVENGE_PLAY_C6_FINALE, "ACH_SCAVENGE_PLAY_C6_FINALE", 
	5, GAMERSCORE_30, ACHIEVEMENT_L4D_SCAVENGE_PLAY_C6_FINALE, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_UNASSIGNED, ACH_GAME_MODE_DLC1, ACH_DLC_REQUIRED_DLC1 );


//=============================================================================
// DLC 2 Achievements
//=============================================================================

//-----------------------------------------------------------------------------
// Purpose: complete "The Sacrifice" on any difficulty level
//-----------------------------------------------------------------------------
class CAchievementDLC2CompleteTheSacrifice : public CAchievementSurviveCampaign
{
	DECLARE_CLASS( CAchievementDLC2CompleteTheSacrifice, CAchievementSurviveCampaign );

public:
	CAchievementDLC2CompleteTheSacrifice()
	{
		m_strFinaleMapName = "c7m3_port";
		m_bMustBeAliveToEarn = true;
	}

	virtual void Init()
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "finale_win", "player_complete_sacrifice" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !Q_strcmp( eventName, "player_complete_sacrifice" ) && m_pAchievementMgr->IsCurrentMap( "c7m3_port" ) )
		{
			// Any player sacrificing themselves should get the campaign completion achievement
			CTerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByUserId( eventObj->GetInt( "userid" ) ) );
			if ( pPlayer && pPlayer == C_BasePlayer::GetLocalPlayer() && IsCampaignIntact() )
			{
				m_bMustBeAliveToEarn = false;
				IncrementCount();
				m_bMustBeAliveToEarn = true;
			}
		}
		else
			BaseClass::OnEvent( eventName, eventObj );		
	}

	virtual void CheckAssetAwards( int nSlotId )
	{
		// Don't mess with the medkit fixup happening in CAchievementSurviveCampaign
		return;
	}

	virtual bool MustBeAliveToEarn( void )
	{
		return m_bMustBeAliveToEarn;
	}

private:
	bool m_bMustBeAliveToEarn;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementDLC2CompleteTheSacrifice, ACHIEVEMENT_L4D_COMPLETE_THE_SACRIFICE, "ACH_COMPLETE_THE_SACRIFICE", 
	1, GAMERSCORE_50, ACHIEVEMENT_L4D_COMPLETE_THE_SACRIFICE, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_DLC2, ACH_DLC_REQUIRED_DLC2 );


//-----------------------------------------------------------------------------
// Purpose: Sacrifice Bill
//-----------------------------------------------------------------------------
class CAchievementDLC2SacrificeBill : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementDLC2SacrificeBill, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "player_complete_sacrifice" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !m_pAchievementMgr->IsCurrentMap( "c7m3_port" ) )
			return;

		CTerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByUserId( eventObj->GetInt( "userid" ) ) );

		if ( pPlayer->GetCharacter() == SURVIVOR1 )
		{
			// Bill sacrifices, all survivors are awarded this
			IncrementCount();
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementDLC2SacrificeBill, ACHIEVEMENT_L4D_SACRIFICE_BILL, "ACH_SACRIFICE_BILL", 
	1, GAMERSCORE_50, ACHIEVEMENT_L4D_SACRIFICE_BILL, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_DLC2, ACH_DLC_REQUIRED_DLC2 );


//-----------------------------------------------------------------------------
// Purpose: Kill a special infected with an exploding barrel
//-----------------------------------------------------------------------------
class CAchievementDLC2KillSpecialWithExplodingBarrel : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementDLC2KillSpecialWithExplodingBarrel, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "infected_explosive_barrel_kill" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnLocalPlayerEvent( C_BasePlayer *localPlayer, const char* eventName, IGameEvent *eventObj )
	{
		// eventName == "infected_explosive_barrel_kill"
		//localPlayer is us
		IncrementCount();
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementDLC2KillSpecialWithExplodingBarrel, ACHIEVEMENT_L4D_KILL_SPECIAL_WITH_BARREL, "ACH_KILL_SPECIAL_WITH_BARREL", 
	1, GAMERSCORE_50, ACHIEVEMENT_L4D_KILL_SPECIAL_WITH_BARREL, AWARD_ID_NONE, ACH_SAVE_GLOBAL | ACH_FILTER_LOCAL_PLAYER_EVENTS, TEAM_SURVIVOR, ACH_GAME_MODE_DLC2, ACH_DLC_REQUIRED_DLC2 );


//-----------------------------------------------------------------------------
// Purpose: Have all 3 generators running at once
//-----------------------------------------------------------------------------
class CAchievementDLC2RunAllGeneratorsAtOnce : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementDLC2RunAllGeneratorsAtOnce, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "generator_started" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );

		m_iGeneratorsActive = 0;
		m_flFirstGeneratorTime = -1;
	}

	virtual void OnLevelBegin()
	{
		m_iGeneratorsActive = 0;
		m_flFirstGeneratorTime = -1;
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !m_pAchievementMgr->IsCurrentMap( "c7m3_port" ) )
			return;

		// catch generator startup events
		// if we get all 3 before the first one expires
		if ( !Q_stricmp( eventName, "generator_started" ) )
		{
			m_iGeneratorsActive++;

			if ( m_iGeneratorsActive == 1 )
			{
				Assert( m_flFirstGeneratorTime < 0 );

				// first one starts the timer
				m_flFirstGeneratorTime = gpGlobals->curtime;
			}
			else if ( m_iGeneratorsActive > 2 )
			{
				// when we hit 3, if is within N seconds of the first one
				if ( gpGlobals->curtime < ( m_flFirstGeneratorTime + 10.0f ) )
				{
					IncrementCount();
				}
			}
		}
	}

private:
	int m_iGeneratorsActive;
	float m_flFirstGeneratorTime;
};
DECLARE_L4D_ACHIEVEMENT( CAchievementDLC2RunAllGeneratorsAtOnce, ACHIEVEMENT_L4D_RUN_ALL_GENERATORS, "ACH_RUN_ALL_GENERATORS", 
	1, GAMERSCORE_50, ACHIEVEMENT_L4D_RUN_ALL_GENERATORS, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_DLC2, ACH_DLC_REQUIRED_DLC2 );


//-----------------------------------------------------------------------------
// Purpose: As infected, incap the guy trying to sacrifice himself
//-----------------------------------------------------------------------------
class CAchievementDLC2PreventSacrifice : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementDLC2PreventSacrifice, CLeft4DeadAchievement );

protected:

	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "player_begin_sacrifice_run", "player_incapacitated" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
	}

	virtual void OnLevelBegin()
	{
		m_SacrificingPlayers.RemoveAll();
	}

	virtual void OnEvent( const char* eventName, IGameEvent *eventObj )
	{
		if ( !CTerrorGameRules::IsVersusMode() )
			return;

		if ( !m_pAchievementMgr->IsCurrentMap( "c7m3_port" ) )
			return;

		if ( !Q_strcmp( eventName, "player_begin_sacrifice_run" ) )
		{
			// remember this userid is sacrificing
			int iUserID = eventObj->GetInt( "userid" );
			if ( !m_SacrificingPlayers.HasElement( iUserID ) )
			{
				m_SacrificingPlayers.AddToTail( iUserID );
			}
		}
		else if ( !Q_strcmp( eventName, "player_incapacitated" ) )
		{
			int iVictimUserID = eventObj->GetInt( "userid" );

			// If this victim has been marked as having started a sacrifice run
			if ( m_SacrificingPlayers.HasElement( iVictimUserID ) )
			{
				// AND we have incapacitated the player
				C_TerrorPlayer *pLocalPlayer = ToTerrorPlayer( C_BasePlayer::GetLocalPlayer() );
				CTerrorPlayer *pAttacker = ToTerrorPlayer( UTIL_PlayerByUserId( eventObj->GetInt( "attacker" ) ) );
				if ( pAttacker == pLocalPlayer && pAttacker->GetTeamNumber() == TEAM_ZOMBIE )
				{
					IncrementCount();
				}
			}
		}
	}

private:
	CUtlVector< int > m_SacrificingPlayers;

};
DECLARE_L4D_ACHIEVEMENT( CAchievementDLC2PreventSacrifice, ACHIEVEMENT_L4D_VS_PREVENT_SACRIFICE, "ACH_VS_PREVENT_SACRIFICE", 
	1, GAMERSCORE_50, ACHIEVEMENT_L4D_VS_PREVENT_SACRIFICE, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_ZOMBIE, ACH_GAME_MODE_DLC2, ACH_DLC_REQUIRED_DLC2 );

//-----------------------------------------------------------------------------
// Survive Cold Stream campaign
//-----------------------------------------------------------------------------
class CAchievementSurviveColdStream : public CAchievementSurviveCampaign
{
	DECLARE_CLASS( CAchievementSurviveColdStream, CAchievementSurviveCampaign );

public:
	CAchievementSurviveColdStream()
	{
		m_strFinaleMapName = "c13m4_cutthroatcreek";
	}

	virtual void CheckAssetAwards( int nSlotId )
	{
		// Don't mess with the medkit fixup happening in CAchievementSurviveCampaign
		return;
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementSurviveColdStream, ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_COLD_STREAM, "ACH_SURVIVE_COLD_STREAM", 
1, GAMERSCORE_10, ACHIEVEMENT_L4D_ACHIEVEMENT_SURVIVE_COLD_STREAM, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_DLC3, ACH_DLC_REQUIRED_DLC3 );


#ifndef _X360
//-----------------------------------------------------------------------------
// Winter 2011 Promo
//-----------------------------------------------------------------------------
class CAchievementCollectHolidayGifts : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementCollectHolidayGifts, CLeft4DeadAchievement );

	void Init() 
	{
		SetFlags( ACH_SAVE_GLOBAL );
		SetGoal( 3 );
		SetStoreProgressInSteam( true );
	}

	virtual void ListenForEvents()
	{
		ListenForGameEvent( "christmas_gift_grab" );
	}

	virtual void ReadProgress( IPlayerLocal *pPlayer )
	{
		TitleData2 const *pTitleData = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
		SetCount( pTitleData->iCountCollectHolidayGifts );
		BaseClass::ReadProgress( pPlayer );
	}

	virtual bool WriteProgress( IPlayerLocal* pPlayer )
	{
		TitleData2 tdNew;
		tdNew.iCountCollectHolidayGifts = GetCount();
		pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.COUNT.ACH_COLLECT_HOLIDAY_GIFTS" ), &tdNew.iCountCollectHolidayGifts, sizeof( tdNew.iCountCollectHolidayGifts ) );
		return BaseClass::WriteProgress( pPlayer );
	}

	void FireGameEvent_Internal( IGameEvent *event )
	{
		if ( !CTerrorGameRules::IsVersusMode() )
			return;

		if ( Q_strcmp( event->GetName(), "christmas_gift_grab" ) == 0 )
		{
			int iPlayer = engine->GetPlayerForUserID( event->GetInt( "userid" ) );
			CBaseEntity *pPlayer = UTIL_PlayerByIndex( iPlayer );

			if ( pPlayer && pPlayer == C_TerrorPlayer::GetLocalTerrorPlayer() )
			{
				IncrementCount();
			}
		}
	}
};
DECLARE_L4D_ACHIEVEMENT( CAchievementCollectHolidayGifts, ACHIEVEMENT_L4D_COLLECT_HOLIDAY_GIFTS, "ACH_COLLECT_HOLIDAY_GIFTS", 
	1, GAMERSCORE_10, ACHIEVEMENT_L4D_COLLECT_HOLIDAY_GIFTS, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_VERSUS, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Survive any campaign with a free weekend player
//-----------------------------------------------------------------------------
class CAchievementHelpFreePlayerSurvive : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementHelpFreePlayerSurvive, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "finale_win" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );
		m_bSubscribedFromFreeWeekend = SteamApps() && SteamApps()->BIsSubscribedFromFreeWeekend();
	}

	//-----------------------------------------------------------------------------
	// Purpose: Called when a campaign has been completed
	// Input  : *pcMapName - name of finishing map
	//			nDifficulty - level of difficulty
	//-----------------------------------------------------------------------------
	virtual void OnCampaignEnd( const char *pcMapName, int nDifficulty )
	{
		if ( !CTerrorGameRules::IsGenericCooperativeMode() )
			return;

		if ( !IsFailed() && m_bSubscribedFromFreeWeekend )
		{
			KeyValues *kv = new KeyValues( "FreeWeekendUserEscaped" );
			engine->ServerCmdKeyValues( kv );
		}
	}

	virtual bool MustBeAliveToEarn( void )
	{
		return false;
	}

	virtual void IncrementCount() 
	{ 
		if ( !m_bSubscribedFromFreeWeekend )
		{
			BaseClass::IncrementCount();
		}
	}

private:
	bool m_bSubscribedFromFreeWeekend;
};

DECLARE_L4D_ACHIEVEMENT( CAchievementHelpFreePlayerSurvive, ACHIEVEMENT_L4D_HELP_FREE_WEEKEND_PLAYER_SURVIVE, "ACH_HELP_FREE_PLAYER_SURVIVE", 
1, GAMERSCORE_20, ACHIEVEMENT_L4D_HELP_FREE_WEEKEND_PLAYER_SURVIVE, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

//-----------------------------------------------------------------------------
// Survive any campaign with a free weekend player
//-----------------------------------------------------------------------------
class CAchievementHelpChristmasPlayerSurvive : public CLeft4DeadAchievement
{
	DECLARE_CLASS( CAchievementHelpChristmasPlayerSurvive, CLeft4DeadAchievement );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: Class initialization
	//-----------------------------------------------------------------------------
	virtual void Init() 
	{
		BaseClass::Init();
		static const char *s_szEvents[] = { "finale_win" };
		m_pszEventNames = s_szEvents;
		m_iNumEvents = ARRAYSIZE( s_szEvents );

		// Check for ownership of the appid assigned to the free Christmas download
		m_bFreeChristmasPlayer = SteamApps() && SteamApps()->BIsSubscribedApp( 271840 );

		// for testing
		if ( m_bFreeChristmasPlayer )
			DevMsg( "Holiday Promo\n" );
	}

	//-----------------------------------------------------------------------------
	// Purpose: Called when a campaign has been completed
	// Input  : *pcMapName - name of finishing map
	//			nDifficulty - level of difficulty
	//-----------------------------------------------------------------------------
	virtual void OnCampaignEnd( const char *pcMapName, int nDifficulty )
	{
		if ( !CTerrorGameRules::IsGenericCooperativeMode() )
			return;

		if ( !IsFailed() && m_bFreeChristmasPlayer )
		{
			KeyValues *kv = new KeyValues( "FreeChristmasUserEscaped" );
			engine->ServerCmdKeyValues( kv );
		}
	}

	virtual bool MustBeAliveToEarn( void )
	{
		return false;
	}

	virtual void IncrementCount() 
	{ 
		if ( !m_bFreeChristmasPlayer )
		{
			BaseClass::IncrementCount();
		}
	}

private:
	bool m_bFreeChristmasPlayer;
};

DECLARE_L4D_ACHIEVEMENT( CAchievementHelpChristmasPlayerSurvive, ACHIEVEMENT_L4D_HELP_FREE_CHRISTMAS_PLAYER_SURVIVE, "ACH_HELP_FREE_CHRISTMAS_PLAYER_SURVIVE", 
1, GAMERSCORE_20, ACHIEVEMENT_L4D_HELP_FREE_CHRISTMAS_PLAYER_SURVIVE, AWARD_ID_NONE, ACH_SAVE_GLOBAL, TEAM_SURVIVOR, ACH_GAME_MODE_COOP, ACH_DLC_REQUIRED_BASE );

#endif

#else 

//-----------------------------------------------------------------------------
// Purpose: This server-side system listens for high-frequency game events
//			that are important to achievement logic and sends either a more
//			concise version of the message or sends a lower frequency game
//			event that the client listens for.
//-----------------------------------------------------------------------------
class CAchievementMsgHandler : public CGameEventListener, public CAutoGameSystem
{
	DECLARE_CLASS_NOBASE( CAchievementMsgHandler );

public:
	CAchievementMsgHandler() : CAutoGameSystem( "CAchievementMsgHandler" ) {}

	void PostInit() 
	{
		ListenForGameEvent( "weapon_fire" );
		ListenForGameEvent( "round_start_pre_entity" );
		ListenForGameEvent( "survival_round_start" );
		ListenForGameEvent( "player_hurt" );
	}

protected:

	void FireGameEvent( IGameEvent *event )
	{
		const char *eventName = event->GetName();
		if ( !eventName )
			return;

		//
		// Handle the 'weapon_fire' event server-side and only send the 'non_pistol_fired' message once per user per round
		//
		if( !V_strcmp(eventName, "weapon_fire") )
		{
			CSWeaponID id = (CSWeaponID)event->GetInt( "weaponid" );
			if ( id == WEAPON_NONE )
			{
				Assert( false );
				DevMsg( "weapon_fire message for %s is missing weapon ID!\n", event->GetString( "weapon" ) );
				return;
			}

			const int iUserID = event->GetInt( "userid" );

			CCSWeaponInfo *pInfo = GetWeaponInfo( id );
			if ( !pInfo )
				return;

			CSWeaponType weaponType = pInfo->GetWeaponType();

			// Along with the pistol, projectiles and carried objects are allowed.
			if ( ( -1 == m_usersSentNonPistolThisRound.Find( iUserID ) ) && 
				( weaponType != WEAPONTYPE_PISTOL ) &&
				( weaponType != WEAPONTYPE_CARRIED_PROP ) &&
				( weaponType != WEAPONTYPE_GRENADE ) &&
				( weaponType != WEAPONTYPE_HEALING ) &&
				( weaponType != WEAPONTYPE_REVIVING ) )
			{
				// They fired a gun other than a pistol. Send the 'non_pistol_fired' event.
				IGameEvent * newEvent = gameeventmanager->CreateEvent( "non_pistol_fired" );
				if( newEvent )
				{
					newEvent->SetInt( "userid", event->GetInt( "userid" ) );
					gameeventmanager->FireEvent( newEvent );

					// We've sent it this round - that's enough
					m_usersSentNonPistolThisRound.AddToTail( iUserID );
				}			
			}

			if ( ( -1 == m_usersSentNonMeleeThisRound.Find( iUserID ) ) && 
				( weaponType != WEAPONTYPE_MELEE ) &&
				( weaponType != WEAPONTYPE_CHAINSAW ) &&
				( weaponType != WEAPONTYPE_UPGRADEPACK ) &&
				( weaponType != WEAPONTYPE_CARRIED_PROP ) &&
				( weaponType != WEAPONTYPE_GRENADE ) &&
				( weaponType != WEAPONTYPE_HEALING ) &&
				( weaponType != WEAPONTYPE_REVIVING ) )
			{
				// They used a weapon other than a melee. Send the 'non_melee_fired' event.
				IGameEvent * newEvent = gameeventmanager->CreateEvent( "non_melee_fired" );
				if( newEvent )
				{
					newEvent->SetInt( "userid", event->GetInt( "userid" ) );
					gameeventmanager->FireEvent( newEvent );

					// We've sent it this round - that's enough
					m_usersSentNonMeleeThisRound.AddToTail( iUserID );
				}			
			}
		}
		//
		// Clear out the list of users to whom we've sent the 'non_pistol_fired' event
		//
		else if( !V_strcmp( eventName, "round_start_pre_entity" ) || !V_strcmp( eventName, "survival_round_start" ) )
		{
			m_usersSentNonPistolThisRound.RemoveAll();
			m_usersSentNonMeleeThisRound.RemoveAll();
		}
		else if( !V_strcmp( eventName, "player_hurt" ) )
		{
			CTerrorPlayer *pVictim = ToTerrorPlayer( UTIL_PlayerByUserId( event->GetInt( "userid" ) ) );

			if ( pVictim && ( pVictim->GetTeamNumber() == TEAM_SURVIVOR ) )
			{
				// A Survivor has been hurt so we will create the 'player_hurt_concise' message
				IGameEvent * newEvent = gameeventmanager->CreateEvent( "player_hurt_concise" );
				if( newEvent )
				{
					newEvent->SetInt( "userid", event->GetInt( "userid" ) );
					newEvent->SetInt( "attackerentid", event->GetInt( "attackerentid" ) );
					newEvent->SetInt( "dmg_health", event->GetInt( "dmg_health" ) );
					newEvent->SetInt( "type", event->GetInt( "type" ) );
					gameeventmanager->FireEvent( newEvent );
				}			
			}
		}
	}

	CUtlVector<int> m_usersSentNonPistolThisRound;
	CUtlVector<int> m_usersSentNonMeleeThisRound;
};

// Make one
CAchievementMsgHandler g_AchievementMsgHandler;

#endif // CLIENT_DLL

