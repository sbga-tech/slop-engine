//--------------------------------------------------------------------------------------------------------
// TerrorMessageBox.cpp
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "terrormessagebox.h"
#include "keybindlabel.h"
#include <filesystem.h>
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;


//--------------------------------------------------------------------------------------------------------
CTerrorMessageBox::CTerrorMessageBox( IViewPort *pViewPort, const char *name ) : BaseClass( pViewPort, name )
{
	m_data = NULL;
}


//--------------------------------------------------------------------------------------------------------
CTerrorMessageBox::~CTerrorMessageBox()
{
	if ( m_data )
	{
		m_data->deleteThis();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorMessageBox::Update( void )
{
	if ( m_data )
	{
		LoadControlSettings( m_data->GetString( "res" ) );
	}
	InvalidateLayout( true, true );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorMessageBox::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetKeyBoardInputEnabled( false );

	if ( m_data )
	{
		LoadControlSettings( m_data->GetString( "res" ) );

		const char *title = m_data->GetString( "title", NULL );
		if ( title )
		{
			SetControlString( "title", title );
		}

		const char *text = m_data->GetString( "text", NULL );
		if ( text )
		{
			SetControlString( "text", text );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorMessageBox::SetData( KeyValues *data )
{
	if ( m_data )
	{
		m_data->deleteThis();
	}
	m_data = data->MakeCopy();
	InvalidateLayout( true, true );
}


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
CTerrorInfoWindow::CTerrorInfoWindow( IViewPort *pViewPort, const char *name ) : BaseClass( pViewPort, name )
{

}