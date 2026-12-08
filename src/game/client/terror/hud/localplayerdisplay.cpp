// TeamDisplay.cpp
// Copyright (c) 2007 Turtle Rock Studios, Inc.

// cbase must be the first include file in a .cpp file!!!
#include "cbase.h"

#include "localplayerdisplay.h"

#include "clientterrorplayerresource.h"
#include "transitioningplayer.h"
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include "utlvector.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

DECLARE_HUDELEMENT( CHudLocalPlayerDisplay );

//--------------------------------------------------------------------------------------------------------
CHudLocalPlayerDisplay::CHudLocalPlayerDisplay( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, pElementName )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( HIDEHUD_MISCSTATUS );

	ListenForGameEvent( "award_earned" );	

	m_localPlayer = new TeamDisplayPlayer( this, "LocalPlayer", true );
}


//--------------------------------------------------------------------------------------------------------
CHudLocalPlayerDisplay::~CHudLocalPlayerDisplay()
{
}


//--------------------------------------------------------------------------------------------------------
bool CHudLocalPlayerDisplay::IsPlayerVisible( int entIndex ) const
{
	if ( m_localPlayer && m_localPlayer->GetPlayerIndex() == entIndex )
	{
		return m_localPlayer->IsVisible();
	}

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudLocalPlayerDisplay::OnPlayerPanelDeleted( Panel *pDeletedPanel )
{
	if ( m_localPlayer == pDeletedPanel )
	{
		m_localPlayer = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
void CHudLocalPlayerDisplay::OnScreenSizeChanged(int iOldWide, int iOldTall)
{
	BaseClass::OnScreenSizeChanged(iOldWide, iOldTall);
	LoadControlSettings( "Resource/UI/HUD/LocalPlayerDisplay.res" );
}


//--------------------------------------------------------------------------------------------------------
bool CHudLocalPlayerDisplay::ShouldDraw( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	C_TerrorPlayer *localOrSpectatedPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();

	if ( !localPlayer || !localOrSpectatedPlayer )
		return false;

	if ( !CHudElement::ShouldDraw() )
		return false;

	int displayTeam = localPlayer->GetTeamNumber();
	if ( localPlayer->GetTeamNumber() == TEAM_SPECTATOR )
	{
		displayTeam = localOrSpectatedPlayer->GetTeamNumber();
	}
	if ( displayTeam != TEAM_SURVIVOR && displayTeam != TEAM_ZOMBIE )
	{
		displayTeam = TEAM_SURVIVOR;
	}

	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( playerResource && playerResource->IsConnected( localPlayer->entindex() ) )
	{
		if ( m_localPlayer )
		{
			m_localPlayer->SetPlayerData( displayTeam, localPlayer->entindex() );
		}
	}

	return ( m_localPlayer && m_localPlayer->IsValid() );
}

//--------------------------------------------------------------------------------------------------------
void CHudLocalPlayerDisplay::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	// load control settings...
	LoadControlSettings( "Resource/UI/HUD/LocalPlayerDisplay.res" );

	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetPaintBackgroundEnabled( false );
}

//--------------------------------------------------------------------------------------------------------
void CHudLocalPlayerDisplay::FireGameEvent( IGameEvent *event )
{
	if ( FStrEq(event->GetName(), "award_earned") )
	{
		int awardPlayerIndex = engine->GetPlayerForUserID( event->GetInt("userid") );
		AwardType award = (AwardType)(event->GetInt( "award" ));
		CBaseEntity *pSubject = NULL;
		int entidSubject = event->GetInt( "subjectentid" );
		if ( entidSubject )
		{
			pSubject = ClientEntityList().GetEnt( entidSubject );
		}
		if ( m_localPlayer && m_localPlayer->GetPlayerIndex() == awardPlayerIndex )
		{
			m_localPlayer->OnAwardEarned( award, pSubject );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CHudLocalPlayerDisplay::LevelInit( void )
{
	CHudElement::LevelInit();

	ResetLocalPlayer();
}


//--------------------------------------------------------------------------------------------------------
void CHudLocalPlayerDisplay::Init( void )
{
	CHudElement::Init();

	ResetLocalPlayer();
}


//--------------------------------------------------------------------------------------------------------
void CHudLocalPlayerDisplay::Reset( void )
{
	CHudElement::Reset();

	ResetLocalPlayer();
}

void CHudLocalPlayerDisplay::ResetLocalPlayer( void )
{
	if ( m_localPlayer )
	{
		m_localPlayer->SetPlayerData( TEAM_UNASSIGNED, -1 );
	}
}