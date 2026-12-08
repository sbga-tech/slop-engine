// Copyright (c) 2007 Turtle Rock Studios, Inc.

#ifndef CLIENTSCOREBOARDTERROR_H
#define CLIENTSCOREBOARDTERROR_H
#ifdef _WIN32
#pragma once
#endif

#include <clientscoreboarddialog.h>
#include "terrorshared.h"
#include "vgui_avatarimage.h"
#include "survivorstatspanel.h"
#include "infectedstatspanel.h"
#include "versusmodescoreboard.h"
#include "scavengemodescoreboard.h"

//--------------------------------------------------------------------------------------------------------
class CTerrorClientScoreBoardDialog : public CClientScoreBoardDialog
{
private:
	DECLARE_CLASS_SIMPLE(CTerrorClientScoreBoardDialog, CClientScoreBoardDialog);
	
public:
	CTerrorClientScoreBoardDialog(IViewPort *pViewPort);
	~CTerrorClientScoreBoardDialog();


	virtual void FireGameEvent( IGameEvent *gameEvent );
	virtual void Reset( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void ApplySettings( KeyValues *resourceData );
	virtual void Update( void );
	virtual void ReloadScheme( void );
	virtual void PaintBorder( void );
	virtual void ShowPanel( bool bShow );

#if defined ( _X360 )
	virtual int	HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );
#endif

	bool ShowAvatars( void ) const { return IsPC(); }

	typedef KeyValues * PlayerData;

private:
	void UpdateServerInfo( void );
	void UpdateSurvivorList( void );
	void UpdateInfectedList( void );
	void UpdateSpectatorList( void );
	void UpdateMaps( void );
	void UpdateMedals( void );
	bool ShouldShowAsSpectator( int iPlayerIndex );

#if defined ( _X360 )
	int GetSelectedPlayerIndex( void );
	void MoveSelection( bool bMoveDown );

	void UpdateControlLabels( void );

	bool CanKickPlayer( int iSelectedPlayer, int iLocalPlayer );
	void VoteKickSelectedPlayer( void );

	bool CanViewGamerCard( int iSelectedPlayer, int iLocalPlayer );
	void ShowGamerCardForSelectedPlayer( void );
	void UpdateControlsState( void );
#endif

	// rounded corners
	Color					 m_bgColor;
	Color					 m_borderColor;

	vgui::Label				*m_spectatorsLabel;
	CVersusModeEmbeddedScoreboard	*m_pVersusScoreboard;
	CScavengeModeEmbeddedScoreboard *m_pScavengeScoreboard;

	enum
	{ 
		MAX_ZOMBIE_PLAYERS = 5,
		NUM_SCOREBOARD_PLAYER_SLOTS = 9,
		FIRST_ZOMBIE_PLAYER_SLOT = 4
	};

	CUtlVector< PlayerData >	m_survivors;
	CUtlVector< PlayerData >	m_zombies;

	BasePlayerStatsPanel *m_playerPanels[NUM_SCOREBOARD_PLAYER_SLOTS];

	char m_hostname[128];

	// Sizes for Infected sectioned list panel
	CPanelAnimationVarAliasType( int, m_infectedAvatarSize, "infected_avatar_size", "32", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_infectedNameWidth, "infected_name_width", "32", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_infectedStatusWidth, "infected_status_width", "32", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_infectedScoreWidth, "infected_score_width", "32", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_infectedDeathWidth, "infected_death_width", "32", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_infectedPingWidth, "infected_ping_width", "32", "proportional_int" );

	// active player selection ( localplayer on PC, cursor on 360 )
	int m_iSelectedItem;
	int m_iSplitScreenInputPlayer;
};


#endif // CLIENTSCOREBOARDTERROR_H
