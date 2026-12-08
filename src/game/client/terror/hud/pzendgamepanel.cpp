//========= Copyright � 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Scroll player stats like movie credits when a mission is over
//
//=============================================================================//

#include "cbase.h"
#include "pzendgamepanel.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <vgui_controls/label.h>
#include <vgui_controls/animationcontroller.h>
#include "keyvalues.h"
#include "filesystem.h"
#include "clientterrorplayerresource.h"
#include "clientterrorplayer.h"
#include "fmtstr.h"
#include "hud_vote.h"
#include "vgui_int.h"
#include "terrorgamerules.h"
#include "bittools.h"
#include "c_l4d_gamestats.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar cl_vote_active;

CPZEndGamePanel *g_pPZEndGamePanel = NULL;

//-----------------------------------------------------------------------------
ConVar cl_rematch_vote_in_progress( "cl_rematch_vote_in_progress", 0 );

//-----------------------------------------------------------------------------
// Zero depth will make this element draw on top of all other hud elements
DECLARE_NAMED_HUDELEMENT_DEPTH_FLAGS( CPZEndGamePanel, CPZEndGamePanel, 0, HUDELEMENT_SS_FULLSCREEN_ONLY )
DECLARE_HUD_MESSAGE( CPZEndGamePanel, PZEndGamePanelMsg );
DECLARE_HUD_MESSAGE( CPZEndGamePanel, PZEndGamePanelVoteRegisteredMsg );
DECLARE_HUD_MESSAGE( CPZEndGamePanel, PZEndGameVoteStatsMsg );

//-----------------------------------------------------------------------------
CPZEndGamePanel::CPZEndGamePanel( const char *pElementName )
 : CHudElement( pElementName ), BaseClass( NULL, "PZEndGamePanel" )
{
	vgui::Panel *pParent = GetFullscreenClientMode()->GetViewport();
	SetParent( pParent );

	g_pPZEndGamePanel = this;

	m_pVoteActive = new EditablePanel( this, "VoteActive" );
	m_pVoteWait   = new EditablePanel( this, "VoteWait"   );
	m_pVoteFailed = new EditablePanel( this, "VoteFailed" );
	m_pVotePassed = new EditablePanel( this, "VotePassed" );

	m_pVoteBar = new VoteBarPanel( m_pVoteActive, "VoteBar" );
	m_pVoteBar2 = new VoteBarPanel( m_pVoteActive, "VoteBar2" );
}

//-----------------------------------------------------------------------------
CPZEndGamePanel::~CPZEndGamePanel( void )
{
	g_pPZEndGamePanel = NULL;
}

//-----------------------------------------------------------------------------
void CPZEndGamePanel::Init()
{
	HOOK_HUD_MESSAGE( CPZEndGamePanel, PZEndGamePanelMsg );
	HOOK_HUD_MESSAGE( CPZEndGamePanel, PZEndGamePanelVoteRegisteredMsg );
	HOOK_HUD_MESSAGE( CPZEndGamePanel, PZEndGameVoteStatsMsg );
}

//-----------------------------------------------------------------------------
void CPZEndGamePanel::LevelInit()
{
	cl_rematch_vote_in_progress.SetValue( 0 );

	SetActive( false );
	SetVisible( false );
}

//-----------------------------------------------------------------------------
void CPZEndGamePanel::LevelShutdown()
{
	SetActive( false );
	SetVisible( false );
}

//-----------------------------------------------------------------------------
void CPZEndGamePanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "resource/UI/PZEndGamePanel.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	SetBgColor( Color(0, 0, 0, 0) );
}

//-----------------------------------------------------------------------------
void CPZEndGamePanel::OnThink()
{
	if ( IsActive() )
	{
		UpdatePanels();
	}
}

//-----------------------------------------------------------------------------
void CPZEndGamePanel::MsgFunc_PZEndGamePanelMsg( bf_read &msg )
{
	int show = msg.ReadByte();

	if ( show )
	{
		m_voteResult = kPZEndGamePanelVote_None;

		m_stats.m_voteFinished[0] = m_stats.m_voteFinished[1] = 0;

		cl_rematch_vote_in_progress.SetValue( 1 );

		cl_vote_active.SetValue( 1 );

		m_hasVoted = 0;

		m_pVoteBar->SetVisible( true );
		m_pVoteBar->SetVoteDetails( 0, 0, 0 );

		m_votePanelTimer.Invalidate();
	
		SetControlVisible( "VoteTimer", false );
	
		SetActive( true );
		SetVisible( true );

		m_pVoteActive->SetVisible( true );
		m_pVoteActive->SetControlString( "Issue", "#L4D_vote_endgame_text" );

		wchar_t wzFinal[512] = L"";

		wchar_t *pszText = g_pVGuiLocalize->Find( "#L4D_vote_yes_pc_instruction" );
		if ( pszText )
		{
			UTIL_ReplaceKeyBindings( pszText, 0, wzFinal, sizeof( wzFinal ) );
			if ( m_pVoteActive )
				m_pVoteActive->SetControlString( "YesPCLabel", wzFinal );
		}

		pszText = g_pVGuiLocalize->Find( "#L4D_vote_no_pc_instruction" );
		if ( pszText )
		{
			UTIL_ReplaceKeyBindings( pszText, 0, wzFinal, sizeof( wzFinal ) );
			if ( m_pVoteActive )
				m_pVoteActive->SetControlString( "NoPCLabel", wzFinal );
		}

		C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
		if ( localPlayer )
		{
			localPlayer->EmitSound("Vote.Created");
		}
	
		GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( m_pVoteActive, "HideVoteBackgrounds" );
			
		SetControlVisible( "TeamVsImage", CTerrorGameRules::IsVersusMode() );
		SetControlVisible( "TeamScavengeImage", CTerrorGameRules::IsScavengeMode() );
	}
	else
	{
		cl_rematch_vote_in_progress.SetValue( 0 );

		cl_vote_active.SetValue( 0 );
		SetActive( false );
		SetVisible( false );
	}
}

//-----------------------------------------------------------------------------
void CPZEndGamePanel::MsgFunc_PZEndGamePanelVoteRegisteredMsg( bf_read &msg )
{
	bool bVotedYes = ( msg.ReadByte() > 0 );
	C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();

	++m_hasVoted;

	if ( bVotedYes )
	{
		GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( m_pVoteActive, "PulseYesVote" );
		if ( localPlayer )
		{
			localPlayer->EmitSound("Vote.Cast.Yes");
		}
	}
	else
	{
		GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( m_pVoteActive, "PulseNoVote" );
		if ( localPlayer )
		{
			localPlayer->EmitSound("Vote.Cast.No");
		}
	}
}

//-----------------------------------------------------------------------------
void CPZEndGamePanel::MsgFunc_PZEndGameVoteStatsMsg( bf_read &msg )
{
	for ( int i = 0; i < 2; ++i )
	{
		m_stats.m_numPlayers[i] = msg.ReadByte();
		m_stats.m_votesYes[i] = msg.ReadByte();
		m_stats.m_votesNo[i] = msg.ReadByte();
		m_stats.m_voteFinished[i] = msg.ReadByte();
	}

	UpdatePanels();
}


//-----------------------------------------------------------------------------
void CPZEndGamePanel::UpdatePanels()
{
	bool voteFinished = m_stats.m_voteFinished[0] && m_stats.m_voteFinished[1];

	// is the vote finished?
	if ( voteFinished && m_votePanelTimer.HasStarted() && m_votePanelTimer.IsElapsed() )
	{
		cl_vote_active.SetValue( 0 );

		// vote is over
		m_pVoteActive->SetVisible( false );
		m_pVoteWait->SetVisible( false );

		// did we pass or fail?
		if ( ( !m_stats.m_numPlayers[0] || m_stats.m_votesYes[0] > m_stats.m_votesNo[0] ) &&
			 ( !m_stats.m_numPlayers[1] || m_stats.m_votesYes[1] > m_stats.m_votesNo[1] ) )
		{
			// Passed
			if ( m_voteResult != kPZEndGamePanelVote_Yes )
			{
				m_voteResult = kPZEndGamePanelVote_Yes;
				C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
				if ( localPlayer )
				{
					localPlayer->EmitSound("Vote.Passed");
				}

				// We want to reply same team
				C_CL4D_GameStats.IncRematchTeamPassed();
			}
			m_pVoteFailed->SetVisible( false );
			m_pVotePassed->SetVisible( true );
		}
		else
		{
			// failed
			if ( m_voteResult != kPZEndGamePanelVote_No )
			{
				m_voteResult = kPZEndGamePanelVote_No;
				C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
				if ( localPlayer )
				{
					localPlayer->EmitSound("Vote.Failed");
				}

				// We don't want to reply same team
				C_CL4D_GameStats.IncRematchTeamFailed();
			}
			m_pVotePassed->SetVisible( false );
			m_pVoteFailed->SetVisible( true );
		}
		return;
	}

	// Figure out what team we are on
	int team = 0;
	C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer( 0 );
	if ( !localPlayer )
		return;

	if ( localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
	{
		team = 0;
	}
	else if ( localPlayer->GetTeamNumber() == TEAM_ZOMBIE )
	{
		team = 1;
	}
	else
	{
		return;  // No idea
	}

	int neededVoters = 1;


	// Do we have a split screen partner who's on the other team
	C_BasePlayer *localPlayer2 = C_BasePlayer::GetLocalPlayer( 1 );
	if ( localPlayer2 && localPlayer2->GetTeamNumber() != localPlayer->GetTeamNumber() )
	{
		neededVoters = 2;

		if ( voteFinished )
		{
			cl_vote_active.SetValue( 0 );

			// If voting is finished, time flipping over
			if ( !m_votePanelTimer.HasStarted() )
			{
				m_votePanelTimer.Start( 2.0f );
			}
		}

		// special handling for two splitscreen players on opposite teams
		int team2 = 0;
		if ( localPlayer2->GetTeamNumber() == TEAM_ZOMBIE )
		{
			team2 = 1;
		}

		// Keep the START button locked on the panel until they have both voted
		cl_vote_active.SetValue( m_hasVoted < neededVoters );

		m_pVoteBar-> SetVoteDetails( m_stats.m_votesYes[team], m_stats.m_votesNo[team], m_stats.m_numPlayers[team] );
		m_pVoteBar2->SetVoteDetails( m_stats.m_votesYes[team2], m_stats.m_votesNo[team2], m_stats.m_numPlayers[team2] );
		m_pVoteBar2->SetVisible( true );
		m_pVoteWait->SetVisible( false );
		m_pVoteFailed->SetVisible( false );
		m_pVotePassed->SetVisible( false );
		m_pVoteActive->SetVisible( true );
		m_pVoteActive->SetControlVisible( "VoteCountLabel", false );
		m_pVoteActive->SetControlVisible( "SplitscreenPlayer1", true );
		m_pVoteActive->SetControlVisible( "SplitscreenPlayer2", true );
		return;
	}
	// If we have a splitscreen player on the same team, let both vote
	else if ( localPlayer2 && localPlayer2->GetTeamNumber() == localPlayer->GetTeamNumber() )
	{
		neededVoters = 2;
	}
									 
	// We're actively voting
	if ( m_stats.m_voteFinished[team] && !m_votePanelTimer.HasStarted() )
	{
		m_votePanelTimer.Start( 2.0f );
	}

	// Check to see if we are finished
	if ( m_stats.m_voteFinished[team] && m_votePanelTimer.IsElapsed() )
	{
		cl_vote_active.SetValue( 0 );

		// We're finished by the other team isn't
		m_pVoteActive->SetVisible( false );
		m_pVoteFailed->SetVisible( false );
		m_pVotePassed->SetVisible( false );

		bool passed = m_stats.m_votesYes[team] > m_stats.m_votesNo[team];
		m_pVoteWait->SetControlVisible( "PassedIcon", passed );
		m_pVoteWait->SetControlVisible( "PassedTitle", passed );
		m_pVoteWait->SetControlVisible( "FailedIcon", !passed );
		m_pVoteWait->SetControlVisible( "FailedTitle", !passed );
		m_pVoteWait->SetVisible( true );
		return;
	}

	// Keep the START button locked on the panel until the player has voted
	cl_vote_active.SetValue( m_hasVoted < neededVoters );
	m_pVoteBar->SetVoteDetails( m_stats.m_votesYes[team], m_stats.m_votesNo[team], m_stats.m_numPlayers[team] );
	m_pVoteWait->SetVisible( false );
	m_pVoteFailed->SetVisible( false );
	m_pVotePassed->SetVisible( false );
	m_pVoteActive->SetVisible( true );
}

//-----------------------------------------------------------------------------------------------------------------------------
int	CPZEndGamePanel::KeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{

	if ( pszCurrentBinding )
	{
		if ( Q_stricmp( pszCurrentBinding, "vote yes" ) == 0 )
		{
			// Tracking our vote
			C_CL4D_GameStats.IncRematchMyVotePassed();
			engine->ClientCmd( "PZEndGameYes" );
			return 0;
		}
		if ( Q_stricmp( pszCurrentBinding, "vote no" ) == 0 )
		{
			// Tracking our vote		
			C_CL4D_GameStats.IncRematchMyVoteFailed();
			engine->ClientCmd( "PZEndGameNo" );
			return 0;
		}
	}

	int slot = GetClientMode()->GetSlotForKeyInput();

	ACTIVE_SPLITSCREEN_PLAYER_GUARD( slot );

	switch( keynum )
	{
	case KEY_XBUTTON_BACK:
//	case KEY_F2:

		engine->ClientCmd( "PZEndGameNo" );
		return 0;

	case KEY_XBUTTON_START:
//	case KEY_F1:
		engine->ClientCmd( "PZEndGameYes" );
		return 0;

	default:
		break;
	}													
	return 1;
}
