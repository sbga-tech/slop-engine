//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "vblogpost.h"
#include "../l4d360ui/vgenericpanellist.h"
#include "engineinterface.h"
#include "matchmaking/mm_helpers.h"
#include "../l4d360ui/vfooterpanel.h"
#include "../l4d360ui/vhybridbutton.h"
#include "../l4d360ui/vdropdownmenu.h"
#include "../l4d360ui/vflyoutmenu.h"
#include "../l4d360ui/uigamedata.h"
#include "../l4d360ui/vdownloadcampaign.h"
#include "gameui_util.h"

#include "vgui/isurface.h"
#include "vgui/iborder.h"
#include "vgui_controls/label.h"
#include "vgui_controls/button.h"
#include "vgui_controls/imagepanel.h"
#include "vgui/ilocalize.h"
#include "vgui/iinput.h"
#include "../l4d360ui/vgenericconfirmation.h"
#include "../l4d360ui/vgamesettings.h"

#include "fmtstr.h"
#include "smartptr.h"
#include "filesystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;

static const int s_nBlogTextKeyLen = 64;

class BlogPostVoteUploadController;
BlogPostVoteUploadController *g_pBlogPostVoteUploadController = NULL;
static uint32 s_nBlogPostViewUploadVersion = 0;
BlogPostVoteUploadController *g_pBlogPostViewUploadController = NULL;

ConVar ui_blogpost_upload_retry_time( "ui_blogpost_upload_retry_time", "20", FCVAR_DEVELOPMENTONLY );
ConVar ui_blogpost_upload_version( "ui_blogpost_upload_version", "1", FCVAR_DEVELOPMENTONLY );
ConVar ui_blogpost_scroll_speed( "ui_blogpost_scroll_speed", "4" );
ConVar ui_blogpost_vote_test( "ui_blogpost_vote_test", "0" );


//=============================================================================
//
//=============================================================================

//=============================================================================
BlogPost::BlogPost( Panel *parent ):
	BaseClass( parent, "BlogPost", true, true, false ),
	m_wszTitleMajor( NULL ),
	m_wszTitleMinor( NULL ),
	m_wszTitleMinorR( NULL ),
	m_wszAButtonText( NULL ),
	m_wszBButtonText( NULL ),
	m_wszYButtonText( NULL ),
	m_wszXButtonText( NULL ),
	m_nTitleMarginPct( 10 ),
	m_clrTitleMajor( 200, 200, 200, 255 ),
	m_clrTitleMinor( 200, 200, 200, 255 ),
	m_clrTitleMinorR( 200, 200, 200, 255 ),
	m_uiBlogVersion( 0 ),
	m_uiVoteOfferID( 0ull ),
	m_uiVoteOfferType( 0 ),
	m_ppwszLastActionButtonText( NULL ),
	m_bScrolling( false ),
	m_iScrollingTopTarget( 0 )
{
#ifdef _X360
	memset( &m_FotterButtonLayout, 0, sizeof( m_FotterButtonLayout ) );
#endif

	m_flHoldingScrollArrowTime = 0;

	SetProportional( true );
	SetPaintBackgroundEnabled( true );

	m_LastEngineSpinnerTime = 0.0f;
	m_CurrentSpinnerValue = 0;

	SetLowerGarnishEnabled( true );

	SetDeleteSelfOnClose( true );
}

//=============================================================================
BlogPost::~BlogPost()
{
	g_pMatchFramework->GetEventsSubscription()->Unsubscribe( this );

	RemoveFrameListener( this );
}

//=============================================================================
void BlogPost::Activate()
{
	BaseClass::Activate();

	AddFrameListener( this );

	UpdateFooterButtons();

	if ( !IsX360() )
	{
		char const *arrScroll[] = { "***scrollcontrolsuplist", "***scrollcontrolsdownlist", "***scrollcontrolslist" };
		for ( int js = 0; js < ARRAYSIZE( arrScroll ); ++ js )
		{
			CUtlVector< Panel * > arrList;
			BuildControlsList( ResolveDialogControlString( arrScroll[js] ), arrList );
			for ( int k = 0; k < arrList.Count(); ++ k )
			{
				arrList[k]->DisableMouseInputForThisPanel( true );
			}
		}
	}
}

void BlogPost::OnEvent( KeyValues *pEvent )
{
}

//=============================================================================
void BlogPost::OnKeyCodePressed( KeyCode code )
{
	int iUserSlot = GetJoystickForCode( code );
	CL4DBasePanel::GetSingleton().SetLastActiveUserId( iUserSlot );
	int iScrollDirection = 1;

	switch( GetBaseButtonCode( code ) )
	{
	case KEY_XBUTTON_A:
		if ( m_wszAButtonText && *m_wszAButtonText )
		{
			m_ppwszLastActionButtonText = &m_wszAButtonText;
			ExecuteBlogPostAction( ResolveDialogControlString( "***abuttonaction" ) );
		}
		break;

	case KEY_XBUTTON_Y:
		if ( m_wszYButtonText && *m_wszYButtonText )
		{
			m_ppwszLastActionButtonText = &m_wszYButtonText;
			ExecuteBlogPostAction( ResolveDialogControlString( "***ybuttonaction" ) );
		}
		break;

	case KEY_XBUTTON_X:
		if ( m_wszXButtonText && *m_wszXButtonText )
		{
			m_ppwszLastActionButtonText = &m_wszXButtonText;
			ExecuteBlogPostAction( ResolveDialogControlString( "***xbuttonaction" ) );
		}
		break;

	case KEY_XBUTTON_UP:
	case KEY_XSTICK1_UP:
	case KEY_XSTICK2_UP:
		iScrollDirection = -1;
		// fall through
	case KEY_XBUTTON_DOWN:
	case KEY_XSTICK1_DOWN:
	case KEY_XSTICK2_DOWN:
		if ( !m_bScrolling )
		{
			ScrollBlogText( iScrollDirection );
		}
		break;

	default:
		BaseClass::OnKeyCodePressed( code );
		break;
	}
}

void BlogPost::SetScrollBlogTextState( bool bScrollUp, bool bScrollDown )
{
	SetControlsListVisible(
		ResolveDialogControlString( "***scrollcontrolsuplist" ),
		bScrollUp );

	SetControlsListVisible(
		ResolveDialogControlString( "***scrollcontrolsdownlist" ),
		bScrollDown );
}

void BlogPost::ScrollBlogText( int iDirection )
{
	CUtlVector< Panel * > arrScrollables;
	BuildControlsList( ResolveDialogControlString( "***scrollcontrolslist" ), arrScrollables );

	vgui::Label *pLbl = NULL;
	for ( int k = 0; k < arrScrollables.Count(); ++ k )
	{
		vgui::Label *pLblTest = dynamic_cast< vgui::Label * >( FindChildByName( "LblText" ) );
		if ( !pLblTest )
			continue;
		if ( !pLblTest->IsVisible() )
			continue;
		
		int16 iTop, iBottom;
		pLblTest->GetClipVertically( iTop, iBottom );
		if ( !iTop && !iBottom )
			continue;

		pLbl = pLblTest;
		break;
	}

	if ( !pLbl )
	{
		SetScrollBlogTextState( false, false );
		return;
	}

	int16 iTop, iBottom;
	pLbl->GetClipVertically( iTop, iBottom );
	if ( !iTop && !iBottom )
	{
		SetScrollBlogTextState( false, false );
		return;
	}

	HFont hFont = pLbl->GetFont();
	int iLineHeight = vgui::surface()->GetFontTall( hFont );

	// Affect line height by direction
	iLineHeight *= iDirection;

	// Validate scrolling in the requested direction
	if ( iLineHeight < 0 && iTop + iLineHeight < 0 && !m_bScrolling )
		return;
	int w, h;
	pLbl->GetSize( w, h );
	if ( iLineHeight > 0 && iBottom > h && !m_bScrolling )
		return;

	// Determine what target line height offset should be
	if ( !m_bScrolling )
	{
		// Initiated scrolling just now
		m_bScrolling = true;
		m_iScrollingTopTarget = ( iTop + iLineHeight ) * iDirection;
	}
	
	// We are trying to reach scrolling target over N steps
	if ( iLineHeight )
	{
		int numFrames = ui_blogpost_scroll_speed.GetInt();
		iLineHeight *= iDirection;
		int numLargerFrames = iLineHeight % numFrames;
		int iRemaining = ( m_iScrollingTopTarget * iDirection - iTop ) * iDirection;
		int iCurrentFrame = ( iLineHeight - iRemaining ) * numFrames / iLineHeight;
		int iNewRemaining = iRemaining;
		do {
			iCurrentFrame ++;
			iNewRemaining = iLineHeight - iLineHeight * iCurrentFrame / numFrames;
			iNewRemaining -= ( iCurrentFrame <= numLargerFrames ) ? 1 : 0;
		} while ( iNewRemaining == iRemaining );
		iLineHeight = ( iRemaining - iNewRemaining ) * iDirection;
	}

	iTop += iLineHeight;
	iBottom += iLineHeight;

	pLbl->SetClipVertically( iTop, iBottom );

	if ( m_bScrolling && iTop == m_iScrollingTopTarget * iDirection )
	{
		// Finished smooth scrolling
		m_bScrolling = false;

		DevMsg( 2, "Blog scroll position: top=%d bottom=%d\n", iTop, iBottom );
	}

	int x, y;
	pLbl->GetPos( x, y );
	y -= iLineHeight;
	pLbl->SetPos( x, y );

	pLbl->InvalidateLayout();

	// Update controls representing scroll ability up/down
	SetScrollBlogTextState( iTop > 0, iBottom <= h );
}

void BlogPost::ExecuteBlogPostAction( wchar_t const *wszAction )
{
	if ( !wszAction || !*wszAction )
		return;

	char chCommand[64] = {0};
	unsigned int nOfferType;
	uint64 uiOfferID;
#ifdef _WIN32
	int numScanned = swscanf( wszAction, L"%63S %u 0x%llx", chCommand, &nOfferType, &uiOfferID );
#else
	int numScanned = swscanf( wszAction, L"%63s %u 0x%llx", chCommand, &nOfferType, &uiOfferID );
#endif
	if ( 3 == numScanned )
	{
		if ( !Q_stricmp( chCommand, "marketplace" ) )
		{
			OpenXboxLiveMarketplace( nOfferType, uiOfferID );
		}
		else if ( !Q_stricmp( chCommand, "marketplaceui" ) )
		{
			OpenXboxLiveMarketplace( nOfferType, uiOfferID, "ui" );
		}
		else if ( !Q_stricmp( chCommand, "voteui" ) )
		{
			ExecuteVoteUi( wszAction, nOfferType, uiOfferID );
		}
	}
}

void BlogPost::ExecuteVoteUi( wchar_t const *wszAction, unsigned int nOfferType, uint64 uiOfferID )
{
	L4D360UI::FlyoutMenu *flyout = dynamic_cast< FlyoutMenu* >( FindChildByName( "FlmVoteFlyout" ) );
	if ( !flyout )
		return;

	m_uiVoteOfferID = uiOfferID;
	m_uiVoteOfferType = nOfferType;

	flyout->PerformLayout();
	flyout->OpenMenu( this, NULL, false, FindChildByName( "VoteFlyoutAnchor" ) );
}

bool BlogPost::IsBlogPostActionEnabled( wchar_t const *wszAction )
{
	if ( !wcsnicmp( L"voteui ", wszAction, 7 ) )
	{
		// If there is a pending vote upload, disallow new votes
		if ( g_pBlogPostVoteUploadController )
		{
			OnVoteStateChange( VOTE_UPLOADING );
			return false;
		}

		// Determine the vote version
		uint32 uiVoteVersion;
		if ( 1 != swscanf( wszAction, L"voteui %u ", &uiVoteVersion ) )
			uiVoteVersion = 0;

		// Check if the user has already cast his vote?
		uint32 uiPlayerVoteCastVersion = 0;
		if ( IPlayerLocal *pPlayer = g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetLocalPlayer( XBX_GetPrimaryUserId() ) )
		{
			if ( TitleData2 const *pTD2 = ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 ) )
				uiPlayerVoteCastVersion = pTD2->uiBlogPostVoteCastVersion;
		}
		if ( uiPlayerVoteCastVersion < uiVoteVersion )
		{
			return true;
		}
		else
		{
			OnVoteStateChange( VOTE_SUCCESS );
			return false;
		}
	}

	return true;
}

void BlogPost::OnVoteStateChange( VoteState_t eState )
{
	// The voting button will automatically be disabled because
	// the vote action will not be allowed and the button used to
	// invoke the action will be disabled upon vote.

	// Need to hide controls related to the vote-available mode
	char const *szVoteStateKeys[] = { "available", "uploading", "success" };
	for ( int k = 0; k < ARRAYSIZE( szVoteStateKeys ); ++ k )
	{
		wchar_t const *wszControls = ResolveDialogControlString( CFmtStr( "***votestate%s", szVoteStateKeys[k] ) );
		SetControlsListVisible( wszControls, false );
	}

	// Need to show new vote state controls
	wchar_t const *wszControls = ResolveDialogControlString( CFmtStr( "***votestate%s", szVoteStateKeys[eState] ) );
	SetControlsListVisible( wszControls, true );

	// Update scrolling state
	if ( ResolveDialogControlString( "***scrollcontrolslist" )[0] == L'@' )
	{
		m_bScrolling = false;
		ScrollBlogText( 0 );
	}
}

void BlogPost::SetControlsListVisible( wchar_t const *wszList, bool bVisible )
{
	CUtlVector< Panel * > arrList;
	BuildControlsList( wszList, arrList );
	for ( int k = 0; k < arrList.Count(); ++ k )
	{
		arrList[k]->SetVisible( bVisible );
	}
}

void BlogPost::BuildControlsList( wchar_t const *wszList, CUtlVector< Panel * > &arrList )
{
	if ( !wszList || !*wszList )
		return;

	wchar_t const *wszStart = wszList;
	wchar_t const *wszEnd = wszStart;

	while (
		( wszStart = wcschr( wszEnd, '+' ) ) != NULL
		&&
		( wszEnd = wcschr( wszStart, ';' ) ) != NULL
		)
	{
		CFmtStr sPanelName( "%.*S", wszEnd - wszStart - 1, wszStart + 1 );
		if ( Panel *pChild = FindChildByName( sPanelName ) )
			arrList.AddToTail( pChild );
	}
}

//=============================================================================
void BlogPost::OnThink()
{
	BaseClass::OnThink();

	UpdateFooterButtons();

	if ( m_flHoldingScrollArrowTime && Plat_FloatTime() > m_flHoldingScrollArrowTime + 1.0f/ui_blogpost_scroll_speed.GetInt() )
	{
		m_flHoldingScrollArrowTime = Plat_FloatTime();
		DetectScrollArrowMousePressed();
	}
}

void BlogPost::PrepareDlcSuffix()
{
	uint64 uiMask = 0ull;
	if ( 1 != swscanf( ResolveDialogControlString( "***dlcsupportmask" ), L"0x%llx", &uiMask ) )
		uiMask = 0ull;
	
	uiMask &= GetDlcInstalledMask();
	
	char chFmtString[ s_nBlogTextKeyLen ];
	Q_snprintf( chFmtString, sizeof( chFmtString ), "%S", ResolveDialogControlString( "***dlcsuffixmask" ) );
	m_sDlcSuffix.sprintf( chFmtString, uiMask );
}

uint32 BlogPost::GetBlogConfigVersion()
{
	CUtlBuffer buf;
	if ( !g_pFullFileSystem->ReadFile( "resource/ui/l4d360ui/blogpost.txt", NULL, buf ) ||
		( buf.TellPut() <= 2 + 12 + 2 ) )
	{
		DevWarning( "GetBlogConfigVersion: failed to read blogpost.txt!\n" );
		return 0;
	}

	wchar_t *data = ( wchar_t * ) buf.Base();
	ucs2 sigLE = LittleShort( *data );
	if ( sigLE != 0xFEFF )
	{
		DevWarning( "GetBlogConfigVersion: invalid blogpost.txt (sigLE=0x%04X)!\n", sigLE );
		return 0;
	}
	++ data; // skip sigLE
#ifdef POSIX
	// convert ucs2 to wchar_t
	ucs2 *ucsData = (ucs2 *)data;
	data = (wchar_t *)malloc( buf.TellPut()*sizeof(wchar_t) );
	wchar_t *malocedData = data;
	V_UCS2ToUnicode( ucsData, data, buf.TellPut() );
#endif

	
	// need 12 chars:
	// BLOGyyyyMMdd

	// ensure little-endian unicode reads correctly on all platforms
	CByteswap byteSwap;
	byteSwap.SetTargetBigEndian( false );
	byteSwap.SwapBufferToTargetEndian( data, data, 12 );
	data[12] = 0;

	uint32 uiVersion = 0;
#ifdef WIN32
	if ( 1 != swscanf( data, L"BLOG%u", &uiVersion ) )
#else
	uiVersion = wcstol( data + 4, NULL, 10 );
	if ( !uiVersion )
#endif
	{
		DevWarning( "GetBlogConfigVersion: failed to parse version from blogpost.txt (%S)!\n", data );
		return 0;
	}
	DevMsg( "GetBlogConfigVersion: blog version %u\n", uiVersion );
#ifdef POSIX
	free( malocedData );
#endif
	return uiVersion;
}

void BlogPost::ParseBlogTextConfig()
{
	if ( !g_pFullFileSystem->ReadFile( "resource/ui/l4d360ui/blogpost.txt", NULL, m_bufBlogPostText ) ||
		( m_bufBlogPostText.TellPut() <= 2 ) )
	{
		DevWarning( "ParseBlogTextConfig: failed to read blogpost.txt!\n" );
		return;
	}

	wchar_t *data = ( wchar_t * ) m_bufBlogPostText.Base(), *dataEnd = data + ( m_bufBlogPostText.TellPut() / sizeof( wchar_t ) );
	ucs2 sigLE = LittleShort( *data );
	if ( sigLE != 0xFEFF )
	{
		DevWarning( "ParseBlogTextConfig: invalid blogpost.txt (sigLE=0x%04X)!\n", sigLE );
		return;
	}
#ifdef POSIX
	// convert ucs2 to wchar_t
	ucs2 *ucsData = (ucs2 *)data + 1;
	data = (wchar_t *)malloc( m_bufBlogPostText.TellPut()*sizeof(wchar_t) );
	dataEnd = data + ( m_bufBlogPostText.TellPut() / 2 );
	static wchar_t *malocedData = NULL;
	if ( malocedData )
		free( malocedData );
	malocedData = data;
	V_UCS2ToUnicode( ucsData, data, m_bufBlogPostText.TellPut()*sizeof(wchar_t) );
#endif

	// ensure little-endian unicode reads correctly on all platforms
	CByteswap byteSwap;
	byteSwap.SetTargetBigEndian( false );
	byteSwap.SwapBufferToTargetEndian( data, data, m_bufBlogPostText.TellPut() / sizeof(wchar_t) );

	++ data;	// signature validated, byte-swapped

	// read the blog version
#ifdef WIN32
	if ( 1 != swscanf( data, L"BLOG%u", &m_uiBlogVersion ) )
		m_uiBlogVersion = 0;
#else
	m_uiBlogVersion = wcstol( data + 4, NULL, 10 );
#endif
	DevMsg( "ParseBlogTextConfig: blog version %u\n", m_uiBlogVersion );

	CUtlVector< wchar_t * > arrKeys;
	wchar_t *pwKey = NULL;
	wchar_t *pwValue = NULL;

	while ( data + 3 < dataEnd )
	{
		// Read until '*'
		switch ( *( data ++ ) )
		{
		case L'*':
			break;
		case 0:
			return;
		default:
			continue; // while
		}

		// Check if we have the key: ***
		if ( data[0] == L'*' && data[1] == L'*' )
		{
			data += 2;
			pwKey = data;
		}
		else
		{
			++ data;
			continue; // while
		}

		// Check if that is a commented out key
		if ( pwKey[0] == '#' )
			continue;

		// Read key name
		arrKeys.RemoveAll();
read_key_name:
		while ( data < dataEnd )
		{
			// Eat up to whitespace
			switch ( *data )
			{
			case L' ': case L'\r': case L'\t': case L'\n':
				break;
			default:
				++ data;
				continue;
			}

			*( data ++ ) = 0;	// null-terminate key name
			if ( !*pwKey )
				break;
			arrKeys.AddToTail( pwKey );

			// Eat up whitespace
			pwValue = NULL;
			while ( data < dataEnd )
			{
				switch ( *data )
				{
				case L' ': case L'\r': case L'\t': case L'\n':
					++ data;
					continue;
				default:
					break;
				}

				if ( data >= dataEnd )
					return;	// done

				// check if we have arrived at another key
				if ( data + 3 < dataEnd && data[0] == L'*' && data[1] == L'*' && data[2] == L'*' )
				{
					data += 3;
					pwKey = data;
					goto read_key_name;
				}

				// otherwise we have arrived at value text
				pwValue = data;
				break;
			}

			// Read value text
			while ( data < dataEnd )
			{
				// check if we have arrived at another key
				if ( data + 3 < dataEnd && data[0] == L'*' && data[1] == L'*' && data[2] == L'*' )
				{
					// data is now pointing at the next key
					break;
				}
				else
				{
					++ data;
					continue;
				}
			}

			// Process value
			if ( pwValue && data > pwValue + 1 )
			{
				switch ( data[-1] )
				{
				case L' ': case L'\r': case L'\t': case L'\n':
					break;
				default:
					// warning: precision used with 'S' conversion specifier, resulting in undefined behavior [-Wformat]
					//Warning( "ParseBlogTextConfig: blogpost.txt will trim last wchar %.*S for key %S!\n", 1, data - 1, pwKey );
					break;
				}
				data[-1] = 0;

				// Backtrack to trim whitespace
				wchar_t *pwTrim = data - 2;
				while ( pwTrim >= pwValue )
				{
					switch ( *pwTrim )
					{
					case L' ': case L'\r': case L'\t': case L'\n':
						*( pwTrim -- ) = 0;
						continue;
					default:
						break;
					}

					if ( *pwValue )
					{
						char chKeyBuffer[s_nBlogTextKeyLen];
						for ( int k = 0; k < arrKeys.Count(); ++ k )
						{
							Q_snprintf( chKeyBuffer, sizeof( chKeyBuffer ), "%S", arrKeys[k] );
							m_mapTextKeys[ chKeyBuffer ] = pwValue;
						}
					}
					break;
				}
			}

			break;
		}
	}
}

wchar_t const * BlogPost::ResolveDialogControlString( char const *szControlString )
{
	if ( !szControlString || szControlString[0] != '*' || szControlString[1] != '*' || szControlString[2] != '*' )
		return L"";
	
	char chKeyBuffer[s_nBlogTextKeyLen];
	Q_snprintf( chKeyBuffer, sizeof( chKeyBuffer ), "%s%s", szControlString + 3, m_sDlcSuffix.Access() );

	UtlSymId_t symId = m_mapTextKeys.Find( chKeyBuffer );
	if ( symId != UTL_INVAL_SYMBOL )
		return m_mapTextKeys[ symId ];
	else
		return L"";
}

void BlogPost::FixDialogControlsText( Panel *pParent )
{
	for ( int idx = 0, numChildren = pParent->GetChildCount();
		idx < numChildren; ++ idx )
	{
		Panel *pChild = pParent->GetChild( idx );
		if ( !pChild )
			continue;

		if ( Label *pLabel = dynamic_cast< Label * >( pChild ) )
		{
			char chLabelText[ s_nBlogTextKeyLen ] = {0};
			pLabel->GetText( chLabelText, sizeof( chLabelText ) );

			if ( chLabelText[0] == '*' && chLabelText[1] == '*' && chLabelText[2] == '*' )
			{
				wchar_t const *wszResolvedText = ResolveDialogControlString( chLabelText );
				pLabel->SetText( wszResolvedText, true );
			}
		}

		// Recursively fix children
		FixDialogControlsText( pChild );
	}
}

//=============================================================================
#define VERTICAL_GAP			10
#define TOP_BORDER_HEIGHT		21
#define BOTTOM_BORDER_HEIGHT	21

void BlogPost::PaintBackground()
{
	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
	vgui::HFont	hTitleFont = pScheme->GetFont( "ScreenTitle", true );
	vgui::HFont	hDefaultFont = pScheme->GetFont( "DefaultMedium", true );

	int topBorderTall = scheme()->GetProportionalScaledValue( TOP_BORDER_HEIGHT );
	int bottomBorderTall = scheme()->GetProportionalScaledValue( BOTTOM_BORDER_HEIGHT );

	int majorWide, majorTall;
	vgui::surface()->GetTextSize( hTitleFont, m_wszTitleMajor, majorWide, majorTall );

	int wide;
	int tall;
	GetSize( wide, tall );

	// Should come from config
	int nTitleMarginPct = m_nTitleMarginPct;

	// minor title is optional
	int minorWide;
	int minorTall = 0;
	vgui::surface()->GetTextSize( hDefaultFont, m_wszTitleMinor, minorWide, minorTall );

	// minor title R is right-justified
	int minorRWide, minorRTall;
	vgui::surface()->GetTextSize( hDefaultFont, m_wszTitleMinorR, minorRWide, minorRTall );
	minorRTall = MAX( minorRTall, minorTall );
	minorTall = minorRTall;

	if ( IsX360() )
	{
		tall = GetOriginalTall();
	}

	int majorX;
	int majorY;
	int titleTall;
	if ( IsX360() )
	{
		titleTall = topBorderTall + 1.0f * ( majorTall + minorTall ) + bottomBorderTall;
		if ( nTitleMarginPct > 5000 )
		{
			nTitleMarginPct -= 10000;
			if ( nTitleMarginPct >= 0 )
				majorX = vgui::scheme()->GetProportionalScaledValue( nTitleMarginPct );
			else
				majorX = wide/2 - vgui::scheme()->GetProportionalScaledValue( -nTitleMarginPct );
		}
		else if ( nTitleMarginPct >= 0 )
			majorX = ( (nTitleMarginPct/100.0f) * wide );
		else
			majorX = wide/2 + ( (nTitleMarginPct/100.0f) * wide );
		majorY = ( titleTall - ( majorTall + minorTall ) )/2;
	}
	else
	{
		// center major and minor
		majorX = ( wide >> 1 ) - m_iTitleXOffset;
		majorY = m_iHeaderY + ( m_iHeaderTall - ( majorTall + minorTall ) )/2;
	}

	int minorX = majorX;
	int minorRX = wide - majorX - minorRWide;
	int minorY = majorY + majorTall;

	Color bgColor( 0, 0, 0, 200 );
	surface()->DrawSetColor( bgColor );

	// draw title header band
	int y = 0;
	int yBottom = tall;
	if ( IsX360() )
	{
		y += DrawSmearBackground( 0, y, wide, titleTall );
	}
	else
	{
		surface()->DrawFilledRect( 0, m_iHeaderY, wide, m_iHeaderY + m_iHeaderTall );
		y += m_iHeaderY + m_iHeaderTall;
	}

	// draw major title in header band
	vgui::surface()->DrawSetTextFont( hTitleFont );
	vgui::surface()->DrawSetTextPos( majorX, majorY );
	vgui::surface()->DrawSetTextColor( m_clrTitleMajor );
	vgui::surface()->DrawPrintText( m_wszTitleMajor, V_wcslen( m_wszTitleMajor ) );

	if ( m_wszTitleMinor )
	{
		// draw minor title in header band
		vgui::surface()->DrawSetTextFont( hDefaultFont );
		vgui::surface()->DrawSetTextPos( minorX, minorY );
		vgui::surface()->DrawSetTextColor( m_clrTitleMinor );
		vgui::surface()->DrawPrintText( m_wszTitleMinor, V_wcslen( m_wszTitleMinor ) );
	}

	if ( m_wszTitleMinorR )
	{
		// draw minor title in header band
		vgui::surface()->DrawSetTextFont( hDefaultFont );
		vgui::surface()->DrawSetTextPos( minorRX, minorY );
		vgui::surface()->DrawSetTextColor( m_clrTitleMinorR );
		vgui::surface()->DrawPrintText( m_wszTitleMinorR, V_wcslen( m_wszTitleMinorR ) );
	}

	if ( !IsX360() )
	{
		int vGap = scheme()->GetProportionalScaledValue( VERTICAL_GAP );
		y += vGap;
	}

	if ( IsX360() )
	{
		// draw dialog body background
		DrawSmearBackground( 0, y, wide, yBottom - y );
	}

	if ( m_bScrolling )
	{
		ScrollBlogText( ( m_iScrollingTopTarget > 0 ) ? 1 : -1 );
	}
}

void BlogPost::UpdateFooterButtons()
{
#ifdef _X360
	if ( FlyoutMenu::GetActiveMenu() )
		// Don't override footer buttons for the flyout menu
		return;

	CL4DFooterPanel *footer = L4D360UI::CL4DBasePanel::GetSingleton().GetFooterPanel();
	if( footer )
	{
		CL4DFooterPanel::FooterButtons_t uiButtonsMask = FB_BBUTTON;

		if ( m_wszAButtonText && *m_wszAButtonText )
		{
			footer->SetButtonText( FB_ABUTTON, m_wszAButtonText );
			uiButtonsMask |= FB_ABUTTON;
		}

		if ( m_wszYButtonText && *m_wszYButtonText )
		{
			footer->SetButtonText( FB_YBUTTON, m_wszYButtonText );
			uiButtonsMask |= FB_YBUTTON;
		}

		if ( m_wszXButtonText && *m_wszXButtonText )
		{
			footer->SetButtonText( FB_XBUTTON, m_wszXButtonText );
			uiButtonsMask |= FB_XBUTTON;
		}

		if ( m_wszBButtonText && *m_wszBButtonText )
			footer->SetButtonText( FB_BBUTTON, m_wszBButtonText );
		else
			footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Back" );

		if ( m_FotterButtonLayout.buttons )
			footer->SetButtons( uiButtonsMask, FF_CUSTOM_1, false, &m_FotterButtonLayout );
		else
			footer->SetButtons( FB_BBUTTON, FF_B_ONLY, false );
	}
#endif
}

void BlogPost::ParseFooterButtonLayout()
{
#ifdef _X360
	wchar_t const *wszLayout = ResolveDialogControlString( "***footerbuttonslayout" );
	if ( !wszLayout )
		return;

	buttonLayout_t &l = m_FotterButtonLayout;
	swscanf( wszLayout,
		L"%d / A %d %d %d / B %d %d %d / X %d %d %d / Y %d %d %d",
		&l.buttons,
		&l.A_rAlign, &l.A_x, &l.A_y,
		&l.B_rAlign, &l.B_x, &l.B_y,
		&l.X_rAlign, &l.X_x, &l.X_y,
		&l.Y_rAlign, &l.Y_x, &l.Y_y
		);
#endif
}

void BlogPost::ParseTitleConfiguration()
{
	wchar_t const *wszConfig = ResolveDialogControlString( "***titleconfiguration" );
	if ( !wszConfig )
		return;

	unsigned int clr1[4], clr2[4], clr2R[4];
	for ( int k = 0; k < 4; ++ k )
	{
		clr1[k] = m_clrTitleMajor[k];
		clr2[k] = m_clrTitleMinor[k];
		clr2R[k] = m_clrTitleMinorR[k];
	}
	swscanf( wszConfig,
		L"margin %d / clr1 %d %d %d %d / clr2 %d %d %d %d / clr2R %d %d %d %d",
		&m_nTitleMarginPct,
		&clr1[0], &clr1[1], &clr1[2], &clr1[3],
		&clr2[0], &clr2[1], &clr2[2], &clr2[3],
		&clr2R[0], &clr2R[1], &clr2R[2], &clr2R[3]
		);
	for ( int k = 0; k < 4; ++ k )
	{
		m_clrTitleMajor[k] = clr1[k];
		m_clrTitleMinor[k] = clr2[k];
		m_clrTitleMinorR[k] = clr2R[k];
	}
}


//=============================================================================
void BlogPost::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	ParseBlogTextConfig();
	PrepareDlcSuffix();

	LoadControlSettings( CFmtStr( "resource/ui/l4d360ui/blogpost%s.res", m_sDlcSuffix.Access() ) );

	m_wszTitleMajor = ResolveDialogControlString( "***titlemajor" );
	m_wszTitleMinor = ResolveDialogControlString( "***titleminor" );
	m_wszTitleMinorR = ResolveDialogControlString( "***titleminorR" );

	m_wszBButtonText = ResolveDialogControlString( "***bbutton" );
	m_wszAButtonText = IsBlogPostActionEnabled( ResolveDialogControlString( "***abuttonaction" ) ) ? ResolveDialogControlString( "***abutton" ) : NULL;
	m_wszYButtonText = IsBlogPostActionEnabled( ResolveDialogControlString( "***ybuttonaction" ) ) ? ResolveDialogControlString( "***ybutton" ) : NULL;
	m_wszXButtonText = IsBlogPostActionEnabled( ResolveDialogControlString( "***xbuttonaction" ) ) ? ResolveDialogControlString( "***xbutton" ) : NULL;
	ParseFooterButtonLayout();
	ParseTitleConfiguration();

	FixDialogControlsText( this );

	UploadBlogPostViewVersion();

	SetPaintBackgroundEnabled( true );
	SetupAsDialogStyle();

	// Subscribe to the matchmaking events
	g_pMatchFramework->GetEventsSubscription()->Subscribe( this );

	m_bScrolling = false;
	ScrollBlogText( 0 ); // update scrolling state

	Activate();
}

//=============================================================================
void BlogPost::OnOpen()
{
	SetVisible( true );

	BaseClass::OnOpen();
}

//=============================================================================
void BlogPost::OnClose()
{
	BaseClass::OnClose();

	RemoveFrameListener( this );
}

class BlogPostVoteUploadController : public IMatchEventsSink, public IL4DFrameListener
{
public:
	explicit BlogPostVoteUploadController( KeyValues *kv ) :
		m_kvData( kv ),
		m_autodelete_kvData( m_kvData ),
		m_pCmdBatch( NULL ),
		m_flLastAttemptTime( 0 )
	{
		g_pMatchFramework->GetEventsSubscription()->Subscribe( this );
		CL4DFrame::AddFrameListener( this );

		BeginUploadingData();
	}
	
	~BlogPostVoteUploadController()
	{
		CL4DFrame::RemoveFrameListener( this );
		g_pMatchFramework->GetEventsSubscription()->Unsubscribe( this );
		ReleaseCmdBatch();
		
		if ( g_pBlogPostVoteUploadController == this )
			g_pBlogPostVoteUploadController = NULL;
		if ( g_pBlogPostViewUploadController == this )
			g_pBlogPostViewUploadController = NULL;
	}

	virtual void RunFrame()
	{
		if ( !m_pCmdBatch &&
			m_flLastAttemptTime + ui_blogpost_upload_retry_time.GetFloat() < Plat_FloatTime() )
		{
			DevMsg( "BlogPostVoteUploadController: retrying xlsp batch upload...\n" );
			BeginUploadingData();
		}
	}

	void BeginUploadingData()
	{
		ReleaseCmdBatch();

		// Create datacenter cmd batch
		m_pCmdBatch = g_pMatchFramework->GetMatchSystem()->GetDatacenter()->CreateCmdBatch( false );
		m_pCmdBatch->AddCommand( m_kvData );
	}

	void ReleaseCmdBatch()
	{
		if ( m_pCmdBatch )
			m_pCmdBatch->Destroy();
		m_pCmdBatch = NULL;
	}

	virtual void OnEvent( KeyValues *pEvent )
	{
		char const *szEvent = pEvent->GetName();
		if ( !Q_stricmp( "OnDatacenterCmdBatchUpdate", szEvent ) )
		{
			if ( m_pCmdBatch && m_pCmdBatch == pEvent->GetPtr( "cmdbatch" ) &&
				!Q_stricmp( "finished", pEvent->GetString( "update" ) ) )
			{
				// Figure out if the upload was successful and then set
				// this user's vote id to the blog version
				if ( m_pCmdBatch->IsFinished() )
				{
					if ( KeyValues *kvResult = m_pCmdBatch->GetResult( 0 ) )
					{
						DevMsg( "BlogPostVoteUploadController: xlsp batch returned %d results\n", m_pCmdBatch->GetNumResults() );
						if ( g_pBlogPostVoteUploadController == this )
						{	// We are uploading the vote, need to set profile data
							if ( uint32 uiVoteVersion = kvResult->GetInt( "voteversion" ) )
							{
								if ( IPlayerLocal *pPlayer = g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetLocalPlayer( XBX_GetPrimaryUserId() ) )
								{
									if ( pPlayer->GetXUID() == kvResult->GetUint64( "xuid" ) )
									{
										TitleData2 td2 = * ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
										if ( uiVoteVersion > td2.uiBlogPostVoteCastVersion )
										{
											td2.uiBlogPostVoteCastVersion = uiVoteVersion;
											pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.BLOGPOST.VOTECASTVER" ), &td2.uiBlogPostVoteCastVersion, sizeof( td2.uiBlogPostVoteCastVersion ) );
											DevMsg( "BlogPostVoteUploadController: updated player's vote cast version: %u\n", uiVoteVersion );

											// TCR EXCEPTION: Can force the changed vote version to be saved to user profile
											g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
												"OnProfilesWriteOpportunity", "reason", "sessionend"
												) );
										}
									}
								}
							}

							if ( BlogPost *pWnd = ( BlogPost * ) CL4DBasePanel::GetSingleton().GetWindow( WT_BLOGPOST ) )
								pWnd->OnVoteStateChange( BlogPost::VOTE_SUCCESS );
						}
					}
					else
					{
						DevWarning( "BlogPostVoteUploadController: xlsp batch failed!\n" );

						ReleaseCmdBatch();
						m_flLastAttemptTime = Plat_FloatTime();
						return;
					}

					delete this;
					return;
				}
			}
		}
	}

protected:
	KeyValues *m_kvData;
	KeyValues::AutoDelete m_autodelete_kvData;
	IDatacenterCmdBatch *m_pCmdBatch;
	float m_flLastAttemptTime;
};

void CreateBlogPostVoteUploadController( BlogPostVoteUploadController *&rpResult, KeyValues *kv )
{
	if ( !IsX360() )
	{
		KeyValues *pLeaderboardData = new KeyValues( "Leaderboard" );
		KeyValues::AutoDelete autodelete_pLeaderboardData( pLeaderboardData );
		pLeaderboardData->AddSubKey( kv );
		
		uint32 uiBlogVersion = kv->GetInt( "blogversion" );
		kv->SetName( CFmtStr( "_blog_%d", uiBlogVersion ) );

		bool bVoteOption = !!kv->FindKey( "voteoption" );
		
		IPlayerLocal *pPlayer = g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetLocalPlayer( XBX_GetPrimaryUserId() );
		pPlayer->UpdateLeaderboardData( pLeaderboardData );

		if ( bVoteOption )
		{
			TitleData2 td2 = * ( TitleData2 const * ) pPlayer->GetPlayerTitleData( 1 );
			if ( uiBlogVersion > td2.uiBlogPostVoteCastVersion )
			{
				td2.uiBlogPostVoteCastVersion = uiBlogVersion;
				pPlayer->UpdatePlayerTitleData( TitleDataFieldsDescriptionFindByString( g_pMatchFramework->GetMatchTitle()->DescribeTitleDataStorage(), "TD2.BLOGPOST.VOTECASTVER" ), &td2.uiBlogPostVoteCastVersion, sizeof( td2.uiBlogPostVoteCastVersion ) );
			}

			if ( BlogPost *pWnd = ( BlogPost * ) CL4DBasePanel::GetSingleton().GetWindow( WT_BLOGPOST ) )
				pWnd->OnVoteStateChange( BlogPost::VOTE_SUCCESS );
		}

		// Force the changed vote version to be saved to user profile
		g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
			"OnProfilesWriteOpportunity", "reason", "sessionend"
			) );

		return;
	}

	rpResult = new BlogPostVoteUploadController( kv );
}

void BlogPost::OnCommand( const char *szCommand )
{
	if ( char const *szVoteOption = StringAfterPrefix( szCommand, "voteoption_" ) )
	{
		if ( ui_blogpost_vote_test.GetBool() )
		{
			DevMsg( "Blog vote command: %s\n", szVoteOption );
			return;
		}

		// Prepare the key values to deliver to the datacenter
		KeyValues *kv = new KeyValues( "vote" );

		kv->SetUint64( "titleid", g_pMatchFramework->GetMatchTitle()->GetTitleID() );
		kv->SetInt( "version", ui_blogpost_upload_version.GetInt() );
		kv->SetUint64( "dlcmask", GetDlcInstalledMask() );
		kv->SetString( "voteoption", szVoteOption );
		kv->SetUint64( "voteofferid", m_uiVoteOfferID );
		kv->SetInt( "voteversion", m_uiVoteOfferType );
		kv->SetInt( "blogversion", m_uiBlogVersion );

		IPlayerLocal *pPlayer = g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetLocalPlayer( XBX_GetPrimaryUserId() );
		kv->SetUint64( "xuid", pPlayer->GetXUID() );

		kv->SetUint64( "*mac", 0 );

		// vote upload has been initiated - hide the voting button
		if ( m_ppwszLastActionButtonText )
			*m_ppwszLastActionButtonText = NULL;

		// if there is a list of controls to be shown when the vote is being uploaded, then do it
		OnVoteStateChange( VOTE_UPLOADING );

		// show a message box if there are strings defined
		GenericConfirmation::Data_t data;
		data.bOkButtonEnabled = true;
		data.pWindowTitleW = ResolveDialogControlString( "***votethankstitle" );
		data.pMessageTextW = ResolveDialogControlString( "***votethanksmsg" );
		if ( data.pMessageTextW[0] || data.pWindowTitleW[0] )
		{
			if ( GenericConfirmation *msg = ( GenericConfirmation * ) CL4DBasePanel::GetSingleton().OpenWindow( WT_GENERICCONFIRMATION, this, false ) )
			{
				msg->SetUsageData( data );
			}
		}

		// Make vote upload controller own the cmd batch and release it when done
		CreateBlogPostVoteUploadController( g_pBlogPostVoteUploadController, kv );
		return;
	}
	else if( char const *pXbutton = StringAfterPrefix( szCommand, "xbutton" ) )
	{
		char const *szXbuttons = "ABXY";
		if ( char const *iXbtn = strchr( szXbuttons, pXbutton[0] ) )
		{
			// Act as though 360 button was pressed
			OnKeyCodePressed(
				ButtonCodeToJoystickButtonCode( ButtonCode_t( KEY_XBUTTON_A + ( iXbtn - szXbuttons ) ),
				CL4DBasePanel::GetSingleton().GetLastActiveUserId() ) );
		}
	}
	
	BaseClass::OnCommand( szCommand );
}

void BlogPost::DetectScrollArrowMousePressed()
{
	// Detect if the mouse was pressed on the arrows
	int iPosX;
	int iPosY;
	input()->GetCursorPos( iPosX, iPosY );
	ScreenToLocal( iPosX, iPosY );

	char const *arrScroll[] = { "***scrollcontrolsuplist", "***scrollcontrolsdownlist" };
	for ( int js = 0; js < ARRAYSIZE( arrScroll ); ++ js )
	{
		CUtlVector< Panel * > arrList;
		BuildControlsList( ResolveDialogControlString( arrScroll[js] ), arrList );
		for ( int k = 0; k < arrList.Count(); ++ k )
		{
			if ( !arrList[k]->IsVisible() )
				continue;

			int x, y, wide, tall;
			arrList[k]->GetPos( x, y );
			arrList[k]->GetSize( wide, tall );

			if ( iPosX >= x && iPosX <= x + wide &&
				iPosY >= y && iPosY <= y + tall )
			{
				ScrollBlogText( ( js > 0 ) ? 1 : -1 );
				return;
			}
		}
	}
}

void BlogPost::OnMousePressed( vgui::MouseCode code )
{
	if ( code == MOUSE_LEFT )
	{
		DetectScrollArrowMousePressed();
		m_flHoldingScrollArrowTime = Plat_FloatTime();
	}

	BaseClass::OnMousePressed( code );
}

void BlogPost::OnMouseReleased( vgui::MouseCode code )
{
	m_flHoldingScrollArrowTime = 0;
	BaseClass::OnMouseReleased( code );
}

void BlogPost::OnMouseWheeled( int delta )
{
	if ( delta )
		ScrollBlogText( ( delta > 0 ) ? -1 : 1 );

	BaseClass::OnMouseWheeled( delta );
}

void BlogPost::UploadBlogPostViewVersion()
{
	if ( m_uiBlogVersion <= s_nBlogPostViewUploadVersion )
		return;

	if ( !g_pBlogPostViewUploadController )
	{
		s_nBlogPostViewUploadVersion = m_uiBlogVersion;

		KeyValues *kv = new KeyValues( "vote" );

		kv->SetUint64( "titleid", g_pMatchFramework->GetMatchTitle()->GetTitleID() );
		kv->SetInt( "version", ui_blogpost_upload_version.GetInt() );
		kv->SetUint64( "dlcmask", GetDlcInstalledMask() );
		kv->SetInt( "blogversion", m_uiBlogVersion );

		IPlayerLocal *pPlayer = g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetLocalPlayer( XBX_GetPrimaryUserId() );
		kv->SetUint64( "xuid", pPlayer->GetXUID() );

		kv->SetUint64( "*mac", 0 );

		// Make vote upload controller own the cmd batch and release it when done
		CreateBlogPostVoteUploadController( g_pBlogPostViewUploadController, kv );
	}
}
