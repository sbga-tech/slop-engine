//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

#include <vgui_controls/scalableimagepanel.h>
#include <vgui_controls/label.h>
#include <vgui_controls/imagepanel.h>
#include "readycountdown.h"
#include <keyvalues.h>
#include "clientterrorplayer.h"
#include "clientterrorplayerresource.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//--------------------------------------------------------------------------------------------------------
CReadyCountdown::CReadyCountdown( IViewPort *pViewPort ) : CTerrorViewportPanel( pViewPort, PANEL_READY_COUNTDOWN )
{
	m_pBackground = NULL;
	m_pBackgroundFill = NULL;
	m_pSeconds1 = NULL;
	m_pSeconds2 = NULL;
	m_pCountdown = NULL;
}


//--------------------------------------------------------------------------------------------------------
CReadyCountdown::~CReadyCountdown()
{
}


void CReadyCountdown::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings("Resource/UI/ReadyCountdown.res");
	BaseClass::ApplySchemeSettings( pScheme );

	m_pBackground = dynamic_cast< ScalableImagePanel* >( FindChildByName( "Background" ) );
	m_pBackgroundFill = dynamic_cast< ImagePanel* >( FindChildByName( "BackgroundFill" ) );
	m_pSeconds1 = dynamic_cast< Label* >( FindChildByName( "Seconds_1" ) );
	m_pSeconds2 = dynamic_cast< Label* >( FindChildByName( "Seconds_2" ) );
	m_pCountdown = dynamic_cast< Label* >( FindChildByName( "Countdown" ) );

	if ( m_pBackground && m_pBackgroundFill && m_pSeconds1 && m_pSeconds2 )
	{
		int nOriginalLabelWidth = m_pSeconds1->GetWide();

		m_pSeconds1->SizeToContents();
		m_pSeconds2->SizeToContents();

		int nSec1XPos, nSec1YPos, nSec1Wide, nSec1Tall;
		m_pSeconds1->GetBounds( nSec1XPos, nSec1YPos, nSec1Wide, nSec1Tall );

		int nSec2XPos, nSec2YPos, nSec2Wide, nSec2Tall;
		m_pSeconds2->GetBounds( nSec2XPos, nSec2YPos, nSec2Wide, nSec2Tall );

		int nNewLabelWidth = ( nSec1Wide >= nSec2Wide ) ? nSec1Wide : nSec2Wide;
		int nDifference = nNewLabelWidth - nOriginalLabelWidth;

		int nBgXPos, nBgYPos, nBgWide, nBgTall;
		m_pBackground->GetBounds( nBgXPos, nBgYPos, nBgWide, nBgTall );
		m_pBackground->SetBounds( nBgXPos, nBgYPos, nBgWide + nDifference, nBgTall );
		m_pBackgroundFill->SetBounds( nBgXPos, nBgYPos, nBgWide + nDifference, nBgTall );

		SetWide( nBgWide + nDifference );

		if ( GetParent() )
		{
			int nXPos, nYPos;
			GetPos( nXPos, nYPos );
			SetPos( ( GetParent()->GetWide() - GetWide() ) / 2, nYPos );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CReadyCountdown::Update( void )
{
	if ( !TerrorPlayerResource() )
		return;

	if ( TerrorPlayerResource()->IsWaitingForSurvivorTeamReady() )
	{
		if ( m_pBackground && m_pBackground->IsVisible() )
		{
			m_pBackground->SetVisible( false );
		}

		if ( m_pBackgroundFill && m_pBackgroundFill->IsVisible() )
		{
			m_pBackgroundFill->SetVisible( false );
		}

		if ( m_pSeconds1 && m_pSeconds1->IsVisible() )
		{
			m_pSeconds1->SetVisible( false );
		}

		if ( m_pSeconds2 && m_pSeconds2->IsVisible() )
		{
			m_pSeconds2->SetVisible( false );
		}

		if ( m_pCountdown && m_pCountdown->IsVisible() )
		{
			m_pCountdown->SetVisible( false );
		}

		return;
	}

	bool bShow = TerrorPlayerResource()->GetRoundSetupTimeRemaining() >= 0;

	if ( m_pBackground && m_pBackground->IsVisible() != bShow )
	{
		m_pBackground->SetVisible( bShow );
	}

	if ( m_pBackgroundFill && m_pBackgroundFill->IsVisible() != bShow )
	{
		m_pBackgroundFill->SetVisible( bShow );
	}

	if ( m_pSeconds1 && m_pSeconds1->IsVisible() != bShow )
	{
		m_pSeconds1->SetVisible( bShow );
	}

	if ( m_pSeconds2 && m_pSeconds2->IsVisible() != bShow )
	{
		m_pSeconds2->SetVisible( bShow );
	}

	if ( m_pCountdown )
	{
		if ( m_pCountdown->IsVisible() != bShow )
		{
			m_pCountdown->SetVisible( bShow );
		}

		if ( bShow )
		{
			m_pCountdown->SetText( VarArgs( "%d", TerrorPlayerResource()->GetRoundSetupTimeRemaining() ) );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
bool CReadyCountdown::NeedsUpdate( void )
{
	return true;
}


//--------------------------------------------------------------------------------------------------------
void CReadyCountdown::ShowPanel( bool bShow )
{
	if ( BaseClass::IsVisible() == bShow )
		return;

	SetVisible( bShow );
	SetMouseInputEnabled( false );
	SetKeyBoardInputEnabled( false );

	if ( bShow )
	{
		InvalidateLayout( false, true );
	}
}