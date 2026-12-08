//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_CUSTOMCAMPAIGNS_H__
#define __L4D360UI_CUSTOMCAMPAIGNS_H__

#include "l4d360ui.h"
#include "vgenericpanellist.h"

namespace L4D360UI {

class CustomCampaignGenericPanelList;
class L4D360HybridButton;

class CustomCampaignListItem : public vgui::EditablePanel, IGenericPanelListItem
{
	DECLARE_CLASS_SIMPLE( CustomCampaignListItem, vgui::EditablePanel );

public:
	CustomCampaignListItem(vgui::Panel *parent, const char *panelName);

	void SetCustomCampaignName( const char *pcName );

	// Inherited from IGenericPanelListItem
	virtual bool IsLabel() { return false; }
	void OnMousePressed( vgui::MouseCode code );
	virtual void OnMessage(const KeyValues *params, vgui::VPANEL ifromPanel);
	virtual void Paint();

	virtual void SetEnabled( bool bEnabled );
	void SetCampaignContext( char const *szCampaignContext );
	char const * GetCampaignContext() const;

protected:
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

private:
	bool m_bCurrentlySelected;
	vgui::Label* m_LblName;
	char m_campaignContext[256];
	vgui::HFont	m_hTextFont;
	Color m_fgColorDisabled;
};

class CustomCampaigns : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( CustomCampaigns, CL4DFrame );

public:
	CustomCampaigns(vgui::Panel *parent, const char *panelName);
	~CustomCampaigns();
	void Activate();
	void PaintBackground( void );
	void OnCommand(const char *command);

	MESSAGE_FUNC_CHARPTR( OnItemSelected, "OnItemSelected", panelName );

	virtual void SetDataSettings( KeyValues *pSettings );

protected:
	void ApplySchemeSettings(vgui::IScheme *pScheme);
	void Select();

private:
	GenericPanelList* m_GplCustomCampaigns;

	KeyValues *m_pDataSettings;

	bool m_hasAddonCampaign;
	bool m_SomeAddonNoSupport;
	bool m_bValidCampaignsFound;

	vgui::ImagePanel *m_imgLevelImage;
	vgui::Label *m_lblNoCustomCampaigns;
	vgui::Label *m_lblName;
	vgui::Label *m_lblAuthor;
	vgui::Label *m_lblWebsite;
	vgui::Label *m_lblDescription;
	L4D360HybridButton *m_btnSelect;
	L4D360HybridButton *m_btnCancel;
};

};

#endif // __L4D360UI_CUSTOMCAMPAIGNS_H__
