//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_CLOUD_H__
#define __L4D360UI_CLOUD_H__


#include "l4d360ui.h"
#include "vflyoutmenu.h"


namespace L4D360UI {

class DropDownMenu;
class SliderControl;
class L4D360HybridButton;

class Cloud : public CL4DFrame, public FlyoutMenuListener
{
	DECLARE_CLASS_SIMPLE( Cloud, CL4DFrame );

public:
	Cloud(vgui::Panel *parent, const char *panelName);
	~Cloud();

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
	void UpdateFooter();

	DropDownMenu		*m_drpCloud;

	L4D360HybridButton	*m_btnCancel;

	bool	m_bCloudEnabled;
};

};

#endif // __L4D360UI_CLOUD_H__
