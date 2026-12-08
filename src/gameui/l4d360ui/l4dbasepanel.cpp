//========= Copyright  1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "l4dbasepanel.h"

#include "./gameui/igameui.h"
#include "ienginevgui.h"
#include "engine/ienginesound.h"
#include "engineinterface.h"
#include "tier0/dbg.h"
#include "ixboxsystem.h"
#include "gameui_interface.h"
#include "game/client/igameclientexports.h"
#include "gameui/igameconsole.h"
#include "inputsystem/iinputsystem.h"
#include "filesystem.h"
#include "filesystem/ixboxinstaller.h"

#ifdef _X360
	#include "xbox/xbox_launch.h"
#endif // _X360

// L4D360UI High-level windows
#include "vtransitionscreen.h"
#include "vachievements.h"
#include "vaddonassociation.h"
#include "vaddons.h"
#include "vattractscreen.h"
#include "vaudio.h"
#include "vaudiovideo.h"
#include "../l4d360ui/vblogpost.h"
#include "vcloud.h"
#include "vcontrolleroptions.h"
#include "vcontrolleroptionsbuttons.h"
#include "vcontrolleroptionssticks.h"
#include "vdownloads.h"
#include "vfoundgames.h"
#include "vfoundgroupgames.h"
#include "vfoundpublicgames.h"
#include "vgamelobby.h"
#include "vgameoptions.h"
#include "vgamesettings.h"
#include "vgenericconfirmation.h"
#include "vgenericwaitscreen.h"
#include "../l4d360ui/vgetlegacydata.h"
#include "vingamedifficultyselect.h"
#include "vingamemainmenu.h"
#include "vingamechapterselect.h"
#include "vingamekickplayerlist.h"
#include "vkeyboardmouse.h"
#include "vvoteoptions.h"
#include "vloadingprogress.h"
#include "vmainmenu.h"
#include "vmultiplayer.h"
#include "voptions.h"
#include "vsignindialog.h"
#include "vfooterpanel.h"
#include "vpasswordentry.h"
#include "vvideo.h"
#include "vsteamcloudconfirmation.h"
#include "vcustomcampaigns.h"
#include "vdownloadcampaign.h"
#include "vscriptedmodes.h"
#include "vleaderboard.h"
#include "gameconsole.h"
#include "vgui/isystem.h"
#include "vgui/isurface.h"
#include "vgui/ilocalize.h"
#include "vgui_controls/animationcontroller.h"
#include "gameui_util.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imesh.h"
#include "tier0/icommandline.h"
#include "fmtstr.h"
#include "smartptr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------

#if !defined( NO_STEAM )
extern IWorkshop *workshop;
#endif // !NO_STEAM

using namespace L4D360UI;
using namespace vgui;

//setup in GameUI_Interface.cpp
extern class IMatchSystem *matchsystem;
extern const char *COM_GetModDirectory( void );
extern IGameConsole *IGameConsole();

//=============================================================================
CL4DBasePanel* CL4DBasePanel::m_CFactoryBasePanel = 0;

#ifndef _CERT
#ifdef _X360
ConVar ui_l4d_debug( "ui_l4d_debug", "1" );
#else
ConVar ui_l4d_debug( "ui_l4d_debug", "0", FCVAR_RELEASE );
#endif
int UI_IsDebug()
{
	return (*(int *)(&ui_l4d_debug)) ? ui_l4d_debug.GetInt() : 0;
}
#endif

#if defined( _X360 )
static void InstallStatusChanged( IConVar *pConVar, const char *pOldValue, float flOldValue )
{
	// spew out status
	if ( ((ConVar *)pConVar)->GetBool() && g_pXboxInstaller )
	{
		g_pXboxInstaller->SpewStatus();
	}
}
ConVar xbox_install_status( "xbox_install_status", "0", 0, "Show install status", InstallStatusChanged );
#endif

// Use for show demos to force the correct campaign poster
ConVar demo_campaign_name( "demo_campaign_name", "L4D2C5", FCVAR_DEVELOPMENTONLY, "Short name of campaign (i.e. L4D2C5), used to show correct poster in demo mode." );

ConVar ui_lobby_noresults_create_msg_time( "ui_lobby_noresults_create_msg_time", "2.5", FCVAR_DEVELOPMENTONLY );

//=============================================================================
CL4DBasePanel::CL4DBasePanel(): BaseClass(0, "CL4DBasePanel"),
	m_bClosingAllWindows( false ),
	m_lastActiveUserId( 0 )
{
#if !defined( _X360 ) && !defined( NOSTEAM )
	// Set Steam overlay position
	if ( steamapicontext && steamapicontext->SteamUtils() )
	{
		steamapicontext->SteamUtils()->SetOverlayNotificationPosition( k_EPositionTopRight );
	}

	// Set special DLC parameters mask
	static ConVarRef mm_dlcs_mask_extras( "mm_dlcs_mask_extras" );
	if ( mm_dlcs_mask_extras.IsValid() && steamapicontext && steamapicontext->SteamUtils() )
	{
		int iDLCmask = mm_dlcs_mask_extras.GetInt();

		// Low Violence and Germany (or bordering countries) = CS.GUNS
		char const *cc = steamapicontext->SteamUtils()->GetIPCountry();
		char const *ccGuns = ":DE:DK:PL:CZ:AT:CH:FR:LU:BE:NL:";
		if ( engine->IsLowViolence() && Q_stristr( ccGuns, CFmtStr( ":%s:", cc ) ) )
		{
			iDLCmask |= ( 1 << L4D2_DLC_NUMBER_CSGUNS );
		}

		// Left 4 Dead 2 PreOrder DLC AppId Ownership = BAT
		if ( steamapicontext->SteamApps()->BIsSubscribedApp( 565 ) )
		{
			iDLCmask |= ( 1 << L4D2_DLC_NUMBER_BAT );
		}

		mm_dlcs_mask_extras.SetValue( iDLCmask );
	}

#endif

	MakePopup( false );

	Assert(m_CFactoryBasePanel == 0);
	m_CFactoryBasePanel = this;

	g_pVGuiLocalize->AddFile( "Resource/l4d360ui_%language%.txt");
	g_pVGuiLocalize->AddFile( "Resource/l4d360ui_tu_%language%.txt" );

	m_LevelLoading = false;
	
	for ( int k = 0; k < WPRI_COUNT; ++ k )
	{
		m_ActiveWindow[k] = WT_NONE;
	}

	// delay 3 frames before doing activation on initialization
	// needed to allow engine to exec startup commands (background map signal is 1 frame behind) 
	m_DelayActivation = 3;

	m_UIScheme = vgui::scheme()->LoadSchemeFromFileEx( 0, "resource/L4D360UIScheme.res", "L4D360UIScheme" );
	SetScheme( m_UIScheme );

	// Only one user on the PC, so set it now
	SetLastActiveUserId( IsPC() ? 0 : -1 );

	// Precache critical font characters for the 360, dampens severity of these runtime i/o hitches
	IScheme *pScheme = vgui::scheme()->GetIScheme( m_UIScheme );
	m_hDefaultFont = pScheme->GetFont( "Default", true );
	vgui::surface()->PrecacheFontCharacters( m_hDefaultFont, NULL );
	vgui::surface()->PrecacheFontCharacters( pScheme->GetFont( "DefaultBold", true ), NULL );
	vgui::surface()->PrecacheFontCharacters( pScheme->GetFont( "DefaultLarge", true ), NULL );
	vgui::surface()->PrecacheFontCharacters( pScheme->GetFont( "FrameTitle", true ), NULL );

#ifdef _X360
	x360_audio_english.SetValue( XboxLaunch()->GetForceEnglish() );
#endif

	m_FooterPanel = new CL4DFooterPanel( this, "FooterPanel" );
	m_hOptionsDialog = NULL;

	m_bWarmRestartMode = false;
	m_ExitingFrameCount = 0;

	m_flBlurScale = 0;
	m_flLastBlurTime = 0;

	// Background movie
	m_VideoHandle = s_InvalidVideoHandle;
	m_pMovieMaterial = NULL;
	m_flU0 = m_flV0 = m_flU1 = m_flV1 = 0.0f;
	m_bMovieFailed = false;

	m_iBackgroundImageID = -1;
	m_iFadeToBackgroundImageID = -1;
	m_iProductImageID = -1;

	m_backgroundMusic = "";
	m_nBackgroundMusicGUID = 0;
	m_bFadeMusicUp = false;

	m_flMovieFadeInTime = 0;
	m_iMovieTransitionImage = 0;
	m_nProductImageWide = 0;
	m_nProductImageTall = 0;

#if !defined( NO_STEAM )
	m_bAddOnsCollected = false;
	m_bAddOnsLoaded = false;
	m_pCurrentAddOnDownload = NULL;
	m_pWorkshopDownloadPanel = new CL4DWorkshopDownPanel( this, "WorkshopDownloadPanel" );
#endif // !NO_STEAM

	// Subscribe to event notifications
	g_pMatchFramework->GetEventsSubscription()->Subscribe( this );
}

//=============================================================================
CL4DBasePanel::~CL4DBasePanel()
{
	// Unsubscribe from event notifications
	g_pMatchFramework->GetEventsSubscription()->Unsubscribe( this );

	if ( m_FooterPanel )
	{
//		delete m_FooterPanel;
		m_FooterPanel->MarkForDeletion();
		m_FooterPanel = NULL;
	}	
#if !defined( NO_STEAM )
	if ( m_pWorkshopDownloadPanel )
	{
		m_pWorkshopDownloadPanel->MarkForDeletion();
		m_pWorkshopDownloadPanel = NULL;
	}
#endif

	Assert(m_CFactoryBasePanel == this);
	m_CFactoryBasePanel = 0;

	// Free our movie resources
	ShutdownBackgroundMovie();

	surface()->DestroyTextureID( m_iBackgroundImageID );
	surface()->DestroyTextureID( m_iFadeToBackgroundImageID );
	surface()->DestroyTextureID( m_iProductImageID );

	// Shutdown UI game data
	CUIGameData::Shutdown();
}

//=============================================================================
CL4DBasePanel& CL4DBasePanel::GetSingleton()
{
	Assert(m_CFactoryBasePanel != 0);
	return *m_CFactoryBasePanel;
}

//=============================================================================
CL4DBasePanel* CL4DBasePanel::GetSingletonPtr()
{
	return m_CFactoryBasePanel;
}

//=============================================================================
void CL4DBasePanel::ReloadScheme()
{
}

//=============================================================================
CL4DFrame* CL4DBasePanel::OpenWindow(const WINDOW_TYPE & wt, CL4DFrame * caller, bool hidePrevious, KeyValues *pParameters)
{
	CL4DFrame *newNav = m_Frames[ wt ].Get();
	bool setActiveWindow = true;

	// Window priority is used to track which windows are visible at all times
	// it is used to resolve the situations when a game requests an error box to popup
	// while a loading progress bar is active.
	// Windows with a higher priority force all other windows to get hidden.
	// After the high-priority window goes away it falls back to restore the low priority windows.
	WINDOW_PRIORITY nWindowPriority = WPRI_NORMAL;

	switch ( wt )
	{
	case WT_PASSWORDENTRY:
		setActiveWindow = false;
		break;
	}

	switch ( wt )
	{
	case WT_GENERICWAITSCREEN:
		nWindowPriority = WPRI_WAITSCREEN;
		break;
	case WT_GENERICCONFIRMATION:
		nWindowPriority = WPRI_MESSAGE;
		break;
	case WT_LOADINGPROGRESSBKGND:
		nWindowPriority = WPRI_BKGNDSCREEN;
		break;
	case WT_LOADINGPROGRESS:
		nWindowPriority = WPRI_LOADINGPLAQUE;
		break;
	case WT_PASSWORDENTRY:
		nWindowPriority = WPRI_TOPMOST;
		break;
	case WT_TRANSITIONSCREEN:
		nWindowPriority = WPRI_TOPMOST;
		break;
	}

	if ( !newNav )
	{
		switch ( wt )
		{
		case WT_ACHIEVEMENTS:
			m_Frames[wt] = new Achievements(this, "Achievements");
			break;

		case WT_AUDIO:
			m_Frames[wt] = new Audio(this, "Audio");
			break;

		case WT_AUDIOVIDEO:
			m_Frames[wt] = new AudioVideo(this, "AudioVideo");
			break;

		case WT_CLOUD:
#if defined( _X360 )
			// not for xbox
			Assert( 0 );
			break;
#else
			m_Frames[wt] = new Cloud(this, "Cloud");
#endif
			break;

		case WT_CONTROLLER:
			m_Frames[wt] = new ControllerOptions(this, "ControllerOptions");
			break;

		case WT_CONTROLLER_STICKS:
			m_Frames[wt] = new ControllerOptionsSticks(this, "ControllerOptionsSticks");
			break;

		case WT_CONTROLLER_BUTTONS:
			m_Frames[wt] = new ControllerOptionsButtons(this, "ControllerOptionsButtons");
			break;

		case WT_DOWNLOADS:
#if defined( _X360 )
			// not for xbox
			Assert( 0 );
			break;
#else
			m_Frames[wt] = new Downloads(this, "Downloads");
#endif
			break;

		case WT_GAMELOBBY:
			m_Frames[wt] = new GameLobby(this, "GameLobby");
			break;

		case WT_GAMEOPTIONS:
			m_Frames[wt] = new GameOptions(this, "GameOptions");
			break;

		case WT_GAMESETTINGS:
			m_Frames[wt] = new GameSettings(this, "GameSettings");
			break;

		case WT_GENERICCONFIRMATION:
			m_Frames[wt] = new GenericConfirmation(this, "GenericConfirmation");
			break;

		case WT_INGAMEDIFFICULTYSELECT:
			m_Frames[wt] = new InGameDifficultySelect(this, "InGameDifficultySelect");
			break;

		case WT_INGAMEMAINMENU:
			m_Frames[wt] = new InGameMainMenu(this, "InGameMainMenu");
			break;

		case WT_INGAMECHAPTERSELECT:
			m_Frames[wt] = new InGameChapterSelect(this, "InGameChapterSelect");
			break;

		case WT_INGAMEKICKPLAYERLIST:
			m_Frames[wt] = new InGameKickPlayerList(this, "InGameKickPlayerList");
			break;

		case WT_VOTEOPTIONS:
			m_Frames[wt] = new VoteOptions(this, "VoteOptions");
			break;

		case WT_KEYBOARDMOUSE:
#if defined( _X360 )
			// not for xbox
			Assert( 0 );
			break;
#else
			m_Frames[wt] = new KeyboardMouse(this, "KeyboardMouse");
#endif
			break;

		case WT_LOADINGPROGRESSBKGND:
			m_Frames[wt] = new LoadingProgress( this, "LoadingProgress", LoadingProgress::LWT_BKGNDSCREEN );
			break;

		case WT_LOADINGPROGRESS:
			m_Frames[wt] = new LoadingProgress( this, "LoadingProgress", LoadingProgress::LWT_LOADINGPLAQUE );
			break;

		case WT_MAINMENU:
			m_Frames[wt] = new MainMenu(this, "MainMenu");
			break;

		case WT_MULTIPLAYER:
			m_Frames[wt] = new Multiplayer(this, "Multiplayer");
			break;

		case WT_OPTIONS:
			m_Frames[wt] = new Options(this, "Options");
			break;

		case WT_SIGNINDIALOG:
			m_Frames[wt] = new SignInDialog(this, "SignInDialog");
			break;

		case WT_GENERICWAITSCREEN:
			m_Frames[ wt ] = new GenericWaitScreen( this, "GenericWaitScreen" );
			break;

		case WT_PASSWORDENTRY:
			m_Frames[ wt ] = new PasswordEntry( this, "PasswordEntry" );
			break;

		case WT_ATTRACTSCREEN:
			m_Frames[ wt ] = new CAttractScreen( this, "AttractScreen" );
			break;

		case WT_ALLGAMESEARCHRESULTS:
			m_Frames[ wt ] = new FoundGames( this, "FoundGames" );
			break;

		case WT_FOUNDPUBLICGAMES:
			m_Frames[ wt ] = new FoundPublicGames( this, "FoundPublicGames" );
			break;

		case WT_TRANSITIONSCREEN:
			m_Frames[wt] = new CTransitionScreen( this, "TransitionScreen" );
			break;

		case WT_VIDEO:
			m_Frames[wt] = new Video(this, "Video");
			break;

		case WT_STEAMCLOUDCONFIRM:
#if defined( _X360 )
			// not for xbox
			Assert( 0 );
			break;
#else
			m_Frames[wt] = new SteamCloudConfirmation(this, "SteamCloudConfirmation");
#endif
			break;

		case WT_STEAMGROUPSERVERS:
			m_Frames[ wt ] = new FoundGroupGames( this, "FoundGames" );
			break;

		case WT_CUSTOMCAMPAIGNS:
#if defined( _X360 )
			// not for xbox
			Assert( 0 );
			break;
#else
			m_Frames[ wt ] = new CustomCampaigns( this, "CustomCampaigns" );
#endif
			break;

		case WT_SCRIPTEDMODES:
#if defined( _X360 )
			// not for xbox
			Assert( 0 );
			break;
#else
			m_Frames[ wt ] = new ScriptedModes( this, "ScriptedModes" );
#endif
			break;

		case WT_DOWNLOADCAMPAIGN:
#if defined( _X360 )
			// not for xbox
			Assert( 0 );
			break;
#else
			m_Frames[ wt ] = new DownloadCampaign( this, "DownloadCampaign" );
#endif
			break;

		case WT_LEADERBOARD:
			m_Frames[ wt ] = new Leaderboard( this );
			break;

		case WT_BLOGPOST:
			m_Frames[ wt ] = new BlogPost( this );
			break;

		case WT_ADDONS:
#if defined( _X360 )
			// not for xbox
			Assert( 0 );
			break;
#else
			m_Frames[wt] = new Addons( this, "Addons" );
#endif
			break;

		case WT_ADDONASSOCIATION:
#if defined( _X360 )
			// not for xbox
			Assert( 0 );
			break;
#else
			m_Frames[wt] = new AddonAssociation( this, "AddonAssociation" );
#endif
			break;

		case WT_GETLEGACYDATA:
#if defined( _X360 )
			// not for xbox
			Assert( 0 );
			break;
#else
			m_Frames[wt] = new GetLegacyData( this, "GetLegacyData" );
#endif
			break;

		default:
			Assert( false );	// unknown window type
			break;
		}

		//
		// Finish setting up the window
		//

		newNav = m_Frames[wt].Get();
		if ( !newNav )
			return NULL;

		newNav->SetWindowPriority( nWindowPriority );
		newNav->SetWindowType(wt);
		newNav->SetVisible( false );
	}

	newNav->SetDataSettings( pParameters );

	if (setActiveWindow)
	{
		m_ActiveWindow[ nWindowPriority ] = wt;
		newNav->AddActionSignalTarget(this);
		newNav->SetCanBeActiveWindowType(true);
	}
	else if ( nWindowPriority == WPRI_MESSAGE )
	{
		m_ActiveWindow[ nWindowPriority ] = wt;
	}

	//
	// Now the window has been created, set it up
	//

	if ( UI_IsDebug() && (wt != WT_LOADINGPROGRESS) )
	{
		Msg( "[L4DUI] OnOpen( `%s`, caller = `%s`, hidePrev = %d, setActive = %d, wt=%d, wpri=%d )\n",
			newNav->GetName(), caller ? caller->GetName() : "<NULL>", int(hidePrevious),
			int( setActiveWindow ), wt, nWindowPriority );
		KeyValuesDumpAsDevMsg( pParameters, 1 );
	}

	newNav->SetNavBack(caller);

	if (hidePrevious && caller != 0)
	{
		caller->SetVisible( false );
	}
	else if (caller != 0)
	{
		caller->FindAndSetActiveControl();
		//caller->SetAlpha(128);
	}

	// Check if a higher priority window is open
	if ( GetActiveWindowPriority() > newNav->GetWindowPriority() )
	{
		if ( UI_IsDebug() )
		{
			CL4DFrame *pOther = m_Frames[ GetActiveWindowType() ].Get();
			Warning( "[L4DUI] OpenWindow: Another window %p`%s` is having priority %d, deferring `%s`!\n",
				pOther, pOther ? pOther->GetName() : "<<null>>",
				GetActiveWindowPriority(), newNav->GetName() );
		}

		// There's a higher priority window that was open at the moment,
		// hide our window for now, it will get restored later.
		// newNav->SetVisible( false );
	}
	else
	{
		newNav->InvalidateLayout(false, false);
		newNav->OnOpen();
	}

	if ( UI_IsDebug() && (wt != WT_LOADINGPROGRESS) )
	{
		DbgShowCurrentUIState();
	}

	return newNav;
}

//=============================================================================
CL4DFrame * CL4DBasePanel::GetWindow( const WINDOW_TYPE& wt )
{
	return m_Frames[wt].Get();
}

//=============================================================================
WINDOW_TYPE CL4DBasePanel::GetActiveWindowType()
{
	for ( int k = WPRI_COUNT; k -- > 0; )
	{
		if ( m_ActiveWindow[ k ] != WT_NONE )
		{
			CL4DFrame *pFrame = m_Frames[ m_ActiveWindow[k] ].Get();
			if ( !pFrame || !pFrame->IsVisible() )
				continue;
			
			return m_ActiveWindow[ k ];
		}
	}
	return WT_NONE;
}

//=============================================================================
WINDOW_PRIORITY CL4DBasePanel::GetActiveWindowPriority()
{
	for ( int k = WPRI_COUNT; k -- > 0; )
	{
		if ( m_ActiveWindow[ k ] != WT_NONE )
		{
			CL4DFrame *pFrame = m_Frames[ m_ActiveWindow[k] ].Get();
			if ( !pFrame || !pFrame->IsVisible() )
				continue;

			return WINDOW_PRIORITY(k);
		}
	}
	return WPRI_NONE;
}

//=============================================================================
void CL4DBasePanel::SetActiveWindow( CL4DFrame * frame )
{
	if( !frame )
		return;
	
	m_ActiveWindow[ frame->GetWindowPriority() ] = frame->GetWindowType();

	if ( GetActiveWindowPriority() > frame->GetWindowPriority() )
	{
		if ( UI_IsDebug() )
		{
			CL4DFrame *pOther = m_Frames[ GetActiveWindowType() ].Get();
			Warning( "[L4DUI] SetActiveWindow: Another window %p`%s` is having priority %d, deferring `%s`!\n",
				pOther, pOther ? pOther->GetName() : "<<null>>",
				GetActiveWindowPriority(), frame->GetName() );
		}

		// frame->SetVisible( false );
	}
	else
	{
		frame->OnOpen();
	}
}

//=============================================================================
void CL4DBasePanel::OnFrameClosed( WINDOW_PRIORITY pri, WINDOW_TYPE wt )
{
	if ( UI_IsDebug() )
	{
		Msg( "[L4DUI] CL4DBasePanel::OnFrameClosed( %d, %d )\n", pri, wt );
		DbgShowCurrentUIState();
	}

	// Mark the frame that just closed as NULL so that nobody could find it
	m_Frames[wt] = NULL;

	if ( m_bClosingAllWindows )
	{
		if ( UI_IsDebug() )
		{
			Msg( "[L4DUI] Closing all windows\n" );
		}
		return;
	}

	if( pri <= WPRI_NORMAL )
		return;

	for ( int k = 0; k < WPRI_COUNT; ++ k )
	{
		if ( m_ActiveWindow[k] == wt )
			m_ActiveWindow[k] = WT_NONE;
	}

	//
	// We only care to resurrect windows of lower priority when
	// higher priority windows close
	//

	for ( int k = WPRI_COUNT; k -- > 0; )
	{
		if ( m_ActiveWindow[ k ] == WT_NONE )
			continue;

		CL4DFrame *pFrame = m_Frames[ m_ActiveWindow[k] ].Get();
		if ( !pFrame )
			continue;

		// pFrame->AddActionSignalTarget(this);

		pFrame->InvalidateLayout(false, false);
		pFrame->OnOpen();
		pFrame->SetVisible( true );
		pFrame->Activate();

		if ( UI_IsDebug() )
		{
			Msg( "[L4DUI] CL4DBasePanel::OnFrameClosed( %d, %d ) -> Activated `%s`, pri=%d\n",
				pri, wt, pFrame->GetName(), pFrame->GetWindowPriority() );
			DbgShowCurrentUIState();
		}

		return;
	}
}

void CL4DBasePanel::DbgShowCurrentUIState()
{
	if ( UI_IsDebug() < 2 )
		return;

	Msg( "[L4DUI] Priorities WT: " );
	for ( int i = 0; i < WPRI_COUNT; ++ i )
	{
		Msg( " %d ", m_ActiveWindow[i] );
	}
	Msg( "\n" );
	for ( int i = 0; i < WT_WINDOW_COUNT; ++ i )
	{
		CL4DFrame *pFrame = m_Frames[i].Get();
		if ( pFrame )
		{
			Msg( "        %2d. `%s` pri%d vis%d\n",
				i, pFrame->GetName(), pFrame->GetWindowPriority(), pFrame->IsVisible() );
		}
		else
		{
			Msg( "        %2d. NULL\n", i );
		}
	}
}

bool CL4DBasePanel::IsLevelLoading()
{
	return m_LevelLoading;
}

//=============================================================================
void CL4DBasePanel::CloseAllWindows( int ePolicyFlags )
{
	CAutoPushPop< bool > auto_m_bClosingAllWindows( m_bClosingAllWindows, true );

	if ( UI_IsDebug() )
	{
		Msg( "[L4DUI] CL4DBasePanel::CloseAllWindows( 0x%x )\n", ePolicyFlags );
	}

	// make sure we also close any active flyout menus that might be hanging out.
	FlyoutMenu::CloseActiveMenu();

	for (int i = 0; i < WT_WINDOW_COUNT; ++i)
	{
		CL4DFrame *pFrame = m_Frames[i].Get();
		if ( !pFrame )
			continue;

		int nPriority = pFrame->GetWindowPriority();

		switch ( nPriority )
		{
		case WPRI_LOADINGPLAQUE:
			if ( !(ePolicyFlags & CLOSE_POLICY_EVEN_LOADING) )
			{
				if ( UI_IsDebug() )
				{
					Msg( "[L4DUI] CL4DBasePanel::CloseAllWindows() - Keeping loading type %d of priority %d.\n", i, nPriority );
				}

				continue;
				m_ActiveWindow[ WPRI_LOADINGPLAQUE ] = WT_NONE;
			}
			break;

		case WPRI_MESSAGE:
			if ( !(ePolicyFlags & CLOSE_POLICY_EVEN_MSGS) )
			{
				if ( UI_IsDebug() )
				{
					Msg( "[L4DUI] CL4DBasePanel::CloseAllWindows() - Keeping msgbox type %d of priority %d.\n", i, nPriority );
				}

				continue;
				m_ActiveWindow[ WPRI_MESSAGE ] = WT_NONE;
			}
			break;

		case WPRI_BKGNDSCREEN:
			if ( ePolicyFlags & CLOSE_POLICY_KEEP_BKGND )
			{
				if ( UI_IsDebug() )
				{
					Msg( "[L4DUI] CL4DBasePanel::CloseAllWindows() - Keeping bkgnd type %d of priority %d.\n", i, nPriority );
				}

				continue;
				m_ActiveWindow[ WPRI_BKGNDSCREEN ] = WT_NONE;
			}
			break;
		}

		// Close the window
		pFrame->Close();
		m_Frames[i] = NULL;
	}

	if ( UI_IsDebug() )
	{
		Msg( "[L4DUI] After close all windows:\n" );
		DbgShowCurrentUIState();
	}

	m_ActiveWindow[ WPRI_NORMAL ] = WT_NONE;
}

#if defined( _X360 ) && defined( _DEMO )
void CL4DBasePanel::OnDemoTimeout()
{
	if ( !engine->IsInGame() && !engine->IsConnected() && !engine->IsDrawingLoadingImage() )
	{
		// exit is terminal and unstoppable
		StartExitingProcess( false );
	}
	else
	{
		engine->ExecuteClientCmd( "disconnect" );
	}
}
#endif

bool CL4DBasePanel::ActivateBackgroundEffects()
{
	// PC needs to keep start music, can't loop MP3's
	if ( IsPC() && !IsBackgroundMusicPlaying() )
	{
		StartBackgroundMusic( 1.0f );
		m_bFadeMusicUp = false;
	}

	// bring up the video if we haven't before
	if ( m_VideoHandle == s_InvalidVideoHandle )
	{
		if ( !InitBackgroundMovie() )
		{
			// couldn't start movie, don't do the music either
			return false;
		}
		
		if ( IsX360() && !IsBackgroundMusicPlaying() )
		{
			// only xbox's fades non-playing music up
			m_bFadeMusicUp = StartBackgroundMusic( 0 );
		}
		else
		{
			m_bFadeMusicUp = false;
		}

		m_flMovieFadeInTime = 0;
	}

	return true;
}

//=============================================================================
void CL4DBasePanel::OnGameUIActivated()
{
	if ( UI_IsDebug() )
	{
		Msg( "[L4DUI] CL4DBasePanel::OnGameUIActivated( delay = %d )\n", m_DelayActivation );
	}

	if ( m_DelayActivation )
	{
		return;
	}

	COM_TimestampedLog( "CL4DBasePanel::OnGameUIActivated()" );

#if defined( _X360 )
	if ( !engine->IsInGame() && !engine->IsConnected() && !engine->IsDrawingLoadingImage() )
	{
#if defined( _DEMO )
		if ( engine->IsDemoExiting() )
		{
			// just got activated, maybe from a disconnect
			// exit is terminal and unstoppable
			SetVisible( true );
			StartExitingProcess( false );
			return;
		}
#endif
		if ( !GameUI().IsInLevel() && !GameUI().IsInBackgroundLevel() )
		{
			// not using a background map
			// start the menu movie and music now, as the main menu is about to open
			// these are very large i/o operations on the xbox
			// they must occur before the installer takes over the DVD
			// otherwise the transfer rate is so slow and we sync stall for 10-15 seconds
			ActivateBackgroundEffects();
		}
		// the installer runs in the background during the main menu
		g_pXboxInstaller->Start();

#if defined( _DEMO )
		// ui valid can now adhere to demo timeout rules
		engine->EnableDemoTimeout( true );
#endif
	}
#endif

	SetVisible( true );

	// This is terrible, why are we directing the window that we open when we are only trying to activate the UI?
	if ( WT_GAMELOBBY == GetActiveWindowType() )
	{
		return;
	}
	else if ( !IsX360() && WT_LOADINGPROGRESS == GetActiveWindowType() )
	{
		// Ignore UI activations when loading poster is up
		return;
	}
	else if ( ( !m_LevelLoading && !engine->IsConnected() ) || GameUI().IsInBackgroundLevel() )
	{
		bool bForceReturnToFrontScreen = false;
		WINDOW_TYPE wt = GetActiveWindowType();
		switch ( wt )
		{
		default:
			break;
		case WT_NONE:
		case WT_INGAMEMAINMENU:
		case WT_GENERICCONFIRMATION:
			// bForceReturnToFrontScreen = !g_pMatchFramework->GetMatchmaking()->ShouldPreventOpenFrontScreen();
			bForceReturnToFrontScreen = true; // this used to be some magic about mid-disconnecting-states on PC...
			break;
		}
		if ( !IsPC() || bForceReturnToFrontScreen )
		{
			OpenFrontScreen();
		}
	}
	else if ( engine->IsConnected() && !m_LevelLoading )
	{
		CL4DFrame *pInGameMainMenu = m_Frames[ WT_INGAMEMAINMENU ].Get();

		if ( !pInGameMainMenu || !pInGameMainMenu->IsAutoDeleteSet() )
		{
			// Prevent in game menu from opening if it already exists!
			// It might be hiding behind a modal window that needs to keep focus
			OpenWindow( WT_INGAMEMAINMENU, 0 );
		}
	}
}

//=============================================================================
void CL4DBasePanel::OnGameUIHidden()
{
	if ( UI_IsDebug() )
	{
		Msg( "[L4DUI] CL4DBasePanel::OnGameUIHidden()\n" );
	}

#if defined( _X360 )
	// signal the installer to stop
	g_pXboxInstaller->Stop();
#endif

// 	// We want to check here if we have any pending message boxes and
// 	// if so, then we cannot just simply destroy all the UI elements
// 	for ( int k = WPRI_NORMAL + 1; k < WPRI_LOADINGPLAQUE; ++ k )
// 	{
// 		WINDOW_TYPE wt = m_ActiveWindow[k];
// 		if ( wt != WT_NONE )
// 		{
// 			Msg( "[L4DUI] CL4DBasePanel::OnGameUIHidden() - not destroying UI because of wt %d pri %d\n",
// 				wt, k );
// 			return;
// 		}
// 	}

	SetVisible(false);
	
	// Notify the options dialog that game UI is closing
	if ( m_hOptionsDialog.Get() )
	{
		PostMessage( m_hOptionsDialog.Get(), new KeyValues( "GameUIHidden" ) );
	}

	// Notify the in game menu that game UI is closing
	CL4DFrame *pInGameMainMenu = GetWindow( WT_INGAMEMAINMENU );
	if ( pInGameMainMenu )
	{
		PostMessage( pInGameMainMenu, new KeyValues( "GameUIHidden" ) );
	}

	// Close achievements
	if ( CL4DFrame *pFrame = GetWindow( WT_ACHIEVEMENTS ) )
	{
		pFrame->Close();
	}

	// Free the movie resouces
	ShutdownBackgroundMovie();
}

void CL4DBasePanel::OpenFrontScreen()
{
	WINDOW_TYPE frontWindow = WT_NONE;
#ifdef _X360
	// make sure we are in the startup menu.
	if ( !GameUI().IsInBackgroundLevel() )
	{
		engine->ClientCmd( "startupmenu" );
	}

	if ( g_pMatchFramework->GetMatchSession() )
	{
		Warning( "CL4DBasePanel::OpenFrontScreen during active game ignored!\n" );
		return;
	}

	if( XBX_GetNumGameUsers() > 0 )
	{
		if ( CL4DFrame *pAttractScreen = GetWindow( WT_ATTRACTSCREEN ) )
		{
			frontWindow = WT_ATTRACTSCREEN;
		}
		else
		{
			frontWindow = WT_MAINMENU;
		}
	}
	else
	{
		frontWindow = WT_ATTRACTSCREEN;
	}
#else
	frontWindow = WT_MAINMENU;
#endif // _X360

	if( frontWindow != WT_NONE )
	{
		if( GetActiveWindowType() != frontWindow )
		{
			CloseAllWindows();
			OpenWindow( frontWindow, NULL );
		}
	}
}

//-----------------------------------------------------------------------------
void CL4DBasePanel::DisplayHudPanel( vgui::Panel* hudPanel )
{
	hudPanel->SetParent(this);
	hudPanel->InvalidateLayout(false, true);
	hudPanel->SetVisible(true);
}

//=============================================================================
void CL4DBasePanel::RunFrame()
{
	if ( s_NavLock > 0 )
	{
		--s_NavLock;
	}

	GetAnimationController()->UpdateAnimations( Plat_FloatTime() );

	CL4DFrame::RunFrameOnListeners();

	CUIGameData::Get()->RunFrame();

	if ( m_DelayActivation )
	{
		m_DelayActivation--;
		if ( !m_LevelLoading && !m_DelayActivation )
		{
			if ( UI_IsDebug() )
			{
				Msg( "[L4DUI] Executing delayed UI activation\n");
			}
			OnGameUIActivated();
		}
	}

	bool bDoBlur = true;
	WINDOW_TYPE wt = GetActiveWindowType();
	switch ( wt )
	{
	case WT_NONE:
	case WT_MAINMENU:
	case WT_LOADINGPROGRESSBKGND:
	case WT_LOADINGPROGRESS:
	case WT_AUDIOVIDEO:
		bDoBlur = false;
		break;
	}
	if ( GetWindow( WT_ATTRACTSCREEN ) || ( enginevguifuncs && !enginevguifuncs->IsGameUIVisible() ) )
	{
		// attract screen might be open, but not topmost due to notification dialogs
		bDoBlur = false;
	}

	if ( !bDoBlur )
	{
		bDoBlur = GameClientExports()->ClientWantsBlurEffect();
	}

	float nowTime = Plat_FloatTime();
	float deltaTime = nowTime - m_flLastBlurTime;
	if ( deltaTime > 0 )
	{
		m_flLastBlurTime = nowTime;
		// The parentheses below were probably not intended, but since the code was checked
		// in without parentheses and since the precedence implies them it was safest to add
		// them so that the structure of the code matches its behavior, rather than changing
		// the behavior.
		m_flBlurScale += ( deltaTime * bDoBlur ) ? 0.05f : -0.05f;
		m_flBlurScale = clamp( m_flBlurScale, 0, 0.85f );
		engine->SetBlurFade( m_flBlurScale );
	}

	if ( IsX360() && m_ExitingFrameCount )
	{
		CTransitionScreen *pTransitionScreen = static_cast< CTransitionScreen* >( GetWindow( WT_TRANSITIONSCREEN ) );
		if ( pTransitionScreen && pTransitionScreen->IsTransitionComplete() )
		{
			// totally obscured, safe to shutdown movie
			ShutdownBackgroundMovie();

			if ( m_ExitingFrameCount > 1 )
			{
				m_ExitingFrameCount--;
				if ( m_ExitingFrameCount == 1 )
				{
					// enough frames have transpired, send the single shot quit command
					if ( m_bWarmRestartMode )
					{
						// restarts self, skips any intros
						engine->ClientCmd_Unrestricted( "quit_x360 restart\n" );
					}
					else
					{
						// cold restart, quits to any startup app
						engine->ClientCmd_Unrestricted( "quit_x360\n" );
					}
				}
			}
		}
	}

#if !defined( NO_STEAM )

	// FIXME: Loading directly into a map will skip this step until it's unsafe to do this work. We need to find an earlier place to do this.
	// See if we've loaded our addon directory yet or if we're waiting for the Workshop to finish
	if ( SteamAPI_IsSteamRunning() )
	{
		if ( CL4DBasePanel::GetSingleton().AddOnsLoaded() == false )
		{
			// If we haven't started to monitor the addons for completion state, and we're able to start doing so...
			if ( m_bAddOnsCollected == false && workshop->AddOnQueryComplete() )
			{
				m_bAddOnsCollected = true;
				workshop->GetAddOnFiles( &m_PendingAddOnDownloads );
				m_nNumDownloadsTotal = m_PendingAddOnDownloads.Count();
			}

			// Now, see if we need to monitor the state
			if ( m_bAddOnsCollected )
			{
				UpdateAddOnState();
			}
		}
	}
#endif // !NO_STEAM
}

extern ConVar demo_ui_enable;

//=============================================================================
void CL4DBasePanel::OnLevelLoadingStarted( char const *levelName, bool bShowProgressDialog )
{
	Assert( !m_LevelLoading );

#if defined( _X360 )
	// stop the installer
	g_pXboxInstaller->Stop();
	g_pXboxInstaller->SpewStatus();

	// If the installer has finished while we are in the menus, then this is the ONLY place we
	// know that there is no open files and we can redirect the search paths
	if ( g_pXboxInstaller->ForceCachePaths() )
	{
		// the search paths got changed
		// notify other systems who may have hooked absolute paths
		engine->SearchPathsChangedAfterInstall();
	}
#endif

	CloseAllWindows();

	// Stop the background movie
	ShutdownBackgroundMovie();

	if ( UI_IsDebug() )
	{
		Msg( "[L4DUI] OnLevelLoadingStarted - opening loading progress (%s)...\n",
			levelName ? levelName : "<< no level specified >>" );
	}

	LoadingProgress *pLoadingProgress = static_cast<LoadingProgress*>( OpenWindow( WT_LOADINGPROGRESS, 0 ) );

	KeyValues *pMissionInfo = NULL;
	KeyValues *pChapterInfo = NULL;
	
	bool bShowPoster = false;
	char chGameMode[64] = {0};

	//
	// If playing on listen server then "levelName" is set to the map being loaded,
	// so it is authoritative - it might be a background map or a real level.
	//
	if ( levelName )
	{
		// Derive the mission info from the server game details
		KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
		if ( !pGameSettings )
		{
			// In this particular case we need to speculate about game details
			// this happens when user types "map c5m2 versus easy" from console, so there's no
			// active server spawned yet, nor is the local client connected to any server.
			// We have to force server DLL to apply the map command line to the settings and then
			// speculatively construct the settings key.
			if ( IServerGameDLL *pServerDLL = ( IServerGameDLL * ) g_pMatchFramework->GetMatchExtensions()->GetRegisteredExtensionInterface( INTERFACEVERSION_SERVERGAMEDLL ) )
			{
				KeyValues *pApplyServerSettings = new KeyValues( "::ExecGameTypeCfg" );
				KeyValues::AutoDelete autodelete_pApplyServerSettings( pApplyServerSettings );

				pApplyServerSettings->SetString( "map/mapname", levelName );

				pServerDLL->ApplyGameSettings( pApplyServerSettings );
			}

			static ConVarRef r_mp_gamemode( "mp_gamemode" );
			if ( r_mp_gamemode.IsValid() )
			{
				pGameSettings = new KeyValues( "CmdLineSettings" );
				pGameSettings->SetString( "Game/mode", r_mp_gamemode.GetString() );
			}
		}
		
		KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );
		if ( pGameSettings )
		{
			// It is critical to get map info by the actual levelname that is being loaded, because
			// for level transitions the server is still in the old map and the game settings returned
			// will reflect the old state of the server.
			pChapterInfo = g_pIMatchExtL4D->GetMapInfoByBspName( pGameSettings, levelName, &pMissionInfo );
			Q_strncpy( chGameMode, pGameSettings->GetString( "Game/mode", "" ), ARRAYSIZE( chGameMode ) );
		}
	}
	
	IMatchSession *pSession = g_pMatchFramework->GetMatchSession();
	if ( !pChapterInfo && pSession  )
	{
		if ( KeyValues *pSettings = pSession->GetSessionSettings() )
		{
			pChapterInfo = g_pIMatchExtL4D->GetMapInfo( pSettings, &pMissionInfo );
			Q_strncpy( chGameMode, pSettings->GetString( "Game/mode", "" ), ARRAYSIZE( chGameMode ) );
		}
	}

	if ( !pChapterInfo && demo_ui_enable.GetString()[0] )
	{
		// @HACK: E32009 - showing waterfront campaign with no matchmaking.
		// This will force the poster to display when running with the dedicated server.
		KeyValues *pGameSettings = KeyValues::FromString( "Settings",
			" Game { "
				" mode coop "
				" campaign = "
				" chapter 1 "
			" } "
			);
		KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );
		if ( pGameSettings )
		{
			pGameSettings->SetString( "Game/campaign", demo_campaign_name.GetString() );
			pChapterInfo = g_pIMatchExtL4D->GetMapInfo( pGameSettings, &pMissionInfo );
		}
	}

	//
	// If we are just loading into some unknown map, then fake chapter information
	// (static lifetime of fake keyvalues so that we didn't worry about ownership)
	//
	if ( !pMissionInfo )
	{
		static KeyValues *s_pFakeMissionInfo = new KeyValues( "" );
		pMissionInfo = s_pFakeMissionInfo;
		pMissionInfo->SetString( "DisplayTitle", "#L4D360UI_Lobby_Unknown_Campaign" );
	}
	if ( !pChapterInfo )
	{
		static KeyValues *s_pFakeChapterInfo = new KeyValues( "1" );
		pChapterInfo = s_pFakeChapterInfo;
		pChapterInfo->SetString( "DisplayName", levelName ? levelName : "#L4D360UI_Lobby_Unknown_Campaign" );
		pChapterInfo->SetString( "map", levelName ? levelName : "" );
	}
	
	//
	// If we are transitioning maps from a real level then we don't want poster.
	// We always want the poster when loading the first chapter of a campaign (vote for restart)
	//
	bShowPoster = ( !GameUI().IsInLevel() ||
					GameModeIsSingleChapter( chGameMode ) ||
					( pChapterInfo && pChapterInfo->GetInt( "chapter" ) == 1 ) ) &&
		pLoadingProgress->ShouldShowPosterForLevel( pMissionInfo, pChapterInfo );

	LoadingProgress::LoadingType type;
	if ( bShowPoster )
	{
		type = LoadingProgress::LT_POSTER;

		// These names match the order of the enum Avatar_t in imatchmaking.h

		// TODO - if we are loading a L4D map, show the old character names
		const char *pPlayerNames[NUM_LOADING_CHARACTERS] = { NULL, NULL, NULL, NULL };
		// const char *pAvatarNames[NUM_LOADING_CHARACTERS] = { "NamVet", "TeenGirl", "Biker", "Manager" };
		const char *pAvatarNames[NUM_LOADING_CHARACTERS] = { "gambler", "producer", "coach", "mechanic" };

		unsigned char botFlags = 0xFF;

		if ( IMatchSession *pSession = g_pMatchFramework->GetMatchSession() )
		{
			KeyValues *pSettings = pSession->GetSessionSettings();
			if ( pSettings )
				pSettings = pSettings->FindKey( "Members" );

			int numMachines = pSettings->GetInt( "numMachines", 0 );
			for ( int iMachine = 0; iMachine < numMachines; ++ iMachine )
			{
				char chMachine[32];
				sprintf( chMachine, "machine%d", iMachine );
				KeyValues *pMachine = pSettings->FindKey( chMachine );

				int numPlayers = pMachine->GetInt( "numPlayers", 0 );
				for ( int iPlayer = 0; iPlayer < numPlayers; ++ iPlayer )
				{
					char chPlayer[32];
					sprintf( chPlayer, "player%d", iPlayer );
					KeyValues *pPlayer = pMachine->FindKey( chPlayer );

					XUID xuidPlayer = pPlayer->GetUint64( "xuid", 0ull );
					char const *szPlayerName = pPlayer->GetString( "name", "" );
					szPlayerName = CUIGameData::Get()->GetPlayerName( xuidPlayer, szPlayerName );
					char const *szAvatar = pPlayer->GetString( "Game/avatar", "" );

					// Find the avatar
					int iAvatar;
					for ( iAvatar = 0; iAvatar < ARRAYSIZE( pAvatarNames ); ++ iAvatar )
					{
						if ( !Q_stricmp( pAvatarNames[iAvatar], szAvatar ) )
							break;
					}
					if ( iAvatar < ARRAYSIZE( pPlayerNames ) )
					{
						pPlayerNames[ iAvatar ] = szPlayerName;
						botFlags &= ~(1 << iAvatar);
					}
				}
			}
		}
		pLoadingProgress->SetPosterData( pMissionInfo, pChapterInfo, pPlayerNames, botFlags, chGameMode );
	}
	else if ( GameUI().IsInLevel() && !GameUI().IsInBackgroundLevel() )
	{
		// Transitions between levels 
		type = LoadingProgress::LT_TRANSITION;
	}
	else
	{
		// Loading the menu the first time
		type = LoadingProgress::LT_MAINMENU;
	}

	pLoadingProgress->SetLoadingType( type );
	pLoadingProgress->SetProgress( 0.0f );

	m_LevelLoading = true;
}

void CL4DBasePanel::OnEngineLevelLoadingSession( KeyValues *pEvent )
{
	// We must keep the default loading poster because it will be replaced by
	// the real campaign loading poster shortly
	float flProgress = 0.0f;
	if ( LoadingProgress *pLoadingProgress = static_cast<LoadingProgress*>( GetWindow( WT_LOADINGPROGRESS ) ) )
	{
		flProgress = pLoadingProgress->GetProgress();
		pLoadingProgress->Close();
		m_Frames[ WT_LOADINGPROGRESS ] = NULL;
	}
	CloseAllWindows( CLOSE_POLICY_DEFAULT );

	// Pop up a fake bkgnd poster
	if ( LoadingProgress *pLoadingProgress = static_cast<LoadingProgress*>( OpenWindow( WT_LOADINGPROGRESSBKGND, NULL ) ) )
	{
		pLoadingProgress->SetLoadingType( LoadingProgress::LT_POSTER );
		pLoadingProgress->SetProgress( flProgress );
	}
}

//=============================================================================
void CL4DBasePanel::OnLevelLoadingFinished( KeyValues *kvEvent )
{
	int bError = kvEvent->GetInt( "error" );
	const char *failureReason = kvEvent->GetString( "reason" );
	
	Assert( m_LevelLoading );

	if ( UI_IsDebug() )
	{
		Msg( "[L4DUI] CL4DBasePanel::OnLevelLoadingFinished( %s, %s )\n", bError ? "Had Error" : "No Error", failureReason );
	}

#if defined( _X360 )
	if ( GameUI().IsInBackgroundLevel() )
	{
		// start the installer when running the background map has finished
		g_pXboxInstaller->Start();
	}
#endif

	LoadingProgress *pLoadingProgress = static_cast<LoadingProgress*>( GetWindow( WT_LOADINGPROGRESS ) );
	if ( pLoadingProgress )
	{
		pLoadingProgress->SetProgress( 1.0f );

		// always close loading progress, this frees costly resources
		pLoadingProgress->Close();
	}

	m_LevelLoading = false;

	CL4DFrame *pFrame = CL4DBasePanel::GetSingleton().GetWindow( WT_GENERICCONFIRMATION );
	if ( !pFrame )
	{
		// no confirmation up, hide the UI
		GameUI().HideGameUI();
	}

	// if we are loading into the lobby, then skip the UIActivation code path
	// this can happen if we accepted an invite to player who is in the lobby while we were in-game
	if ( WT_GAMELOBBY != GetActiveWindowType() )
	{
		// if we are loading into the front-end, then activate the main menu (or attract screen, depending on state)
		// or if a message box is pending force open game ui
		if ( GameUI().IsInBackgroundLevel() || pFrame )
		{
			GameUI().OnGameUIActivated();
		}
	}

	if ( bError )
	{
		GenericConfirmation* pMsg = ( GenericConfirmation* ) OpenWindow( WT_GENERICCONFIRMATION, NULL, false );		
		if ( pMsg )
		{
			GenericConfirmation::Data_t data;
			data.pWindowTitle = "#L4D360UI_MsgBx_DisconnectedFromServer";			
			data.bOkButtonEnabled = true;
			data.pMessageText = failureReason;
			pMsg->SetUsageData( data );
		}		
	}
}

class CMatchSessionCreationAsyncOperation : public IMatchAsyncOperation
{
public:
	CMatchSessionCreationAsyncOperation() : m_eState( AOS_RUNNING ) {}

public:
	virtual bool IsFinished() { return false; }
	virtual AsyncOperationState_t GetState() { return m_eState; }
	virtual uint64 GetResult() { return 0ull; }
	virtual void Abort();
	virtual void Release() { Assert( 0 ); } // we are a global object, cannot release

public:
	IMatchAsyncOperation * Prepare() { m_eState = AOS_RUNNING; return this; }

protected:
	AsyncOperationState_t m_eState;
}
g_MatchSessionCreationAsyncOperation;

void CMatchSessionCreationAsyncOperation::Abort()
{
	m_eState = AOS_ABORTING;
	
	Assert( g_pMatchFramework->GetMatchSession() );
	g_pMatchFramework->CloseSession();

	CL4DBasePanel::GetSingleton().CloseAllWindows();
	CL4DBasePanel::GetSingleton().OpenFrontScreen();
}

void CL4DBasePanel::OnEvent( KeyValues *pEvent )
{
	char const *szEvent = pEvent->GetName();

	if ( !Q_stricmp( "OnMatchSessionUpdate", szEvent ) )
	{
		char const *szState = pEvent->GetString( "state", "" );
		if ( !Q_stricmp( "ready", szState ) )
		{
			// Session has finished creating:
			IMatchSession *pSession = g_pMatchFramework->GetMatchSession();
			if ( !pSession )
				return;

			KeyValues *pSettings = pSession->GetSessionSettings();
			if ( !pSettings )
				return;

			char const *szNetwork = pSettings->GetString( "System/network", "" );
			int numLocalPlayers = pSettings->GetInt( "Members/numPlayers", 1 );
			
			WINDOW_TYPE wtGameLobby = WT_GAMELOBBY;
			if ( !Q_stricmp( "offline", szNetwork ) &&
				 numLocalPlayers <= 1 )
			{
				// We have a single-player offline session
				wtGameLobby = WT_GAMESETTINGS;
			}

			// We have created a session
			CloseAllWindows();

			// Special case when we are creating a public session after empty search
			if ( !Q_stricmp( pSettings->GetString( "Options/createreason" ), "searchempty" ) &&
				 !Q_stricmp( pSettings->GetString( "System/access" ), "public" ) )
			{
				// We are creating a public lobby after our search turned out empty
				char const *szWaitScreenText = "#Matchmaking_NoResultsCreating";
				CUIGameData::Get()->OpenWaitScreen( szWaitScreenText, ui_lobby_noresults_create_msg_time.GetFloat() );
				CUIGameData::Get()->CloseWaitScreen( NULL, NULL );

				// Delete the "createreason" key from the session settings
				pSession->UpdateSessionSettings( KeyValues::AutoDeleteInline( KeyValues::FromString( "Delete",
					" Delete { Options { createreason delete } } " ) ) );
			}

			CL4DFrame *pLobbyWindow = OpenWindow( wtGameLobby, NULL, true, pSettings ); // derive from session
			if ( CL4DFrame *pWaitScreen = GetWindow( WT_GENERICWAITSCREEN ) )
			{
				// Normally "CloseAllWindows" above would take down the waitscreen, but
				// we could pop it up for the special case of empty search results
				pWaitScreen->SetNavBack( pLobbyWindow );
			}

			// Check for a special case when we lost connection to host and that's why we are going to lobby
			if ( KeyValues *pOnEngineDisconnectReason = g_pMatchFramework->GetEventsSubscription()->GetEventData( "OnEngineDisconnectReason" ) )
			{
				if ( !Q_stricmp( "lobby", pOnEngineDisconnectReason->GetString( "disconnecthdlr" ) ) )
				{
					CUIGameData::Get()->OpenWaitScreen( "#L4D360UI_MsgBx_DisconnectedFromServer" );
					CUIGameData::Get()->CloseWaitScreen( NULL, NULL );
				}
			}
		}
		else if ( !Q_stricmp( "created", szState ) )
		{
			//
			// This section of code catches when we just connected to a lobby that
			// is playing a campaign that we do not have installed.
			// In this case we abort loading, forcefully close all windows including
			// loading poster and game lobby and display the download info msg.
			//

			IMatchSession *pSession = g_pMatchFramework->GetMatchSession();
			if ( !pSession )
				return;

			KeyValues *pSettings = pSession->GetSessionSettings();

			KeyValues *pInfoMission = NULL;
			KeyValues *pInfoChapter = GetMapInfoRespectingAnyChapter( pSettings, &pInfoMission );

			// If we do not have a valid chapter/mission, then we need to quit
			if ( pInfoChapter && pInfoMission && !pInfoMission->GetInt( "dlcrequired" ) &&
				( !*pInfoMission->GetName() || pInfoMission->GetInt( "Version" ) == pSettings->GetInt( "Game/MissionInfo/Version", -1 ) ) )
				return;

			if ( pSettings )
				pSettings = pSettings->MakeCopy();
			KeyValues::AutoDelete autodelete_pSettings( pSettings );

			engine->ExecuteClientCmd( "disconnect" );
			g_pMatchFramework->CloseSession();

			CloseAllWindows( CLOSE_POLICY_EVEN_MSGS | CLOSE_POLICY_EVEN_LOADING );
			OpenFrontScreen();

			if ( IsX360() )
			{
				GenericConfirmation* confirmation = static_cast<GenericConfirmation*>( CL4DBasePanel::GetSingleton().OpenWindow( WT_GENERICCONFIRMATION, NULL, false ) );
				CUIGameData::Get()->PrepareDlcRequiredMessageData( confirmation, "Join", pInfoMission->GetInt( "dlcrequired" ) );
				return;
			}

			const char *szCampaignWebsite = pSettings->GetString( "Game/MissionInfo/Website", NULL );
			if ( szCampaignWebsite && *szCampaignWebsite )
			{
				OpenWindow( WT_DOWNLOADCAMPAIGN,
					GetWindow( CL4DBasePanel::GetSingleton().GetActiveWindowType() ),
					true, pSettings );
			}
			else
			{
				GenericConfirmation::Data_t data;

				data.pWindowTitle = "#L4D360UI_Lobby_MissingContent";
				data.pMessageText = "#L4D360UI_Lobby_MissingContent_Message";
				data.bOkButtonEnabled = true;

				GenericConfirmation* confirmation = 
					static_cast< GenericConfirmation* >( OpenWindow( WT_GENERICCONFIRMATION, NULL, true ) );

				confirmation->SetUsageData(data);
			}
		}
		else if ( !Q_stricmp( "progress", szState ) )
		{
			struct WaitText_t
			{
				char const *m_szProgress;
				char const *m_szText;
				int m_eCloseAllWindowsFlags;
			};

			int eDefaultFlags = CLOSE_POLICY_EVEN_MSGS | CLOSE_POLICY_KEEP_BKGND;
			WaitText_t arrWaits[] = {
				{ "creating",	"#Matchmaking_creating",	eDefaultFlags },
				{ "joining",	"#Matchmaking_joining",		eDefaultFlags },
				{ "searching",	"#Matchmaking_searching",	eDefaultFlags },
			};

			char const *szProgress = pEvent->GetString( "progress", "" );
			WaitText_t const *pWaitText = NULL;
			for ( int k = 0; k < ARRAYSIZE( arrWaits ); ++ k )
			{
				if ( !Q_stricmp( arrWaits[k].m_szProgress, szProgress ) )
				{
					pWaitText = &arrWaits[k];
					break;
				}
			}

			// Wait screen options to cancel async process
			KeyValues *pSettings = new KeyValues( "WaitScreen" );
			KeyValues::AutoDelete autodelete_pSettings( pSettings );
			pSettings->SetPtr( "Options/asyncoperation", g_MatchSessionCreationAsyncOperation.Prepare() );

			// For PC we don't want to cancel lobby creation
			if ( IsPC() && !Q_stricmp( "creating", szProgress ) )
				pSettings = NULL;

			// Put up a wait screen
			if ( pWaitText )
			{
				if ( pWaitText->m_eCloseAllWindowsFlags != -1 )
					CloseAllWindows( pWaitText->m_eCloseAllWindowsFlags );

				char const *szWaitScreenText = pWaitText->m_szText;
				float flMinDisplayTime = 0.0f;
				
				if ( IMatchSession *pMatchSession = g_pMatchFramework->GetMatchSession() )
				{
					KeyValues *pMatchSettings = pMatchSession->GetSessionSettings();
					if ( !Q_stricmp( szProgress, "creating" ) &&
						 !Q_stricmp( pMatchSettings->GetString( "Options/createreason" ), "searchempty" ) &&
						 !Q_stricmp( pMatchSettings->GetString( "System/access" ), "public" ) )
					{
						// We are creating a public lobby after our search turned out empty
						szWaitScreenText = "#Matchmaking_NoResultsCreating";
					}
				}

				CUIGameData::Get()->OpenWaitScreen( szWaitScreenText, flMinDisplayTime, pSettings );
			}
			else if ( !Q_stricmp( "searchresult", szProgress ) )
			{
				char const *arrText[] = { "#Matchmaking_SearchResults",
					"#Matchmaking_SearchResults1", "#Matchmaking_SearchResults2", "#Matchmaking_SearchResults3" };
				int numResults = pEvent->GetInt( "numResults", 0 );
				if ( numResults < 0 || numResults >= ARRAYSIZE( arrText ) )
					numResults = 0;
				CUIGameData::Get()->OpenWaitScreen( arrText[numResults], 0.0f, pSettings );
			}
		}
	}
	else if ( !Q_stricmp( "OnEngineLevelLoadingSession", szEvent ) )
	{
		OnEngineLevelLoadingSession( pEvent );
	}
	else if ( !Q_stricmp( "OnEngineLevelLoadingFinished", szEvent ) )
	{
		OnLevelLoadingFinished( pEvent );
	}
	else if ( !Q_stricmp( "OnDatacenterUpdate", szEvent ) )
	{
		if ( pEvent->GetBool( "filesystempatch" ) )
		{
			// Append localization tables from xlsp patch
			// they will override TU localization tables.
			// DLC doesn't have any localization tables, so no
			// worries that DLC could mount later.
			g_pVGuiLocalize->AddFile( "Resource/xlsppatch_%language%.txt" );

			// Force missions to reload the scripts
			engine->ClientCmd( "mission_reload;" );
		}
	}
	else if ( !Q_stricmp( "OnClientPluginBlocked", szEvent ) )
	{
		// A client has attempted to connect to a VAC server while having a plugin loaded
		GenericConfirmation::Data_t data;

		data.pWindowTitle = "#L4D_PLUGIN_BLOCKED_TITLE";
		const char *pszPluginName = pEvent->GetString( "PluginName", NULL );

		if ( pszPluginName && pszPluginName[0] )
		{
			wchar_t *pwcParam;
			wchar_t wcParam[128];

			// Convert the plugin name 
			g_pVGuiLocalize->ConvertANSIToUnicode( pszPluginName, wcParam, sizeof( wcParam ) );
			pwcParam = wcParam;

			// Construct the message
			wchar_t wcMsg[512]; wcMsg[0] = 0;
			g_pVGuiLocalize->ConstructString( wcMsg, sizeof(wcMsg), g_pVGuiLocalize->Find( "#L4D_PLUGIN_BLOCKED_TEXT_Fmt" ), 1, pwcParam );
			data.pMessageTextW = wcMsg;
		}
		else
		{
			data.pMessageText = "#L4D_PLUGIN_BLOCKED_TEXT";
		}

		data.bOkButtonEnabled = true;

		GenericConfirmation* confirmation = 
			static_cast< GenericConfirmation* >( OpenWindow( WT_GENERICCONFIRMATION, NULL, true ) );

		confirmation->SetUsageData(data);
	}
	else if ( !Q_stricmp( "OnClientPluginWarning", szEvent ) )
	{
		// A client has plug-ins installed and won't be able to connect to VAC servers
		GenericConfirmation::Data_t data;

		data.pWindowTitle = "#L4D_PLUGIN_WARNING_TITLE";

		const char *pszPluginName = pEvent->GetString( "PluginName", NULL );

		if ( pszPluginName && pszPluginName[0] )
		{
			wchar_t *pwcParam;
			wchar_t wcParam[128];

			// Convert the plugin name 
			g_pVGuiLocalize->ConvertANSIToUnicode( pszPluginName, wcParam, sizeof( wcParam ) );
			pwcParam = wcParam;

			// Construct the message
			wchar_t wcMsg[512]; wcMsg[0] = 0;
			g_pVGuiLocalize->ConstructString( wcMsg, sizeof(wcMsg), g_pVGuiLocalize->Find( "#L4D_PLUGIN_WARNING_TEXT_Fmt" ), 1, pwcParam );
			data.pMessageTextW = wcMsg;
		}
		else
		{
			data.pMessageText = "#L4D_PLUGIN_WARNING_TEXT";
		}

		data.bOkButtonEnabled = true;

		GenericConfirmation* confirmation = 
			static_cast< GenericConfirmation* >( OpenWindow( WT_GENERICCONFIRMATION, NULL, true ) );

		confirmation->SetUsageData(data);
	}
	else if ( !Q_stricmp( "OnClientPluginLoadBlocked", szEvent ) )
	{
		// A client has plug-ins installed, but isn't running with -insecure
		GenericConfirmation::Data_t data;

		data.pWindowTitle = "#L4D_PLUGIN_WARNING_TITLE";
		data.pMessageText = "#L4D_PLUGIN_LOAD_BLOCKED_TEXT";

		data.bOkButtonEnabled = true;

		GenericConfirmation* confirmation = 
			static_cast< GenericConfirmation* >( OpenWindow( WT_GENERICCONFIRMATION, NULL, true ) );

		confirmation->SetUsageData(data);
	}
	else if ( !Q_stricmp( "OnClientInsecureWarning", szEvent ) )
	{
		// A client has -insecure in the launch options (but no plug-ins, which would show the OnClientPluginWarning message)
		GenericConfirmation::Data_t data;

		data.pWindowTitle = "#L4D_PLUGIN_WARNING_TITLE";
		data.pMessageText = "#L4D_INSECURE_WARNING_TEXT";

		data.bOkButtonEnabled = true;

		GenericConfirmation* confirmation = 
			static_cast< GenericConfirmation* >( OpenWindow( WT_GENERICCONFIRMATION, NULL, true ) );

		confirmation->SetUsageData(data);
	}
	else if ( !Q_stricmp( "OnClientInsecureBlocked", szEvent ) )
	{
		// A client has attempted to connect to a VAC server while running -insecure
		GenericConfirmation::Data_t data;

		data.pWindowTitle = "#L4D_PLUGIN_BLOCKED_TITLE";
		data.pMessageText = "#L4D_INSECURE_BLOCKED_TEXT";

		data.bOkButtonEnabled = true;

		GenericConfirmation* confirmation = 
			static_cast< GenericConfirmation* >( OpenWindow( WT_GENERICCONFIRMATION, NULL, true ) );

		confirmation->SetUsageData(data);
	}
#if !defined( NO_STEAM )
	else if ( !V_stricmp( "PublishedFile_Subscribed", szEvent ) )
	{
		ReloadAddons();
	}	
	else if ( !V_stricmp( "PublishedFile_Unsubscribed", szEvent ) )
	{
		ReloadAddons();
	}
#endif // !NO_STEAM
}

//=============================================================================
bool CL4DBasePanel::UpdateProgressBar( float progress, const char *statusText )
{
	if ( !m_LevelLoading )
	{
		// Assert( m_LevelLoading );
		// Warning( "WARN: CL4DBasePanel::UpdateProgressBar called outside of level loading, discarded!\n" );
		return false;
	}

	LoadingProgress *loadingProgress = static_cast<LoadingProgress*>( OpenWindow( WT_LOADINGPROGRESS, 0 ) );

	// Even if the progress hasn't advanced, we want to go ahead and refresh if it has been more than 1/10 seconds since last refresh to keep the spinny thing going.
	static float s_LastEngineTime = -1.0f;
	// clock the anim at 10hz
	float time = Plat_FloatTime();
	float deltaTime = time - s_LastEngineTime;

	if ( loadingProgress && ( ( loadingProgress->IsDrawingProgressBar() && ( loadingProgress->GetProgress() < progress ) ) || ( deltaTime > 0.06f ) ) )
	{
		// update progress
		loadingProgress->SetProgress( progress );
		s_LastEngineTime = time;
		return true;
	}

	// no update required
	return false;
}

void CL4DBasePanel::SetHelpText( const char* helpText )
{
	if ( m_FooterPanel )
	{
		m_FooterPanel->SetHelpText( helpText );
	}
}

void CL4DBasePanel::SetOkButtonEnabled( bool bEnabled )
{
	if ( m_FooterPanel )
	{
		CL4DFooterPanel::FooterButtons_t buttons = m_FooterPanel->GetButtons();
		if ( bEnabled )
			buttons |= FB_ABUTTON;
		else
			buttons &= ~FB_ABUTTON;
		m_FooterPanel->SetButtons( buttons, m_FooterPanel->GetFormat(), m_FooterPanel->GetHelpTextEnabled() );
	}
}

void CL4DBasePanel::SetCancelButtonEnabled( bool bEnabled )
{
	if ( m_FooterPanel )
	{
		CL4DFooterPanel::FooterButtons_t buttons = m_FooterPanel->GetButtons();
		if ( bEnabled )
			buttons |= FB_BBUTTON;
		else
			buttons &= ~FB_BBUTTON;
		m_FooterPanel->SetButtons( buttons, m_FooterPanel->GetFormat(), m_FooterPanel->GetHelpTextEnabled() );
	}
}

L4D360UI::CL4DFooterPanel* CL4DBasePanel::GetFooterPanel()
{
	// EVIL HACK
	if ( !this )
	{
		Assert( 0 );
		Warning( "CL4DBasePanel::GetFooterPanel() called on NULL CL4DBasePanel!!!\n" );
		return NULL;
	}
	return m_FooterPanel;
}

void CL4DBasePanel::SetLastActiveUserId( int userId )
{
	if ( m_lastActiveUserId != userId )
	{
		DevWarning( "SetLastActiveUserId: %d -> %d\n", m_lastActiveUserId, userId );
	}

	m_lastActiveUserId = userId;
}

int CL4DBasePanel::GetLastActiveUserId( )
{
	return m_lastActiveUserId;
}

//-----------------------------------------------------------------------------
// Purpose: moves the game menu button to the right place on the taskbar
//-----------------------------------------------------------------------------
static void BaseUI_PositionDialog(vgui::PHandle dlg)
{
	if (!dlg.Get())
		return;

	int x, y, ww, wt, wide, tall;
	vgui::surface()->GetWorkspaceBounds( x, y, ww, wt );
	dlg->GetSize(wide, tall);

	// Center it, keeping requested size
	dlg->SetPos(x + ((ww - wide) / 2), y + ((wt - tall) / 2));
}


//=============================================================================
void CL4DBasePanel::OpenOptionsDialog( Panel *parent )
{
	if ( IsPC() )
	{			
		if ( !m_hOptionsDialog.Get() )
		{
			m_hOptionsDialog = new COptionsDialog( parent );
			BaseUI_PositionDialog( m_hOptionsDialog );
		}

		m_hOptionsDialog->Activate();
	}
}

//=============================================================================
void CL4DBasePanel::OpenKeyBindingsDialog( Panel *parent )
{
	if ( IsPC() )
	{			
		if ( !m_hOptionsDialog.Get() )
		{
			m_hOptionsDialog = new COptionsDialog( parent, OPTIONS_DIALOG_ONLY_BINDING_TABS );
			BaseUI_PositionDialog( m_hOptionsDialog );
		}

		m_hOptionsDialog->Activate();
	}
}

//=============================================================================
void CL4DBasePanel::OnNavigateTo( const char* panelName )
{
	CL4DFrame* currentFrame = 
		static_cast<CL4DFrame*>(FindChildByName(panelName, false));

	if (currentFrame && currentFrame->GetCanBeActiveWindowType())
	{
		m_ActiveWindow[ currentFrame->GetWindowPriority() ] = currentFrame->GetWindowType();
	}
}

//=============================================================================
void CL4DBasePanel::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetBgColor(pScheme->GetColor("Blank", Color(0, 0, 0, 0)));

	int screenWide, screenTall;
	surface()->GetScreenSize( screenWide, screenTall );

	char filename[MAX_PATH];
	engine->GetStartupImage( filename, sizeof( filename ), screenWide, screenTall );
	m_iBackgroundImageID = surface()->CreateNewTextureID();
	surface()->DrawSetTextureFile( m_iBackgroundImageID, filename, true, false );

	m_iProductImageID = surface()->CreateNewTextureID();
	surface()->DrawSetTextureFile( m_iProductImageID, "vgui/Left4Dead2Logo", true, false );

	// need these to be anchored now, can't come into existence during load
	PrecacheLoadingTipIcons();

	int logoW = 384;
	int logoH = 192;

	bool bIsWidescreen;
#if !defined( _X360 )
	float aspectRatio = (float)screenWide/(float)screenTall;
	bIsWidescreen = aspectRatio >= 1.5999f;
#else
	static ConVarRef mat_xbox_iswidescreen( "mat_xbox_iswidescreen" );
	bIsWidescreen = mat_xbox_iswidescreen.GetBool();
#endif
	if ( !bIsWidescreen )
	{
		// smaller in standard res
		logoW = 320;
		logoH = 160;
	}

	m_nProductImageWide = vgui::scheme()->GetProportionalScaledValue( logoW );
	m_nProductImageTall = vgui::scheme()->GetProportionalScaledValue( logoH );

	m_iFadeToBackgroundImageID = -1;
	const char *pWhich = V_stristr( filename, "background" );
	if ( pWhich )
	{
		int nWhich = atoi( pWhich + 10 );
		if ( nWhich )
		{
			bool bIsWidescreen = ( V_stristr( pWhich, "widescreen" ) != NULL );
			CFmtStr pFadeFilename( "vgui/maps/background%02d_exit%s", nWhich, ( bIsWidescreen ? "_widescreen" : "" ) );
			m_iFadeToBackgroundImageID = surface()->CreateNewTextureID();
			surface()->DrawSetTextureFile( m_iFadeToBackgroundImageID, pFadeFilename, true, false );
		}
	}

	// Recalculate the movie parameters if our video size has changed
	CalculateMovieParameters();

	bool bUseMono = false;
#if defined( _X360 )
	// cannot use the very large stereo version during the install
	 bUseMono = g_pXboxInstaller->IsInstallEnabled() && !g_pXboxInstaller->IsFullyInstalled();
#if defined( _DEMO )
	bUseMono = true;
#endif
#endif
	char backgroundMusic[MAX_PATH];
	engine->GetBackgroundMusic( backgroundMusic, sizeof( backgroundMusic ), bUseMono );

	// the precache will be a memory or stream wave as needed 
	// on 360 the sound system will detect the install state and force it to a memory wave to finalize the the i/o now
	// it will be a stream resource if the installer is dormant
	// On PC it will be a streaming MP3
	if ( enginesound->PrecacheSound( backgroundMusic, true, false ) )
	{
		// successfully precached
		m_backgroundMusic = backgroundMusic;
	}
}

void CL4DBasePanel::DrawColoredText( vgui::HFont hFont, int x, int y, unsigned int color, const char *pAnsiText )
{
	wchar_t szconverted[256];
	int len = g_pVGuiLocalize->ConvertANSIToUnicode( pAnsiText, szconverted, sizeof( szconverted ) );
	if ( len <= 0 )
	{
		return;
	}

	int r = ( color >> 24 ) & 0xFF;
	int g = ( color >> 16 ) & 0xFF;
	int b = ( color >> 8 ) & 0xFF;
	int a = ( color >> 0 ) & 0xFF;

	vgui::surface()->DrawSetTextFont( hFont );
	vgui::surface()->DrawSetTextPos( x, y );
	vgui::surface()->DrawSetTextColor( r, g, b, a );
	vgui::surface()->DrawPrintText( szconverted, len );
}

void CL4DBasePanel::DrawCopyStats()
{
#if defined( _X360 )
	int wide, tall;
	GetSize( wide, tall );

	int xPos = 0.1f * wide;
	int yPos = 0.1f * tall;

	// draw copy status
	char textBuffer[256];
	const CopyStats_t *pCopyStats = g_pXboxInstaller->GetCopyStats();	

	V_snprintf( textBuffer, sizeof( textBuffer ), "Version: %d (%s)", g_pXboxInstaller->GetVersion(), XBX_GetLanguageString() );
	DrawColoredText( m_hDefaultFont, xPos, yPos, 0xffff00ff, textBuffer );
	yPos += 20;

	V_snprintf( textBuffer, sizeof( textBuffer ), "DVD Hosted: %s", g_pFullFileSystem->IsDVDHosted() ? "Enabled" : "Disabled" );
	DrawColoredText( m_hDefaultFont, xPos, yPos, 0xffff00ff, textBuffer );
	yPos += 20;

	bool bDrawProgress = true;
	if ( g_pFullFileSystem->IsInstalledToXboxHDDCache() )
	{
		DrawColoredText( m_hDefaultFont, xPos, yPos, 0x00ff00ff, "Existing Image Found." );
		yPos += 20;
		bDrawProgress = false;
	}
	if ( !g_pXboxInstaller->IsInstallEnabled() )
	{
		DrawColoredText( m_hDefaultFont, xPos, yPos, 0xff0000ff, "Install Disabled." );
		yPos += 20;
		bDrawProgress = false;
	}
	if ( g_pXboxInstaller->IsFullyInstalled() )
	{
		DrawColoredText( m_hDefaultFont, xPos, yPos, 0x00ff00ff, "Install Completed." );
		yPos += 20;
	}

	if ( bDrawProgress )
	{
		yPos += 20;
		V_snprintf( textBuffer, sizeof( textBuffer ), "From: %s (%.2f MB)", pCopyStats->m_srcFilename, (float)pCopyStats->m_ReadSize/(1024.0f*1024.0f) );
		DrawColoredText( m_hDefaultFont, xPos, yPos, 0xffff00ff, textBuffer );
		V_snprintf( textBuffer, sizeof( textBuffer ), "To: %s (%.2f MB)", pCopyStats->m_dstFilename, (float)pCopyStats->m_WriteSize/(1024.0f*1024.0f)  );
		DrawColoredText( m_hDefaultFont, xPos, yPos + 20, 0xffff00ff, textBuffer );

		float elapsed = 0;
		float rate = 0;
		if ( pCopyStats->m_InstallStartTime )
		{
			elapsed = (float)(GetTickCount() - pCopyStats->m_InstallStartTime) * 0.001f;
		}
		if ( pCopyStats->m_InstallStopTime )
		{
			elapsed = (float)(pCopyStats->m_InstallStopTime - pCopyStats->m_InstallStartTime) * 0.001f;
		}
		if ( elapsed )
		{
			rate = pCopyStats->m_TotalWriteSize/elapsed;
		}
		V_snprintf( textBuffer, sizeof( textBuffer ), "Progress: %d/%d MB Elapsed: %d secs (%.2f MB/s)", pCopyStats->m_BytesCopied/(1024*1024), g_pXboxInstaller->GetTotalSize()/(1024*1024), (int)elapsed, rate/(1024.0f*1024.0f) );
		DrawColoredText( m_hDefaultFont, xPos, yPos + 40, 0xffff00ff, textBuffer );
	}
#endif
}

//-----------------------------------------------------------------------------
// Returns true if menu background movie is valid
//-----------------------------------------------------------------------------
bool CL4DBasePanel::IsMenuBackgroundMovieValid( void )
{
	if ( !m_bMovieFailed && m_VideoHandle != s_InvalidVideoHandle )
	{
		return true;
	}

	return false;
}

//=============================================================================
void CL4DBasePanel::CalculateMovieParameters( void )
{
	if ( m_VideoHandle == s_InvalidVideoHandle )
		return;
	
	m_flU0 = m_flV0 = 0.0f;
	m_pVideoPlayer->GetTexCoordRange( m_VideoHandle, &m_flU1, &m_flV1 );

	m_pMovieMaterial = m_pVideoPlayer->GetMaterial( m_VideoHandle );

	int nWidth, nHeight;
	m_pVideoPlayer->GetFrameSize( m_VideoHandle, &nWidth, &nHeight );

	float flFrameRatio = ( (float) GetWide() / (float) GetTall() );
	float flVideoRatio = ( (float) nWidth / (float) nHeight );
	
	if ( flVideoRatio > flFrameRatio )
	{
		// Width must be adjusted
		float flImageWidth = (float) GetTall() * flVideoRatio;
		const float flSpanScaled = ( m_flU1 - m_flU0 ) * GetWide() / flImageWidth;
		m_flU0 = ( m_flU1 - flSpanScaled ) / 2.0f;
		m_flU1 = m_flU0 + flSpanScaled;
	}
	else if ( flVideoRatio < flFrameRatio )
	{
		// Height must be adjusted
		float flImageHeight = (float) GetWide() * ( (float) nHeight / (float) nWidth );
		const float flSpanScaled = ( m_flV1 - m_flV0 ) * GetTall() / flImageHeight;
		m_flV0 = ( m_flV1 - flSpanScaled ) / 2.0f;
		m_flV1 = m_flV0 + flSpanScaled;
	}
}

//=============================================================================
bool CL4DBasePanel::InitBackgroundMovie( void )
{
#if defined ( QUICKTIME_VIDEO )
	m_pVideoPlayer = g_pQuickTime;	
#elif defined ( BINK_VIDEO )
	m_pVideoPlayer = g_pBIK;
#endif

	static bool bDisplayOnce = true;
	if ( bDisplayOnce )
	{
		engine->ClientCmd( "plugin_notify_non_valid" );
		bDisplayOnce = false;
	}
	if ( m_bMovieFailed || m_ExitingFrameCount )
	{
		// prevent constant i/o testing after failure condition
		// do not restart the movie (after its been stopped), we are trying to stabilize the app for exit
		return false;
	}

	if ( CommandLine()->FindParm( "-nomenuvid" ) )
	{
		// mimic movie i/o failure, render will fallback to use product image
		m_bMovieFailed = false;
		return false;
	}

	static bool bFirstTime = true;
	if ( bFirstTime )
	{
		// one time only, on app startup transition from the product image
		m_iMovieTransitionImage = m_iBackgroundImageID;
		bFirstTime = false;
	}
	else
	{
		// otherwise use the blur fade in
		m_iMovieTransitionImage = m_iFadeToBackgroundImageID;
	}

	// Grab our scheme to get the filename from
	IScheme *pScheme = vgui::scheme()->GetIScheme( m_UIScheme );
	if ( pScheme == NULL )
		return false;

	// Destroy any previously allocated video
	if ( m_VideoHandle != s_InvalidVideoHandle )
	{
		m_pVideoPlayer->DestroyMaterial( m_VideoHandle );
		m_VideoHandle = s_InvalidVideoHandle;
	}

	const char *pFilename;
	char movieFilename[MAX_PATH];
	pFilename = movieFilename;
	engine->GetBackgroundMovie( movieFilename, sizeof( movieFilename ) );
	if ( !g_pFullFileSystem->FileExists( movieFilename, "GAME" ) )
	{
		// bgnd movie not available, fallback and try this one
		pFilename = pScheme->GetResourceString( "BackgroundMovie" );
	}

	COM_TimestampedLog( "Load Background Movie - %s", pFilename );

	// Load and create our BINK video
	// This menu background movie needs to loop and !!reside!! in memory (CRITICAL: Xbox is installing to HDD, w/o this it will frag the drive)
#ifndef _X360 
#ifdef WIN32
	// Address bug caused by searchpath manipulation 
	materials ? materials->UncacheAllMaterials() : NULL;
#else
	if ( materials )
		materials->UncacheAllMaterials();
#endif
#endif
	m_VideoHandle = s_InvalidVideoHandle;
	if ( m_pVideoPlayer )
#if defined ( QUICKTIME_VIDEO )
		m_VideoHandle = m_pVideoPlayer->CreateMaterial( "VideoqtMaterial_Background", pFilename, "GAME",  QUICKTIME_LOOP_MOVIE );	
#elif defined ( BINK_VIDEO )
		m_VideoHandle = m_pVideoPlayer->CreateMaterial( "VideoBIKMaterial_Background", pFilename, "GAME", BIK_LOOP | BIK_PRELOAD );
#endif
	if ( m_VideoHandle == s_InvalidVideoHandle )
	{
		m_bMovieFailed = true;
		return false;
	}

	COM_TimestampedLog( "Load Background Movie - End" );

	// Find frame size and letterboxing information
	CalculateMovieParameters();

	return true;
}

//=============================================================================
void CL4DBasePanel::ShutdownBackgroundMovie( void )
{
	if ( m_VideoHandle != s_InvalidVideoHandle )
	{
		// FIXME: Make sure the m_pMaterial is actually destroyed at this point!
		m_pVideoPlayer->DestroyMaterial( m_VideoHandle );
		m_VideoHandle = s_InvalidVideoHandle;
	}

	// allow a retry
	m_bMovieFailed = false;

	ReleaseBackgroundMusic();
}

//=============================================================================
bool CL4DBasePanel::RenderBackgroundMovie( float *pflFadeDelta )
{
	// goes from [0..1]
	// provided to the caller to track the movie fade in
	// callers may have other overlay elements to sync
	*pflFadeDelta = 1.0f;

	if ( IsX360() &&  m_VideoHandle == s_InvalidVideoHandle )
	{
		// should have already started, cannot be started now
		return false;
	}

	if ( IsPC() )
	{
		// Bring up the video if we haven't before or Alt+Tab has made it invalid
		// The Xbox cannot start the movie at this point, the installer may be using the DVD
		if ( !ActivateBackgroundEffects() )
		{
			return false;
		}
	}

	if ( !m_flMovieFadeInTime )
	{
		// do the fade a little bit after the movie starts (needs to be stable)
		// the product overlay will fade out
		m_flMovieFadeInTime	= Plat_FloatTime() + TRANSITION_TO_MOVIE_DELAY_TIME;
	}

	// There are cases where our texture may never have been rendered (immediately alt+tabbing away on startup).  This check allows us to 
	// recalculate the correct UVs in that case.
	if ( m_flU1 == 0.0f || m_flV1 == 0.0f )
	{
		CalculateMovieParameters();
	}

	// Update our frame, but only if Bink is ready for us to process another frame.
	// We aren't really swapping here, but ReadyForSwap is a good way to throttle.
	// We'd rather throttle this way so that we don't limit the overall frame rate of the system.

	if ( m_pVideoPlayer->ReadyForSwap( m_VideoHandle ) )
	{
		if ( m_pVideoPlayer->Update( m_VideoHandle ) == false )
		{
			// Issue a close command
			ShutdownBackgroundMovie();
			return false;
		}
	}

	// Draw the polys to draw the movie out
	CMatRenderContextPtr pRenderContext( materials );

	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	IMaterial *pMaterial = m_pVideoPlayer->GetMaterial( m_VideoHandle );
	pRenderContext->Bind( pMaterial, NULL );

	CMeshBuilder meshBuilder;
	IMesh* pMesh = pRenderContext->GetDynamicMesh( true );
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	float flLeftX = 0;
	float flRightX = GetWide()-1;

	float flTopY = 0;
	float flBottomY = GetTall()-1;

	// Map our UVs to cut out just the portion of the video we're interested in
	float flLeftU = m_flU0;
	float flTopV = m_flV0;

	// We need to subtract off a pixel to make sure we don't bleed
	float flRightU = m_flU1 - ( 1.0f / (float) GetWide() );
	float flBottomV = m_flV1 - ( 1.0f / (float) GetTall() );

	// Get the current viewport size
	int vx, vy, vw, vh;
	pRenderContext->GetViewport( vx, vy, vw, vh );

	// map from screen pixel coords to -1..1
	flRightX = FLerp( -1, 1, 0, vw, flRightX );
	flLeftX = FLerp( -1, 1, 0, vw, flLeftX );
	flTopY = FLerp( 1, -1, 0, vh ,flTopY );
	flBottomY = FLerp( 1, -1, 0, vh, flBottomY );

	for ( int corner=0; corner<4; corner++ )
	{
		bool bLeft = (corner==0) || (corner==3);
		meshBuilder.Position3f( (bLeft) ? flLeftX : flRightX, (corner & 2) ? flBottomY : flTopY, 0.0f );
		meshBuilder.Normal3f( 0.0f, 0.0f, 1.0f );
		meshBuilder.TexCoord2f( 0, (bLeft) ? flLeftU : flRightU, (corner & 2) ? flBottomV : flTopV );
		meshBuilder.TangentS3f( 0.0f, 1.0f, 0.0f );
		meshBuilder.TangentT3f( 1.0f, 0.0f, 0.0f );
		meshBuilder.Color4f( 1.0f, 1.0f, 1.0f, 1.0f );
		meshBuilder.AdvanceVertex();
	}

	meshBuilder.End();
	pMesh->Draw();

	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PopMatrix();

	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PopMatrix();

	if ( IsX360() )
	{
		// The product screen has more range than the movie, so the fade works better if the overlay draws after and fades out.
		// Fading the product screen out, modulate alpha [1..0]
		float flFadeDelta = RemapValClamped( Plat_FloatTime(), m_flMovieFadeInTime, m_flMovieFadeInTime + TRANSITION_TO_MOVIE_FADE_TIME, 1.0f, 0.0f );
		if ( flFadeDelta > 0.0f )
		{
			surface()->DrawSetColor( 255, 255, 255, flFadeDelta * 255.0f );
			surface()->DrawSetTexture( m_iMovieTransitionImage );
			surface()->DrawTexturedRect( 0, 0, GetWide(), GetTall() );
		}

		// goes from [0..1]
		flFadeDelta = 1.0f - flFadeDelta;
		if ( m_bFadeMusicUp )
		{
			CL4DBasePanel::GetSingleton().UpdateBackgroundMusicVolume( flFadeDelta );
			if ( flFadeDelta >= 1.0f )
			{
				// stop updating
				m_bFadeMusicUp = false;
			}
		}

		*pflFadeDelta = flFadeDelta;
	}

	if ( ENABLE_BIK_PERF_SPEW )
	{
		// timing debug code for bink playback
		static double flPreviousTime = -1.0;
		double flTime = Plat_FloatTime();
		double flDeltaTime = flTime - flPreviousTime;
		if ( flDeltaTime > 0.0 )
		{
			Warning( "%0.2lf sec*60 %0.2lf fps\n", flDeltaTime * 60.0, 1.0 / flDeltaTime );
		}
		flPreviousTime = flTime;
	}

	return true;
}

//=============================================================================
void CL4DBasePanel::PaintBackground()
{
	if ( !m_LevelLoading &&
		!GameUI().IsInLevel() &&
		!GameUI().IsInBackgroundLevel() )
	{
		int wide, tall;
		GetSize( wide, tall );

		if ( engine->IsTransitioningToLoad() )
		{
			// ensure the background is clear
			// the loading progress is about to take over in a few frames
			// this keeps us from flashing a different graphic
			surface()->DrawSetColor( 0, 0, 0, 255 );
			surface()->DrawSetTexture( m_iBackgroundImageID );
			surface()->DrawTexturedRect( 0, 0, wide, tall );
		}
		else
		{
			// Render the background movie
			float flFadeDelta;
			if ( !RenderBackgroundMovie( &flFadeDelta ) )
			{
				// movie failed used product screen as background
				surface()->DrawSetColor( 255, 255, 255, 255 );
				surface()->DrawSetTexture( m_iBackgroundImageID );
				surface()->DrawTexturedRect( 0, 0, wide, tall );
			}
			else
			{
				int xPos = 0.95f * wide - m_nProductImageWide;
				int yPos = 0.05f * tall;

				int logoAlpha = 10;
				if ( CL4DFrame *pAttractScreen = GetWindow( WT_ATTRACTSCREEN ) )
				{
					logoAlpha = 40;
				}

				// place the product logo
				surface()->DrawSetColor( 255, 255, 255, logoAlpha * flFadeDelta );
				surface()->DrawSetTexture( m_iProductImageID );
				surface()->DrawTexturedRect( xPos, yPos, xPos + m_nProductImageWide, yPos + m_nProductImageTall );
			}
		}
	}

#if defined( _X360 )
	if ( !m_LevelLoading && !GameUI().IsInLevel() && xbox_install_status.GetBool() )
	{
		DrawCopyStats();
	}
#endif
}

void CL4DBasePanel::OnCommand(const char *command)
{
	if ( !Q_stricmp( command, "QuitRestartNoConfirm" ) )
	{
		if ( IsX360() )
		{
			StartExitingProcess( false );
		}
	}
	else if ( !Q_stricmp( command, "RestartWithNewLanguage" ) )
	{
		if ( !IsX360() )
		{
			const char *pUpdatedAudioLanguage = Audio::GetUpdatedAudioLanguage();

			if ( pUpdatedAudioLanguage[ 0 ] != '\0' )
			{
				char szSteamURL[50];
				char szAppId[50];

				// hide everything while we quit
				SetVisible( false );
				vgui::surface()->RestrictPaintToSinglePanel( GetVPanel() );
				engine->ClientCmd_Unrestricted( "quit\n" );

				// Construct Steam URL. Pattern is steam://run/<appid>/<language>. (e.g. Ep1 In French ==> steam://run/380/french)
				Q_strcpy(szSteamURL, "steam://run/");
				V_snprintf( szAppId, sizeof(szAppId), "%d", engine->GetAppID() );
				Q_strcat( szSteamURL, szAppId, sizeof( szSteamURL ) );
				Q_strcat( szSteamURL, "/", sizeof( szSteamURL ) );
				Q_strcat( szSteamURL, pUpdatedAudioLanguage, sizeof( szSteamURL ) );

				// Set Steam URL for re-launch in registry. Launcher will check this registry key and exec it in order to re-load the game in the proper language
				vgui::system()->SetRegistryString("HKEY_CURRENT_USER\\Software\\Valve\\Source\\Relaunch URL", szSteamURL );
			}
		}
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}

bool CL4DBasePanel::IsReadyToWriteConfig( void )
{
	// For cert we only want to write config files is it has been at least 3 seconds
#ifdef _X360
	static ConVarRef r_host_write_last_time( "host_write_last_time" );
	return ( Plat_FloatTime() > r_host_write_last_time.GetFloat() + 3.05f );
#endif
	return false;
}

const char *CL4DBasePanel::GetUISoundName(  UISound_t UISound )
{
	switch ( UISound )
	{
	case UISOUND_BACK:
		return "UI/menu_back.wav";
	case UISOUND_ACCEPT:
		return "UI/menu_accept.wav";
	case UISOUND_INVALID:
		return "UI/menu_invalid.wav";
	case UISOUND_COUNTDOWN:
		return "UI/menu_countdown.wav";
	case UISOUND_FOCUS:
		return "UI/menu_focus.wav";
	case UISOUND_CLICK:
		return "UI/buttonclick.wav";
	case UISOUND_DENY:
		return "UI/menu_invalid.wav";
	}
	return NULL;
}

void CL4DBasePanel::PlayUISound( UISound_t UISound )
{
	const char *pSound = GetUISoundName( UISound );
	if ( pSound )
	{
		vgui::surface()->PlaySound( pSound );
	}
}

//=============================================================================
// Start system shutdown. Cannot be stopped.
// A Restart is cold restart, plays the intro movie again.
//=============================================================================
void CL4DBasePanel::StartExitingProcess( bool bWarmRestart )
{
	if ( !IsX360() )
	{
		// xbox only
		Assert( 0 );
		return;
	}

	if ( m_ExitingFrameCount )
	{
		// already fired
		return;
	}

#if defined( _X360 )
	// signal the installer to stop
	g_pXboxInstaller->Stop();
#endif

	// cold restart or warm
	m_bWarmRestartMode = bWarmRestart;

	// the exiting screen will transition to obscure all the game and UI
	OpenWindow( WT_TRANSITIONSCREEN, 0, false );

	// must let a non trivial number of screen swaps occur to stabilize image
	// ui runs in a constrained state, while shutdown is occurring
	m_ExitingFrameCount = 15;

	// exiting cannot be stopped
	// do not allow any input to occur
	g_pInputSystem->DetachFromWindow();

	// start shutting down systems
	engine->StartXboxExitingProcess();
}

void CL4DBasePanel::OnSetFocus()
{
	BaseClass::OnSetFocus();
	if ( IsPC() )
	{
		GameConsole().Hide();
	}
}

void CL4DBasePanel::OnMovedPopupToFront()
{
	if ( IsPC() )
	{
		GameConsole().Hide();
	}
}

bool CL4DBasePanel::IsBackgroundMusicPlaying()
{
	if ( m_backgroundMusic.IsEmpty() )
		return false;

	if ( m_nBackgroundMusicGUID == 0 )
		return false;
	
	return enginesound->IsSoundStillPlaying( m_nBackgroundMusicGUID );
}

// per Morasky
#define BACKGROUND_MUSIC_DUCK	0.15f

bool CL4DBasePanel::StartBackgroundMusic( float fVol )
{
	if ( IsBackgroundMusicPlaying() )
		return true;
	
	if ( m_backgroundMusic.IsEmpty() )
		return false;

	// trying to exit, cannot start it
	if ( m_ExitingFrameCount )
		return false;

	int guid = enginesound->EmitAmbientSound( m_backgroundMusic, BACKGROUND_MUSIC_DUCK * fVol );
	if ( guid > 0 )
	{
		m_nBackgroundMusicGUID = guid;
	}	
	
	return ( m_nBackgroundMusicGUID != 0 );
}

void CL4DBasePanel::UpdateBackgroundMusicVolume( float fVol )
{
	if ( !IsBackgroundMusicPlaying() )
		return;

	// mixes too loud against soft ui sounds
	enginesound->SetVolumeByGuid( m_nBackgroundMusicGUID, BACKGROUND_MUSIC_DUCK * fVol );
}

void CL4DBasePanel::ReleaseBackgroundMusic()
{
	if ( m_backgroundMusic.IsEmpty() )
		return;

	if ( m_nBackgroundMusicGUID == 0 )
		return;

	// need to stop the sound now, do not queue the stop
	// we must release the 2-5 MB held by this resource
	enginesound->StopSoundByGuid( m_nBackgroundMusicGUID, true );
#if defined( _X360 )
	enginesound->UnloadSound( m_backgroundMusic );
#endif

	m_nBackgroundMusicGUID = 0;
}

void CL4DBasePanel::SafeNavigateTo( Panel *pExpectedFrom, Panel *pDesiredTo, bool bAllowStealFocus )
{
	Panel *pOriginalFocus = ipanel()->GetPanel( GetCurrentKeyFocus(), GetModuleName() );
	bool bSomeoneElseHasFocus = pOriginalFocus && (pOriginalFocus != pExpectedFrom);
	bool bActuallyChangingFocus = (pExpectedFrom != pDesiredTo);
	bool bNeedToReturnKeyFocus = !bAllowStealFocus && bSomeoneElseHasFocus && bActuallyChangingFocus;

	pDesiredTo->NavigateTo();

	if ( bNeedToReturnKeyFocus )
	{
		pDesiredTo->NavigateFrom();
		pOriginalFocus->NavigateTo();
	}
}

#if !defined( NO_STEAM ) 

//-----------------------------------------------------------------------------
void CL4DBasePanel::UpdateAddOnState( void )
{
	Assert( m_bAddOnsLoaded == false );
	Assert( m_bAddOnsCollected );

	UGCHandle_t hCurrentDownload = workshop->GetCurrentUGCDownloadHandle();

	// Check the state of each pending download to see if it's completed
	FOR_EACH_VEC_BACK( m_PendingAddOnDownloads, itr )
	{
		const PublishedFileInfo_t *pInfo = workshop->GetPublishedFileInfoByID( m_PendingAddOnDownloads[itr] );
		if ( pInfo )
		{
			// If the download is complete, kick this out of our pending list
			UGCFileRequestStatus_t status = workshop->WorkshopManager()->GetUGCFileRequestStatus( pInfo->m_hFile );
			if ( status == UGCFILEREQUEST_FINISHED )
			{
				m_PendingAddOnDownloads.FastRemove( itr );
				m_pCurrentAddOnDownload = NULL;
				continue;
			}
			else if ( status == UGCFILEREQUEST_ERROR )
			{
				// If you've hit this, then there was an error downloading the addon from the UGC server
				Assert( 0 );
				// Log_Warning( LOG_WORKSHOP, "Encountered error while downloading UGC file (%llu)", pFileInfo->m_hFile );
				m_PendingAddOnDownloads.FastRemove( itr );
				m_pCurrentAddOnDownload = NULL;
				continue;
			}

			// Check if this is our active download
			if ( pInfo->m_hFile == hCurrentDownload )
			{
				m_pCurrentAddOnDownload = pInfo;
			}
		}
		else
		{
			// This means that we've somehow lost our reference to this Workshop file (either an error occurred or it was deleted)
			Assert( m_pCurrentAddOnDownload != NULL );
			m_PendingAddOnDownloads.FastRemove( itr );
			m_pCurrentAddOnDownload = NULL;
			continue;
		}
	}

	// See if we've just finished
	// NOTE: If we're not allowed to reload the VPKs at this point, the menu will wait until it's able to at a later time
	if ( m_PendingAddOnDownloads.Count() == 0 )
	{
		m_nNumDownloadsTotal = 0;
		m_pCurrentAddOnDownload = NULL;

		// If we're at a point where VPKs can be reloaded, do so
		if ( MayRefreshVPKs() )
		{
			engine->ExecuteClientCmd( "update_addon_paths; mission_reload" );
			m_bAddOnsLoaded = true;

			// If the add-on window is up, then tell it to refresh and show the new content
			Addons *pAddonDialog = dynamic_cast<Addons *>(GetWindow( WT_ADDONS ) );
			if ( pAddonDialog && pAddonDialog->IsVisible() )
			{
				PostMessage( pAddonDialog, new KeyValues( "AddOnLoadComplete" ) );
			}

			// If the main menu is up, then tell it to refresh to pick up custom skins
			MainMenu *pMainMenu = dynamic_cast<MainMenu *>(GetWindow( WT_MAINMENU ) );
			if ( pMainMenu && pMainMenu->IsVisible() )
			{
				PostMessage( pMainMenu, new KeyValues( "AddOnLoadComplete" ) );
			}
		}
	}

	// Update with our current state
	m_pWorkshopDownloadPanel->Update();
}

//=============================================================================
bool CL4DBasePanel::MayRefreshVPKs( void ) const
{
	// Not allowed if we're in a session
	if ( engine->IsConnected() || engine->IsInGame() )
		return false;

	// Can't go while loading a level
	if ( CL4DBasePanel::GetSingleton().IsLevelLoading() )
		return false;

	return true;
}

//=============================================================================
void CL4DBasePanel::ReloadAddons( void )
{
	m_PendingAddOnDownloads.Purge();	
	m_bAddOnsLoaded = m_bAddOnsCollected = false;
	m_nNumDownloadsTotal = 0;
}

//=============================================================================
bool CL4DBasePanel::GetAddOnDownloadProgress( int *pNumDownloads /*= NULL*/, int *pTotalDownloads /*=NULL*/, float *pDownloadPercentage /*= NULL*/, const PublishedFileInfo_t **pInfo /*=NULL*/ )
{
	if ( pNumDownloads != NULL )
	{
		*pNumDownloads = m_PendingAddOnDownloads.Count();
	}

	if ( pTotalDownloads != NULL )
	{
		*pTotalDownloads = m_nNumDownloadsTotal;
	}

	if ( pDownloadPercentage != NULL || pInfo != NULL )
	{
		if ( m_pCurrentAddOnDownload == NULL )
			return false;

		if ( pInfo != NULL )
		{
			*pInfo = m_pCurrentAddOnDownload;
		}

		if ( pDownloadPercentage != NULL )
		{
			*pDownloadPercentage = workshop->WorkshopManager()->GetUGCFileDownloadProgress( m_pCurrentAddOnDownload->m_hFile );
		}
	}

	return true;
}

#endif // !NO_STEAM