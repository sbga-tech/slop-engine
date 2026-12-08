// TransitionStats.h
// The stats screen shown at checkpoints
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#ifndef TRANSITION_STATS_H
#define TRANSITION_STATS_H

#ifdef _WIN32
#pragma once
#endif

#include <game/client/iviewport.h>
#include <vgui_controls/frame.h>
#include <vgui_controls/label.h>
#include <vgui_controls/button.h>
#include "gameeventlistener.h"
#include "award.h"
#include "survivorstatspanel.h"
#include "terrorshared.h"
#include "versusmodescoreboard.h"
#include "terrorviewportpanel.h"
#include <vgui_controls/phandle.h>

class CTipPanel;

//--------------------------------------------------------------------------------------------------------
class CTransitionStatsPanel : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CTransitionStatsPanel, CTerrorViewportPanel );

public:
	CTransitionStatsPanel( IViewPort *pViewPort );
	~CTransitionStatsPanel();

	void InitStats( void );
	bool IsActive( void );
	void ShowNextHighlight( void );

	bool UpdateProgressBar( float progress, const char *statusText );

	virtual void OnThink( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual void PerformLayout( void );
	virtual void PaintBackground( void );
	void ShowFreezeFrame( bool show );

	virtual void ShowPanel( bool bShow );

	virtual bool HasInputElements( void ) { return false; }

	virtual void SetData( KeyValues *data );

private:
	MESSAGE_FUNC( OnDisconnectFromGame, "DisconnectedFromGame" );
	MESSAGE_FUNC( OnLoadedIntoGame, "LoadedIntoGame" );
	MESSAGE_FUNC( OnHideAsLoadingPanel, "HideAsLoadingPanel" );

	void UpdateMaps( void );

	void DisablePostProcessing( bool bDisable );

	CMaterialReference m_pFreezeFrame;

	float m_flHideTime;
	bool m_paintingFreezeFrame;
	bool m_bPostProcessingDisabled;

	vgui::ImagePanel			 *m_pLoadingAnim;
	vgui::Label					 *m_pLoadingText;
	CTipPanel					 *m_pTipPanel;
	CSurvivorHighlightStatsPanel *m_survivorHighlightPanel;
	SurvivorStatsPanel			 *m_survivorPanels[NUM_SURVIVOR_CHARACTERS];
	CVersusModeResults			 *m_pVersusResults;
	bool						 m_bUpdatedVersusStats;
	bool						 m_bActive;

	int		m_iOriginalStatY;
	CPanelAnimationVarAliasType( float, m_iStatPanelYInVersusMode, "statpanel_y_in_vsmode", "160", "proportional_float" );

	vgui::HPanel m_hOldParent;
};

CTransitionStatsPanel *TransitionStatsPanel();

#endif // TRANSITION_STATS_H