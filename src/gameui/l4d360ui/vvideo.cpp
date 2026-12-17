//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=======================================================================================//

#include "vvideo.h"
#include "vfooterpanel.h"
#include "vdropdownmenu.h"
#include "vslidercontrol.h"
#include "vhybridbutton.h"
#include "engineinterface.h"
#include "igameuifuncs.h"
#include "gameui_util.h"
#include "vgui/isurface.h"
#include "modes.h"
#include "videocfg/videocfg.h"
#include "vgenericconfirmation.h"
#include "gameui_interface.h"
#include "game/client/igameclientgraphicsdx12.h"
#include "filesystem.h"
#include "tier1/convar.h"
#include "tier1/fmtstr.h"
#include "vgui/IInput.h"
#include "vgui/ILocalize.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ScrollBar.h"

#include "materialsystem/materialsystem_config.h"

#ifdef _X360
#include "xbox/xbox_launch.h"
#endif

#if defined( USE_SDL )
#include "SDL.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;


#define VIDEO_ANTIALIAS_COMMAND_PREFIX "_antialias"
#define VIDEO_RESLUTION_COMMAND_PREFIX "_res"

#define MAX_VIDEO_DISPLAYS 6

int GetScreenAspectMode( int width, int height );
void GetResolutionName( vmode_t *mode, char *sz, int sizeofsz, int desktopWidth, int desktopHeight );


void SetFlyoutButtonText( const char *pchCommand, FlyoutMenu *pFlyout, const char *pchNewText )
{
	Button *pButton = pFlyout->FindChildButtonByCommand( pchCommand );
	if ( pButton )
	{
		pButton->SetText( pchNewText );
		pButton->SetVisible( true );
	}
}

#ifndef POSIX
void AcceptPagedPoolMemWarningCallback()
{
	Video *self = static_cast<Video*>( CL4DBasePanel::GetSingleton().GetWindow( WT_VIDEO ) );
	if( self )
	{
		self->OpenPagedPoolMem();
	}
}

void PagedPoolMemOpenned( DropDownMenu *pDropDownMenu, FlyoutMenu *pFlyoutMenu )
{
	GenericConfirmation* confirmation = 
		static_cast< GenericConfirmation* >( CL4DBasePanel::GetSingleton().OpenWindow( WT_GENERICCONFIRMATION, CL4DBasePanel::GetSingleton().GetWindow( WT_VIDEO ), false ) );

	GenericConfirmation::Data_t data;

	data.pWindowTitle = "#L4D360UI_VideoOptions_Paged_Pool_Mem";
	data.pMessageText = "#L4D360UI_VideoOptions_Paged_Pool_Mem_Info";

	data.bOkButtonEnabled = true;
	data.pfnOkCallback = AcceptPagedPoolMemWarningCallback;

	confirmation->SetUsageData(data);
}
#endif

//-----------------------------------------------------------------------------
// Purpose: Get display index we will go fullscreen on.
//-----------------------------------------------------------------------------
static int getSDLDisplayIndex()
{
#if defined( USE_SDL )
	static ConVarRef sdl_displayindex( "sdl_displayindex" );

	Assert( sdl_displayindex.IsValid() );
	return sdl_displayindex.IsValid() ? sdl_displayindex.GetInt() : 0;
#else
	return 0;
#endif
}

//-----------------------------------------------------------------------------
// Purpose: Get display index we are currently fullscreen on. (or -1 if none).
//-----------------------------------------------------------------------------
static int getSDLDisplayIndexFullscreen()
{
#if defined( USE_SDL )
	static ConVarRef sdl_displayindex_fullscreen( "sdl_displayindex_fullscreen" );

	Assert( sdl_displayindex_fullscreen.IsValid() );
	return sdl_displayindex_fullscreen.IsValid() ? sdl_displayindex_fullscreen.GetInt() : -1;
#else
	return 0;
#endif
}

//=============================================================================
Video::Video(Panel *parent, const char *panelName):
BaseClass(parent, panelName)
{
	GameUI().PreventEngineHideGameUI();
	SetDeleteSelfOnClose(true);

	SetProportional( true );

	SetUpperGarnishEnabled(true);
	SetLowerGarnishEnabled(true);

	m_drpAspectRatio = NULL;
	m_drpResolution = NULL;
	m_drpDisplayMode = NULL;
	m_sldFilmGrain = NULL;
	m_sldBrightness = NULL;

	m_btnAdvanced = NULL;

	m_drpModelDetail = NULL;
#ifndef POSIX
	m_drpPagedPoolMem = NULL;
#endif
	m_drpQueuedMode = NULL;
	m_drpAntialias = NULL;
	m_drpFiltering = NULL;
	m_drpVSync = NULL;
	m_drpShaderDetail = NULL;
	m_drpCPUDetail = NULL;

	m_btnUseRecommended = NULL;
	m_btnCancel = NULL;
	m_btnDone = NULL;

	m_btn3rdPartyCredits = NULL;
	m_btnGraphicsDX12 = NULL;

	CGameUIConVarRef mat_grain_scale_override( "mat_grain_scale_override" );
	m_flFilmGrainInitialValue = mat_grain_scale_override.GetFloat();

	CGameUIConVarRef mat_monitorgamma( "mat_monitorgamma" );
	m_flGammaInitialValue = mat_monitorgamma.GetFloat();

	m_bDirtyValues = false;
}

//=============================================================================
Video::~Video()
{
	GameUI().AllowEngineHideGameUI();
}

#ifndef POSIX
void Video::OpenPagedPoolMem( void )
{
	if ( m_drpPagedPoolMem )
	{
		m_drpPagedPoolMem->SetOpenCallback( NULL );
		m_drpPagedPoolMem->OnCommand( "FlmPagedPoolMem" );
	}
}
#endif

//=============================================================================
void Video::SetupActivateData( void )
{
	const MaterialSystem_Config_t &config = materials->GetCurrentConfigForVideoCard();
	m_iResolutionWidth = config.m_VideoMode.m_Width;
	m_iResolutionHeight = config.m_VideoMode.m_Height;
	m_iAspectRatio = GetScreenAspectMode( m_iResolutionWidth, m_iResolutionHeight );
	m_bWindowed = config.Windowed();
	m_bNoBorder = config.NoWindowBorder();
	m_iFullscreenIndex = getSDLDisplayIndexFullscreen();

	CGameUIConVarRef gpu_mem_level( "gpu_mem_level" );
	m_iModelTextureDetail = clamp( gpu_mem_level.GetInt(), 0, 2);

	CGameUIConVarRef mem_level( "mem_level" );
	m_iPagedPoolMem = clamp( mem_level.GetInt(), 0, 2);

	CGameUIConVarRef mat_antialias( "mat_antialias" );
	CGameUIConVarRef mat_aaquality( "mat_aaquality" );
	m_nAASamples = mat_antialias.GetInt();
	m_nAAQuality = mat_aaquality.GetInt();

	CGameUIConVarRef mat_forceaniso( "mat_forceaniso" );
	m_iFiltering = mat_forceaniso.GetInt();

	CGameUIConVarRef mat_vsync( "mat_vsync" );
	m_bVSync = mat_vsync.GetBool();

	CGameUIConVarRef mat_triplebuffered( "mat_triplebuffered" );
	m_bTripleBuffered = mat_triplebuffered.GetBool();

	CGameUIConVarRef mat_queue_mode( "mat_queue_mode" );
	m_iQueuedMode = mat_queue_mode.GetInt();

	CGameUIConVarRef gpu_level( "gpu_level" );
	m_iGPUDetail = clamp( gpu_level.GetInt(), 0, 3 );

	CGameUIConVarRef cpu_level( "cpu_level" );
	m_iCPUDetail = clamp( cpu_level.GetInt(), 0, 2 );
}

//=============================================================================
bool Video::SetupRecommendedActivateData( void )
{
#ifdef _X360
	AssertMsg( false, "VideoCFG is not supported on 360." );
	return false;
#else
	KeyValues *pConfigKeys = new KeyValues( "VideoConfig" );
	if ( !pConfigKeys )
		return false;

	if ( !ReadCurrentVideoConfig( pConfigKeys, true ) )
	{
		pConfigKeys->deleteThis();
		return false;
	}

	m_iFullscreenIndex = getSDLDisplayIndexFullscreen();
	m_iResolutionWidth = pConfigKeys->GetInt( "setting.defaultres", 0 );
	m_iResolutionHeight = pConfigKeys->GetInt( "setting.defaultresheight", 0 );

	if ( m_iResolutionWidth < 640 || m_iResolutionHeight < 480 )
	{
		m_iResolutionWidth = 640;
		m_iResolutionHeight = 480;

#if defined( USE_SDL )
		SDL_Rect rect;

		// On SDL, grab the size of whatever the display we'd wind up going fullscreen on
		//	and use that to set the recommended size and aspect ratio.
		if ( !SDL_GetDisplayBounds( m_iFullscreenIndex, &rect ) )
		{
			m_iResolutionWidth = rect.w;
			m_iResolutionHeight = rect.h;
		}
#endif
	}

	m_iAspectRatio = GetScreenAspectMode( m_iResolutionWidth, m_iResolutionHeight );
	m_bWindowed = !pConfigKeys->GetBool( "setting.fullscreen", true );
	m_bNoBorder = pConfigKeys->GetBool( "setting.nowindowborder", false );
	m_iModelTextureDetail = clamp( pConfigKeys->GetInt( "setting.gpu_mem_level", 0 ), 0, 2 );
	m_iPagedPoolMem = clamp( pConfigKeys->GetInt( "setting.mem_level", 0 ), 0, 2 );
	m_nAASamples = pConfigKeys->GetInt( "setting.mat_antialias", 0 );
	m_nAAQuality = pConfigKeys->GetInt( "setting.mat_aaquality", 0 );
	m_iFiltering = pConfigKeys->GetInt( "setting.mat_forceaniso", 1 );
	m_bVSync = pConfigKeys->GetBool( "setting.mat_vsync", true );
	m_bTripleBuffered = pConfigKeys->GetBool( "setting.mat_triplebuffered", false );
	m_iGPUDetail = pConfigKeys->GetInt( "setting.gpu_level", 0 );
	m_iCPUDetail = pConfigKeys->GetInt( "setting.cpu_level", 0 );
	m_flFilmGrain = pConfigKeys->GetFloat( "setting.mat_grain_scale_override", 1.0f );
	m_iQueuedMode = pConfigKeys->GetInt( "setting.mat_queue_mode", -1 );

	pConfigKeys->deleteThis();

	return true;
#endif
}

void Video::OpenThirdPartyVideoCreditsDialog()
{
	if (!m_OptionsSubVideoThirdPartyCreditsDlg.Get())
	{
		m_OptionsSubVideoThirdPartyCreditsDlg = new COptionsSubVideoThirdPartyCreditsDlg(GetVParent());
	}
	m_OptionsSubVideoThirdPartyCreditsDlg->Activate();
}

//=============================================================================
void Video::Activate( bool bRecommendedSettings )
{
	BaseClass::Activate();

	if ( !bRecommendedSettings )
	{
		SetupActivateData();
	}
	else
	{
		if ( !SetupRecommendedActivateData() )
			return;
	}

	if ( m_drpAspectRatio )
	{
		switch ( m_iAspectRatio )
		{
		default:
		case 0:
			m_drpAspectRatio->SetCurrentSelection( "#GameUI_AspectNormal" );
			break;
		case 1:
			m_drpAspectRatio->SetCurrentSelection( "#GameUI_AspectWide16x9" );
			break;
		case 2:
			m_drpAspectRatio->SetCurrentSelection( "#GameUI_AspectWide16x10" );
			break;
		}

		FlyoutMenu *pFlyout = m_drpAspectRatio->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	// retail L4D2: monitor gamma only applies fullscreen
	SetControlEnabled( "SldBrightness", !m_bWindowed );

	if ( m_drpDisplayMode )
	{
		FlyoutMenu *pFlyout = m_drpDisplayMode->GetCurrentFlyout();

		if ( pFlyout )
		{
#if defined( USE_SDL )
			int numVideoDisplays = SDL_GetNumVideoDisplays();
#else
			int numVideoDisplays = 1;
#endif

			if ( numVideoDisplays > 1 )
			{
				Button *pButton = pFlyout->FindChildButtonByCommand( "#GameUI_Fullscreen" );

				if ( pButton )
				{
					// We've got multimon - change "Fullscreen" to "Fullscreen (0)".
					SetFlyoutButtonText( "#GameUI_Fullscreen", pFlyout, "#GameUI_Fullscreen0" );
				}
			}

			// Change the height to fit the active items. Item count = windowed + windowed_no_border + numVideoDisplays.
			pFlyout->SetBGTall( ( 2 + numVideoDisplays ) * 20 + 5 );

			for ( int i = numVideoDisplays; i < MAX_VIDEO_DISPLAYS; i++ )
			{
				// Disable the extra fullscreen items.
				char szCurrentButton[ 128 ];

				V_sprintf_safe( szCurrentButton, "#GameUI_Fullscreen%d", i );

				Button *pButton = pFlyout->FindChildButtonByCommand( szCurrentButton );
				if ( pButton )
				{
					pButton->SetVisible( false );
				}
			}
		}

		if ( m_bWindowed )
		{
			if ( m_bNoBorder )
			{
				m_drpDisplayMode->SetCurrentSelection( "#L4D360UI_VideoOptions_Windowed_NoBorder" );
			}
			else
			{
				m_drpDisplayMode->SetCurrentSelection( "#GameUI_Windowed" );
			}
		}
		else
		{
			int displayIndex = getSDLDisplayIndexFullscreen();

			if ( displayIndex > 0 )
			{
				char szCurrentButton[ 128 ];

				V_sprintf_safe( szCurrentButton, "#GameUI_Fullscreen%d", displayIndex );
				m_drpDisplayMode->SetCurrentSelection( szCurrentButton );
			}
			else
			{
				m_drpDisplayMode->SetCurrentSelection( "#GameUI_Fullscreen" );
			}
		}

		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( m_drpResolution )
	{
		FlyoutMenu *pFlyout = m_drpResolution->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( m_sldBrightness )
	{
		m_sldBrightness->Reset();
	}

	if ( m_sldFilmGrain )
	{
		if ( !bRecommendedSettings )
		{
			m_sldFilmGrain->Reset();
		}
		else
		{
			m_sldFilmGrain->SetCurrentValue( m_flFilmGrain );
			m_sldFilmGrain->ResetSliderPosAndDefaultMarkers();
		}
	}

	if ( m_drpModelDetail )
	{
		switch ( m_iModelTextureDetail )
		{
		case 0:
			m_drpModelDetail->SetCurrentSelection( "ModelDetailLow" );
			break;
		case 1:
			m_drpModelDetail->SetCurrentSelection( "ModelDetailMedium" );
			break;
		case 2:
			m_drpModelDetail->SetCurrentSelection( "ModelDetailHigh" );
			break;
		}

		FlyoutMenu *pFlyout = m_drpModelDetail->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

#ifndef POSIX
	if ( m_drpPagedPoolMem )
	{
		switch ( m_iPagedPoolMem )
		{
		case 0:
			m_drpPagedPoolMem->SetCurrentSelection( "PagedPoolMemLow" );
			break;
		case 1:
			m_drpPagedPoolMem->SetCurrentSelection( "PagedPoolMemMedium" );
			break;
		case 2:
			m_drpPagedPoolMem->SetCurrentSelection( "PagedPoolMemHigh" );
			break;
		}
		
		m_drpPagedPoolMem->SetOpenCallback( PagedPoolMemOpenned );

		FlyoutMenu *pFlyout = m_drpPagedPoolMem->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}
#endif

	if ( m_drpAntialias )
	{
		FlyoutMenu *pFlyout = m_drpAntialias->GetCurrentFlyout();
		if ( pFlyout )
		{
			char szCurrentButton[ 32 ];
			Q_strncpy( szCurrentButton, VIDEO_ANTIALIAS_COMMAND_PREFIX, sizeof( szCurrentButton ) );

			int iCommandNumberPosition = Q_strlen( szCurrentButton );
			szCurrentButton[ iCommandNumberPosition + 1 ] = '\0';

			// We start with no entries
			m_nNumAAModes = 0;

			// Always have the possibility of no AA
			Assert( m_nNumAAModes < MAX_DYNAMIC_AA_MODES );
			szCurrentButton[ iCommandNumberPosition ] = m_nNumAAModes + '0';
			SetFlyoutButtonText( szCurrentButton, pFlyout, "#GameUI_None" );

			m_nAAModes[m_nNumAAModes].m_nNumSamples = 1;
			m_nAAModes[m_nNumAAModes].m_nQualityLevel = 0;
			m_nNumAAModes++;

			// Add other supported AA settings
			if ( materials->SupportsMSAAMode(2) )
			{
				Assert( m_nNumAAModes < MAX_DYNAMIC_AA_MODES );
				szCurrentButton[ iCommandNumberPosition ] = m_nNumAAModes + '0';
				SetFlyoutButtonText( szCurrentButton, pFlyout, "#GameUI_2X" );

				m_nAAModes[m_nNumAAModes].m_nNumSamples = 2;
				m_nAAModes[m_nNumAAModes].m_nQualityLevel = 0;
				m_nNumAAModes++;
			}

			if ( materials->SupportsMSAAMode(4) )
			{
				Assert( m_nNumAAModes < MAX_DYNAMIC_AA_MODES );
				szCurrentButton[ iCommandNumberPosition ] = m_nNumAAModes + '0';
				SetFlyoutButtonText( szCurrentButton, pFlyout, "#GameUI_4X" );

				m_nAAModes[m_nNumAAModes].m_nNumSamples = 4;
				m_nAAModes[m_nNumAAModes].m_nQualityLevel = 0;
				m_nNumAAModes++;
			}

			if ( materials->SupportsMSAAMode(6) )
			{
				Assert( m_nNumAAModes < MAX_DYNAMIC_AA_MODES );
				szCurrentButton[ iCommandNumberPosition ] = m_nNumAAModes + '0';
				SetFlyoutButtonText( szCurrentButton, pFlyout, "#GameUI_6X" );

				m_nAAModes[m_nNumAAModes].m_nNumSamples = 6;
				m_nAAModes[m_nNumAAModes].m_nQualityLevel = 0;
				m_nNumAAModes++;
			}

			if ( materials->SupportsCSAAMode(4, 2) )							// nVidia CSAA			"8x"
			{
				Assert( m_nNumAAModes < MAX_DYNAMIC_AA_MODES );
				szCurrentButton[ iCommandNumberPosition ] = m_nNumAAModes + '0';
				SetFlyoutButtonText( szCurrentButton, pFlyout, "#GameUI_8X_CSAA" );

				m_nAAModes[m_nNumAAModes].m_nNumSamples = 4;
				m_nAAModes[m_nNumAAModes].m_nQualityLevel = 2;
				m_nNumAAModes++;
			}

			if ( materials->SupportsCSAAMode(4, 4) )							// nVidia CSAA			"16x"
			{
				Assert( m_nNumAAModes < MAX_DYNAMIC_AA_MODES );
				szCurrentButton[ iCommandNumberPosition ] = m_nNumAAModes + '0';
				SetFlyoutButtonText( szCurrentButton, pFlyout, "#GameUI_16X_CSAA" );

				m_nAAModes[m_nNumAAModes].m_nNumSamples = 4;
				m_nAAModes[m_nNumAAModes].m_nQualityLevel = 4;
				m_nNumAAModes++;
			}

			if ( materials->SupportsMSAAMode(8) )
			{
				Assert( m_nNumAAModes < MAX_DYNAMIC_AA_MODES );
				szCurrentButton[ iCommandNumberPosition ] = m_nNumAAModes + '0';
				SetFlyoutButtonText( szCurrentButton, pFlyout, "#GameUI_8X" );

				m_nAAModes[m_nNumAAModes].m_nNumSamples = 8;
				m_nAAModes[m_nNumAAModes].m_nQualityLevel = 0;
				m_nNumAAModes++;
			}

			if ( materials->SupportsCSAAMode(8, 2) )							// nVidia CSAA			"16xQ"
			{
				Assert( m_nNumAAModes < MAX_DYNAMIC_AA_MODES );
				szCurrentButton[ iCommandNumberPosition ] = m_nNumAAModes + '0';
				SetFlyoutButtonText( szCurrentButton, pFlyout, "#GameUI_16XQ_CSAA" );

				m_nAAModes[m_nNumAAModes].m_nNumSamples = 8;
				m_nAAModes[m_nNumAAModes].m_nQualityLevel = 2;
				m_nNumAAModes++;
			}

			// Change the height to fit the active items
			pFlyout->SetBGTall( m_nNumAAModes * 20 + 5 );

			// Disable the remaining possible choices
			for ( int i = m_nNumAAModes; i <= 9; ++i )
			{
				szCurrentButton[ iCommandNumberPosition ] = i + '0';

				Button *pButton = pFlyout->FindChildButtonByCommand( szCurrentButton );
				if ( pButton )
				{
					pButton->SetVisible( false );
				}
			}

			// Select the currently set type
			m_iAntiAlias = FindMSAAMode( m_nAASamples, m_nAAQuality );
			szCurrentButton[ iCommandNumberPosition ] = m_iAntiAlias + '0';
			m_drpAntialias->SetCurrentSelection( szCurrentButton );

			pFlyout->SetListener( this );
		}
	}

	if ( m_drpFiltering )
	{
		switch ( m_iFiltering )
		{
		case 0:
			m_drpFiltering->SetCurrentSelection( "#GameUI_Bilinear" );
			break;
		case 1:
			m_drpFiltering->SetCurrentSelection( "#GameUI_Trilinear" );
			break;
		case 2:
			m_drpFiltering->SetCurrentSelection( "#GameUI_Anisotropic2X" );
			break;
		case 4:
			m_drpFiltering->SetCurrentSelection( "#GameUI_Anisotropic4X" );
			break;
		case 8:
			m_drpFiltering->SetCurrentSelection( "#GameUI_Anisotropic8X" );
			break;
		case 16:
			m_drpFiltering->SetCurrentSelection( "#GameUI_Anisotropic16X" );
			break;
		default:
			m_drpFiltering->SetCurrentSelection( "#GameUI_Trilinear" );
			m_iFiltering = 1;
			break;
		}

		FlyoutMenu *pFlyout = m_drpFiltering->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( m_drpVSync )
	{
		if ( m_bVSync )
		{
			if ( m_bTripleBuffered )
			{
				m_drpVSync->SetCurrentSelection( "VSyncTripleBuffered" );
			}
			else
			{
				m_drpVSync->SetCurrentSelection( "VSyncEnabled" );
			}
		}
		else
		{
			m_drpVSync->SetCurrentSelection( "VSyncDisabled" );
		}

		FlyoutMenu *pFlyout = m_drpVSync->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( m_drpQueuedMode )
	{
		// Only allow the options on multi-processor machines.
		if ( GetCPUInformation().m_nPhysicalProcessors >= 2 )
		{
			if ( m_iQueuedMode != 0 )
			{
				m_drpQueuedMode->SetCurrentSelection( "QueuedModeEnabled" );
			}
			else
			{
				m_drpQueuedMode->SetCurrentSelection( "QueuedModeDisabled" );
			}

			FlyoutMenu *pFlyout = m_drpQueuedMode->GetCurrentFlyout();
			if ( pFlyout )
			{
				pFlyout->SetListener( this );
			}
		}
		else
		{
			m_drpQueuedMode->SetEnabled( false );
		}
	}

	if ( m_drpShaderDetail )
	{
		switch ( m_iGPUDetail )
		{
		case 0:
			m_drpShaderDetail->SetCurrentSelection( "ShaderDetailLow" );
			break;
		case 1:
			m_drpShaderDetail->SetCurrentSelection( "ShaderDetailMedium" );
			break;
		case 2:
			m_drpShaderDetail->SetCurrentSelection( "ShaderDetailHigh" );
			break;
		case 3:
			m_drpShaderDetail->SetCurrentSelection( "ShaderDetailVeryHigh" );
			break;
		}

		FlyoutMenu *pFlyout = m_drpShaderDetail->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	if ( m_drpCPUDetail )
	{
		switch ( m_iCPUDetail )
		{
		case 0:
			m_drpCPUDetail->SetCurrentSelection( "CPUDetailLow" );
			break;
		case 1:
			m_drpCPUDetail->SetCurrentSelection( "CPUDetailMedium" );
			break;
		case 2:
			m_drpCPUDetail->SetCurrentSelection( "CPUDetailHigh" );
			break;
		}

		FlyoutMenu *pFlyout = m_drpCPUDetail->GetCurrentFlyout();
		if ( pFlyout )
		{
			pFlyout->SetListener( this );
		}
	}

	UpdateFooter();
	
	if ( !bRecommendedSettings )
	{
		if ( m_drpAspectRatio )
		{
			if ( m_ActiveControl )
				m_ActiveControl->NavigateFrom( );
			m_drpAspectRatio->NavigateTo();
			m_ActiveControl = m_drpAspectRatio;
		}
	}
}

void Video::OnThink()
{
	BaseClass::OnThink();

	bool needsActivate = false;

	if( !m_sldBrightness )
	{
		m_sldBrightness = dynamic_cast< SliderControl* >( FindChildByName( "SldBrightness" ) );
		needsActivate = true;
	}

	if( !m_drpAspectRatio )
	{
		m_drpAspectRatio = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpAspectRatio" ) );
		needsActivate = true;
	}

	if( !m_drpResolution )
	{
		m_drpResolution = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpResolution" ) );
		needsActivate = true;
	}

	if( !m_drpDisplayMode )
	{
		m_drpDisplayMode = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpDisplayMode" ) );
		needsActivate = true;
	}

	if( !m_sldFilmGrain )
	{
		m_sldFilmGrain = dynamic_cast< SliderControl* >( FindChildByName( "SldFilmGrain" ) );
		needsActivate = true;
	}

	if( !m_btnAdvanced )
	{
		m_btnAdvanced = dynamic_cast< L4D360HybridButton* >( FindChildByName( "BtnAdvanced" ) );
		needsActivate = true;
	}

	if( !m_drpModelDetail )
	{
		m_drpModelDetail = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpModelDetail" ) );
		needsActivate = true;
	}

#ifndef POSIX
	if( !m_drpPagedPoolMem )
	{
		m_drpPagedPoolMem = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpPagedPoolMem" ) );
		needsActivate = true;
	}
#endif

	if( !m_drpAntialias )
	{
		m_drpAntialias = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpAntialias" ) );
		needsActivate = true;
	}

	if( !m_drpFiltering )
	{
		m_drpFiltering = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpFiltering" ) );
		needsActivate = true;
	}

	if( !m_drpVSync )
	{
		m_drpVSync = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpVSync" ) );
		needsActivate = true;
	}

	if( !m_drpQueuedMode )
	{
		m_drpQueuedMode = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpQueuedMode" ) );
		needsActivate = true;
	}

	if( !m_drpShaderDetail )
	{
		m_drpShaderDetail = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpShaderDetail" ) );
		needsActivate = true;
	}

	if( !m_drpCPUDetail )
	{
		m_drpCPUDetail = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpCPUDetail" ) );
		needsActivate = true;
	}

	if( !m_btnUseRecommended )
	{
		m_btnUseRecommended = dynamic_cast< L4D360HybridButton* >( FindChildByName( "BtnUseRecommended" ) );
		needsActivate = true;
	}

	if( !m_btnCancel )
	{
		m_btnCancel = dynamic_cast< L4D360HybridButton* >( FindChildByName( "BtnCancel" ) );
		needsActivate = true;
	}

	if( !m_btnDone )
	{
		m_btnDone = dynamic_cast< L4D360HybridButton* >( FindChildByName( "BtnDone" ) );
		needsActivate = true;
	}

	if( !m_btn3rdPartyCredits )
	{
		m_btn3rdPartyCredits = dynamic_cast< L4D360HybridButton* >( FindChildByName( "Btn3rdPartyCredits" ) );
		needsActivate = true;
	}

	if( !m_btnGraphicsDX12 )
	{
		m_btnGraphicsDX12 = dynamic_cast< L4D360HybridButton* >( FindChildByName( "BtnGraphicsDX12" ) );
		needsActivate = true;
	}

	if( needsActivate )
	{
		Activate();
	}
}

void Video::OnKeyCodePressed(KeyCode code)
{
	int joystick = GetJoystickForCode( code );
	int userId = CL4DBasePanel::GetSingleton().GetLastActiveUserId();
	if ( joystick != userId || joystick < 0 )
	{	
		return;
	}

	switch ( GetBaseButtonCode( code ) )
	{
	case KEY_XBUTTON_B:
		// nav back
		BaseClass::OnKeyCodePressed(code);
		break;

	default:
		BaseClass::OnKeyCodePressed(code);
		break;
	}
}

//=============================================================================
void Video::OnCommand(const char *command)
{
	static const char strGameUIFullscreenCmd[] = "#GameUI_Fullscreen";

	if ( !Q_strcmp( command, "#GameUI_AspectNormal" ) )
	{
		m_iAspectRatio = 0;
		m_bDirtyValues = true;
		PrepareResolutionList();
	}
	else if ( !Q_strcmp( command, "#GameUI_AspectWide16x9" ) )
	{
		m_iAspectRatio = 1;
		m_bDirtyValues = true;
		PrepareResolutionList();
	}
	else if ( !Q_strcmp( command, "#GameUI_AspectWide16x10" ) )
	{
		m_iAspectRatio = 2;
		m_bDirtyValues = true;
		PrepareResolutionList();
	}
	else if ( StringHasPrefix( command, VIDEO_RESLUTION_COMMAND_PREFIX ) )
	{
		int iCommandNumberPosition = Q_strlen( VIDEO_RESLUTION_COMMAND_PREFIX );
		int iResolution = clamp( command[ iCommandNumberPosition ] - '0', 0, m_nNumResolutionModes - 1 );

		m_iResolutionWidth = m_nResolutionModes[ iResolution ].m_nWidth;
		m_iResolutionHeight = m_nResolutionModes[ iResolution ].m_nHeight;

		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "#GameUI_Windowed" ) )
	{
		m_bWindowed = true;
		m_bNoBorder = false;
		m_bDirtyValues = true;

		PrepareResolutionList();
		SetControlEnabled( "SldBrightness", !m_bWindowed );
	}
	else if ( !Q_strcmp( command, "#L4D360UI_VideoOptions_Windowed_NoBorder" ) )
	{
		m_bWindowed = true;
		m_bNoBorder = true;
		m_bDirtyValues = true;
		PrepareResolutionList();
		SetControlEnabled( "SldBrightness", !m_bWindowed );
	}
	else if ( !Q_strncmp( command, strGameUIFullscreenCmd, ARRAYSIZE( strGameUIFullscreenCmd ) - 1 ) )
	{
		m_bWindowed = false;
		m_bNoBorder = false;
		m_bDirtyValues = true;
		m_iFullscreenIndex = V_atoi( &command[ ARRAYSIZE( strGameUIFullscreenCmd ) - 1 ] );

		PrepareResolutionList();
		SetControlEnabled( "SldBrightness", !m_bWindowed );
	}
	else if ( !Q_strcmp( command, "ShowAdvanced" ) )
	{
		SetControlVisible( "BtnAdvanced", false );
		SetControlVisible( "DrpModelDetail", true );
#ifndef POSIX
		SetControlVisible( "DrpPagedPoolMem", true );
#endif
		SetControlVisible( "DrpQueuedMode", true );
		SetControlVisible( "DrpFiltering", true );
		SetControlVisible( "DrpVSync", true );
		SetControlVisible( "DrpShaderDetail", true );
		SetControlVisible( "DrpCPUDetail", true );

		if ( m_drpAntialias )
		{
			m_drpAntialias->SetVisible( true );
			m_drpAntialias->NavigateTo();
		}

		if ( m_btnGraphicsDX12 )
		{
			// the expanded list is full; the dialog keeps its retail height and the entry is collapsed-only
			m_btnGraphicsDX12->SetVisible( false );
		}

		if ( m_btnUseRecommended )
		{
			int iXPos, iYPos;
			m_btnUseRecommended->GetPos( iXPos, iYPos );
			m_btnUseRecommended->SetPos( iXPos, iBtnUseRecommendedYPos );
		}

		if ( m_btnCancel )
		{
			int iXPos, iYPos;
			m_btnCancel->GetPos( iXPos, iYPos );
			m_btnCancel->SetPos( iXPos, iBtnCancelYPos );
		}

		if ( m_btnDone )
		{
			int iXPos, iYPos;
			m_btnDone->GetPos( iXPos, iYPos );
			m_btnDone->SetPos( iXPos, iBtnDoneYPos );
		}

		FlyoutMenu::CloseActiveMenu();
	}
	else if ( !Q_strcmp( command, "ModelDetailHigh" ) )
	{
		m_iModelTextureDetail = 2;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "ModelDetailMedium" ) )
	{
		m_iModelTextureDetail = 1;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "ModelDetailLow" ) )
	{
		m_iModelTextureDetail = 0;
		m_bDirtyValues = true;
	}
#ifndef POSIX
	else if ( !Q_strcmp( command, "PagedPoolMemHigh" ) )
	{
		m_iPagedPoolMem = 2;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "PagedPoolMemMedium" ) )
	{
		m_iPagedPoolMem = 1;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "PagedPoolMemLow" ) )
	{
		m_iPagedPoolMem = 0;
		m_bDirtyValues = true;
	}
#endif	
	else if ( StringHasPrefix( command, VIDEO_ANTIALIAS_COMMAND_PREFIX ) )
	{
		int iCommandNumberPosition = Q_strlen( VIDEO_ANTIALIAS_COMMAND_PREFIX );
		m_iAntiAlias = clamp( command[ iCommandNumberPosition ] - '0', 0, m_nNumAAModes - 1 );
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "#GameUI_Bilinear" ) )
	{
		m_iFiltering = 0;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "#GameUI_Trilinear" ) )
	{
		m_iFiltering = 1;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "#GameUI_Anisotropic2X" ) )
	{
		m_iFiltering = 2;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "#GameUI_Anisotropic4X" ) )
	{
		m_iFiltering = 4;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "#GameUI_Anisotropic8X" ) )
	{
		m_iFiltering = 8;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "#GameUI_Anisotropic16X" ) )
	{
		m_iFiltering = 16;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "VSyncTripleBuffered" ) )
	{
		m_bVSync = true;
		m_bTripleBuffered = true;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "VSyncEnabled" ) )
	{
		m_bVSync = true;
		m_bTripleBuffered = false;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "VSyncDisabled" ) )
	{
		m_bVSync = false;
		m_bTripleBuffered = false;
		m_bDirtyValues = true;
	}
#ifndef POSIX
	else if ( !Q_strcmp( command, "QueuedModeEnabled" ) )
	{
		m_iQueuedMode = -1;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "QueuedModeDisabled" ) )
	{
		m_iQueuedMode = 0;
		m_bDirtyValues = true;
	}
#endif	
	else if ( !Q_strcmp( command, "ShaderDetailVeryHigh" ) )
	{
		m_iGPUDetail = 3;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "ShaderDetailHigh" ) )
	{
		m_iGPUDetail = 2;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "ShaderDetailMedium" ) )
	{
		m_iGPUDetail = 1;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "ShaderDetailLow" ) )
	{
		m_iGPUDetail = 0;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "CPUDetailHigh" ) )
	{
		m_iCPUDetail = 2;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "CPUDetailMedium" ) )
	{
		m_iCPUDetail = 1;
		m_bDirtyValues = true;
	}
	else if ( !Q_strcmp( command, "CPUDetailLow" ) )
	{
		m_iCPUDetail = 0;
		m_bDirtyValues = true;
	}
	else if( Q_stricmp( "UseRecommended", command ) == 0 )
	{
		FlyoutMenu::CloseActiveMenu();
		Activate( true );
	}
	else if( Q_stricmp( "Cancel", command ) == 0 )
	{
		m_bDirtyValues = false;
		OnKeyCodePressed( ButtonCodeToJoystickButtonCode( KEY_XBUTTON_B, CL4DBasePanel::GetSingleton().GetLastActiveUserId() ) );
	}
	else if( Q_stricmp( "Back", command ) == 0 )
	{
		OnKeyCodePressed( ButtonCodeToJoystickButtonCode( KEY_XBUTTON_B, CL4DBasePanel::GetSingleton().GetLastActiveUserId() ) );
	}
	else if( Q_stricmp( "GraphicsDX12", command ) == 0 )
	{
		FlyoutMenu::CloseActiveMenu();
		CL4DBasePanel::GetSingleton().OpenWindow( WT_GRAPHICSDX12, this, true );
	}
	else if( Q_stricmp( "3rdPartyCredits", command ) == 0 )
	{
		OpenThirdPartyVideoCreditsDialog();
		FlyoutMenu::CloseActiveMenu();
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}

int Video::FindMSAAMode( int nAASamples, int nAAQuality )
{
	// Run through the AA Modes supported by the device
	for ( int nAAMode = 0; nAAMode < m_nNumAAModes; nAAMode++ )
	{
		// If we found the mode that matches what we're looking for, return the index
		if ( ( m_nAAModes[nAAMode].m_nNumSamples == nAASamples) && ( m_nAAModes[nAAMode].m_nQualityLevel == nAAQuality) )
		{
			return nAAMode;
		}
	}

	return 0;	// Didn't find what we're looking for, so no AA
}

static vmode_t s_pWindowedModes[] = 
{
	// NOTE: These must be sorted by ascending width, then ascending height
	{ 640, 480, 32, 60 },
	{ 852, 480, 32, 60 },
	{ 1280, 720, 32, 60 },
	{ 1920, 1080, 32, 60 },
};

static void GenerateWindowedModes( CUtlVector< vmode_t > &windowedModes, int nCount, vmode_t *pFullscreenModes )
{
	int nFSMode = 0;
	for ( int i = 0; i < ARRAYSIZE( s_pWindowedModes ); ++i )
	{
		while ( true )
		{
			if ( nFSMode >= nCount )
				break;

			if ( pFullscreenModes[nFSMode].width > s_pWindowedModes[i].width )
				break;

			if ( pFullscreenModes[nFSMode].width == s_pWindowedModes[i].width )
			{
				if ( pFullscreenModes[nFSMode].height > s_pWindowedModes[i].height )
					break;

				if ( pFullscreenModes[nFSMode].height == s_pWindowedModes[i].height )
				{
					// Don't add the matching fullscreen mode
					++nFSMode;
					break;
				}
			}

			windowedModes.AddToTail( pFullscreenModes[nFSMode] );
			++nFSMode;
		}

		windowedModes.AddToTail( s_pWindowedModes[i] );
	}

	for ( ; nFSMode < nCount; ++nFSMode )
	{
		windowedModes.AddToTail( pFullscreenModes[nFSMode] );
	}
}

// Check to see if a mode is already in the resolution list. This unfortunately
// makes PrepareResolutionList() quadratic, but it's run infrequently and it's
// a bit late in the project to mess with the source of the bug in
// GenerateWindowedModes(). 
// Fixes bugbait 30693 
static bool HasResolutionMode( const ResolutionMode_t * RESTRICT pModes, const int numModes, const vmode_t * RESTRICT pTestMode )
{
	for ( int i = 0 ; i < numModes ; ++i )
	{
		if ( pModes[ i ].m_nWidth  == pTestMode->width   &&
			 pModes[ i ].m_nHeight == pTestMode->height )
		{
			return true;
		}
	}

	return false;
}

void Video::PrepareResolutionList()
{
	int iOverflowPosition = 1;
	m_nNumResolutionModes = 0;

	if ( !m_drpResolution )
		return;

	FlyoutMenu *pResolutionFlyout = m_drpResolution->GetCurrentFlyout();

	if ( !pResolutionFlyout )
		return;

	// Set up the base string for each button command
	char szCurrentButton[ 32 ];
	Q_strncpy( szCurrentButton, VIDEO_RESLUTION_COMMAND_PREFIX, sizeof( szCurrentButton ) );

	int iCommandNumberPosition = Q_strlen( szCurrentButton );
	szCurrentButton[ iCommandNumberPosition + 1 ] = '\0';

	// get full video mode list
	vmode_t *plist = NULL;
	int count = 0;
	gameuifuncs->GetVideoModes( &plist, &count );

	int desktopWidth, desktopHeight;
	gameuifuncs->GetDesktopResolution( desktopWidth, desktopHeight );

#if defined( USE_SDL )
	// If we're using SDL and it's multimon, make sure we're not displaying resolutions larger
	//	than supported on whatever display is currently selected.
	bool bFullScreenWithMultipleDisplays = ( !m_bWindowed && ( SDL_GetNumVideoDisplays() > 1 ) );
	if ( bFullScreenWithMultipleDisplays )
	{
		SDL_Rect rect;

		if ( !SDL_GetDisplayBounds( m_iFullscreenIndex, &rect ) )
		{
			desktopWidth = rect.w;
			desktopHeight = rect.h;
		}
	}
#endif

	// Add some extra modes in if we're running windowed
	CUtlVector< vmode_t > windowedModes;
	if ( m_bWindowed )
	{
		GenerateWindowedModes( windowedModes, count, plist );
		count = windowedModes.Count();
		plist = windowedModes.Base();
	}

	// iterate all the video modes adding them to the dropdown
	bool bFoundWidescreen = false;
	for ( int i = 0; i < count; i++, plist++ )
	{
		// don't show modes bigger than the desktop for windowed mode
#if !defined( USE_SDL )
		if ( m_bWindowed )
#endif
		{
			if ( plist->width > desktopWidth || plist->height > desktopHeight )
				continue;
		}

		// skip a mode if it is somehow already in the list (bug 30693)
		if ( HasResolutionMode( m_nResolutionModes, m_nNumResolutionModes, plist ) )
			continue;

		char sz[ 256 ];
		if ( m_bWindowed )
		{
			// Don't add "(native)" bit when running windowed.
			GetResolutionName( plist, sz, sizeof( sz ), -1, -1 );
		}
		else
		{
			GetResolutionName( plist, sz, sizeof( sz ), desktopWidth, desktopHeight );
		}

		int iAspectMode = GetScreenAspectMode( plist->width, plist->height );

		if ( iAspectMode > 0 )
		{
			bFoundWidescreen = true;

			if ( m_drpAspectRatio )
			{
				FlyoutMenu *pFlyout = m_drpAspectRatio->GetCurrentFlyout();
				if ( pFlyout )
				{
					Button *pButton = NULL;

					switch ( iAspectMode )
					{
					default:
					case 0:
						pButton = pFlyout->FindChildButtonByCommand( "#GameUI_AspectNormal" );
						break;
					case 1:
						pButton = pFlyout->FindChildButtonByCommand( "#GameUI_AspectWide16x9" );
						break;
					case 2:
						pButton = pFlyout->FindChildButtonByCommand( "#GameUI_AspectWide16x10" );
						break;
					}

					if ( pButton )
					{
						pButton->SetEnabled( true );
					}
				}
			}
		}

		// filter the list for those matching the current aspect
		if ( iAspectMode == m_iAspectRatio )
		{
			if ( m_nNumResolutionModes == MAX_DYNAMIC_VIDEO_MODES )
			{
				// No more will fit in this drop down, and it's too late in the product to make this a scrollable list
				// Instead lets make the list less fine grained by removing middle entries
				if ( iOverflowPosition >= MAX_DYNAMIC_VIDEO_MODES )
				{
					// Wrap the second entry
					iOverflowPosition = 1;
				}

				int iShiftPosition = iOverflowPosition;

				while ( iShiftPosition < MAX_DYNAMIC_VIDEO_MODES - 1 )
				{
					// Copy the entry in front of us over this entry
					szCurrentButton[ iCommandNumberPosition ] = ( iShiftPosition + 1 ) + '0';

					Button *pButton = pResolutionFlyout->FindChildButtonByCommand( szCurrentButton );
					if ( pButton )
					{
						char szResName[ 256 ];
						pButton->GetText( szResName, sizeof(szResName) );

						szCurrentButton[ iCommandNumberPosition ] = iShiftPosition + '0';
						SetFlyoutButtonText( szCurrentButton, pResolutionFlyout, szResName );
					}

					m_nResolutionModes[ iShiftPosition ].m_nWidth = m_nResolutionModes[ iShiftPosition + 1 ].m_nWidth;
					m_nResolutionModes[ iShiftPosition ].m_nHeight = m_nResolutionModes[ iShiftPosition + 1 ].m_nHeight;

					iShiftPosition++;
				}

				iOverflowPosition += 2;
				m_nNumResolutionModes--;
			}

			szCurrentButton[ iCommandNumberPosition ] = m_nNumResolutionModes + '0';
			SetFlyoutButtonText( szCurrentButton, pResolutionFlyout, sz );

			m_nResolutionModes[ m_nNumResolutionModes ].m_nWidth = plist->width;
			m_nResolutionModes[ m_nNumResolutionModes ].m_nHeight = plist->height;

			m_nNumResolutionModes++;
		}
	}

	// Change the height to fit the active items
	pResolutionFlyout->SetBGTall( m_nNumResolutionModes * 20 + 5 );


	// Disable the remaining possible choices
	for ( int i = m_nNumResolutionModes; i < MAX_DYNAMIC_VIDEO_MODES; ++i )
	{
		szCurrentButton[ iCommandNumberPosition ] = i + '0';

		Button *pButton = pResolutionFlyout->FindChildButtonByCommand( szCurrentButton );
		if ( pButton )
		{
			pButton->SetVisible( false );
		}
	}

	// Find closest selection
	int selectedItemID;

	// first see if there is an exact match
	for ( selectedItemID = 0; selectedItemID < m_nNumResolutionModes; ++selectedItemID )
	{
		if (( m_nResolutionModes[ selectedItemID ].m_nHeight == m_iResolutionHeight ) &&
			( m_nResolutionModes[ selectedItemID ].m_nWidth == m_iResolutionWidth ))
		{
			break;
		}
	}
	
	// if we didn't find a match, then find closest
	if (selectedItemID >= m_nNumResolutionModes)
	{
		for ( selectedItemID = 0; selectedItemID < m_nNumResolutionModes; ++selectedItemID )
		{
			if ( m_nResolutionModes[ selectedItemID ].m_nHeight > m_iResolutionHeight )
				break;
	
			if (( m_nResolutionModes[ selectedItemID ].m_nHeight == m_iResolutionHeight ) &&
				( m_nResolutionModes[ selectedItemID ].m_nWidth > m_iResolutionWidth ))
				break;
		}
	
		// Go back to the one that matched or was smaller (and prevent -1 when none are smaller)
		selectedItemID = MAX( selectedItemID - 1, 0 );
	}
	
	// Select the currently set type
	szCurrentButton[ iCommandNumberPosition ] = selectedItemID + '0';
	m_drpResolution->SetCurrentSelection( szCurrentButton );

	m_iResolutionWidth = m_nResolutionModes[ selectedItemID ].m_nWidth;
	m_iResolutionHeight = m_nResolutionModes[ selectedItemID ].m_nHeight;
}

void Video::ApplyChanges()
{
	if ( !m_bDirtyValues )
	{
		// Revert slider
		CGameUIConVarRef mat_grain_scale_override( "mat_grain_scale_override" );
		mat_grain_scale_override.SetValue( m_flFilmGrainInitialValue );

		CGameUIConVarRef mat_monitorgamma( "mat_monitorgamma" );
		mat_monitorgamma.SetValue( m_flGammaInitialValue );

		// No need to apply settings
		return;
	}

	CGameUIConVarRef gpu_mem_level( "gpu_mem_level" );
	gpu_mem_level.SetValue( m_iModelTextureDetail );

	CGameUIConVarRef mem_level( "mem_level" );
	mem_level.SetValue( m_iPagedPoolMem );

	CGameUIConVarRef mat_antialias( "mat_antialias" );
	CGameUIConVarRef mat_aaquality( "mat_aaquality" );
	mat_antialias.SetValue( m_nAAModes[ m_iAntiAlias ].m_nNumSamples );
	mat_aaquality.SetValue( m_nAAModes[ m_iAntiAlias ].m_nQualityLevel );

	CGameUIConVarRef mat_forceaniso( "mat_forceaniso" );
	mat_forceaniso.SetValue( m_iFiltering );

	CGameUIConVarRef mat_vsync( "mat_vsync" );
	mat_vsync.SetValue( m_bVSync );

	CGameUIConVarRef mat_triplebuffered( "mat_triplebuffered" );
	mat_triplebuffered.SetValue( m_bTripleBuffered );

	CGameUIConVarRef mat_queue_mode( "mat_queue_mode" );
	mat_queue_mode.SetValue( m_iQueuedMode );

	CGameUIConVarRef cpu_level( "cpu_level" );
	cpu_level.SetValue( m_iCPUDetail );

	CGameUIConVarRef gpu_level( "gpu_level" );
	gpu_level.SetValue( m_iGPUDetail );

	// Make sure there is a resolution change
	bool bConfigChanged = false;
	const MaterialSystem_Config_t &config = materials->GetCurrentConfigForVideoCard();
	if ( config.m_VideoMode.m_Width != m_iResolutionWidth || 
		 config.m_VideoMode.m_Height != m_iResolutionHeight || 
		 config.Windowed() != m_bWindowed ||
		 config.NoWindowBorder() != m_bNoBorder )
	{
		bConfigChanged = true;
	}

#if defined( USE_SDL )
	if ( !m_bWindowed )
	{
		SDL_Rect rect;
		int displayIndexCurrent = getSDLDisplayIndexFullscreen();

		// Handle going fullscreen from display X to display Y.
		if ( displayIndexCurrent != m_iFullscreenIndex )
		{
			static ConVarRef sdl_displayindex( "sdl_displayindex" );

			if ( sdl_displayindex.IsValid() )
			{
				// Set the displayindex we want to go fullscreen on now.
				sdl_displayindex.SetValue( m_iFullscreenIndex );
				bConfigChanged = true;
			}
		}

		if ( !SDL_GetDisplayBounds( m_iFullscreenIndex, &rect ) )
		{
			// If we are going non-native fullscreen, tweak the resolution to have the same aspect ratio as the display.
			if ( ( m_iResolutionWidth != rect.w ) || ( m_iResolutionHeight != rect.h ) )
			{
				// TODO: We may want a convar to allow folks to mess with their aspect ratio?
				m_iResolutionHeight = ( m_iResolutionWidth * rect.h ) / rect.w;
				bConfigChanged = true;
			}
		}
	}
#endif // USE_SDL

	if ( bConfigChanged )
	{
		// set mode
		char szCmd[ 256 ];
		Q_snprintf( szCmd, sizeof( szCmd ), "mat_setvideomode %i %i %i %i\n", m_iResolutionWidth, m_iResolutionHeight, m_bWindowed ? 1 : 0, m_bNoBorder ? 1 : 0 );
		engine->ClientCmd_Unrestricted( szCmd );
	}

	// apply changes
	engine->ClientCmd_Unrestricted( "mat_savechanges\n" );

	engine->ClientCmd_Unrestricted( VarArgs( "host_writeconfig_ss %d", XBX_GetPrimaryUserId() ) );
	m_bDirtyValues = false;

	// Update the current video config file.
#ifdef _X360
	AssertMsg( false, "VideoCFG is not supported on 360." );
#else
	int nAspectRatioMode = GetScreenAspectMode( config.m_VideoMode.m_Width, config.m_VideoMode.m_Height );
	UpdateCurrentVideoConfig( config.m_VideoMode.m_Width, config.m_VideoMode.m_Height, nAspectRatioMode, !config.Windowed(), config.NoWindowBorder() );
#endif
}

void Video::OnNotifyChildFocus( vgui::Panel* child )
{
}

void Video::UpdateFooter()
{
	CL4DFooterPanel *footer = L4D360UI::CL4DBasePanel::GetSingleton().GetFooterPanel();
	if  ( footer )
	{
		footer->SetButtons( FB_ABUTTON | FB_BBUTTON, FF_AB_ONLY, IsPC() ? true : false );
		footer->SetButtonText( FB_ABUTTON, "#L4D360UI_Select" );
		footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Controller_Done" );
	}
}

void Video::OnFlyoutMenuClose( vgui::Panel* flyTo )
{
	UpdateFooter();

#ifndef POSIX
	if ( m_drpPagedPoolMem )
	{
		m_drpPagedPoolMem->SetOpenCallback( PagedPoolMemOpenned );
	}
#endif
}

void Video::OnFlyoutMenuCancelled()
{
}

//=============================================================================
Panel* Video::NavigateBack()
{
	ApplyChanges();

	return BaseClass::NavigateBack();
}

void Video::PaintBackground()
{
	bool bIsAdvanced = ( m_btnAdvanced && !m_btnAdvanced->IsVisible() );
	BaseClass::DrawDialogBackground( bIsAdvanced ? "#GameUI_VideoAdvanced_Title" : "#GameUI_Video", NULL, "#L4D360UI_AudioVideo_Desc", NULL, NULL, true );
}

void Video::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	// required for new style
	SetPaintBackgroundEnabled( true );
	SetupAsDialogStyle();

	// Collapse the buttons under the advance options button
	int iAdvancedPos = 0;

	if ( m_btnAdvanced )
	{
		int iXPos;
		m_btnAdvanced->GetPos( iXPos, iAdvancedPos );
	}

	int iButtonSpacing = vgui::scheme()->GetProportionalScaledValue( 20 );
	int iNextButtonPos = iAdvancedPos + iButtonSpacing;

	if ( m_btnGraphicsDX12 )
	{
		int iXPos, iStoredY;
		m_btnGraphicsDX12->GetPos( iXPos, iStoredY );
		m_btnGraphicsDX12->SetPos( iXPos, iNextButtonPos );

		iNextButtonPos += iButtonSpacing;
	}

	if ( m_btnUseRecommended )
	{
		int iXPos;
		m_btnUseRecommended->GetPos( iXPos, iBtnUseRecommendedYPos );
		m_btnUseRecommended->SetPos( iXPos, iNextButtonPos );

		iNextButtonPos += iButtonSpacing;
	}

	if ( m_btnCancel )
	{
		int iXPos;
		m_btnCancel->GetPos( iXPos, iBtnCancelYPos );
		m_btnCancel->SetPos( iXPos, iNextButtonPos );

		iNextButtonPos += iButtonSpacing;
	}

	if ( m_btnDone )
	{
		int iXPos;
		m_btnDone->GetPos( iXPos, iBtnDoneYPos );
		m_btnDone->SetPos( iXPos, iNextButtonPos );

		iNextButtonPos += iButtonSpacing;
	}
}

// Same search as CL4DFrame::LoadControlSettings: the skin directory first unless a path is given.
static bool LoadVideoResource( KeyValues *data, const char *resource, const char *pathID )
{
	if ( !pathID && data->LoadFromFile( g_pFullFileSystem, resource, "SKIN" ) )
		return true;
	return data->LoadFromFile( g_pFullFileSystem, resource, pathID );
}

void Video::LoadControlSettings( const char *dialogResourceName, const char *pathID, KeyValues *pPreloadedKeyValues, KeyValues *pConditions )
{
	KeyValues::AutoDelete data( pPreloadedKeyValues ? pPreloadedKeyValues->MakeCopy() : new KeyValues( dialogResourceName ) );
	if ( !pPreloadedKeyValues && !LoadVideoResource( data, dialogResourceName, pathID ) )
		return;

	// The DX12 graphics entry is one more button before Recommended/Cancel/Done in the expanded list;
	// ApplySchemeSettings collapses it under Advanced with them.
	KeyValues *advanced = data->FindKey( "BtnAdvanced" );
	KeyValues *recommended = data->FindKey( "BtnUseRecommended" );
	if ( advanced && recommended )
	{
		KeyValues *graphics = advanced->MakeCopy();
		graphics->SetName( "BtnGraphicsDX12" );
		graphics->SetString( "fieldName", "BtnGraphicsDX12" );
		graphics->SetString( "labelText", "#GraphicsOptions_DX12Entry" );
		graphics->SetString( "tooltiptext", "#GraphicsOptions_Title" );
		graphics->SetString( "command", "GraphicsDX12" );
		graphics->SetInt( "ypos", recommended->GetInt( "ypos" ) );
		graphics->SetString( "navUp", recommended->GetString( "navUp" ) );
		graphics->SetString( "navDown", "BtnUseRecommended" );
		if ( KeyValues *above = data->FindKey( recommended->GetString( "navUp" ) ) )
			above->SetString( "navDown", "BtnGraphicsDX12" );
		recommended->SetString( "navUp", "BtnGraphicsDX12" );
		data->AddSubKey( graphics );
	}
	BaseClass::LoadControlSettings( dialogResourceName, pathID, data, pConditions );
}

//=============================================================================
// DX12 graphics options. One row table drives the controls; each row drives the same archived cvars as the
// standalone renderer's graphics dialog.
//=============================================================================
namespace GraphicsOptions
{

enum
{
	ROW_COMBO = 0,
	ROW_SLIDER,
	ROW_CHECK
};

enum
{
	ROWF_NONE = 0,
	ROWF_OFF_ENABLE_ONLY = 1,	// choice 0 matches and writes only the enable cvar, keeping the remembered quality cvars
	ROWF_LEGACY_ONLY = 2,	// native DX12 has no reduced-fillrate shader quality tier
	ROWF_DX12_ONLY = 4,		// renderer-specific options are hidden on legacy renderers
	ROWF_DLSS_NR = 8,
	ROWF_UPSCALER = 16,
	ROWF_LATENCY = 32,	// labelled with the adapter vendor's low-latency technology
	ROWF_DLSS_MODEL = 64
};

struct Choice_t
{
	const char *label;
	float v[5];
};

struct RowDef_t
{
	const char *label;
	int tab;
	int kind;
	const char *cvars[5];
	const Choice_t *choices;
	int nChoices;
	float sliderMin;
	float sliderMax;
	float sliderStep;
	const char *note;
	int flags;
};

static const Choice_t kModel[] =
{
	{ "#GraphicsOptions_High", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Medium", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Low", { 2, 0, 0, 0, 0 } },
};

static const Choice_t kTexture[] =
{
	{ "#GraphicsOptions_Ultra", { -1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_High", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Medium", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Low", { 2, 0, 0, 0, 0 } },
};

// L4D2 has no mat_trilinear: mat_forceaniso alone selects bilinear (0), trilinear (1) or the anisotropy level, as the
// Video screen's filtering dropdown writes it.
static const Choice_t kFilter[] =
{
	{ "#GameUI_Bilinear", { 0, 0, 0, 0, 0 } },
	{ "#GameUI_Trilinear", { 1, 0, 0, 0, 0 } },
	{ "#GameUI_Anisotropic2X", { 2, 0, 0, 0, 0 } },
	{ "#GameUI_Anisotropic4X", { 4, 0, 0, 0, 0 } },
	{ "#GameUI_Anisotropic8X", { 8, 0, 0, 0, 0 } },
	{ "#GameUI_Anisotropic16X", { 16, 0, 0, 0, 0 } },
};

static const Choice_t kWater[] =
{
	{ "#GraphicsOptions_Simple", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_ReflectWorld", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_ReflectAll", { 1, 1, 0, 0, 0 } },
};

static const Choice_t kShader[] =
{
	{ "#GraphicsOptions_High", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Low", { 1, 0, 0, 0, 0 } },
};

static const Choice_t kMulticore[] =
{
	{ "#GraphicsOptions_Disabled", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Enabled", { -1, 0, 0, 0, 0 } },
};

// cl_showperf: the standalone renderer's performance meter levels.
static const Choice_t kPerfOverlay[] =
{
	{ "#GraphicsOptions_PerfOff", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_PerfFps", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_PerfStats", { 2, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_PerfBreakdown", { 3, 0, 0, 0, 0 } },
};

static const Choice_t kQuality4[] =
{
	{ "#GraphicsOptions_Low", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Medium", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_High", { 2, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Ultra", { 3, 0, 0, 0, 0 } },
};

static const Choice_t kShadowFilter[] =
{
	{ "#GraphicsOptions_Hard", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Soft", { 1, 0, 0, 0, 0 } },
};

// (r_shadowmap_enable, r_shadowmap_filter_quality, r_csm_cascades); Off disables runtime shadow maps and matches the
// enable cvar alone (ROWF_OFF_ENABLE_ONLY). The quality selects the soft-shadow (PCSS) sample budget of the PBR
// receivers and how many of CS:GO's sun cascades are kept, farthest first (Very High is CS:GO's three, High its low
// quality's two): more give sharper near shadows at the same reach. Medium and High match the GPU-tier presets
// (gpu_optimized_settings.cpp), so a preset never reads back as Custom. The four-cascade tier (filter quality 3) stays
// reachable through the cvars only and reads back as Custom.
static const Choice_t kShadowQuality[] =
{
	{ "#GraphicsOptions_Off", { 0, 1, 2, 0, 0 } },
	{ "#GraphicsOptions_Medium", { 1, 0, 1, 0, 0 } },
	{ "#GraphicsOptions_High", { 1, 1, 2, 0, 0 } },
	{ "#GraphicsOptions_VeryHigh", { 1, 2, 3, 0, 0 } },
};

// r_csm_max_shadow_dist: the cascades' split range; 560 is CS:GO's high-quality sun shadow distance.
static const Choice_t kSunDistance[] =
{
	{ "400", { 400, 0, 0, 0, 0 } },
	{ "560", { 560, 0, 0, 0, 0 } },
	{ "800", { 800, 0, 0, 0, 0 } },
	{ "1200", { 1200, 0, 0, 0, 0 } },
	{ "1600", { 1600, 0, 0, 0, 0 } },
};

static const Choice_t kRealtimeLights[] =
{
	{ "1", { 1, 0, 0, 0, 0 } },
	{ "2", { 2, 0, 0, 0, 0 } },
	{ "4", { 4, 0, 0, 0, 0 } },
	{ "8", { 8, 0, 0, 0, 0 } },
	{ "16", { 16, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Unlimited", { 0, 0, 0, 0, 0 } },
};

// Off matches r_gtao alone (ROWF_OFF_ENABLE_ONLY). Medium is the default (resolution, slices, steps, denoise) = (0.5, 2, 3, 1).
static const Choice_t kGtao[] =
{
	{ "#GraphicsOptions_Off", { 0, 1, 3, 3, 2 } },
	{ "#GraphicsOptions_Low", { 1, 0.25f, 1, 2, 1 } },
	{ "#GraphicsOptions_Medium", { 1, 0.5f, 2, 3, 1 } },
	{ "#GraphicsOptions_High", { 1, 1, 3, 3, 2 } },
	{ "#GraphicsOptions_Ultra", { 1, 1, 6, 4, 2 } },
};

static const Choice_t kQuality3[] =
{
	{ "#GraphicsOptions_Low", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Medium", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_High", { 2, 0, 0, 0, 0 } },
};

static const Choice_t kMotionQuality[] =
{
	{ "#GraphicsOptions_MotionVeryLow", { -1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_MotionLow", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_MotionMedium", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_MotionHigh", { 2, 0, 0, 0, 0 } },
};

// (enable, quality) for r_contactshadows and r_volumetric; Off matches the enable cvar alone (ROWF_OFF_ENABLE_ONLY).
static const Choice_t kScreenSpaceEffect[] =
{
	{ "#GraphicsOptions_Off", { 0, 1, 0, 0, 0 } },
	{ "#GraphicsOptions_Low", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Medium", { 1, 1, 0, 0, 0 } },
	{ "#GraphicsOptions_High", { 1, 2, 0, 0, 0 } },
};

// (r_ssr, r_ssr_resolution): Low / Medium / High trace at 25 / 50 / 100 %.
static const Choice_t kSsr[] =
{
	{ "#GraphicsOptions_Off", { 0, 1, 0, 0, 0 } },
	{ "#GraphicsOptions_Low", { 1, 0.25f, 0, 0, 0 } },
	{ "#GraphicsOptions_Medium", { 1, 0.5f, 0, 0, 0 } },
	{ "#GraphicsOptions_High", { 1, 1, 0, 0, 0 } },
};

static const Choice_t kUpscaler[] =
{
	{ "#GraphicsOptions_Off", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Auto", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_DLAA", { 2, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_FSRAA", { 3, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_XeSSAA", { 4, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_SMAAT2x", { 5, 0, 0, 0, 0 } },
	{ "DLSS Ray Reconstruction (experimental)", { 7, 0, 0, 0, 0 } },
};

static const Choice_t kDlssModel[] =
{
	{ "#GraphicsOptions_Auto", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_DlssCnn", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_DlssTransformer", { 2, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_DlssTransformer2", { 3, 0, 0, 0, 0 } },
};

// Temporal upscaler render scale per axis (r_upscaler_scale); below native the upscaler reconstructs the full resolution.
static const Choice_t kRenderScale[] =
{
	{ "#GraphicsOptions_ScaleNative", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_ScaleOptimized", { 0.8334f, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_ScaleUltraQuality", { 0.77f, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_ScaleQuality", { 0.667f, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_ScaleBalanced", { 0.58f, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_ScalePerformance", { 0.5f, 0, 0, 0, 0 } },
};

static const Choice_t kFramegen[] =
{
	{ "#GraphicsOptions_Off", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Auto", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_DLSSG", { 2, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_FSR", { 3, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_XeSS", { 4, 0, 0, 0, 0 } },
};

static const Choice_t kMultiplier[] =
{
	{ "2x", { 2, 0, 0, 0, 0 } },
	{ "3x", { 3, 0, 0, 0, 0 } },
	{ "4x", { 4, 0, 0, 0, 0 } },
};

static const Choice_t kReflex[] =
{
	{ "#GraphicsOptions_Off", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_On", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_Boost", { 2, 0, 0, 0, 0 } },
};

static const Choice_t kNrLayers[] =
{
	{ "#GraphicsOptions_Off", { 0 } },
	{ "1", { 1 } },
	{ "2", { 2 } },
	{ "3", { 3 } },
	{ "4", { 4 } },
	{ "5", { 5 } },
	{ "6", { 6 } },
	{ "7", { 7 } },
	{ "8", { 8 } },
};
static_assert( ARRAYSIZE( kNrLayers ) == DX12_NR_MAX_LAYERS + 1, "List every supported DLSS-NR layer count" );

static const Choice_t kNrResolution[] = {
	{ "50%", { 50 } }, { "75%", { 75 } }, { "100%", { 100 } }
};

static const Choice_t kNrPreset[] =
{
	{ "#GraphicsOptions_Default", { 0 } },
	{ "1", { 1 } },
	{ "2", { 2 } },
	{ "3", { 3 } },
};

static const Choice_t kNrStyle[] =
{
	{ "#GraphicsOptions_NrStandard", { 0 } },
	{ "#GraphicsOptions_NrNatural", { 1 } },
	{ "#GraphicsOptions_NrCinematic", { 2 } },
};

static const Choice_t kNrCurve[] =
{
	{ "#GraphicsOptions_NrSoftKnee", { 0 } },
	{ "#GraphicsOptions_NrNeutwoComposed", { 1 } },
	{ "#GraphicsOptions_NrNeutwoReplace", { 2 } },
	{ "#GraphicsOptions_NrHybridComposed", { 3 } },
	{ "#GraphicsOptions_NrHybridReplace", { 4 } },
};

// r_detail_density: GPU grass copies per authored detail sprite on enhanced maps. 1 is the map's own placement (the
// cvar default); the GPU-tier presets pick 4/16/32.
static const Choice_t kDetailDensity[] =
{
	{ "#GraphicsOptions_GrassDefault", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_GrassDenser", { 4, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_GrassEvenDenser", { 16, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_GrassMuchDenser", { 32, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_GrassSuperDense", { 64, 0, 0, 0, 0 } },
};

// (r_detail_sway, r_detail_push): wind sway, and bending around nearby characters and physics objects.
static const Choice_t kDetailMotion[] =
{
	{ "#GraphicsOptions_GrassStill", { 0, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_GrassSway", { 1, 0, 0, 0, 0 } },
	{ "#GraphicsOptions_GrassSwayPush", { 1, 1, 0, 0, 0 } },
};

static const RowDef_t g_Rows[] =
{
	{ "#GraphicsOptions_Model", TAB_DISPLAY, ROW_COMBO, { "r_rootlod", NULL, NULL, NULL, NULL }, kModel, ARRAYSIZE( kModel ), 0, 0, 0, NULL, ROWF_NONE },
	{ "#GraphicsOptions_Texture", TAB_DISPLAY, ROW_COMBO, { "mat_picmip", NULL, NULL, NULL, NULL }, kTexture, ARRAYSIZE( kTexture ), 0, 0, 0, NULL, ROWF_NONE },
	{ "#GraphicsOptions_Filtering", TAB_DISPLAY, ROW_COMBO, { "mat_forceaniso", NULL, NULL, NULL, NULL }, kFilter, ARRAYSIZE( kFilter ), 0, 0, 0, NULL, ROWF_NONE },
	{ "#GraphicsOptions_Water", TAB_DISPLAY, ROW_COMBO, { "r_waterforceexpensive", "r_waterforcereflectentities", NULL, NULL, NULL }, kWater, ARRAYSIZE( kWater ), 0, 0, 0, NULL, ROWF_NONE },
	{ "#GraphicsOptions_Shader", TAB_DISPLAY, ROW_COMBO, { "mat_reducefillrate", NULL, NULL, NULL, NULL }, kShader, ARRAYSIZE( kShader ), 0, 0, 0, NULL, ROWF_LEGACY_ONLY },
	{ "#GraphicsOptions_Color", TAB_DISPLAY, ROW_CHECK, { "mat_colorcorrection", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_NONE },
	{ "#GraphicsOptions_Multicore", TAB_DISPLAY, ROW_COMBO, { "mat_queue_mode", NULL, NULL, NULL, NULL }, kMulticore, ARRAYSIZE( kMulticore ), 0, 0, 0, "#GraphicsOptions_Restart", ROWF_NONE },
	{ "#GraphicsOptions_VSync", TAB_DISPLAY, ROW_CHECK, { "mat_vsync", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_NONE },
	{ "#GraphicsOptions_Fps", TAB_DISPLAY, ROW_SLIDER, { "fps_max", NULL, NULL, NULL, NULL }, NULL, 0, 0, 1000, 1, "#GraphicsOptions_FpsNote", ROWF_NONE },
	{ "#GraphicsOptions_PerfOverlay", TAB_DISPLAY, ROW_COMBO, { "cl_showperf", NULL, NULL, NULL, NULL }, kPerfOverlay, ARRAYSIZE( kPerfOverlay ), 0, 0, 0, NULL, ROWF_NONE },
	{ "#GraphicsOptions_PBR", TAB_DISPLAY, ROW_CHECK, { "mat_pbr_override", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Bicubic", TAB_DISPLAY, ROW_CHECK, { "r_lightmap_bicubic", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Detail", TAB_DISPLAY, ROW_SLIDER, { "cl_detaildist", NULL, NULL, NULL, NULL }, NULL, 0, 0, 4000, 50, NULL, ROWF_NONE },
	{ "#GraphicsOptions_GrassDensity", TAB_DISPLAY, ROW_COMBO, { "r_detail_density", NULL, NULL, NULL, NULL }, kDetailDensity, ARRAYSIZE( kDetailDensity ), 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_GrassMotion", TAB_DISPLAY, ROW_COMBO, { "r_detail_sway", "r_detail_push", NULL, NULL, NULL }, kDetailMotion, ARRAYSIZE( kDetailMotion ), 0, 0, 0, NULL, ROWF_DX12_ONLY },

	{ "Compact PBR lighting", TAB_LIGHTING, ROW_CHECK, { "r_pbr_lean_lighting", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Shadows", TAB_LIGHTING, ROW_COMBO, { "r_shadowmap_enable", "r_shadowmap_filter_quality", "r_csm_cascades", NULL, NULL }, kShadowQuality, ARRAYSIZE( kShadowQuality ), 0, 0, 0, NULL, ROWF_OFF_ENABLE_ONLY | ROWF_DX12_ONLY },
	{ "#GraphicsOptions_ShadowRes", TAB_LIGHTING, ROW_COMBO, { "r_shadowmap_resolution", NULL, NULL, NULL, NULL }, kQuality4, ARRAYSIZE( kQuality4 ), 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_ShadowFilter", TAB_LIGHTING, ROW_COMBO, { "r_shadowmap_filter", NULL, NULL, NULL, NULL }, kShadowFilter, ARRAYSIZE( kShadowFilter ), 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_SunDist", TAB_LIGHTING, ROW_COMBO, { "r_csm_max_shadow_dist", NULL, NULL, NULL, NULL }, kSunDistance, ARRAYSIZE( kSunDistance ), 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_MaxLights", TAB_LIGHTING, ROW_COMBO, { "r_shadowmap_max_realtime_lights", NULL, NULL, NULL, NULL }, kRealtimeLights, ARRAYSIZE( kRealtimeLights ), 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_EditorLights", TAB_LIGHTING, ROW_SLIDER, { "r_editor_lights_max_shadowed", NULL, NULL, NULL, NULL }, NULL, 0, 0, 32, 1, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_AO", TAB_LIGHTING, ROW_COMBO, { "r_gtao", "r_gtao_resolution", "r_gtao_slices", "r_gtao_steps", "r_gtao_denoise" }, kGtao, ARRAYSIZE( kGtao ), 0, 0, 0, NULL, ROWF_OFF_ENABLE_ONLY | ROWF_DX12_ONLY },
	{ "#GraphicsOptions_ContactShadows", TAB_LIGHTING, ROW_COMBO, { "r_contactshadows", "r_contactshadows_quality", NULL, NULL, NULL }, kScreenSpaceEffect, ARRAYSIZE( kScreenSpaceEffect ), 0, 0, 0, NULL, ROWF_OFF_ENABLE_ONLY | ROWF_DX12_ONLY },
	{ "#GraphicsOptions_SSR", TAB_LIGHTING, ROW_COMBO, { "r_ssr", "r_ssr_resolution", NULL, NULL, NULL }, kSsr, ARRAYSIZE( kSsr ), 0, 0, 0, NULL, ROWF_OFF_ENABLE_ONLY | ROWF_DX12_ONLY },
	{ "#GraphicsOptions_FlashlightBounce", TAB_LIGHTING, ROW_CHECK, { "r_flashlight_bounce", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Volumetric", TAB_LIGHTING, ROW_COMBO, { "r_volumetric", "r_volumetric_quality", NULL, NULL, NULL }, kScreenSpaceEffect, ARRAYSIZE( kScreenSpaceEffect ), 0, 0, 0, NULL, ROWF_OFF_ENABLE_ONLY | ROWF_DX12_ONLY },

	{ "#GraphicsOptions_BloomQuality", TAB_POST, ROW_COMBO, { "mat_postfx_bloom_quality", NULL, NULL, NULL, NULL }, kQuality3, ARRAYSIZE( kQuality3 ), 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Bloom", TAB_POST, ROW_SLIDER, { "mat_postfx_bloom_intensity", NULL, NULL, NULL, NULL }, NULL, 0, 0, 400, 5, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Dirt", TAB_POST, ROW_CHECK, { "mat_postfx_lensdirt_enable", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Flare", TAB_POST, ROW_SLIDER, { "mat_postfx_lensflare", NULL, NULL, NULL, NULL }, NULL, 0, 0, 2, 0.01f, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_LensDistortion", TAB_POST, ROW_CHECK, { "mat_postfx_lensdistortion", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Chromatic", TAB_POST, ROW_CHECK, { "mat_postfx_chromatic", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Vignette", TAB_POST, ROW_CHECK, { "mat_postfx_vignette", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Awb", TAB_POST, ROW_CHECK, { "mat_postfx_awb", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Sensor", TAB_POST, ROW_CHECK, { "mat_postfx_sensor", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Bodycam", TAB_POST, ROW_CHECK, { "mat_postfx_bodycam", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Motion", TAB_POST, ROW_CHECK, { "mat_motion_blur_enabled", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_NONE },
	{ "#GraphicsOptions_MotionQuality", TAB_POST, ROW_COMBO, { "mat_motion_blur_quality", NULL, NULL, NULL, NULL }, kMotionQuality, ARRAYSIZE( kMotionQuality ), 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Exposure", TAB_POST, ROW_SLIDER, { "mat_postfx_exposure", NULL, NULL, NULL, NULL }, NULL, 0, -4, 4, 0.1f, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Sharpen", TAB_POST, ROW_SLIDER, { "mat_postfx_sharpen", NULL, NULL, NULL, NULL }, NULL, 0, 0, 1, 0.01f, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Hdr", TAB_POST, ROW_CHECK, { "mat_hdr_output", NULL, NULL, NULL, NULL }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Nits", TAB_POST, ROW_SLIDER, { "mat_hdr_output_max_nits", NULL, NULL, NULL, NULL }, NULL, 0, 0, 2000, 10, "#GraphicsOptions_NitsNote", ROWF_DX12_ONLY },

	{ "#GraphicsOptions_Framegen", TAB_FRAMEGEN, ROW_COMBO, { "r_framegen", NULL, NULL, NULL, NULL }, kFramegen, ARRAYSIZE( kFramegen ), 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_FramegenRate", TAB_FRAMEGEN, ROW_COMBO, { "r_framegen_multiplier", NULL, NULL, NULL, NULL }, kMultiplier, ARRAYSIZE( kMultiplier ), 0, 0, 0, NULL, ROWF_DX12_ONLY },
	{ "#GraphicsOptions_Reflex", TAB_FRAMEGEN, ROW_COMBO, { "r_reflex", NULL, NULL, NULL, NULL }, kReflex, ARRAYSIZE( kReflex ), 0, 0, 0, NULL, ROWF_DX12_ONLY | ROWF_LATENCY },

	{ "#GraphicsOptions_AA", TAB_UPSCALING, ROW_COMBO, { "r_upscaler" }, kUpscaler, ARRAYSIZE( kUpscaler ), 0, 0, 0, NULL, ROWF_DX12_ONLY | ROWF_UPSCALER },
	{ "#GraphicsOptions_DlssModel", TAB_UPSCALING, ROW_COMBO, { "r_dlss_model" }, kDlssModel, ARRAYSIZE( kDlssModel ),
		0, 0, 0, "#GraphicsOptions_DlssModelNote", ROWF_DX12_ONLY | ROWF_DLSS_MODEL },
	{ "#GraphicsOptions_RenderScale", TAB_UPSCALING, ROW_COMBO, { "r_upscaler_scale" }, kRenderScale, ARRAYSIZE( kRenderScale ), 0, 0, 0, NULL, ROWF_DX12_ONLY },

	{ "#GraphicsOptions_NrLayers", TAB_NEURAL, ROW_COMBO, { "r_dlss_nr_layers" }, kNrLayers, ARRAYSIZE( kNrLayers ), 0, 0, 0, "#GraphicsOptions_NrLayersNote", ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrResolution", TAB_NEURAL, ROW_COMBO, { "r_dlss_nr_resolution" }, kNrResolution, ARRAYSIZE( kNrResolution ), 0, 0, 0, "#GraphicsOptions_NrResolutionNote", ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrPreset", TAB_NEURAL, ROW_COMBO, { "r_dlss_nr_preset" }, kNrPreset, ARRAYSIZE( kNrPreset ), 0, 0, 0, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrStyle", TAB_NEURAL, ROW_COMBO, { "r_dlss_nr_style" }, kNrStyle, ARRAYSIZE( kNrStyle ), 0, 0, 0, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrIntensity", TAB_NEURAL, ROW_SLIDER, { "r_dlss_nr_intensity" }, NULL, 0, 0, 2, 0.05f, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrStructure", TAB_NEURAL, ROW_SLIDER, { "r_dlss_nr_local_structure" }, NULL, 0, 0, 2, 0.05f, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrTone", TAB_NEURAL, ROW_SLIDER, { "r_dlss_nr_local_tone" }, NULL, 0, 0, 2, 0.05f, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrSkin", TAB_NEURAL, ROW_SLIDER, { "r_dlss_nr_skin_structure" }, NULL, 0, -1, 2, 0.05f, "#GraphicsOptions_NrSkinNote", ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrMask", TAB_NEURAL, ROW_CHECK, { "r_dlss_nr_auto_mask" }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrUi", TAB_NEURAL, ROW_CHECK, { "r_dlss_nr_ui_correction" }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrWhite", TAB_NEURAL, ROW_SLIDER, { "r_dlss_nr_white_point" }, NULL, 0, 0.01f, 64, 0.1f, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrDetail", TAB_NEURAL, ROW_SLIDER, { "r_dlss_nr_transfer_strength" }, NULL, 0, 0, 2, 0.05f, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrColour", TAB_NEURAL, ROW_SLIDER, { "r_dlss_nr_colour_strength" }, NULL, 0, 0, 4, 0.05f, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrHighlight", TAB_NEURAL, ROW_SLIDER, { "r_dlss_nr_max_ratio" }, NULL, 0, 1, 8, 0.1f, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrCurve", TAB_NEURAL, ROW_COMBO, { "r_dlss_nr_reversible_mode" }, kNrCurve, ARRAYSIZE( kNrCurve ), 0, 0, 0, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
	{ "#GraphicsOptions_NrApply", TAB_NEURAL, ROW_CHECK, { "r_dlss_nr_apply_model" }, NULL, 0, 0, 0, 0, NULL, ROWF_DX12_ONLY | ROWF_DLSS_NR },
};

static const char *PerformanceTip( const RowDef_t &row )
{
	static const struct
	{
		const char *cvar;
		const char *token;
	} tips[] =
	{
		{ "r_rootlod", "#GraphicsOptions_PerfModel" },
		{ "mat_picmip", "#GraphicsOptions_PerfTexture" },
		{ "mat_forceaniso", "#GraphicsOptions_PerfFilter" },
		{ "r_waterforceexpensive", "#GraphicsOptions_PerfWater" },
		{ "cl_detaildist", "#GraphicsOptions_PerfDetail" },
		{ "r_detail_density", "#GraphicsOptions_PerfGrassDensity" },
		{ "r_detail_sway", "#GraphicsOptions_PerfGrassMotion" },
		{ "mat_pbr_override", "#GraphicsOptions_PerfPBR" },
		{ "r_lightmap_bicubic", "#GraphicsOptions_PerfBicubic" },
		{ "r_upscaler_scale", "#GraphicsOptions_PerfScale" },
		{ "r_upscaler", "#GraphicsOptions_PerfAA" },
		{ "r_pbr_lean_lighting", "#GraphicsOptions_PerfCompact" },
		{ "r_shadowmap_enable", "#GraphicsOptions_PerfShadows" },
		{ "r_shadowmap_resolution", "#GraphicsOptions_PerfShadowRes" },
		{ "r_shadowmap_filter", "#GraphicsOptions_PerfShadowFilter" },
		{ "r_csm_max_shadow_dist", "#GraphicsOptions_PerfShadowDistance" },
		{ "r_shadowmap_max_realtime_lights", "#GraphicsOptions_PerfLights" },
		{ "r_editor_lights_max_shadowed", "#GraphicsOptions_PerfEditorLights" },
		{ "r_gtao", "#GraphicsOptions_PerfGTAO" },
		{ "r_contactshadows", "#GraphicsOptions_PerfContact" },
		{ "r_ssr", "#GraphicsOptions_PerfSSR" },
		{ "r_flashlight_bounce", "#GraphicsOptions_PerfBounce" },
		{ "r_volumetric", "#GraphicsOptions_PerfVolumetric" },
		{ "mat_postfx_bloom_quality", "#GraphicsOptions_PerfBloom" },
		{ "mat_motion_blur_enabled", "#GraphicsOptions_PerfMotionToggle" },
		{ "mat_motion_blur_quality", "#GraphicsOptions_PerfMotion" },
		{ "r_framegen", "#GraphicsOptions_PerfFramegen" },
		{ "r_framegen_multiplier", "#GraphicsOptions_PerfFramegenRate" },
		{ "r_dlss_nr_layers", "#GraphicsOptions_PerfNeural" },
	};
	for ( int i = 0; i < ARRAYSIZE( tips ); ++i )
	{
		if ( !V_strcmp( row.cvars[0], tips[i].cvar ) )
			return tips[i].token;
	}
	return row.note;
}

// The renderer is fixed for the process.
static bool IsDX12Renderer()
{
	static const bool s_bDX12 = GameClientGraphicsDX12()->IsDX12Renderer();
	return s_bDX12;
}

static int RowCvarCount( const RowDef_t &row )
{
	int n = 0;
	while ( n < 5 && row.cvars[n] )
		++n;
	return n;
}

static bool IsRowAvailable( const RowDef_t &row )
{
	if ( IsDX12Renderer() && ( row.flags & ROWF_LEGACY_ONLY ) )
		return false;
	if ( !IsDX12Renderer() && ( row.flags & ROWF_DX12_ONLY ) )
		return false;
	if ( ( row.flags & ROWF_DLSS_NR ) && !( GameClientGraphicsDX12()->UpscalerCapabilities() & DX12_UPSCALE_CAP_NR ) )
		return false;
	const int nCvars = RowCvarCount( row );
	for ( int i = 0; i < nCvars; ++i )
	{
		// Retail's Video screen writes settings cvars the engine culls to development-only (r_rootlod, mat_vsync,
		// r_waterforceexpensive, cl_detaildist), so only a missing cvar hides a row.
		ConVarRef ref( row.cvars[i] );
		if ( !ref.IsValid() )
			return false;
	}
	return true;
}

static bool IsChoiceAvailable( const RowDef_t &row, int choice )
{
	if ( choice < 0 || choice >= ( row.kind == ROW_CHECK ? 2 : row.nChoices ) )
		return false;
	if ( row.flags & ROWF_UPSCALER )
		return GameClientGraphicsDX12()->IsUpscalerTechniqueAvailable( (int)row.choices[choice].v[0] );
	return true;
}

static bool Nearly( float a, float b )
{
	return fabsf( a - b ) <= 0.02f;
}

static float ReadCvar( const char *name )
{
	ConVarRef ref( name );
	return ref.IsValid() ? ref.GetFloat() : 0.f;
}

static bool IsDlssModelEnabled()
{
	// Auto prefers DLSS whenever available. Ray Reconstruction has its own model.
	const int mode = (int)ReadCvar( "r_upscaler" );
	return ( mode == 1 || mode == 2 ) && ( GameClientGraphicsDX12()->UpscalerCapabilities() & DX12_UPSCALE_CAP_DLSS );
}

// Matches current cvars; -1 means a custom value. Off choices match only the enable cvar when flagged.
static int FindChoice( const RowDef_t &row )
{
	const int nCvars = RowCvarCount( row );
	float values[5];
	for ( int i = 0; i < nCvars; ++i )
		values[i] = ReadCvar( row.cvars[i] );
	// The renderer resolves an unavailable explicit provider or an empty Auto to no upscaler.
	// Show that native fallback without losing the saved preference.
	if ( ( row.flags & ROWF_UPSCALER ) && !GameClientGraphicsDX12()->IsUpscalerTechniqueAvailable( (int)values[0] ) )
		return 0;
	for ( int choice = 0; choice < row.nChoices; ++choice )
	{
		bool match = true;
		const int compare = ( ( row.flags & ROWF_OFF_ENABLE_ONLY ) && choice == 0 ) ? 1 : nCvars;
		for ( int c = 0; c < compare && match; ++c )
			match = Nearly( values[c], row.choices[choice].v[c] );
		if ( match )
			return choice;
	}
	return -1;
}

} // namespace GraphicsOptions

using namespace GraphicsOptions;

static const char *const s_SectionTitles[TAB_COUNT] =
{
	"#GraphicsOptions_TabDisplay", "#GraphicsOptions_TabLighting", "#GraphicsOptions_TabPost",
	"#GraphicsOptions_TabFramegen", "#GraphicsOptions_TabUpscaling", "#GraphicsOptions_TabNeural"
};
static const int s_SectionOrder[] = { TAB_DISPLAY, TAB_UPSCALING, TAB_LIGHTING, TAB_POST, TAB_FRAMEGEN, TAB_NEURAL };

static const char *const s_PresetTokens[] =
{
	"#GraphicsOptions_Low", "#GraphicsOptions_Medium", "#GraphicsOptions_High", "#GraphicsOptions_Ultra"
};
static_assert( ARRAYSIZE( s_PresetTokens ) == GpuOptimizedSettings::PRESET_UNKNOWN, "Every preset needs a localization token" );

static const char *GraphicsRowHelp( const RowDef_t &row )
{
	const char *tip = row.note ? row.note : PerformanceTip( row );
	return tip ? tip : "";
}

// r_reflex drives the adapter vendor's provider (the renderer dispatches on the same vendor id).
static const char *GraphicsRowLabel( const RowDef_t &row )
{
	if ( !( row.flags & ROWF_LATENCY ) )
		return row.label;
	MaterialAdapterInfo_t adapter;
	materials->GetDisplayAdapterInfo( materials->GetCurrentAdapter(), adapter );
	switch ( adapter.m_VendorID )
	{
	case 0x10de:
		return "#GraphicsOptions_Reflex";
	case 0x1002:
		return "#GraphicsOptions_AntiLag2";
	case 0x8086:
		return "#GraphicsOptions_Xell";
	default:
		return "#GraphicsOptions_LowLatency";
	}
}

static Label *CreateGraphicsHint( Panel *parent, const char *name, const char *text )
{
	Label *label = new Label( parent, name, text );
	label->SetMouseInputEnabled( false );
	label->SetPaintBackgroundEnabled( false );
	label->SetContentAlignment( Label::a_northwest );
	label->SetWrap( true );
	return label;
}

static void SizeGraphicsHint( Label *label, HFont font, int wide, int inset, int padding, const Color &color )
{
	label->SetFont( font );
	label->SetFgColor( color );
	label->SetWide( wide );
	label->SetTextInset( inset, 0 );
	int textWide, textTall;
	label->GetContentSize( textWide, textTall );
	label->SetTall( textTall + padding );
}

static KeyValues *CopyGraphicsControl( KeyValues *layout, KeyValues *source, const char *name )
{
	KeyValues *control = source->MakeCopy();
	control->SetName( name );
	control->SetString( "fieldName", name );
	layout->AddSubKey( control );
	return control;
}

// Rows and the preset button scroll themselves into the list when focus reaches them.
class GraphicsPresetButton : public L4D360HybridButton
{
	DECLARE_CLASS_SIMPLE( GraphicsPresetButton, L4D360HybridButton );
public:
	explicit GraphicsPresetButton( GraphicsDX12 *owner ) :
		BaseClass( owner, "BtnApplyOptimized", "#GraphicsOptions_ApplyOptimized", owner, "ApplyOptimized" ), m_pOwner( owner )
	{
		SetVisible( false );
	}
	virtual void NavigateTo()
	{
		if ( IsVisible() && IsEnabled() )
		{
			m_pOwner->RevealRow( this );
			BaseClass::NavigateTo();
		}
	}
private:
	GraphicsDX12 *m_pOwner;
};

class GraphicsDropDown : public DropDownMenu
{
	DECLARE_CLASS_SIMPLE( GraphicsDropDown, DropDownMenu );
public:
	explicit GraphicsDropDown( GraphicsDX12 *owner ) : BaseClass( owner, "" ), m_pOwner( owner ) {}
	// The wheel scrolls the list instead of stepping the selection.
	virtual void OnMouseWheeled( int delta ) { Panel::OnMouseWheeled( delta ); }
	virtual void NavigateTo()
	{
		m_pOwner->RevealRow( this );
		BaseClass::NavigateTo();
	}
private:
	GraphicsDX12 *m_pOwner;
};

class GraphicsSlider : public SliderControl
{
	DECLARE_CLASS_SIMPLE( GraphicsSlider, SliderControl );
public:
	explicit GraphicsSlider( GraphicsDX12 *owner ) : BaseClass( owner, "" ), m_pOwner( owner ), m_flDisplayedValue( 0.0f ) {}
	virtual void SetEnabled( bool state )
	{
		if ( !state && input()->GetMouseCapture() == GetVPanel() )
			OnMouseReleased( MOUSE_LEFT );
		BaseClass::SetEnabled( state );
	}
	virtual void NavigateTo()
	{
		m_pOwner->RevealRow( this );
		BaseClass::NavigateTo();
	}
protected:
	// The value is printed left of the bar.
	virtual void PerformLayout()
	{
		BaseClass::PerformLayout();
		// The live preview resizes each row after the retail resource placed its children.
		ResetSliderPosAndDefaultMarkers();
		Label *value = dynamic_cast<Label *>( FindChildByName( "LblSliderText" ) );
		Panel *bar = FindChildByName( "PrgValue" );
		if ( !value || !bar )
			return;
		int x, y;
		bar->GetPos( x, y );
		const int width = scheme()->GetProportionalScaledValueEx( GetScheme(), 56 );
		value->SetBounds( x - width, 0, width - 5, GetTall() );
		value->SetContentAlignment( Label::a_east );
		value->SetFont( scheme()->GetIScheme( GetScheme() )->GetFont( "DefaultMedium", true ) );
		value->SetFgColor( Color( 216, 216, 216, 255 ) );
		RefreshValue( value );
	}
	virtual void OnThink()
	{
		BaseClass::OnThink();
		if ( GetCurrentValue() != m_flDisplayedValue )
			RefreshValue( dynamic_cast<Label *>( FindChildByName( "LblSliderText" ) ) );
	}
private:
	void RefreshValue( Label *label )
	{
		if ( !label )
			return;
		m_flDisplayedValue = GetCurrentValue();
		if ( GetStepSize() >= 1.0f )
			label->SetText( CFmtStr( "%.0f", m_flDisplayedValue ) );
		else
			label->SetText( CFmtStr( "%.3g", m_flDisplayedValue ) );
	}
	GraphicsDX12 *m_pOwner;
	float m_flDisplayedValue;
};

GraphicsDX12::GraphicsDX12( Panel *parent, const char *panelName ) :
	BaseClass( parent, panelName ), m_pFlyoutSettings( NULL ), m_pFlyoutItems( NULL ), m_nApplyY( 0 ), m_nCapabilities( 0 ),
	m_nNrAvailability( DX12_NR_NEEDS_TEMPORAL_AA ), m_nContentHeight( 0 ), m_nScroll( 0 ),
	m_nListX( 0 ), m_nListTop( 0 ), m_nListWide( 1 ), m_nListTall( 1 ),
	m_bLivePreview( false ), m_bRecommendation( false ), m_bFocusPending( false ), m_bDirty( false ), m_bRefreshing( false )
{
	SetDeleteSelfOnClose( true );
	SetProportional( true );
	SetUpperGarnishEnabled( true );
	SetLowerGarnishEnabled( true );

	m_pScroll = new ScrollBar( this, "GraphicsScrollBar", true );
	m_pDetectedGpu = CreateGraphicsHint( this, "GraphicsDetectedGpu", "" );
	m_pRecommendationStatus = CreateGraphicsHint( this, "GraphicsRecommendationStatus", "" );
	m_pApplyOptimized = new GraphicsPresetButton( this );
	for ( int section = 0; section < TAB_COUNT; ++section )
	{
		m_nHeaderY[section] = -1;
		m_pHeaders[section] = new Label( this, CFmtStr( "GraphicsHeader%d", section ), s_SectionTitles[section] );
		m_pHeaders[section]->SetMouseInputEnabled( false );
		m_pHeaders[section]->SetPaintBackgroundEnabled( false );
	}
	m_pNrRequirement = CreateGraphicsHint( this, "GraphicsNrRequirement", "#GraphicsOptions_NrRequiresTemporalAA" );
	m_pNrRequirement->SetVisible( false );
}

GraphicsDX12::~GraphicsDX12()
{
	if ( m_pFlyoutSettings )
		m_pFlyoutSettings->deleteThis();
	if ( m_pFlyoutItems )
		m_pFlyoutItems->deleteThis();
}

Panel *GraphicsDX12::CreateControlByName( const char *controlName )
{
	if ( !Q_stricmp( controlName, "DropDownMenu" ) )
		return new GraphicsDropDown( this );
	if ( !Q_stricmp( controlName, "SliderControl" ) )
		return new GraphicsSlider( this );
	return BaseClass::CreateControlByName( controlName );
}

int GraphicsDX12::Scale( int value )
{
	return scheme()->GetProportionalScaledValueEx( GetScheme(), value );
}

// The page has no resource of its own. It expands the Video screen's frame, background, filtering dropdown and
// flyout, film grain slider and Done button into one control per available row, so the retail layout, skin and
// scheme reloads all apply and no L4D2 resource is overridden.
void GraphicsDX12::LoadControlSettings( const char *, const char *pathID, KeyValues *, KeyValues *pConditions )
{
	static const char s_VideoResource[] = "Resource/UI/L4D360UI/Video.res";
	KeyValues::AutoDelete native( new KeyValues( s_VideoResource ) );
	if ( !LoadVideoResource( native, s_VideoResource, pathID ) )
		return;
	KeyValues *frame = native->FindKey( "Video" );
	KeyValues *drop = native->FindKey( "DrpFiltering" );
	KeyValues *slider = native->FindKey( "SldFilmGrain" );
	KeyValues *flyout = native->FindKey( "FlmFiltering" );
	KeyValues *done = native->FindKey( "BtnDone" );
	if ( !frame || !drop || !slider || !flyout || !done )
		return;

	const char *flyoutResource = flyout->GetString( "ResourceFile" );
	KeyValues::AutoDelete items( new KeyValues( flyoutResource ) );
	if ( !LoadVideoResource( items, flyoutResource, NULL ) )
		return;
	KeyValues *itemBackground = items->FindKey( "PnlBackground" );
	KeyValues *itemButton = NULL;
	for ( KeyValues *key = items->GetFirstTrueSubKey(); key && !itemButton; key = key->GetNextTrueSubKey() )
	{
		if ( !Q_stricmp( key->GetString( "ControlName" ), "L4D360HybridButton" ) )
			itemButton = key;
	}
	if ( !itemBackground || !itemButton )
		return;
	if ( m_pFlyoutItems )
		m_pFlyoutItems->deleteThis();
	m_pFlyoutItems = new KeyValues( flyoutResource );
	m_pFlyoutItems->AddSubKey( itemBackground->MakeCopy() );
	KeyValues *itemTemplate = itemButton->MakeCopy();
	itemTemplate->SetName( "ItemTemplate" );
	m_pFlyoutItems->AddSubKey( itemTemplate );
	m_FlyoutResource = flyoutResource;
	// Flyouts are built per row from the template items, not loaded from the filtering resource.
	if ( m_pFlyoutSettings )
		m_pFlyoutSettings->deleteThis();
	m_pFlyoutSettings = flyout->MakeCopy();
	const char *const flyoutDrop[] = { "ResourceFile", "InitialFocus" };
	for ( int i = 0; i < ARRAYSIZE( flyoutDrop ); ++i )
	{
		if ( KeyValues *key = m_pFlyoutSettings->FindKey( flyoutDrop[i] ) )
		{
			m_pFlyoutSettings->RemoveSubKey( key );
			key->deleteThis();
		}
	}

	KeyValues::AutoDelete layout( new KeyValues( s_VideoResource ) );
	CopyGraphicsControl( layout, frame, GetName() );
	if ( KeyValues *background = native->FindKey( "ImgBackground" ) )
		CopyGraphicsControl( layout, background, "ImgBackground" );
	for ( int i = 0; i < ARRAYSIZE( g_Rows ); ++i )
	{
		const RowDef_t &row = g_Rows[i];
		// DLSS-NR rows wait for the provider probe on DX12.
		if ( !IsRowAvailable( row ) && !( IsDX12Renderer() && ( row.flags & ROWF_DLSS_NR ) ) )
			continue;
		KeyValues *control = CopyGraphicsControl( layout, row.kind == ROW_SLIDER ? slider : drop, CFmtStr( "GraphicsRow%d", i ) );
		control->SetInt( "xpos", 0 );
		control->SetInt( "ypos", 0 );
		control->SetInt( "visible", 0 );
		control->SetInt( "autoResize", 0 );
		control->SetInt( "BtnDropButton/tabPosition", 0 );
		control->SetInt( "BtnDropButton/wideatopen", 0 );
		control->SetInt( "BtnDropButton/autoResize", 0 );
		control->SetString( "navUp", "" );
		control->SetString( "navDown", "" );
		control->SetString( "BtnDropButton/labelText", GraphicsRowLabel( row ) );
		control->SetString( "BtnDropButton/tooltiptext", GraphicsRowHelp( row ) );
		control->SetString( "BtnDropButton/disabled_tooltiptext", "" );
		if ( row.kind == ROW_SLIDER )
		{
			control->SetString( "conCommand", row.cvars[0] );
			control->SetFloat( "minValue", row.sliderMin );
			control->SetFloat( "maxValue", row.sliderMax );
			control->SetFloat( "stepSize", row.sliderStep );
		}
		else
		{
			control->SetString( "BtnDropButton/command", CFmtStr( "GraphicsFlyout%d", i ) );
		}
	}
	KeyValues *back = CopyGraphicsControl( layout, done, "BtnGraphicsBack" );
	back->SetInt( "xpos", 0 );
	back->SetInt( "ypos", 0 );
	back->SetInt( "autoResize", 0 );
	back->SetString( "tooltiptext", "" );
	back->SetString( "navUp", "" );
	back->SetString( "navDown", "" );
	KeyValues::AutoDelete apply( back->MakeCopy() );
	apply->SetString( "fieldName", m_pApplyOptimized->GetName() );
	apply->SetInt( "visible", m_pApplyOptimized->IsVisible() );
	apply->SetString( "labelText", "#GraphicsOptions_ApplyOptimized" );
	apply->SetString( "command", "ApplyOptimized" );
	apply->SetString( "tooltiptext", "#GraphicsOptions_ApplyOptimizedHelp" );
	m_pApplyOptimized->ApplySettings( apply );

	FlyoutMenu::CloseActiveMenu();
	const bool refreshing = m_bRefreshing;
	m_bRefreshing = true;
	BaseClass::LoadControlSettings( s_VideoResource, pathID, layout, pConditions );
	m_Widgets.RemoveAll();
	for ( int i = 0; i < ARRAYSIZE( g_Rows ); ++i )
	{
		Panel *control = FindChildByName( CFmtStr( "GraphicsRow%d", i ) );
		if ( !control )
			continue;
		Widget_t &widget = m_Widgets[m_Widgets.AddToTail()];
		widget.row = &g_Rows[i];
		widget.rowIndex = i;
		widget.control = control;
		widget.y = 0;
		widget.initial = 0.0f;
		if ( DropDownMenu *dropdown = dynamic_cast<DropDownMenu *>( control ) )
			dropdown->SetOpenCallback( PositionFlyout );
	}
	m_bRefreshing = refreshing;
	ReadSettings( true );
	InvalidateLayout();
}

void GraphicsDX12::OnOpen()
{
	FlyoutMenu::CloseActiveMenu();
	// In a level the page leaves the right of the screen to the live scene.
	m_bLivePreview = IsDX12Renderer() && engine->IsInGame() && !engine->IsLevelMainMenuBackground();
	GameClientGraphicsDX12()->RequestUpscalerCapabilityProbe();
	BaseClass::OnOpen();
	ReadRecommendation();
	ReadSettings( false );
	m_bFocusPending = true;
	InvalidateLayout();
	UpdateFooter();
}

void GraphicsDX12::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetPaintBackgroundEnabled( true );
	SetupAsDialogStyle();
}

void GraphicsDX12::PaintBackground()
{
	DrawDialogBackground( "#GraphicsOptions_Title", NULL, m_bLivePreview ? NULL : "#L4D360UI_AudioVideo_Desc", NULL, NULL, true );
}

void GraphicsDX12::UpdateFooter()
{
	CL4DFooterPanel *footer = CL4DBasePanel::GetSingleton().GetFooterPanel();
	if ( footer )
	{
		footer->SetButtons( FB_ABUTTON | FB_BBUTTON, FF_AB_ONLY, IsPC() ? true : false );
		footer->SetButtonText( FB_ABUTTON, "#L4D360UI_Select" );
		footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Controller_Done" );
	}
}

void GraphicsDX12::OnFlyoutMenuClose( Panel * )
{
	UpdateFooter();
}

void GraphicsDX12::ReadSettings( bool bRebuildChoices )
{
	const bool refreshing = m_bRefreshing;
	m_bRefreshing = true;
	const int previousCapabilities = m_nCapabilities;
	m_nCapabilities = GameClientGraphicsDX12()->UpscalerCapabilities();
	for ( int i = 0; i < m_Widgets.Count(); ++i )
	{
		Widget_t &widget = m_Widgets[i];
		const RowDef_t &row = *widget.row;
		if ( !IsRowAvailable( row ) )
			continue;
		if ( SliderControl *slider = dynamic_cast<SliderControl *>( widget.control.Get() ) )
		{
			slider->Reset();
			widget.initial = slider->GetCurrentValue();
			continue;
		}
		DropDownMenu *drop = dynamic_cast<DropDownMenu *>( widget.control.Get() );
		if ( !drop )
			continue;
		const int selected = row.kind == ROW_CHECK ? ( ReadCvar( row.cvars[0] ) != 0.0f ? 1 : 0 ) : FindChoice( row );
		const CFmtStr command( "GraphicsChoice_%d_%d", widget.rowIndex, selected );
		const bool providerChoicesChanged = previousCapabilities != m_nCapabilities && ( row.flags & ( ROWF_UPSCALER | ROWF_DLSS_NR ) );
		FlyoutMenu *flyout = drop->GetCurrentFlyout();
		if ( bRebuildChoices || providerChoicesChanged || !flyout || !flyout->FindChildButtonByCommand( command ) )
			BuildFlyout( widget, selected );
		drop->SetCurrentSelection( command );
	}
	m_bRefreshing = refreshing;
}

// One flyout per row, rebuilt whenever its choice list changes: the available choices, then Custom while the cvars
// match none of them.
void GraphicsDX12::BuildFlyout( Widget_t &widget, int selected )
{
	const RowDef_t &row = *widget.row;
	const CFmtStr name( "GraphicsFlyout%d", widget.rowIndex );
	if ( FlyoutMenu *old = dynamic_cast<FlyoutMenu *>( FindChildByName( name ) ) )
	{
		if ( FlyoutMenu::GetActiveMenu() == old )
			FlyoutMenu::CloseActiveMenu();
		delete old;
	}
	FlyoutMenu *flyout = new FlyoutMenu( this, name );
	KeyValues::AutoDelete settings( m_pFlyoutSettings->MakeCopy() );
	settings->SetName( name );
	settings->SetString( "fieldName", name );
	// FlyoutMenu narrows both overrides to protected; they stay public on the vgui bases.
	static_cast<Panel *>( flyout )->ApplySettings( settings );
	flyout->SetListener( this );

	KeyValues::AutoDelete items( new KeyValues( m_FlyoutResource ) );
	KeyValues *background = m_pFlyoutItems->FindKey( "PnlBackground" )->MakeCopy();
	background->SetInt( "wide", 216 );
	items->AddSubKey( background );
	const KeyValues *itemTemplate = m_pFlyoutItems->FindKey( "ItemTemplate" );
	const char *help = GraphicsRowHelp( row );
	const int nItemTall = 20;
	const int choices = row.kind == ROW_CHECK ? 2 : row.nChoices;
	CUtlVector<KeyValues *> buttons;
	for ( int choice = 0; choice <= choices; ++choice )
	{
		const bool custom = choice == choices;
		if ( custom ? selected >= 0 : !IsChoiceAvailable( row, choice ) )
			continue;
		const char *label = custom ? "#GraphicsOptions_Custom" :
			row.kind == ROW_CHECK ? ( choice ? "#GraphicsOptions_On" : "#GraphicsOptions_Off" ) : row.choices[choice].label;
		const CFmtStr itemName( "BtnChoice%d", custom ? -1 : choice );
		KeyValues *item = itemTemplate->MakeCopy();
		item->SetName( itemName );
		item->SetString( "fieldName", itemName );
		item->SetString( "labelText", label );
		item->SetString( "tooltiptext", help );
		item->SetString( "disabled_tooltiptext", help );
		item->SetString( "command", CFmtStr( "GraphicsChoice_%d_%d", widget.rowIndex, custom ? -1 : choice ) );
		item->SetInt( "xpos", 0 );
		item->SetInt( "ypos", buttons.Count() * nItemTall );
		item->SetInt( "wide", 210 );
		items->AddSubKey( item );
		buttons.AddToTail( item );
	}
	for ( int i = 0; i < buttons.Count(); ++i )
	{
		buttons[i]->SetString( "navUp", buttons[( i + buttons.Count() - 1 ) % buttons.Count()]->GetName() );
		buttons[i]->SetString( "navDown", buttons[( i + 1 ) % buttons.Count()]->GetName() );
	}
	background->SetInt( "tall", buttons.Count() * nItemTall + 5 );
	static_cast<EditablePanel *>( flyout )->LoadControlSettings( m_FlyoutResource, NULL, items );
	static_cast<DropDownMenu *>( widget.control.Get() )->SetFlyout( name );
}

void GraphicsDX12::ReadRecommendation()
{
	using namespace GpuOptimizedSettings;
	const bool dx12 = IsDX12Renderer();
	Recommendation_t recommendation = {};
	m_bRecommendation = dx12 && GameClientGraphicsDX12()->GetRecommendation( recommendation );
	m_pApplyOptimized->SetEnabled( m_bRecommendation );
	if ( !m_bRecommendation )
	{
		m_pDetectedGpu->SetText( "#GraphicsOptions_DetectedGpuUnavailable" );
		return;
	}

	wchar_t adapter[512] = {}, text[768];
	V_UTF8ToUnicode( recommendation.m_szAdapter, adapter, sizeof( adapter ) );
	const wchar_t *gpu = adapter[0] ? adapter : g_pVGuiLocalize->Find( "#GraphicsOptions_UnidentifiedGpu" );
	const wchar_t *detected = g_pVGuiLocalize->Find( "#GraphicsOptions_DetectedGpu" );
	if ( detected && gpu )
	{
		g_pVGuiLocalize->ConstructString( text, sizeof( text ), detected, 1, gpu );
		m_pDetectedGpu->SetText( text );
	}
	else
	{
		m_pDetectedGpu->SetText( adapter );
	}

	const char *sourceToken = "#GraphicsOptions_RecommendationUnknown";
	switch ( recommendation.m_Source )
	{
	case SOURCE_DATABASE:
		if ( recommendation.m_szEntry[0] )
			sourceToken = "#GraphicsOptions_RecommendationDatabase";
		break;
	case SOURCE_ESTIMATE: sourceToken = "#GraphicsOptions_RecommendationEstimate"; break;
	case SOURCE_INTEGRATED: sourceToken = "#GraphicsOptions_RecommendationIntegrated"; break;
	case SOURCE_UNKNOWN: break;
	}
	const char *presetToken = s_PresetTokens[recommendation.m_Preset];
	const wchar_t *preset = g_pVGuiLocalize->Find( presetToken );
	const wchar_t *status = g_pVGuiLocalize->Find( sourceToken );
	if ( status && preset )
	{
		wchar_t entry[128] = {};
		V_UTF8ToUnicode( recommendation.m_szEntry, entry, sizeof( entry ) );
		g_pVGuiLocalize->ConstructString( text, sizeof( text ), status, 2, preset, entry );
		m_pRecommendationStatus->SetText( text );
	}
	else
	{
		m_pRecommendationStatus->SetText( presetToken );
	}
}

int GraphicsDX12::LayoutRecommendation( IScheme *pScheme )
{
	const int inset = Scale( 5 );
	const HFont medium = pScheme->GetFont( "DefaultMedium", true );
	SizeGraphicsHint( m_pDetectedGpu, pScheme->GetFont( "DefaultBold", true ), m_nListWide, inset, Scale( 2 ), Color( 224, 215, 188, 255 ) );
	int y = Scale( 4 ) + m_pDetectedGpu->GetTall();
	if ( m_bRecommendation )
	{
		SizeGraphicsHint( m_pRecommendationStatus, medium, m_nListWide, inset, Scale( 2 ), Color( 216, 216, 216, 255 ) );
		y += m_pRecommendationStatus->GetTall();
		m_nApplyY = y;
		m_pApplyOptimized->SetWide( m_nListWide );
		y += m_pApplyOptimized->GetTall() + Scale( 3 );
	}
	return y;
}

void GraphicsDX12::PerformLayout()
{
	BaseClass::PerformLayout();
	int screenWide, screenTall;
	surface()->GetScreenSize( screenWide, screenTall );
	if ( m_bLivePreview )
		SetWide( clamp( Scale( 382 ), screenWide * 2 / 5, screenWide * 3 / 5 ) );
	const int margin = Scale( 18 );
	const int listWide = MIN( GetWide() - 2 * margin, Scale( 428 ) );
	const int barWide = Scale( 12 );
	m_nListX = m_bLivePreview ? margin : ( GetWide() - listWide ) / 2;
	m_nListTop = Scale( m_bLivePreview ? 64 : 98 );
	m_nListWide = MAX( 1, listWide - barWide - Scale( 6 ) );
	m_nListTall = MAX( 1, GetOriginalTall() - Scale( 41 ) - m_nListTop );
	m_pScroll->SetBounds( m_nListX + listWide - barWide, m_nListTop, barWide, m_nListTall );
	m_pScroll->SetButtonPressedScrollValue( Scale( 21 ) );
	if ( Panel *back = FindChildByName( "BtnGraphicsBack" ) )
		back->SetPos( m_nListX, m_nListTop + m_nListTall + Scale( 9 ) );
	if ( Panel *background = FindChildByName( "ImgBackground" ) )
		background->SetVisible( !m_bLivePreview );
	LayoutRows();

	if ( m_bFocusPending )
	{
		m_bFocusPending = false;
		Panel *first = m_bRecommendation ? m_pApplyOptimized : NULL;
		for ( int i = 0; i < m_Widgets.Count() && !first; ++i )
		{
			Panel *row = m_Widgets[i].control.Get();
			if ( row && IsRowAvailable( *m_Widgets[i].row ) && row->IsEnabled() )
				first = row;
		}
		if ( first )
			first->NavigateTo();
	}
}

void GraphicsDX12::LayoutRows()
{
	IScheme *pScheme = scheme()->GetIScheme( GetScheme() );
	m_nNrAvailability = GameClientGraphicsDX12()->NrAvailability();
	const bool bNrEnabled = m_nNrAvailability == DX12_NR_READY;
	Panel *previous = NULL;
	Panel *first = NULL;
	int y = IsDX12Renderer() ? LayoutRecommendation( pScheme ) : 0;
	if ( m_bRecommendation )
		first = previous = m_pApplyOptimized;
	for ( int order = 0; order < ARRAYSIZE( s_SectionOrder ); ++order )
	{
		const int section = s_SectionOrder[order];
		Label *header = m_pHeaders[section];
		m_nHeaderY[section] = -1;
		for ( int i = 0; i < m_Widgets.Count(); ++i )
		{
			Widget_t &widget = m_Widgets[i];
			Panel *row = widget.control.Get();
			if ( widget.row->tab != section || !row || !IsRowAvailable( *widget.row ) )
				continue;
			if ( m_nHeaderY[section] < 0 )
			{
				if ( y > 0 )
					y += Scale( 9 );
				m_nHeaderY[section] = y;
				header->SetSize( m_nListWide, Scale( 22 ) );
				header->SetFont( pScheme->GetFont( "DefaultBold", true ) );
				header->SetFgColor( Color( 224, 215, 188, 255 ) );
				y += header->GetTall();
				if ( section == TAB_NEURAL && !bNrEnabled )
				{
					SizeGraphicsHint( m_pNrRequirement, pScheme->GetFont( "DefaultMedium", true ), m_nListWide, 0, Scale( 5 ), Color( 190, 190, 190, 255 ) );
					y += m_pNrRequirement->GetTall();
				}
			}
			widget.y = y;
			row->SetWide( m_nListWide );
			if ( Panel *button = row->FindChildByName( "BtnDropButton" ) )
				button->SetWide( m_nListWide );
			y += MAX( Scale( 21 ), row->GetTall() + Scale( 3 ) );
			if ( widget.row->flags & ( ROWF_DLSS_NR | ROWF_DLSS_MODEL ) )
			{
				const bool enabled = ( widget.row->flags & ROWF_DLSS_MODEL ) ? IsDlssModelEnabled() : bNrEnabled;
				FlyoutMenu *menu = FlyoutMenu::GetActiveMenu();
				if ( !enabled && menu && menu->GetNavFrom() && menu->GetNavFrom()->GetParent() == row )
					FlyoutMenu::CloseActiveMenu();
				row->SetEnabled( enabled );
				row->SetMouseInputEnabled( enabled );
				row->SetKeyBoardInputEnabled( enabled );
				row->SetAlpha( enabled ? 255 : 135 );
				if ( !enabled )
					continue;
			}
			row->SetNavUp( previous );
			if ( Panel *button = row->FindChildByName( "BtnDropButton" ) )
				button->SetNavUp( previous );
			if ( previous )
			{
				previous->SetNavDown( row );
				if ( Panel *button = previous->FindChildByName( "BtnDropButton" ) )
					button->SetNavDown( row );
			}
			else
			{
				first = row;
			}
			previous = row;
		}
	}
	if ( Panel *back = FindChildByName( "BtnGraphicsBack" ) )
	{
		back->SetNavUp( previous );
		back->SetNavDown( first );
		if ( previous )
		{
			previous->SetNavDown( back );
			if ( Panel *button = previous->FindChildByName( "BtnDropButton" ) )
				button->SetNavDown( back );
		}
		if ( first )
		{
			first->SetNavUp( back );
			if ( Panel *button = first->FindChildByName( "BtnDropButton" ) )
				button->SetNavUp( back );
		}
	}
	m_nContentHeight = y;
	m_pScroll->SetRange( 0, MAX( m_nListTall, y ) );
	m_pScroll->SetRangeWindow( m_nListTall );
	m_pScroll->SetVisible( y > m_nListTall );
	SetScroll( m_nScroll );
}

// Everything in the list is a direct child of the frame, so the flyouts stay siblings of their dropdowns; an
// element is shown only while it lies entirely inside the list.
void GraphicsDX12::PlaceInList( Panel *panel, int y, bool bShown )
{
	panel->SetPos( m_nListX, m_nListTop + y - m_nScroll );
	panel->SetVisible( bShown && y >= m_nScroll && y + panel->GetTall() <= m_nScroll + m_nListTall );
}

void GraphicsDX12::PositionRows()
{
	const bool dx12 = IsDX12Renderer();
	PlaceInList( m_pDetectedGpu, Scale( 4 ), dx12 );
	PlaceInList( m_pRecommendationStatus, Scale( 4 ) + m_pDetectedGpu->GetTall(), m_bRecommendation );
	PlaceInList( m_pApplyOptimized, m_nApplyY, m_bRecommendation );
	for ( int section = 0; section < TAB_COUNT; ++section )
		PlaceInList( m_pHeaders[section], m_nHeaderY[section], m_nHeaderY[section] >= 0 );
	PlaceInList( m_pNrRequirement, m_nHeaderY[TAB_NEURAL] + m_pHeaders[TAB_NEURAL]->GetTall(),
		m_nHeaderY[TAB_NEURAL] >= 0 && m_nNrAvailability != DX12_NR_READY );
	for ( int i = 0; i < m_Widgets.Count(); ++i )
	{
		Widget_t &widget = m_Widgets[i];
		if ( Panel *row = widget.control.Get() )
			PlaceInList( row, widget.y, IsRowAvailable( *widget.row ) );
	}
}

void GraphicsDX12::SetScroll( int value )
{
	m_nScroll = clamp( value, 0, MAX( 0, m_nContentHeight - m_nListTall ) );
	m_pScroll->SetValue( m_nScroll );
	PositionRows();
}

// Rows open their flyout beyond their right edge; keep it inside the frame and below the title.
void GraphicsDX12::PositionFlyout( DropDownMenu *, FlyoutMenu *pFlyoutMenu )
{
	GraphicsDX12 *frame = static_cast<GraphicsDX12 *>( pFlyoutMenu->GetParent() );
	int x, y;
	pFlyoutMenu->GetPos( x, y );
	if ( x + pFlyoutMenu->GetWide() > frame->GetWide() || frame->m_bLivePreview )
		x = frame->GetWide() - pFlyoutMenu->GetWide() - frame->Scale( 18 );
	const int minY = frame->Scale( 54 );
	y = clamp( y, minY, MAX( minY, frame->GetOriginalTall() - pFlyoutMenu->GetTall() - frame->Scale( 12 ) ) );
	pFlyoutMenu->SetPos( MAX( 0, x ), y );
}

void GraphicsDX12::OnMouseWheeled( int delta )
{
	FlyoutMenu::CloseActiveMenu();
	SetScroll( m_nScroll - delta * Scale( 42 ) );
}

void GraphicsDX12::RevealRow( Panel *row )
{
	int y = -1;
	if ( row == m_pApplyOptimized )
		y = m_nApplyY;
	for ( int i = 0; i < m_Widgets.Count() && y < 0; ++i )
	{
		if ( m_Widgets[i].control.Get() == row )
			y = m_Widgets[i].y;
	}
	if ( y < 0 )
		return;
	if ( y < m_nScroll )
		SetScroll( y );
	else if ( y + row->GetTall() > m_nScroll + m_nListTall )
		SetScroll( y + row->GetTall() - m_nListTall );
}

void GraphicsDX12::OnThink()
{
	BaseClass::OnThink();
	if ( m_nCapabilities != GameClientGraphicsDX12()->UpscalerCapabilities() )
	{
		FlyoutMenu::CloseActiveMenu();
		ReadSettings( false );
		LayoutRows();
	}
	else if ( m_nNrAvailability != GameClientGraphicsDX12()->NrAvailability() )
	{
		LayoutRows();
	}
	if ( m_pScroll->GetValue() != m_nScroll )
	{
		FlyoutMenu::CloseActiveMenu();
		SetScroll( m_pScroll->GetValue() );
	}
}

void GraphicsDX12::OnCommand( const char *command )
{
	if ( m_bRefreshing )
		return;
	if ( !Q_stricmp( command, "Back" ) )
	{
		OnKeyCodePressed( ButtonCodeToJoystickButtonCode( KEY_XBUTTON_B, CL4DBasePanel::GetSingleton().GetLastActiveUserId() ) );
		return;
	}
	if ( !Q_stricmp( command, "ApplyOptimized" ) )
	{
		if ( !m_bRecommendation )
			return;
		FlyoutMenu::CloseActiveMenu();
		if ( GameClientGraphicsDX12()->ApplyRecommended() )
		{
			m_bDirty = true;
			SaveSettings();
			ReadSettings( false );
			LayoutRows();
		}
		return;
	}
	if ( const char *selection = StringAfterPrefix( command, "GraphicsChoice_" ) )
	{
		const int rowIndex = atoi( selection );
		const char *choiceText = Q_strstr( selection, "_" );
		if ( !choiceText || rowIndex < 0 || rowIndex >= ARRAYSIZE( g_Rows ) )
			return;
		// Custom (-1) keeps the cvars.
		const int choice = atoi( choiceText + 1 );
		const RowDef_t &row = g_Rows[rowIndex];
		if ( !IsRowAvailable( row ) || !IsChoiceAvailable( row, choice ) )
			return;
		if ( ( row.flags & ROWF_DLSS_NR ) && GameClientGraphicsDX12()->NrAvailability() != DX12_NR_READY )
			return;
		if ( ( row.flags & ROWF_DLSS_MODEL ) && !IsDlssModelEnabled() )
			return;
		int cvars = RowCvarCount( row );
		if ( ( row.flags & ROWF_OFF_ENABLE_ONLY ) && choice == 0 )
			cvars = 1;
		for ( int c = 0; c < cvars; ++c )
		{
			ConVarRef ref( row.cvars[c] );
			ref.SetValue( row.kind == ROW_CHECK ? (float)choice : row.choices[choice].v[c] );
		}
		m_bDirty = true;
		if ( ( row.flags & ROWF_UPSCALER ) || m_nNrAvailability != GameClientGraphicsDX12()->NrAvailability() )
			LayoutRows();
		return;
	}
	BaseClass::OnCommand( command );
}

void GraphicsDX12::SaveSettings()
{
	for ( int i = 0; i < m_Widgets.Count() && !m_bDirty; ++i )
	{
		SliderControl *slider = dynamic_cast<SliderControl *>( m_Widgets[i].control.Get() );
		m_bDirty = slider && slider->GetCurrentValue() != m_Widgets[i].initial;
	}
	if ( !m_bDirty )
		return;
	// Several DX12 screen-space effects do not support MSAA; antialiasing is the upscaler's native-resolution AA.
	if ( IsDX12Renderer() )
	{
		ConVarRef antialias( "mat_antialias" );
		ConVarRef quality( "mat_aaquality" );
		antialias.SetValue( 0 );
		quality.SetValue( 0 );
	}
	engine->ClientCmd_Unrestricted( "mat_savechanges\n" );
	engine->ClientCmd_Unrestricted( VarArgs( "host_writeconfig_ss %d", XBX_GetPrimaryUserId() ) );
	m_bDirty = false;
	for ( int i = 0; i < m_Widgets.Count(); ++i )
	{
		if ( SliderControl *slider = dynamic_cast<SliderControl *>( m_Widgets[i].control.Get() ) )
			m_Widgets[i].initial = slider->GetCurrentValue();
	}
}

Panel *GraphicsDX12::NavigateBack()
{
	FlyoutMenu::CloseActiveMenu();
	SaveSettings();
	return BaseClass::NavigateBack();
}
