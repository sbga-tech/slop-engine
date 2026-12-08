//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "vingamechapterselect.h"
#include "vfooterpanel.h"
#include "engineinterface.h"
#include "vdropdownmenu.h"

#include "vhybridbutton.h"
#include "vgamesettings.h"
#include "vgui_controls/imagepanel.h"
#include "vgui/ilocalize.h"
#include "gameui_util.h"
#include "fmtstr.h"
#include "smartptr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;

//=============================================================================
InGameChapterSelect::InGameChapterSelect(Panel *parent, const char *panelName):
	BaseClass(parent, panelName, false, true)
{
	SetDeleteSelfOnClose(true);
	SetProportional( true );

	SetUpperGarnishEnabled(true);
	SetLowerGarnishEnabled(true);

	CL4DFooterPanel *footer = L4D360UI::CL4DBasePanel::GetSingleton().GetFooterPanel();
	if ( footer )
	{
		footer->SetButtons( FB_ABUTTON | FB_BBUTTON, FF_AB_ONLY, true );
		footer->SetButtonText( FB_ABUTTON, "#L4D360UI_Select" );
		footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Cancel" );
	}

	GameUI().PreventEngineHideGameUI();

	memset( m_chCampaign, 0, sizeof( m_chCampaign ) );
	m_nChapter = 0;
}

//=============================================================================
InGameChapterSelect::~InGameChapterSelect()
{
	GameUI().AllowEngineHideGameUI();
}

//=============================================================================
void InGameChapterSelect::PaintBackground()
{
	Panel *pDrpChapter = FindChildByName( "DrpChapter" );
	bool bChapter = ( pDrpChapter && pDrpChapter->IsEnabled() );
	
	char const *szTitle = bChapter ? "#L4D360UI_ChapterSelect_Title" : "#L4D360UI_ChangeScenario";
	char const *szTip = bChapter ? "#L4D360UI_ChapterSelect_Description" : "#L4D360UI_ChangeScenario_Tip";
	
	BaseClass::DrawDialogBackground( szTitle, NULL, szTip, NULL, NULL, true );
}

//=============================================================================
void InGameChapterSelect::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundEnabled( true );

	// Determine current game settings
	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

	char const *szGameMode = pGameSettings->GetString( "Game/mode", "coop" );

	if ( !GameModeIsSingleChapter( szGameMode ) )
		pGameSettings->SetInt( "Game/chapter", 1 );

	// Get mission and campaign info
	KeyValues *pInfoMission = NULL;
	KeyValues *pInfoChapter = g_pIMatchExtL4D->GetMapInfo( pGameSettings, &pInfoMission );

	// Check if this is a custom mission?
	if ( pInfoMission && !pInfoMission->GetBool( "BuiltIn" ) )
		pInfoChapter = pInfoMission = NULL;	// trigger to use another builtin mission

	if ( !pInfoMission || !pInfoChapter )
	{
		KeyValues *pAllMissions = g_pIMatchExtL4D->GetAllMissions();
		for ( pInfoMission = pAllMissions ? pAllMissions->GetFirstTrueSubKey() : NULL;
			  pInfoMission; pInfoMission = pInfoMission->GetNextTrueSubKey() )
		{
			if ( !pInfoMission->GetBool( "BuiltIn" ) )
				continue;

			pInfoChapter = pInfoMission->FindKey( CFmtStr( "Modes/%s/1", szGameMode ) );
			if ( pInfoChapter )
				break;
		}
	}

	Assert( pInfoMission && pInfoChapter );

	// set the dropdowns
	DropDownMenu *pMissionDropDown = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpMission" ) );
	DropDownMenu *pChapterDropDown = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpChapter" ) );
	if( pMissionDropDown && pChapterDropDown ) //missions change what the available campaigns are, we should listen on that flyout as well
	{
		pMissionDropDown->SetFlyout( CFmtStr( "FlmMission%s", g_pIMatchExtL4D->GetGameModeInfo( szGameMode )->GetString( "base", szGameMode ) ) );

		if ( pInfoMission && pInfoChapter )
		{
			pMissionDropDown->SetCurrentSelection( CFmtStr( "cmd_campaign_%s", pInfoMission->GetString( "Name" ) ) );
			Q_strncpy( m_chCampaign, pInfoMission->GetString( "Name" ), ARRAYSIZE( m_chCampaign ) );

			// Set this after setting the mission dropdown, as that will default the chapter to the first in the campaign
			pChapterDropDown->SetCurrentSelection( CFmtStr( "#L4D360UI_Chapter_%d", pInfoChapter->GetInt( "chapter" ) ) );
			m_nChapter = pInfoChapter->GetInt( "chapter" );
		}

		FlyoutMenu *flyout = pMissionDropDown->GetCurrentFlyout();
		if( flyout )
		{
			flyout->CloseMenu( NULL );
		}

		flyout = pChapterDropDown->GetCurrentFlyout();
		if( flyout )
		{
			flyout->CloseMenu( NULL );
		}

		if ( m_ActiveControl )
		{
			m_ActiveControl->NavigateFrom( );
		}
		pMissionDropDown->NavigateTo();
		m_ActiveControl = pMissionDropDown;

		// Chapters are directly selectable only in some game modes
		pChapterDropDown->SetEnabled( GameModeIsSingleChapter( szGameMode ) );
	}

	SetPaintBackgroundEnabled( true );
	SetupAsDialogStyle();
}

//=============================================================================
void InGameChapterSelect::Activate()
{
	BaseClass::Activate();
}

static void OnConfirmSelectMission()
{
	InGameChapterSelect *pWnd = ( InGameChapterSelect * ) CL4DBasePanel::GetSingleton().GetWindow( WT_INGAMECHAPTERSELECT );
	if ( !pWnd )
		return;

	pWnd->PostMessage( pWnd, new KeyValues( "OnMissionSelectConfirmed" ) );
}

void InGameChapterSelect::MsgOnMissionSelectConfirmed()
{
	InitiateVote( false );
}

void InGameChapterSelect::InitiateVote( bool bConfirmation )
{
	KeyValues *pNewSelectedMissionItem = g_pIMatchExtL4D->GetAllMissions()->FindKey( m_chCampaign );
	// Validate that other people have this DLC if this is a DLC
	if ( bConfirmation && *m_chCampaign && pNewSelectedMissionItem && pNewSelectedMissionItem->GetUint64( "dlcmask" ) )
	{
		// Walk over all the session members and count how many don't have this DLC
		uint64 nDlcMask = pNewSelectedMissionItem->GetUint64( "dlcmask" );
		int numPlayersMissingDlc = 0;
		
		IMatchSession *pMatchSession = g_pMatchFramework->GetMatchSession();
		KeyValues *pSessionSettings = pMatchSession ? pMatchSession->GetSessionSettings() : NULL;

		for ( int im = 0, numMachines = pSessionSettings->GetInt( "members/numMachines" ); im < numMachines; ++ im )
		{
			KeyValues *pMachine = pSessionSettings->FindKey( CFmtStr( "members/machine%d", im ) );
			if ( !pMachine )
				continue;

			uint64 nMachineMask = pMachine->GetUint64( "dlcmask" );
			if ( ( nMachineMask & nDlcMask ) != nDlcMask )
				numPlayersMissingDlc += pMachine->GetInt( "numPlayers" );
		}

		if ( numPlayersMissingDlc )
		{
			// Show them a confirmation prompt
			GenericConfirmation* confirmation = 
				static_cast<GenericConfirmation*>( CL4DBasePanel::GetSingleton().OpenWindow( WT_GENERICCONFIRMATION, this, false ) );
			GenericConfirmation::Data_t data;
			data.bCancelButtonEnabled = true;
			data.bOkButtonEnabled = true;
			data.pfnOkCallback = OnConfirmSelectMission;
			data.pWindowTitle = pNewSelectedMissionItem->GetString( "displaytitle" );
			CFmtStr sFmt( "#LobbyConfirm_DLC_PlayersDontHave_%d", numPlayersMissingDlc > 3 ? 0 : numPlayersMissingDlc );
			data.pMessageText = sFmt;
			confirmation->SetUsageData( data );
			return;
		}
	}

	// -
	// Initiate the vote then
	// -
	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

	if ( !GameModeIsSingleChapter( pGameSettings->GetString( "Game/mode" ) ) )
		m_nChapter = 1;

	pGameSettings->SetString( "Game/campaign", m_chCampaign );
	pGameSettings->SetInt( "Game/chapter", m_nChapter );

	char const *szVoteCommand = "ChangeChapter";

	int iUser = GetGameUIActiveSplitScreenPlayerSlot();
	GAMEUI_ACTIVE_SPLITSCREEN_PLAYER_GUARD( iUser );

	Panel *pDrpChapter = FindChildByName( "DrpChapter" );
	if ( !pDrpChapter || !pDrpChapter->IsEnabled() )
	{
		szVoteCommand = "ChangeMission";
		m_nChapter = 1;

		engine->ClientCmd( CFmtStr( "callvote %s %s;", szVoteCommand, m_chCampaign ) );
	}
	else if ( KeyValues *pInfoMap = g_pIMatchExtL4D->GetMapInfo( pGameSettings ) )
	{
		engine->ClientCmd( CFmtStr( "callvote %s %s;", szVoteCommand, pInfoMap->GetString( "map" ) ) );
	}

	GameUI().AllowEngineHideGameUI();
	engine->ClientCmd_Unrestricted( "gameui_hide" );
	Close();
}

void InGameChapterSelect::OnMissionSelected( char const *szMissionItem )
{
	static bool s_bPreventReentry = false;
	if ( s_bPreventReentry )
		return;
	CAutoPushPop< bool > autoPreventReentry( s_bPreventReentry, true );

	if ( !Q_stricmp( szMissionItem, m_chCampaign ) )
		return;	// Setting to same mission

	DropDownMenu *pMissionDropDown = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpMission" ) );

	// Validate that the campaign being selected is not requiring dlc
	KeyValues *pNewSelectedMissionItem = g_pIMatchExtL4D->GetAllMissions()->FindKey( szMissionItem );
	if ( *szMissionItem && pNewSelectedMissionItem && pNewSelectedMissionItem->GetInt( "dlcrequired" ) )
	{
		char const *szPreviousMission = m_chCampaign;
		pMissionDropDown->SetCurrentSelection( CFmtStr( "cmd_campaign_%s", szPreviousMission ) );

		// Show them a confirmation prompt
		GenericConfirmation* confirmation = 
			static_cast<GenericConfirmation*>( CL4DBasePanel::GetSingleton().OpenWindow( WT_GENERICCONFIRMATION, this, false ) );

		CUIGameData::Get()->PrepareDlcRequiredMessageData( confirmation, "Join", pNewSelectedMissionItem->GetInt( "dlcrequired" ) );
		return;
	}

	Q_strncpy( m_chCampaign, szMissionItem, ARRAYSIZE( m_chCampaign ) );

	// Determine current game settings
	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );
	if ( !pGameSettings )
		return;

	if( pMissionDropDown ) //we should become a listener for events pertaining to the mission flyout
	{
		FlyoutMenu* missionFlyout = pMissionDropDown->GetCurrentFlyout();
		if( missionFlyout )
		{
			missionFlyout->SetListener( this );
			if ( vgui::Button *pAddonBtn = missionFlyout->FindChildButtonByCommand( "cmd_addoncampaign" ) )
			{
				pAddonBtn->SetEnabled( false );
			}

			// If it is a listen server, then obtain the listen host
			// and DLC masks allowed on that host
			uint64 uiDlcMaskOnServer = ~0ull;
			IMatchSession *pMatchSession = g_pMatchFramework->GetMatchSession();
			KeyValues *pMatchSessionSettings = pMatchSession ? pMatchSession->GetSessionSettings() : NULL;
			if ( !Q_stricmp( "listen", pMatchSessionSettings->GetString( "server/server" ) ) )
			{
				uiDlcMaskOnServer = pMatchSessionSettings->GetUint64( "members/machine0/dlcmask" );
			}

			// Disable all other campaigns that cannot be used for a vote
			for ( int k = 0, kNum = missionFlyout->GetChildCount(); k < kNum; ++ k )
			{
				Panel *child = missionFlyout->GetChild( k );
				if ( L4D360HybridButton* button = dynamic_cast< L4D360HybridButton* >( child ) )
				{
					if ( const char* commandValue = button->GetCommand()->GetString( "command", NULL ) )
					{
						if ( char const *szMissionName = StringAfterPrefix( commandValue, "cmd_campaign_" ) )
						{
							pGameSettings->SetString( "Game/campaign", szMissionName );
							pGameSettings->SetInt( "Game/chapter", 1 );
							KeyValues *pMissionInfo = NULL;
							KeyValues *pChapterInfo = g_pIMatchExtL4D->GetMapInfo( pGameSettings, &pMissionInfo );

							bool bMustDisable = false;
							// If it is a listen server and the host doesn't have the
							// required DLC for the mission, then it will be disabled
							uint64 uiMissionDlcMask = pMissionInfo->GetUint64( "dlcmask" );
							if ( ( uiDlcMaskOnServer & uiMissionDlcMask ) != uiMissionDlcMask )
								 bMustDisable = true;

							if ( bMustDisable || !pChapterInfo || !pMissionInfo )
							{
								button->SetEnabled( false );
							}
						}
					}
				}
			}
		}
	}

	DropDownMenu *pChapterDropDown = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpChapter" ) );
	if( pChapterDropDown ) //missions change what the available campaigns are, we should listen on that flyout as well
	{
		pGameSettings->SetString( "Game/campaign", m_chCampaign );
		UpdateChapterFlyout( pGameSettings, this, pChapterDropDown );

		// Chapters are directly selectable only in some game modes
		pChapterDropDown->SetEnabled( GameModeIsSingleChapter( pGameSettings->GetString( "Game/mode" ) ) );

		m_nChapter = 1;
		CFmtStr strSelection( "#L4D360UI_Chapter_%d", m_nChapter );
		pChapterDropDown->SetCurrentSelection( strSelection );
		UpdateChapterImage( m_chCampaign, m_nChapter );
	}
}

//=============================================================================
void InGameChapterSelect::OnCommand(const char *command)
{
	if ( const char* szMissionItem = StringAfterPrefix( command, "cmd_campaign_" ) )
	{
		OnMissionSelected( szMissionItem );
	}
	else if ( char const *szChapterSelected = StringAfterPrefix( command, "#L4D360UI_Chapter_" ) )
	{
		m_nChapter = atoi( szChapterSelected );
		UpdateChapterImage( m_chCampaign, m_nChapter );
	}
	else if ( !Q_stricmp( command, "Select" ) )
	{
		InitiateVote();
	}	
	else if ( !Q_strcmp( command, "Cancel" ) )
	{
		GameUI().AllowEngineHideGameUI();
		engine->ClientCmd_Unrestricted("gameui_hide");
		Close();
	}
}

void InGameChapterSelect::OnNotifyChildFocus( vgui::Panel* child )
{
	if ( !child )
	{
		return;
	}

	if ( L4D360HybridButton* button = dynamic_cast< L4D360HybridButton* >( child ) )
	{
		if ( const char* commandValue = button->GetCommand()->GetString( "command", NULL ) )
		{
			if ( char const *szMission = StringAfterPrefix( commandValue, "cmd_campaign_" ) )
			{
				UpdateChapterImage( szMission, 0 );
			}
			else if ( char const *szChapterIdx = StringAfterPrefix( commandValue, "#L4D360UI_Chapter_" ) )
			{
				UpdateChapterImage( m_chCampaign, atoi( szChapterIdx ) );
			}
			else if ( !Q_stricmp( "cmd_addoncampaign", commandValue ) )
			{
				UpdateChapterImage( NULL, 0, "maps/unknown" );
			}
		}
	}
}

void InGameChapterSelect::OnFlyoutMenuClose( vgui::Panel* flyTo )
{
	UpdateChapterImage( m_chCampaign, m_nChapter );
}

void InGameChapterSelect::OnFlyoutMenuCancelled()
{
	UpdateChapterImage( m_chCampaign, m_nChapter );
}

void InGameChapterSelect::UpdateChapterImage( char const *szMission, int nChapter, char const *szForceImage /* = NULL */ )
{
	vgui::ImagePanel* imgLevelImage = dynamic_cast< vgui::ImagePanel* >( FindChildByName( "ImgLevelImage" ) );
	if( !imgLevelImage )
		return;
	
	if ( szForceImage )
	{
		imgLevelImage->SetImage( szForceImage );
		return;
	}

	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );
	if ( !pGameSettings )
		return;

	if ( szMission )
		pGameSettings->SetString( "Game/campaign", szMission );

	if ( nChapter && GameModeIsSingleChapter( pGameSettings->GetString( "Game/mode" ) ) )
		pGameSettings->SetInt( "Game/chapter", nChapter );
	else
		pGameSettings->SetInt( "Game/chapter", 0 );

	KeyValues *pMissionInfo = NULL;
	if ( KeyValues *pMapInfo = GetMapInfoRespectingAnyChapter( pGameSettings, &pMissionInfo ) )
	{
		imgLevelImage->SetImage( pMapInfo->GetString( "image" ) );
	}
	else
	{
		imgLevelImage->SetImage( "maps/any" );
	}
}
