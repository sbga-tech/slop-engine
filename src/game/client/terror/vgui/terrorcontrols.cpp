//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "terrorcontrols.h"
#include <vgui/isurface.h>
#include "roundedcorner.h"
#include <vgui_controls/editablepanel.h>
#include <vgui_controls/scrollbarslider.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;


//--------------------------------------------------------------------------------------------------------
DECLARE_BUILD_FACTORY_DEFAULT_TEXT( RoundedButton, RoundedButton );
DECLARE_BUILD_FACTORY_DEFAULT_TEXT( L4DButton, L4DButton );
DECLARE_BUILD_FACTORY( CTerrorRichText );

//--------------------------------------------------------------------------------------------------------
RoundedButton::RoundedButton( vgui::Panel *parent, const char *panelName, const char *text, Panel *pActionSignalTarget, const char *pCmd ) : Button( parent, panelName, text, pActionSignalTarget, pCmd )
{
	SetScheme( "ClientScheme" );

	for ( int i=0; i<RoundedCorner::NUM_QUADRANTS; ++i )
	{
		m_corner[i] = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
RoundedButton::~RoundedButton()
{
}


//--------------------------------------------------------------------------------------------------------
void RoundedButton::UpdateCorners( void )
{
	for ( int i=0; i<RoundedCorner::NUM_QUADRANTS; ++i )
	{
		if ( m_corner[i] == NULL || m_corner[i]->GetRadius() != m_cornerRadius || m_corner[i]->GetBorderWidth() != m_borderWidth )
		{
			if ( m_corner[i] )
			{
				delete m_corner[i];
			}

			m_corner[i] = new RoundedCorner( m_cornerRadius, (RoundedCorner::QuadrantType)i, m_borderWidth );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void RoundedButton::PaintBackground( void )
{
	int wide, tall;
	GetSize( wide, tall );

	Color c;
	if ( IsArmed() && IsSelected() )
	{
		c = m_depressedBgColor;
	}
	else if ( IsArmed() )
	{
		c = m_armedBgColor;
	}
	else
	{
		c = m_defaultBgColor;
	}

	int screenWide, screenTall;
	surface()->GetScreenSize( screenWide, screenTall );

	UpdateCorners();
	int imageWidth = SmallestPowerOfTwoGreaterOrEqual( m_cornerRadius );
	m_corner[ RoundedCorner::NORTH_EAST ]->DrawBackground( wide-imageWidth, 0, c );
	m_corner[ RoundedCorner::SOUTH_EAST ]->DrawBackground( wide-imageWidth, tall-imageWidth, c );
	m_corner[ RoundedCorner::SOUTH_WEST ]->DrawBackground( 0, tall-imageWidth, c );
	m_corner[ RoundedCorner::NORTH_WEST ]->DrawBackground( 0, 0, c );

	// top to bottom, middle section --------------------------------------------------------------------
	surface()->DrawFilledRect( m_cornerRadius, m_borderWidth, wide-m_cornerRadius, tall-m_borderWidth );

	// left -------------------------------------------------------------------
	surface()->DrawFilledRect( m_borderWidth, m_cornerRadius, m_cornerRadius, tall-m_cornerRadius );

	// right ------------------------------------------------------------------
	surface()->DrawFilledRect( wide-m_cornerRadius, m_cornerRadius, wide-m_borderWidth, tall-m_cornerRadius );
}


//--------------------------------------------------------------------------------------------------------
void RoundedButton::PaintBorder( void )
{
	int wide, tall;
	GetSize( wide, tall );

	Color c;
	if ( IsArmed() && IsSelected() )
	{
		c = m_depressedFgColor;
	}
	else if ( IsArmed() )
	{
		c = m_armedFgColor;
	}
	else
	{
		c = m_defaultFgColor;
	}

	int screenWide, screenTall;
	surface()->GetScreenSize( screenWide, screenTall );

	UpdateCorners();
	int imageWidth = SmallestPowerOfTwoGreaterOrEqual( m_cornerRadius );
	m_corner[ RoundedCorner::NORTH_EAST ]->DrawBorder( wide-imageWidth, 0, c );
	m_corner[ RoundedCorner::SOUTH_EAST ]->DrawBorder( wide-imageWidth, tall-imageWidth, c );
	m_corner[ RoundedCorner::SOUTH_WEST ]->DrawBorder( 0, tall-imageWidth, c );
	m_corner[ RoundedCorner::NORTH_WEST ]->DrawBorder( 0, 0, c );

	// top --------------------------------------------------------------------
	surface()->DrawFilledRect( m_cornerRadius, 0, wide-m_cornerRadius, m_borderWidth );

	// bottom -----------------------------------------------------------------
	surface()->DrawFilledRect( m_cornerRadius, tall-m_borderWidth, wide-m_cornerRadius, tall );

	// left -------------------------------------------------------------------
	surface()->DrawFilledRect( 0, m_cornerRadius, m_borderWidth, tall-m_cornerRadius );

	// right ------------------------------------------------------------------
	surface()->DrawFilledRect( wide-m_borderWidth, m_cornerRadius, wide, tall-m_cornerRadius );
}


//--------------------------------------------------------------------------------------------------------
void RoundedButton::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_defaultFgColor = pScheme->GetColor( "RoundedButton.FgColor", Color( 255, 255, 255, 255 ) );
	m_defaultBgColor = pScheme->GetColor( "RoundedButton.BgColor", Color( 0, 0, 0, 255 ) );
	m_armedFgColor = pScheme->GetColor( "RoundedButton.ArmedFgColor", Color( 255, 255, 255, 255 ) );
	m_armedBgColor = pScheme->GetColor( "RoundedButton.ArmedBgColor", Color( 0, 0, 0, 255 ) );
	m_depressedFgColor = pScheme->GetColor( "RoundedButton.DepressedFgColor", Color( 255, 255, 255, 255 ) );
	m_depressedBgColor = pScheme->GetColor( "RoundedButton.DepressedBgColor", Color( 0, 0, 0, 255 ) );

	SetSelected( false );
}


//--------------------------------------------------------------------------------------------------------
class MultiPanelButton : public vgui::EditablePanel
{
private:
	DECLARE_CLASS_SIMPLE( MultiPanelButton, vgui::EditablePanel );

public:
	MultiPanelButton( vgui::Panel *parent, const char *panelName );
	virtual ~MultiPanelButton();

	void UpdateSubPanels( void );

protected:

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void ApplySettings( KeyValues *inResourceData );
	virtual void PerformLayout( void );

	vgui::Button *m_pButton;
};


//--------------------------------------------------------------------------------------------------------
DECLARE_BUILD_FACTORY( MultiPanelButton );


//--------------------------------------------------------------------------------------------------------
class MultiButton : public vgui::Button
{
private:
	DECLARE_CLASS_SIMPLE( MultiButton, vgui::Button );
	MultiPanelButton *m_pMultiParent;

public:
	MultiButton( MultiPanelButton *parent, const char *panelName );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnCursorEntered( void );
	virtual void OnCursorExited( void );
	virtual void OnMousePressed( MouseCode code );
	virtual void OnMouseReleased( MouseCode code );
};


//--------------------------------------------------------------------------------------------------------
MultiPanelButton::MultiPanelButton( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	SetScheme( "ClientScheme" );
	m_pButton = NULL;
}


//--------------------------------------------------------------------------------------------------------
MultiPanelButton::~MultiPanelButton()
{
}


//--------------------------------------------------------------------------------------------------------
void MultiPanelButton::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings(pScheme);
}


//--------------------------------------------------------------------------------------------------------
void MultiPanelButton::PerformLayout( void )
{
	BaseClass::PerformLayout();
	if ( m_pButton )
	{
		int wide, tall;
		GetSize( wide, tall );
		m_pButton->SetBounds( 0, 0, wide, tall );
	}
}


//--------------------------------------------------------------------------------------------------------
void MultiPanelButton::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	const char *buttonName = inResourceData->GetString( "buttonName", "button" );
	if ( !m_pButton )
	{
		m_pButton = new MultiButton( this, buttonName );
	}

	const char *panelResourceFilename = inResourceData->GetString( "panelResourceFilename", NULL );
	if ( panelResourceFilename && *panelResourceFilename )
	{
		LoadControlSettings( panelResourceFilename );
	}
	else
	{
		KeyValues *subData = inResourceData->FindKey( "panels", false );
		if ( subData )
		{
			LoadControlSettings( "", NULL, subData );
		}
		else
		{
			LoadControlSettings( "resource/UI/RoundedButton.res" );
		}
	}

	m_pButton->ApplySettings( inResourceData );
	m_pButton->SetName( buttonName );
	m_pButton->SetPaintBackgroundEnabled( false );
	m_pButton->SetPaintBorderEnabled( false );
	UpdateSubPanels();
}


//--------------------------------------------------------------------------------------------------------
void MultiPanelButton::UpdateSubPanels( void )
{
	m_pButton->RecalculateDepressedState();
	bool isDepressed = m_pButton->IsDepressed();
	bool isArmed = !isDepressed && m_pButton->IsArmed();

	SetControlVisible( "Armed", isArmed );
	SetControlVisible( "Depressed", isDepressed );
	SetControlVisible( "Normal", !isArmed && !isDepressed );
}


//--------------------------------------------------------------------------------------------------------
MultiButton::MultiButton( MultiPanelButton *parent, const char *panelName ) : BaseClass( parent, panelName, "" )
{
	SetScheme( "ClientScheme" );
	m_pMultiParent = parent;
}


//--------------------------------------------------------------------------------------------------------
void MultiButton::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundEnabled( false );
	SetPaintBorderEnabled( false );
}


//--------------------------------------------------------------------------------------------------------
void MultiButton::OnCursorEntered( void )
{
	BaseClass::OnCursorEntered();
	m_pMultiParent->UpdateSubPanels();
}


//--------------------------------------------------------------------------------------------------------
void MultiButton::OnCursorExited( void )
{
	BaseClass::OnCursorExited();
	m_pMultiParent->UpdateSubPanels();
}


//--------------------------------------------------------------------------------------------------------
void MultiButton::OnMousePressed( MouseCode code )
{
	BaseClass::OnMousePressed( code );
	m_pMultiParent->UpdateSubPanels();
}


//--------------------------------------------------------------------------------------------------------
void MultiButton::OnMouseReleased( MouseCode code )
{
	BaseClass::OnMouseReleased( code );
	m_pMultiParent->UpdateSubPanels();
}


//--------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CTerrorRichText::CTerrorRichText( Panel *parent, const char *name ) : RichText( parent, name )
{
	m_szFont[0] = '\0';
	m_szColor[0] = '\0';

	SetCursor(dc_arrow);

	_vertScrollBar->UseImages( "scroll_up", "scroll_down", "scroll_line", "scroll_box" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTerrorRichText::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	Q_strncpy( m_szFont, inResourceData->GetString( "font", "Default" ), sizeof( m_szFont ) );
	Q_strncpy( m_szColor, inResourceData->GetString( "fgcolor", "RichText.TextColor" ), sizeof( m_szColor ) );

	InvalidateLayout( false, true ); // force ApplySchemeSettings to run
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTerrorRichText::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetFont( pScheme->GetFont( m_szFont, true  ) );
	SetFgColor( pScheme->GetColor( m_szColor, Color( 255, 255, 255, 255 ) ) );

	SetBorder( pScheme->GetBorder( "NoBorder" ) );
	SetBgColor( pScheme->GetColor( "Blank", Color( 0,0,0,0 ) ) );
	SetPanelInteractive( false );
	SetUnusedScrollbarInvisible( true );
	SetPaintBorderEnabled( false );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTerrorRichText::SetText( const wchar_t *text )
{
	wchar_t buffer[2048];
	Q_wcsncpy( buffer, text, sizeof( buffer ) );

	// transform '\r' to ' ' to eliminate double-spacing on line returns
	for ( wchar_t *ch = buffer; *ch != 0; ch++ )
	{
		if ( *ch == '\r' )
		{
			*ch = ' ';
		}
	}

	BaseClass::SetText( buffer );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTerrorRichText::SetText( const char *text )
{
	char buffer[2048];
	Q_strncpy( buffer, text, sizeof( buffer ) );

	// transform '\r' to ' ' to eliminate double-spacing on line returns
	for ( char *ch = buffer; *ch != 0; ch++ )
	{
		if ( *ch == '\r' )
		{
			*ch = ' ';
		}
	}

	BaseClass::SetText( buffer );
}

//--------------------------------------------------------------------------------------------------------
L4DButton::L4DButton( vgui::Panel *parent, const char *panelName, const char *text, Panel *pActionSignalTarget, const char *pCmd ) : Button( parent, panelName, text, pActionSignalTarget, pCmd )
{
	SetScheme( "ClientScheme" );
}


//--------------------------------------------------------------------------------------------------------
L4DButton::~L4DButton()
{
}

//--------------------------------------------------------------------------------------------------------
void L4DButton::ApplySettings( KeyValues * inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	vgui::IScheme *scheme = vgui::scheme()->GetIScheme( GetScheme() );
	if( !scheme )
		return;

	m_hTextFont = scheme->GetFont( "MainBold", true );
	m_hTextBlurFont = scheme->GetFont( "MainBoldBlur", true );

	SetFont( m_hTextFont );
}

//--------------------------------------------------------------------------------------------------------
void L4DButton::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetFont( m_hTextFont );
}

//--------------------------------------------------------------------------------------------------------
void L4DButton::PaintBackground( void )
{
}

//--------------------------------------------------------------------------------------------------------
void L4DButton::Paint( void )
{
	bool bAnimateGlow = false;
	bool bDrawGlow = false;
	Color col;
	if ( !IsArmed() )
	{
		// selectable, just not highlighted
		col.SetColor( 125, 125, 125, 255 );
	}
	else
	{
		// active item
		col.SetColor( 255, 255, 255, 255 );
		bDrawGlow = true;
		bAnimateGlow = true;
	}

	wchar_t szUnicode[512];
	GetText( szUnicode, sizeof( szUnicode ) );
	int len = V_wcslen( szUnicode );

	int tx0, ty0, tx1, ty1;
	ComputeAlignment(tx0, ty0, tx1, ty1);

	// Lame hack to get around blur being cut off. This is why we shouldn't be overriding base label paint.
	tx0 += ( tx0 == 0 ) ? XRES(6) : -XRES(6);

	vgui::surface()->DrawSetTextFont( m_hTextFont );
	vgui::surface()->DrawSetTextPos( tx0,ty0 );
	vgui::surface()->DrawSetTextColor( col );
	vgui::surface()->DrawPrintText( szUnicode, len );

	// draw the pulsing glow
	if ( bDrawGlow )
	{
		int alpha = bAnimateGlow ? 60.0f + 30.0f * sin( Plat_FloatTime() * 4.0f ) : 30;
		vgui::surface()->DrawSetTextColor( Color( 255, 255, 255, alpha ) );
		vgui::surface()->DrawSetTextFont( m_hTextBlurFont );
		vgui::surface()->DrawSetTextPos( tx0, ty0 );
		vgui::surface()->DrawPrintText( szUnicode, len );
	}
}
