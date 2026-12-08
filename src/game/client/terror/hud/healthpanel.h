// HealthPanel.h
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#ifndef HEALTH_PANEL_H
#define HEALTH_PANEL_H

#include <vgui_controls/editablepanel.h>
#include "terrorclient.h"


//--------------------------------------------------------------------------------------------------------
class HealthPanel : public vgui::EditablePanel
{
public:
	DECLARE_CLASS_SIMPLE( HealthPanel, vgui::EditablePanel );

	HealthPanel( vgui::Panel *parent, const char *panelName );

	void UpdateHealth( int health, int healthBuffer, int maxHealth, bool isGoingToDie, bool isIncapacitated, bool isLocalPlayer );
	Color GetCurrentHealthColor( void );

protected:
	virtual void Paint( void );
	virtual void ApplySettings( KeyValues *inResourceData );

private:
	void PaintHealthBar( int iMaterial, float flMinPercent, float flMaxPercent );

	void PaintHashedHealth( int x, int y, int wide, int tall, int health, int healthBuffer, float percent );
	bool PaintRectangle( int iMaterial, int x, int y, int wide, int tall, Color color, float percent );

	void SetTextureId( const char *filename, int &iMaterial ) const;
	int GetTextureId( const char *filename ) const;

	int GetBarMaterial( bool bTemporaryHealth );

	bool m_bDrawMaterialHealthBars;

	int m_healthBarsByLevel[NUM_HEALTH_LEVELS];
	int m_healthBarsByLevel_Ticks[NUM_HEALTH_LEVELS];
	int m_healthBarMonochrome;
	int m_healthBarMonochrome_Ticks;

	// old style, still used in scoreboard, for infected etc
	int m_healthBar;
	int m_healthBarBackground;
	int m_healthBarOutline;

	bool m_isLocalPlayer;
	bool m_isGoingToDie;
	bool m_isIncapacitated;
	int m_health;
	int m_healthBuffer;
	int m_maxHealth;
	float m_healthBufferDecayStartTime;

	CPanelAnimationVar( Color, m_monochromeColor, "monochrome_color", "0 0 0 0" );
	CPanelAnimationVarAliasType( int, m_inset, "inset", "2", "proportional_int" );
};


#endif // HEALTH_PANEL_H