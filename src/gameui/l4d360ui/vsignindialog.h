//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_SIGNINDIALOG_H__
#define __L4D360UI_SIGNINDIALOG_H__

#include "l4d360ui.h"

namespace L4D360UI {

class SignInDialog : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( SignInDialog, CL4DFrame );

public:
	SignInDialog(vgui::Panel *parent, const char *panelName);
	~SignInDialog();

	void OnCommand(const char *command);
	void OnThink();

	void OnKeyCodePressed( vgui::KeyCode code );

	void LoadLayout();
	virtual void PaintBackground();

	void ApplySettings( KeyValues * inResourceData );
	void ApplySchemeSettings( vgui::IScheme *pScheme );


	void SetSignInTitle( const wchar_t* title );
	void SetSignInTitle( const char* title );

private:
	vgui::Panel* NavigateBack( int numSlotsRequested );

private:
	bool m_bSignedIn;
	float m_flTimeAutoClose;
};

}

#endif // __L4D360UI_SIGNINDIALOG_H__
