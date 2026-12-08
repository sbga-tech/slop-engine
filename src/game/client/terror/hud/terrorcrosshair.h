//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef TERROR_CROSSHAIR_H
#define TERROR_CROSSHAIR_H
#ifdef _WIN32
#pragma once
#endif

#include "hud_crosshair.h"

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudTerrorCrosshair : public CHudCrosshair
{
	DECLARE_CLASS_SIMPLE( CHudTerrorCrosshair, CHudCrosshair );
public:
	CHudTerrorCrosshair( const char *pElementName );
	virtual ~CHudTerrorCrosshair();

	virtual bool	ShouldDraw( void );

	enum CrosshairModeType
	{
		L4D_CROSSHAIR_NONE,
		L4D_CROSSHAIR_DEFAULT,
		L4D_CROSSHAIR_ZOMBIE,
		L4D_CROSSHAIR_ITEM,
		L4D_CROSSHAIR_SURVIVOR
	};
	void SetCrosshairMode( CrosshairModeType crosshairMode );

protected:
	virtual void	ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void	OnPaint( int x, int y, int wide, int tall );

private:
	CHudTexture		*m_pZombieCrosshair;
	CHudTexture		*m_pItemCrosshair;

	vgui::CircularProgressBar	*m_abilityProgress;
	CPanelAnimationVar( int, m_abilitySize, "ability_size", "0" );
	CPanelAnimationVar( Color, m_abilitySurpressed, "ability_surpressed_color", "127 127 127 255" );
	CPanelAnimationVar( Color, m_abilityCharging, "ability_charging_color", "127 127 127 255" );
	CPanelAnimationVar( Color, m_abilityReady, "ability_ready_color", "255 255 255 255" );
	CPanelAnimationVar( Color, m_abilityShouldAttack, "ability_attack_color", "255 0 0 255" );
	CPanelAnimationVar( Color, m_abilityShouldAttack_ColorBlind, "ability_attack_color_colorblind", "12 206 206 255" );
};

CHudTerrorCrosshair *GetHudCrosshair( void );

#endif // TERROR_CROSSHAIR_H
