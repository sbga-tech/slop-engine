//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef TAKEOVER_MENUS_H
#define TAKEOVER_MENUS_H
#ifdef _WIN32
#pragma once
#endif

#include "terrorviewportpanel.h"
#include <vgui_controls/button.h>

#include <vgui/keycode.h>
#include <utlvector.h>

#include "terrorpanels.h"
#include "terrorshared.h"
#include "keybindinglistener.h"
#include "bindpanel.h"


//--------------------------------------------------------------------------------------------------------
class CTakeoverBar : public CTerrorViewportPanel, public IKeyBindingListener
{
private:
	DECLARE_CLASS_SIMPLE( CTakeoverBar, CTerrorViewportPanel );

public:
	CTakeoverBar( IViewPort *pViewPort );
	virtual ~CTakeoverBar();

	virtual void SetData( KeyValues *data );
	virtual void Update( void );
	virtual bool NeedsUpdate( void );
	virtual bool HasInputElements( void ) { return false; }
	virtual void ShowPanel( bool bShow );
	virtual bool IsVisible( void );
	virtual void PerformLayout( void );
	virtual void OnCommand( const char *command );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	// IKeyBindingListener
	virtual void OnKeyBindingChanged( int nSplitScreenSlot, ButtonCode_t buttonCode, char const *pchKeyName, char const *pchNewBinding );

	void ForceRecalcBinding( void );

private:
	CountdownTimer m_openMenuTimer;
	SurvivorCharacterType m_survivorCharacter;
	C_TerrorPlayer *m_pLastSpectatedPlayer;

	CBindPanel	*m_pFireBind;
	vgui::Label *m_pFireMessage;

	CPanelAnimationVarAliasType( int, m_iPadding, "padding", "4", "proportional_int" );
};


#endif // TAKEOVER_MENUS_H
