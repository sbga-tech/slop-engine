//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Display current and best times for survival mode
//
//=============================================================================//

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "vgui/ilocalize.h"
#include "terrorgamerules.h"
#include "vgui/isurface.h"
#include "vgui/ivgui.h"
#include "vgui_controls/animationcontroller.h"
#include "vgui_controls/label.h"
#include "vgui_controls/circularprogressbar.h"
#include "game_controls/iconpanel.h"
#include "clientterrorplayerresource.h"
#include "fmtstr.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

extern ConVar mp_gamemode;

// Sorted in order of display priority
enum GoalType_t
{
	GOAL_TYPE_PLAYER_RECORD,
	GOAL_TYPE_TEAM_RECORD,
	GOAL_TYPE_MEDAL,
	GOAL_TYPE_VERSUS_RECORD,
};

struct TeamGoal_t
{
	GoalType_t	m_type;
	float		m_flTime;
	int			m_nID;	// medal index or player id
};

//--------------------------------------------------------------------------------------------------------
class CHudSurvivalTimer : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudSurvivalTimer, vgui::EditablePanel );

public:
	CHudSurvivalTimer( const char *pElementName );
	virtual void Init( void );
	virtual void LevelInit( void );
	virtual bool ShouldDraw( void );
	virtual void FireGameEvent( IGameEvent *event );
	virtual void OnTick( void );
	
protected:
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void PerformLayout();
	
private:
	void	SetCurrentTime( float flTime );
	void	SetTargetTime( float flTime, bool bAnimate );
	void	SetPreRoundTime( void );
	void	AnimateTargetTransition( void );
	bool	IncrementGoal( void );
	void	CollectGoalTimes( void );
	void	UpdateCurrentGoalIcon( void );

	void	OnTimerStarted( void );
	void	OnTargetTimeWithinRange( void );
	void	OnTargetTimeReached( void );
	void	OnCurrentTimeChanged( void );
	void	OnTargetTimeChanged( void );

	const TeamGoal_t *GetCurrentGoal( void ) const;

	float	m_flCurrentTime;
	float	m_flTargetTime;
	float	m_flLastTargetTime;
	float	m_flLocalBestTime;
	float	m_flInitialTime;
	bool	m_bIsTargetTimeWithinRange;
	bool	m_bIsTimerActive;
	int		m_iGoalIndex;
	bool	m_bIsGoalListDepleted;
	bool	m_bReportedPositionat30Min;
	Vector2D m_nTargetTransitionStart;

	CIconPanel	*m_pGoalImage;
	vgui::Label *m_pCurrentTimeDigits;
	vgui::Label *m_pTargetTimeDigits;
	vgui::Label *m_pTargetTransition;
	vgui::CircularProgressBar *m_pProgress;

	class CTimeLess
	{
	public:
		bool Less( const TeamGoal_t &src1, const TeamGoal_t &src2, void *pCtx )
		{
			if ( src1.m_flTime < src2.m_flTime )
				return true;
	
			if ( src1.m_flTime == src2.m_flTime )
			{
				// Type enum is ordered by display priority
				if ( src1.m_type < src2.m_type )
					return true;

				// Local player should sort after other players
				if ( src2.m_type == GOAL_TYPE_PLAYER_RECORD )
				{
					// This will favor the splitscreen host. Such is life.
					FOR_EACH_VALID_SPLITSCREEN_PLAYER( i )
					{
						C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( i );
						if ( localPlayer && localPlayer->GetUserID() == src2.m_nID )
						{
							return true;
						}
					}
				}
			}

			return false;
		}
	};

	CUtlSortVector< TeamGoal_t, CTimeLess > m_vecSortedGoals;

	CPanelAnimationVar( vgui::HFont, m_hNumberFont, "NumberFont", "HudNumbers" );
	CPanelAnimationVar( int, m_nTimerYPosAlive, "TimerYPosAlive", "30" );
	CPanelAnimationVar( int, m_nTimerYPosDead, "TimerYPosDead", "80" );
	CPanelAnimationVar( int, m_nTargetTransitionXOffset, "TargetTransitionXOffset", "0" );
	CPanelAnimationVar( int, m_nTargetTransitionYOffset, "TargetTransitionYOffset", "0" );
};

//Precahce the sound effects
PRECACHE_REGISTER_BEGIN( GLOBAL, PrecacheSurvivalSounds )
PRECACHE( GAMESOUND, "Survival.countdown" )
PRECACHE( GAMESOUND, "Survival.medal" )
PRECACHE( GAMESOUND, "Survival.player_record" )
PRECACHE( GAMESOUND, "Survival.team_record" )
PRECACHE_REGISTER_END()

DECLARE_HUDELEMENT_FLAGS( CHudSurvivalTimer, HUDELEMENT_SS_FULLSCREEN_ONLY );

ConVar hud_survival_target_time_range( "hud_survival_target_time_range", "5" );

//--------------------------------------------------------------------------------------------------------
CHudSurvivalTimer::CHudSurvivalTimer( const char *pElementName ) : BaseClass( NULL, "HudSurvivalTimer" ), CHudElement( pElementName )
{
	vgui::Panel *pParent = GetFullscreenClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( 0 );
	m_bIsTargetTimeWithinRange = false;

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	CEG_PROTECT_VIRTUAL( CHudSurvivalTimer_ApplySchemeSettings );

	LoadControlSettings( "Resource/UI/HUD/HudSurvivalTimer.res" );

	BaseClass::ApplySchemeSettings(pScheme);

	SetFgColor( GetSchemeColor( "FgColor", pScheme ) );
	SetBgColor( GetSchemeColor( "BgColor", pScheme ) );

	// Precache critical font characters, dampens severity of these runtime hitches
	wchar_t *pCommonChars = L"0123456789:";
	vgui::surface()->PrecacheFontCharacters( m_hNumberFont, pCommonChars );

	m_pCurrentTimeDigits = dynamic_cast< vgui::Label* >( FindChildByName( "CurrentTimeDigits" ) );
	m_pTargetTimeDigits = dynamic_cast< vgui::Label* >( FindChildByName( "TargetTimeDigits" ) );
	m_pTargetTransition = dynamic_cast< vgui::Label* >( FindChildByName( "TargetTransition" ) );
	m_pProgress = dynamic_cast< vgui::CircularProgressBar* >( FindChildByName( "Timer" ) );
	m_pGoalImage = dynamic_cast< CIconPanel* >( FindChildByName( "GoalImage" ) );

	LevelInit();
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::PerformLayout( void )
{
	BaseClass::PerformLayout();
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::Init( void )
{
	ListenForGameEvent( "round_start" );
	ListenForGameEvent( "player_connect_full" );
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::LevelInit( void )
{
	CEG_PROTECT_VIRTUAL( CHudSurvivalTimer_LevelInit );

	m_flCurrentTime	= -1;
	m_flTargetTime = -1;
	m_flLastTargetTime = 0.f;
	m_flLocalBestTime = 0.f;
	m_flInitialTime = -1;
	m_iGoalIndex = -1;
	m_bIsTargetTimeWithinRange = false;
	m_bIsTimerActive = false;
	m_bIsGoalListDepleted = false;

	if ( m_pProgress )
	{
		m_pProgress->SetProgress( 1.f );
	}

	if ( TerrorGameRules() )
	{
		if ( TerrorGameRules()->IsCurrentRoundActive() )
		{
			m_bIsTimerActive = true;

			// Skip ahead to the first unreached goal
			do
			{
				OnTargetTimeReached();
			}
			while ( !m_bIsGoalListDepleted && GetCurrentGoal() && GetCurrentGoal()->m_flTime < TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR ) );
		}
		else
		{
			// Show Something here until the round starts
			SetPreRoundTime();
		}
	}
}

//--------------------------------------------------------------------------------------------------------
bool CHudSurvivalTimer::ShouldDraw( void )
{
	return	TerrorGameRules() && CTerrorGameRules::IsSurvivalMode();
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::FireGameEvent( IGameEvent *event )
{
	const char *eventname = event->GetName();

	if ( !eventname || !eventname[0] )
		return;

	if ( !Q_stricmp( "round_start", eventname ) )
	{
		InvalidateLayout( true, true );
		m_bReportedPositionat30Min = false;
	}
	if ( !Q_stricmp( "player_connect_full", eventname ) )
	{
		int userid = event->GetInt( "userid" );
		C_BasePlayer *player = UTIL_PlayerByUserId( userid );
		if ( player && player->IsLocalPlayer( player ) )
		{
			InvalidateLayout( true, true );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::OnTick( void )
{
	if ( !CTerrorGameRules::IsSurvivalMode() )
		return;

	if ( TerrorGameRules() && TerrorGameRules()->GetRoundStartTime() <= 0.f )
	{
		// show Something here until the round starts
		SetPreRoundTime();
	}

	// Compare our current time to the target time
	float flCurrentTime = TerrorGameRules() ? TerrorGameRules()->GetRoundDuration( TEAM_SURVIVOR ) : 0.f;
	float flTargetTime = m_flTargetTime;

	static int THIRTY_MIN = 60 * 30;
	if ( !m_bReportedPositionat30Min && flCurrentTime >= THIRTY_MIN )
	{
		IGameEvent * newEvent = gameeventmanager->CreateEvent( "survival_at_30min" );
		if( newEvent )
		{
			gameeventmanager->FireEvent( newEvent );
		}

		m_bReportedPositionat30Min = true;
	}

	// Update the circular progress bar
	if ( m_pProgress && m_bIsTimerActive && flTargetTime > m_flLastTargetTime )
	{
		m_pProgress->SetProgress( ( flTargetTime - flCurrentTime)  / ( flTargetTime - m_flLastTargetTime ) );
	}

	if ( !m_bIsTargetTimeWithinRange )
	{
		if ( flCurrentTime && ( flTargetTime > flCurrentTime ) && (flTargetTime - flCurrentTime <= hud_survival_target_time_range.GetFloat()) )
		{
			// The current time is now x seconds away from the target time
			OnTargetTimeWithinRange();
		}
	}
	else
	{
		if ( flCurrentTime >= flTargetTime )
		{
			// We've reached the target time
			OnTargetTimeReached();
		}
	}

	SetCurrentTime( flCurrentTime );

	// Allow for animation of the target time transition effect
	if ( m_pTargetTransition )
	{
		m_pTargetTransition->SetPos( m_nTargetTransitionStart.x + m_nTargetTransitionXOffset, m_nTargetTransitionStart.y + m_nTargetTransitionYOffset );
	}
}

//--------------------------------------------------------------------------------------------------------
// Get the medal times, player times, and world record times for the current map
//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::CollectGoalTimes( void )
{
	if ( !TerrorPlayerResource() || !TerrorGameRules() )
		return;

	m_vecSortedGoals.RemoveAll();

	// Get the players' top times
	float flMinTime = FLT_MAX;
	for ( int iPlayer = 1; iPlayer <= MAX_PLAYERS; ++iPlayer )
	{
		float flBestTime = TerrorPlayerResource()->GetSurvivalRecordTime( iPlayer );
		C_TerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( iPlayer ) );
		if ( pPlayer && pPlayer->WasPresentAtSurvivalStart() && !pPlayer->IsBot() )
		{
			// Track the lowest player time
			flMinTime = MIN( flMinTime, flBestTime );

			if ( flBestTime > 0 )
			{
				TeamGoal_t playerTime;
				playerTime.m_type = GOAL_TYPE_PLAYER_RECORD;
				playerTime.m_nID = pPlayer->GetUserID();
				playerTime.m_flTime = flBestTime;

				m_vecSortedGoals.Insert( playerTime );
			}
		}
	}

	// If we have no player times, reset this so all the medal goals will appear 
	if ( flMinTime == FLT_MAX )
	{
		flMinTime = 0.f;
	}

	// Get the medal times
	for ( int i = 0; i < SURVIVAL_MAX_MEDALS; ++i )
	{
		TeamGoal_t medalTime;
		medalTime.m_type = GOAL_TYPE_MEDAL;
		medalTime.m_nID = i;
		medalTime.m_flTime = TerrorGameRules()->GetSurvivalMedalTime( (SurvivalMedal_t)i );

		// Compare medal time to min player time so we don't show a medal that everyone has already earned
		if ( medalTime.m_flTime > 0.f && medalTime.m_flTime > flMinTime )
		{
			m_vecSortedGoals.Insert( medalTime );
		}
	}

	// Add the team record time
	TeamGoal_t teamRecordTime;
	teamRecordTime.m_type = GOAL_TYPE_TEAM_RECORD;
	teamRecordTime.m_nID = 3;
	teamRecordTime.m_flTime = TerrorGameRules()->GetTeamBestRoundTime();
	if ( teamRecordTime.m_flTime > 0 )
	{
		m_vecSortedGoals.Insert( teamRecordTime );
	}
}

//--------------------------------------------------------------------------------------------------------
bool CHudSurvivalTimer::IncrementGoal( void )
{
	bool bRet = false;
	if ( m_iGoalIndex < m_vecSortedGoals.Count() - 1 )
	{
		++m_iGoalIndex;
		bRet = true;
	}

	// Need to skip over duplicate times.
	// While the next goal time is equivalent to the current goal time, move ahead to the next time
	while ( ( m_iGoalIndex < m_vecSortedGoals.Count() - 1 ) && ( m_vecSortedGoals[m_iGoalIndex].m_flTime == m_vecSortedGoals[m_iGoalIndex + 1].m_flTime ) )
	{
		++m_iGoalIndex;
		bRet = true;
	}

	return bRet;
}

//--------------------------------------------------------------------------------------------------------
const TeamGoal_t *CHudSurvivalTimer::GetCurrentGoal( void ) const
{
	if ( !Q_stricmp( mp_gamemode.GetString(), "versussurvival" ) )
	{
		static TeamGoal_t goal;
		goal.m_type = GOAL_TYPE_VERSUS_RECORD;
		goal.m_nID = 4;
		goal.m_flTime = TerrorGameRules()->GetTeamBestRoundTime();
		return &goal;
	}

	if ( m_iGoalIndex >= 0 && m_iGoalIndex < m_vecSortedGoals.Count() )
	{
		return &m_vecSortedGoals[ m_iGoalIndex ];
	}
	return NULL;
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::UpdateCurrentGoalIcon( void )
{
	if ( !m_pGoalImage )
		return;

	const char *pIconName = "";

	const TeamGoal_t *pGoal = GetCurrentGoal();
	if ( pGoal )
	{
		switch ( pGoal->m_type )
		{
		case GOAL_TYPE_PLAYER_RECORD:
			pIconName = "icon_player_record_small";
			break;

		case GOAL_TYPE_TEAM_RECORD:
			pIconName = "icon_team_record_small";
			break;

		case GOAL_TYPE_VERSUS_RECORD:
			if ( m_flTargetTime > 0.f )
			{
				pIconName = "icon_team_record_small";
			}
			break;

		case GOAL_TYPE_MEDAL:
			switch( GetCurrentGoal()->m_nID )
			{
			case 0:
				pIconName = "icon_bronze_medal_small";
				break;

			case 1:
				pIconName = "icon_silver_medal_small";
				break;

			case 2:
				pIconName = "icon_gold_medal_small";
				break;
			}
			break;
		}
	}

	m_pGoalImage->SetIcon( pIconName );
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::SetCurrentTime( float flCurrentTime )
{
	if ( flCurrentTime != m_flCurrentTime )
	{
		// Catch the round start
		if ( m_flCurrentTime == 0 && flCurrentTime > 0 )
		{
			OnTimerStarted();
		}

		m_flCurrentTime = flCurrentTime;
		OnCurrentTimeChanged();
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::SetTargetTime( float flTargetTime, bool bAnimate )
{
	if ( flTargetTime != m_flTargetTime )
	{
		m_flLastTargetTime = m_flTargetTime;
		m_flTargetTime = flTargetTime;
		OnTargetTimeChanged();

		if ( bAnimate )
		{
			AnimateTargetTransition();
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::SetPreRoundTime( void )
{
	// Grab either the team best time or the local player's record time
	bool bUseTeamTime = true;
	float flInitialTime = TerrorGameRules()->GetTeamBestRoundTime();
	if ( flInitialTime <= 0.f )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( localPlayer && TerrorPlayerResource() )
		{
			flInitialTime = TerrorPlayerResource()->GetSurvivalRecordTime( localPlayer->entindex() );
			bUseTeamTime = false;
		}
	}

	if ( flInitialTime != m_flInitialTime )
	{
		m_flInitialTime = flInitialTime;

		if ( bUseTeamTime)
		{
			SetControlString( "NextGoalDescriptor", "#L4D_SurvivalTimer_TeamBest" );
		}
		else
		{
			SetControlString( "NextGoalDescriptor", "#L4D_SurvivalTimer_YourBest" );
		}

		SetTargetTime( flInitialTime, false );

		if ( m_pGoalImage )
		{
			if ( flInitialTime > 0.f )
			{
				m_pGoalImage->SetIcon( "icon_team_record_small" );
			}
			else
			{
				SetControlString( "NextGoalDescriptor", "" );
				m_pGoalImage->SetIcon( "" );
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::OnTimerStarted( void )
{
	// Target time may have been displaying the team's best time,
	// so now that the round started slam it to zero.
	m_flTargetTime = 0.f;

	CollectGoalTimes();
	IncrementGoal();
	if ( GetCurrentGoal() )
	{
		SetTargetTime( GetCurrentGoal()->m_flTime, true );
	}
	UpdateCurrentGoalIcon();
	m_bIsTimerActive = true;
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::OnTargetTimeWithinRange( void )
{
	m_bIsTargetTimeWithinRange = true;
}

//--------------------------------------------------------------------------------------------------------
static void FireSurvivalGoalEvent( const char *pGoalName, int id, int userid )
{
	// Don't send these events to players that joined the survival in progress
	C_TerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByUserId( userid ) );
	if ( pPlayer && !pPlayer->WasPresentAtSurvivalStart() )
		return;

	IGameEvent *event = gameeventmanager->CreateEvent( "survival_goal_reached" );
	if ( event )
	{
		event->SetString( "goalname", pGoalName );
		event->SetInt( "id", id );
		event->SetInt( "userid", userid );
		gameeventmanager->FireEventClientSide( event );

		// Play an exciting sound
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, CFmtStr( "Survival.%s", pGoalName ) );
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::OnTargetTimeReached( void )
{
	// Fire an event for the game instructor
	const TeamGoal_t *pGoal = GetCurrentGoal();
	if ( pGoal )
	{
		switch( pGoal->m_type )
		{
		case GOAL_TYPE_MEDAL:
			// Only send this event to local players who haven't earned this medal yet
			FOR_EACH_VALID_SPLITSCREEN_PLAYER( i )
			{
				C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( i );
				if ( localPlayer )
				{
					float flBestTime = TerrorPlayerResource()->GetSurvivalRecordTime( localPlayer->entindex() );
					if ( pGoal->m_flTime > flBestTime )
					{
						FireSurvivalGoalEvent( "medal", pGoal->m_nID, localPlayer->GetUserID() );
					}
					else
					{
						FireSurvivalGoalEvent( "nomedal", pGoal->m_nID, localPlayer->GetUserID() );
					}
				}
			}
			break;

		case GOAL_TYPE_PLAYER_RECORD:
			// goal id is also the player id
			FireSurvivalGoalEvent( "player_record", pGoal->m_nID, pGoal->m_nID );
			break;

		case GOAL_TYPE_TEAM_RECORD:
			// team goal, doesn't use player id
			FireSurvivalGoalEvent( "team_record", pGoal->m_nID, 0 );
			break;

		case GOAL_TYPE_VERSUS_RECORD:
			// versus goal, doesn't use player id
			FireSurvivalGoalEvent( "versus_record", pGoal->m_nID, 0 );
			break;
		}
	}

	// Set the next target time
	if ( IncrementGoal() )
	{
		if ( GetCurrentGoal() )
		{
			SetTargetTime( GetCurrentGoal()->m_flTime, true );
		}
		UpdateCurrentGoalIcon();
	}
	else
	{
		// Start the transition animation
		GetFullscreenClientMode()->GetViewportAnimationController()->StartAnimationSequence( "RecordTimeTransition" );
		m_bIsGoalListDepleted = true;
	}

	m_bIsTargetTimeWithinRange = false;
}

//--------------------------------------------------------------------------------------------------------
void SplitTime( float flTime, int &nMinutes, int &nSeconds, int &nFraction ) 
{ 
	int nWholePart = (int)floorf( flTime );
	nFraction = (int)floorf( ( flTime - nWholePart + 0.005f ) * 100 );
	if ( nFraction > 99 )
	{
		++nWholePart;
		nFraction = 0;
	}
	nMinutes = nWholePart / 60;
	nSeconds = nWholePart % 60;
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::OnCurrentTimeChanged( void )
{
	// Update the current time display with the new current time
	int nMinutes, nSeconds, nFraction;
	SplitTime( m_flCurrentTime, nMinutes, nSeconds, nFraction );

	wchar_t wszCurrentTime[16];
	V_snwprintf( wszCurrentTime, sizeof(wszCurrentTime), L"%02d:%02d.%02d", nMinutes, nSeconds, nFraction );
	if ( m_pCurrentTimeDigits )
	{
		m_pCurrentTimeDigits->SetText( wszCurrentTime );
	}

	static int nPreviousSeconds = 0;
	if ( m_bIsTargetTimeWithinRange && nSeconds != nPreviousSeconds )
	{
		// Flash the timer every second when we're within range of the target time
		GetFullscreenClientMode()->GetViewportAnimationController()->StartAnimationSequence( "FlashCurrentTime" );

		// Play an exciting sound
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Survival.countdown" );

		nPreviousSeconds = nSeconds;
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::OnTargetTimeChanged( void )
{
	if ( !m_pTargetTimeDigits || !m_pTargetTransition )
	{
		Warning( "Missing survival target timer element\n" );
		return;
	}

	// Copy the properties of the target time label into the transition label.
	// The transition label will stand in as the old target time so we can do a 
	// transition effect to the next target time.
	int x, y, w, t;
	wchar_t wszTargetTime[16] = {0};

	m_pTargetTimeDigits->GetText( wszTargetTime, sizeof( wszTargetTime ) / sizeof( wchar_t ) );
	m_pTargetTimeDigits->GetBounds( x, y, w, t );

	m_pTargetTransition->SetText( wszTargetTime );
	m_pTargetTransition->SetBounds( x, y, w, t );

	// Update the target time display with the new target time
	int nMinutes, nSeconds, nFraction;
	SplitTime( m_flTargetTime, nMinutes, nSeconds, nFraction );

	V_snwprintf( wszTargetTime, sizeof(wszTargetTime), L"%02d:%02d.%02d", nMinutes, nSeconds, nFraction );
	m_pTargetTimeDigits->SetText( wszTargetTime );

	static const char *m_pszMedalLocalizationKeys[] = { "#L4D_SurvivalTimer_Description_Bronze", 
														"#L4D_SurvivalTimer_Description_Silver", 
														"#L4D_SurvivalTimer_Description_Gold" };

	// Update the target description label
	wchar_t wszDescription[ MAX_PLAYER_NAME_LENGTH * 2 ];
	const TeamGoal_t *pGoal = GetCurrentGoal();
	if ( pGoal )
	{
		switch ( pGoal->m_type )
		{
		case GOAL_TYPE_MEDAL:
			Q_wcsncpy( wszDescription, g_pVGuiLocalize->FindSafe( m_pszMedalLocalizationKeys[pGoal->m_nID] ), sizeof( wszDescription ) );
			break;

		case GOAL_TYPE_PLAYER_RECORD:
			{
				C_BasePlayer *pPlayer = UTIL_PlayerByUserId( pGoal->m_nID );
				if ( pPlayer )
				{
					// Show "MrMagoo's best"
					wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
					g_pVGuiLocalize->ConvertANSIToUnicode( pPlayer->GetPlayerName(), wszPlayerName, sizeof( wszPlayerName ) );
					g_pVGuiLocalize->ConstructString( wszDescription, sizeof( wszDescription ), g_pVGuiLocalize->FindSafe( "#L4D_SurvivalTimer_DescriptionFmt" ), 1, wszPlayerName );
				}
				break;
			}

		case GOAL_TYPE_TEAM_RECORD:
			Q_wcsncpy( wszDescription, g_pVGuiLocalize->FindSafe( "#L4D_SurvivalTimer_Description_TeamRecord" ), sizeof( wszDescription ) );
			break;

		case GOAL_TYPE_VERSUS_RECORD:
			Q_wcsncpy( wszDescription, g_pVGuiLocalize->FindSafe( "#L4D360UI_VersusSurvival_TimeToBeat" ), sizeof( wszDescription ) );
			break;
		}

		SetControlString( "NextGoalDescriptor", wszDescription );
	}


}

//--------------------------------------------------------------------------------------------------------
void CHudSurvivalTimer::AnimateTargetTransition( void )
{
	if ( !m_pTargetTimeDigits || !m_pTargetTransition )
		return;

	m_pTargetTimeDigits->SetAlpha( 0 );
	m_pTargetTransition->SetAlpha( 255 );

	int x, y;
	m_pTargetTimeDigits->GetPos( x, y );
	m_nTargetTransitionStart.Init( x, y );
	m_nTargetTransitionXOffset = 0;
	m_nTargetTransitionYOffset = 0;

	// Start the transition animation
	GetFullscreenClientMode()->GetViewportAnimationController()->StartAnimationSequence( "TargetTimeTransition" );
}

