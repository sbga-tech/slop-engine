//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_CONTROLLEROPTIONSSTICKS_H__
#define __L4D360UI_CONTROLLEROPTIONSSTICKS_H__

#include "l4d360ui.h"
#include "vflyoutmenu.h"

namespace L4D360UI {

class SliderControl;
class DropDownMenu;

class ControllerOptionsSticks : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( ControllerOptionsSticks, CL4DFrame );

public:
	ControllerOptionsSticks(vgui::Panel *parent, const char *panelName);
	~ControllerOptionsSticks();

	virtual void PaintBackground();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	void Activate();
	void OnThink();

	void OnCommand(const char *command);
	virtual void OnKeyCodePressed(vgui::KeyCode code);

	Panel* NavigateBack();

	void UpdateFooter();
	void UpdateHelpText();
	void UpdateButtonNames();

	MESSAGE_FUNC_HANDLE( OnHybridButtonNavigatedTo, "OnHybridButtonNavigatedTo", button );

private:
	int m_iActiveUserSlot;
	bool m_bActivateOnFirstThink;
};

};

#endif // __L4D360UI_CONTROLLEROPTIONSSTICKS_H__
