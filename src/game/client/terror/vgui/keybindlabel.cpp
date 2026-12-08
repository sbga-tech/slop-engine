//--------------------------------------------------------------------------------------------------------
// TerrorTextWindow.cpp
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "keybindlabel.h"
#include <ctype.h>

#include <vgui/ilocalize.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

DECLARE_BUILD_FACTORY( KeybindLabel );

//--------------------------------------------------------------------------------------------------------
KeybindLabel::KeybindLabel( vgui::Panel *parent, const char *panelName ) : vgui::Panel( parent, panelName )
{
	m_preKeybind = new vgui::Label( this, "pre", L"" );
	m_keybind = new vgui::Label( this, "keybind", L"" );
	m_postKeybind = new vgui::Label( this, "post", L"" );
	m_alignment = a_center;

	REGISTER_COLOR_AS_OVERRIDABLE( m_KeyColor, "keycolor" );
	REGISTER_COLOR_AS_OVERRIDABLE( m_TextColor, "textcolor" );
}

//--------------------------------------------------------------------------------------------------------
const char *KeybindLabel::AlignmentToString( KeybindLabel::Alignment alignment )
{
	switch ( alignment )
	{
	case a_northwest:
		return "north-west";
	case a_north:
		return "north";
	case a_northeast:
		return "north-east";
	case a_west:
		return "west";
	case a_center:
		return "center";
	case a_east:
		return "east";
	case a_southwest:
		return "south-west";
	case a_south:
		return "south";
	case a_southeast:
		return "south-east";
	default:
		return "invalid";
	}
}


//--------------------------------------------------------------------------------------------------------
KeybindLabel::Alignment KeybindLabel::StringToAlignment( const char *alignment )
{
	if ( FStrEq( alignment, "north-west" ) )
		return a_northwest;
	if ( FStrEq( alignment, "north" ) )
		return a_north;
	if ( FStrEq( alignment, "north-east" ) )
		return a_northeast;
	if ( FStrEq( alignment, "west" ) )
		return a_west;
	if ( FStrEq( alignment, "center" ) )
		return a_center;
	if ( FStrEq( alignment, "east" ) )
		return a_east;
	if ( FStrEq( alignment, "south-west" ) )
		return a_southwest;
	if ( FStrEq( alignment, "south" ) )
		return a_south;
	if ( FStrEq( alignment, "south-east" ) )
		return a_southeast;

	return a_invalid;
}


//--------------------------------------------------------------------------------------------------------
void KeybindLabel::GetSettings( KeyValues *outResourceData )
{
	// panel settings
	Panel::GetSettings( outResourceData );

	outResourceData->SetString( "textAlignment", AlignmentToString( m_alignment ) );
}


//--------------------------------------------------------------------------------------------------------
void KeybindLabel::ApplySettings( KeyValues *inResourceData )
{
	Panel::ApplySettings( inResourceData );

	Alignment newAlignment = StringToAlignment( inResourceData->GetString( "textAlignment", "" ) );
	if ( newAlignment != a_invalid )
	{
		m_alignment = newAlignment;
	}

	IScheme *pScheme = scheme()->GetIScheme( GetScheme() );
	const char *pFont = inResourceData->GetString( "font", "Default" );
	m_preKeybind->SetFont( pScheme->GetFont( pFont, IsProportional()) );
	m_keybind->SetFont( pScheme->GetFont( pFont, IsProportional()) );
	m_postKeybind->SetFont( pScheme->GetFont( pFont, IsProportional()) );
}


//--------------------------------------------------------------------------------------------------------
void KeybindLabel::ApplySchemeSettings( IScheme *pScheme )
{
	CEG_PROTECT_VIRTUAL( KeybindLabel_ApplySchemeSettings );

	BaseClass::ApplySchemeSettings( pScheme );

	m_preKeybind->SetFgColor( m_TextColor );
	m_keybind->SetFgColor( m_KeyColor );
	m_postKeybind->SetFgColor( m_TextColor );
}


//--------------------------------------------------------------------------------------------------------
void KeybindLabel::SetKeybindString( const wchar_t *format, const char *command )
{
	// Localise first, if need be
	if ( format[0] && format[0] == '#' )
	{
		char unlocal[512];
		g_pVGuiLocalize->ConvertUnicodeToANSI( format, unlocal, sizeof(unlocal) );
		const wchar_t *pLocalizedFormat = g_pVGuiLocalize->Find( unlocal );
		if ( pLocalizedFormat )
		{
			format = pLocalizedFormat;
		}
	}

	const wchar_t *s = NULL;
	if ( format && format[0] )
	{
		s = wcsstr( format, L"%s1" );
	}

	if ( !s )
	{
		m_preKeybind->SetText( format ? format : L"" );
		m_keybind->SetText( L"" );
		m_postKeybind->SetText( L"" );
	}
	else
	{
		wchar_t *tmp = ( wchar_t * )alloca( sizeof( wchar_t ) * ( wcslen( format ) + 1 ) );

		V_wcsncpy( tmp, format, (s - format + 1) * sizeof( wchar_t ) );
		m_preKeybind->SetText( tmp );

		const char *key = engine->Key_LookupBinding( *command == '+' ? command + 1 : command );
		if ( key )
		{
			if ( V_strlen( key ) == 1 )
			{
				char tmp[2] = { toupper( key[0] ), '\0' };
				m_keybind->SetText( tmp );
			}
			else
			{
				m_keybind->SetText( key );
			}
			m_keybind->SetFgColor( m_KeyColor );
		}
		else
		{
			m_keybind->SetText( "< not bound >" );
			m_keybind->SetFgColor( m_KeyColor );
		}

		V_wcsncpy( tmp, s+3, ( V_wcslen( s+3 ) + 1 ) * sizeof( wchar_t ) );
		m_postKeybind->SetText( tmp );
	}
	m_preKeybind->SizeToContents();
	m_keybind->SizeToContents();
	m_postKeybind->SizeToContents();
	InvalidateLayout();
}


//--------------------------------------------------------------------------------------------------------
void KeybindLabel::PerformLayout( void )
{
	BaseClass::PerformLayout();

	int x, y, wide, tall;
	GetBounds( x, y, wide, tall );

	int preWide, preTall, keyWide, keyTall, postWide, postTall;
	m_preKeybind->GetContentSize( preWide, preTall );
	m_keybind->GetContentSize( keyWide, keyTall );
	m_postKeybind->GetContentSize( postWide, postTall );

	int totalWide = preWide + keyWide + postWide;
	int totalTall = MAX( preTall, MAX( keyTall, postTall ) );

	int extraX = wide - totalWide;
	int extraY = tall - totalTall;

	int preX, preY, keyX, keyY, postX, postY;

	// compute x positions
	switch ( m_alignment )
	{
	case a_north:
	case a_center:
	case a_south:
		preX = extraX/2;
		break;

	case a_northeast:
	case a_east:
	case a_southeast:
		preX = extraX;
		break;

	default:
		preX = 0;
		break;
	}
	keyX = preX + preWide;
	postX = keyX + keyWide;

	// compute y positions
	switch ( m_alignment )
	{
	case a_west:
	case a_center:
	case a_east:
		preY = extraY/2;
		break;

	case a_south:
	case a_southeast:
	case a_southwest:
		preY = extraY;
		break;

	default:
		preY = 0;
		break;
	}
	postY = keyY = preY;

	m_preKeybind->SetPos( preX, preY );
	m_keybind->SetPos( keyX, keyY );
	m_postKeybind->SetPos( postX, postY );
}


//--------------------------------------------------------------------------------------------------------
