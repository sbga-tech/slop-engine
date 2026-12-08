//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_GETLEGACYDATA_H__
#define __L4D360UI_GETLEGACYDATA_H__

#include "vgui_controls/cvartogglecheckbutton.h"
#include "gameui_util.h"

#include "../l4d360ui/l4d360ui.h"

namespace L4D360UI {

class GetLegacyData : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( GetLegacyData, CL4DFrame );
public:
	GetLegacyData(vgui::Panel *parent, const char *panelName);
	~GetLegacyData();
	static bool CheckAndSeeIfShouldShow();
	static bool IsInstalled();
	static bool IsInstalling();

protected:
	void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand(const char *command);
	virtual void OnThink();

	vgui::Label *m_LblDesc;

};

};

#endif // __L4D360UI_ADDONASSOCIATION_H__
