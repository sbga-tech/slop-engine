//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Hud element to display progress for scavenge item collection
//
//=============================================================================//

#include "cbase.h"
#include "fmtstr.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "vgui/ivgui.h"
#include "vgui_controls/circularprogressbar.h"
#include "terrorgamerules.h"
#include "scavengeprogress.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


DECLARE_HUDELEMENT_FLAGS( CHudScavengeProgress, HUDELEMENT_SS_FULLSCREEN_ONLY );


//--------------------------------------------------------------------------------------------------------
// HUD element to show progress when collecting scavenge items
//--------------------------------------------------------------------------------------------------------
CHudScavengeProgress::CHudScavengeProgress( const char *pElementName ) : BaseClass( NULL, "HudScavengeProgress" ), CHudElement( pElementName )
{
	vgui::Panel *pParent = GetFullscreenClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( 0 );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 250 );

	m_bShowScavengeProgress = false;

	ListenForGameEvent( "server_spawn" );
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeProgress::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	LoadControlSettings( "Resource/UI/HUD/HudScavengeProgress.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	m_nScavengeItemsCollected = 0;
	m_nScavengeItemsGoal = 0;
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeProgress::LevelInit( void )
{
	m_nScavengeItemsCollected = 0;
	m_nScavengeItemsGoal = 0;
	m_bFinaleInProgress = false;
	m_bShowScavengeProgress = false;
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeProgress::ShowScavengeProgress( bool bShow )
{
	m_bShowScavengeProgress = bShow;
}

//--------------------------------------------------------------------------------------------------------
bool CHudScavengeProgress::ShouldDraw( void )
{
	return m_bShowScavengeProgress && CHudElement::ShouldDraw();
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeProgress::FireGameEvent( IGameEvent *event )
{
	const char *eventname = event->GetName();
	if ( !eventname || !eventname[0] )
		return;

	if ( FStrEq( eventname, "server_spawn" ) )
	{
		LevelInit();
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeProgress::OnTick( void )
{
	// Always show the score of the survivor team
	int nScavengeItemsCollected = TerrorGameRules() ? TerrorGameRules()->GetScavengeTeamScore( TEAM_SURVIVOR ) : 0;
	SetScavengeItemsCollected( nScavengeItemsCollected );

	int nScavengeItemsGoal = TerrorGameRules() ? TerrorGameRules()->GetScavengeItemsGoal() : 0;
	SetScavengeItemsGoal( nScavengeItemsGoal );
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeProgress::SetScavengeItemsCollected( int nItemsCollected )
{
	if ( nItemsCollected != m_nScavengeItemsCollected )
	{
		m_nScavengeItemsCollected = nItemsCollected;
		OnScavengeItemsCollectedChanged();
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeProgress::SetScavengeItemsGoal( int nItemsGoal )
{
	if ( nItemsGoal != m_nScavengeItemsGoal )
	{
		m_nScavengeItemsGoal = nItemsGoal;
		OnScavengeItemsGoalChanged();
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeProgress::OnScavengeItemsCollectedChanged( void )
{
	SetControlString( "ItemsCollectedDigits", CFmtStr( "%d", m_nScavengeItemsCollected ) );

	if ( ShouldDraw() && m_nScavengeItemsCollected > 0 )
	{
		// Play an exciting sound
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Scavenge.point_scored" );
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeProgress::OnScavengeItemsGoalChanged( void )
{
	SetControlString( "ItemsGoalDigits", CFmtStr( "%d", m_nScavengeItemsGoal ) );
}
