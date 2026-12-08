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

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------------------
class CHudAnnouncement : public vgui::Panel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudAnnouncement, vgui::Panel );
	CHudAnnouncement( const char *pElementName );

	virtual bool ShouldDraw( void );
	virtual void Init( void );
	virtual void FireGameEvent( IGameEvent *event );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

private:
	void Reset( void );

	CountdownTimer m_displayTimer;
	bool m_fading;
};


//-----------------------------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT( CHudAnnouncement )

//-----------------------------------------------------------------------------------------------------------------------------
CHudAnnouncement::CHudAnnouncement( const char *pElementName ) : CHudElement(pElementName), BaseClass(NULL, "HudAnnouncement")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( 0 );

	Reset();
}

//-----------------------------------------------------------------------------------------------------------------------------
/**
 * reset state at round restart
 */
void CHudAnnouncement::Reset( void )
{
	m_inFinale = false;
	m_totalRushes = 0;
	m_remainingRushes = 0;
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudAnnouncement::Init( void )
{
	ListenForGameEvent( "finale_start" );
	ListenForGameEvent( "finale_rush" );
	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "round_start" );
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudAnnouncement::FireGameEvent( IGameEvent *event )
{
	if ( !Q_stricmp( event->GetName(), "finale_start" ) )
	{
		m_inFinale = true;
		int rushes = max( 1, event->GetInt( "rushes" ) );
		m_remainingRushes = m_totalRushes = rushes;
	}
	else if ( !Q_stricmp( event->GetName(), "finale_rush" ) )
	{
		--m_remainingRushes;
	}
	else if ( !Q_stricmp( event->GetName(), "finale_win" ) )
	{
		m_remainingRushes = 0;
	}
	else if ( !Q_stricmp( event->GetName(), "round_start" ) )
	{
		ResetFinale();
	}
}

//-----------------------------------------------------------------------------------------------------------------------------
void CHudAnnouncement::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetBgColor( pScheme->GetColor( "TransparentLightBlack", Color( 0, 0, 0, 0 ) ) );
	m_barColor = pScheme->GetColor( "Orange", Color( 255, 0, 0, 255 ) );
}

//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Only draw during the finale
 */
bool CHudAnnouncement::ShouldDraw( void )
{
	return m_inFinale;
}

//-----------------------------------------------------------------------------------------------------------------------------

