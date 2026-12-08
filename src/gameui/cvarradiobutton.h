//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef CVARRADIOBUTTON_H
#define CVARRADIOBUTTON_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/radiobutton.h"

class CCvarRadioButton : public vgui::RadioButton
{
	DECLARE_CLASS_SIMPLE( CCvarRadioButton, vgui::RadioButton );

public:
	CCvarRadioButton( vgui::Panel *parent, const char *panelName );
	~CCvarRadioButton();

	void			ApplyChanges(  bool immediate = false );
	virtual void	ApplySettings( KeyValues *inResourceData );

	const char *	GetVarName( void ) const;
	const char *	GetVarValue( void ) const;

private:
	char			m_cvarName[64];
	char			m_cvarValue[64];
};

inline const char *CCvarRadioButton::GetVarName( void ) const
{
	return m_cvarName;
}

inline const char *CCvarRadioButton::GetVarValue( void ) const
{
	return m_cvarValue;
}

#endif // CVARRADIOBUTTON_H
