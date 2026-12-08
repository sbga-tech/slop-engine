//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "vfooterpanel.h"
#include "vgui/ipanel.h"
#include "vgui_controls/imagepanel.h"
#include "vgui_controls/controls.h"
#include "vgui/isurface.h"
#include "vgui/ilocalize.h"
#include "vgui_controls/progressbar.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace L4D360UI;

// the xbox shrinks its footer when there is not help text
#define MINIMAL_FOOTER_SCALE	0.75f

buttonLayout_t g_ButtonLayouts[FF_MAX] =
{
	{ 0,0,0,	0,0,0,		0,0,0,		0,0,0,		0,0,0,	0 },											// FF_NONE
	{ 0,100,50,	0,0,0,		1,240,50,	0,0,0,		0,0,0,	FB_ABUTTON|FB_XBUTTON },						// FF_MAINMENU
	{ 0,100,50,	0,225,50,	0,0,0,		0,0,0,		0,0,0,	FB_ABUTTON|FB_BBUTTON },						// FF_MAINMENU_FLYOUT,
	{ 0,100,50,	0,225,50,	0,0,0,		0,0,0,		0,0,0,	FB_ABUTTON|FB_BBUTTON },						// FF_CONTROLLER,
	{ 0,100,50,	0,225,50,	0,0,0,		0,0,0,		0,0,0,	FB_ABUTTON|FB_BBUTTON },						// FF_AB_ONLY
	{ 0,100,50,	0,225,50,	1,240,50,	0,0,0,		0,0,0,	FB_ABUTTON|FB_BBUTTON|FB_XBUTTON },				// FF_ABX_ONLY
	{ 0,100,50,	0,225,50,	0,0,0,		1,240,50,	0,0,0,	FB_ABUTTON|FB_BBUTTON|FB_YBUTTON },				// FF_ABY_ONLY
	{ 0,225,50,	0,100,50,	0,0,0,		1,240,50,	0,0,0,	FB_ABUTTON|FB_BBUTTON|FB_YBUTTON },				// FF_A_GAMERCARD_BY
	{ 0,225,50,	0,100,50,	1,240,50,	0,0,0,		0,0,0,	FB_ABUTTON|FB_BBUTTON|FB_XBUTTON },				// FF_A_GAMERCARD_BX
	{ 0,225,50,	0,100,50,	1,240,38,	1,240,58,	0,0,0,	FB_ABUTTON|FB_BBUTTON|FB_XBUTTON|FB_YBUTTON },	// FF_A_GAMERCARD_BY__X_HIGH
	{ 0,0,0,	0,100,50,	0,0,0,		0,0,0,		0,0,0,	FB_BBUTTON },									// FF_B_ONLY
	{ 0,100,60,	0,0,0,		0,0,0,		1,240,60,	0,0,0,	FB_ABUTTON|FB_YBUTTON },						// FF_CONTROLLER_STICKS,
	{ 0,0,0,	0,100,50,	0,0,0,		0,225,50,	0,0,0,	FB_BBUTTON|FB_YBUTTON },						// FF_ACHIEVEMENTS,
	{ 0,0,0,	0,0,0,		0,0,0,		0,0,0,		0,0,0,	0 },											// FF_CUSTOM1,
	{ 0,0,0,	0,0,0,		0,0,0,		0,0,0,		0,0,0,	0 },											// FF_CUSTOM2,
	{ 0,0,0,	0,0,0,		0,0,0,		0,0,0,		0,0,0,	0 },											// FF_CUSTOM3,
};

CL4DFooterPanel::CL4DFooterPanel( vgui::Panel *parent, const char *panelName ) :
BaseClass( parent, panelName, false, false, false, false )
{
	vgui::ipanel()->SetTopmostPopup( GetVPanel(), true );

	SetProportional( true );
	SetTitle( "", false );

	SetUpperGarnishEnabled( false );

	memset( m_AButtonText, 0, sizeof( m_AButtonText ) );
	memset( m_BButtonText, 0, sizeof( m_BButtonText ) );
	memset( m_XButtonText, 0, sizeof( m_XButtonText ) );
	memset( m_YButtonText, 0, sizeof( m_YButtonText ) );
	memset( m_DPadButtonText, 0, sizeof( m_DPadButtonText ) );
	memset( m_HelpText, 0, sizeof( m_HelpText ) );
	memset( m_szconverted, 0, sizeof( m_szconverted ) );

	m_Format = FF_NONE;
	m_Buttons = 0;

	m_hHelpTextFont = vgui::INVALID_FONT;
	m_hButtonFont = vgui::INVALID_FONT;
	m_hButtonTextFont = vgui::INVALID_FONT;

	m_bInitialized = false;

	m_fFadeHelpTextStart = 0.0f;
}

CL4DFooterPanel::~CL4DFooterPanel()
{
}

void CL4DFooterPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetPaintBackgroundEnabled( true );
	SetBgColor( Color ( 0, 0, 0, 200 ) );

	m_hHelpTextFont = pScheme->GetFont( "DefaultMedium", true );	
	m_hButtonTextFont = pScheme->GetFont( "DefaultBold", true );
	m_hButtonFont = pScheme->GetFont( "GameUIButtonsTiny", true );

	m_bInitialized = true;
}

void CL4DFooterPanel::UpdateHelp()
{
	if ( !m_bInitialized )
	{
		return;
	}

	if ( m_hHelpTextFont == vgui::INVALID_FONT )
	{
		// Fonts aren't initialized yet!
		DevWarning( "UI Footer: Help fonts not initialized!\n" );
		return;
	}

	vgui::Label *pLblHelpText = dynamic_cast< vgui::Label* >( FindChildByName( "LblHelpText" ) );
	if ( pLblHelpText )
	{
		// Use the text from last frame
		pLblHelpText->SetText( m_szconverted );

		// Get the centered text position for the next frame
		wchar_t *pUnicodeString = g_pVGuiLocalize->Find( m_HelpText );
		if ( pUnicodeString )
		{
			Q_wcsncpy( m_szconverted, pUnicodeString, sizeof( m_szconverted ) );
		}
		else
		{
			g_pVGuiLocalize->ConvertANSIToUnicode( m_HelpText, m_szconverted, sizeof( m_szconverted ) );
		}

		int textWide, textTall;
		vgui::surface()->GetTextSize( m_hHelpTextFont, m_szconverted, textWide, textTall );

		int wide, tall;
		GetSize( wide, tall );

		int iPanelWide = pLblHelpText->GetWide();

		// Center about either the wrapping width or the string width (whichever is smaller)
		int helpX, helpY;
		pLblHelpText->GetPos( helpX, helpY );
		
		if ( IsX360() )
		{
			helpY = vgui::scheme()->GetProportionalScaledValue( 25 );
		}

		pLblHelpText->SetPos( ( wide - MIN( iPanelWide, textWide ) )/2, helpY );

		int iAlpha = 255;

		if ( m_fFadeHelpTextStart != 0.0f )
		{
			iAlpha = MAX( static_cast<int>( 255.0f - ( Plat_FloatTime() - m_fFadeHelpTextStart ) * 255.0f ), 0 );
		}

		pLblHelpText->SetAlpha( iAlpha );
	}
}

void CL4DFooterPanel::DrawButtonAndText( int iAlignment, int x, int y, const char *pButton, const wchar_t *pwText )
{
	if ( !m_bInitialized )
	{
		return;
	}

	if ( m_hButtonFont == vgui::INVALID_FONT || m_hButtonTextFont == vgui::INVALID_FONT )
	{
		// Fonts aren't initialized yet!
		DevWarning( "UI Footer: Button fonts not initialized!\n" );
		return;
	}

	int buttonLen;
	wchar_t szButtonConverted[32];
	wchar_t *pButtonString = g_pVGuiLocalize->Find( pButton );
	if ( !pButtonString )
	{
		buttonLen = g_pVGuiLocalize->ConvertANSIToUnicode( pButton, szButtonConverted, sizeof( szButtonConverted ) );
		pButtonString = szButtonConverted;
	}
	else
	{
		buttonLen = V_wcslen( pButtonString );
	}

	int screenWide, screenTall;
	vgui::surface()->GetScreenSize( screenWide, screenTall );

	x = vgui::scheme()->GetProportionalScaledValue( x );
	y = vgui::scheme()->GetProportionalScaledValue( y );

	bool bCanFixOutOfTitleSafe = false;
	switch ( iAlignment )
	{
	case 1:	// right alignment
		x = screenWide - x;
		bCanFixOutOfTitleSafe = true;
		break;

	case 2: // center-left alignment
		x = screenWide/2 - x;
		break;

	case 3: // center-right alignment
		x = screenWide/2 + x;
		bCanFixOutOfTitleSafe = true;
		break;
	}

	int buttonWide, buttonTall;
	vgui::surface()->GetTextSize( m_hButtonFont, pButtonString, buttonWide, buttonTall );

	wchar_t const *pLabelString = pwText;
	int labelLen = V_wcslen( pLabelString );

	int textWide, textTall;
	vgui::surface()->GetTextSize( m_hButtonTextFont, pLabelString, textWide, textTall );

	int iTitleSafeRightEdge = screenWide * 0.95;
	if ( bCanFixOutOfTitleSafe && ( x + textWide ) > iTitleSafeRightEdge )
	{
		// This will go out of title safe, move to the left
		x = iTitleSafeRightEdge - textWide;
	}

	vgui::surface()->DrawSetTextFont( m_hButtonFont );
	vgui::surface()->DrawSetTextPos( x - buttonWide - 5, y - (buttonTall/2) );
	vgui::surface()->DrawSetTextColor( 255, 255, 255, 255 );
	vgui::surface()->DrawPrintText( pButtonString, buttonLen );

	vgui::surface()->DrawSetTextFont( m_hButtonTextFont );
	vgui::surface()->DrawSetTextPos( x, y - (textTall/2) );
	vgui::surface()->DrawPrintText( pLabelString, labelLen );
}


bool CL4DFooterPanel::HasContent( void )
{
	vgui::Label *pLblHelpText = dynamic_cast< vgui::Label* >( FindChildByName( "LblHelpText" ) );
	bool bHasVisibleHelp = pLblHelpText && pLblHelpText->IsVisible();

	if ( bHasVisibleHelp )
		return true;

	if ( IsX360() )
	{
		if ( m_Buttons )
			return true;
	}

	if ( IsPC() )
	{
		vgui::Panel *pCloudLabel = FindChildByName( "UsesCloudLabel" );
		if ( pCloudLabel && pCloudLabel->IsVisible() )
		{
			return true;
		}
	}

	return false;
}

void CL4DFooterPanel::PaintBackground()
{	
	if ( !HasContent() )
		return;

	int x, y, wide, tall;
	GetBounds( x, y, wide, tall );

	y = 0;

	if ( IsX360() )
	{
		vgui::Label *pLblHelpText = dynamic_cast< vgui::Label* >( FindChildByName( "LblHelpText" ) );
		bool bHasVisibleHelp = pLblHelpText && pLblHelpText->IsVisible();

		if ( !bHasVisibleHelp )
		{
			// shrink and move the footer down
			y = tall * ( 1.0f - MINIMAL_FOOTER_SCALE );
			tall = tall * MINIMAL_FOOTER_SCALE;
		}
	}

	DrawSmearBackground( 0, y, wide, tall, true );

	if ( IsX360() )
	{
		buttonLayout_t *pLayout = &g_ButtonLayouts[m_Format];

		int yOffset = IsX360() ? 8 : 0;

		if ( m_Buttons & FB_ABUTTON )
		{
			DrawButtonAndText( pLayout->A_rAlign, pLayout->A_x, pLayout->A_y + yOffset, "#GameUI_Icons_A_3DButton", m_AButtonText );
		}
		if ( m_Buttons & FB_BBUTTON )
		{
			DrawButtonAndText( pLayout->B_rAlign, pLayout->B_x, pLayout->B_y + yOffset, "#GameUI_Icons_B_3DButton", m_BButtonText );
		}
		if ( m_Buttons & FB_XBUTTON )
		{
			DrawButtonAndText( pLayout->X_rAlign, pLayout->X_x, pLayout->X_y + yOffset, "#GameUI_Icons_X_3DButton", m_XButtonText );
		}
		if ( m_Buttons & FB_YBUTTON )
		{
			DrawButtonAndText( pLayout->Y_rAlign, pLayout->Y_x, pLayout->Y_y + yOffset, "#GameUI_Icons_Y_3DButton", m_YButtonText );
		}
		if ( m_Buttons & FB_DPAD )
		{
			DrawButtonAndText( pLayout->DPad_rAlign, pLayout->DPad_x, pLayout->DPad_y + yOffset, "#GameUI_Icons_CENTER_DPAD", m_DPadButtonText );
		}
	}

	UpdateHelp();
}

void CL4DFooterPanel::GetPosition( int &x, int &y )
{
	int wide, tall;
	GetBounds( x, y, wide, tall );

	if ( IsPC() )
	{
		return;
	}

	vgui::Label *pLblHelpText = dynamic_cast< vgui::Label* >( FindChildByName( "LblHelpText" ) );
	bool bHasVisibleHelp = pLblHelpText && pLblHelpText->IsVisible();

	if ( !bHasVisibleHelp )
	{
		// shrink and move the footer down
		y += tall * ( 1.0f - MINIMAL_FOOTER_SCALE );
	}
}

void CL4DFooterPanel::SetButtons( CL4DFooterPanel::FooterButtons_t flags, FooterFormat_t format, bool bEnableHelp, buttonLayout_t const *pbCustomLayout )
{
	// this state must stay locked to the button layout as we lack a stack
	// the stupid ui code already constantly slams the button state to maintain it's view of the global footer
	SetHelpTextEnabled( bEnableHelp );

	if ( pbCustomLayout && format >= FF_CUSTOM_1 && format < FF_MAX )
	{
		g_ButtonLayouts[ format ] = *pbCustomLayout;
	}

	m_Format = format;

	// caller can only enable/disable what is allowed by the format
	m_Buttons = flags & g_ButtonLayouts[m_Format].buttons;	
}

void CL4DFooterPanel::SetShowCloud( bool bShow )
{
	if ( IsPC() )
	{
		SetControlVisible( "ImageCloud", bShow );
		SetControlVisible( "UsesCloudLabel", bShow );
	}
}

CL4DFooterPanel::FooterButtons_t CL4DFooterPanel::GetButtons()
{
	return m_Buttons;
}

FooterFormat_t CL4DFooterPanel::GetFormat()
{
	return m_Format;
}

bool CL4DFooterPanel::GetHelpTextEnabled()
{
	vgui::Label *pLblHelpText = dynamic_cast< vgui::Label* >( FindChildByName( "LblHelpText" ) );
	return ( pLblHelpText && pLblHelpText->IsVisible() );
}

void CL4DFooterPanel::SetButtonText( Button_t button, const char *pText )
{
	if ( !pText )
		pText = "";

	wchar_t *pButtonText = NULL;
	switch( button )
	{
	default:
	case FB_NONE:
		return;
	case FB_ABUTTON:
		pButtonText = m_AButtonText;
		break;
	case FB_BBUTTON:
		pButtonText = m_BButtonText;
		break;
	case FB_XBUTTON:
		pButtonText = m_XButtonText;
		break;
	case FB_YBUTTON:
		pButtonText = m_YButtonText;
		break;
	case FB_DPAD:
		pButtonText = m_DPadButtonText;
		break;
	}

	wchar_t *pLabelString = g_pVGuiLocalize->Find( pText );
	if ( !pLabelString )
	{
		g_pVGuiLocalize->ConvertANSIToUnicode( pText, pButtonText, FOOTERPANEL_TEXTLEN * sizeof( wchar_t ) );
	}
	else
	{
		Q_wcsncpy( pButtonText, pLabelString, FOOTERPANEL_TEXTLEN * sizeof( wchar_t ) );
	}
}

void CL4DFooterPanel::SetButtonText( Button_t button, const wchar_t *pwText )
{
	if ( !pwText )
		pwText = L"";

	wchar_t *pButtonText = NULL;
	switch( button )
	{
	default:
	case FB_NONE:
		return;
	case FB_ABUTTON:
		pButtonText = m_AButtonText;
		break;
	case FB_BBUTTON:
		pButtonText = m_BButtonText;
		break;
	case FB_XBUTTON:
		pButtonText = m_XButtonText;
		break;
	case FB_YBUTTON:
		pButtonText = m_YButtonText;
		break;
	case FB_DPAD:
		pButtonText = m_DPadButtonText;
		break;
	}

	Q_wcsncpy( pButtonText, pwText, FOOTERPANEL_TEXTLEN * sizeof( wchar_t ) );
}

void CL4DFooterPanel::SetHelpTextEnabled( bool bEnabled )
{
	vgui::Label *pLblHelpText = dynamic_cast< vgui::Label* >( FindChildByName( "LblHelpText" ) );
	if ( pLblHelpText )
	{
		pLblHelpText->SetVisible( bEnabled );
	}
}

void CL4DFooterPanel::SetHelpText( const char *pText )
{
	if ( pText )
	{
		Q_strncpy( m_HelpText, pText, sizeof( m_HelpText ) );
		m_fFadeHelpTextStart = 0.0f;
	}
}

void CL4DFooterPanel::FadeHelpText( void )
{
	m_fFadeHelpTextStart = Plat_FloatTime();
}

// 
// Workshop download panel
//

CL4DWorkshopDownPanel::CL4DWorkshopDownPanel( vgui::Panel *parent, const char *panelName ) :
BaseClass( parent, panelName, false, false, false, false )
{
	vgui::ipanel()->SetTopmostPopup( GetVPanel(), true );

	SetProportional( true );
	SetTitle( "", false );

	SetUpperGarnishEnabled( false );
	
	m_pProgressBar = new vgui::ContinuousProgressBar( this, "DownloadProgress" );
	m_pProgressBar->SetProgress( 0.0f );

	m_pDownloadProgress = NULL;
	m_pDownloadFileTitle = NULL;

	SetPaintBackgroundEnabled( true );
	SetBgColor( Color ( 0, 0, 0, 64 ) );
	SetMouseInputEnabled( false );
}

CL4DWorkshopDownPanel::~CL4DWorkshopDownPanel()
{
}

void CL4DWorkshopDownPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	// Setup our labels
	m_pDownloadProgress = dynamic_cast<vgui::Label *>(FindChildByName("DownloadLabel"));
	m_pDownloadFileTitle = dynamic_cast<vgui::Label *>(FindChildByName("DownloadFileLabel"));
}

void CL4DWorkshopDownPanel::PaintBackground()
{	
	// If we're in a normal menu (excluding pop-ups like messages, we need to move around depending on which menu item is showing)
	bool bPopupShowing = ( CL4DBasePanel::GetSingleton().GetActiveWindowPriority() > WPRI_NORMAL );
	if ( !bPopupShowing )
	{
		int x, y, wide, tall;
		GetBounds( x, y, wide, tall );

		int screenWide, screenTall;
		vgui::surface()->GetScreenSize( screenWide, screenTall );

		int border = vgui::scheme()->GetProportionalScaledValue( 21 );

		// If we're at the main menu, we need to scoot over
		if ( CL4DBasePanel::GetSingleton().GetActiveWindowType() != WT_MAINMENU )
		{
			// Float at the bottom right
			x = ( screenWide ) - ( wide + border );
		}
		else
		{
			// Float at the center
			x = ( screenWide / 2 ) - ( wide / 2 );
		}

		// Always be aligned at the bottom edge
		y = screenTall - ( tall + border );
		SetPos( x, y );		
	}

	// Draw our special background image
	int x, y, wide, tall;
	GetBounds( x, y, wide, tall );
	DrawSmearBackground( 0, 0, wide, tall );
}

void CL4DWorkshopDownPanel::Update()
{
#if !defined( NO_STEAM )
	// Update our progress bar
	bool bDownloading = ( CL4DBasePanel::GetSingleton().AddOnsLoaded() == false );
	if ( bDownloading )
	{
		int numDownloads = 0;
		int numTotalDownloads = 0;
		float flPercentage = 0.0f;
		const PublishedFileInfo_t *pFileInfo = NULL;
		if ( !CL4DBasePanel::GetSingleton().GetAddOnDownloadProgress( &numDownloads, &numTotalDownloads, &flPercentage, &pFileInfo ) )
		{
			SetVisible( false );
			return;
		}

		m_pProgressBar->SetProgress( flPercentage );

		if ( m_pDownloadProgress != NULL )
		{
			wchar title[128];
			wchar_t wzDownloadCount[16];
			_snwprintf( wzDownloadCount, ARRAYSIZE( wzDownloadCount ), L"%i", (numTotalDownloads-(numDownloads-1)) );
			
			wchar_t wzTotalDownloadCount[16];
			_snwprintf( wzTotalDownloadCount, ARRAYSIZE( wzTotalDownloadCount ), L"%i", numTotalDownloads );
			
			g_pVGuiLocalize->ConstructString( title, sizeof(title), g_pVGuiLocalize->Find("#L4D_progress_workshop_download"), 2, wzDownloadCount, wzTotalDownloadCount );			
			m_pDownloadProgress->SetText( title );
		}
		
		if ( m_pDownloadFileTitle != NULL )
		{
			wchar title[512];
			g_pVGuiLocalize->ConvertANSIToUnicode( pFileInfo->m_rgchTitle, title, sizeof(title) );
			m_pDownloadFileTitle->SetText( title );
		}
	}

	SetVisible( bDownloading );
#else
	SetVisible( false );
#endif
}
