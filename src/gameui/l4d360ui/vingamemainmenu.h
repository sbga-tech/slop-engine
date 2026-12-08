//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_INGAMEMAINMENU_H__
#define __L4D360UI_INGAMEMAINMENU_H__

#include "l4d360ui.h"
#include "vflyoutmenu.h"

namespace L4D360UI {

class InGameMainMenu : public CL4DFrame, public FlyoutMenuListener
{
	DECLARE_CLASS_SIMPLE( InGameMainMenu, CL4DFrame );

public:
	InGameMainMenu( vgui::Panel *parent, const char *panelName );
	~InGameMainMenu();

	// Public methods
	void OnCommand(const char *command);

	// Overrides
	virtual void OnKeyCodePressed(vgui::KeyCode code);
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PaintBackground();
	virtual void OnOpen();
	virtual void OnClose();
	virtual void OnThink();
	virtual void PerformLayout();
	virtual void Unpause();

	//flyout menu listener
	virtual void OnNotifyChildFocus( vgui::Panel* child );
	virtual void OnFlyoutMenuClose( vgui::Panel* flyTo );
	virtual void OnFlyoutMenuCancelled();

	MESSAGE_FUNC( OnGameUIHidden, "GameUIHidden" );	// called when the GameUI is hidden

private:
	void SetFooterState();
};

}

#endif // __L4D360UI_INGAMEMAINMENU_H__
