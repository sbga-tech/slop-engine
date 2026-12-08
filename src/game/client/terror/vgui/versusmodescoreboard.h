//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef VERSUS_MODE_SCOREBOARD_H
#define VERSUS_MODE_SCOREBOARD_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/editablepanel.h>
#include "terrorshared.h"
#include "clientterrorplayer.h"
#include "transitioningplayer.h"
#include "terrorviewportpanel.h"

// Score anim states
enum
{
	SCOREANIM_DISTANCE = 1,
	SCOREANIM_DISTANCE_ADDSCORE,
	SCOREANIM_SURVIVALBONUS,
	SCOREANIM_SURVIVALBONUS_ADDSCORE,
	SCOREANIM_DEFIBPENALTY,
	SCOREANIM_DEFIBPENALTY_ADDSCORE,
	SCOREANIM_TIEBREAK_INITIAL_DELAY,
	SCOREANIM_TIEBREAK,
	SCOREANIM_TIEBREAK_ADDSCORE,
	SCOREANIM_TIEBREAK_ADDBONUS,
	SCOREANIM_TIEBREAK_DONE,

	SCOREANIM_FINISHED,
};


typedef struct  
{
	int iCompletion;
	int iDeathDistance;
} player_completion_t;

class CVersusModeLevelProgressBar : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CVersusModeLevelProgressBar, vgui::EditablePanel );

public:
	CVersusModeLevelProgressBar( vgui::Panel *parent, const char *panelName );
	virtual ~CVersusModeLevelProgressBar() {}

	virtual void PaintBackground( void );
	virtual void ApplySettings( KeyValues *inResourceData );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void SetData( player_completion_t *pCompletionData, bool bHighlightLocalPlayer );

	void SetSplitScreenPlayer( int iSplitScreenInputPlayer ) { m_iSplitScreenInputPlayer = iSplitScreenInputPlayer; }

private:

	int m_iSplitScreenInputPlayer;

	CHudTexture *m_pSkullIcon;

	CPanelAnimationVarAliasType( int, m_iBarX, "bar_x", "0", "proportional_int"	);
	CPanelAnimationVarAliasType( int, m_iBarY, "bar_y", "0", "proportional_int"	);
	CPanelAnimationVarAliasType( int, m_iBarW, "bar_w", "0", "proportional_int"	);
	CPanelAnimationVarAliasType( int, m_iBarH, "bar_h", "0", "proportional_int"	);
	CPanelAnimationVarAliasType( int, m_iBarGap, "bar_gap", "0", "proportional_int"	);
	CPanelAnimationVarAliasType( int, m_iSkullSize, "skull_size", "0", "proportional_int"	);
	CPanelAnimationVarAliasType( int, m_iSkullYPos, "skull_y", "0", "proportional_int"	);

	CPanelAnimationVar( Color, m_barColor, "bar_color", "White" );
	CPanelAnimationVar( Color, m_barLocalPlayerColor, "bar_localplayer_color", "White" );
	CPanelAnimationVar( Color, m_barBGColor, "bar_bgcolor", "White" );

	player_completion_t m_CompletionData[NUM_SURVIVOR_CHARACTERS];
	bool m_bUsingCustomData;		// we will be provided with data for the progress of each character over time
	bool m_bHighlightLocalPlayer;
};

class CVersusScoreState
{
public:
	CVersusScoreState()	{ Init(); }

	void Init( void )
	{
		for ( int i=0;i<NUM_SURVIVOR_CHARACTERS; i++ )
		{
			survivorProgress[i].iCompletion = -1;
			survivorProgress[i].iDeathDistance = -2;
		}
		iCompletionScore = -1;
		iSurvivalBonus = -1;
		iDefibPenalty = -1;
		iChapterScore_Survivors = -1;
		iChapterScore_Infected = -1;
		iCampaignScore_Survivors = -1;
		iCampaignScore_Infected = -1;

		iInfectedTeamCompletionBonus = -1;
		iInfectedTeamSurvivalBonus = -1;
		iInfectedTeamDefibPenalty = -1;

		iTieBreakYourScore = -1;
		iTieBreakEnemyScore = -1;

		iTieBreakYourScoreWins = -1;
		iTieBreakEnemyScoreWins = -1;
	}

	player_completion_t survivorProgress[NUM_SURVIVOR_CHARACTERS];
	int iCompletionScore;

	int iSurvivalBonus;
	int iDefibPenalty;

	int iChapterScore_Survivors;
	int iChapterScore_Infected;

	int iCampaignScore_Survivors;
	int iCampaignScore_Infected;

	int iInfectedTeamCompletionBonus;
	int iInfectedTeamSurvivalBonus;
	int iInfectedTeamDefibPenalty;

	int iTieBreakYourScore;
	int iTieBreakEnemyScore;

	int iTieBreakYourScoreWins;
	int iTieBreakEnemyScoreWins;
};

//--------------------------------------------------------------------------------------------------------
// Versus mode scoreboard that can be embedded in any panel
class CVersusModeScoreboard : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CVersusModeScoreboard, vgui::EditablePanel );
public:
	CVersusModeScoreboard( vgui::Panel *parent, const char *panelName );
	virtual ~CVersusModeScoreboard();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnTick( void );

	void		 SetSplitScreenPlayer( int iSplitScreenInputPlayer ) { m_iSplitScreenInputPlayer = iSplitScreenInputPlayer; }

	void		 StartScoreAnimation( void );
	void		 UpdateScoreLabels( void );
	void		 UpdateScoreAnim( void );

	virtual void SetData( KeyValues *data );

private:
	vgui::EditablePanel *m_pSurvivorScorePanel;
	vgui::EditablePanel *m_pInfectedScorePanel;

	vgui::EditablePanel *m_pLeftScorePanel;
	vgui::EditablePanel *m_pRightScorePanel;

	vgui::EditablePanel *m_pTieBreakerPanel;
	vgui::Label	*m_pTieBreak_YourScore;
	vgui::Label	*m_pTieBreak_EnemyScore;

	vgui::Label	*m_pYourCampaignScoreLabel;
	vgui::Label	*m_pEnemyCampaignScoreLabel;

	vgui::Label	*m_pSurvivorCampaignScoreLabel;
	vgui::Label	*m_pInfectedCampaignScoreLabel;

	CVersusModeLevelProgressBar *m_pProgressBar;

	// point categories
	int				m_iSplitScreenInputPlayer;

	int 			m_iSurvivorCampaignScore;
	int 			m_iInfectedCampaignScore;

	int 			m_iSurvivorChapterScore;
	int 			m_iInfectedChapterScore;

	int				m_iScoreAnimState;
	float			m_flChangeScoreAnimAt;
	int				m_iCurrentScoreTarget;
	float			m_flAnimStartedAt;
	int				m_iAnimScoreStartedAt;
	int				m_iMultipliesToAnim;
	bool			m_bSingleMultiply;
	int				m_iPrevAnimMult;
	float			m_flSoundChingAt;

	bool			m_bInSecondHalfOfRound;
	bool			m_bAnimatingInfectedScore;
	bool			m_bShowTieBreak;
	bool			m_bLocalPlayerIsSurvivor;
	int				m_iTieBreakYourScore;
	int				m_iTieBreakEnemyScore;

	CVersusScoreState	m_ScoreState;
	CVersusScoreState	m_PreviousScoreState;
};

class CVersusModeResults : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CVersusModeResults, vgui::EditablePanel );

public:
	CVersusModeResults( vgui::Panel *parent, const char *panelName );
	virtual ~CVersusModeResults();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void		 SetupForTransitionStats( void );
	void		 Update( void );
	void		 UpdateScoreLabels( int iLocalTeamScore, int iEnemyTeamScore );

private:
	vgui::Panel		*m_pYourBGHighlight;
	vgui::Panel		*m_pEnemyBGHighlight;

	// point categories
	int	m_iSplitScreenInputPlayer;

	int	m_iLocalTeamScore;
	int	m_iEnemyTeamScore;

	bool m_bGameOver;
};

class CVersusModeEmbeddedScoreboard : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CVersusModeEmbeddedScoreboard, vgui::EditablePanel );

public:
	CVersusModeEmbeddedScoreboard( vgui::Panel *parent, const char *panelName );
	virtual ~CVersusModeEmbeddedScoreboard();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnTick( void );
	void		 SetupForTransitionStats( void );
	void		 Update( void );
	void		 UpdateScoreLabels( int iLocalTeamScore, int iEnemyTeamScore );

	void		 SetSplitScreenPlayer( int iSplitScreenInputPlayer );

private:
	int				m_iLocalTeamScore;
	int				m_iEnemyTeamScore;
	int				m_iSplitScreenInputPlayer;

	CVersusModeLevelProgressBar *m_pProgressBar;
};

//--------------------------------------------------------------------------------------------------------
// Fullscreen wrapper panels

class CFullscreenVersusModeScoreboard : public CTerrorViewportPanel
{
	DECLARE_CLASS_SIMPLE( CFullscreenVersusModeScoreboard, CTerrorViewportPanel );
public:
	CFullscreenVersusModeScoreboard( IViewPort *pViewPort );
	virtual ~CFullscreenVersusModeScoreboard();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual bool HasInputElements( void ) { return false; }
	virtual void ShowPanel( bool bShow );
	virtual void SetData( KeyValues *data );

private:
	CVersusModeScoreboard	*m_pScorePanel;
};

class CFullscreenVersusModeResults : public CTerrorViewportPanel
{
	DECLARE_CLASS_SIMPLE( CFullscreenVersusModeResults, CTerrorViewportPanel );
public:
	CFullscreenVersusModeResults( IViewPort *pViewPort );
	virtual ~CFullscreenVersusModeResults();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual bool HasInputElements( void ) { return false; }
	virtual void ShowPanel( bool bShow );

private:
	CVersusModeResults		*m_pResultsPanel;
};

//--------------------------------------------------------------------------------------------------------
// Versus mode Shutdown panel.
// Explains why a server needs to shut down when the last survivor leaves.
class CVsModeShutdown : public CTerrorViewportPanel
{
	DECLARE_CLASS_SIMPLE( CVsModeShutdown, CTerrorViewportPanel );
public:
	CVsModeShutdown( IViewPort *pViewPort );
	virtual ~CVsModeShutdown();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual bool HasInputElements( void ) { return false; }
};

#endif // VERSUS_MODE_SCOREBOARD_H
