//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//-----------------------------------------------------------------------------========//

#include "vscriptedmodes.h"
#include "vgenericpanellist.h"
#include "keyvalues.h"
#include "vfooterpanel.h"
#include "vhybridbutton.h"
#include "vdropdownmenu.h"
#include "engineinterface.h"
#include "filesystem.h"
#include "fmtstr.h"
#include "vgui/isurface.h"
#include "vgui/iborder.h"
#include "vgui_controls/label.h"
#include "vgui_controls/button.h"
#include "vgui_controls/divider.h"
#include "vgui_controls/checkbutton.h"
#include "vgui_controls/imagepanel.h"
#include "vgui_controls/progressbar.h"
#include "vgui_controls/label.h"
#include "vgui_controls/textimage.h"
#include "utlbuffer.h"

#if !defined( NO_STEAM )

#include "iworkshop.h"

// Workshop interface
extern IWorkshop *workshop;

#endif // !NO_STEAM

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;

KeyValues *g_pPreloadedScriptedModeListItemLayout = NULL;

extern void GetPrimaryModDirectory( char *pcModPath, int nSize );
extern Addons::ConversionErrorType ImgUtl_ReadJPEGAsRGBA( CUtlBuffer &srcBuf, CUtlBuffer &dstBuf, int &width, int &height );
extern bool ViewAddOnInWorkshop( PublishedFileId_t nFileID );

#define ADDONS_DIRNAME "addons"

//-----------------------------------------------------------------------------
static ConVar ui_modes_filter_players( "ui_modes_filter_players", "", FCVAR_ARCHIVE, "Filter type for number of players on the mode select display" );
static ConVar ui_modes_filter_modetype( "ui_modes_filter_modetype", "", FCVAR_ARCHIVE, "Filter type for type on the mode select display" );

//-----------------------------------------------------------------------------
ScriptedModeListItem::ScriptedModeListItem(Panel *parent, const char *panelName):
BaseClass(parent, panelName)
{
	SetProportional( true );

	m_LblName = new Label( this, "LblName", "" );
	m_LblName->DisableMouseInputForThisPanel( true );

	memset( m_szModeName, 0, sizeof( m_szModeName ) );
	memset( m_wszDisplayName, 0, sizeof( m_wszDisplayName ) );

	m_numMissions = 0;
	m_modeInfoIndex = -1;
	m_bCurrentlySelected = false;
}

//-----------------------------------------------------------------------------
void ScriptedModeListItem::SetDisplayName( const wchar_t *wszDisplayName )
{
	V_wcsncpy( m_wszDisplayName, wszDisplayName, sizeof( m_wszDisplayName ) );
	m_LblName->SetText( wszDisplayName );
}

//-----------------------------------------------------------------------------
wchar_t const *ScriptedModeListItem::GetDisplayName() const
{
	return m_wszDisplayName;
}

//-----------------------------------------------------------------------------
void ScriptedModeListItem::SetModeName( char const *szModeName )
{
	Q_strncpy( m_szModeName, szModeName, ARRAYSIZE( m_szModeName ) - 1 );
}

//-----------------------------------------------------------------------------
char const *ScriptedModeListItem::GetModeName() const
{
	return m_szModeName;
}

//-----------------------------------------------------------------------------
void ScriptedModeListItem::SetNumMissions( const int numMissions )
{
	m_numMissions = numMissions;

	if ( m_numMissions == 0 )
	{
		if ( m_LblName )
		{
			m_LblName->SetFgColor( m_fgColorDisabled );
		}
	}
}

//-----------------------------------------------------------------------------
int ScriptedModeListItem::GetNumMissions( void ) const
{
	return m_numMissions;
}

//-----------------------------------------------------------------------------
void ScriptedModeListItem::SetModeInfoIndex( const int idx )
{
	m_modeInfoIndex = idx;
}

//-----------------------------------------------------------------------------
int ScriptedModeListItem::GetModeInfoIndex( void ) const
{
	return m_modeInfoIndex;
}

//-----------------------------------------------------------------------------
void ScriptedModeListItem::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	if ( !g_pPreloadedScriptedModeListItemLayout )
	{
		const char *pszResource = "Resource/UI/L4D360UI/ScriptedModeListItem.res";
		g_pPreloadedScriptedModeListItemLayout = new KeyValues( pszResource );
		g_pPreloadedScriptedModeListItemLayout->LoadFromFile( g_pFullFileSystem, pszResource );
	}

	LoadControlSettings( "", NULL, g_pPreloadedScriptedModeListItemLayout );

	m_fgColorDisabled = pScheme->GetColor( "Label.DisabledFgColor2", Color( 0, 0, 0, 255 ) );

	SetBgColor( pScheme->GetColor( "Button.BgColor", Color( 64, 64, 64, 255 ) ) );

	m_hTextFont = pScheme->GetFont( "DefaultLarge", true );
}

//-----------------------------------------------------------------------------
void ScriptedModeListItem::OnMousePressed( vgui::MouseCode code )
{
	if ( MOUSE_LEFT == code )
	{
		GenericPanelList *pGenericList = dynamic_cast<GenericPanelList*>( GetParent() );

		unsigned short nindex;
		if ( pGenericList && pGenericList->GetPanelItemIndex( this, nindex ) )
		{
			pGenericList->SelectPanelItem( nindex, GenericPanelList::SD_DOWN );
		}
	}

	BaseClass::OnMousePressed( code );
}

//-----------------------------------------------------------------------------
void ScriptedModeListItem::OnMessage(const KeyValues *params, vgui::VPANEL ifromPanel)
{
	BaseClass::OnMessage( params, ifromPanel );

	if ( !V_strcmp( params->GetName(), "PanelSelected" ) ) 
	{
		m_bCurrentlySelected = true;
	}
	if ( !V_strcmp( params->GetName(), "PanelUnSelected" ) ) 
	{
		m_bCurrentlySelected = false;
	}
}

//-----------------------------------------------------------------------------
void ScriptedModeListItem::Paint( )
{
	BaseClass::Paint();

	// Draw the graded outline for the selected item only
	if ( m_bCurrentlySelected )
	{
		int nPanelWide, nPanelTall;
		GetSize( nPanelWide, nPanelTall );

		surface()->DrawSetColor( Color( 240, 0, 0, 255 ) );

		// Top lines
		surface()->DrawFilledRectFade( 0, 0, 0.5f * nPanelWide, 2, 0, 255, true );
		surface()->DrawFilledRectFade( 0.5f * nPanelWide, 0, nPanelWide, 2, 255, 0, true );

		// Bottom lines
		surface()->DrawFilledRectFade( 0, nPanelTall-2, 0.5f * nPanelWide, nPanelTall, 0, 255, true );
		surface()->DrawFilledRectFade( 0.5f * nPanelWide, nPanelTall-2, nPanelWide, nPanelTall, 255, 0, true );

		// Text Blotch
		int nTextWide, nTextTall, nNameX, nNameY, nNameWide, nNameTall;
		wchar_t wsScriptedModeName[120];

		m_LblName->GetPos( nNameX, nNameY );
		m_LblName->GetSize( nNameWide, nNameTall );
		m_LblName->GetText( wsScriptedModeName, sizeof( wsScriptedModeName ) );
		surface()->GetTextSize( m_hTextFont, wsScriptedModeName, nTextWide, nTextTall );
		int nBlotchWide = nTextWide + vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 75 );

		surface()->DrawFilledRectFade( 0, 2, 0.50f * nBlotchWide, nPanelTall-2, 0, 50, true );
		surface()->DrawFilledRectFade( 0.50f * nBlotchWide, 2, nBlotchWide, nPanelTall-2, 50, 0, true );
	}
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
ScriptedModes::ScriptedModes( Panel *parent, const char *panelName ):
	BaseClass( parent, panelName, true, true, false )
{
	SetDeleteSelfOnClose(true);
	SetProportional( true );

	m_GplScriptedModes = new GenericPanelList( this, "GplScriptedModes", GenericPanelList::ISM_ELEVATOR );
	m_GplScriptedModes->SetScrollBarVisible( IsPC() );

	m_lblNoModes = NULL;
	m_lblName = NULL;
	m_lblAuthor = NULL;
	m_lblDescription = NULL;
	m_lblPlayers = NULL;
	m_lblMissions = NULL;
	m_btnSelect = NULL;
	m_ImgAddonIcon = NULL;

	m_drpFilterPlayers = NULL;
	m_drpFilterModeType = NULL;

	m_bSquarePreviewImage = false;
	m_pPreviewSpinner = NULL;
	m_hAsyncControl = NULL;
	m_nPreviewImageId = -1;
	m_nBrokenImageId = -1;
	m_flTransitionStartTime = 0.0f;

#if !defined( NO_STEAM )
	m_PendingPreviewImageID = 0;
#endif // !NO_STEAM
}

//-----------------------------------------------------------------------------
ScriptedModes::~ScriptedModes()
{
	ClearPreviewImage();

	if ( m_hAsyncControl )
	{
		g_pFullFileSystem->AsyncFinish( m_hAsyncControl, true );
		g_pFullFileSystem->AsyncRelease( m_hAsyncControl );
		m_hAsyncControl = NULL;
	}
}

#if !defined ( NO_STEAM )

//-----------------------------------------------------------------------------
void ScriptedModes::GetPersonaNameForSteamID( wchar_t *pDest, size_t nDestSize, uint64 unSteamID )
{
	// Setup our author name
	CSteamID steamID( unSteamID, steamapicontext->SteamUtils()->GetConnectedUniverse(), k_EAccountTypeIndividual );
	g_pVGuiLocalize->ConvertANSIToUnicode( steamapicontext->SteamFriends()->GetFriendPersonaName( steamID ), pDest, nDestSize );
}

#endif // !NO_STEAM

//-----------------------------------------------------------------------------
static int __cdecl ModeSortFunc( vgui::Panel* const *a, vgui::Panel* const *b)
{
	ScriptedModeListItem *fA	= dynamic_cast< ScriptedModeListItem* >(*a);
	ScriptedModeListItem *fB	= dynamic_cast< ScriptedModeListItem* >(*b);

	int rankA = fA->GetNumMissions();
	int rankB = fB->GetNumMissions();

	if ( rankA != rankB )
	{
		return ( rankB < rankA ? -1 : 1 );
	}

	// then by mode
	return Q_stricmp( fA->GetModeName(), fB->GetModeName() );
}

//-----------------------------------------------------------------------------
void ScriptedModes::LoadModeInfo( KeyValues *pMode, ModeInfo &modeInfo )
{
	wchar_t szModeName[128];
	FormatGameModeString( szModeName, sizeof( szModeName ), "#L4D360UI_Mode_%s", pMode->GetName(), false, pMode->GetWString( "DisplayTitle", NULL ) );
	V_wcsncpy( modeInfo.szDisplayName, szModeName, sizeof( modeInfo.szDisplayName ) );

	modeInfo.szAuthor[0] = 0;
	modeInfo.szDescription[0] = 0;
	modeInfo.szImageName[0] = 0;

	modeInfo.nMissions = pMode->GetInt( "missions" );
	modeInfo.nPlayers = pMode->GetInt( "maxplayers" );
	modeInfo.bSingleChapter = pMode->GetBool( "singlechapter" );
#if !defined( NO_STEAM )
	modeInfo.nAuthorId = 0;
	modeInfo.nWorkshopId = pMode->GetUint64( "workshopid", 0 );

	const PublishedFileInfo_t *pInfo = workshop->GetPublishedFileInfoByID( modeInfo.nWorkshopId );
#endif

	// Shipped mutations have a localized description, otherwise use the description provided in the mode script
	const wchar_t *pDescription = pMode->GetWString( "Description", pMode->GetWString( "ShortDescription", g_pVGuiLocalize->Find( CFmtStr( "#L4D360UI_Mode_verbose_%s", pMode->GetName() ) ) ) );
	if ( pDescription )
	{
		V_wcsncpy( modeInfo.szDescription, pDescription, ARRAYSIZE( modeInfo.szDescription ) );
	}
#if !defined( NO_STEAM )
	else if ( pInfo )
	{
		// No description provided, use the one from the workshop
		g_pVGuiLocalize->ConvertANSIToUnicode( pInfo->m_rgchDescription, modeInfo.szDescription, ARRAYSIZE( modeInfo.szDescription ) );
	}
#endif
	// Use the image provided in the mode script
	const char *pImageName = pMode->GetString( "Image", NULL );
	if ( pImageName )
	{
		V_strncpy( modeInfo.szImageName, pImageName, sizeof( modeInfo.szImageName ) );
	}

	// Get the author name from the mode script
	const wchar_t *pAuthorName = pMode->GetWString( "Author", NULL );
	if ( pAuthorName )
	{
		V_wcsncpy( modeInfo.szAuthor, pAuthorName, ARRAYSIZE( modeInfo.szAuthor ) );
	}
#if !defined( NO_STEAM )
	else if ( pInfo )
	{
		// They didn't provide an author, use the one from the workshop
		GetPersonaNameForSteamID( modeInfo.szAuthor, ARRAYSIZE( modeInfo.szAuthor ), pInfo->m_ulSteamIDOwner );
	}
#endif
}

//-----------------------------------------------------------------------------
void ScriptedModes::PopulateModeListPanel( void )
{
	m_GplScriptedModes->RemoveAllPanelItems();

	int playerFilter = ui_modes_filter_players.GetInt();
	int typeFilter = CUIGameData::Get()->GetModeType( ui_modes_filter_modetype.GetString() ); //s_modeTypes->GetToken( ui_modes_filter_modetype.GetString() );

	FOR_EACH_VEC( m_modeInfoList, idx )
	{
		ModeInfo &info = m_modeInfoList[ idx ];

		// Check if this mode passes the current filter settings
		if ( playerFilter != 0 && info.nPlayers != playerFilter )
			continue;

		if ( typeFilter != CUIGameData::MODE_TYPE_ANY && info.nModeType != typeFilter )
			continue;

		// Passed the filters, add the mode to the panel list
		ScriptedModeListItem* panelItem = m_GplScriptedModes->AddPanelItem< ScriptedModeListItem >( "ScriptedModeListItem" );
		panelItem->SetParent( m_GplScriptedModes );
		panelItem->SetDisplayName( info.szDisplayName );
		panelItem->SetModeName( info.szModeName );
		panelItem->SetModeInfoIndex( idx );
		panelItem->SetNumMissions( info.nMissions );
	}

	// Did we find any modes that matched the filters?
	int panelCount = m_GplScriptedModes->GetPanelItemCount();
	if ( panelCount > 0 )
	{
		// Sort the list and focus on the first item
		m_GplScriptedModes->SortPanelItems( ModeSortFunc );
		m_GplScriptedModes->NavigateTo();
		m_GplScriptedModes->SelectPanelItem( 0, GenericPanelList::SD_DOWN );
	}

	UpdateElements();
}

//-----------------------------------------------------------------------------
void ScriptedModes::Activate()
{
	BaseClass::Activate();

	// Build a list of mutation modes
	KeyValues *pGameModes = g_pIMatchExtL4D->GetAllModes();
	if ( !pGameModes )
		return;

	for ( KeyValues *pMode = pGameModes->GetFirstTrueSubKey(); pMode; pMode = pMode->GetNextTrueSubKey() )
	{
		// Skip built-in modes
		if ( !pMode->GetBool( "mutation" ) )
			continue;

		// "team" modes are duplicates of competitive modes, just used by matchmaking
		if ( pMode->GetBool( "team" ) )
			continue;

		// Don't show this mutation in the list panel. For example, realism versus can be accessed from the main menu
		if ( pMode->GetBool( "hidden" ) )
			continue;

		// Cache off the mode info
		ModeInfo modeInfo;
		int modeInfoIdx = -1;

		LoadModeInfo( pMode, modeInfo );

		// Store the mode name and base type
		V_strncpy( modeInfo.szModeName, pMode->GetName(), sizeof( modeInfo.szModeName ) );
		modeInfo.nModeType = CUIGameData::Get()->GetModeType( pMode->GetString( "base" ) );;

		modeInfoIdx = m_modeInfoList.AddToTail( modeInfo );
	}
}


//-----------------------------------------------------------------------------
void ScriptedModes::UpdateElements()
{
	bool bWorkshopButtonVisible = false;
	bool bSelectButtonVisible = false;

	// Determine if what we clicked is a Workshop file, and if so, add a "Find on Workshop" button to the footer
	ScriptedModeListItem *pItem = (ScriptedModeListItem *) m_GplScriptedModes->GetSelectedPanelItem();
	if ( pItem )
	{
		int idx = pItem->GetModeInfoIndex();
		if ( m_modeInfoList.IsValidIndex( idx ) )
		{
#if !defined( NO_STEAM )
			bWorkshopButtonVisible = ( m_modeInfoList[ idx ].nWorkshopId != 0 );
#endif
		}
		bSelectButtonVisible = pItem->GetNumMissions() > 0;
	}

	// Now, act on the info
	SetControlVisible( "IconVisitWorkshop", bWorkshopButtonVisible );
	SetControlVisible( "BtnVisitWorkshop", bWorkshopButtonVisible );

	bool bModesFound = m_GplScriptedModes->GetPanelItemCount() > 0;
	if ( m_lblNoModes )
		m_lblNoModes->SetVisible( !bModesFound );

	if ( m_lblName )
		m_lblName->SetVisible( bModesFound );
	if ( m_lblAuthor )
		m_lblAuthor->SetVisible( bModesFound );
	if ( m_lblDescription )
		m_lblDescription->SetVisible( bModesFound );
	if ( m_lblPlayers )
		m_lblPlayers->SetVisible( bModesFound );
	if ( m_lblMissions )
		m_lblMissions->SetVisible( bModesFound );
	if ( m_ImgAddonIcon )
		m_ImgAddonIcon->SetVisible( bModesFound );

	if ( m_btnSelect )
		m_btnSelect->SetEnabled( bSelectButtonVisible && bModesFound );
}


//-----------------------------------------------------------------------------
void ScriptedModes::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetupAsDialogStyle();

	m_btnSelect = dynamic_cast< L4D360UI::L4D360HybridButton* >( FindChildByName( "BtnSelect" ) );
	m_ImgAddonIcon = dynamic_cast< vgui::ImagePanel* >( FindChildByName( "ImgAddonIcon" ) );
	m_lblAuthor = dynamic_cast< vgui::Label* >( FindChildByName( "LblAuthor" ) );
	m_lblDescription = dynamic_cast< vgui::Label* >( FindChildByName( "LblDescription" ) );
	m_lblName = dynamic_cast< vgui::Label* >( FindChildByName( "LblName" ) );
	m_lblPlayers = dynamic_cast< vgui::Label* >( FindChildByName( "LblPlayers" ) );
	m_lblMissions = dynamic_cast< vgui::Label* >( FindChildByName( "LblMissions" ) );
	m_lblNoModes = dynamic_cast< vgui::Label* >( FindChildByName( "lblNoModes" ) );

	m_drpFilterPlayers = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpFilterPlayers" ) );
	m_drpFilterModeType = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpFilterModeType" ) );

	if ( m_drpFilterPlayers )
	{
		m_drpFilterPlayers->SetCurrentSelection( CFmtStr( "filter_players_%s", ui_modes_filter_players.GetString() ) );
	}

	if ( m_drpFilterModeType )
	{
		m_drpFilterModeType->SetCurrentSelection( CFmtStr( "filter_modetype_%s", ui_modes_filter_modetype.GetString() ) );
	}

	// Fill out the list panel
	PopulateModeListPanel();

	// Setup our preview spinner reference
	m_pPreviewSpinner = dynamic_cast< vgui::ImagePanel * >( FindChildByName( "ImgAddonIconSpinner" ) );

	// FIXME: Need a real stand-in image here if we fail
	m_nBrokenImageId = vgui::surface()->DrawGetTextureId( "vgui/menu_mode_campaign" );
}

//-----------------------------------------------------------------------------
void ScriptedModes::PaintBackground()
{
	BaseClass::DrawDialogBackground( "#L4D360UI_My_MutationModes", NULL, "#L4D360UI_My_MutationModes_Desc", NULL );

	// We need to draw our preview image with transition states in mind
	DrawPreviewImage();
}

//-----------------------------------------------------------------------------
void ScriptedModes::Select()
{
	ScriptedModeListItem *pSelectedItem = static_cast< ScriptedModeListItem * >( m_GplScriptedModes->GetSelectedPanelItem() );
	if ( !pSelectedItem )
		return;

	KeyValues *pAllMissions = g_pIMatchExtL4D->GetAllMissions();
	if ( !pAllMissions )
		return;

	CL4DFrame *pFrame = GetNavBack();
	if ( !pFrame )
		return;

	KeyValues *pEvent = new KeyValues( "OnMutationModeSelected" );
	pEvent->SetString( "campaign", pSelectedItem->GetModeName() );
	PostMessage( pFrame, pEvent );
}

//-----------------------------------------------------------------------------
void ScriptedModes::OnCommand(const char *command)
{
	if( V_strcmp( command, "Select" ) == 0 )
	{
		Select();

		// Act as though 360 back button was pressed
		OnKeyCodePressed( KEY_XBUTTON_B );
	}
	if( V_strcmp( command, "Back" ) == 0 )
	{
		// Act as though 360 back button was pressed
		OnKeyCodePressed( KEY_XBUTTON_B );
	}
#if !defined ( NO_STEAM )
	else if ( V_strcmp( command, "VisitWorkshop" ) == 0 )
	{
		// Go to the Workshop
		const ModeInfo *pAddonInfo = GetCurrentlySelectedAddonInfo();
		if ( pAddonInfo != NULL )
		{
			ViewAddOnInWorkshop( pAddonInfo->nWorkshopId );
		}
	}
#endif // !NO_STEAM
	else if ( char const *filterPlayers = StringAfterPrefix( command, "filter_players_" ) )
	{
		// Populate the list panel with mutations that match the player count
		ui_modes_filter_players.SetValue( filterPlayers );
		PopulateModeListPanel();
	}
	else if ( char const *filterType = StringAfterPrefix( command, "filter_modetype_" ) )
	{
		// Populate the list panel with mutations that match the player count
		ui_modes_filter_modetype.SetValue( filterType );
		PopulateModeListPanel();
	}
	else
	{
		BaseClass::OnCommand( command );
	}	
}

//-----------------------------------------------------------------------------
// Purpose: Pop up the overlay showing the requested community map page
//-----------------------------------------------------------------------------
const ScriptedModes::ModeInfo *ScriptedModes::GetCurrentlySelectedAddonInfo( void ) const
{
	ScriptedModeListItem *pPanel = assert_cast< ScriptedModeListItem* >( m_GplScriptedModes->GetSelectedPanelItem() );
	if ( pPanel != NULL )
	{
		int idx = pPanel->GetModeInfoIndex();
		if ( m_modeInfoList.IsValidIndex( idx ) )
		{
			return (const ModeInfo *)(&m_modeInfoList[ idx ]);
		}
	}

	return NULL;
}

//-----------------------------------------------------------------------------
void ScriptedModes::GetAddonImage( const char *pcAddonDir, const char *pcImageFilename, char *pcImagePath, int nImagePathSize, bool bIsVPK )
{
	if ( bIsVPK )
	{
		// Give us the full path (VPK included). This will scope our file read to the VPK in question.
		char modPath[MAX_PATH];
		GetPrimaryModDirectory( modPath, MAX_PATH );
		V_snprintf( pcImagePath, nImagePathSize, "%s%s%c%s%c%s", modPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, pcAddonDir, CORRECT_PATH_SEPARATOR, pcImageFilename );
	}
	else
	{
		// Just take our position on disk
		V_snprintf( pcImagePath, nImagePathSize, "%s%c%s%c%s", ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, pcAddonDir, CORRECT_PATH_SEPARATOR, pcImageFilename );
	}
}

//-----------------------------------------------------------------------------
void ScriptedModes::OnMessage(const KeyValues *params, vgui::VPANEL ifromPanel)
{
	BaseClass::OnMessage( params, ifromPanel );
	
	if ( Q_strcmp( params->GetName(), "OnItemSelected" ) == 0 ) 
	{
		// Set the details for the item
		SetDetailsUIForSelectedAddon();

#if !defined( NO_STEAM )
		UpdateElements();
#endif // !NO_STEAM
	}
}

//-----------------------------------------------------------------------------
void FormatNumericalLabelText( vgui::Label *pLabel, const wchar_t *pFormat, const int number )
{
	if ( pFormat )
	{
		wchar_t numString[16] = L"";
		wchar_t finalString[MAX_PATH] = L"";
		V_snwprintf( numString, 16, L"%d", number );

		g_pVGuiLocalize->ConstructString( finalString, sizeof( finalString ), pFormat, 1, numString );
		pLabel->SetText( finalString );
	}	
}

//-----------------------------------------------------------------------------
void ScriptedModes::SetDetailsUIForSelectedAddon( void )
{
	const ModeInfo *pAddonInfo = GetCurrentlySelectedAddonInfo();
	if ( !pAddonInfo )
		return;

	// With custom res files, anything could be missing
	if ( !m_lblName || !m_lblDescription || !m_lblAuthor || !m_lblPlayers || !m_lblMissions )
		return;

	// Basic info for the selected mode
	m_lblName->SetText( pAddonInfo->szDisplayName );
	m_lblDescription->SetText( pAddonInfo->szDescription );

	wchar_t wsAuthorLabel[130] = {0};
	if ( pAddonInfo->szAuthor[0] )
	{
		V_wcsncpy( wsAuthorLabel, g_pVGuiLocalize->Find( "#L4D360UI_Addon_By" ), sizeof( wsAuthorLabel ) );
		wcsncat( wsAuthorLabel, pAddonInfo->szAuthor, sizeof( wsAuthorLabel ) );
	}
	m_lblAuthor->SetText( wsAuthorLabel );

	// Display the number of missions (or chapters)
	wchar_t *pOneMissionFormat, *pNumMissionsFormat;
	if ( pAddonInfo->bSingleChapter )
	{
		pOneMissionFormat = g_pVGuiLocalize->Find( "#L4D360UI_AddonMode_OneMap" );
		pNumMissionsFormat = g_pVGuiLocalize->Find( "#L4D360UI_AddonMode_NumMaps" );
	}
	else
	{
		pOneMissionFormat = g_pVGuiLocalize->Find( "#L4D360UI_AddonMode_OneMission" );
		pNumMissionsFormat = g_pVGuiLocalize->Find( "#L4D360UI_AddonMode_NumMissions" );
	}

	const int numMissions = pAddonInfo->nMissions;
	const wchar_t *pMissionFormat = ( numMissions == 1 ) ? pOneMissionFormat : pNumMissionsFormat;
	FormatNumericalLabelText( m_lblMissions, pMissionFormat, numMissions );

	// Display the number of players
	const char *pLocalizedString = NULL;
	const int numPlayers = pAddonInfo->nPlayers;
	switch( numPlayers )
	{
	case 1:
		pLocalizedString = "#L4D360UI_AddonMode_OnePlayer";
		break;
	case 4:
		pLocalizedString = "#L4D360UI_AddonMode_FourPlayers";
		break;
	case 8:
		pLocalizedString = "#L4D360UI_AddonMode_EightPlayers";
		break;
	default:
		FormatNumericalLabelText( m_lblPlayers, g_pVGuiLocalize->Find( "#L4D360UI_AddonMode_NumPlayers" ), numPlayers );
		break;
	}

	if ( pLocalizedString )
	{
		m_lblPlayers->SetText( pLocalizedString );
	}
#if !defined ( NO_STEAM )
	// If we were waiting for something else, forget about it
	m_PendingPreviewImageID = 0;

	// At this point, we need to load the jpeg off the disk (or wait for it to download)
	if ( pAddonInfo->nWorkshopId == 0 || pAddonInfo->szImageName[0] )
	{
		// It's already on disk, just load it
		StartAsyncPreviewImageLoad( pAddonInfo->szImageName );	
	}
	else
	{
		// We potentially need to wait for this resource to be downloaded on disk, so start that process
		StartAsyncWorkshopPreviewImageLoad( pAddonInfo->nWorkshopId );
	}
#endif
}

//
void ScriptedModes::OnThink()
{
	BaseClass::OnThink();

	// Keep our spinner spinning
	if ( m_pPreviewSpinner != NULL )
	{
		const int nAnimFrame = ( uint64 )( Plat_FloatTime() * 10 );
		m_pPreviewSpinner->SetFrame( nAnimFrame );
		
		if ( m_GplScriptedModes->GetPanelItemCount() == 0 )
		{
			m_pPreviewSpinner->SetVisible( false );
		}
		else
		{
			m_pPreviewSpinner->SetVisible( true );
		}
	}

#if !defined( NO_STEAM )
	// See if we're waiting for a preview image to finish downloading
	if ( m_PendingPreviewImageID )
	{
		StartAsyncWorkshopPreviewImageLoad( m_PendingPreviewImageID );
	}
#endif
}

#if !defined( NO_STEAM )

// Determine if a preview file for a Workshop item is downloaded and load the file if it is
bool ScriptedModes::StartAsyncWorkshopPreviewImageLoad( PublishedFileId_t unWorkshopID )
{
	// If this is a Workshop file, we need to first verify that it's down on disk
	if ( unWorkshopID != 0 )
	{
		const PublishedFileInfo_t *pFileInfo = workshop->GetPublishedFileInfoByID( unWorkshopID );
		Assert( pFileInfo );
		if ( pFileInfo  )
		{
			UGCFileRequestStatus_t status = workshop->WorkshopManager()->GetUGCFileRequestStatus( pFileInfo->m_hPreviewFile );
			if ( status == UGCFILEREQUEST_ERROR )
			{
				return false;
			}
			else if ( status != UGCFILEREQUEST_FINISHED )
			{
				ClearPreviewImage();

				// Reset our image so we're not drawing an invalid texture for a small amount of time
				m_flTransitionStartTime = 0.0f;
				m_PendingPreviewImageID = unWorkshopID;
				return false;
			}
			else
			{
				// The file is downloaded, so do a normal async load from disk
				char szPreviewImageFilename[MAX_PATH];
				workshop->WorkshopManager()->GetUGCFullPath( pFileInfo->m_hPreviewFile, szPreviewImageFilename, sizeof(szPreviewImageFilename) );
				StartAsyncPreviewImageLoad( szPreviewImageFilename );
				m_PendingPreviewImageID = 0;
			}
		}
	}

	// Done
	
	return true;
}

#endif // !NO_STEAM

void ScriptedModes::ClearPreviewImage( void )
{
	// Must do this at this point on the main thread to ensure eviction
	if ( m_nPreviewImageId != -1 )
	{
		surface()->DestroyTextureID( m_nPreviewImageId );
		m_nPreviewImageId = -1;
	}
}

// Draw the preview image for the add-on, including transition effects
void ScriptedModes::DrawPreviewImage( void )
{
	if ( m_ImgAddonIcon == NULL || !m_ImgAddonIcon->IsVisible() )
		return;

	int x, y, wide, tall;
	m_ImgAddonIcon->GetBounds( x, y, wide, tall );

	float flLerp = 0.0f;
	if ( m_flTransitionStartTime )
	{
		flLerp = RemapValClamped( Plat_FloatTime(), m_flTransitionStartTime, m_flTransitionStartTime + 0.3f, 0.0f, 1.0f );
	}

	// Draw an faded background rectangle
	surface()->DrawSetColor( Color( 0, 0, 0, 255.0f ) );
	surface()->DrawFilledRectFade( x, y, x+wide, y+tall, 128, 0, true );

	// If we're a square image, then move to the right and change our settings for drawing
	if ( m_bSquarePreviewImage || m_nPreviewImageId == -1 )
	{
		x += ( wide - tall ) / 2;
		wide = tall;
	}

	if ( m_nPreviewImageId == -1 )
	{
		surface()->DrawSetTexture( m_nBrokenImageId );
	}
	else
	{
		surface()->DrawSetTexture( m_nPreviewImageId );
	}

	surface()->DrawSetColor( Color( 255, 255, 255, flLerp * 255.0f ) );
	surface()->DrawTexturedRect( x, y, x+wide, y+tall );

	// Fade out the spinner
	if ( m_pPreviewSpinner )
	{
		m_pPreviewSpinner->SetAlpha( ( 1.0f - flLerp ) * 255.0f );
	}
}

// Start the process of pulling a preview file off of the disk
bool ScriptedModes::StartAsyncPreviewImageLoad( const char *lpszPreviewImageFilename )
{
	if ( m_hAsyncControl )
	{
		FSAsyncStatus_t status = g_pFullFileSystem->AsyncStatus( m_hAsyncControl );
		switch ( status )
		{
		case FSASYNC_STATUS_PENDING:
		case FSASYNC_STATUS_INPROGRESS:
		case FSASYNC_STATUS_UNSERVICED:
			{
				// i/o in progress, caller must retry
				return false;
			}
		}

		// Finished
		g_pFullFileSystem->AsyncFinish( m_hAsyncControl );
		g_pFullFileSystem->AsyncRelease( m_hAsyncControl );
		m_hAsyncControl = NULL;
	}

	ClearPreviewImage();

	// Reset our image so we're not drawing an invalid texture for a small amount of time
	m_flTransitionStartTime = 0.0f;
	LoadPreviewImageFromDisk( lpszPreviewImageFilename );
	
	return true;
}

// Callback that an async operation has completed
void ModePreviewImageLoaded( const FileAsyncRequest_t &asyncRequest, int numReadBytes, FSAsyncStatus_t err )
{
	// Notify the add-on window that we've finished
	ScriptedModes *pModesDialog = static_cast< ScriptedModes * >( CL4DBasePanel::GetSingleton().GetWindow( WT_SCRIPTEDMODES ) );
	if ( pModesDialog )
	{
		pModesDialog->PreviewImageLoaded( asyncRequest, numReadBytes, err );
	}
}	

// Start an async request for a file on disk
void ScriptedModes::LoadPreviewImageFromDisk( const char *lpszPreviewImageFilename )
{
	// Workshop files use a .jpg preview image. 
	const char *pExt = V_GetFileExtension( lpszPreviewImageFilename );
	if ( pExt && !V_stricmp( pExt, "jpg" ) )
	{
		// Setup our async request
		FileAsyncRequest_t request;
		request.pszFilename = lpszPreviewImageFilename;
		request.pfnCallback = ::ModePreviewImageLoaded;
		request.pContext = NULL;
		request.flags = FSASYNC_FLAGS_FREEDATAPTR;

		// Schedule the async operation
		g_pFullFileSystem->AsyncRead( request, &m_hAsyncControl );	
	}
	else
	{
		// Look it up as a regular vtf
		IMaterial *pMaterial = materials->FindMaterial( lpszPreviewImageFilename, TEXTURE_GROUP_VGUI );
		if ( !pMaterial->IsErrorMaterial() )
		{
			m_nPreviewImageId = vgui::surface()->DrawGetTextureId( lpszPreviewImageFilename );
			if ( m_nPreviewImageId == -1 )
			{
				m_nPreviewImageId = vgui::surface()->CreateNewTextureID( false );
				vgui::surface()->DrawSetTextureFile( m_nPreviewImageId, lpszPreviewImageFilename, true, false );	
			}

		}

		// Call straight into the completion handler
		PreviewImageLoaded( FileAsyncRequest_t(), 0, FSASYNC_ERR_FILEOPEN );
	}
}

// On completion of a file load, read the JPEG and setup our dynamic texture ID
void ScriptedModes::PreviewImageLoaded( const FileAsyncRequest_t &asyncRequest, int nNumReadBytes, FSAsyncStatus_t err )
{
	if ( err == FSASYNC_OK )
	{
		int nWidth, nHeight;
		CUtlBuffer srcBuf;
		srcBuf.SetExternalBuffer( asyncRequest.pData, nNumReadBytes, 0, CUtlBuffer::READ_ONLY );
		CUtlBuffer dstBuf;

		// Read the preview JPEG to RGB
		if ( ImgUtl_ReadJPEGAsRGBA( srcBuf, dstBuf, nWidth, nHeight ) == Addons::CE_SUCCESS )
		{
			// success
			if ( m_nPreviewImageId == -1 )
			{
				// Create a procedural texture id
				m_nPreviewImageId = vgui::surface()->CreateNewTextureID( true );
			}

			// Write this to the texture so we can draw it
			surface()->DrawSetTextureRGBA( m_nPreviewImageId, (const unsigned char *) dstBuf.Base(), nWidth, nHeight );

			// Free our resulting image
			dstBuf.Purge();
		}
		
		// Determine if this is a new or old type of preview image
		m_bSquarePreviewImage = ( nWidth == nHeight );
	}

	// Transition into the image
	m_flTransitionStartTime = Plat_FloatTime() + 0.25f;
}


