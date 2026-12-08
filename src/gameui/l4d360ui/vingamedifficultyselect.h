//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_INGAMEDIFFICULTYSELECT_H__
#define __L4D360UI_INGAMEDIFFICULTYSELECT_H__

#include "l4d360ui.h"

namespace L4D360UI {

class SpinnerControl;

class InGameDifficultySelect : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( InGameDifficultySelect, CL4DFrame );

public:
	InGameDifficultySelect(vgui::Panel *parent, const char *panelName);
	~InGameDifficultySelect();

	virtual void PaintBackground();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void LoadLayout( void );
	void OnCommand(const char *command);
};

};

#endif // __L4D360UI_INGAMEDIFFICULTYSELECT_H__
