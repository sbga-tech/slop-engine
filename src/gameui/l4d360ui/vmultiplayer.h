//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_MULTIPLAYER_H__
#define __L4D360UI_MULTIPLAYER_H__


#include "l4d360ui.h"
#include "vflyoutmenu.h"


#define MAX_SPRAYPAINT_LOGOS 17


struct SprayPaintLogo_t
{
	char m_szFilename[ MAX_PATH ];
	bool m_bCustom;
};


namespace L4D360UI {

class DropDownMenu;
class SliderControl;
class L4D360HybridButton;

class Multiplayer : public CL4DFrame, public FlyoutMenuListener
{
	DECLARE_CLASS_SIMPLE( Multiplayer, CL4DFrame );

public:
	Multiplayer(vgui::Panel *parent, const char *panelName);
	~Multiplayer();

	//FloutMenuListener
	virtual void OnNotifyChildFocus( vgui::Panel* child );
	virtual void OnFlyoutMenuClose( vgui::Panel* flyTo );
	virtual void OnFlyoutMenuCancelled();

	Panel* NavigateBack();

protected:
	virtual void Activate();
	virtual void OnThink();
	virtual void PaintBackground();
	virtual void ApplySchemeSettings( vgui::IScheme* pScheme );
	virtual void OnKeyCodePressed(vgui::KeyCode code);
	virtual void OnCommand( const char *command );

	void InitLogoList();

	MESSAGE_FUNC_CHARPTR( OnFileSelected, "FileSelected", fullpath );
	MESSAGE_FUNC( OnFileSelectionCancelled, "FileSelectionCancelled" );

private:
	void				UpdateFooter();

	int					m_nNumSpraypaintLogos;
	SprayPaintLogo_t	m_nSpraypaint[ MAX_SPRAYPAINT_LOGOS ];

	DropDownMenu		*m_drpAllowLanGames;
	DropDownMenu		*m_drpAllowCustomContent;
	DropDownMenu		*m_drpWorkshopAddons;
	DropDownMenu		*m_drpAllowPlayerSprays;
	DropDownMenu		*m_drpColorBlind;
	DropDownMenu		*m_drpGameInstructor;
	DropDownMenu		*m_drpAllowFreeLook;
	DropDownMenu		*m_drpSpraypaint;
	DropDownMenu		*m_drpGore;

	vgui::ImagePanel	*m_pSprayLogo;

	L4D360HybridButton	*m_btnBrowseSpraypaint;
	L4D360HybridButton	*m_btnCancel;

	// retail L4D2's FOV slider and the value label OnThink keeps in step with fov_desired
	SliderControl		*m_sldFOV;
	L4D360HybridButton	*m_btnFOVCurrentValue;
	float				m_flLastFOV;

	vgui::FileOpenDialog *m_hImportSprayDialog;
	vgui::FileOpenDialog *m_hSelectSprayDialog;
};

};

#endif // __L4D360UI_MULTIPLAYER_H__
