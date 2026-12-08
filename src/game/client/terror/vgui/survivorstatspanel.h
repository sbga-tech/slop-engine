// SurvivorStatsPanel.h
// Copyright (c) 2008 Turtle Rock Studios, Inc.

#ifndef SURVIVOR_STATS_PANEL_H
#define SURVIVOR_STATS_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/editablepanel.h>
#include "vgui_avatarimage.h"
#include "itemdisplay.h"
#include "statcollection.h"

class HealthPanel;
class CIconPanel;

//--------------------------------------------------------------------------------------------------------
class CSurvivorHighlightStatsPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CSurvivorHighlightStatsPanel, vgui::EditablePanel );

public:
	CSurvivorHighlightStatsPanel( vgui::Panel *parent, const char *name );
	~CSurvivorHighlightStatsPanel();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void InitHighlights();
	void ShuffleAndResetHighlights(  bool bDontShowStatIfAllZero = true );

	void ShowNextHighlight();

	struct sHighlight
	{
		StatType type;
		int score;
	};
private:

	CStatCollection m_statCollection;
	const char *m_resourceFilename;
	CUtlVector<sHighlight> m_vecHighlight;
	int m_iHighlightCount;
	KeyValues *m_pResourceKV;

#if !defined( _X360 )
	CAvatarImagePanel *m_pAvatarImage[MAX_DISPLAYED_STAT_PLAYERS];
#endif

	vgui::Label *m_pPlayerNames[MAX_DISPLAYED_STAT_PLAYERS];
	vgui::Label *m_pPlayerNames_NoAvatar[MAX_DISPLAYED_STAT_PLAYERS];
};

class BasePlayerStatsPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( BasePlayerStatsPanel, vgui::EditablePanel );
public:
	BasePlayerStatsPanel( vgui::Panel *parent, const char *name ) : vgui::EditablePanel( parent, name ) {}

	virtual int GetPlayerIndex() = 0;
	virtual void Update( KeyValues *playerInfo ) = 0;
	virtual void SetSelected( bool bSelected ) = 0;
};

//--------------------------------------------------------------------------------------------------------
class SurvivorStatsPanel : public BasePlayerStatsPanel
{
	DECLARE_CLASS_SIMPLE( SurvivorStatsPanel, BasePlayerStatsPanel );
	CAvatarImagePanel *m_avatarPanel;

public:
	SurvivorStatsPanel( vgui::Panel *parent, const char *name, const char *resourceFilename );
	~SurvivorStatsPanel();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	//BasePlayerStatsPanel
	virtual int GetPlayerIndex( void ) { return m_iPlayerIndex; }
	virtual void Update( KeyValues *playerInfo );
	virtual void SetSelected( bool bSelected );
private:
	const char *m_resourceFilename;

	int					m_iPlayerIndex;
	vgui::Label			*m_pName;
	vgui::Label			*m_pNoAvatarName;
	vgui::Label			*m_pStatus;
	vgui::Label			*m_pNoAvatarStatus;
	vgui::Label			*m_pPing;
#if !defined( _X360 )
	vgui::Label			*m_pPingLabel;
#endif
	vgui::ImagePanel	*m_pHeadPanel;
	HealthPanel			*m_pHealthPanel;
	CIconPanel			*m_pVoiceIcon;
	vgui::Label			*m_pSurvivalRecordTime;
	CIconPanel			*m_pSurvivalRecordIcon;

	CItemDisplay		m_itemDisplay;

	CIconPanel *m_pPillsSlotIcon;
	CIconPanel *m_pFirstAidSlotIcon;
	CIconPanel *m_pGrenadeSlotIcon;
};


#endif // SURVIVOR_STATS_PANEL_H