//========= Copyright © Valve Corporation, All rights reserved. ====
//
//=============================================================================

#if !defined( C_PROGRESSBARPANEL_H )
#define C_PROGRESSBARPANEL_H 

#include <vgui_controls/panel.h>

//--------------------------------------------------------------------------------------------------------
class ProgressBarPanel : public vgui::Panel
{
public:
	DECLARE_CLASS_SIMPLE( ProgressBarPanel, vgui::Panel );

	ProgressBarPanel( vgui::Panel *parent, const char *panelName );

	virtual void ApplySettings( KeyValues *inResourceData );
	void SetProgress( float progressPercent );

protected:
	virtual void PaintBackground();

private:
	float m_flProgressPercent;
	int m_iBarMaterial;
};



#endif //C_PROGRESSBARPANEL_H  