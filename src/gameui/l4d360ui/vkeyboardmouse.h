//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_KEYBOARDMOUSE_H__
#define __L4D360UI_KEYBOARDMOUSE_H__


#include "l4d360ui.h"
#include "vflyoutmenu.h"


namespace L4D360UI {

class DropDownMenu;
class SliderControl;
class L4D360HybridButton;

class KeyboardMouse : public CL4DFrame, public FlyoutMenuListener
{
	DECLARE_CLASS_SIMPLE( KeyboardMouse, CL4DFrame );

public:
	KeyboardMouse(vgui::Panel *parent, const char *panelName);
	~KeyboardMouse();

	//FloutMenuListener
	virtual void OnNotifyChildFocus( vgui::Panel* child );
	virtual void OnFlyoutMenuClose( vgui::Panel* flyTo );
	virtual void OnFlyoutMenuCancelled();

	Panel* NavigateBack();

protected:
	virtual void Activate();
	virtual void OnThink();
	virtual void PaintBackground();
	virtual void ApplySchemeSettings( vgui::IScheme* pScheme );
	virtual void OnKeyCodePressed(vgui::KeyCode code);
	virtual void OnCommand( const char *command );

private:
	void UpdateFooter( bool bEnableCloud );	

	L4D360HybridButton	*m_btnEditBindings;
	DropDownMenu		*m_drpMouseYInvert;
	DropDownMenu		*m_drpMouseFilter;
	SliderControl		*m_sldMouseSensitivity;
	DropDownMenu		*m_drpRawMouse;
	DropDownMenu		*m_drpMouseAcceleration;
	SliderControl		*m_sldMouseAcceleration;
	DropDownMenu		*m_drpDeveloperConsole;
	DropDownMenu		*m_drpGamepadEnable;
	SliderControl		*m_sldGamepadHSensitivity;
	SliderControl		*m_sldGamepadVSensitivity;
	DropDownMenu		*m_drpGamepadYInvert;
	DropDownMenu		*m_drpGamepadSwapSticks;
	DropDownMenu		*m_drpGamepadAutoAim;
	DropDownMenu		*m_drpGamepadVibration;

	L4D360HybridButton	*m_btnCancel;
};

};

#endif // __L4D360UI_KEYBOARDMOUSE_H__
