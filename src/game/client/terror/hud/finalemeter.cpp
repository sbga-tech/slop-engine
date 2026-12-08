// Copyright 2005 Turtle Rock Studios, Inc.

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

//-----------------------------------------------------------------------------------------------------------------------------
class FinaleMeterBarPanel : public vgui::Panel
{
public:
	FinaleMeterBarPanel( vgui::Panel *parent, const char *panelName ) : vgui::Panel( parent, panelName )
	{
		m_percent = 0.0f;
		m_barColor = Color(255,255,255,255);
	}
	virtual void Paint( void );

	void SetPercent( float newPercent ){ m_percent = newPercent; }
	void SetColor( Color newcolor ){ m_barColor = newcolor; }

private:
	float m_percent;
	Color m_barColor;
};
//-----------------------------------------------------------------------------------------------------------------------------
class CHudFinaleMeter : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudFinaleMeter, vgui::EditablePanel );
	CHudFinaleMeter( const char *pElementName );

	virtual bool ShouldDraw( void );
	virtual void Paint( void );
	virtual void Init( void );
	virtual void FireGameEvent( IGameEvent *event );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void LevelInit( void );

private:
	void ResetFinale( void );

	bool m_inFinale;
	int m_totalRushes;
	int m_remainingRushes;

	FinaleMeterBarPanel *m_rescueBar;
};


//-----------------------------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT( CHudFinaleMeter )


//-----------------------------------------------------------------------------------------------------------------------------
CHudFinaleMeter::CHudFinaleMeter( const char *pElementName ) : CHudElement(pElementName), BaseClass(NULL, "HudFinaleMeter")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( HIDEHUD_MISCSTATUS );

	ResetFinale();

	m_rescueBar = new FinaleMeterBarPanel( this, "RescueBar");

	LoadControlSettings( "Resource/UI/HUD/FinaleMeter.res" );
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * reset state at round restart
 */
void CHudFinaleMeter::ResetFinale( void )
{
	m_inFinale = false;
	m_totalRushes = 0;
	m_remainingRushes = 0;
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudFinaleMeter::LevelInit( void )
{
	ResetFinale();
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudFinaleMeter::Init( void )
{
	// Finale meter has been disabled
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudFinaleMeter::FireGameEvent( IGameEvent *event )
{
	if ( !Q_stricmp( event->GetName(), "finale_start" ) )
	{
		m_inFinale = true;
		int rushes = MAX( 1, event->GetInt( "rushes" ) );
		m_remainingRushes = m_totalRushes = rushes;
		m_rescueBar->SetPercent( (float)m_remainingRushes/(float)m_totalRushes );
	}
	else if ( !Q_stricmp( event->GetName(), "finale_rush" ) )
	{
		--m_remainingRushes;
		m_rescueBar->SetPercent( (float)m_remainingRushes/(float)m_totalRushes );
	}
	else if ( !Q_stricmp( event->GetName(), "finale_win" ) )
	{
		m_remainingRushes = 0;
		m_rescueBar->SetPercent( (float)m_remainingRushes/(float)m_totalRushes );
	}
	else if ( !Q_stricmp( event->GetName(), "round_start" ) )
	{
		ResetFinale();
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudFinaleMeter::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/HUD/FinaleMeter.res" );

	BaseClass::ApplySchemeSettings( pScheme );
	SetBgColor( pScheme->GetColor( "TransparentLightBlack", Color( 0, 0, 0, 0 ) ) );
	m_rescueBar->SetColor( pScheme->GetColor( "BrightGray", Color( 255, 0, 0, 255 ) ) );
	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 1 );
	SetBorder( NULL );
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Only draw during the finale
 */
bool CHudFinaleMeter::ShouldDraw( void )
{
	return false; // m_inFinale && CHudElement::ShouldDraw();
}


//-----------------------------------------------------------------------------------------------------------------------------
Color ScaleColor( Color c, float percent )
{
	Color scaled = c;
	scaled[0] = clamp( c[0] * percent, 0, 255 );
	scaled[1] = clamp( c[1] * percent, 0, 255 );
	scaled[2] = clamp( c[2] * percent, 0, 255 );

	return scaled;
}


//-----------------------------------------------------------------------------------------------------------------------------
void DrawBar( int x1, int y1, int x2, int y2, Color c, float percent )
{
	int wide = x2 - x1;
	int tall = y2 - y1;

	vgui::surface()->DrawSetColor( c );

	if ( wide > tall )
	{
		x2 = x1 + wide * percent;
	}
	else
	{
		y1 = y1 + tall * (1 - percent);
	}
	vgui::surface()->DrawFilledRect( x1, y1, x2, y2 );

	if ( wide > 2 && tall > 2 && c.a() == 255 )
	{
		vgui::surface()->DrawSetColor( ScaleColor( c, 1.25 ) );
		vgui::surface()->DrawLine( x1, y1, x2, y1 );
		vgui::surface()->DrawLine( x1, y1, x1, y2 );

		vgui::surface()->DrawSetColor( ScaleColor( c, 0.75 ) );
		vgui::surface()->DrawLine( x1, y2, x2, y2 );
		vgui::surface()->DrawLine( x2, y1, x2, y2 );
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
void CHudFinaleMeter::Paint( void )
{
}


//-----------------------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------------------
void FinaleMeterBarPanel::Paint( void )
{
	int wide, tall;
	GetSize( wide, tall );
	DrawBar( 0, 0, wide, tall, m_barColor, m_percent);
}




