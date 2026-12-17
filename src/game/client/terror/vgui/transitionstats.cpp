// cbase must be the first include file in a .cpp file!!!
#include "cbase.h"

#include "transitionstats.h"
#include <vgui_controls/imagepanel.h>

#include "terrorclientmode.h"
#include "terrorshared.h"
#include "clientterrorplayer.h"

#include "backgroundpanel.h"
#include "clientterrorplayerresource.h"

#include "vgui/ilocalize.h"
#include "ienginevgui.h"
#include "iviewrender.h"
#include "view_shared.h"

#include "viewpostprocess.h"

#include "cs_hud_chat.h"
#include "vgui_int.h"

#include "fmtstr.h"
#include "terrorgamerules.h"
#include "tippanel.h"

#include "survivorbot/survivorbotclient.h"

#ifdef _X360
#include "gameui/igameui.h"
#include "matchmaking/imatchframework.h"
static IGameUI * g_gameUI;//needed to render the xui system
#endif

#include <vgui/ivgui.h>

#ifndef	NO_STEAM
#include	"CegClientWrapper.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
CTransitionStatsPanel *TransitionStatsPanel()
{
	return ( CTransitionStatsPanel *)( GetFullscreenViewPortInterface()->FindPanelByName( PANEL_TRANSITION_STATS ) );
}

//--------------------------------------------------------------------------------------------------------
CTransitionStatsPanel::CTransitionStatsPanel( IViewPort *pViewPort ) : CTerrorViewportPanel( pViewPort, PANEL_TRANSITION_STATS )
{
	SetScheme( "ClientScheme" );
	SetProportional( true );

	m_iOriginalStatY = -1;
	m_pVersusResults = NULL;
	m_bUpdatedVersusStats = false;
	m_pLoadingAnim = NULL;
	m_pLoadingText = NULL;
	m_bActive = false;

	m_survivorHighlightPanel = new CSurvivorHighlightStatsPanel( this, "SurvivorHighlightStatsPanel" );
	m_survivorHighlightPanel->MakeReadyForUse();

	m_pTipPanel = new CTipPanel( this );

	MEM_ALLOC_CREDIT();
	KeyValues *pVMTKeyValues = new KeyValues( "UnlitGeneric" );
	pVMTKeyValues->SetString( "$basetexture", "_rt_SmallFB0" );
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pVMTKeyValues->SetInt( "$nofog", 1 );
	pVMTKeyValues->SetInt( "$ignorez", 1 );
	pVMTKeyValues->SetInt( "$linearwrite", 1 );
	pVMTKeyValues->SetInt( "$gammacolorread", 1 );
	m_pFreezeFrame.Init( "FreezeFrame_FullScreen", pVMTKeyValues );
	m_pFreezeFrame->Refresh();

	LoadControlSettings("Resource/UI/TransitionStatsSurvivor.res" );

	m_bPostProcessingDisabled = false;
}


//--------------------------------------------------------------------------------------------------------
CTransitionStatsPanel::~CTransitionStatsPanel()
{
	DisablePostProcessing( false );
}


//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::PerformLayout( void )
{
	BaseClass::PerformLayout();

	m_pLoadingAnim = dynamic_cast< vgui::ImagePanel* >( FindChildByName( "WorkingAnim" ) );
	if ( m_pLoadingAnim )
	{
		m_pLoadingAnim->SetVisible( false );
	}
	m_pLoadingText = dynamic_cast< vgui::Label* >( FindChildByName( "LoadingText" ) );
	if ( m_pLoadingText )
	{
		m_pLoadingText->SetVisible( false );
		// Share the top row with the checkpoint title; keep the spinner at the resource's right edge.
		int x, y, wide, tall;
		m_pLoadingText->GetBounds( x, y, wide, tall );
		const int left = GetWide() / 2;
		m_pLoadingText->SetBounds( left, y, MAX( 0, x + wide - left ), tall );
	}

	int iX,iY;
	m_survivorHighlightPanel->GetPos( iX, iY );

	// If we're in Versus mode, we need to push the stat panel down
	if ( m_iOriginalStatY == -1 && m_survivorHighlightPanel )
	{
		m_iOriginalStatY = iY;
	}

	if ( CTerrorGameRules::IsVersusMode() )
	{
		m_survivorHighlightPanel->SetPos( iX, m_iStatPanelYInVersusMode );
	}
	else
	{
		m_survivorHighlightPanel->SetPos( iX, m_iOriginalStatY );
	}

	if ( m_pVersusResults )
	{
		// Force it to tick once so that it updates its scores
		if ( CTerrorGameRules::IsVersusMode() )
		{
			if ( !m_bUpdatedVersusStats )
			{
				m_pVersusResults->Update();
				m_bUpdatedVersusStats = true;
			}

			m_pVersusResults->SetVisible( true );
		}
		else
		{
			m_pVersusResults->SetVisible( false );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings("Resource/UI/TransitionStatsSurvivor.res" );

	// LoadControlSettings wipes out some of the control data
	UpdateMaps();

	m_pVersusResults = dynamic_cast<CVersusModeResults*>(FindChildByName( "VersusModeResults" ));

	SetPaintBackgroundEnabled( true );
}


//--------------------------------------------------------------------------------------------------------
bool CTransitionStatsPanel::IsActive( void )
{
	return m_bActive;
}


//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::DisablePostProcessing( bool bDisable )
{
	m_bPostProcessingDisabled = bDisable;

	SetOverridePostProcessingDisable( bDisable );
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( i )
	{
		GetTerrorClientMode( i )->SetOverrideGlowPostprocessingDisable( bDisable );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::ShowNextHighlight( void )
{
	m_survivorHighlightPanel->ShowNextHighlight();
	m_pTipPanel->NextTip();
}


//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::OnThink( void )
{
	bool bIsLoading = engine->IsDrawingLoadingImage();
	if ( m_pLoadingAnim )
	{
		m_pLoadingAnim->SetVisible( bIsLoading );
	}
	if ( m_pLoadingText )
	{
		m_pLoadingText->SetVisible( bIsLoading );
	}

	if ( gpGlobals->curtime < m_flHideTime )
		return;

	if ( !bIsLoading && ( m_paintingFreezeFrame || !engine->IsConnected() ) )
	{
		ShowPanel( false );
	}
}

bool CTransitionStatsPanel::UpdateProgressBar( float progress, const char *statusText )
{
	if ( !m_pLoadingAnim )
		return false;

	if ( IsActive() )
	{
		// Chapter transitions replace the GameUI poster, including its progress bar.
		if ( m_pLoadingText && statusText && *statusText )
		{
			wchar_t status[512] = {};
			const wchar_t *pText = nullptr;
			if ( *statusText == '#' )
				pText = g_pVGuiLocalize->Find( statusText );
			else
			{
				V_UTF8ToUnicode( statusText, status, sizeof( status ) );
				pText = status;
			}
			if ( pText && *pText )
				m_pLoadingText->SetText( pText, true );
		}

		static float s_flLastTime = -1.0f;
		float flTime = Plat_FloatTime();
		if ( flTime - s_flLastTime > 0.1 )
		{
			s_flLastTime = flTime;
			m_pLoadingAnim->SetFrame( m_pLoadingAnim->GetFrame() + 1 );
			return true;
		}
	}
	
	return false;
}


//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::ShowFreezeFrame( bool show )
{
	m_paintingFreezeFrame = show;
	if ( show )
	{
		view->FreezeFrame( 0.1f );
		DisablePostProcessing( true );
	}
	else
	{
		DisablePostProcessing( false );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::PaintBackground( void )
{
	if ( m_paintingFreezeFrame )
	{
		CMatRenderContextPtr pRenderContext( materials );

		int sw, sh;
		VGui_GetTrueScreenSize( sw, sh );
		pRenderContext->DrawScreenSpaceRectangle( m_pFreezeFrame, 0, 0, sw, sh,
			0, 0, sw - 1, sh - 1, sw, sh );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::OnDisconnectFromGame( void )
{
	ShowPanel( false );
}


//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::OnLoadedIntoGame( void )
{
	ShowPanel( false );
}

//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::OnHideAsLoadingPanel( void )
{
	// restore our parent
	VPANEL panel = ivgui()->HandleToPanel( m_hOldParent );

	SetParent( panel );
}

//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::UpdateMaps( void )
{
	C_TerrorPlayerResource *pr = TerrorPlayerResource();
	if ( !pr )
		return;

	// Determine the next chapter info
	KeyValues *pMissionInfo = NULL;
	// If we are vote restarting a level in versus, we need to use the current map info instead of the next map info
	KeyValues *pNextChapterInfo = ( TerrorGameRules() && TerrorGameRules()->IsVersusVoteRestarting() ) ? CTerrorGameRules::GetMissionCurrentMap( &pMissionInfo ) : CTerrorGameRules::GetMissionNextMap( &pMissionInfo );

	wchar_t const *pUnicodeMissionTitle = NULL;
	wchar_t const *pUnicodeChapterTitle = NULL;

	if ( pMissionInfo )
	{
		wchar_t wszMissionBuf[128];
		const char *pMissionTitle = pMissionInfo->GetString( "DisplayTitle" );
		wchar_t const *ws = g_pVGuiLocalize->Find( pMissionTitle );
		if ( !ws )
		{
			g_pVGuiLocalize->ConvertANSIToUnicode( pMissionTitle, wszMissionBuf, sizeof( wszMissionBuf ) );
			ws = wszMissionBuf;
		}
			
		pUnicodeMissionTitle = ws;
	}

	if ( pNextChapterInfo )
	{
		wchar_t wszChapterBuf[128];
		const char *pChapterName = pNextChapterInfo->GetString( "DisplayName" );
		wchar_t const *ws = g_pVGuiLocalize->Find( pChapterName );
		if ( !ws )
		{
			g_pVGuiLocalize->ConvertANSIToUnicode( pChapterName, wszChapterBuf, sizeof( wszChapterBuf ) );
			ws = wszChapterBuf;
		}

		pUnicodeChapterTitle = ws;
	}

	if ( pUnicodeMissionTitle && pUnicodeChapterTitle )
	{
		wchar_t title[128];
		g_pVGuiLocalize->ConstructString( title, sizeof(title), g_pVGuiLocalize->Find( "#L4D_s_loading" ), 2, pUnicodeMissionTitle, pUnicodeChapterTitle );

		SetControlString( "NextMap", title );
	}
	else if ( pUnicodeMissionTitle )
	{
		SetControlString( "NextMap", pUnicodeMissionTitle );
	}
	else
	{
		SetControlString( "NextMap", L"" );
	}

	// Set what kind of tips we're going to show
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
		return;

	if ( localPlayer->GetTeamNumber() == TEAM_ZOMBIE )
	{
		m_pTipPanel->SetTipMode( TIP_MODE_INFECTED );
	}
	else
	{
		m_pTipPanel->SetTipMode( TIP_MODE_SURVIVOR );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::InitStats( void )
{
	UpdateMaps();

	// Need to close chat before opening the report screen for transitions, or else we won't grab a good
	// freeze frame background for the level load.
	CBaseHudChat *hudChat = CBaseHudChat::GetHudChat();
	CHudChat *terrorChat = dynamic_cast<CHudChat *>( hudChat );
	if ( terrorChat )
	{
		terrorChat->SaveChatState();
	}
}

void CTransitionStatsPanel::ShowPanel( bool bShow )
{
	CEG_PROTECT_VIRTUAL( CTransitionStatsPanel_ShowPanel );

	if ( bShow )
	{
#if !defined(NO_STEAM) && defined(USE_CEG)
		Steamworks_TestSecret(); 
		Steamworks_SelfCheck(); 
#endif
		// store our real parent across the level transition
		if ( GetParent() )
		{
			m_hOldParent = ivgui()->PanelToHandle( GetParent()->GetVPanel() );
		}

		if ( m_paintingFreezeFrame )
		{
			DisablePostProcessing( true );
		}

		InitStats();

		m_survivorHighlightPanel->InitHighlights();
		m_survivorHighlightPanel->ShowNextHighlight();

		// save the stats for future matchmaking.
		// C_TerrorPlayer::SavePerformanceStats();

		// showModal
		m_flHideTime = gpGlobals->curtime + 10.0f;
		m_bUpdatedVersusStats = false;

		InvalidateLayout( true );
		if ( m_pLoadingText )
			m_pLoadingText->SetText( "#L4D360UI_Loading" );

		SetLoadingBackground( LOADING_BACKGROUND_TRANSITION_STATS );

		ShowFreezeFrame( true );

		m_bActive = true;
	}
	else
	{
		// if we're still loading the level, reject this show call

		// would be nice to stop the "game_newmap" call from trying to hide this panel
		if ( engine->IsDrawingLoadingImage() )
			return;

		DisablePostProcessing( false );
		m_paintingFreezeFrame = false;
		SetLoadingBackground( LOADING_BACKGROUND_NORMAL );
		m_bActive = false;
	}

	BaseClass::ShowPanel( bShow );
}

//--------------------------------------------------------------------------------------------------------
void CTransitionStatsPanel::SetData( KeyValues *data )
{
	if ( data->GetBool( "dontHide" ) )
	{
		m_flHideTime = gpGlobals->curtime + FLT_MAX;
	}
}

//--------------------------------------------------------------------------------------------------------
static void IN_StatsUp( const CCommand &args )
{
	GetFullscreenViewPortInterface()->ShowPanel( PANEL_TRANSITION_STATS, true );

	IViewPortPanel *pTransitionStats = GetFullscreenViewPortInterface()->FindPanelByName( PANEL_TRANSITION_STATS );
	if ( pTransitionStats )
	{
		pTransitionStats->ShowPanel( true );
		pTransitionStats->SetData( new KeyValues( "data", "dontHide", "1" ) );
	}
}


//--------------------------------------------------------------------------------------------------------
static void IN_StatsDown( const CCommand &args )
{
	GetFullscreenViewPortInterface()->ShowPanel( PANEL_TRANSITION_STATS, false );
}


//--------------------------------------------------------------------------------------------------------
static void cc_stats_nexthighlight( const CCommand &args )
{
	CTransitionStatsPanel *stats = TransitionStatsPanel();
	if ( !stats )
		return;

	stats->ShowNextHighlight();
}


//--------------------------------------------------------------------------------------------------------
static ConCommand startstats("+showstats", IN_StatsUp, "", FCVAR_DEVELOPMENTONLY );
static ConCommand endstats("-showstats", IN_StatsDown, "", FCVAR_DEVELOPMENTONLY );
static ConCommand statsnexthighlight( "stats_nexthighlight", cc_stats_nexthighlight );

//--------------------------------------------------------------------------------------------------------
