// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef ABILITY_TIMER_H
#define ABILITY_TIMER_H

#ifdef _WIN32
#pragma once
#endif

#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include <vgui_controls/editablepanel.h>
#include "clientmode_csnormal.h"


//--------------------------------------------------------------------------------------------------------
class CHudAbilityTimer : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudAbilityTimer, vgui::EditablePanel );

public:
	CHudAbilityTimer( const char *pElementName );

	virtual bool ShouldDraw( void );
	virtual void Reset( void );
	virtual void Paint( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void Activate(const char *backgroundImageName, const char *foregroundImageName);
	void Deactivate();

private:
	bool m_isActive; // If we are being used and should draw

	vgui::ImagePanel *m_bgImagePanel;
	vgui::ImagePanel *m_abilityImagePanel;

	const char *m_bgImageName;
	const char *m_abilityImageName;

	vgui::CircularProgressBar *m_abilityProgress;
	CPanelAnimationVar( Color, m_abilitySurpressed, "ability_surpressed_color", "127 127 127 255" );
	CPanelAnimationVar( Color, m_abilityCharging, "ability_charging_color", "127 127 127 255" );
	CPanelAnimationVar( Color, m_abilityReady, "ability_ready_color", "255 255 255 255" );
};

#endif // ABILITY_TIMER_H