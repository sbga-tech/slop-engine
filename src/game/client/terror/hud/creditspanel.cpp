//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "hud_numericdisplay.h"
#include "iclientmode.h"
#include "c_cs_player.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterialvar.h"
#include "c_playerresource.h"
#include "con_nprint.h"

#include <vgui/ischeme.h>
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <keyvalues.h>
#include <vgui_controls/animationcontroller.h>
#include <vgui_controls/editablepanel.h>
#include <vgui_controls/label.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar CreditsFadeIn( "z_credits_fadein", "1", FCVAR_CHEAT );
ConVar CreditsHold( "z_credits_hold", "2", FCVAR_CHEAT );
ConVar CreditsFadeOut( "z_credits_fadeout", "1", FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------------
class CHudCredits : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudCredits, vgui::EditablePanel );
	CHudCredits( const char *pElementName );

	virtual bool ShouldDraw( void )
	{
		return m_startTime > 0.0f;
	}

	virtual void Init( void );
	virtual void LevelInit( void );
	virtual void LevelShutdown( void );

	void MsgFunc_CreditsLine( bf_read &msg );

protected:
	virtual void Paint( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

private:
	void Reset( void );

	float m_startTime;
	wchar_t m_text[64];
	int m_textX;
	int m_textY;
	int m_lastQuadrant;

	vgui::HFont m_font;
	Color m_fgColor;
};


//-----------------------------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT( CHudCredits )
DECLARE_HUD_MESSAGE( CHudCredits, CreditsLine );


//-----------------------------------------------------------------------------------------------------------------------------
CHudCredits::CHudCredits( const char *pElementName ) : CHudElement(pElementName), BaseClass(NULL, "HudCredits")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( 0 );
	Reset();
	SetProportional( true );
}


//--------------------------------------------------------------------------------------------------------
void CHudCredits::Reset( void )
{
	m_startTime = 0.0f;
	m_text[0] = 0;
	m_textX = 0;
	m_textY = 0;
	m_lastQuadrant = 0;
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudCredits::LevelInit( void )
{
	Reset();
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudCredits::LevelShutdown( void )
{
	Reset();
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudCredits::Init( void )
{
	HOOK_HUD_MESSAGE( CHudCredits, CreditsLine );
}


//--------------------------------------------------------------------------------------------------------
void CHudCredits::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetBgColor( Color(0, 0, 0, 0) );
	m_font = pScheme->GetFont( "Credits", true );
	m_fgColor = pScheme->GetColor( "Credits", Color( 255, 255, 255, 255 ) );

	// Precache critical font characters, dampens severity of these runtime hitches
	vgui::surface()->PrecacheFontCharacters( m_font, NULL );
}


//--------------------------------------------------------------------------------------------------------
void CHudCredits::MsgFunc_CreditsLine( bf_read &msg )
{
	m_startTime = 0.0f;
	char text[64];
	text[0] = '\0';
	msg.ReadString( text, sizeof( text ) );
	g_pVGuiLocalize->ConvertANSIToUnicode( text, m_text, sizeof( m_text ) );

	if ( m_text[0] == 0 )
		return; // bogus name

	InvalidateLayout( true );

	m_startTime = gpGlobals->realtime;

	int textWide, textTall;
	vgui::surface()->GetTextSize( m_font, m_text, textWide, textTall );

	int x, y, wide, tall;
	GetBounds( x, y, wide, tall );

	wide -= textWide;
	tall -= textTall;

	// Don't put consecutive names in the same quadrant
	int quadrant = RandomInt( 0, 100 ) / 25;
	while ( quadrant == m_lastQuadrant )
	{
		quadrant = RandomInt( 0, 100 ) / 25;
	}
	m_lastQuadrant = quadrant;

	int gapX = wide/2;
	int gapY = tall/2;
	int usableWide = wide/2 - gapX;
	int usableTall = tall/2 - gapY;

	// now wide, tall are the points we can start at and be on-screen.  Bias the points so
	// they never cover the crosshairs.
	switch ( quadrant )
	{
	case 0:
		// Top-left
		m_textX = RandomInt( 0, usableWide-1 );
		m_textY = RandomInt( 0, usableTall-1 );
		break;
	case 1:
		// Top-right
		m_textY = RandomInt( 0, usableTall-1 );
		m_textX = wide/2 + gapX + RandomInt( 0, usableWide-1 );
		break;
	case 2:
		// Bottom-right
		m_textX = wide/2 + gapX + RandomInt( 0, usableWide-1 );
		m_textY = tall/2 + gapY + RandomInt( 0, usableTall-1 );
		break;
	default:
		// Bottom-left
		m_textX = RandomInt( 0, usableWide-1 );
		m_textY = tall/2 + gapY + RandomInt( 0, usableTall-1 );
		break;
	}
}


//--------------------------------------------------------------------------------------------------------
void CHudCredits::Paint( void )
{
	if ( m_startTime == 0.0f )
		return;


	float now = gpGlobals->realtime;
	float elapsed = now - m_startTime;
	Color c = m_fgColor;
	if ( elapsed < CreditsFadeIn.GetFloat() )
	{
		// Fading in
		c[3] = m_fgColor[3] * elapsed / CreditsFadeIn.GetFloat();
	}
	else if ( elapsed < CreditsFadeIn.GetFloat() + CreditsHold.GetFloat() )
	{
		// Holding
		c[3] = m_fgColor[3];
	}
	else
	{
		// Fading out
		float fadeOutElapsed = elapsed - CreditsFadeIn.GetFloat() - CreditsHold.GetFloat();
		if ( fadeOutElapsed > CreditsFadeOut.GetFloat() )
		{
			m_startTime = 0.0f; // faded out completely
			return;
		}

		c[3] = m_fgColor[3] - m_fgColor[3] * fadeOutElapsed / CreditsFadeOut.GetFloat();
	}

	vgui::surface()->DrawSetTextFont( m_font );
	vgui::surface()->DrawSetTextColor( c );
	vgui::surface()->DrawSetTextPos( m_textX, m_textY );
	vgui::surface()->DrawUnicodeString( m_text );
}


//--------------------------------------------------------------------------------------------------------
