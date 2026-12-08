//--------------------------------------------------------------------------------------------------------
// Copyright 2008 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "hudelement.h"
#include "iclientmode.h"
#include "vgui/iimage.h"
#include "vgui/isurface.h"

#include "terrorshared.h"
#include "clientterrorplayer.h"
#include "clientterrorplayerresource.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar director_show_intensity( "director_show_intensity", "0", FCVAR_CHEAT );
ConVar DirectorIntensityThreshold( "director_intensity_threshold", "0.9", FCVAR_CHEAT | FCVAR_REPLICATED );

//--------------------------------------------------------------------------------------------------------
class CHudIntensityGraph : public CHudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CHudIntensityGraph, vgui::Panel );
	CHudIntensityGraph( const char *pElementName );

	virtual bool ShouldDraw( void );
	virtual void Paint( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void ApplySettings(KeyValues *inResourceData);

private:
	vgui::IImage *m_portrait[NUM_SURVIVOR_CHARACTERS];
	vgui::HFont m_hFont;
};


//--------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT( CHudIntensityGraph )


//--------------------------------------------------------------------------------------------------------
CHudIntensityGraph::CHudIntensityGraph( const char *pElementName ) : CHudElement(pElementName), BaseClass(NULL, "HudIntensityGraph")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
}


//--------------------------------------------------------------------------------------------------------
void CHudIntensityGraph::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetBgColor( pScheme->GetColor( "TransparentLightBlack", Color( 0, 0, 0, 0 ) ) );
	SetPaintBackgroundEnabled( true );
	SetBorder( NULL );

#if defined(L4D2_SURVIVORS)
	m_portrait[SURVIVOR_GAMBLER] = vgui::scheme()->GetImage( "s_panel_gambler", true );
	m_portrait[SURVIVOR_COACH] = vgui::scheme()->GetImage( "s_panel_coach", true );
	m_portrait[SURVIVOR_MECHANIC] = vgui::scheme()->GetImage( "s_panel_mechanic", true );
	m_portrait[SURVIVOR_PRODUCER] = vgui::scheme()->GetImage( "s_panel_producer", true );
#else
#endif

	m_hFont = pScheme->GetFont( "default", true );
}

//--------------------------------------------------------------------------------------------------------
void CHudIntensityGraph::ApplySettings(KeyValues *inResourceData)
{
	BaseClass::ApplySettings(inResourceData);
	if ( IsX360() )
		SetPos( 100, 100 );
}

//--------------------------------------------------------------------------------------------------------
bool CHudIntensityGraph::ShouldDraw( void )
{
	return director_show_intensity.GetBool() && CHudElement::ShouldDraw();
}


//--------------------------------------------------------------------------------------------------------
extern Color ScaleColor( Color c, float percent );
extern void DrawBar( int x1, int y1, int x2, int y2, Color c, float percent );


//--------------------------------------------------------------------------------------------------------
void CHudIntensityGraph::Paint( void )
{
	int wide, tall;
	GetSize( wide, tall );

	int horizGap = XRES( 4 );
	int vertGap = YRES( 4 );

	const wchar_t *tempo = L"";
	C_TerrorPlayerResource *pr = TerrorPlayerResource();
	if ( pr )
	{
		switch( pr->GetTempoState() )
		{
		case C_TerrorPlayerResource::BUILD_UP:
			tempo = L"BUILD_UP";
			break;
		case C_TerrorPlayerResource::SUSTAIN_PEAK:
			tempo = L"SUSTAIN_PEAK";
			break;
		case C_TerrorPlayerResource::PEAK_FADE:
			tempo = L"PEAK_FADE";
			break;
		case C_TerrorPlayerResource::RELAX:
			tempo = L"RELAX";
			break;
		}
	}
	int textWide, textTall;
	vgui::surface()->GetTextSize( m_hFont, tempo, textWide, textTall );

	int barWide = (wide - horizGap * 5) / 4;
	int barTall = tall - vertGap * 4 - barWide - textTall;

	for ( int i=0; i<NUM_SURVIVOR_CHARACTERS; ++i )
	{
		C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetPlayerByCharacter( (SurvivorCharacterType)i );
		bool isAlive = pPlayer && pPlayer->IsAlive();
		float intensity = (pPlayer) ? pPlayer->GetIntensity() : 0.0f;

		// background
		int x = horizGap + (horizGap + barWide)*i;
		int y = vertGap;
		DrawBar( x, y, x + barWide, y + barTall, Color( 32, 32, 32, 192 ), 1.0f );

		// intensity
		if ( isAlive )
		{
			float intensityColorScale = intensity * 0.75f;
			if ( intensity >= DirectorIntensityThreshold.GetFloat() )
			{
				intensityColorScale = intensity;
			}
			Color c( 255 * intensityColorScale, 255 * (1-intensityColorScale), 0, 255 );

			intensity = MAX( 0.02, intensity );	// make sure some intensity shows up
			DrawBar( x, y, x + barWide, y + barTall, c, intensity );
		}

		// headshot
		if ( m_portrait[i] )
		{
			y = vertGap * 2 + barTall;
			m_portrait[i]->SetPos( x, y );
			m_portrait[i]->SetSize( barWide, barWide );
			m_portrait[i]->Paint();
		}
	}

	// Director state
	int x = (wide - textWide) / 2;
	int y = tall - vertGap - textTall;
	vgui::surface()->DrawSetTextFont( m_hFont );
	vgui::surface()->DrawSetTextPos( x, y );
	vgui::surface()->DrawSetTextColor( Color( 255, 255, 255, 255 ) );
	vgui::surface()->DrawPrintText( tempo, wcslen( tempo ) );
}


//--------------------------------------------------------------------------------------------------------
