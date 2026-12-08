//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "cvarradiobutton.h"
#include "engineinterface.h"
#include "vgui/ivgui.h"
#include "igameuifuncs.h"
#include "tier1/keyvalues.h"
#include "gameui_util.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

CCvarRadioButton::CCvarRadioButton( Panel *parent, const char *panelName )
 : RadioButton( parent, panelName, "" )
{
	m_cvarName[0] = 0;
	m_cvarValue[0] = 0;
}

CCvarRadioButton::~CCvarRadioButton()
{
}

void CCvarRadioButton::ApplyChanges( bool immediate )
{
	if ( !m_cvarName[0] || !m_cvarValue[0] )
		return;

	if ( !IsVisible() || !IsEnabled() || !IsSelected() )
		return;

	if ( immediate )
	{
		CGameUIConVarRef var( m_cvarName, false );
		if (var.IsValid())
		{
			var.SetValue( m_cvarValue );
		}
	}
	else
	{
		char szCommand[ 256 ];
		sprintf( szCommand, "%s \"%s\"\n", m_cvarName, m_cvarValue );
		engine->ClientCmd( szCommand );
	}
}

void CCvarRadioButton::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	const char *cvarName = inResourceData->GetString("cvar_name", "");
	const char *cvarValue = inResourceData->GetString("cvar_value", "");
	bool selectCurrent = inResourceData->GetInt( "select_current", 1 ) != 0;

	Q_strncpy( m_cvarName, cvarName, sizeof( m_cvarName ) );
	Q_strncpy( m_cvarValue, cvarValue, sizeof( m_cvarValue ) );

	if ( selectCurrent )
	{
		CGameUIConVarRef var( m_cvarName, false );
		if ( var.IsValid() )
		{
			if ( Q_stricmp( m_cvarValue, var.GetString() ) )
			{
				SetSelected( 0 );
			}
			else
			{
				SetSelected( 1 );
			}
		}
	}
}
