// TeamDisplay.h
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#ifndef LOCAL_PLAYER_DISPLAY_H
#define LOCAL_PLAYER_DISPLAY_H

#include <vgui_controls/editablepanel.h>
#include <vgui_controls/imagepanel.h>
#include <vgui_controls/label.h>
#include "hud.h"
#include "hudelement.h"
#include "iclientmode.h"

#include "teamdisplayplayer.h"


//--------------------------------------------------------------------------------------------------------
class CHudLocalPlayerDisplay : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudLocalPlayerDisplay, vgui::EditablePanel );

	CHudLocalPlayerDisplay( const char *pElementName );
	virtual ~CHudLocalPlayerDisplay();

	virtual void LevelInit( void );
	virtual void Init( void );
	virtual bool ShouldDraw( void );
	virtual void Reset( void );
	virtual void FireGameEvent( IGameEvent *event );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	bool IsPlayerVisible( int entIndex ) const;

	MESSAGE_FUNC_PTR( OnPlayerPanelDeleted, "PlayerPanelDeleted", pDeletedPanel );

protected:
	MESSAGE_FUNC_INT_INT( OnScreenSizeChanged, "OnScreenSizeChanged", oldwide, oldtall );

private:

	void ResetLocalPlayer( void );

	friend class TeamDisplayPlayer;

	TeamDisplayPlayer *m_localPlayer;
};


#endif // LOCAL_PLAYER_DISPLAY_H
