//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_GAMEOPTIONS_H__
#define __L4D360UI_GAMEOPTIONS_H__

#include "l4d360ui.h"

namespace L4D360UI {

class SpinnerControl;

class GameOptions : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( GameOptions, CL4DFrame );

public:
	GameOptions(vgui::Panel *parent, const char *panelName);
	~GameOptions();

	void OnCommand(const char *command);

	void Activate();

	MESSAGE_FUNC_CHARPTR( OnSetCurrentItem, "OnSetCurrentItem", panelName );

private:
	SpinnerControl* m_SpnInvertYAxis;
	SpinnerControl* m_SpnVibration;
	SpinnerControl* m_SpnAutoCrouch;
	SpinnerControl* m_SpnLookSensitivity;
};

}

#endif // __L4D360UI_GAMEOPTIONS_H__
