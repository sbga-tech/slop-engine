//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_VOTEOPTIONS_H__
#define __L4D360UI_VOTEOPTIONS_H__

#include "l4d360ui.h"

namespace L4D360UI {

class VoteOptions : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( VoteOptions, CL4DFrame );

public:
	VoteOptions(vgui::Panel *parent, const char *panelName);
	~VoteOptions();

	void OnCommand(const char *command);

private:
	vgui::Button* m_BtnBootPlayer;
	vgui::Button* m_BtnChangeScenario;
	vgui::Button* m_BtnChangeDifficulty;
	vgui::Button* m_BtnRestartScenario;
	vgui::Button* m_BtnChangeAllTalk;
};

};

#endif // __L4D360UI_VOTEOPTIONS_H__
