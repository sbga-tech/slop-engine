//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_ADDONASSOCIATION_H__
#define __L4D360UI_ADDONASSOCIATION_H__

#include "vgui_controls/cvartogglecheckbutton.h"
#include "gameui_util.h"

#include "l4d360ui.h"

namespace L4D360UI {

class AddonAssociation : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( AddonAssociation, CL4DFrame );
public:
	enum EAssociation
	{
		kAssociation_None,
		kAssociation_Other,
		kAssociation_Ok
	};
	
	AddonAssociation(vgui::Panel *parent, const char *panelName);
	~AddonAssociation();

	static EAssociation VPKAssociation();
	static bool CheckAndSeeIfShouldShow();

protected:
	virtual void OnCommand(const char *command);
	virtual void OnThink();

private:
	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_pDoNotAskForAssociation;

};

};

#endif // __L4D360UI_ADDONASSOCIATION_H__
