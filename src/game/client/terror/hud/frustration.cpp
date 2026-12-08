// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "hud_numericdisplay.h"
#include "iclientmode.h"
#include "clientterrorplayer.h"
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

//--------------------------------------------------------------------------------------------------------
extern Color ScaleColor( Color c, float percent );
extern void DrawBar( int x1, int y1, int x2, int y2, Color c, float percent );
ConVar ZombieFrustrationBlinkPercent( "z_frustration_blink_percent", "0.75", FCVAR_CHEAT );
ConVar ZombieFrustrationBlinkRate( "z_frustration_blink_rate", "10", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
class CFrustrationMeterBarPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CFrustrationMeterBarPanel, vgui::Panel );

public:
	CFrustrationMeterBarPanel( vgui::Panel *parent, const char *panelName ) : vgui::Panel( parent, panelName )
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

	CPanelAnimationVar( bool, m_bEastAligned, "east_aligned", "1" );
};


//--------------------------------------------------------------------------------------------------------
class CHudFrustrationMeter : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudFrustrationMeter, vgui::EditablePanel );

public:
	CHudFrustrationMeter( const char *pElementName );

	virtual bool ShouldDraw( void );
	virtual void Paint( void );
	virtual void Init( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void LevelInit( void );

private:
	void UpdateFrustrationBar( void );

	CFrustrationMeterBarPanel *m_frustrationBar;
};


//--------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT( CHudFrustrationMeter )


//--------------------------------------------------------------------------------------------------------
CHudFrustrationMeter::CHudFrustrationMeter( const char *pElementName ) : CHudElement(pElementName), BaseClass(NULL, "HudFrustrationMeter")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( HIDEHUD_MISCSTATUS );
	SetProportional( true );

	m_frustrationBar = new CFrustrationMeterBarPanel( this, "FrustrationBar");

	LoadControlSettings( "Resource/UI/HUD/FrustrationMeter.res" );
}


//--------------------------------------------------------------------------------------------------------
void CHudFrustrationMeter::LevelInit( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CHudFrustrationMeter::Init( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CHudFrustrationMeter::UpdateFrustrationBar( void )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();
	if ( !player )
		return;

	float frustrationPercent = player->GetFrustration() * 0.01f;
	m_frustrationBar->SetPercent( 1.0f - frustrationPercent );
	Color c( 255, 255, 255, 255 );

	if ( frustrationPercent >= ZombieFrustrationBlinkPercent.GetFloat() )
	{
		for ( int i=0; i<3; ++i )
		{
			c[i] = c[i] * ( 0.5f + 0.5f * sinf( gpGlobals->curtime * ZombieFrustrationBlinkRate.GetFloat() ) );
		}
	}

	m_frustrationBar->SetColor( c );
}


//--------------------------------------------------------------------------------------------------------
void CHudFrustrationMeter::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/HUD/FrustrationMeter.res" );
	BaseClass::ApplySchemeSettings( pScheme );
}


//--------------------------------------------------------------------------------------------------------
bool CHudFrustrationMeter::ShouldDraw( void )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	return player &&
		player->GetFrustration() > 0.0f &&
		player->IsAlive() &&
		player->IsA( ZOMBIE_TANK ) &&
		player->GetBurnPercent() == 0.0f &&
		!player->IsIncapacitated() &&
		CHudElement::ShouldDraw();
}


//--------------------------------------------------------------------------------------------------------
void CHudFrustrationMeter::Paint( void )
{
	UpdateFrustrationBar();
}


//--------------------------------------------------------------------------------------------------------
void CFrustrationMeterBarPanel::Paint( void )
{
	int wide, tall;
	GetSize( wide, tall );
	vgui::surface()->DrawSetColor( m_barColor );
	vgui::surface()->DrawOutlinedRect( 0, 0, wide, tall );

	if ( m_bEastAligned )
	{
		int xStart = 2 + ( ( wide - 3 ) * ( 1.0 - m_percent ) );
		DrawBar ( xStart, 2, wide - 3, tall - 3, m_barColor, 1.0 );
	}
	else
	{
		DrawBar( 2, 2, wide - 3, tall - 3, m_barColor, m_percent );
	}
}


//--------------------------------------------------------------------------------------------------------


