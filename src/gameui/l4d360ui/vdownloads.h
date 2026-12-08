//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_DOWNLOADS_H__
#define __L4D360UI_DOWNLOADS_H__

#include "l4d360ui.h"

namespace L4D360UI {

class Downloads : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( Downloads, CL4DFrame );

public:
	Downloads(vgui::Panel *parent, const char *panelName);
	~Downloads();

	void OnCommand(const char *command);
};

};

#endif // __L4D360UI_DOWNLOADS_H__
