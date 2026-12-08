#ifndef ZOMBIE_TEAM_DISPLAY_PLAYER_H
#define ZOMBIE_TEAM_DISPLAY_PLAYER_H
#pragma once

#include <vgui_controls/editablepanel.h>

namespace vgui
{
	class Label;
	class ImagePanel;
	class CircularProgressBar;
};
class CHudTexture;
class HealthPanel;

// an individual zombie player's entry in the CHudZombieTeamDisplay

class CHudZombieTeamDisplayPlayer : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudZombieTeamDisplayPlayer, vgui::EditablePanel );

public:
	CHudZombieTeamDisplayPlayer( vgui::Panel *parent, const char *pElementName );
	virtual ~CHudZombieTeamDisplayPlayer();

	virtual void Paint();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void Update();
	void SetPlayerIndex( int iEntIndex ) { m_iPlayerIndex = iEntIndex; }

	enum {
		ZT_HORIZONTAL = 1,
		ZT_HORIZONTAL_COMPACT,
		ZT_VERTICAL
	};
	
private:
	int m_iPlayerIndex;
	char m_szLastPlayerName[64];
	bool m_bAlive;
	int m_iLastRespawnTime;

	vgui::Label *m_pNameLabel;
	vgui::Label *m_pSpawnTimeLabel;
	CHudTexture	*m_pSkullIcon;
	vgui::Panel *m_pSkullIconPlacement;
	HealthPanel *m_playerHealthPanel;
	vgui::ImagePanel *m_pPlayerImage;
	vgui::Panel *m_voicePanel;
	Color m_SkullIconColor;
	vgui::ImagePanel *m_deadPanel;
	vgui::CircularProgressBar *m_progressBar;
};

#endif // ZOMBIE_TEAM_DISPLAY_PLAYER_H