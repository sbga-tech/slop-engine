//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_DOWNLOADCAMPAIGN_H__
#define __L4D360UI_DOWNLOADCAMPAIGN_H__

#include "vgui_controls/cvartogglecheckbutton.h"
#include "gameui_util.h"

#include "l4d360ui.h"

namespace L4D360UI {

class DownloadCampaign : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( DownloadCampaign, CL4DFrame );
public:
	DownloadCampaign(vgui::Panel *parent, const char *panelName);
	~DownloadCampaign();

	virtual void SetDataSettings( KeyValues *pSettings );

protected:
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnCommand(const char *command);
	virtual void PaintBackground();
	void UpdateText();

private:
//	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_pDoNotShowWarning;

	CUtlString m_campaignName;
	CUtlString m_author;
	CUtlString m_webSite;
	bool m_fromLobby;
	bool m_bDownload;
};

};

#endif // __L4D360UI_DOWNLOADCAMPAIGN_H__
