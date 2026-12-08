//-----------------------------------------------------------------------------
// Copyright 2005 Turtle Rock Studios, Inc.

#ifndef TERRORSPECTATORGUI_H
#define TERRORSPECTATORGUI_H
#ifdef _WIN32
#pragma once
#endif

#include "terrorviewportpanel.h"
#include "viewport_panel_names.h"
#include "survivorstatspanel.h"

//--------------------------------------------------------------------------------------------------------
class CTerrorSpectatorGUI : public CTerrorViewportPanel
{
private:
	DECLARE_CLASS_SIMPLE( CTerrorSpectatorGUI, CTerrorViewportPanel );

public:
	CTerrorSpectatorGUI( IViewPort *pViewPort );
	virtual ~CTerrorSpectatorGUI();

	virtual void Update( void );
	virtual bool NeedsUpdate( void );
	virtual bool HasInputElements( void ) { return false; }
	virtual void SetData( KeyValues *data );
	virtual void ShowPanel( bool bShow );
	virtual bool IsVisible( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

private:
	virtual void UpdatePlayerLabel( int specMode, C_BaseEntity *specTarget );
	void		ResetPlayerLabel( void );
	void		UpdateRescueLabel( void );

	vgui::Label *m_pPlayerLabel;
	int			m_lastSpecMode;
	EHANDLE		m_lastSpecTarget;
	int			m_lastSpecHealth;
	char		m_lastSpecName[MAX_PLAYER_NAME_LENGTH];
	Color		m_lastSpecColor;
	int			m_lastSpecTeam;
	KeyValues	*m_deathStats;

	IViewPortPanel *m_pScoreboard;
	bool m_bScoreboardVisible;
};


#endif // TERRORSPECTATORGUI_H
