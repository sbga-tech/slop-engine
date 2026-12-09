//========= Copyright � 1996-2005, Valve Corporation, All rights reserved. ============//
//
//=====================================================================================//

#include "cbase.h"
#include "scavengemodescoreboard.h"
#include "vgui/ivgui.h"
#include "vgui/ilocalize.h"
#include "vgui/isurface.h"
#include "vgui_controls/label.h"
#include "vgui_avatarimage.h"
#include "clientterrorplayerresource.h"
#include "terrorgamerules.h"
#include "statcollection.h"
#include "iconpanel.h"
#include "survivorbot/survivorbotclient.h"
#include "iclientmode.h"
#include "fmtstr.h"

#ifndef	NO_STEAM
#include	"CegClientWrapper.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

DECLARE_BUILD_FACTORY( CScavengeRoundPanel );

// Defined in SurvivalTimer.cpp
void SplitTime( float flTime, int &nMinutes, int &nSeconds, int &nFraction );

#define SSB_BASE_TICKRATE		250

// Score anim states
enum
{
	SCOREANIM_NONE,
	SCOREANIM_DELAY,
	SCOREANIM_FIRST_TEAM,
	SCOREANIM_SECOND_TEAM,
	SCOREANIM_TEAM_SWAP_TIP,
	SCOREANIM_SHOW_TIE_PANEL,
	SCOREANIM_HIDE_TIE_PANEL,
	SCOREANIM_ROUND_TIMES,
	SCOREANIM_TIME_RESULT,
	SCOREANIM_FINISH_ROUND,
	SCOREANIM_FINISH_MATCH,
	SCOREANIM_FINISHED,
};

enum
{
	SCOREANIM_TYPE_INCREMENT,
	SCOREANIM_TYPE_LERP,
};

scoreAnim_t g_midRoundScoreAnim[] = 
{
	{ SCOREANIM_DELAY,			0.5 },
	{ SCOREANIM_FIRST_TEAM,		1.5 },
	{ SCOREANIM_TEAM_SWAP_TIP,	1.0 },
	{ SCOREANIM_FINISHED,		1.0 },
};

scoreAnim_t g_endRoundScoreAnim[] = 
{
	{ SCOREANIM_DELAY,			0.5 },
	{ SCOREANIM_SECOND_TEAM,	0.0 },
	{ SCOREANIM_FINISH_ROUND,	1.0 },
	{ SCOREANIM_FINISHED,		1.0 },
};

scoreAnim_t g_tieRoundScoreAnim[] = 
{
	{ SCOREANIM_DELAY,			0.5 },
	{ SCOREANIM_SECOND_TEAM,	1.5 },
	{ SCOREANIM_SHOW_TIE_PANEL,	1.0 },
	{ SCOREANIM_ROUND_TIMES,	0.5 },
	{ SCOREANIM_TIME_RESULT,	2.5 },
	{ SCOREANIM_HIDE_TIE_PANEL,	0.0 },
	{ SCOREANIM_FINISH_ROUND,	1.0 },
	{ SCOREANIM_FINISHED,		1.0 },
};

scoreAnim_t g_tieMatchScoreAnim[] = 
{
	{ SCOREANIM_DELAY,			0.5 },
	{ SCOREANIM_SECOND_TEAM,	1.5 },
	{ SCOREANIM_SHOW_TIE_PANEL,	1.0 },
	{ SCOREANIM_ROUND_TIMES,	0.5 },
	{ SCOREANIM_TIME_RESULT,	2.5 },
	{ SCOREANIM_HIDE_TIE_PANEL,	0.0 },
	{ SCOREANIM_FINISH_MATCH,	1.0 },
	{ SCOREANIM_FINISHED,		1.0 },
};

scoreAnim_t g_endMatchScoreAnim[] = 
{
	{ SCOREANIM_DELAY,			0.5 },
	{ SCOREANIM_SECOND_TEAM,	1.5 },
	{ SCOREANIM_FINISH_MATCH,	1.0 },
	{ SCOREANIM_FINISHED,		1.0 },
};

ConVar scavenge_scoreboard_survivor_score_effect_delay( "scavenge_scoreboard_survivor_score_effect_delay", "0.25", FCVAR_DEVELOPMENTONLY );
ConVar scavenge_scoreboard_round_time_effect_delay( "scavenge_scoreboard_round_time_effect_delay", "0.05", FCVAR_DEVELOPMENTONLY );
ConVar scavenge_scoreboard_round_time_effect_duration( "scavenge_scoreboard_round_time_effect_duration", "3.0", FCVAR_DEVELOPMENTONLY );
ConVar scavenge_scoreboard_round_sound_effect_interval( "scavenge_scoreboard_round_sound_effect_interval", "0.1", FCVAR_DEVELOPMENTONLY );

static const char *g_pTeamScorePanelNames[] = { "RoundFirstTeamScore", "RoundSecondTeamScore" };

//--------------------------------------------------------------------------------------------------------
bool InitSplitscreenScoreboardIcons( vgui::Panel *pPanel )
{
	// on 360, if splitscreen and players are on opposite teams, show the controller icons
	bool bPlayersOnOppositeTeams = false;
	if ( IsX360() )
	{
		int iFirstFoundTeam = TEAM_INVALID;

		int iControllers[MAX_SPLITSCREEN_PLAYERS] = { 0 };

		FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
			if ( localPlayer )
			{
				iControllers[hh] = XBX_GetUserId( hh );
				if ( iFirstFoundTeam == TEAM_INVALID )
				{
					iFirstFoundTeam = localPlayer->GetTeamNumber();
				}
				else if ( iFirstFoundTeam != localPlayer->GetTeamNumber() )
				{
					bPlayersOnOppositeTeams = true;
				}
			}
		}

		if ( bPlayersOnOppositeTeams )
		{
			CIconPanel *pLeft = dynamic_cast< CIconPanel* >( pPanel->FindChildByName( "XboxIconYourTeam" ) );
			if ( pLeft )
			{
				int tall = pLeft->GetTall();
				pLeft->SetSize( tall, tall );
				pLeft->SetIcon( CFmtStr( "icon_360_controller_%d", iControllers[0] + 1 ) );
			}

			CIconPanel *pRight = dynamic_cast< CIconPanel* >( pPanel->FindChildByName( "XboxIconEnemyTeam" ) );
			if ( pRight )
			{
				int tall = pRight->GetTall();
				pRight->SetSize( tall, tall );
				pRight->SetIcon( CFmtStr( "icon_360_controller_%d", iControllers[1] +1 ) );
			}
		}
		else
		{
			Panel *pLeft = pPanel->FindChildByName( "XboxIconYourTeam" );
			if ( pLeft )
			{
				pLeft->SetWide( 0 );
			}

			Panel *pRight = pPanel->FindChildByName( "XboxIconEnemyTeam" );
			if ( pRight )
			{
				pRight->SetWide( 0 );
			}
		}
	}
	return bPlayersOnOppositeTeams;
}

//--------------------------------------------------------------------------------------------------------
CScavengeRoundPanel::CScavengeRoundPanel( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
}

//--------------------------------------------------------------------------------------------------------
void CScavengeRoundPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/ScavengeRoundPanel.res" );

	m_pScheme = pScheme;
	BaseClass::ApplySchemeSettings( pScheme );
}

//--------------------------------------------------------------------------------------------------------
void CScavengeRoundPanel::SetTeamScore( int iYourTeam, int nScore )
{
	if ( nScore >= 0 )
	{
		SetControlString( g_pTeamScorePanelNames[iYourTeam-1], CFmtStr( "%d", nScore ).Access() );
	}
	else
	{
		SetControlString( g_pTeamScorePanelNames[iYourTeam-1], "" );
	}
}

//--------------------------------------------------------------------------------------------------------
void CScavengeRoundPanel::SetTeamScoreColor( int iYourTeam, const char *pColorName )
{
	vgui::Panel *pPanel = FindChildByName( g_pTeamScorePanelNames[iYourTeam-1] );
	if ( pPanel )
	{
		pPanel->SetFgColor( m_pScheme->GetColor( pColorName, Color( 255, 255, 255, 255 ) ) );
	}
}

//--------------------------------------------------------------------------------------------------------
void CScavengeRoundPanel::UpdateScoreColors( int iRoundWinningTeam, int m_iYourVersusTeam, int m_iEnemyVersusTeam )
{
	// fill in both scores for all previous rounds
	SetTeamScoreColor( 1, "MediumGray" );
	SetTeamScoreColor( 2, "MediumGray" );

	if ( iRoundWinningTeam == m_iYourVersusTeam || iRoundWinningTeam == 0 )
	{
		SetTeamScoreColor( 1, "BrightGreen" );
	}
	if ( iRoundWinningTeam == m_iEnemyVersusTeam || iRoundWinningTeam == 0 )
	{
		SetTeamScoreColor( 2, "BrightGreen" );
	}
}

DECLARE_BUILD_FACTORY( CScavengeModeScoreboard );

//--------------------------------------------------------------------------------------------------------
CScavengeModeScoreboard::CScavengeModeScoreboard( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	for ( int i = 0; i < MAX_SCAVENGE_ROUNDS; ++i )
	{
		m_pRoundPanels[i] = new CScavengeRoundPanel( this, CFmtStr( "Round%dPanel", i+1 ) );
	}

	// last element is the final score panel
	m_pRoundPanels[MAX_SCAVENGE_ROUNDS] = new CScavengeRoundPanel( this, "FinalScorePanel" );

	m_pTieBreakerPanel = new vgui::EditablePanel( this, "TieBreakerPanel" );

	vgui::ivgui()->AddTickSignal( GetVPanel(), SSB_BASE_TICKRATE );
}

//--------------------------------------------------------------------------------------------------------
CScavengeModeScoreboard::~CScavengeModeScoreboard()
{
	// last element is the final score panel
	for ( int i = 0; i <= MAX_SCAVENGE_ROUNDS; ++i )
	{
		delete m_pRoundPanels[i];
	}
	delete m_pTieBreakerPanel;
}

//--------------------------------------------------------------------------------------------------------
void CScavengeModeScoreboard::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/ScavengeModeScoreboard.res" );

	m_pTieBreakerPanel->LoadControlSettings( "Resource/UI/scavengetiebreakerpanel.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	// No background
	SetPaintBackgroundType( 0 );
	SetPaintBackgroundEnabled( false );

	for ( int i = 0; i <= MAX_SCAVENGE_ROUNDS; ++i )
	{
		m_pRoundPanels[i]->MakeReadyForUse();
	}
	m_pTieBreakerPanel->MakeReadyForUse();

	m_pYourRoundTimeLabel = dynamic_cast< vgui::Label* >( m_pTieBreakerPanel->FindChildByName( "YourTeamTime" ) );
	m_pEnemyRoundTimeLabel = dynamic_cast< vgui::Label* >( m_pTieBreakerPanel->FindChildByName( "EnemyTeamTime" ) );

	Init();
}

//--------------------------------------------------------------------------------------------------------
void CScavengeModeScoreboard::Init( void )
{
	if ( !TerrorGameRules() || !TerrorPlayerResource() )
		return;

	m_pActiveScoreAnim = NULL;
	m_pTieBreakerPanel->SetVisible( false );
	SetControlVisible( "RoundInfoMessage", false );
	SetControlVisible( "RoundTipMessage", false );

	// set up all of the data that we need
	int iYourTeam = TerrorPlayerResource()->GetTeam( GetLocalPlayerIndex() );
	int iEnemyTeam = (iYourTeam == TEAM_SURVIVOR) ? TEAM_ZOMBIE : TEAM_SURVIVOR;
	m_iYourVersusTeam = TerrorGameRules()->GetVersusTeamFor( iYourTeam );
	m_iEnemyVersusTeam = TerrorGameRules()->GetVersusTeamFor( iEnemyTeam );

	m_nYourRoundWins = TerrorGameRules()->GetScavengeMatchScore( iYourTeam );
	m_nEnemyRoundWins = TerrorGameRules()->GetScavengeMatchScore( iEnemyTeam );
	int iWinningTeam = TerrorGameRules()->GetWinningTeamNumber();

	int iRoundNumber = TerrorGameRules()->GetRoundNumber();
	int iRoundLimit = TerrorGameRules()->GetRoundLimit();

	InitSplitscreenScoreboardIcons( this );

	wchar_t text[MAX_PATH];
	wchar_t num[5];

	// "Current Round: X"
#ifdef WIN32
	V_snwprintf( text, sizeof(text), L"%s: %d", g_pVGuiLocalize->Find( "#L4D_Scavenge_Round_Current" ), iRoundNumber );
#else
	V_snwprintf( text, sizeof(text), L"%S: %d", g_pVGuiLocalize->Find( "#L4D_Scavenge_Round_Current" ), iRoundNumber );
#endif
	SetControlString( "RoundLabel", text );

	// "Playing Best of Y"
	V_snwprintf( num, sizeof(num), L"%d", iRoundLimit );
	g_pVGuiLocalize->ConstructString( text, sizeof( text ), g_pVGuiLocalize->Find( "#L4D_Scavenge_RoundLimit" ), 1, num );
	SetControlString( "RoundLimitLabel", text );	

	// Set the appropriate status message
	if ( !TerrorGameRules()->InSecondHalfOfRound() )
	{
		// First half-round finished, about to flip teams
		SetControlString( "RoundTipMessage", "#L4D_Scavenge_TeamFlip" );

		// Set the reason the round ended
		const char *pReasonString;
		if ( TerrorGameRules()->GetScavengeItemsRemaining() <= 0 )
		{
			pReasonString = "#L4D_Scavenge_Map_Cleared";
		}
		else if ( TerrorGameRules()->GetRemainingAccumulatedTime() <= 0.f )
		{
			pReasonString = "#L4D_Scavenge_Time_Expired";		
		}
		else
		{
			pReasonString = "#L4D_Scavenge_Survivors_Wiped";
		}
		SetControlString( "RoundInfoMessage", pReasonString );
		SetControlVisible( "RoundInfoMessage", true );

		m_pActiveScoreAnim = g_midRoundScoreAnim;
	}
	else
	{
		// Full match complete?
		int iWinningScore = iRoundLimit / 2 + 1;
		bool bYouWin = m_nYourRoundWins >= iWinningScore;
		bool bEnemyWin = m_nEnemyRoundWins >= iWinningScore;
		bool bTieMatch = ( m_nYourRoundWins == m_nEnemyRoundWins );
		bool bRoundsRemaining = ( iRoundLimit - iRoundNumber ) > 0;

		int iSurvivorScore = TerrorGameRules()->GetScavengeTeamScore( TEAM_SURVIVOR );
		int iZombieScore = TerrorGameRules()->GetScavengeTeamScore( TEAM_ZOMBIE );
		m_pActiveScoreAnim = ( iSurvivorScore == iZombieScore ) ? g_tieMatchScoreAnim : g_endMatchScoreAnim;

		if ( ( bYouWin || bEnemyWin ) && ( !bTieMatch || !bRoundsRemaining ) )
		{
			// Match is complete
			SetControlString( "RoundTipMessage", "" );
			if ( m_nYourRoundWins > m_nEnemyRoundWins )
			{
				SetControlString( "RoundInfoMessage", "#L4D_Scavenge_MatchWon" );
			}
			else if ( m_nEnemyRoundWins > m_nYourRoundWins )
			{
				SetControlString( "RoundInfoMessage", "#L4D_Scavenge_MatchLost" );
			}
			else
			{
				SetControlString( "RoundInfoMessage", "#L4D_Scavenge_MatchTied" );
			}
		}
		else
		{
			// Full round complete
			const char *pNextRoundTip = "#L4D_Scavenge_NextRound";
			m_pActiveScoreAnim = g_endRoundScoreAnim;

 			if ( iSurvivorScore == iZombieScore )
 			{
				m_pActiveScoreAnim = g_tieRoundScoreAnim;

				if ( iSurvivorScore == 0 )
				{
					m_pTieBreakerPanel->SetControlString( "TieBreakerMethodLabel", "#L4D_Scavenge_TieBreaker_Description_Zero" );	
				}
				else if ( iSurvivorScore == 1 )
				{
					m_pTieBreakerPanel->SetControlString( "TieBreakerMethodLabel", "#L4D_Scavenge_TieBreaker_Description_Singular" );	
				}
				else
				{
					V_snwprintf( num, sizeof(num), L"%d", iSurvivorScore );
					g_pVGuiLocalize->ConstructString( text, sizeof( text ), g_pVGuiLocalize->Find( "#L4D_Scavenge_TieBreaker_Description" ), 1, num );
					m_pTieBreakerPanel->SetControlString( "TieBreakerMethodLabel", text );	
				}
			}

			if ( iWinningTeam == 0 )
			{
				SetControlString( "RoundInfoMessage", "#L4D_Scavenge_Tie" );
			}
			else if ( iWinningTeam == m_iYourVersusTeam )
			{
				SetControlString( "RoundInfoMessage", "#L4D_Scavenge_RoundWon" );
				pNextRoundTip = "#L4D_Scavenge_EnemyFirst";
			}
			else
			{
				SetControlString( "RoundInfoMessage", "#L4D_Scavenge_RoundLost" );
				pNextRoundTip = "#L4D_Scavenge_YouFirst";
			}

			V_snwprintf( num, sizeof(num), L"%d", iRoundNumber + 1 );
			g_pVGuiLocalize->ConstructString( text, sizeof( text ), g_pVGuiLocalize->Find( pNextRoundTip ), 1, num );
			SetControlString( "RoundTipMessage", text );
		}
	}

	// Fill in the scores for each round
	int nfinalScoreXPos = 0;
	int nFinalScoreYPos = 0;
	for ( int iRound = 1; iRound <= MAX_SCAVENGE_ROUNDS; ++iRound )
	{
		CScavengeRoundPanel *pRoundPanel = m_pRoundPanels[iRound - 1];
		if ( !pRoundPanel )
			continue;

		int nTopTeamScore = -1;
		int nBottomTeamScore = -1;

		if ( iRound <= iRoundNumber )
		{
			bool bFirstHalf = ( m_iYourVersusTeam == 1 );
			nTopTeamScore = TerrorGameRules()->GetScavengeRoundHalfScore( bFirstHalf, iRound );
			nBottomTeamScore = TerrorGameRules()->GetScavengeRoundHalfScore( !bFirstHalf, iRound );

			if ( iRound < iRoundNumber )
			{
				pRoundPanel->UpdateScoreColors( TerrorGameRules()->GetWinningTeamNumber( iRound ), m_iYourVersusTeam, m_iEnemyVersusTeam );
			}
			else if ( TerrorGameRules()->InSecondHalfOfRound() )
			{
				// just finished the second half of the current round
				// set up the animation variables for the team that just finished playing
				m_pRoundScorePanel = pRoundPanel;
				m_nYourScore = nTopTeamScore;
				m_nEnemyScore = nBottomTeamScore;
				if ( iYourTeam == TEAM_SURVIVOR )
				{
					m_iTargetTeam = 1;
					m_nTargetScore = nTopTeamScore;
					nTopTeamScore = -1;
				}
				else
				{
					m_iTargetTeam = 2;
					m_nTargetScore = nBottomTeamScore;
					nBottomTeamScore = -1;
				}
			}
			else
			{
				// just finished the first half of the current round
				pRoundPanel->SetTeamScoreColor( 1, "White" );
				pRoundPanel->SetTeamScoreColor( 2, "White" );

				// set up the animation variables for the team that just finished playing
				m_pRoundScorePanel = pRoundPanel;
				m_nTargetScore = TerrorGameRules()->GetScavengeTeamScore( TEAM_SURVIVOR, iRound );
				m_iTargetTeam = (iYourTeam == TEAM_SURVIVOR ) ? 1 : 2;

				// clear these so they don't get displayed yet
				nTopTeamScore = -1;
				nBottomTeamScore = -1;
			}
		}

		// Only show panels for the rounds that we'll be playing
		if ( iRound <= iRoundLimit )
		{
			pRoundPanel->SetVisible( true );
			pRoundPanel->SetTeamScore( 1, nTopTeamScore );
			pRoundPanel->SetTeamScore( 2, nBottomTeamScore );

			// Push over the final score panel
			pRoundPanel->GetPos( nfinalScoreXPos, nFinalScoreYPos );
		}
		else
		{
			pRoundPanel->SetVisible( false );
		}
	}

	// update the score total panel
	CScavengeRoundPanel *pfinalScorePanel = m_pRoundPanels[MAX_SCAVENGE_ROUNDS];
	pfinalScorePanel->SetPos( nfinalScoreXPos + pfinalScorePanel->GetWide() * 1.5, nFinalScoreYPos );

	// at the end of a full round, initialize the winning team's score display 
	// with one less point, so we can animate the increment
	bool bAnimateYourScore = false;
	bool bAnimateEnemyScore = false;
	if ( TerrorGameRules()->InSecondHalfOfRound() )
	{
		bAnimateYourScore = iWinningTeam == 0 || iWinningTeam == m_iYourVersusTeam;
		bAnimateEnemyScore = iWinningTeam == 0 || iWinningTeam == m_iEnemyVersusTeam;

	}
	pfinalScorePanel->SetTeamScoreColor( 1, "White" );
	pfinalScorePanel->SetTeamScoreColor( 2, "White" );
	pfinalScorePanel->SetTeamScore( 1, bAnimateYourScore ? m_nYourRoundWins - 1 : m_nYourRoundWins );
	pfinalScorePanel->SetTeamScore( 2, bAnimateEnemyScore ? m_nEnemyRoundWins - 1 : m_nEnemyRoundWins );
	m_pFinalScorePanel = pfinalScorePanel;

	StartScoreAnimation();
}

//--------------------------------------------------------------------------------------------------------
void CScavengeModeScoreboard::OnTick( void )
{
	if ( !IsVisible() || (GetParent() && !GetParent()->IsVisible()) )
		return;

	Update();
}

//--------------------------------------------------------------------------------------------------------
void CScavengeModeScoreboard::Update( void )
{
	// If we're in the middle of doing our score animation, just handle that
	if ( m_pActiveScoreAnim )
	{
		UpdateScoreAnimation();
	}
}

//--------------------------------------------------------------------------------------------------------
void CScavengeModeScoreboard::StartScoreAnimation( void )
{
	if ( !m_pActiveScoreAnim )
		return;

	m_nCurrentScore = 0;
	m_flAnimStartedAt = 0;
	m_flNextSoundTime = 0;
	m_iScoreAnimStateIdx = -1;
	m_iScoreAnimState = SCOREANIM_NONE;
	m_flNextAnimStateTime = gpGlobals->curtime;

	UpdateScoreAnimation();

	IGameEvent * newEvent = gameeventmanager->CreateEvent( "start_score_animation" );
	if ( newEvent )
	{
		gameeventmanager->FireEvent( newEvent );
	}
}

//--------------------------------------------------------------------------------------------------------
void CScavengeModeScoreboard::UpdateScoreAnimation( void )
{
	if ( !TerrorGameRules() || !m_pActiveScoreAnim )
		return;

	// If there is an animation in progress, update that
	if ( m_flAnimStartedAt )
	{
		// Update the score itself
		if ( gpGlobals->curtime > m_flChangeScoreAnimAt )
		{
			if ( m_iAnimationType == SCOREANIM_TYPE_INCREMENT )
			{
				// for non-zero targets, start at one. Otherwise, just show the zero.
				if ( m_nCurrentScore < m_nTargetScore )
				{
					++m_nCurrentScore;
				}

				if ( m_nCurrentScore <= m_nTargetScore )
				{
					m_pRoundScorePanel->SetTeamScore( m_iTargetTeam, m_nCurrentScore );

					const char *pSound = "ScavengeSB.RoundScoreIncrement";
					if ( m_nCurrentScore == 0 )
					{
						pSound = "ScavengeSB.ZeroScore";
					}
					CLocalPlayerFilter filter;
					C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, pSound );
				}

				if ( m_nCurrentScore >= m_nTargetScore )
				{
					// animation is complete - set the time to move on to the next state
					m_flAnimStartedAt = 0.f;
					m_flNextAnimStateTime = gpGlobals->curtime + m_pActiveScoreAnim[m_iScoreAnimStateIdx].flDuration;
				}
				else
				{
					m_flChangeScoreAnimAt = gpGlobals->curtime + m_flAnimInterval;
				}
			}
			else if ( m_iAnimationType == SCOREANIM_TYPE_LERP )
			{
				float flTime = gpGlobals->curtime - m_flAnimStartedAt;
				float flScaledTime = flTime * m_flTimeAnimScale;
				int nMinutes, nSeconds, nFraction;

				// your team
				float flYourTargetTime = MIN( flScaledTime, m_flYourRoundTime );
				float flYourCurrentTime = RemapValClamped( flTime, 0, (m_flChangeScoreAnimAt - m_flAnimStartedAt), 0, flYourTargetTime );
				SplitTime( flYourCurrentTime, nMinutes, nSeconds, nFraction );
				m_pYourRoundTimeLabel->SetText( CFmtStr( "%02d:%02d.%02d", nMinutes, nSeconds, nFraction ) );

				// enemy team
				float flEnemyTargetTime = MIN( flScaledTime, m_flEnemyRoundTime );
				float flEnemyCurrentTime = RemapValClamped( flTime, 0, (m_flChangeScoreAnimAt - m_flAnimStartedAt), 0, flEnemyTargetTime );
				SplitTime( flEnemyCurrentTime, nMinutes, nSeconds, nFraction );
				m_pEnemyRoundTimeLabel->SetText( CFmtStr( "%02d:%02d.%02d", nMinutes, nSeconds, nFraction ) );

				if ( gpGlobals->curtime > m_flNextSoundTime )
				{
					CLocalPlayerFilter filter;
					C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "ScavengeSB.RoundTimeIncrement" );
					m_flNextSoundTime = gpGlobals->curtime + m_flSoundInterval;
				}

				if ( flYourCurrentTime >= m_flYourRoundTime && flEnemyCurrentTime >= m_flEnemyRoundTime )
				{
					// animation is complete - set the time to move on to the next state
					m_flAnimStartedAt = 0.f;
					m_flNextAnimStateTime = gpGlobals->curtime + m_pActiveScoreAnim[m_iScoreAnimStateIdx].flDuration;
				}
				else
				{
					m_flChangeScoreAnimAt = gpGlobals->curtime + m_flAnimInterval;
				}
			}
		}
		return;
	}

	// Check for a state change
	if ( gpGlobals->curtime >= m_flNextAnimStateTime )
	{
		NextScoreAnimState();
	}
}

//--------------------------------------------------------------------------------------------------------
void CScavengeModeScoreboard::NextScoreAnimState( void )
{
	// Leave the current state
	switch ( m_iScoreAnimState )
	{
	case SCOREANIM_NONE:
		break;
	}

	// Increment the current state
	++m_iScoreAnimStateIdx;
	m_iScoreAnimState = m_pActiveScoreAnim[m_iScoreAnimStateIdx].iState;
	m_flNextAnimStateTime = gpGlobals->curtime + m_pActiveScoreAnim[m_iScoreAnimStateIdx].flDuration;
	m_flAnimStartedAt = 0.f;	

	// Enter the new state
	switch ( m_iScoreAnimState )
	{
	case SCOREANIM_DELAY:
		break;

	case SCOREANIM_FIRST_TEAM:
		{
			m_nCurrentScore = 0;
			m_flAnimStartedAt = gpGlobals->curtime;
			m_flAnimInterval = scavenge_scoreboard_survivor_score_effect_delay.GetFloat();
			m_flChangeScoreAnimAt = gpGlobals->curtime + m_flAnimInterval;
			m_iAnimationType = SCOREANIM_TYPE_INCREMENT;
		}
		break;

	case SCOREANIM_TEAM_SWAP_TIP:
		{
			SetControlVisible( "RoundTipMessage", true );
			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "ScavengeSB.DisplayChange" );
		}
		break;

	case SCOREANIM_SECOND_TEAM:
		{
			m_nCurrentScore = 0;
			m_flAnimStartedAt = gpGlobals->curtime;
			m_flAnimInterval = scavenge_scoreboard_survivor_score_effect_delay.GetFloat();
			m_flChangeScoreAnimAt = gpGlobals->curtime + m_flAnimInterval;
			m_iAnimationType = SCOREANIM_TYPE_INCREMENT;
		}
		break;

	case SCOREANIM_SHOW_TIE_PANEL:
		{
			if ( !m_pYourRoundTimeLabel || !m_pEnemyRoundTimeLabel )
				break;

			Color white( 255, 255, 255, 255 );
			m_pYourRoundTimeLabel->SetFgColor( white );
			m_pEnemyRoundTimeLabel->SetFgColor( white );

			m_pYourRoundTimeLabel->SetText( "00:00.00" );
			m_pEnemyRoundTimeLabel->SetText( "00:00.00" );

			m_pTieBreakerPanel->SetVisible( true );
			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "ScavengeSB.OpenTiePanel" );
		}
		break;

	case SCOREANIM_ROUND_TIMES:
		{
			// Tick faster so we can run up the times
			vgui::ivgui()->AddTickSignal( GetVPanel(), 20 );

			int iYourTeam = TerrorPlayerResource()->GetTeam( GetLocalPlayerIndex() );
			int iEnemyTeam = iYourTeam == TEAM_SURVIVOR ? TEAM_ZOMBIE : TEAM_SURVIVOR;
			m_flYourRoundTime = TerrorGameRules()->GetRoundDuration( iYourTeam );
			m_flEnemyRoundTime = TerrorGameRules()->GetRoundDuration( iEnemyTeam );

			float flMaxTime = MAX( m_flYourRoundTime, m_flEnemyRoundTime );
			m_flTimeAnimScale = flMaxTime / scavenge_scoreboard_round_time_effect_duration.GetFloat();

			m_flAnimStartedAt = gpGlobals->curtime;
			m_flAnimInterval = scavenge_scoreboard_round_time_effect_delay.GetFloat();
			m_flSoundInterval = scavenge_scoreboard_round_sound_effect_interval.GetFloat();
			m_flChangeScoreAnimAt = gpGlobals->curtime + m_flAnimInterval;
			m_iAnimationType = SCOREANIM_TYPE_LERP;
		}
		break;

	case SCOREANIM_TIME_RESULT:
		{
			if ( !m_pYourRoundTimeLabel || !m_pEnemyRoundTimeLabel )
				break;

			Color brightGreen( 0, 255, 0, 255 );
			Color mediumGray( 145, 145, 145, 255 );
			m_pYourRoundTimeLabel->SetFgColor( mediumGray );
			m_pEnemyRoundTimeLabel->SetFgColor( mediumGray );

			int iWinningTeam = TerrorGameRules()->GetWinningTeamNumber();
			if ( iWinningTeam == 0 || iWinningTeam == m_iYourVersusTeam )
			{
				m_pYourRoundTimeLabel->SetFgColor( brightGreen );
			}
			if ( iWinningTeam == 0 || iWinningTeam == m_iEnemyVersusTeam )
			{
				m_pEnemyRoundTimeLabel->SetFgColor( brightGreen );
			}
			m_pFinalScorePanel->UpdateScoreColors( iWinningTeam, m_iYourVersusTeam, m_iEnemyVersusTeam );

			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "ScavengeSB.DisplayChange" );
		}
		break;

	case SCOREANIM_HIDE_TIE_PANEL:
		{
			m_pTieBreakerPanel->SetVisible( false );
			SetControlVisible( "RoundTipMessage", true );
		}
		break;

	case SCOREANIM_FINISH_ROUND:
		{
			FinishRound();
			SetControlVisible( "RoundTipMessage", true );

			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "ScavengeSB.MatchScoreIncrement" );
		}
		break;

	case SCOREANIM_FINISH_MATCH:
		{
			FinishRound();

			int iWinningTeam = 0;
			if ( m_nYourRoundWins > m_nEnemyRoundWins )
			{
				iWinningTeam = m_iYourVersusTeam;
			}
			else if ( m_nEnemyRoundWins > m_nYourRoundWins )
			{
				iWinningTeam = m_iEnemyVersusTeam;
			}
			m_pFinalScorePanel->UpdateScoreColors( iWinningTeam, m_iYourVersusTeam, m_iEnemyVersusTeam );

			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "ScavengeSB.MatchScoreFinal" );
		}
		break;

	case SCOREANIM_FINISHED:
		// Restore the original rate
		vgui::ivgui()->AddTickSignal( GetVPanel(), SSB_BASE_TICKRATE );
		m_pActiveScoreAnim = NULL;
		break;
	}
}

//--------------------------------------------------------------------------------------------------------
void CScavengeModeScoreboard::FinishRound( void )
{
	int iRoundWinningTeam = TerrorGameRules()->GetWinningTeamNumber();
	m_pRoundScorePanel->UpdateScoreColors( iRoundWinningTeam, m_iYourVersusTeam, m_iEnemyVersusTeam );

	m_pFinalScorePanel->SetTeamScore( 1, m_nYourRoundWins );
	m_pFinalScorePanel->SetTeamScore( 2, m_nEnemyRoundWins );

	SetControlVisible( "RoundInfoMessage", true );
}


DECLARE_BUILD_FACTORY( CScavengeModeEmbeddedScoreboard );

//--------------------------------------------------------------------------------------------------------
CScavengeModeEmbeddedScoreboard::CScavengeModeEmbeddedScoreboard( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	for ( int i = 0; i < MAX_SCAVENGE_ROUNDS; ++i )
	{
		m_pRoundPanels[i] = new CScavengeRoundPanel( this, CFmtStr( "Round%dPanel", i+1 ) );
	}

	// last element is the final score panel
	m_pRoundPanels[MAX_SCAVENGE_ROUNDS] = new CScavengeRoundPanel( this, "FinalScorePanel" );

	vgui::ivgui()->AddTickSignal( GetVPanel(), SSB_BASE_TICKRATE );
}

//--------------------------------------------------------------------------------------------------------
CScavengeModeEmbeddedScoreboard::~CScavengeModeEmbeddedScoreboard()
{
	// last element is the final score panel
	for ( int i = 0; i <= MAX_SCAVENGE_ROUNDS; ++i )
	{
		delete m_pRoundPanels[i];
	}
}

//--------------------------------------------------------------------------------------------------------
void CScavengeModeEmbeddedScoreboard::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/ScavengeModeEmbeddedScoreboard.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	// No background
	SetPaintBackgroundType( 0 );
	SetPaintBackgroundEnabled( false );

	for ( int i = 0; i <= MAX_SCAVENGE_ROUNDS; ++i )
	{
		m_pRoundPanels[i]->MakeReadyForUse();
	}

	Init();
}

//--------------------------------------------------------------------------------------------------------
void CScavengeModeEmbeddedScoreboard::OnTick( void )
{
	if ( !IsFullyVisible() )
		return;

	Init();
}

//--------------------------------------------------------------------------------------------------------
void CScavengeModeEmbeddedScoreboard::Init( void )
{
	if ( !TerrorGameRules() || !TerrorPlayerResource() )
		return;

	// set up all of the data that we need
	int iYourTeam = TerrorPlayerResource()->GetTeam( GetLocalPlayerIndex() );
	int iEnemyTeam = (iYourTeam == TEAM_SURVIVOR) ? TEAM_ZOMBIE : TEAM_SURVIVOR;
	m_iYourVersusTeam = TerrorGameRules()->GetVersusTeamFor( iYourTeam );
	m_iEnemyVersusTeam = TerrorGameRules()->GetVersusTeamFor( iEnemyTeam );

	m_nYourRoundWins = TerrorGameRules()->GetScavengeMatchScore( iYourTeam );
	m_nEnemyRoundWins = TerrorGameRules()->GetScavengeMatchScore( iEnemyTeam );

	int iRoundNumber = TerrorGameRules()->GetRoundNumber();
	int iRoundLimit = TerrorGameRules()->GetRoundLimit();

	InitSplitscreenScoreboardIcons( this );

	wchar_t text[MAX_PATH];
	wchar_t num[5];

	// "Current Round: X"
#ifdef WIN32
	V_snwprintf( text, sizeof(text), L"%s: %d", g_pVGuiLocalize->Find( "#L4D_Scavenge_Round_Current" ), iRoundNumber );
#else
	V_snwprintf( text, sizeof(text), L"%S: %d", g_pVGuiLocalize->Find( "#L4D_Scavenge_Round_Current" ), iRoundNumber );
#endif
	SetControlString( "RoundLabel", text );

	// "Playing Best of Y"
	V_snwprintf( num, sizeof(num), L"%d", iRoundLimit );
	g_pVGuiLocalize->ConstructString( text, sizeof( text ), g_pVGuiLocalize->Find( "#L4D_Scavenge_RoundLimit" ), 1, num );
	SetControlString( "RoundLimitLabel", text );	

	// Fill in the scores for each round
	int nfinalScoreXPos = 0;
	int nFinalScoreYPos = 0;
	for ( int iRound = 1; iRound <= MAX_SCAVENGE_ROUNDS; ++iRound )
	{
		CScavengeRoundPanel *pRoundPanel = m_pRoundPanels[iRound - 1];
		if ( !pRoundPanel )
			continue;

		int nTopTeamScore = -1;
		int nBottomTeamScore = -1;

		pRoundPanel->SetTeamScoreColor( 1, "White" );
		pRoundPanel->SetTeamScoreColor( 2, "White" );

		if ( iRound <= iRoundNumber )
		{
			bool bFirstHalf = ( m_iYourVersusTeam == 1 );
			nTopTeamScore = TerrorGameRules()->GetScavengeRoundHalfScore( bFirstHalf, iRound );
			nBottomTeamScore = TerrorGameRules()->GetScavengeRoundHalfScore( !bFirstHalf, iRound );

			if ( iRound < iRoundNumber )
			{
				pRoundPanel->UpdateScoreColors( TerrorGameRules()->GetWinningTeamNumber( iRound ), m_iYourVersusTeam, m_iEnemyVersusTeam );
			}
			else
			{
				if ( !TerrorGameRules()->InSecondHalfOfRound() )
				{
					// hide the score for the team that hasn't played yet
					if ( iYourTeam == TEAM_SURVIVOR )
					{
						nBottomTeamScore = -1;
					}
					else
					{
						nTopTeamScore = -1;
					}
				}

				if ( TerrorGameRules()->GetRoundEndTime() == 0.f )
				{
					// This score is "in progress"
					pRoundPanel->SetTeamScoreColor( ((iYourTeam == TEAM_SURVIVOR) ? 1 : 2), "Yellow" );
				}
			}
		}

		// Only show panels for the rounds that we'll be playing
		if ( iRound <= iRoundLimit )
		{
			pRoundPanel->SetVisible( true );
			pRoundPanel->SetTeamScore( 1, nTopTeamScore );
			pRoundPanel->SetTeamScore( 2, nBottomTeamScore );

			// Push over the final score panel
			pRoundPanel->GetPos( nfinalScoreXPos, nFinalScoreYPos );
		}
		else
		{
			pRoundPanel->SetVisible( false );
		}
	}

	CScavengeRoundPanel *pFinalScorePanel = m_pRoundPanels[MAX_SCAVENGE_ROUNDS];
	if ( pFinalScorePanel )
	{
		pFinalScorePanel->SetPos( nfinalScoreXPos + pFinalScorePanel->GetWide() * 1.5, nFinalScoreYPos );
		pFinalScorePanel->SetTeamScore( 1, m_nYourRoundWins );
		pFinalScorePanel->SetTeamScore( 2, m_nEnemyRoundWins );
		pFinalScorePanel->SetTeamScoreColor( 1, "White" );
		pFinalScorePanel->SetTeamScoreColor( 2, "White" );

		// Check if we should highlight the match winner
		int iWinningScore = iRoundLimit / 2 + 1;
		bool bYouWin = m_nYourRoundWins >= iWinningScore;
		bool bEnemyWin = m_nEnemyRoundWins >= iWinningScore;

		if ( bYouWin || bEnemyWin )
		{
			int iWinningTeam = 0;
			if ( m_nYourRoundWins > m_nEnemyRoundWins )
			{
				iWinningTeam = m_iYourVersusTeam;
			}
			else if ( m_nEnemyRoundWins > m_nYourRoundWins )
			{
				iWinningTeam = m_iEnemyVersusTeam;
			}
			pFinalScorePanel->UpdateScoreColors( iWinningTeam, m_iYourVersusTeam, m_iEnemyVersusTeam );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
CFullscreenScavengeModeScoreboard::CFullscreenScavengeModeScoreboard( IViewPort *pViewPort ) : CTerrorViewportPanel( pViewPort, PANEL_FULLSCREEN_SCAVENGE_SCORES )
{
	m_pScorePanel = NULL;
}

//--------------------------------------------------------------------------------------------------------
CFullscreenScavengeModeScoreboard::~CFullscreenScavengeModeScoreboard()
{
}

//--------------------------------------------------------------------------------------------------------
void CFullscreenScavengeModeScoreboard::ShowPanel( bool bShow )
{
	if ( !IsVisible() && bShow )
	{
#if !defined(NO_STEAM) && defined(USE_CEG)
		Steamworks_TestSecret(); 
		Steamworks_SelfCheck(); 
#endif
		// Force an update before we're drawn
		m_pScorePanel = dynamic_cast< CScavengeModeScoreboard* >( FindChildByName( "ScavengeModeScoreboard" ) );
		if ( m_pScorePanel )
		{
			m_pScorePanel->Init();
		}
	}

	BaseClass::ShowPanel( bShow );
}

//--------------------------------------------------------------------------------------------------------
void CFullscreenScavengeModeScoreboard::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/FullscreenScavengeModeScoreboard.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	m_pScorePanel = dynamic_cast< CScavengeModeScoreboard* >( FindChildByName( "ScavengeModeScoreboard" ) );
	m_pScorePanel->MakeReadyForUse();

	vgui::Panel *pBackground = FindChildByName( "ScoreboardImgBackground" );
	if ( pBackground )
	{
		int x, y, wide, tall;
		pBackground->GetBounds( x, y, wide, tall );
		pBackground->SetBounds( 0, y, x + wide, tall );
	}
}

//--------------------------------------------------------------------------------------------------------
#ifdef _DEBUG
CON_COMMAND( test_scavenge, "Toggles the scavenge scoreboard for testing" )
{
	static bool bTest = false;
	bTest = !bTest;
	GetViewPortInterface()->ShowPanel( PANEL_FULLSCREEN_SCAVENGE_SCORES, bTest );
}
#endif
