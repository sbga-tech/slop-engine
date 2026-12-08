//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_OPTIONS_H__
#define __L4D360UI_OPTIONS_H__

#include "l4d360ui.h"

namespace L4D360UI {

class L4D360HybridButton;

class Options : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( Options, CL4DFrame );

public:
	Options(vgui::Panel *parent, const char *panelName);
	~Options();

	void OnCommand(const char *command);

private:
	L4D360HybridButton* m_BtnGame;
	L4D360HybridButton* m_BtnAudioVideo;
	L4D360HybridButton* m_BtnController;
	L4D360HybridButton* m_BtnStorage;
	L4D360HybridButton* m_BtnCredits;
};

};

#endif // __L4D360UI_OPTIONS_H__
