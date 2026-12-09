//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "versusmodescoreboard.h"
#include "backgroundpanel.h"
#include <convar.h>
#include "hud.h" // for gengfuncs
#include "c_cs_player.h"
#include "cs_gamerules.h"
#include <vgui_controls/imagepanel.h>
#include "hud/healthpanel.h"
#include <vgui_controls/button.h>
#include <vgui/ilocalize.h>
#include "vgui_avatarimage.h"
#include "survivorbot/survivorbotclient.h"
#include "clientterrorplayerresource.h"
#include "terrorgamerules.h"
#include "vgui/ivgui.h"
#include "iclientmode.h"
#include "clientscoreboardterror.h"
#include <vgui/isurface.h>
#include "matchmaking/imatchframework.h"
#include "matchmaking/left4dead/imatchext_l4d.h"
#include "fmtstr.h"

#ifndef	NO_STEAM
#include	"CegClientWrapper.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

extern void AddSubKeyNamed( KeyValues *pKeys, const char *pszName );

ConVar hud_winpanel_scoreanim_effectdelay( "hud_winpanel_scoreanim_effectdelay", "1.0", FCVAR_NONE );
ConVar hud_winpanel_scoreanim_effectdelay_mult( "hud_winpanel_scoreanim_effectdelay_mult", "0.7", FCVAR_NONE );
ConVar hud_winpanel_scoreanim_scoredelay( "hud_winpanel_scoreanim_scoredelay", "1.8", FCVAR_NONE );
ConVar hud_winpanel_scoreanim_chingdelay( "hud_winpanel_scoreanim_chingdelay", "0.2", FCVAR_NONE );

ConVar hud_winpanel_tiebreak_intro( "hud_winpanel_tiebreak_intro", "0.5", FCVAR_NONE );
ConVar hud_winpanel_tiebreak_anim( "hud_winpanel_tiebreak_anim", "2.5", FCVAR_NONE );
ConVar hud_winpanel_tiebreak_outro( "hud_winpanel_tiebreak_outro", "1.5", FCVAR_NONE );

extern ConVar vs_survival_bonus;
extern ConVar vs_incap_bonus;
extern ConVar vs_tiebreak_bonus;
extern ConVar vs_defib_penalty;

using namespace vgui;

DECLARE_BUILD_FACTORY( CVersusModeScoreboard );

#define VSSB_BASE_TICKRATE		250

// defined in scavengemodescoreboard.cpp
extern bool InitSplitscreenScoreboardIcons( vgui::Panel *pPanel );

//--------------------------------------------------------------------------------------------------------
CVersusModeScoreboard::CVersusModeScoreboard( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	vgui::ivgui()->AddTickSignal( GetVPanel(), VSSB_BASE_TICKRATE );

	m_iSplitScreenInputPlayer = -1;
	m_iScoreAnimState = 0;

	m_pLeftScorePanel = new vgui::EditablePanel( this, "LeftScorePanel" );
	m_pRightScorePanel = new vgui::EditablePanel( this, "RightScorePanel" );

	m_pTieBreakerPanel = new vgui::EditablePanel( this, "TieBreakerPanel" );

	m_pTieBreak_YourScore = NULL;
	m_pTieBreak_EnemyScore = NULL;

	m_pProgressBar = NULL;

	m_pYourCampaignScoreLabel = NULL;
	m_pEnemyCampaignScoreLabel = NULL;

	m_pSurvivorScorePanel = NULL;

	m_bShowTieBreak = false;
}

//--------------------------------------------------------------------------------------------------------
CVersusModeScoreboard::~CVersusModeScoreboard()
{
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeScoreboard::ApplySchemeSettings(IScheme *pScheme)
{
	CacheKeyValuesForFile( "resource/ui/versusmodescoreboard_survivor.res" );
	CacheKeyValuesForFile( "resource/ui/versusmodescoreboard_infected.res" );
	KeyValues *pSettings = CacheKeyValuesForFile( "Resource/UI/VersusModeScoreboard.res" );

	LoadControlSettings( "Resource/UI/VersusModeScoreboard.res", NULL, pSettings );

	BaseClass::ApplySchemeSettings(pScheme);

	// No background
	SetPaintBackgroundType( 0 );
	SetPaintBackgroundEnabled( false );

	m_pYourCampaignScoreLabel = dynamic_cast< vgui::Label * > ( FindChildByName( "CampaignScore_Yours_Score" ) );
	m_pEnemyCampaignScoreLabel = dynamic_cast< vgui::Label * > ( FindChildByName( "CampaignScore_Enemy_Score" ) );

	KeyValues *pSurvivorSettings = CacheKeyValuesForFile( "resource/ui/versusmodescoreboard_survivor.res" );

	// Initialized completion struct
	player_completion_t emptyCompletion[NUM_SURVIVOR_CHARACTERS];
	for ( int i=0; i<NUM_SURVIVOR_CHARACTERS; i++ )
	{
		emptyCompletion[i].iCompletion = 0;
		emptyCompletion[i].iDeathDistance = -1;
	}

	m_pLeftScorePanel->LoadControlSettings( "resource/ui/versusmodescoreboard_survivor.res", NULL, pSurvivorSettings );
	if ( m_pLeftScorePanel )
	{
		CVersusModeLevelProgressBar *pProgressBar = dynamic_cast< CVersusModeLevelProgressBar * >( m_pLeftScorePanel->FindChildByName( "CompletionProgressBar" ) );
		if ( pProgressBar )
		{
			pProgressBar->SetData( emptyCompletion, false );
		}
	}

	m_pRightScorePanel->LoadControlSettings( "resource/ui/versusmodescoreboard_survivor.res", NULL, pSurvivorSettings );
	if ( m_pRightScorePanel )
	{
		CVersusModeLevelProgressBar *pProgressBar = dynamic_cast< CVersusModeLevelProgressBar * >( m_pRightScorePanel->FindChildByName( "CompletionProgressBar" ) );
		if ( pProgressBar )
		{
			pProgressBar->SetData( emptyCompletion, false );
		}
	}

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( m_iSplitScreenInputPlayer );
	if ( !localPlayer )
		return;

	// In this context, survivor score panel is the panel for the team that is currently playing survivors

	m_bLocalPlayerIsSurvivor = ( localPlayer->GetTeamNumber() == TEAM_SURVIVOR || localPlayer->GetTeamNumber() == TEAM_SPECTATOR );
	if ( m_bLocalPlayerIsSurvivor )
	{
		m_pSurvivorScorePanel = m_pLeftScorePanel;
		m_pInfectedScorePanel = m_pRightScorePanel;

		m_pSurvivorCampaignScoreLabel = m_pYourCampaignScoreLabel;
		m_pInfectedCampaignScoreLabel = m_pEnemyCampaignScoreLabel;
	}
	else
	{
		m_pInfectedScorePanel = m_pLeftScorePanel;
		m_pSurvivorScorePanel = m_pRightScorePanel;

		m_pSurvivorCampaignScoreLabel = m_pEnemyCampaignScoreLabel;
		m_pInfectedCampaignScoreLabel = m_pYourCampaignScoreLabel;
	}

	if ( m_pSurvivorScorePanel )
	{
		m_pSurvivorScorePanel->SetControlString( "Category_Chapter_Score", CFmtStr( "%d", m_iSurvivorChapterScore ) );
	}

	if ( m_pInfectedScorePanel )
	{
		m_pInfectedScorePanel->SetControlString( "Category_Chapter_Score", CFmtStr( "%d", m_iInfectedChapterScore ) );

		if ( m_bInSecondHalfOfRound )
		{
			m_pInfectedScorePanel->SetControlEnabled( "Category_Completion", true );
			m_pInfectedScorePanel->SetControlVisible( "Category_Completion_Score", true );
		}
		else
		{
			// Grey them out
			m_pInfectedScorePanel->SetControlEnabled( "Category_Completion", false );
			m_pInfectedScorePanel->SetControlVisible( "Category_Completion_Score", false );

			m_pInfectedScorePanel->SetControlEnabled( "Category_SurvivalBonus", false );
			m_pInfectedScorePanel->SetControlVisible( "Category_SurvivalBonus_Score", false );			

			m_pInfectedScorePanel->SetControlEnabled( "Category_Chapter", false );
			m_pInfectedScorePanel->SetControlVisible( "Category_Chapter_Score", false );

			m_pInfectedScorePanel->SetControlEnabled( "Category_DefibPenalty", false );
			m_pInfectedScorePanel->SetControlVisible( "Category_DefibPenalty_Score", false );
		}

		ImagePanel *pImage = dynamic_cast< vgui::ImagePanel * >( m_pInfectedScorePanel->FindChildByName( "TeamImage" ) );
		if ( pImage )
		{
			pImage->SetEnabled( true );
			pImage->SetImage( "select_pz" );
		}
	}

	if ( m_pSurvivorCampaignScoreLabel )
	{
		m_pSurvivorCampaignScoreLabel->SetText( CFmtStr( "%d", m_iSurvivorCampaignScore ) );
	}

	if ( m_pInfectedCampaignScoreLabel )
	{
		m_pInfectedCampaignScoreLabel->SetText( CFmtStr( "%d", m_iInfectedCampaignScore ) );
	}

	m_pProgressBar = NULL;

	if ( m_pSurvivorScorePanel )
	{
		// Go down into m_pSurvivorScorePanel and find the progress bar
		m_pProgressBar = dynamic_cast< CVersusModeLevelProgressBar * >( m_pSurvivorScorePanel->FindChildByName( "CompletionProgressBar" ) );
		if ( m_pProgressBar )
		{
			m_pProgressBar->SetEnabled( true );

			// Init to 0 progress
			player_completion_t completion[NUM_SURVIVOR_CHARACTERS];
			for ( int i=0; i<NUM_SURVIVOR_CHARACTERS; i++ )
			{
				completion[i].iCompletion = 0;
				completion[i].iDeathDistance = -1;
			}

			m_pProgressBar->SetData( completion, m_bLocalPlayerIsSurvivor );
		}		
	}

	if ( m_pInfectedScorePanel && m_bInSecondHalfOfRound )
	{
		CVersusModeLevelProgressBar *pProgressBar = dynamic_cast< CVersusModeLevelProgressBar * >( m_pInfectedScorePanel->FindChildByName( "CompletionProgressBar" ) );
		if ( pProgressBar )
		{
			pProgressBar->SetEnabled( true );

			player_completion_t completion[NUM_SURVIVOR_CHARACTERS];
			for ( int i=0; i<NUM_SURVIVOR_CHARACTERS; i++ )
			{
				SurvivorCharacterType character = (SurvivorCharacterType)i;

				completion[i].iCompletion = TerrorGameRules()->GetVersusCompletionPerCharacter( character, TEAM_ZOMBIE );
				completion[i].iDeathDistance = TerrorGameRules()->GetVersusDeathDistancePerCharacter( character, TEAM_ZOMBIE );
			}

			pProgressBar->SetData( completion, false );
		}		
	}

	KeyValues *pTieBreakSettings = CacheKeyValuesForFile( "resource/ui/versusmodescoreboard_tiebreak.res" );
	m_pTieBreakerPanel->LoadControlSettings( "resource/ui/versusmodescoreboard_tiebreak.res", NULL, pTieBreakSettings );

	m_pTieBreak_YourScore = dynamic_cast< vgui::Label* >( m_pTieBreakerPanel->FindChildByName( "YourTeamDamage" ) );
	m_pTieBreak_EnemyScore = dynamic_cast< vgui::Label* >( m_pTieBreakerPanel->FindChildByName( "EnemyTeamDamage" ) );
	
	InitSplitscreenScoreboardIcons( this );

	m_PreviousScoreState.Init();	// force an update to any labels if there are differences already set
	UpdateScoreLabels();
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeScoreboard::OnTick( void )
{
	if ( !IsVisible() || (GetParent() && !GetParent()->IsVisible()) )
		return;

	UpdateScoreAnim();
	UpdateScoreLabels();
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeScoreboard::SetData( KeyValues *data )
{
	int iTeamScore1 = ( data ) ? data->GetInt( "t1", 0 ) : 0;
	int iTeamScore2 = ( data ) ? data->GetInt( "t2", 0 ) : 0;
	int iChapterScore1 = ( data ) ? data->GetInt( "c1", 0 ) : 0;
	int iChapterScore2 = ( data ) ? data->GetInt( "c2", 0 ) : 0;

	m_bShowTieBreak = ( data ) ? data->GetBool( "tiebreak" ) : false;

	int iSurvivorIndex = TerrorGameRules()->GetVersusTeamFor( TEAM_SURVIVOR );

	if ( iSurvivorIndex == 1 )
	{
		m_iSurvivorCampaignScore = iTeamScore1;
		m_iInfectedCampaignScore = iTeamScore2;

		m_iSurvivorChapterScore = iChapterScore1;
		m_iInfectedChapterScore = iChapterScore2;
	}
	else
	{
		m_iSurvivorCampaignScore = iTeamScore2;
		m_iInfectedCampaignScore = iTeamScore1;

		m_iSurvivorChapterScore = iChapterScore2;
		m_iInfectedChapterScore = iChapterScore1;
	}

	StartScoreAnimation();
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeScoreboard::StartScoreAnimation( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( m_iSplitScreenInputPlayer );
	if ( !localPlayer )
		return;

	m_bInSecondHalfOfRound = TerrorGameRules()->InSecondHalfOfRound();

	m_iScoreAnimState = SCOREANIM_DISTANCE;
	m_flChangeScoreAnimAt = 0;
	m_iCurrentScoreTarget = 0;
	m_iMultipliesToAnim = 0;
	m_bSingleMultiply = false;
	m_iPrevAnimMult = 0;
	m_flSoundChingAt = 0;
	m_bAnimatingInfectedScore = false;

	// Tick faster so we can run up the score
	vgui::ivgui()->AddTickSignal( GetVPanel(), 50 );

	IGameEvent * newEvent = gameeventmanager->CreateEvent( "start_score_animation" );
	if ( newEvent )
	{
		gameeventmanager->FireEvent( newEvent );
	}

	m_ScoreState.Init();
	m_PreviousScoreState = m_ScoreState;
}

void CVersusModeScoreboard::UpdateScoreLabels( void )
{
	// survivor progress
	if ( memcmp( m_ScoreState.survivorProgress, m_PreviousScoreState.survivorProgress, sizeof(player_completion_t) * NUM_SURVIVOR_CHARACTERS ) )
	{
		m_pProgressBar->SetData( m_ScoreState.survivorProgress, m_bLocalPlayerIsSurvivor );
	}

	// completion score
	if ( m_ScoreState.iCompletionScore != m_PreviousScoreState.iCompletionScore )
	{
		Label *pLabel = dynamic_cast<Label *> ( m_pSurvivorScorePanel->FindChildByName( "Category_Completion_Score" ) );
		if ( pLabel )
		{
			pLabel->SetText( VarArgs( "%d", m_ScoreState.iCompletionScore ) );
		}
	}

	// survival bonus
	if ( m_ScoreState.iSurvivalBonus != m_PreviousScoreState.iSurvivalBonus )
	{
		m_pSurvivorScorePanel->SetControlEnabled( "Category_SurvivalBonus", true );

		Label *pLabel = dynamic_cast<Label *> ( m_pSurvivorScorePanel->FindChildByName( "Category_SurvivalBonus_Score" ) );
		if ( pLabel )
		{
			pLabel->SetVisible( true );

			if ( m_ScoreState.iSurvivalBonus > 0 )
			{
				int iValue = vs_survival_bonus.GetInt();
				pLabel->SetText( VarArgs( "%dx%d", m_ScoreState.iSurvivalBonus, iValue ) );
			}
			else
			{
				pLabel->SetText( "0" );
			}
		}
	}
	
	// defib penalty
	if ( m_ScoreState.iDefibPenalty != m_PreviousScoreState.iDefibPenalty )
	{
		m_pSurvivorScorePanel->SetControlEnabled( "Category_DefibPenalty", true );

		Label *pLabel = dynamic_cast<Label *> ( m_pSurvivorScorePanel->FindChildByName( "Category_DefibPenalty_Score" ) );
		if ( pLabel )
		{
			pLabel->SetVisible( true );

			if ( m_ScoreState.iDefibPenalty > 0 )
			{
				int iValue = vs_defib_penalty.GetInt();
				pLabel->SetText( VarArgs( "%dx%d", m_ScoreState.iDefibPenalty, iValue ) );
			}
			else
			{
				pLabel->SetText( "0" );
			}
		}
	}

	// chapter scores
	if ( m_ScoreState.iChapterScore_Survivors != m_PreviousScoreState.iChapterScore_Survivors )
	{
		m_pSurvivorScorePanel->SetControlString( "Category_Chapter_Score", CFmtStr( "%d", m_ScoreState.iChapterScore_Survivors ) );
	}

	if ( m_ScoreState.iChapterScore_Infected != m_PreviousScoreState.iChapterScore_Infected )
	{
		m_pInfectedScorePanel->SetControlString( "Category_Chapter_Score", CFmtStr( "%d", m_ScoreState.iChapterScore_Infected ) );
	}

	// campaign scores
	if ( m_ScoreState.iCampaignScore_Survivors != m_PreviousScoreState.iCampaignScore_Survivors )
	{
		if ( m_pSurvivorCampaignScoreLabel )
		{
			m_pSurvivorCampaignScoreLabel->SetText( CFmtStr( "%d", m_ScoreState.iCampaignScore_Survivors ) );
		}
	}

	if ( m_ScoreState.iCampaignScore_Infected != m_PreviousScoreState.iCampaignScore_Infected )
	{
		if ( m_pInfectedCampaignScoreLabel )
		{
			m_pInfectedCampaignScoreLabel->SetText( CFmtStr( "%d", m_ScoreState.iCampaignScore_Infected ) );
		}
	}

	// other team's completion and survival

	// completion score
	if ( m_ScoreState.iInfectedTeamCompletionBonus != m_PreviousScoreState.iInfectedTeamCompletionBonus )
	{
		Label *pLabel = dynamic_cast<Label *> ( m_pInfectedScorePanel->FindChildByName( "Category_Completion_Score" ) );
		if ( pLabel )
		{
			pLabel->SetText( VarArgs( "%d", m_ScoreState.iInfectedTeamCompletionBonus ) );
		}
	}

	// survival bonus
	if ( m_ScoreState.iInfectedTeamSurvivalBonus != m_PreviousScoreState.iInfectedTeamSurvivalBonus )
	{
		m_pInfectedScorePanel->SetControlEnabled( "Category_SurvivalBonus", true );

		Label *pLabel = dynamic_cast<Label *> ( m_pInfectedScorePanel->FindChildByName( "Category_SurvivalBonus_Score" ) );
		if ( pLabel )
		{
			pLabel->SetVisible( true );

			if ( m_ScoreState.iInfectedTeamSurvivalBonus > 0 )
			{
				int iValue = vs_survival_bonus.GetInt();
				pLabel->SetText( VarArgs( "%dx%d", m_ScoreState.iInfectedTeamSurvivalBonus, iValue ) );
			}
			else
			{
				pLabel->SetText( "0" );
			}
		}
	}

	// defib penalty
	if ( m_ScoreState.iInfectedTeamDefibPenalty != m_PreviousScoreState.iInfectedTeamDefibPenalty )
	{
		m_pInfectedScorePanel->SetControlEnabled( "Category_DefibPenalty", true );

		Label *pLabel = dynamic_cast<Label *> ( m_pInfectedScorePanel->FindChildByName( "Category_DefibPenalty_Score" ) );
		if ( pLabel )
		{
			pLabel->SetVisible( true );

			if ( m_ScoreState.iInfectedTeamDefibPenalty > 0 )
			{
				int iValue = vs_defib_penalty.GetInt();
				pLabel->SetText( VarArgs( "%dx%d", m_ScoreState.iInfectedTeamDefibPenalty, iValue ) );
			}
			else
			{
				pLabel->SetText( "0" );
			}
		}
	}

	// Tie breaker labels
	if ( m_ScoreState.iTieBreakYourScore != m_PreviousScoreState.iTieBreakYourScore )
	{
		if ( m_pTieBreak_YourScore )
		{
			m_pTieBreak_YourScore->SetText( VarArgs( "%d", m_ScoreState.iTieBreakYourScore ) );
		}
	}

	if ( m_ScoreState.iTieBreakYourScoreWins != m_PreviousScoreState.iTieBreakYourScoreWins )
	{
		if ( m_pTieBreak_YourScore && m_ScoreState.iTieBreakYourScoreWins > 0 )
		{
			Color brightGreen( 0, 255, 0, 255 );
			m_pTieBreak_YourScore->SetFgColor( brightGreen );
		}
	}

	if ( m_ScoreState.iTieBreakEnemyScore != m_PreviousScoreState.iTieBreakEnemyScore )
	{
		if ( m_pTieBreak_EnemyScore )
		{
			m_pTieBreak_EnemyScore->SetText( VarArgs( "%d", m_ScoreState.iTieBreakEnemyScore ) );
		}
	}

	if ( m_ScoreState.iTieBreakEnemyScoreWins != m_PreviousScoreState.iTieBreakEnemyScoreWins )
	{
		if ( m_pTieBreak_EnemyScore && m_ScoreState.iTieBreakEnemyScoreWins > 0 )
		{
			Color brightGreen( 0, 255, 0, 255 );
			m_pTieBreak_EnemyScore->SetFgColor( brightGreen );
		}
	}	

	m_PreviousScoreState = m_ScoreState;
}

//--------------------------------------------------------------------------------------------------------
// Do not write to labels in this function. Cache off the state and it will be written in UpdateScoreLabels
void CVersusModeScoreboard::UpdateScoreAnim( void )
{
	if ( !TerrorGameRules() || m_iScoreAnimState > SCOREANIM_FINISHED )
		return;

	if ( m_flChangeScoreAnimAt > gpGlobals->curtime )
	{
		// Update the score itself
		if ( m_flAnimStartedAt )
		{
			float flTime = gpGlobals->curtime - m_flAnimStartedAt;

			if ( m_iScoreAnimState == ( SCOREANIM_TIEBREAK_ADDSCORE + 1 ) )	// in the tiebreak tick up anim
			{
				C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( m_iSplitScreenInputPlayer );
				if ( localPlayer )
				{
					int iMaxScore = MAX( m_iTieBreakYourScore, m_iTieBreakEnemyScore );

					int iScoreRemapped = RemapValClamped( flTime, 0, (m_flChangeScoreAnimAt - m_flAnimStartedAt - 1.0), 0, iMaxScore );

					m_ScoreState.iTieBreakYourScore = clamp( iScoreRemapped, 0, m_iTieBreakYourScore );
					m_ScoreState.iTieBreakEnemyScore = clamp( iScoreRemapped, 0, m_iTieBreakEnemyScore );

					bool bScoresTied = ( m_iTieBreakYourScore == m_iTieBreakEnemyScore );
					if ( !bScoresTied )
					{
						if ( m_ScoreState.iTieBreakYourScore == iMaxScore )
						{
							m_ScoreState.iTieBreakYourScoreWins = 1;
						}
						else if ( m_ScoreState.iTieBreakEnemyScore == iMaxScore )
						{
							m_ScoreState.iTieBreakEnemyScoreWins = 1;
						}
					}

					if ( m_flSoundChingAt < gpGlobals->curtime && ( iScoreRemapped < iMaxScore ) )
					{
						CLocalPlayerFilter filter;
						C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Hint.LittleReward" );
						m_flSoundChingAt = gpGlobals->curtime + hud_winpanel_scoreanim_chingdelay.GetFloat();
					}
				}
				return;
			}			

			int iScore = 0;
			if ( m_bSingleMultiply )
			{
				// Map difficulty, single multiply
				iScore = m_iCurrentScoreTarget;
			}
			else if ( m_iMultipliesToAnim )
			{
				int iMult = RemapValClamped( flTime, 0, (m_flChangeScoreAnimAt - m_flAnimStartedAt - 0.8), 0, m_iMultipliesToAnim );
				int iChunk = ( m_iCurrentScoreTarget - m_iAnimScoreStartedAt ) / m_iMultipliesToAnim;
				iScore = m_iAnimScoreStartedAt + iChunk * iMult;
			}
			else
			{
				// linear add
				iScore = RemapValClamped( flTime, 0, (m_flChangeScoreAnimAt - m_flAnimStartedAt - 0.2), m_iAnimScoreStartedAt, m_iCurrentScoreTarget );
			}

			if ( iScore != m_iPrevAnimMult )
			{
				m_iPrevAnimMult = iScore;

				if ( m_flSoundChingAt < gpGlobals->curtime )
				{
					CLocalPlayerFilter filter;
					if ( m_iScoreAnimState != SCOREANIM_TIEBREAK_INITIAL_DELAY )	// m_iScoreAnimState is really the *next* state, we're checking for SCOREANIM_DEFIBPENALTY_ADDSCORE
					{
						C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Hint.LittleReward" );
					}
					else
					{
						// Defib penalty subtracts points, use a different sound
						C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "ScavengeSB.RoundTimeIncrement" );
					}
					m_flSoundChingAt = gpGlobals->curtime + hud_winpanel_scoreanim_chingdelay.GetFloat();
				}
			}

			// Set campaign score label
			if ( m_bAnimatingInfectedScore )
			{
				m_ScoreState.iChapterScore_Infected = m_iInfectedChapterScore + iScore;
				m_ScoreState.iCampaignScore_Infected = m_iInfectedCampaignScore + iScore;
			}
			else
			{
				m_ScoreState.iChapterScore_Survivors = m_iSurvivorChapterScore + iScore;
				m_ScoreState.iCampaignScore_Survivors = m_iSurvivorCampaignScore + iScore;

				if ( m_iScoreAnimState == SCOREANIM_SURVIVALBONUS )	// m_iScoreAnimState is really the *next* state, here we're in SCOREANIM_DISTANCE_ADDSCORE
				{
					int i;

					// get the maximum completion distance of the survivors
					int iMaximumCompletion = 0;
					for ( i=0; i<NUM_SURVIVOR_CHARACTERS; i++ )
					{
						int iPerCharacterCompletion = TerrorGameRules()->GetVersusCompletionPerCharacter( (SurvivorCharacterType)i );
						if ( iPerCharacterCompletion > iMaximumCompletion )
						{
							iMaximumCompletion = iPerCharacterCompletion;
						}
					}

					for ( i=0; i<NUM_SURVIVOR_CHARACTERS; i++ )
					{
						int iPerCharacterCompletion = TerrorGameRules()->GetVersusCompletionPerCharacter( (SurvivorCharacterType)i );

						m_ScoreState.survivorProgress[i].iCompletion = RemapValClamped( flTime, 0, (m_flChangeScoreAnimAt - m_flAnimStartedAt - 0.2), 0, iMaximumCompletion );
						
						// clamp to our actual completion
						m_ScoreState.survivorProgress[i].iCompletion = MIN( iPerCharacterCompletion, m_ScoreState.survivorProgress[i].iCompletion );

						int iDeathPos = TerrorGameRules()->GetVersusDeathDistancePerCharacter( (SurvivorCharacterType)i );

						if ( m_ScoreState.survivorProgress[i].iCompletion >= iDeathPos && iDeathPos != -1 )
						{
							m_ScoreState.survivorProgress[i].iCompletion = iDeathPos;
							m_ScoreState.survivorProgress[i].iDeathDistance = iDeathPos;
						}
						else
						{
							m_ScoreState.survivorProgress[i].iDeathDistance = -1;
						}
					}
				}
			}
		}
		return;
	}

	m_flAnimStartedAt = 0;
	switch ( m_iScoreAnimState )
	{
	case SCOREANIM_DISTANCE:
		{
			int iCompletionScore = TerrorGameRules()->GetVersusTotalCompletion();
			m_iAnimScoreStartedAt = m_iCurrentScoreTarget;
			m_iCurrentScoreTarget += iCompletionScore;
			m_flChangeScoreAnimAt = gpGlobals->curtime + hud_winpanel_scoreanim_effectdelay.GetFloat();

			m_ScoreState.iCompletionScore = iCompletionScore;

			if ( m_bInSecondHalfOfRound )
			{
				m_ScoreState.iInfectedTeamCompletionBonus = TerrorGameRules()->GetVersusTotalCompletion( TEAM_ZOMBIE );
				m_ScoreState.iInfectedTeamSurvivalBonus = TerrorGameRules()->GetVersusSurvivalMultiplier( TEAM_ZOMBIE );
				m_ScoreState.iInfectedTeamDefibPenalty = TerrorGameRules()->GetVersusDefibsUsed( TEAM_ZOMBIE );
			}
		}		
		break;

	case SCOREANIM_SURVIVALBONUS:
		{
			int iMultiplier = TerrorGameRules()->GetVersusSurvivalMultiplier();
			int iSurvivalBonus = vs_survival_bonus.GetInt();

			m_iAnimScoreStartedAt = m_iCurrentScoreTarget;
			m_iCurrentScoreTarget += iSurvivalBonus * iMultiplier;
			m_flChangeScoreAnimAt = gpGlobals->curtime + hud_winpanel_scoreanim_effectdelay.GetFloat();

			m_iMultipliesToAnim = iMultiplier;

			m_ScoreState.iSurvivalBonus = iMultiplier;
		}
		break;

	case SCOREANIM_DEFIBPENALTY:
		{
			int iMultiplier = TerrorGameRules()->GetVersusDefibsUsed();
			int iDefibPenalty = vs_defib_penalty.GetInt();

			m_iAnimScoreStartedAt = m_iCurrentScoreTarget;
			m_iCurrentScoreTarget -= iDefibPenalty * iMultiplier;
			m_iCurrentScoreTarget = MAX( 0, m_iCurrentScoreTarget );
			m_flChangeScoreAnimAt = gpGlobals->curtime + hud_winpanel_scoreanim_effectdelay.GetFloat();

			m_iMultipliesToAnim = iMultiplier;

			m_ScoreState.iDefibPenalty = iMultiplier;
		}
		break;

	case SCOREANIM_DISTANCE_ADDSCORE:
	case SCOREANIM_SURVIVALBONUS_ADDSCORE:
	case SCOREANIM_DEFIBPENALTY_ADDSCORE:
		m_flAnimStartedAt = gpGlobals->curtime;
		m_flChangeScoreAnimAt = gpGlobals->curtime + hud_winpanel_scoreanim_scoredelay.GetFloat();
		break;

	case SCOREANIM_TIEBREAK_INITIAL_DELAY:
		if ( m_bShowTieBreak )
		{
			m_flChangeScoreAnimAt = gpGlobals->curtime + hud_winpanel_tiebreak_intro.GetFloat();
			m_pTieBreakerPanel->SetVisible( true );
		}
		else
		{
			// Jump to finished
			m_iScoreAnimState = SCOREANIM_FINISHED - 1;
		}
		break;

	case SCOREANIM_TIEBREAK:
		{
			m_flChangeScoreAnimAt = gpGlobals->curtime + hud_winpanel_scoreanim_effectdelay.GetFloat();

			m_ScoreState.iTieBreakYourScore = 0;
			m_ScoreState.iTieBreakEnemyScore = 0;

			m_iTieBreakYourScore = 0;
			m_iTieBreakEnemyScore = 0;

			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( m_iSplitScreenInputPlayer );
			if ( localPlayer )
			{
				int iLocalPlayerTeam = localPlayer->GetTeamNumber();
				if ( iLocalPlayerTeam != TEAM_ZOMBIE )
					iLocalPlayerTeam = TEAM_SURVIVOR;

				m_iTieBreakYourScore = TerrorGameRules()->GetVersusInfectedDamage( iLocalPlayerTeam );
				m_iTieBreakEnemyScore = TerrorGameRules()->GetVersusInfectedDamage( ( iLocalPlayerTeam == TEAM_SURVIVOR ) ? TEAM_ZOMBIE : TEAM_SURVIVOR );
			}
		}
		break;

	case SCOREANIM_TIEBREAK_ADDSCORE:
		{
			m_flAnimStartedAt = gpGlobals->curtime;
			m_flChangeScoreAnimAt = gpGlobals->curtime + hud_winpanel_tiebreak_anim.GetFloat();
		}
		break;

	case SCOREANIM_TIEBREAK_ADDBONUS:
		{
			m_flAnimStartedAt = 0;
			m_flChangeScoreAnimAt = gpGlobals->curtime + hud_winpanel_tiebreak_outro.GetFloat();

			C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( m_iSplitScreenInputPlayer );
			if ( localPlayer )
			{
				bool bSurvivorsWinTie = false;
				bool bInfectedWinTie = false;

				int iBonus = vs_tiebreak_bonus.GetInt();

				if ( m_iTieBreakYourScore > m_iTieBreakEnemyScore )
				{
					m_pTieBreakerPanel->SetControlVisible( "YourTeamBonus", true );
					m_pTieBreakerPanel->SetControlString( "YourTeamBonus", VarArgs( "+ %d", iBonus ) );

					if ( m_bLocalPlayerIsSurvivor )
						bSurvivorsWinTie = true;
					else
						bInfectedWinTie = true;
				}
				else if ( m_iTieBreakEnemyScore > m_iTieBreakYourScore )
				{
					m_pTieBreakerPanel->SetControlVisible( "EnemyTeamBonus", true );
					m_pTieBreakerPanel->SetControlString( "EnemyTeamBonus", VarArgs( "+ %d", iBonus ) );

					if ( m_bLocalPlayerIsSurvivor )
						bInfectedWinTie = true;
					else
						bSurvivorsWinTie = true;
				}

				// award chapter and campaign tiebreaker bonus
				if ( bSurvivorsWinTie )
				{
					m_ScoreState.iCompletionScore += iBonus;

					int iVersusTeam = TerrorGameRules()->GetVersusTeamFor( TEAM_SURVIVOR );
					m_ScoreState.iChapterScore_Survivors = TerrorGameRules()->GetTeamScore( iVersusTeam, false );
					m_ScoreState.iCampaignScore_Survivors = TerrorGameRules()->GetTeamScore( iVersusTeam, true );
				}
				else if ( bInfectedWinTie )
				{
					m_ScoreState.iInfectedTeamCompletionBonus += iBonus;

					int iVersusTeam = TerrorGameRules()->GetVersusTeamFor( TEAM_ZOMBIE );
					m_ScoreState.iChapterScore_Infected = m_iInfectedChapterScore + iBonus;
					m_ScoreState.iCampaignScore_Infected = TerrorGameRules()->GetTeamScore( iVersusTeam, true );
				}

				if ( bSurvivorsWinTie || bInfectedWinTie )
				{
					CLocalPlayerFilter filter;
					C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Hint.LittleReward" );
				}
			}
		}
		break;

	case SCOREANIM_TIEBREAK_DONE:
		{
			m_flChangeScoreAnimAt = gpGlobals->curtime;
			m_pTieBreakerPanel->SetVisible( false );
		}
		break;

	default:
	case SCOREANIM_FINISHED:
		{
			// Show results if both teams have played this map and its the last map, they wont get a transition to see the final score
			if ( m_bInSecondHalfOfRound && CTerrorGameRules::IsMissionFinalMap() )
			{
				GetViewPortInterface()->ShowPanel( PANEL_FULLSCREEN_VS_SCORES, false );
				GetViewPortInterface()->ShowPanel( PANEL_FULLSCREEN_VS_RESULTS, true );
			}			
			return;
		}
		break;
	}

	m_iScoreAnimState++;
}

//--------------------------------------------------------------------------------------------------------
CFullscreenVersusModeScoreboard::CFullscreenVersusModeScoreboard( IViewPort *pViewPort ) : CTerrorViewportPanel( pViewPort, PANEL_FULLSCREEN_VS_SCORES )
{
	m_pScorePanel = new CVersusModeScoreboard( this, "VersusModeScoreboard" );
}


//--------------------------------------------------------------------------------------------------------
CFullscreenVersusModeScoreboard::~CFullscreenVersusModeScoreboard()
{
}


//--------------------------------------------------------------------------------------------------------
void CFullscreenVersusModeScoreboard::ApplySchemeSettings(IScheme *pScheme)
{
	KeyValues *pConditions = NULL;
	if ( engine->IsSplitScreenActive() )
	{
		pConditions = new KeyValues( "conditions" );
		if ( pConditions )
		{
			AddSubKeyNamed( pConditions, "if_split_screen_active" );

			ConVarRef ss_verticalsplit( "ss_verticalsplit" );
			if ( ss_verticalsplit.IsValid() && ss_verticalsplit.GetBool() )
			{
				AddSubKeyNamed( pConditions, "if_split_screen_vertical" );
			}
		}
	}

	KeyValues *pCachedKeyValues = CacheKeyValuesForFile( "Resource/UI/FullscreenVersusModeScoreboard.res" );

	if ( pCachedKeyValues )
	{
		KeyValues *pScorePanel = pCachedKeyValues->FindKey( "CVersusModeScoreboard", false );
		if ( pScorePanel )
		{
			pScorePanel->SetName( "VersusModeScoreboard" );
		}
	}

	LoadControlSettings( "Resource/UI/FullscreenVersusModeScoreboard.res", 0, pCachedKeyValues, pConditions );

	if ( pConditions )
	{
		pConditions->deleteThis();
	}

	BaseClass::ApplySchemeSettings(pScheme);
}

//--------------------------------------------------------------------------------------------------------
void CFullscreenVersusModeScoreboard::ShowPanel( bool bShow )
{
	CEG_PROTECT_VIRTUAL( CFullscreenVersusModeScoreboard_ShowPanel );

	// m_pScorePanel can be garbage if we're asked to show the scoreboard before we have a chance to apply scheme settings
	// after changing resolutions. Grab it again.

	if ( !IsVisible() && bShow && m_pScorePanel )
	{
#if !defined(NO_STEAM) && defined(USE_CEG)
		Steamworks_TestSecret(); 
		Steamworks_SelfCheck(); 
#endif
		m_pScorePanel->InvalidateLayout( true, true );
	}

	BaseClass::ShowPanel( bShow );
}

//--------------------------------------------------------------------------------------------------------
void CFullscreenVersusModeScoreboard::SetData( KeyValues *data )
{
	if ( m_pScorePanel )
	{
		// Force an update before we're drawn
		m_pScorePanel->SetData( data );
	}
}

DECLARE_BUILD_FACTORY( CVersusModeResults );

//--------------------------------------------------------------------------------------------------------
CVersusModeResults::CVersusModeResults( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	m_pYourBGHighlight = NULL;
	m_pEnemyBGHighlight = NULL;
	m_bGameOver = false;
	m_iSplitScreenInputPlayer = -1;
}

//--------------------------------------------------------------------------------------------------------
CVersusModeResults::~CVersusModeResults()
{
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeResults::ApplySchemeSettings(IScheme *pScheme)
{
	LoadControlSettings("Resource/UI/VersusModeResults.res" );

	BaseClass::ApplySchemeSettings(pScheme);

	// No background
	SetPaintBackgroundType( 0 );
	SetPaintBackgroundEnabled( false );

	m_pYourBGHighlight = FindChildByName( "YourTeamHighlightImage" );
	m_pEnemyBGHighlight = FindChildByName( "EnemyTeamHighlightImage" );

	Update();
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeResults::Update( void )
{
	int iLocalTeam = 0;
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( m_iSplitScreenInputPlayer );
	if ( !localPlayer )
		return;

	iLocalTeam = localPlayer->GetVersusTeam();

	// Spectators don't fit into the Your/Enemy team paradigm. For now, they just see it from one team's perspective.
	if ( iLocalTeam == 0 )
	{
		iLocalTeam = 1;
	}

	if ( iLocalTeam <= 0 || iLocalTeam > 2 )
		return;

	// Difference between "Your team is winning" and "Your team won!"
	m_bGameOver = CTerrorGameRules::IsMissionFinalMap();

	m_iLocalTeamScore = TerrorGameRules()->GetTeamScore( iLocalTeam, true );
	int iEnemyTeam = (iLocalTeam == 1) ? 2 : 1;
	m_iEnemyTeamScore = TerrorGameRules()->GetTeamScore( iEnemyTeam, true );
	UpdateScoreLabels( m_iLocalTeamScore, m_iEnemyTeamScore );

	bool bShowFinaleLabels = m_bGameOver;

	bool bYourVisible = false;
	bool bEnemyVisible = false;

	// Don't show team flip levels unless both teams have played this level

	// If we're transitioning, say who's winning
	if ( m_iLocalTeamScore > m_iEnemyTeamScore )
	{
		const wchar_t *pLabelText;

		if ( m_bGameOver )
		{
			pLabelText = g_pVGuiLocalize->Find( "#L4D_vs_YourTeamWon" );
		}
		else
		{
			pLabelText = g_pVGuiLocalize->Find( "#L4D_vs_YourTeamIsWinning" );

			SetControlString( "TeamFlipExplanationLabel", "#L4D_vs_Survivors_First" );
		}

		SetControlString( "TeamWinLabel", pLabelText );

		SetControlVisible( "TeamFlipExplanationLabel", ( m_bGameOver == false ) );

		bYourVisible = true;
	}
	else if ( m_iLocalTeamScore < m_iEnemyTeamScore )
	{
		const wchar_t *pLabelText;

		if ( bShowFinaleLabels )
		{
			pLabelText = g_pVGuiLocalize->Find( "#L4D_vs_EnemyTeamWon" );
		}
		else
		{
			pLabelText = g_pVGuiLocalize->Find( "#L4D_vs_EnemyTeamIsWinning" );

			SetControlString( "TeamFlipExplanationLabel", "#L4D_vs_Infected_First" );
		}

		SetControlString( "TeamWinLabel", pLabelText );

		SetControlVisible( "TeamFlipExplanationLabel", ( bShowFinaleLabels == false ) );

		bEnemyVisible = true;
	}
	else
	{
		// It's a draw
		SetControlVisible( "TeamFlipExplanationLabel", false );

		SetControlString( "TeamWinLabel", "#L4D_vs_TeamsTied" );

		bYourVisible = true;
		bEnemyVisible = true;
	}

	if ( m_pYourBGHighlight && m_pEnemyBGHighlight )
	{
		m_pYourBGHighlight->SetVisible( bYourVisible );
		m_pEnemyBGHighlight->SetVisible( bEnemyVisible );
	}
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeResults::UpdateScoreLabels( int iLocalTeamScore, int iEnemyTeamScore )
{
	SetDialogVariable( "YourSurvivor", iLocalTeamScore );
	SetDialogVariable( "EnemySurvivor", iEnemyTeamScore );
}

DECLARE_BUILD_FACTORY( CVersusModeLevelProgressBar );

//--------------------------------------------------------------------------------------------------------
CVersusModeLevelProgressBar::CVersusModeLevelProgressBar( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	m_pSkullIcon = NULL;
	m_bUsingCustomData = false;

	m_iSplitScreenInputPlayer = -1;
	m_bHighlightLocalPlayer = true;
}

// We want to show some data other than the current state, eg to animate in the end round scoreboard
void CVersusModeLevelProgressBar::SetData( player_completion_t *pCompletionData, bool bHighlightLocalPlayer )
{
	m_bUsingCustomData = true;
	memcpy( &m_CompletionData, pCompletionData, sizeof(m_CompletionData) );

	m_bHighlightLocalPlayer = bHighlightLocalPlayer;
}

void CVersusModeLevelProgressBar::PaintBackground( void )
{
	int i;

	if ( !m_bUsingCustomData )
	{
		// grab data from gamerules
		for ( i=0;i<NUM_SURVIVOR_CHARACTERS;i++ )
		{
			m_CompletionData[i].iCompletion = TerrorGameRules()->GetVersusCompletionPerCharacter( (SurvivorCharacterType)i );
			m_CompletionData[i].iDeathDistance = TerrorGameRules()->GetVersusDeathDistancePerCharacter( (SurvivorCharacterType)i );
		}
	}

	bool bLocalPlayer[NUM_SURVIVOR_CHARACTERS];
	for ( i=0; i<NUM_SURVIVOR_CHARACTERS; i++ )
	{
		bLocalPlayer[i] = false;
	}

	if ( m_bHighlightLocalPlayer )
	{
		if ( m_iSplitScreenInputPlayer == -1 )
		{
			// figure out which characters are the local players
			FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
			{
				ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );

				C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
				if ( pPlayer == NULL )
					continue;

				if ( pPlayer->GetTeamNumber() == TEAM_SURVIVOR )
				{
					int character = pPlayer->GetCharacter();

					if ( character >= 0 && character < NUM_SURVIVOR_CHARACTERS )
					{
						bLocalPlayer[(int)character] = true;
					}
				}
			}
		}
		else
		{
			C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( m_iSplitScreenInputPlayer );
			if ( pPlayer && pPlayer->GetTeamNumber() == TEAM_SURVIVOR )
			{
				int character = pPlayer->GetCharacter();

				if ( character >= 0 && character < NUM_SURVIVOR_CHARACTERS )
				{
					bLocalPlayer[character] = true;
				}
			}
		}	
	}	

	int iMaxCompletion = TerrorGameRules()->GetVersusMaxCompletionScore();
	int iMaxCompletionPerSurvivor = iMaxCompletion >> 2;

	for ( i=0; i<NUM_SURVIVOR_CHARACTERS; i++ )
	{
		int barY = m_iBarY + i * ( m_iBarH + m_iBarGap );

		vgui::surface()->DrawSetColor( m_barBGColor );

		vgui::surface()->DrawFilledRect( 
			m_iBarX,
			barY,
			m_iBarX + m_iBarW,
			barY + m_iBarH );

		vgui::surface()->DrawSetColor( ( bLocalPlayer[i] ) ? m_barLocalPlayerColor : m_barColor );

		float flCompletion = (float)m_CompletionData[i].iCompletion / (float)iMaxCompletionPerSurvivor;
		int barWide = MAX( 2, ( flCompletion * m_iBarW ) );

		// progress bar fill
		vgui::surface()->DrawFilledRect( 
			m_iBarX,
			barY,
			m_iBarX + barWide,
			barY + m_iBarH );
	}

	// any dead survivors
	int iHalfSkull = m_iSkullSize >> 1;

	for ( i=0;i<NUM_SURVIVOR_CHARACTERS;i++ )
	{
		if ( m_CompletionData[i].iDeathDistance >= 0 )
		{
			int barY = m_iBarY + i * ( m_iBarH + m_iBarGap );

			float flPercent = (float)m_CompletionData[i].iDeathDistance / (float)iMaxCompletionPerSurvivor;
			int xSkull = m_iBarX + ( m_iBarW * flPercent );
			m_pSkullIcon->DrawSelf( xSkull - iHalfSkull, barY + m_iSkullYPos, m_iSkullSize, m_iSkullSize, Color(255,255,255,255) );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeLevelProgressBar::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	CEG_PROTECT_VIRTUAL( CVersusModeLevelProgressBar_ApplySchemeSettings );

	BaseClass::ApplySchemeSettings( pScheme );

	m_pSkullIcon = HudIcons().GetIcon( "icon_skull" );
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeLevelProgressBar::ApplySettings( KeyValues *inResourceData )
{
	CEG_PROTECT_VIRTUAL( CVersusModeLevelProgressBar_ApplySettings );

	Panel::ApplySettings( inResourceData );

	m_pSkullIcon = HudIcons().GetIcon( "icon_skull" );
}


DECLARE_BUILD_FACTORY( CVersusModeEmbeddedScoreboard );

//--------------------------------------------------------------------------------------------------------
CVersusModeEmbeddedScoreboard::CVersusModeEmbeddedScoreboard( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	vgui::ivgui()->AddTickSignal( GetVPanel(), VSSB_BASE_TICKRATE );

	m_iSplitScreenInputPlayer = -1;

	m_pProgressBar = new CVersusModeLevelProgressBar( this, "CompletionProgressBar" );
}

//--------------------------------------------------------------------------------------------------------
CVersusModeEmbeddedScoreboard::~CVersusModeEmbeddedScoreboard()
{
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeEmbeddedScoreboard::SetSplitScreenPlayer( int iSplitScreenInputPlayer )
{
	m_iSplitScreenInputPlayer = iSplitScreenInputPlayer;

	if ( m_pProgressBar )
	{
		m_pProgressBar->SetSplitScreenPlayer( m_iSplitScreenInputPlayer );
	}
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeEmbeddedScoreboard::ApplySchemeSettings(IScheme *pScheme)
{
	LoadControlSettings("Resource/UI/VersusModeEmbeddedScoreboard.res" );

	BaseClass::ApplySchemeSettings(pScheme);

	// No background
	SetPaintBackgroundType( 0 );
	SetPaintBackgroundEnabled( false );

	Update();
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeEmbeddedScoreboard::OnTick( void )
{
	// do we need to tick?
	if ( !IsVisible() || (GetParent() && !GetParent()->IsVisible()) )
		return;

	Update();
}

//--------------------------------------------------------------------------------------------------------
void CVersusModeEmbeddedScoreboard::Update( void )
{
	InitSplitscreenScoreboardIcons( this );
	
	int iLocalTeam = 0;
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( m_iSplitScreenInputPlayer );
	if ( !localPlayer )
		return;

	iLocalTeam = localPlayer->GetVersusTeam();

	// Spectators don't fit into the Your/Enemy team paradigm. For now, they just see it from one team's perspective.
	if ( iLocalTeam == 0 )
	{
		iLocalTeam = 1;
	}

	if ( iLocalTeam <= 0 || iLocalTeam > 2 )
		return;

	m_iLocalTeamScore = TerrorGameRules()->GetTeamScore( iLocalTeam, true );
	int iEnemyTeam = (iLocalTeam == 1) ? 2 : 1;
	m_iEnemyTeamScore = TerrorGameRules()->GetTeamScore( iEnemyTeam, true );

	int iCompletionSum = TerrorGameRules()->GetTotalCompletionScore();

	if ( TerrorGameRules() && TerrorGameRules()->IsCurrentRoundActive() )
	{
		if ( localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
		{
			m_iLocalTeamScore += iCompletionSum;
		}
		else
		{
			m_iEnemyTeamScore += iCompletionSum;
		}
	}
	
	UpdateScoreLabels( m_iLocalTeamScore, m_iEnemyTeamScore );

	SetDialogVariable( "completion", VarArgs( "%d / %d", iCompletionSum, TerrorGameRules()->GetVersusMaxCompletionScore() ) );

	vgui::Label *pCompletionLabel = dynamic_cast< vgui::Label * > ( FindChildByName( "CompletionLabel" ) );
	if ( pCompletionLabel )
	{
		KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );

		KeyValues *pMissionInfo = NULL;
		g_pMatchExtL4D->GetMapInfo( pGameSettings, &pMissionInfo );

		if ( pMissionInfo )
		{
			const char *pszMissionTitle = pMissionInfo->GetString( "DisplayTitle" );

			if ( pszMissionTitle )
			{
				wchar_t *wcMission = g_pVGuiLocalize->Find( pszMissionTitle );
				pCompletionLabel->SetText( wcMission );
			}
		}		
	}
}	

//--------------------------------------------------------------------------------------------------------
void CVersusModeEmbeddedScoreboard::UpdateScoreLabels( int iLocalTeamScore, int iEnemyTeamScore )
{
	SetDialogVariable( "YourSurvivor", iLocalTeamScore );
	SetDialogVariable( "EnemySurvivor", iEnemyTeamScore );
}


//--------------------------------------------------------------------------------------------------------
CFullscreenVersusModeResults::CFullscreenVersusModeResults( IViewPort *pViewPort ) : CTerrorViewportPanel( pViewPort, PANEL_FULLSCREEN_VS_RESULTS )
{
}


//--------------------------------------------------------------------------------------------------------
CFullscreenVersusModeResults::~CFullscreenVersusModeResults()
{
}


//--------------------------------------------------------------------------------------------------------
void CFullscreenVersusModeResults::ApplySchemeSettings(IScheme *pScheme)
{
	KeyValues *pConditions = NULL;
	if ( engine->IsSplitScreenActive() )
	{
		pConditions = new KeyValues( "conditions" );
		if ( pConditions )
		{
			AddSubKeyNamed( pConditions, "if_split_screen_active" );

			ConVarRef ss_verticalsplit( "ss_verticalsplit" );
			if ( ss_verticalsplit.IsValid() && ss_verticalsplit.GetBool() )
			{
				AddSubKeyNamed( pConditions, "if_split_screen_vertical" );
			}
		}
	}
	LoadControlSettings("Resource/UI/FullscreenVersusModeResults.res", 0, 0, pConditions );
	if ( pConditions )
	{
		pConditions->deleteThis();
	}

	BaseClass::ApplySchemeSettings(pScheme);
}

//--------------------------------------------------------------------------------------------------------
void CFullscreenVersusModeResults::ShowPanel( bool bShow )
{
	// m_pScorePanel can be garbage if we're asked to show the scoreboard before we have a chance to apply scheme settings
	// after changing resolutions. Grab it again.

	CVersusModeResults *pResultsPanel = dynamic_cast<CVersusModeResults*>( FindChildByName("VersusModeResults") );

	if ( bShow && pResultsPanel )
	{
		// Force an update before we're drawn
		pResultsPanel->InvalidateLayout( false, true );
		pResultsPanel->SetVisible( true );
	}

	BaseClass::ShowPanel( bShow );
}

//--------------------------------------------------------------------------------------------------------
#ifdef _DEBUG
CON_COMMAND( test_vs, "Toggles the versus scoreboard for testing" )
{
	static bool bTest = false;
	bTest = !bTest;

	CFullscreenVersusModeScoreboard *pResults = dynamic_cast<CFullscreenVersusModeScoreboard *>( GetFullscreenViewPortInterface()->FindPanelByName( PANEL_FULLSCREEN_VS_SCORES ) );
	if ( pResults )
	{
		pResults->ShowPanel( bTest );
		if ( bTest )
		{
			KeyValues *pScores = new KeyValues( "scores" );
			if ( pScores )
			{
				pScores->SetInt( "t1", 1234 );
				pScores->SetInt( "t2", 1234 );

				pScores->SetInt( "c1", 0 );
				pScores->SetInt( "c2", 0 );

				pScores->SetBool( "tiebreak", true );
			}

			pResults->SetData( pScores );

			if ( pScores )
			{
				pScores->deleteThis();
			}
		}
	}
}

CON_COMMAND( test_vs_results, "Toggles the versus results for testing" )
{
	static bool bTest = false;
	bTest = !bTest;
	GetViewPortInterface()->ShowPanel( PANEL_FULLSCREEN_VS_RESULTS, bTest );
}
#endif

//--------------------------------------------------------------------------------------------------------
CVsModeShutdown::CVsModeShutdown( IViewPort *pViewPort ) : CTerrorViewportPanel( NULL, PANEL_VS_SHUTTING_DOWN )
{
	vgui::Panel *pParent = GetFullscreenClientMode()->GetViewport();
	SetParent( pParent );
}


//--------------------------------------------------------------------------------------------------------
CVsModeShutdown::~CVsModeShutdown()
{
}


//--------------------------------------------------------------------------------------------------------
void CVsModeShutdown::ApplySchemeSettings(IScheme *pScheme)
{
	KeyValues *pConditions = NULL;
	if ( engine->IsSplitScreenActive() )
	{
		pConditions = new KeyValues( "conditions" );
		if ( pConditions )
		{
			AddSubKeyNamed( pConditions, "if_split_screen_active" );

			ConVarRef ss_verticalsplit( "ss_verticalsplit" );
			if ( ss_verticalsplit.IsValid() && ss_verticalsplit.GetBool() )
			{
				AddSubKeyNamed( pConditions, "if_split_screen_vertical" );
			}
		}
	}
	LoadControlSettings("Resource/UI/VsModeShutdown.res", 0, 0, pConditions );
	if ( pConditions )
	{
		pConditions->deleteThis();
	}

	BaseClass::ApplySchemeSettings(pScheme);
}

//--------------------------------------------------------------------------------------------------------
#ifdef _DEBUG
CON_COMMAND( test_vs_shutdown, "Toggles the versus shutdown for testing" )
{
	static bool bTest = false;
	bTest = !bTest;
	GetViewPortInterface()->ShowPanel( PANEL_VS_SHUTTING_DOWN, bTest );
}
#endif
