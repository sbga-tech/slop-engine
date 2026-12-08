//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_STEAMCLOUDCONFIRMATION_H__
#define __L4D360UI_STEAMCLOUDCONFIRMATION_H__

#include "vgui_controls/cvartogglecheckbutton.h"
#include "gameui_util.h"

#include "l4d360ui.h"

namespace L4D360UI {

class SteamCloudConfirmation : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( SteamCloudConfirmation, CL4DFrame );
public:
	SteamCloudConfirmation(vgui::Panel *parent, const char *panelName);
	~SteamCloudConfirmation();

protected:
	virtual void OnCommand(const char *command);
	virtual void OnThink();

private:
	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_pSteamCloudCheckBox;
};

};

#endif // __L4D360UI_STEAMCLOUDCONFIRMATION_H__
