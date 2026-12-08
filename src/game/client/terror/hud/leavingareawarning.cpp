//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "iclientmode.h"
#include "ienginevgui.h"
#include <vgui/ilocalize.h>
#include <vgui/isurface.h>
#include <vgui/ivgui.h>
#include <vgui_controls/editablepanel.h>
#include <vgui_controls/progressbar.h>
#include "clientterrorplayer.h"
#include "clientterrorplayerresource.h"
#include "leavingareawarning.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

DECLARE_HUDELEMENT( CHudLeavingAreaWarning );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudLeavingAreaWarning::CHudLeavingAreaWarning( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudLeavingAreaWarning" )
{
	m_bShowWarning = (bool)-1;
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( HIDEHUD_MISCSTATUS );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudLeavingAreaWarning::ApplySchemeSettings( IScheme *pScheme )
{
	// load control settings...
	LoadControlSettings( "resource/UI/LeavingAreaWarning.res" );

	BaseClass::ApplySchemeSettings( pScheme );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudLeavingAreaWarning::ShouldDraw( void )
{
	if ( !TerrorPlayerResource() )
		return false;

	bool show = TerrorPlayerResource()->IsWaitingForSurvivorTeamReady() &&
		TerrorPlayerResource()->GetTimeUntilSurvivorTeamIsReady() >= 0;

	if ( !show )
		return false;

	return CHudElement::ShouldDraw();
}

//--------------------------------------------------------------------------------------------------------
void CHudLeavingAreaWarning::OnTick( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
		return;

	if ( !TerrorPlayerResource() )
		return;

	bool bShow = true;

	if ( TerrorPlayerResource()->IsTeamFrozen() )
	{
		bShow = false;
	}
	else
	{
		float distanceSqr = localPlayer->GetAbsOrigin().DistToSqr( localPlayer->m_vecConstraintCenter );
		float innerConstraintDistance = localPlayer->m_flConstraintRadius - localPlayer->m_flConstraintWidth;
		if ( distanceSqr > ( innerConstraintDistance  * innerConstraintDistance ) )
		{
			bShow = !localPlayer->m_vecConstraintCenter.IsZero();
		}
		else
		{
			bShow = false;
		}
	}

	if ( bShow != m_bShowWarning )
	{
		m_bShowWarning = bShow;
		SetControlVisible( "Warning", bShow );
	}
}