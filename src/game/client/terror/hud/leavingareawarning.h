//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef HUD_LEAVINGAREAWARNING_H
#define HUD_LEAVINGAREAWARNING_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/editablepanel.h>
#include <game/client/iviewport.h>
#include <vgui/ischeme.h>
#include "hud.h"
#include "hudelement.h"

using namespace vgui;

class CHudLeavingAreaWarning : public CHudElement, public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudLeavingAreaWarning, EditablePanel );

public:
	CHudLeavingAreaWarning( const char *pElementName );

	virtual void ApplySchemeSettings( IScheme *scheme );
	virtual bool ShouldDraw( void );	
	virtual void OnTick( void );

private:
	bool m_bShowWarning;
};


#endif //HUD_LEAVINGAREAWARNING_H