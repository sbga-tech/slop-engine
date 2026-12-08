// TeamDisplayPlayer.h
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#ifndef TEAM_DISPLAY_PLAYER_H
#define TEAM_DISPLAY_PLAYER_H

#include "clientterrorplayer.h"
#include "iclientmode.h"
#include "hudelement.h"
#include <vgui_controls/panel.h>
#include "healthpanel.h"
#include "itemdisplay.h"
#include "iconpanel.h"

class CHudTeamDisplay;

//--------------------------------------------------------------------------------------------------------
class TeamDisplayPlayer : public CHudElement, public vgui::EditablePanel
{
public:
	struct ControlState_t
	{
		ControlState_t() : m_bDirty( true )
		{
			m_playerName[ 0 ] = 0;
		}

		bool	m_bDirty;

		bool	m_bAlive;
		wchar_t m_playerName[ MAX_PLAYER_NAME_LENGTH ];
		bool	m_bShowHealthNumber;
		int		m_nTotalHealth;

		CSWeaponID m_weaponInPillsSlot;
		CSWeaponID m_weaponInFirstAidSlot;
		CSWeaponID m_weaponInGrenadeSlot;

		char	m_szStatus[128];

		bool	m_bDucking;

		bool	m_bIncapacitated;
	};

	DECLARE_CLASS_SIMPLE( TeamDisplayPlayer, vgui::EditablePanel );

	virtual void Paint();

	TeamDisplayPlayer( vgui::Panel *parent, const char *panelName, bool isLocalPlayer );
	virtual ~TeamDisplayPlayer();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual const char *GetResourceFilename( void ) const;

	void OnAwardEarned( AwardType type, CBaseEntity *subject = NULL );
	void OnTeamworkEvent();
	void UpdateData( void );
	bool IsValid( void ) const;

	bool IsAlive( void ) const;
	int GetPlayerIndex( void ) const;
	void SetPlayerIndex( int index );
	int GetHealth( void ) const;
	int GetHealthBuffer( void ) const;
	int GetMaxHealth( void ) const;
	int GetAlpha( void ) const;
	bool IsIncapacitated( void ) const;
	bool IsGoingToDie( void ) const;
	SurvivorCharacterType GetCharacter( void ) const;

	void SetPlayerData( int iTeam, int iPlayerIndex );

	void Update( void );

	struct AwardDisplay
	{
		AwardType m_type;
		int m_count;
	};

	int GetCurrentItemMask( void );

	void SetBackground( int iBackground );

	virtual vgui::Panel *CreateControlByName( const char *controlName );

private:
	void UpdateDisplay( void );
	void UpdateImagePanel( vgui::ImagePanel *panel, const char *newImageName, int alpha, bool visible );

	struct HudTexture {
		int			id;
		const char *filename;
	};

	void Reset( void );
	void UpdateAlpha( void );

	const char *GetIncapacitatedImage( void ) const;

	CountdownTimer m_teamworkEventDisplayTimer;

	ControlState_t	 m_Cached;

	int m_playerIndex;
	bool m_isLocalPlayer;
	wchar_t m_playerName[MAX_PLAYER_NAME_LENGTH];
	int m_maxHealth;
	int m_health;
	int m_healthBuffer;
	bool m_isIncapacitated;
	bool m_isAlive;
	bool m_isGoingToDie;
	bool m_isWaitingForRescue;
	int m_alpha;
	CSWeaponID m_weaponInPillsSlot;
	CSWeaponID m_weaponInFirstAidSlot;
	CSWeaponID m_weaponInGrenadeSlot;

	int m_team;
	union {
		SurvivorCharacterType m_character;
		ZombieClassType m_class;
	};

	void UpdateHealth( int health, int healthBuffer );
	RealTimeIntervalTimer m_unhurtTimer;

	vgui::ImagePanel *m_backgroundPanel;

	vgui::ImagePanel *m_headPanel;
	vgui::ImagePanel *m_incapacitatedPanel;
	vgui::ImagePanel *m_deadPanel;

	HealthPanel *m_playerHealthPanel;
	vgui::Label *m_healthIconPanel;
	vgui::Label *m_healthNumberLabel;

	Color m_clrPlayerNameAlive;
	Color m_clrPlayerNameDead;
	vgui::Label *m_playerNameLabel;
	int m_iOriginalPlayerNameLabelSize;

	vgui::Panel *m_voicePanel;

	int m_iLastItemMask;

	vgui::HFont m_hOriginalPlayerNameFont;
	CPanelAnimationVar( vgui::HFont, m_hPlayerNameFontSmall, "player_name_font_small", "PlayerDisplayNameSmall" );

	int m_iBackground;	// which background image to use

	vgui::Panel *m_healthPanelIncapBounds;
	int m_iHealthOriginalX;
	int m_iHealthOriginalY;
	int m_iHealthOriginalWide;
	int m_iHealthOriginalTall;

	CIconPanel *m_pPillsSlotIcon;
	CIconPanel *m_pFirstAidSlotIcon;
	CIconPanel *m_pGrenadeSlotIcon;
};

//--------------------------------------------------------------------------------------------------------
class CTeammateVoicePanel : public vgui::Panel
{
public:
	DECLARE_CLASS_SIMPLE( CTeammateVoicePanel, vgui::Panel );

	CTeammateVoicePanel( Panel *parent );

	virtual void Paint( void );
	virtual void ApplySettings( KeyValues *inResourceData );

private:
	CHudTexture *m_pVoiceIcon;
	Color	m_clrIcon;
};

extern int g_iTeamDisplayPlayerTick;
extern CUtlVector<TeamDisplayPlayer *> g_TeamDisplayPlayerPanels;

//--------------------------------------------------------------------------------------------------------
inline bool TeamDisplayPlayer::IsValid( void ) const
{
	return ( m_playerIndex > 0 && ( m_team == TEAM_SURVIVOR || m_team == TEAM_ZOMBIE ) );
}


//--------------------------------------------------------------------------------------------------------
inline bool TeamDisplayPlayer::IsAlive( void ) const
{
	return m_isAlive;
}


//--------------------------------------------------------------------------------------------------------
inline int TeamDisplayPlayer::GetPlayerIndex( void ) const
{
	return m_playerIndex;
}


//--------------------------------------------------------------------------------------------------------
inline SurvivorCharacterType TeamDisplayPlayer::GetCharacter( void ) const
{
	return m_character;
}


//--------------------------------------------------------------------------------------------------------
inline void TeamDisplayPlayer::SetPlayerIndex( int index )
{
	m_playerIndex = index;
	Reset();
}


//--------------------------------------------------------------------------------------------------------
inline int TeamDisplayPlayer::GetHealth( void ) const
{
	return m_health;
}


//--------------------------------------------------------------------------------------------------------
inline int TeamDisplayPlayer::GetHealthBuffer( void ) const
{
	return m_healthBuffer;
}


//--------------------------------------------------------------------------------------------------------
inline int TeamDisplayPlayer::GetMaxHealth( void ) const
{
	return m_maxHealth;
}


//--------------------------------------------------------------------------------------------------------
inline int TeamDisplayPlayer::GetAlpha( void ) const
{
	return m_alpha;
}



//--------------------------------------------------------------------------------------------------------
inline bool TeamDisplayPlayer::IsIncapacitated( void ) const
{
	return m_isIncapacitated;
}


//--------------------------------------------------------------------------------------------------------
inline bool TeamDisplayPlayer::IsGoingToDie( void ) const
{
	return m_isGoingToDie;
}

#endif // TEAM_DISPLAY_PLAYER_H
