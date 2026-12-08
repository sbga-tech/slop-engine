// PersonalStatsSummary.cpp
// A summary of your personal stats, available during intial connection, and from the main menu
// Copyright (c) 2009 Turtle Rock Studios, Inc.

// cbase must be the first include file in a .cpp file!!!
#include "cbase.h"

#include "personalstatssummary.h"

#include "terrorshared.h"
#include "clientterrorplayer.h"
#include "backgroundpanel.h"
#include "clientterrorplayerresource.h"
#include "vgui/ilocalize.h"

#include "fmtstr.h"
#include "ienginevgui.h"
#include <vgui_controls/imagepanel.h>
#include <vgui/isurface.h>
#include "vgui_int.h"
#include <filesystem.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//--------------------------------------------------------------------------------------------------------
CPersonalStatsSummaryPanel *ThePersonalStatsSummaryPanel[ MAX_SPLITSCREEN_PLAYERS ];


//--------------------------------------------------------------------------------------------------------
CPersonalStatsSummaryPanel *PersonalStatsSummaryPanel( void )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int slot = GET_ACTIVE_SPLITSCREEN_SLOT();

	if ( NULL == ThePersonalStatsSummaryPanel[ slot ] )
	{
		ThePersonalStatsSummaryPanel[ slot ] = new CPersonalStatsSummaryPanel();
	}
	return ThePersonalStatsSummaryPanel[ slot ];
}


//--------------------------------------------------------------------------------------------------------
void DestroyPersonalStatsSummaryPanel( void )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int slot = GET_ACTIVE_SPLITSCREEN_SLOT();

	if ( NULL != ThePersonalStatsSummaryPanel[ slot ] )
	{
		delete ThePersonalStatsSummaryPanel[ slot ];
		ThePersonalStatsSummaryPanel[ slot ] = NULL;
	}
}

#define PERSONAL_STATS_SUMMARY_RESOURCE	"Resource/UI/PersonalStatSummary.res"

//--------------------------------------------------------------------------------------------------------
CPersonalStatsSummaryPanel::CPersonalStatsSummaryPanel() : vgui::EditablePanel( NULL, "PersonalStatsSummary", 
																			   vgui::scheme()->LoadSchemeFromFile( "Resource/ClientScheme.res", "ClientScheme" ) )
{
	m_pResourceKV = new KeyValues( PERSONAL_STATS_SUMMARY_RESOURCE );
	if ( m_pResourceKV )
	{
		m_pResourceKV->LoadFromFile( g_pFullFileSystem, PERSONAL_STATS_SUMMARY_RESOURCE );
	}
}


//--------------------------------------------------------------------------------------------------------
CPersonalStatsSummaryPanel::~CPersonalStatsSummaryPanel()
{
	if ( m_pResourceKV )
	{
		m_pResourceKV->deleteThis();
		m_pResourceKV = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
// Shows this dialog as a modal dialog
void CPersonalStatsSummaryPanel::ShowModal( void )
{
	SetParent( VGui_GetClientDLLRootPanel() );
	InvalidateLayout( false, true );
	SetVisible( true );
	MoveToFront();
}


//--------------------------------------------------------------------------------------------------------
void CPersonalStatsSummaryPanel::OnThink( void )
{
	if ( !engine->IsDrawingLoadingImage() && !engine->IsConnected() )
	{
		SetVisible( false );
	}
}


//--------------------------------------------------------------------------------------------------------
void CPersonalStatsSummaryPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	SetProportional( true );
	LoadControlSettings( PERSONAL_STATS_SUMMARY_RESOURCE, 0, m_pResourceKV );

	SetBackgroundImage( "background01" );

	BaseClass::ApplySchemeSettings( pScheme );
}


//--------------------------------------------------------------------------------------------------------
void CPersonalStatsSummaryPanel::SetBackgroundImage( const char *prefix )
{
	// set the background image
	ImagePanel *pImagePanel = dynamic_cast<ImagePanel *>( FindChildByName( "MainBackground" ) );
	if ( pImagePanel )
	{
		// determine if we're in widescreen or not and select the appropriate image
		int screenWide, screenTall;
		surface()->GetScreenSize( screenWide, screenTall );
		float aspectRatio = (float)screenWide/(float)screenTall;
		bool bIsWidescreen = aspectRatio >= 1.59f;

		CFmtStr path;
		if ( bIsWidescreen )
		{
			path.sprintf( "../console/%s_widescreen", prefix );
		}
		else
		{
			path.sprintf( "../console/%s", prefix );
		}

		pImagePanel->SetImage( path.Access() );
	}
}

//--------------------------------------------------------------------------------------------------------
void CPersonalStatsSummaryPanel::OnLoadedIntoGame( void )
{
	SetVisible( false );
}


//--------------------------------------------------------------------------------------------------------
void CPersonalStatsSummaryPanel::OnDisconnectedFromGame( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CPersonalStatsSummaryPanel::OnShownByGameUI( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CPersonalStatsSummaryPanel::OnProgressLevelName( const char *levelName )
{
	if ( !levelName )
	{
		SetBackgroundImage( "background01" );
	}

	if ( StringHasPrefix( levelName, "urban" ) && V_strlen( levelName ) > 7 && levelName[7] == 'a' )
	{
		SetBackgroundImage( "RooftopRun" );
	}
	else if ( StringHasPrefix( levelName, "urban" ) && V_strlen( levelName ) > 7 && levelName[7] == 'b' )
	{
		SetBackgroundImage( "UrbanUnderground" );
	}
	else if ( StringHasPrefix( levelName, "rural" ) && V_strlen( levelName ) > 7 && levelName[7] == 'a' )
	{
		SetBackgroundImage( "TrainTracks" );
	}
	else if ( StringHasPrefix( levelName, "rural" ) && V_strlen( levelName ) > 7 && levelName[7] == 'b' )
	{
		SetBackgroundImage( "SmallTown" );
	}
	else
	{
		SetBackgroundImage( "background01" );
	}
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND( personalstats, "Shows the player stats dialog" )
{
	PersonalStatsSummaryPanel()->ShowModal();
}


//--------------------------------------------------------------------------------------------------------
