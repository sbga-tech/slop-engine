// Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "hud_numericdisplay.h"
#include "iclientmode.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterialvar.h"
#include "con_nprint.h"
#include "hud_vote.h"

#include <vgui/ischeme.h>
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <keyvalues.h>
#include <vgui_controls/animationcontroller.h>
#include <vgui_controls/editablepanel.h>
#include <vgui_controls/label.h>

#ifndef	NO_STEAM
#include	"CegClientWrapper.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar cl_vote_active( "cl_vote_active", "0" );
extern ConVar gameui_ingame_menu_active;

//-----------------------------------------------------------------------------------------------------------------------------
Color ScaleColor( Color c, float percent );
void DrawBar( int x1, int y1, int x2, int y2, Color c, float percent );

//-----------------------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------------------
VoteBarPanel::VoteBarPanel( vgui::Panel *parent, const char *panelName ) : vgui::Panel( parent, panelName )
{
	m_yesVotes = 0;
	m_noVotes = 0;
	m_potentialVotes = 0;
}

void VoteBarPanel::Paint( void )
{
	int wide, tall;
	GetSize( wide, tall );

	int x = 0;

	for ( int i=0;i<m_potentialVotes;i++ )
	{
		// draw an outlined box
		vgui::surface()->DrawSetColor( 128, 128, 128, 128 );
		vgui::surface()->DrawFilledRect( x, 0, x + m_iBoxSize, m_iBoxSize );

		vgui::surface()->DrawSetColor( 0, 0, 0, 255 );
		vgui::surface()->DrawFilledRect( x + m_iBoxInset, m_iBoxInset, x + m_iBoxSize - m_iBoxInset, m_iBoxSize - m_iBoxInset );

		vgui::surface()->DrawSetColor( Color(255, 255, 255, 255) );

		int iImageInset = 2 * m_iBoxInset;

		// for each vote that we have, draw the checkmark
		if ( i < m_yesVotes )
		{
			vgui::surface()->DrawSetTexture( m_nYesTextureId );
			vgui::surface()->DrawTexturedRect( x + iImageInset, iImageInset, x + m_iBoxSize - iImageInset, m_iBoxSize - iImageInset );
		}
		else if ( i >= ( m_potentialVotes - m_noVotes ) ) 	// for each no vote, draw the X
		{
			vgui::surface()->DrawSetTexture( m_nNoTextureId );
			vgui::surface()->DrawTexturedRect( x + iImageInset, iImageInset, x + m_iBoxSize - iImageInset, m_iBoxSize - iImageInset );
		}

		x += ( m_iBoxSize + m_iSpacer );
	}
}

void VoteBarPanel::SetVoteDetails( int yesVotes, int noVotes, int potentialVotes )
{
	m_yesVotes = yesVotes;
	m_noVotes = noVotes;
	m_potentialVotes = potentialVotes;
}


//-----------------------------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT( CHudVote );

DECLARE_HUD_MESSAGE( CHudVote, VoteRegistered );
DECLARE_HUD_MESSAGE( CHudVote, CallVoteFailed );

DECLARE_HUD_MESSAGE( CHudVote, VoteStart );
DECLARE_HUD_MESSAGE( CHudVote, VotePass );
DECLARE_HUD_MESSAGE( CHudVote, VoteFail );

CHudVote::CHudVote( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "CHudVote" )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( 0 );

	m_pVoteActive = new EditablePanel( this, "VoteActive" );
	m_pVoteFailed = new EditablePanel( this, "VoteFailed" );
	m_pVotePassed = new EditablePanel( this, "VotePassed" );
	m_pCallVoteFailed = new EditablePanel( this, "CallVoteFailed" );

	m_voteBar = new VoteBarPanel( m_pVoteActive, "VoteBar" );

	SetProportional( true );

	RegisterForRenderGroup( "vote" );
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudVote::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "Resource/UI/HUD/VoteHud.res" );
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudVote::Init( void )
{
	ListenForGameEvent( "vote_changed" );	

	SetVoteActive( false );

	m_flVoteResultCycleTime = -1;
	m_flHideTime = -1;

	HOOK_HUD_MESSAGE( CHudVote, VoteRegistered );
	HOOK_HUD_MESSAGE( CHudVote, CallVoteFailed );
	HOOK_HUD_MESSAGE( CHudVote, VoteStart );
	HOOK_HUD_MESSAGE( CHudVote, VotePass );
	HOOK_HUD_MESSAGE( CHudVote, VoteFail );
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudVote::LevelInit( void )
{
	SetVoteActive( false );

	m_flVoteResultCycleTime = -1;
	m_flHideTime = -1;
}

//-----------------------------------------------------------------------------------------------------------------------------
int	CHudVote::KeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	if ( !IsVisible() )
		return 1;

	if ( !down )
		return 1;

	// is there a vote active?
	if ( m_voteActive == false )
		return 1;

	// did we already vote?
	if ( m_bMyVoteWasRegistered )
		return 1;

	ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );

	switch( keynum )
	{
	case KEY_XBUTTON_BACK:
		{
			engine->ClientCmd( "Vote No" );
		}
		return 0;

	case KEY_XBUTTON_START:
		{
			engine->ClientCmd( "Vote Yes" );
		}
		return 0;

	default:
		break;
	}

	return 1;
}

//-----------------------------------------------------------------------------
void CHudVote::MsgFunc_VoteRegistered( bf_read &msg )
{
	bool bVotedYes = ( msg.ReadByte() > 0 );

#if !defined(NO_STEAM) && defined(USE_CEG)
	Steamworks_TestSecret() ; 
#endif

	m_bMyVoteWasRegistered = true;

	if ( bVotedYes )
	{
		GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( m_pVoteActive, "PulseYesVote" );
	}
	else
	{
		GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( m_pVoteActive, "PulseNoVote" );
	}
}

//-----------------------------------------------------------------------------
void CHudVote::MsgFunc_CallVoteFailed( bf_read &msg )
{
	vote_create_failed_t reason = (vote_create_failed_t)msg.ReadByte();

	// if we're already drawing a vote, do nothing
	if ( ShouldDraw() )
		return;

	C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !localPlayer )
		return;

	localPlayer->EmitSound("Vote.Failed");

	m_pVoteActive->SetVisible( false );
	m_pVoteFailed->SetVisible( false );
	m_pVotePassed->SetVisible( false );
	m_pCallVoteFailed->SetVisible( true );
	m_flHideTime = gpGlobals->curtime + 4.0;

	switch( reason )
	{
	case VOTE_FAILED_TRANSITIONING_PLAYERS:
		m_pCallVoteFailed->SetControlString( "FailedReason", "#L4d_vote_no_transition_vote" );
		break;

	case VOTE_FAILED_RATE_EXCEEDED:
	case VOTE_FAILED_GENERIC:
		m_pCallVoteFailed->SetControlString( "FailedReason", "#L4d_vote_no_vote_spam" );
		break;
	}	
}

//-----------------------------------------------------------------------------
void CHudVote::MsgFunc_VoteStart( bf_read &msg )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );

	C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !localPlayer )
		return;

	const int iTeam = msg.ReadByte();

	uint8 invalidTeam = (uint8)TEAM_INVALID;

	if ( iTeam != invalidTeam && iTeam != localPlayer->GetTeamNumber() )
	{
		return;
	}

	const int iEntityCallingVote = msg.ReadByte();

	char szIssue[256];
	szIssue[0] = 0;
	msg.ReadString( szIssue, sizeof(szIssue) );

	char szParam1[256];
	szParam1[0] = 0;
	msg.ReadString( szParam1, sizeof(szParam1) );

	char szVoteCaller[256];
	szVoteCaller[0] = 0;
	msg.ReadString( szVoteCaller, sizeof(szVoteCaller) );


	GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( m_pVoteActive, "HideVoteBackgrounds" );

	GetFullscreenViewPortInterface()->ShowPanel( PANEL_SCOREBOARD, false );

	m_bMyVoteWasRegistered = false;

	SetVoteActive( true );

	m_pVoteActive->SetVisible( true );
	m_pVoteFailed->SetVisible( false );
	m_pVotePassed->SetVisible( false );
	m_pCallVoteFailed->SetVisible( false );

	// localize the param ( it could be a difficulty )
	wchar_t *pwcParam;
	wchar_t wcParam[128];

	wchar_t *pwcIssue;
	wchar_t wcIssue[512];

	if ( Q_strlen( szParam1 ) > 0 )
	{
		if ( szParam1[0] == '#' )
		{
			// localize it
			pwcParam = g_pVGuiLocalize->Find( szParam1 );
		}
		else
		{
			//convert to wchar
			g_pVGuiLocalize->ConvertANSIToUnicode( szParam1, wcParam, sizeof( wcParam ) );
			pwcParam = wcParam;
		}

		g_pVGuiLocalize->ConstructString( wcIssue, sizeof(wcIssue), g_pVGuiLocalize->Find( szIssue ), 1, pwcParam );
		pwcIssue = wcIssue;
	}
	else
	{
		// no param, just localize the issue
		pwcIssue = g_pVGuiLocalize->Find( szIssue );
	}

	if ( m_pVoteActive )
		m_pVoteActive->SetDialogVariable( "voteissue", pwcIssue );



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


	// Brock H. - TRS - 11/01/2010
	// If the server provides the name of the person who called the vote,
	// display it in the header. 
	if ( m_pVoteActive )
	{
		if ( szVoteCaller[0] )
		{
			// Convert caller name to unicode
			g_pVGuiLocalize->ConvertANSIToUnicode( szVoteCaller, wcParam, sizeof( wcParam ) );
			pwcParam = wcParam;

			// Construct the header
			wchar_t wcHeader[512]; wcHeader[0] = 0;
			g_pVGuiLocalize->ConstructString( wcHeader, sizeof(wcHeader), g_pVGuiLocalize->Find( "#L4D_vote_caller_header" ), 1, pwcParam );

			// Set the UI
			// Note that we use a different UI element for the header with a vote caller
			// we use a smaller vote so we can cram more stuff in the UI
			m_pVoteActive->SetControlString( "Header", "" );
			m_pVoteActive->SetControlString( "HeaderCaller", wcHeader );
		}
		else
		{
			// Just use the generic "Vote" header
			wchar_t *pwcHeader = g_pVGuiLocalize->Find( "#L4D_vote_header" );
			m_pVoteActive->SetControlString( "Header", pwcHeader );
			m_pVoteActive->SetControlString( "HeaderCaller", "" );
		}
	}



	// only send once - the first splitscreen slot
	if ( GetSplitScreenPlayerSlot() == 0 )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "vote_started" );
		if ( event )
		{
			event->SetString( "issue", szIssue );
			event->SetString( "param1", szParam1 );
			event->SetInt( "team", iTeam );
			event->SetInt( "initiator", iEntityCallingVote );
			event->SetString( "callerName", szVoteCaller );
			gameeventmanager->FireEventClientSide( event );
		}
	}

	localPlayer->EmitSound("Vote.Created");
}

//-----------------------------------------------------------------------------
void CHudVote::MsgFunc_VotePass( bf_read &msg )
{
	int iTeam = msg.ReadByte();

	char szResult[256];
	szResult[0] = 0;
	msg.ReadString( szResult, sizeof(szResult) );

	char szParam1[256];
	szParam1[0] = 0;
	msg.ReadString( szParam1, sizeof(szParam1) );

	// localize the param ( it could be a difficulty )
	wchar_t *pwcParam;
	wchar_t wcParam[128];

	wchar_t *pwcIssue;
	wchar_t wcIssue[512];

	if ( Q_strlen( szParam1 ) > 0 )
	{
		if ( szParam1[0] == '#' )
		{
			// localize it
			pwcParam = g_pVGuiLocalize->Find( szParam1 );
		}
		else
		{
			//convert to wchar
			g_pVGuiLocalize->ConvertANSIToUnicode( szParam1, wcParam, sizeof( wcParam ) );
			pwcParam = wcParam;
		}

		g_pVGuiLocalize->ConstructString( wcIssue, sizeof(wcIssue), g_pVGuiLocalize->Find( szResult ), 1, pwcParam );
		pwcIssue = wcIssue;
	}
	else
	{
		// no param, just localize the result
		pwcIssue = g_pVGuiLocalize->Find( szResult );
	}

	m_pVotePassed->SetDialogVariable( "passedresult", pwcIssue );

	SetVoteActive( false );

	m_bVotePassed = true;
	m_flVoteResultCycleTime = gpGlobals->curtime + 2;
	m_flHideTime = gpGlobals->curtime + 5;

	// only send once - the first splitscreen slot
	if ( GetSplitScreenPlayerSlot() == 0 )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "vote_passed" );
		if ( event )
		{
			event->SetString( "details", szResult );
			event->SetString( "param1", szParam1 );
			event->SetInt( "team", iTeam );
			gameeventmanager->FireEventClientSide( event );
		}
	}

	ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );

	C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !localPlayer )
		return;

	localPlayer->EmitSound( "Vote.Passed" );
}

//-----------------------------------------------------------------------------
void CHudVote::MsgFunc_VoteFail( bf_read &msg )
{
	int iTeam = msg.ReadByte();

	SetVoteActive( false );

	// text is always "Not enough votes" when a vote fails

	m_bVotePassed = false;
	m_flVoteResultCycleTime = gpGlobals->curtime + 2;
	m_flHideTime = gpGlobals->curtime + 5;

	// only send once - the first splitscreen slot
	if ( GetSplitScreenPlayerSlot() == 0 )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "vote_failed" );
		if ( event )
		{
			event->SetInt( "team", iTeam );
			gameeventmanager->FireEventClientSide( event );
		}
	}

	ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );

	C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !localPlayer )
		return;

	localPlayer->EmitSound("Vote.Failed");
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudVote::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	if( FStrEq(eventName, "vote_changed") )
	{
		int yesVotes = event->GetInt( "yesVotes" );
		int noVotes = event->GetInt( "noVotes" );
		int potentialVotes = event->GetInt( "potentialVotes" );

		m_voteBar->SetVoteDetails( yesVotes, noVotes, potentialVotes );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudVote::OnThink()
{
	if ( m_flVoteResultCycleTime > 0 && m_flVoteResultCycleTime < gpGlobals->curtime )
	{
		m_flVoteResultCycleTime = -1;

		m_pVoteActive->SetVisible( false );
		m_pVoteFailed->SetVisible( !m_bVotePassed );
		m_pVotePassed->SetVisible( m_bVotePassed );

		cl_vote_active.SetValue( 0 );

		GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( m_pVoteActive, "HideVoteBackgrounds" );
	}

	BaseClass::OnThink();
}

//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Draw if there is a vote going on.
 */
bool CHudVote::ShouldDraw( void )
{
	return ( m_voteActive || m_flHideTime > gpGlobals->curtime ) && !gameui_ingame_menu_active.GetBool();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudVote::SetVoteActive( bool bActive )
{
	m_voteActive = bActive;
	cl_vote_active.SetValue( bActive ? 1 : 0 );
}