//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $Workfile:     $
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "idebugoverlaypanel.h"
#include "overlaytext.h"
#include <vgui/ivgui.h>
#include "engine/ivdebugoverlay.h"
#include "vguimatsurface/imatsystemsurface.h"
#include <vgui_controls/panel.h>
#include <vgui_controls/controls.h>
#include <vgui/ischeme.h>
#include "ienginevgui.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

class CDebugOverlay : public vgui::Panel
{
	typedef vgui::Panel BaseClass;

public:
	CDebugOverlay( vgui::VPANEL parent );
	virtual ~CDebugOverlay( void );

	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void Paint();
	virtual void OnTick( void );

	virtual bool ShouldDraw( void );

private:
	vgui::HFont			m_hFont;
	int					m_LineSpacing;
};

//-----------------------------------------------------------------------------
// Purpose: Instances the overlay object
// Input  : *parent - 
//-----------------------------------------------------------------------------
CDebugOverlay::CDebugOverlay( vgui::VPANEL parent ) :
	BaseClass( NULL, "CDebugOverlay" )
{
	int w, h;
	vgui::surface()->GetScreenSize( w, h );
	SetParent( parent );
	SetSize( w, h );
	SetPos( 0, 0 );
	SetVisible( false );
	SetCursor( NULL );

	m_hFont = 0;
	m_LineSpacing = 13;
	SetFgColor( Color( 0, 0, 0, 0 ) );
	SetPaintBackgroundEnabled( false );

	// set the scheme before any child control is created
	SetScheme("ClientScheme");
	
	vgui::ivgui()->AddTickSignal( GetVPanel(), 250 );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CDebugOverlay::~CDebugOverlay( void )
{
}

void CDebugOverlay::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	// Use a large font
	m_hFont = pScheme->GetFont( "DebugOverlay" );
	assert( m_hFont );
	if ( m_hFont )
	{
		m_LineSpacing = vgui::surface()->GetFontTall( m_hFont ) * 0.70f;
		m_LineSpacing = MAX( m_LineSpacing, 13 );
	}

	int w, h;
	vgui::surface()->GetScreenSize( w, h );
	SetSize( w, h );
	SetPos( 0, 0 );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDebugOverlay::OnTick( void )
{
	SetVisible( ShouldDraw() );
}

bool CDebugOverlay::ShouldDraw( void )
{
	if ( debugoverlay->GetFirst() )
		return true;
	return false;
}

//-----------------------------------------------------------------------------
// 2019's IMatSystemSurface has no multi-line variant, so walk the newlines here
// the way L4D2's DrawColoredTextMultiLine did: each line starts at the same x,
// one line spacing below the previous one.
//-----------------------------------------------------------------------------
static void DrawColoredTextMultiLine( vgui::HFont hFont, int x, int y, int r, int g, int b, int a, int nLineSpacing, const char *pszText )
{
	while ( pszText )
	{
		const char *pchLineEnd = strchr( pszText, '\n' );
		int nLength = pchLineEnd ? ( int )( pchLineEnd - pszText ) : V_strlen( pszText );
		g_pMatSystemSurface->DrawColoredText( hFont, x, y, r, g, b, a, "%.*s", nLength, pszText );

		if ( !pchLineEnd )
			break;

		y += nLineSpacing;
		pszText = pchLineEnd + 1;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Paints the 2D overlay items to the screen
//-----------------------------------------------------------------------------
void CDebugOverlay::Paint()
{
	OverlayText_t* pCurrText = debugoverlay->GetFirst();
	while ( pCurrText ) 
	{
		if ( pCurrText->text != NULL ) 
		{
			// --------------
			// Draw the text
			// --------------
			int r = pCurrText->r;
			int g = pCurrText->g;
			int b = pCurrText->b;
			int a = pCurrText->a;
			Vector screenPos;

			if ( pCurrText->bUseOrigin )
			{
				if ( !debugoverlay->ScreenPosition( pCurrText->origin, screenPos ) ) 
				{
					float xPos = screenPos[0];
					float yPos = screenPos[1] + ( pCurrText->lineOffset * m_LineSpacing ); 
					DrawColoredTextMultiLine( m_hFont, xPos, yPos, r, g, b, a, m_LineSpacing, pCurrText->text );
				}
			}
			else
			{
				if ( !debugoverlay->ScreenPosition( pCurrText->flXPos,pCurrText->flYPos, screenPos ) ) 
				{	
					float xPos = screenPos[0];
					float yPos = screenPos[1] + ( pCurrText->lineOffset * m_LineSpacing );
					DrawColoredTextMultiLine( m_hFont, xPos, yPos, r, g, b, a, m_LineSpacing, pCurrText->text );
				}
			}
		}
		pCurrText = debugoverlay->GetNext( pCurrText );
	}

	debugoverlay->ClearDeadOverlays();
}

class CDebugOverlayPanel : public IDebugOverlayPanel
{
private:
	CDebugOverlay *debugOverlayPanel;
public:
	CDebugOverlayPanel( void )
	{
		debugOverlayPanel = NULL;
	}
	void Create( vgui::VPANEL parent )
	{
		debugOverlayPanel = new CDebugOverlay( parent );
	}
	void Destroy( void )
	{
		if ( debugOverlayPanel )
		{
			debugOverlayPanel->SetParent( (vgui::Panel *)NULL );
			delete debugOverlayPanel;
		}
	}
};

static CDebugOverlayPanel g_DebugOverlay;
IDebugOverlayPanel *debugoverlaypanel =  ( IDebugOverlayPanel * )&g_DebugOverlay;


void DebugDrawLine( const Vector& vecAbsStart, const Vector& vecAbsEnd, int r, int g, int b, bool test, float duration )
{
	debugoverlay->AddLineOverlay( vecAbsStart + Vector( 0,0,0.1), vecAbsEnd + Vector( 0,0,0.1), r,g,b, test, duration );
}
