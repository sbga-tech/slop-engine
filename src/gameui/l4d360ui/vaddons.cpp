//========= Copyright � 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//
#include <tier0/platform.h>
#ifdef IS_WINDOWS_PC
#include "windows.h"
#endif

#include "vaddons.h"
#include "vgenericpanellist.h"
#include "vdropdownmenu.h"
#include "keyvalues.h"
#include "vfooterpanel.h"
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
#include "vpklib/packedstore.h"
#include "tier2/fileutils.h"
#include "utldict.h"

#if !defined( NO_STEAM )

#include "iworkshop.h"

// Workshop interface
extern IWorkshop *workshop;

#endif // !NO_STEAM

// use the JPEGLIB_USE_STDIO define so that we can read in jpeg's from outside the game directory tree.  For Spray Import.
#define JPEGLIB_USE_STDIO
#include "jpeglib/jpeglib.h"
#undef JPEGLIB_USE_STDIO
#include <setjmp.h>
#include "bitmap/tgawriter.h"
#include "ivtex.h"
#include "../l4d360ui/vgetlegacydata.h"
#include "strtools.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;

#define ADDONLIST_FILENAME			"addonlist.txt"
#define ADDONINFO_FILENAME			"addoninfo.txt"
#define ADDONS_DIRNAME				"addons"
#define ADDONJPEG_FILENAME			"addonimage.jpg"

// Category tags, as defined by the workshop upload tool
#define TAG_STRING_CAMPAIGNS		"campaigns"
#define TAG_STRING_MISCELLANEOUS	"miscellaneous"
#define TAG_STRING_WEAPONS			"weapons"
#define TAG_STRING_MUTATIONS		"mutations"
#define TAG_STRING_INFECTED			"infected"
#define TAG_STRING_SURVIVORS		"survivors"
#define TAG_STRING_SOUNDS			"sounds"
#define TAG_STRING_SCRIPTS			"scripts"
#define TAG_STRING_UI				"ui"
#define TAG_STRING_ITEMS			"items"
#define TAG_STRING_SKINS			"skins"

// Legacy categories tags, defined in addoninfo.txt, only used if
// the addon is installed manually instead of downloaded from workshop
#define OLD_STRING_CAMPAIGN	"addonContent_Campaign"
#define OLD_STRING_MAP		"addonContent_Map"
#define OLD_STRING_SKIN		"addonContent_Skin"
#define OLD_STRING_WEAPON	"addonContent_weapon"
#define OLD_STRING_BOSS		"addonContent_BossInfected"
#define OLD_STRING_COMMON	"addonContent_CommonInfected"
#define OLD_STRING_SURVIVOR	"addonContent_Survivor"
#define OLD_STRING_SOUND	"addonContent_Sound"
#define OLD_STRING_SCRIPT	"addonContent_Script"
#define OLD_STRING_MUSIC	"addonContent_Music"
#define OLD_STRING_PROP		"addonContent_prop"

// Empty string means no filter
#define TAG_STRING_ALL		""

KeyValues *g_pPreloadedAddonListItemLayout = NULL;

// static member
bool L4D360UI::Addons::m_bDirty = false;

// Map the tag strings received from workshop or addoninfo.txt to bit masks
static tokenset_t< int > s_TagBits[] =
{
	{ TAG_STRING_CAMPAIGNS,		Addons::TAG_BIT_CAMPAIGNS },
	{ TAG_STRING_MISCELLANEOUS,	Addons::TAG_BIT_MISCELLANEOUS },
	{ TAG_STRING_WEAPONS,		Addons::TAG_BIT_WEAPONS },
	{ TAG_STRING_MUTATIONS,		Addons::TAG_BIT_MUTATIONS },
	{ TAG_STRING_INFECTED,		Addons::TAG_BIT_INFECTED },
	{ TAG_STRING_SURVIVORS,		Addons::TAG_BIT_SURVIVORS },
	{ TAG_STRING_SOUNDS,		Addons::TAG_BIT_SOUNDS },
	{ TAG_STRING_SCRIPTS,		Addons::TAG_BIT_SCRIPTS },
	{ TAG_STRING_UI,			Addons::TAG_BIT_UI },
	{ TAG_STRING_ITEMS,			Addons::TAG_BIT_ITEMS },
	{ TAG_STRING_SKINS,			Addons::TAG_BIT_SKINS },

	{ OLD_STRING_CAMPAIGN,		Addons::TAG_BIT_CAMPAIGNS },
	{ OLD_STRING_MAP,			Addons::TAG_BIT_CAMPAIGNS },
	{ OLD_STRING_SKIN,			Addons::TAG_BIT_SKINS },
	{ OLD_STRING_WEAPON,		Addons::TAG_BIT_WEAPONS },
	{ OLD_STRING_BOSS,			Addons::TAG_BIT_INFECTED },
	{ OLD_STRING_COMMON,		Addons::TAG_BIT_INFECTED },
	{ OLD_STRING_SURVIVOR,		Addons::TAG_BIT_SURVIVORS },
	{ OLD_STRING_SOUND,			Addons::TAG_BIT_SOUNDS },
	{ OLD_STRING_MUSIC,			Addons::TAG_BIT_SOUNDS },
	{ OLD_STRING_SCRIPT,		Addons::TAG_BIT_SCRIPTS },
	{ OLD_STRING_PROP,			Addons::TAG_BIT_ITEMS },

	{ TAG_STRING_ALL,			Addons::TAG_BIT_ALL },
	{ NULL,						Addons::TAG_BIT_NONE },
};

Addons::ConversionErrorType ImgUtl_ReadJPEGAsRGBA( CUtlBuffer &srcBuf, CUtlBuffer &dstBuf, int &width, int &height );
bool ViewAddOnInWorkshop( PublishedFileId_t nFileID );

//=============================================================================
AddonListItem::AddonListItem(Panel *parent, const char *panelName):
BaseClass(parent, panelName)
{
	SetProportional( true );

	m_LblName = new Label( this, "LblName", "" );
	m_LblName->DisableMouseInputForThisPanel( true );

	m_LblType = new Label( this, "LblType", "" );
	m_LblType->SetTextColorState( Label::CS_DULL );
	m_LblType->DisableMouseInputForThisPanel( true );

	m_bSendItemCheckedMessagesToParent = false;
	m_BtnEnabled = new CheckButton( this, "AddonEnabledCheckbox", "" );

	m_bCurrentlySelected = false;
}

//=============================================================================
void AddonListItem::SetAddonName( const wchar_t* name )
{
	m_LblName->SetText( name );
}

//=============================================================================
void AddonListItem::SetAddonType( const wchar_t* type )
{
	m_LblType->SetText( type );
}

//=============================================================================
void AddonListItem::SetAddonEnabled( bool bEnabled )
{
	m_BtnEnabled->SetSelected( bEnabled );
}

//=============================================================================
void AddonListItem::SetAddonInConflict( bool bConflicting )
{
	m_bInConflict = bConflicting;
}

//=============================================================================
void AddonListItem::SetAddonInfoIndex( const int idx )
{
	m_addonInfoIndex = idx;
}

//=============================================================================
int AddonListItem::GetAddonInfoIndex( void ) const
{
	return m_addonInfoIndex;
}

//=============================================================================
void AddonListItem::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	if ( !g_pPreloadedAddonListItemLayout )
	{
		const char *pszResource = "Resource/UI/L4D360UI/AddonListItem.res";
		g_pPreloadedAddonListItemLayout = new KeyValues( pszResource );
		g_pPreloadedAddonListItemLayout->LoadFromFile( g_pFullFileSystem, pszResource );
	}

	LoadControlSettings( "", NULL, g_pPreloadedAddonListItemLayout );

	SetBgColor( pScheme->GetColor( "Button.BgColor", Color( 64, 64, 64, 255 ) ) );

	m_hTextFont = pScheme->GetFont( "DefaultLarge", true );
}

void AddonListItem::OnMousePressed( vgui::MouseCode code )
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

void AddonListItem::OnMessage(const KeyValues *params, vgui::VPANEL ifromPanel)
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
	if ( !V_strcmp( params->GetName(), "CheckButtonChecked") )
	{
		// Squelch the initial setup message (ugh, this is ugly)
		if ( m_bSendItemCheckedMessagesToParent == false )
		{
			m_bSendItemCheckedMessagesToParent = true;
			return;
		}

		Addons *pAddonDialog = dynamic_cast<Addons *>(L4D360UI::CL4DBasePanel::GetSingleton().GetWindow( WT_ADDONS ));
		if ( pAddonDialog )
		{
			PostMessage( pAddonDialog, new KeyValues( "ItemChecked") );
		}
	}
}

void AddonListItem::Paint( )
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
		wchar_t wsAddonName[120];
		
		m_LblName->GetPos( nNameX, nNameY );
		m_LblName->GetSize( nNameWide, nNameTall );
		m_LblName->GetText( wsAddonName, sizeof( wsAddonName ) );
		surface()->GetTextSize( m_hTextFont, wsAddonName, nTextWide, nTextTall );
		int nBlotchWide = nTextWide + vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 75 );

		surface()->DrawFilledRectFade( 0, 2, 0.50f * nBlotchWide, nPanelTall-2, 0, 50, true );
		surface()->DrawFilledRectFade( 0.50f * nBlotchWide, 2, nBlotchWide, nPanelTall-2, 50, 0, true );
		
		// Mark conflicting VPKs with a text color
		if ( GetAddonInConflict() )
		{
			m_LblName->SetFgColor( Color ( 240, 0, 0, 255 ) );
		}
		else
		{
			m_LblName->SetFgColor( Color ( 255, 255, 255, 255 ) );
		}
	}
	else
	{
		// Mark conflicting VPKs with a text color
		if ( GetAddonInConflict() )
		{
			m_LblName->SetFgColor( Color ( 120, 0, 0, 255 ) );
		}
		else
		{
			m_LblName->SetFgColor( Color ( 255, 255, 255, 255 ) );
		}
	}
}

void GetPrimaryModDirectory( char *pcModPath, int nSize )
{
	g_pFullFileSystem->GetSearchPath( "MOD", false, pcModPath, nSize );

	// It's possible that we have multiple MOD directories if there is DLC installed. If that's the case get the last one
	// in the semi-colon delimited list
	char *pSemi = V_strrchr( pcModPath, ';');
	if ( pSemi )
	{
		V_strncpy( pcModPath, ++pSemi, MAX_PATH );
	}
}

//=============================================================================
//
//=============================================================================
Addons::Addons( Panel *parent, const char *panelName ):
BaseClass( parent, panelName, false, true )
{
	GameUI().PreventEngineHideGameUI();

	SetDeleteSelfOnClose(true);
	SetProportional( true );

	m_GplAddons = new GenericPanelList( this, "GplAddons", GenericPanelList::ISM_PERITEM );
	m_GplAddons->ShowScrollProgress( true );
	m_GplAddons->SetScrollBarVisible( IsPC() );
	m_GplAddons->DisablePanelItemRegionMouseInput();

	m_LblName = new Label( this, "LblName", "" );
	m_LblNoAddons = new Label( this, "LblNoAddons", "" );
	m_LblType = new Label( this, "LblType", "" );
	m_LblDescription = new Label( this, "LblDescription", "" );
	m_ImgAddonIcon = new ImagePanel( this, "ImgAddonIcon" );
	m_ImgAddonIconOverlay = new ImagePanel( this, "ImgAddonIconOverlay" );
	m_LblAuthor = new Label( this, "LblAuthor", "" );

	m_pSupportRequiredPanel = NULL;
	m_pInstallingSupportPanel = NULL;
	m_bWarnedOfCollision = false;
	m_bSquarePreviewImage = false;
	m_pPreviewSpinner = NULL;
	m_hAsyncControl = NULL;
	m_nPreviewImageId = -1;
	m_nBrokenImageId = -1;
	m_flTransitionStartTime = 0.0f;
	m_bAddonItemsPopulated = false;
	m_drpFilterTags = NULL;
	m_szFilterTag[0] = NULL;

#if !defined( NO_STEAM )
	m_pVisitWorkshopPanel = NULL;
	m_PendingPreviewImageID = 0;
	m_pGlobalAddonSpinner = NULL;
#endif // !NO_STEAM

	m_pDoNotAskForAssociation = new CvarToggleCheckButton<CGameUIConVarRef>( 
		this, 
		"CheckButtonAssociation", 
		"",
		"cl_ignore_vpk_association",
		true );

	SetLowerGarnishEnabled( true );
	m_pAddonList = NULL;
	m_ActiveControl = m_GplAddons;

	LoadControlSettings("Resource/UI/L4D360UI/Addons.res");

	UpdateFooter();

#if !defined( NO_STEAM )
	
	// Subscribe to event notifications
	g_pMatchFramework->GetEventsSubscription()->Subscribe( this );

	m_CallbackPersonaStateChanged.Register( this, &Addons::Steam_OnPersonaUpdated );

#endif // !NO_STEAM
}

//=============================================================================
Addons::~Addons()
{
	delete m_GplAddons;
	m_pAddonList->deleteThis();
	GameUI().AllowEngineHideGameUI();
	
	ClearPreviewImage();

	if ( m_hAsyncControl )
	{
		g_pFullFileSystem->AsyncFinish( m_hAsyncControl, true );
		g_pFullFileSystem->AsyncRelease( m_hAsyncControl );
		m_hAsyncControl = NULL;
	}

#if !defined( NO_STEAM )
	g_pMatchFramework->GetEventsSubscription()->Unsubscribe( this );
#endif // !NO_STEAM

}

#if !defined ( NO_STEAM )

//=============================================================================
void Addons::GetPersonaNameForSteamID( wchar_t *pDest, size_t nDestSize, uint64 unSteamID )
{
	// Setup our author name
	CSteamID steamID( unSteamID, steamapicontext->SteamUtils()->GetConnectedUniverse(), k_EAccountTypeIndividual );
	g_pVGuiLocalize->ConvertANSIToUnicode( steamapicontext->SteamFriends()->GetFriendPersonaName( steamID ), pDest, nDestSize );
}
#endif

//=============================================================================
void Addons::BuildTagString( AddonInfo &info )
{
	// Generate the types string based on the value of keys
	info.szTypes[0] = NULL;

	(info.iTagBits & TAG_BIT_CAMPAIGNS) ? wcsncat( info.szTypes, g_pVGuiLocalize->Find( "#L4D360UI_Addon_Type_Campaigns" ), sizeof( info.szTypes ) ) : NULL;
	(info.iTagBits & TAG_BIT_MISCELLANEOUS) ? wcsncat( info.szTypes, g_pVGuiLocalize->Find( "#L4D360UI_Addon_Type_Miscellaneous" ), sizeof( info.szTypes ) ) : NULL;
	(info.iTagBits & TAG_BIT_SKINS) ? wcsncat( info.szTypes, g_pVGuiLocalize->Find( "#L4D360UI_Addon_Type_Skin" ), sizeof( info.szTypes ) ) : NULL;
	(info.iTagBits & TAG_BIT_WEAPONS) ? wcsncat( info.szTypes, g_pVGuiLocalize->Find( "#L4D360UI_Addon_Type_Weapons" ), sizeof( info.szTypes ) ) : NULL;
	(info.iTagBits & TAG_BIT_MUTATIONS) ? wcsncat( info.szTypes, g_pVGuiLocalize->Find( "#L4D360UI_Addon_Type_Mutations" ), sizeof( info.szTypes ) ) : NULL;
	(info.iTagBits & TAG_BIT_INFECTED) ? wcsncat( info.szTypes, g_pVGuiLocalize->Find( "#L4D360UI_Addon_Type_Infected" ), sizeof( info.szTypes ) ) : NULL;
	(info.iTagBits & TAG_BIT_SURVIVORS) ? wcsncat( info.szTypes, g_pVGuiLocalize->Find( "#L4D360UI_Addon_Type_Survivors" ), sizeof( info.szTypes ) ) : NULL;
	(info.iTagBits & TAG_BIT_SOUNDS) ? wcsncat( info.szTypes, g_pVGuiLocalize->Find( "#L4D360UI_Addon_Type_Sound" ), sizeof( info.szTypes ) ) : NULL;
	(info.iTagBits & TAG_BIT_SCRIPTS) ? wcsncat( info.szTypes, g_pVGuiLocalize->Find( "#L4D360UI_Addon_Type_Script" ), sizeof( info.szTypes ) ) : NULL;
	(info.iTagBits & TAG_BIT_UI) ? wcsncat( info.szTypes, g_pVGuiLocalize->Find( "#L4D360UI_Addon_Type_UI" ), sizeof( info.szTypes ) ) : NULL;
	(info.iTagBits & TAG_BIT_ITEMS) ? wcsncat( info.szTypes, g_pVGuiLocalize->Find( "#L4D360UI_Addon_Type_Items" ), sizeof( info.szTypes ) ) : NULL;

	// Remove trailing ','
	if ( wcslen( info.szTypes ) )
	{
		wchar_t *pwcComma = wcsrchr( info.szTypes, ',' );
		if ( pwcComma )
		{
			*pwcComma = NULL;
		}
	}
}

#if !defined( NO_STEAM )
//=============================================================================
bool Addons::LoadWorkshopAddOn( const char *lpszAddonName, PublishedFileId_t nFileID, AddonInfo &info )
{
	// First, find this in our store
	const PublishedFileInfo_t *pInfo = workshop->GetPublishedFileInfoByID( nFileID );
	if ( pInfo == NULL )
	{
		Msg("[WORKSHOP] No file info found for file: %s", lpszAddonName );
		return false;
	}

	// Make sure we're down on disk
	if ( workshop->WorkshopManager()->GetUGCFileRequestStatus( pInfo->m_hFile ) != UGCFILEREQUEST_FINISHED )
	{
		Msg("[WORKSHOP] File %s not finished downloading at enumeration time.", lpszAddonName );
		return false;
	}

	// Grab the directory from 
	V_strncpy( info.szDirectory, lpszAddonName, sizeof( info.szDirectory ) ); 

	// Convert the title
	g_pVGuiLocalize->ConvertANSIToUnicode( pInfo->m_rgchTitle, info.szName, ARRAYSIZE(info.szName) );

	// Convert the description
	g_pVGuiLocalize->ConvertANSIToUnicode( pInfo->m_rgchDescription, info.szDescription, ARRAYSIZE(info.szDescription) );

	// Setup the basic information
	info.nWorkshopId	= nFileID;
	info.szVersion[0]	= NULL;	// FIXME: This isn't represented by the Workshop metadata!
	info.nAuthorId		= pInfo->m_ulSteamIDOwner;

	// Setup our persona name
	GetPersonaNameForSteamID( info.szAuthor, ARRAYSIZE(info.szAuthor), pInfo->m_ulSteamIDOwner );

	// Get the name of our JPEG filename
	workshop->WorkshopManager()->GetUGCFullPath( pInfo->m_hPreviewFile, info.szImageName, sizeof( info.szImageName ) );

	// Build a bitfield for filtering
	info.iTagBits = TAG_BIT_NONE;
	if ( pInfo->HasTag( TAG_STRING_CAMPAIGNS ) )	info.iTagBits |= TAG_BIT_CAMPAIGNS;
	if ( pInfo->HasTag( TAG_STRING_MISCELLANEOUS ) ) info.iTagBits |= TAG_BIT_MISCELLANEOUS;
	if ( pInfo->HasTag( TAG_STRING_WEAPONS ) )		info.iTagBits |= TAG_BIT_WEAPONS;
	if ( pInfo->HasTag( TAG_STRING_SCRIPTS ) )		info.iTagBits |= TAG_BIT_SCRIPTS;
	if ( pInfo->HasTag( TAG_STRING_INFECTED ) )		info.iTagBits |= TAG_BIT_INFECTED;
	if ( pInfo->HasTag( TAG_STRING_SURVIVORS ) )	info.iTagBits |= TAG_BIT_SURVIVORS;
	if ( pInfo->HasTag( TAG_STRING_SOUNDS ) )		info.iTagBits |= TAG_BIT_SOUNDS;
	if ( pInfo->HasTag( TAG_STRING_MUTATIONS ) )	info.iTagBits |= TAG_BIT_MUTATIONS;
	if ( pInfo->HasTag( TAG_STRING_UI ) )			info.iTagBits |= TAG_BIT_UI;
	if ( pInfo->HasTag( TAG_STRING_ITEMS ) )		info.iTagBits |= TAG_BIT_ITEMS;
	if ( pInfo->HasTag( TAG_STRING_SKINS ) )		info.iTagBits |= TAG_BIT_SKINS;

	info.bCampaign = (info.iTagBits & TAG_BIT_CAMPAIGNS) != 0;

	BuildTagString( info );

	return true;
}

#endif // !NO_STEAM

//-----------------------------------------------------------------------------
void Addons::PopulateAddonListPanel( void )
{
	m_GplAddons->RemoveAllPanelItems();

	int iFilterBits = s_TagBits->GetToken( m_szFilterTag );

	FOR_EACH_VEC( m_addonInfoList, i )
	{
		AddonInfo &info = m_addonInfoList[ i ];

 		// Check if this addon passes the current filter settings
		if ( (info.iTagBits & iFilterBits) == 0 )
			continue;

		// Passed the filters, add the mode to the panel list
		AddonListItem* panelItem = m_GplAddons->AddPanelItem< AddonListItem >( "AddonListItem" );
		panelItem->SetParent( m_GplAddons );
		panelItem->SetAddonName( m_addonInfoList[i].szName );
		panelItem->SetAddonType( m_addonInfoList[i].szTypes );
		panelItem->SetAddonEnabled( m_addonInfoList[i].bEnabled );
		panelItem->SetAddonInfoIndex( i );
		panelItem->SetAddonInConflict( m_addonInfoList[i].bInConflict );
	}

	// Focus on the first item in the list
	if ( m_GplAddons->GetPanelItemCount() > 0 )
	{
		m_GplAddons->NavigateTo();
		m_GplAddons->SelectPanelItem( 0, GenericPanelList::SD_DOWN );
		m_ImgAddonIcon->SetShouldScaleImage( true );
		m_ImgAddonIconOverlay->SetShouldScaleImage( true );
	}

	// Mark that we're now in a valid state to take certain messages from our child items
	m_bAddonItemsPopulated = true;

	SetDetailsUIForSelectedAddon();

#if !defined( NO_STEAM )
	UpdateElements();
#endif // !NO_STEAM
}


//=============================================================================
void Addons::Activate()
{
	BaseClass::Activate();
	
#if !defined( NO_STEAM )

	// If you hit this assert, then the game hasn't finished downloading its Workshop content but you're trying to browse them
	Assert( workshop->AddOnQueryComplete() );

#endif // !NO_STEAM

	m_bAddonItemsPopulated = false;
	m_ActiveControl = m_GplAddons;
	m_GplAddons->RemoveAllPanelItems();
	m_addonInfoList.RemoveAll();
	if ( m_pAddonList )
		m_pAddonList->deleteThis();

	CUtlVector<CUtlString> loadedVPKs;
	g_pFullFileSystem->GetVPKFileNames( loadedVPKs );

	bool bUnmountVPK = false;

	//
	// Get the list of addons
	//

	// Load particular info for each addon
	if ( LoadAddonListFile( m_pAddonList ) )
	{
		for ( KeyValues *pCur = m_pAddonList->GetFirstValue(); pCur; pCur = pCur->GetNextValue() )
		{
			char szAddonDirName[60];
			bool bIsVPK = true;

			Addons::AddonInfo addonInfo;
			
			// Start out assuming we don't conflict with other VPKs
			addonInfo.bInConflict = false;

			// Make sure the addon name is correct with regards to slashes
			char szAddonName[MAX_PATH];
			V_strncpy( szAddonName, pCur->GetName(), sizeof(szAddonName) );
			V_FixSlashes( szAddonName );

#if !defined( NO_STEAM )

			// const char *lpszWorkshopDir = "workshop";
			char szWorkshopDir[MAX_PATH];
			V_snprintf( szWorkshopDir, sizeof(szWorkshopDir), "workshop%c", CORRECT_PATH_SEPARATOR );
			int nDirectoryLength = strlen( szWorkshopDir );

			// FIXME: This needs to really be the first few characters of the name, not just in the name
			if ( !V_strncmp( szAddonName, szWorkshopDir, nDirectoryLength ) )
			{			
				PublishedFileId_t nFileID = 0;
				const char *lpszIDStart = szAddonName + nDirectoryLength;
				sscanf( lpszIDStart, "%llu.vpk", &nFileID );

				// It must be something we're still subscribed to
				if ( workshop->GetPublishedFileInfoByID( nFileID ) == NULL )
				{
					pCur->Clear();
					continue;
				}

				// Now, go load this from Workshop instead of doing the rest of the code below
				if ( LoadWorkshopAddOn( szAddonName, nFileID, addonInfo ) )
				{
					// Mark enabled state by our base manifest information
					addonInfo.bEnabled = pCur->GetInt() != 0;

					m_addonInfoList.AddToTail( addonInfo );
				}								
				else
				{
					// In this case, there was a problem with the Workshop add-on or it was unsubscribed from
					pCur->Clear();
				}
				
				continue;
			}

#endif // !NO_STEAM

			// If the entry in the list is a .vpk then 
			if ( V_stristr( szAddonName, ".vpk" ) )
			{
				V_StripExtension( szAddonName, szAddonDirName, sizeof( szAddonDirName ) );
			}
			else
			{
				bIsVPK = false;
				V_strncpy( szAddonDirName, szAddonName, sizeof( szAddonDirName ) );
			}
			
			addonInfo.bIsVPK = bIsVPK;

			// Get the name of this VPK, we're going to need it
			char modPath[MAX_PATH];
			GetPrimaryModDirectory( modPath, MAX_PATH );

			char vpkFilename[MAX_PATH];
			V_snprintf( vpkFilename, sizeof( vpkFilename ), "%s%s%c%s", modPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, szAddonName );
			
			// Because we want to scope our file reading to a specific VPK later, it must be mounted into the file system, even if currently disabled
			bUnmountVPK = false;
			if ( bIsVPK && loadedVPKs.Find( vpkFilename ) == loadedVPKs.InvalidIndex() )
			{
				g_pFullFileSystem->AddVPKFile( vpkFilename );
				bUnmountVPK = true;
			}

			// Copy info to the AddonInfo struct
			KeyValues *pAddonInfo = new KeyValues( "AddonInfo");
			KeyValues::AutoDelete autodelete_pAddonInfo( pAddonInfo );

			if ( LoadAddonInfoFile( pAddonInfo, szAddonDirName, bIsVPK ) )
			{
				// If the item is a Workshop item, we need to take a different path

				// Convert JPEG image to VTF, if necessary
				GetAddonImage( szAddonName, ADDONJPEG_FILENAME, addonInfo.szImageName, sizeof( addonInfo.szImageName ), bIsVPK );

				// Copy values from particular keys
				V_strncpy( addonInfo.szDirectory, szAddonName, sizeof( addonInfo.szDirectory ) ); 
			
#if !defined( NO_STEAM )
				// This didn't come from the Workshop
				addonInfo.nWorkshopId = 0;
				addonInfo.nAuthorId = 0;
#endif // !NO_STEAM

				V_wcsncpy( addonInfo.szName, pAddonInfo->GetWString( "addontitle", g_pVGuiLocalize->Find( "#L4D360UI_Addon_None_Specified" ) ), sizeof( addonInfo.szName ) );
				V_wcsncpy( addonInfo.szAuthor, pAddonInfo->GetWString( "addonauthor", g_pVGuiLocalize->Find( "#L4D360UI_Addon_None_Specified" ) ), sizeof( addonInfo.szAuthor ) );
				V_wcsncpy( addonInfo.szDescription, pAddonInfo->GetWString( "addonDescription", g_pVGuiLocalize->Find( "#L4D360UI_Addon_None_Specified" ) ), sizeof( addonInfo.szDescription ) );
				V_wcsncpy( addonInfo.szVersion, pAddonInfo->GetWString( "addonversion", L"0.0" ), sizeof( addonInfo.szVersion ) );
				addonInfo.bEnabled = pCur->GetInt() != 0;

				// Build a bitfield for filtering
				addonInfo.iTagBits = TAG_BIT_NONE;
				if ( pAddonInfo->GetInt( OLD_STRING_CAMPAIGN ) != 0 )	addonInfo.iTagBits |= TAG_BIT_CAMPAIGNS;
				if ( pAddonInfo->GetInt( OLD_STRING_MAP ) != 0 )		addonInfo.iTagBits |= TAG_BIT_CAMPAIGNS;
				if ( pAddonInfo->GetInt( OLD_STRING_SKIN ) != 0 )		addonInfo.iTagBits |= TAG_BIT_SKINS;
				if ( pAddonInfo->GetInt( OLD_STRING_WEAPON ) != 0 )		addonInfo.iTagBits |= TAG_BIT_WEAPONS;
				if ( pAddonInfo->GetInt( OLD_STRING_BOSS ) != 0 )		addonInfo.iTagBits |= TAG_BIT_INFECTED;
				if ( pAddonInfo->GetInt( OLD_STRING_COMMON ) != 0 )		addonInfo.iTagBits |= TAG_BIT_INFECTED;
				if ( pAddonInfo->GetInt( OLD_STRING_SURVIVOR ) != 0 )	addonInfo.iTagBits |= TAG_BIT_SURVIVORS;
				if ( pAddonInfo->GetInt( OLD_STRING_SOUND ) != 0 )		addonInfo.iTagBits |= TAG_BIT_SOUNDS;
				if ( pAddonInfo->GetInt( OLD_STRING_MUSIC ) != 0 )		addonInfo.iTagBits |= TAG_BIT_SOUNDS;
				if ( pAddonInfo->GetInt( OLD_STRING_SCRIPT ) != 0 )		addonInfo.iTagBits |= TAG_BIT_SCRIPTS;
				if ( pAddonInfo->GetInt( OLD_STRING_PROP ) != 0 )		addonInfo.iTagBits |= TAG_BIT_ITEMS;

				addonInfo.bCampaign = (addonInfo.iTagBits & TAG_BIT_CAMPAIGNS) != 0;

				BuildTagString( addonInfo );
			}
			else
			{
				// There was an issue with this .VPK
				pCur->Clear();
				
				if ( bUnmountVPK )
				{
					g_pFullFileSystem->RemoveVPKFile( vpkFilename );
				}

				continue;
			}

			if ( bUnmountVPK )
			{
				g_pFullFileSystem->RemoveVPKFile( vpkFilename );
			}

			m_addonInfoList.AddToTail( addonInfo );
		}
	}

	// Restore our state from any backup we have
	RestoreEnabledStates();

	// Now, look through the VPKs to detect potential naming collisions
	ValidateInstalledVPKs( m_bWarnedOfCollision == false );

	PopulateAddonListPanel();
}

//=============================================================================
bool Addons::NeedsUpdate( void ) 
{ 
	bool bRet = m_bDirty;
	m_bDirty = false;
	return bRet;
}

#if !defined( NO_STEAM )

//=============================================================================
void Addons::UpdateElements()
{
	bool bWorkshopButtonVisible = false;

	// Determine if what we clicked is a Workshop file, and if so, add a "Find on Workshop" button to the footer
	AddonListItem *pItem = dynamic_cast< AddonListItem* >( m_GplAddons->GetSelectedPanelItem() );
	if ( pItem )
	{
		int idx = pItem->GetAddonInfoIndex();
		if ( m_addonInfoList.IsValidIndex( idx ) )
		{
			bWorkshopButtonVisible = ( m_addonInfoList[ idx ].nWorkshopId != 0 );
		}
	}

	// Now, act on the info
	SetControlVisible( "IconVisitWorkshop", bWorkshopButtonVisible );
	SetControlVisible( "BtnVisitWorkshop", bWorkshopButtonVisible );

	// Only react to filter settings if we actually have any addons installed
	bool bAddonsFound = m_addonInfoList.Count() > 0;
	if ( m_addonInfoList.Count() > 0 )
	{
		bAddonsFound = m_GplAddons->GetPanelItemCount() > 0;
		SetControlVisible( "LblNoAddonsFiltered", !bAddonsFound );
	}
	else if ( GetLegacyData::IsInstalled() && !GetLegacyData::IsInstalling() )
	{
		// Show the "no add-ons" message
		m_LblNoAddons->SetText( "#L4D360UI_No_Addons_Installed" );
		m_LblNoAddons->SetVisible( true );
		if ( m_drpFilterTags )
			m_drpFilterTags->SetEnabled( false );
	}

	SetControlVisible( "LblName", bAddonsFound );
	SetControlVisible( "LblType", bAddonsFound );
	SetControlVisible( "LblAuthor", bAddonsFound );
	SetControlVisible( "LblDescription", bAddonsFound );
	SetControlVisible( "ImgAddonIcon", bAddonsFound );
}

#endif // !NO_STEAM

void Addons::UpdateFooter()
{
	CL4DFooterPanel *footer = L4D360UI::CL4DBasePanel::GetSingleton().GetFooterPanel();
	if ( footer )
	{
		footer->SetButtons( FB_BBUTTON, FF_AB_ONLY, false );
		footer->SetButtonText( FB_BBUTTON, "#L4D360UI_Done" );
	}
}



//=============================================================================
void Addons::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetupAsDialogStyle();

	// show the disable if on
	CGameUIConVarRef cl_ignore_vpk_association( "cl_ignore_vpk_association" );
	if ( !cl_ignore_vpk_association.GetBool() )
	{
		m_pDoNotAskForAssociation->SetVisible( false );
		vgui::Label	*pLblCheckNoAssociation = dynamic_cast< vgui::Label * > ( FindChildByName( "LblCheckNoAssociation" ) );
		if ( pLblCheckNoAssociation )
		{
			pLblCheckNoAssociation->SetVisible( false );
		}
	}

	if ( GetLegacyData::CheckAndSeeIfShouldShow() )
	{
		m_pSupportRequiredPanel = dynamic_cast< vgui::EditablePanel * >( FindChildByName( "AddonSupportRequiredPanel" ) );
		m_pInstallingSupportPanel = dynamic_cast< vgui::EditablePanel * >( FindChildByName( "InstallingAddonSupportPanel" ) );

		if ( m_pSupportRequiredPanel )
		{
			m_pSupportRequiredPanel->SetVisible( true );
			SetControlVisible( "IconInstallSupport", true );
			SetControlVisible( "BtnInstallSupport", true );
		}

		if ( m_pInstallingSupportPanel )
		{
			m_pInstallingSupportPanel->SetVisible( false );
		}
	}	

	// Focus on the first item in the list
	if ( m_GplAddons->GetPanelItemCount() )
	{
		m_GplAddons->NavigateTo();
		m_GplAddons->SelectPanelItem( 0, GenericPanelList::SD_DOWN );
	}

	// Setup our preview spinner reference
	m_pPreviewSpinner = dynamic_cast< vgui::ImagePanel * >( FindChildByName( "ImgAddonIconSpinner" ) );

	// FIXME: Need a real stand-in image here if we fail
	m_nBrokenImageId = vgui::surface()->DrawGetTextureId( "vgui/menu_mode_campaign" );

#if !defined( NO_STEAM )
	m_pGlobalAddonSpinner = dynamic_cast< vgui::ImagePanel * >( FindChildByName( "ImgGlobalAddonIconSpinner" ) );

	m_pVisitWorkshopPanel = dynamic_cast< vgui::EditablePanel * >( FindChildByName( "VisitWorkshopPanel" ) );

	if ( m_pVisitWorkshopPanel )
	{
		m_pVisitWorkshopPanel->SetVisible( false );
	}
#endif // !NO_STEAM

	m_drpFilterTags = dynamic_cast< DropDownMenu* >( FindChildByName( "DrpFilterTags" ) );
	if ( m_drpFilterTags )
	{
		m_drpFilterTags->SetCurrentSelection( "filter_tags_" );
	}
}

//=============================================================================
void Addons::PaintBackground()
{
	BaseClass::DrawDialogBackground( "#L4D360UI_My_Addons", NULL, "#L4D360UI_My_Addons_Desc", NULL );

	// We need to draw our preview image with transition states in mind
	DrawPreviewImage();
}

//=============================================================================
void Addons::ClearEnabledStates( void )
{
	m_EnabledStates.Purge();
}

//=============================================================================
void Addons::SaveEnabledStates( void )
{
	// Start fresh
	ClearEnabledStates();

	// At this point we need to map filenames to their enabled states, because it's about to change underneath us!
	FOR_EACH_VEC( m_addonInfoList, idx )
	{
		char szName[128];
		AddonInfo &info = m_addonInfoList[idx];
		g_pVGuiLocalize->ConvertUnicodeToANSI( info.szName, szName, sizeof(szName) );
		m_EnabledStates.Insert( szName, info.bEnabled );
	}
}

//=============================================================================
void Addons::RestoreEnabledStates( void )
{
	// Early out if we have no saved state
	if ( m_EnabledStates.Count() == 0 )
		return;

	// At this point we need to map filenames to their enabled states, because it's about to change underneath us!
	FOR_EACH_VEC( m_addonInfoList, itr )
	{
		char szName[128];
		g_pVGuiLocalize->ConvertUnicodeToANSI( m_addonInfoList[itr].szName, szName, sizeof(szName) );

		int index = m_EnabledStates.Find( szName );
		if ( index != m_EnabledStates.InvalidIndex() )
		{
			m_addonInfoList[itr].bEnabled = m_EnabledStates[index];
		}
	}

	// Done
	// Undone: Activate() gets called multiple times, so this restore does as well. 
	// Therefore, we need to hold on to the enabled state. This is safe because
	// it still gets cleared before each save.
//	ClearEnabledStates();
}

//=============================================================================
void Addons::OnCommand(const char *command)
{
	if( V_strcmp( command, "Back" ) == 0 )
	{
		char szAddonName[MAX_PATH];

		// Save our current state
		FOR_EACH_VEC( m_addonInfoList, idx )
		{
			// NOTE: We must force the backslash here regardless of platform because keyvalues interprets forward slashes in the key as a key->subkey directive -- jdw
			AddonInfo &info = m_addonInfoList[idx];
			V_strncpy( szAddonName, info.szDirectory, sizeof(szAddonName) );
			V_FixSlashes( szAddonName, '\\' );
			m_pAddonList->SetInt( szAddonName, info.bEnabled );
		}

		char szModPath[MAX_PATH];
		char szAddOnListPath[MAX_PATH];

		GetPrimaryModDirectory( szModPath, MAX_PATH );
		V_snprintf( szAddOnListPath, sizeof( szAddOnListPath ), "%s%s", szModPath, ADDONLIST_FILENAME );
		m_pAddonList->SaveToFile( g_pFullFileSystem, szAddOnListPath );

		// Just mark the addons dirty, and the update commands will run when it's next safe to do so.
		m_bDirty = true;

		if ( m_pDoNotAskForAssociation )
		{
			m_pDoNotAskForAssociation->ApplyChanges();
		}

		// Act as though 360 back button was pressed
		OnKeyCodePressed( KEY_XBUTTON_B );
		
		// Reset this for next time
		m_bWarnedOfCollision = false;
		ClearEnabledStates();
	}
	else if ( V_strcmp( command, "InstallSupport" ) == 0 )
	{
		// This is where we send the command to install support!
#ifdef IS_WINDOWS_PC
		// App ID for the legacy addon data is 564
		ShellExecute ( 0, "open", "steam://install/564", NULL, 0, SW_SHOW );
#elif defined( OSX )
		system( "open steam://install/564" );
#endif
	}
#if !defined ( NO_STEAM )
	else if ( V_stricmp( command, "BrowseWorkshop") == 0 )
	{
		BrowseWorkshop();
	}
	else if ( V_strcmp( command, "VisitWorkshop" ) == 0 )
	{
		// Go to the Workshop
		const AddonInfo *pAddonInfo = GetCurrentlySelectedAddonInfo();
		if ( pAddonInfo != NULL )
		{
			ViewAddOnInWorkshop( pAddonInfo->nWorkshopId );
		}
	}
#endif // !NO_STEAM
	else if ( char const *filterTag = StringAfterPrefix( command, "filter_tags_" ) )
	{
		// Populate the list panel with addons that match the desired tag
		V_strncpy( m_szFilterTag, filterTag, ARRAYSIZE( m_szFilterTag ) );
		PopulateAddonListPanel();
	}
	else
	{
		BaseClass::OnCommand( command );
	}	
}

//-----------------------------------------------------------------------------
// Purpose: Pop up the overlay showing the requested community map page
//-----------------------------------------------------------------------------
const Addons::AddonInfo *Addons::GetCurrentlySelectedAddonInfo( void ) const
{
	AddonListItem *pPanel = dynamic_cast< AddonListItem* >( m_GplAddons->GetSelectedPanelItem() );
	if ( pPanel != NULL )
	{
		int idx = pPanel->GetAddonInfoIndex();
		if ( m_addonInfoList.IsValidIndex( idx ) )
		{
			return (const AddonInfo *)(&m_addonInfoList[ idx ]);
		}
	}

	return NULL;
}

#if !defined ( NO_STEAM )
//-----------------------------------------------------------------------------
// Purpose: Pop up the overlay showing the requested community map page
//-----------------------------------------------------------------------------
bool ViewAddOnInWorkshop( PublishedFileId_t nFileID )
{
	if ( steamapicontext && steamapicontext->SteamUser() && steamapicontext->SteamUtils() && steamapicontext->SteamFriends() && steamapicontext->SteamUtils() )
	{
		// Overlay is disabled
		if( !steamapicontext->SteamUtils()->IsOverlayEnabled() )
			return false;

		EUniverse eUniverse = steamapicontext && steamapicontext->SteamUtils()
			? steamapicontext->SteamUtils()->GetConnectedUniverse()
			: k_EUniverseInvalid;

		if ( eUniverse == k_EUniverseInvalid )
			return false;

		char szDestURL[MAX_PATH];
		const char *lpszDomanPrefix = ( eUniverse == k_EUniverseBeta ) ? "beta" : "www";
		V_snprintf( szDestURL, ARRAYSIZE(szDestURL), "http://%s.steamcommunity.com/sharedfiles/filedetails/?id=%llu", lpszDomanPrefix, nFileID );

		steamapicontext->SteamFriends()->ActivateGameOverlayToWebPage( szDestURL );

		return true;
	}	

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Pop up the overlay showing the requested community map page
//-----------------------------------------------------------------------------
void Addons::BrowseWorkshop( void )
{
	if ( steamapicontext && steamapicontext->SteamUser() && steamapicontext->SteamUtils() && steamapicontext->SteamFriends() && steamapicontext->SteamUtils() )
	{
		// Overlay is disabled
		if( !steamapicontext->SteamUtils()->IsOverlayEnabled() )
			return;

		EUniverse eUniverse = steamapicontext && steamapicontext->SteamUtils()
			? steamapicontext->SteamUtils()->GetConnectedUniverse()
			: k_EUniverseInvalid;

		if ( eUniverse == k_EUniverseInvalid )
			return;

		char szDestURL[MAX_PATH];
		const char *lpszDomanPrefix = ( eUniverse == k_EUniverseBeta ) ? "beta" : "www";
		V_snprintf( szDestURL, ARRAYSIZE(szDestURL), "http://%s.steamcommunity.com/workshop/browse?appid=%d", lpszDomanPrefix, steamapicontext->SteamUtils()->GetAppID() );

		steamapicontext->SteamFriends()->ActivateGameOverlayToWebPage( szDestURL );
	}	
}

#endif // !NO_STEAM

//---------------------------------------------------------------------------------------------------------------------
// Copies the AddonInfo for the specified pcAddonName if it exists
//---------------------------------------------------------------------------------------------------------------------
KeyValues* Addons::GetAddonInfo( const char *pcAddonName )
{
	if ( !pcAddonName )
		return NULL;

	FOR_EACH_VEC( m_addonInfoList, k )
	{
		// Find our add on, then copy the data if it exists
		if ( !V_strcmp( m_addonInfoList[k].szDirectory, pcAddonName ) )
		{
			KeyValues *info = new KeyValues( pcAddonName );
			info->SetString( "directory", m_addonInfoList[k].szDirectory );
			info->SetWString( "name", m_addonInfoList[k].szName );
			info->SetWString( "author", m_addonInfoList[k].szAuthor );
			info->SetWString( "description", m_addonInfoList[k].szDescription );
			info->SetWString( "version", m_addonInfoList[k].szVersion );
			info->SetWString( "types", m_addonInfoList[k].szTypes );
			info->SetString( "imagename", m_addonInfoList[k].szImageName );
			return info;
		}
	}

	return NULL;
}

//---------------------------------------------------------------------------------------------------------------------
// Loads the optional addonlist.txt file which lives in the same location as gameinfo.txt and defines additional search
// paths for content add-ons to mods.
//---------------------------------------------------------------------------------------------------------------------
bool Addons::LoadAddonListFile( KeyValues *&pAddons )
{
	char addonlistFilename[MAX_PATH];
	char modPath[MAX_PATH];

	GetPrimaryModDirectory( modPath, MAX_PATH );
	V_snprintf( addonlistFilename, sizeof( addonlistFilename), "%s%s", modPath, ADDONLIST_FILENAME );
	pAddons = new KeyValues( "AddonList" );

	// Load the addons from the file first
	if ( pAddons->LoadFromFile( g_pFullFileSystem, addonlistFilename ) == false )
		return false;

	return true;
}

//---------------------------------------------------------------------------------------------------------------------
// Loads the optional addonlist.txt file which lives in the same location as gameinfo.txt and defines additional search
// paths for content add-ons to mods.
//---------------------------------------------------------------------------------------------------------------------
bool Addons::LoadAddonInfoFile( KeyValues *pAddonInfo, const char *pcAddonDir, bool bIsVPK )
{
	char addoninfoFilename[MAX_PATH];
	char modPath[MAX_PATH];

	GetPrimaryModDirectory( modPath, MAX_PATH );

	if ( bIsVPK )
	{
		// For a VPK, scope the file operation to the VPK itself (to avoid having to extract this info)
		V_snprintf( addoninfoFilename, sizeof( addoninfoFilename ), "%s%s%c%s.vpk%c%s", modPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, pcAddonDir, CORRECT_PATH_SEPARATOR, ADDONINFO_FILENAME );
	}
	else
	{
		V_snprintf( addoninfoFilename, sizeof( addoninfoFilename ), "%s%s%c%s%c%s", modPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, pcAddonDir, CORRECT_PATH_SEPARATOR, ADDONINFO_FILENAME );	
	}
	
	bool bResult = pAddonInfo->LoadFromFile( g_pFullFileSystem, addoninfoFilename );
	if ( !bResult )
	{
		Msg("[WORKSHOP] Failed to load add-on info for: %s", addoninfoFilename );
	}

	return bResult;
}

void Addons::GetAddonImage( const char *pcAddonDir, const char *pcImageFilename, char *pcImagePath, int nImagePathSize, bool bIsVPK )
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

void Addons::OnMessage(const KeyValues *params, vgui::VPANEL ifromPanel)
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
	
	if ( Q_strcmp( params->GetName(), "ItemChecked" ) == 0 ) 
	{
		if ( m_bAddonItemsPopulated )
		{
			// First, refresh the status of the item panels enabled state
			for ( int i = 0; i < m_GplAddons->GetPanelItemCount(); i++ )
			{
				AddonListItem *pItem = static_cast<AddonListItem *>( m_GplAddons->GetPanelItem( i ) );
				if ( pItem != NULL )
				{
					int idx = pItem->GetAddonInfoIndex();
					// If this trips, the list of items has become disjointed from the internal listing
					Assert( m_addonInfoList.IsValidIndex(idx) );
					if ( m_addonInfoList.IsValidIndex(idx) )
					{
						m_addonInfoList[idx].bEnabled = pItem->GetAddonEnabled();
					}
				}
			}

			// Now, revalidate the files in question
			ValidateInstalledVPKs( m_bWarnedOfCollision == false );

			// Finally, set the conflict state of the results
			for ( int i = 0; i < m_GplAddons->GetPanelItemCount(); i++ )
			{
				AddonListItem *pItem = static_cast<AddonListItem *>(m_GplAddons->GetPanelItem( i ) );
				if ( pItem != NULL )
				{
					int idx = pItem->GetAddonInfoIndex();
					// If this trips, the list of items has become disjointed from the internal listing
					Assert( m_addonInfoList.IsValidIndex(idx) );
					if ( m_addonInfoList.IsValidIndex(idx) )
					{
						pItem->SetAddonInConflict( m_addonInfoList[idx].bInConflict );
					}
				}
			}
		}
	}
}

void Addons::SetDetailsUIForSelectedAddon( void )
{
	const AddonInfo *pAddonInfo = GetCurrentlySelectedAddonInfo();
	if ( !pAddonInfo )
		return;

	wchar_t wsAuthorLabel[130];

	V_wcsncpy( wsAuthorLabel, g_pVGuiLocalize->Find( "#L4D360UI_Addon_By" ), sizeof( wsAuthorLabel ) );
	wcsncat( wsAuthorLabel, pAddonInfo->szAuthor, sizeof( wsAuthorLabel ) );

	m_LblName->SetText( pAddonInfo->szName );
	m_LblType->SetText( pAddonInfo->szTypes );
	m_LblAuthor->SetText( wsAuthorLabel );
	m_LblDescription->SetText( pAddonInfo->szDescription );

#if !defined( NO_STEAM )
	// If we were waiting for something else, forget about it
	m_PendingPreviewImageID = 0;

	// At this point, we need to load the jpeg off the disk (or wait for it to download)
	if ( pAddonInfo->nWorkshopId == 0 )
	{
		char szVPKPath[MAX_PATH] = {0};
		if ( pAddonInfo->bIsVPK )
		{
			// Make sure the vpk is mounted before trying to load the image
			char szModPath[MAX_PATH];
			GetPrimaryModDirectory( szModPath, MAX_PATH );
			V_sprintf_safe( szVPKPath, "%s%s%c%s", szModPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, pAddonInfo->szDirectory );

			CUtlVector<CUtlString> loadedVPKs;
			g_pFullFileSystem->GetVPKFileNames( loadedVPKs );
			if ( loadedVPKs.Find( szVPKPath ) == loadedVPKs.InvalidIndex() )
			{
				g_pFullFileSystem->AddVPKFile( szVPKPath );
			}
		}

		// It's already on disk, just load it
		// contrary to the name, this image load now executes synchronously on all platforms
		StartAsyncPreviewImageLoad( pAddonInfo->szImageName );

		// If the addon isn't enabled, remove it now
		if ( !pAddonInfo->bEnabled && szVPKPath[0] )
		{
			g_pFullFileSystem->RemoveVPKFile( szVPKPath );
		}
	}
	else
	{
		// We potentially need to wait for this resource to be downloaded on disk, so start that process
		StartAsyncWorkshopPreviewImageLoad( pAddonInfo->nWorkshopId );
	}
#endif
}


//-----------------------------------------------------------------------------
// Everything below was copied from the UI options page for converting sprays.
// TODO: Move these functions to a library so that they can be shared more 
//       sanely.
//-----------------------------------------------------------------------------
struct ValveJpegErrorHandler_t 
{
	// The default manager
	struct jpeg_error_mgr	m_Base;
	// For handling any errors
	jmp_buf					m_ErrorContext;
};

//-----------------------------------------------------------------------------
// Purpose: We'll override the default error handler so we can deal with errors without having to exit the engine
//-----------------------------------------------------------------------------
static void ValveJpegErrorHandler( j_common_ptr cinfo )
{
	ValveJpegErrorHandler_t *pError = reinterpret_cast< ValveJpegErrorHandler_t * >( cinfo->err );

	char buffer[ JMSG_LENGTH_MAX ];

	/* Create the message */
	( *cinfo->err->format_message )( cinfo, buffer );

	Warning( "%s\n", buffer );

	// Bail
	longjmp( pError->m_ErrorContext, 1 );
}

//-----------------------------------------------------------------------------
// Purpose:	Capture matchmaking events that pertain to us
//-----------------------------------------------------------------------------
void Addons::OnEvent( KeyValues *pEvent )
{
	char const *pEventName = pEvent->GetName();

	// See if the community map list has changed underneath us
	if ( !V_stricmp( "PublishedFile_Subscribed", pEventName ) )
	{
		// PublishedFileId_t fileID = pEvent->GetUint64( "publishedFileID", 0 );
	}	
	else if ( !V_stricmp( "PublishedFile_Unsubscribed", pEventName ) )
	{
		// PublishedFileId_t fileID = pEvent->GetUint64( "publishedFileID", 0 );
	}
}
//
void Addons::OnThink()
{
	BaseClass::OnThink();

	if ( GetLegacyData::IsInstalled() && m_pInstallingSupportPanel && !m_pInstallingSupportPanel->IsVisible() )
	{
		if ( m_pSupportRequiredPanel )
		{
			m_pSupportRequiredPanel->SetVisible( false );
			SetControlVisible( "IconInstallSupport", false );
			SetControlVisible( "BtnInstallSupport", false );
		}

		if ( m_pInstallingSupportPanel )
		{
			m_pInstallingSupportPanel->SetVisible( true );
		}
	}

	// If the 'installing' panel is visible, spin the spinner
	if ( m_pInstallingSupportPanel && m_pInstallingSupportPanel->IsVisible() )
	{
		static float flLastSpinnerTime = 0.0f;
		static int iSpinnerFrame = 0;

		vgui::ImagePanel *pSpinner = dynamic_cast< vgui::ImagePanel* >( m_pInstallingSupportPanel->FindChildByName( "SearchingIcon" ) );
		if ( pSpinner )
		{
			float flTime = Plat_FloatTime();
			if ( ( flLastSpinnerTime + 0.1f ) < flTime )
			{
				flLastSpinnerTime = flTime;
				pSpinner->SetFrame( iSpinnerFrame++ );
			}
		}

		// Lets check if the data has finished installing
		if ( GetLegacyData::IsInstalled() && !GetLegacyData::IsInstalling() )
		{
			m_pInstallingSupportPanel->SetVisible( false );

			// If we don't have any add-ons, show that message
			if ( !m_addonInfoList.Count() && m_LblNoAddons )
			{
				m_LblNoAddons->SetText( "#L4D360UI_No_Addons_Installed" );
				m_LblNoAddons->SetVisible( true );
				if ( m_drpFilterTags )
					m_drpFilterTags->SetEnabled( false );
			}
		}
	}

	// Keep our spinner spinning
	if ( m_pPreviewSpinner != NULL )
	{
		const int nAnimFrame = ( uint64 )( Plat_FloatTime() * 10 );
		m_pPreviewSpinner->SetFrame( nAnimFrame );
		
		if ( m_GplAddons->GetPanelItemCount() == 0 )
		{
			bool bAddonsInstalled = m_addonInfoList.Count() > 0;
			m_LblNoAddons->SetVisible( !bAddonsInstalled );
			m_pPreviewSpinner->SetVisible( false );

			if ( m_drpFilterTags )
				m_drpFilterTags->SetEnabled( bAddonsInstalled );
		}
		else
		{
			m_LblNoAddons->SetVisible( false );
			if ( m_drpFilterTags )
				m_drpFilterTags->SetEnabled( true );
			m_pPreviewSpinner->SetVisible( true );
		}
	}

#if !defined( NO_STEAM )

	// Deal with our add-on download spinner's state
	if ( m_pGlobalAddonSpinner != NULL )
	{
		const int nAnimFrame = ( uint64 )( Plat_FloatTime() * 10 );
		m_pGlobalAddonSpinner->SetFrame( nAnimFrame );
		m_pGlobalAddonSpinner->SetVisible( CL4DBasePanel::GetSingleton().AddOnsLoaded() == false );
	}

	// See if we're waiting for a preview image to finish downloading
	if ( m_PendingPreviewImageID )
	{
		StartAsyncWorkshopPreviewImageLoad( m_PendingPreviewImageID );
	}
#endif // !NO_STEAM
}

#if !defined( NO_STEAM )

// Receive an update message from Steam that a persona we care about has changed, so update our information internally
void Addons::Steam_OnPersonaUpdated( PersonaStateChange_t *pPersonaStateChanged )
{
	// A persona state change has been discovered, so update our internal references
	FOR_EACH_VEC( m_addonInfoList, itr )
	{
		if ( m_addonInfoList[itr].nAuthorId == pPersonaStateChanged->m_ulSteamID )
		{			
			GetPersonaNameForSteamID( m_addonInfoList[itr].szAuthor, ARRAYSIZE(m_addonInfoList[itr].szAuthor), pPersonaStateChanged->m_ulSteamID );
		}
	}

	// FIXME: Now, make sure we're not displaying one of these, and if so, update it
}

// 
void Addons::AddOnLoadComplete( void )
{
	// If there's a "conflict found" window open, we need to close it
	GenericConfirmation *pConfirmation = static_cast<GenericConfirmation*>( CL4DBasePanel::GetSingleton().GetWindow( WT_GENERICCONFIRMATION ) );
	if ( pConfirmation != NULL )
	{
		pConfirmation->OnClose();
	}

	SaveEnabledStates();
	Activate();
}

// Determine if a preview file for a Workshop item is downloaded and load the file if it is
bool Addons::StartAsyncWorkshopPreviewImageLoad( PublishedFileId_t unWorkshopID )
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

void Addons::ClearPreviewImage( void )
{
	// Must do this at this point on the main thread to ensure eviction
	if ( m_nPreviewImageId != -1 )
	{
		surface()->DestroyTextureID( m_nPreviewImageId );
		m_nPreviewImageId = -1;
	}
}

// Draw the preview image for the add-on, including transition effects
void Addons::DrawPreviewImage( void )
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
bool Addons::StartAsyncPreviewImageLoad( const char *lpszPreviewImageFilename )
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
void AddonPreviewImageLoaded( const FileAsyncRequest_t &asyncRequest, int numReadBytes, FSAsyncStatus_t err )
{
	// Notify the add-on window that we've finished
	Addons *pAddonsDialog = static_cast< Addons * >( CL4DBasePanel::GetSingleton().GetWindow( WT_ADDONS ) );
	if ( pAddonsDialog )
	{
		pAddonsDialog->PreviewImageLoaded( asyncRequest, numReadBytes, err );
	}
}	

// Start an async request for a file on disk
void Addons::LoadPreviewImageFromDisk( const char *lpszPreviewImageFilename )
{
	// Setup our async request
	FileAsyncRequest_t request;
	request.pszFilename = lpszPreviewImageFilename;
	request.pfnCallback = ::AddonPreviewImageLoaded;
	request.pContext = NULL;
	request.flags = FSASYNC_FLAGS_FREEDATAPTR|FSASYNC_FLAGS_SYNC;
#ifdef POSIX
	// TODO: The Addons::PreviewImageLoaded() callback is creating textures and whatnot using gl.
	//	When doing this asynchronously, it means that some random thread winds up trying to use
	//	gl without grabbing the context or anything, and you crash. So for now, do all this on the
	//	main thread in posix. If it's a perf issue, then we'll need to figure the context thing out.
	request.flags |= FSASYNC_FLAGS_SYNC;
#endif
	// We're now relying on this synchronous behavior on all platforms
	Assert( request.flags & FSASYNC_FLAGS_SYNC );

	// Schedule the async operation
	g_pFullFileSystem->AsyncRead( request, &m_hAsyncControl );
}

// On completion of a file load, read the JPEG and setup our dynamic texture ID
void Addons::PreviewImageLoaded( const FileAsyncRequest_t &asyncRequest, int nNumReadBytes, FSAsyncStatus_t err )
{
	if ( err == FSASYNC_OK )
	{
		int nWidth, nHeight;
		CUtlBuffer srcBuf;
		srcBuf.SetExternalBuffer( asyncRequest.pData, nNumReadBytes, 0, CUtlBuffer::READ_ONLY );
		CUtlBuffer dstBuf;

		// Read the preview JPEG to RGB
		if ( ImgUtl_ReadJPEGAsRGBA( srcBuf, dstBuf, nWidth, nHeight ) == CE_SUCCESS )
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

		// Transition into the image
		m_flTransitionStartTime = Plat_FloatTime() + 0.25f;
	}
	else
	{
		Assert( 0 );
	}
}

// Look through each VPK and 
void Addons::ValidateInstalledVPKs( bool bShowWarning )
{
	char szAddonVPKFullPath[MAX_PATH];
	char szModPath[MAX_PATH];
	GetPrimaryModDirectory( szModPath, MAX_PATH );

	// A list of files that we consider to be "non-colliding" if found in a VPK file
	CUtlMap< const char *, char >	mapWhitelist;
	mapWhitelist.SetLessFunc( CaselessStringLessThan );
	mapWhitelist.Insert( "addoninfo.txt", 1 );
	mapWhitelist.Insert( "addonimage.jpg", 1 );
	mapWhitelist.Insert( "addonimage.vtf", 1 );
	
	CUtlMap< const char *, char >	mapExtWhitelist;
	mapExtWhitelist.SetLessFunc( CaselessStringLessThan );
	mapExtWhitelist.Insert( "smd", 1 );
	mapExtWhitelist.Insert( "qc", 1 );
	mapExtWhitelist.Insert( "qci", 1 );

	// A dictionary of string vectors
	CUtlDict< CUtlVector< int > *, int > dictFilenames;

	bool bCollisionOccurred = false;

	// Build up a list of every filename each installed VPK has internally
	// For campaign vpks, only the mission files can conflict because only the active
	// campaign is loaded during gameplay. So add mission files from campaign vpks first,
	// then add files from the content vpks and look for conflicts.
	bool bCheckCampaigns = true;
	for ( int i = 0; i <= 1; ++i )
	{
		FOR_EACH_VEC( m_addonInfoList, itr )
		{
			// Clear this as a starting point
			m_addonInfoList[itr].bInConflict = false;

			// Only bother with active VPKs
			if ( m_addonInfoList[itr].bEnabled == false )
				continue;

  			if ( m_addonInfoList[itr].bCampaign != bCheckCampaigns )
  				continue;

			// Construct path to the VPK and create the object
			V_snprintf( szAddonVPKFullPath, sizeof( szAddonVPKFullPath ), "%s%s%c%s", szModPath, ADDONS_DIRNAME, CORRECT_PATH_SEPARATOR, m_addonInfoList[itr].szDirectory );
			CPackedStore mypack( szAddonVPKFullPath, g_pFullFileSystem );
			if ( mypack.IsEmpty() == false )
			{
				// Pull our file list out of the VPK in question
				CUtlStringList strFiles;
				CUtlStringList strMissions;
				mypack.GetFileList( strFiles, false, true );

				// Handle mission scripts separately, they're the only files in campaign vpks for which we care about conflicts
				if ( m_addonInfoList[itr].bCampaign )
				{
					mypack.GetFileList( "missions/*.txt", strMissions, false, true );
				}

				// Add the mission scripts first so we can catch conflicts
				FOR_EACH_VEC( strMissions, iter )
				{
					// Add a new entry into the dictionary if it doesn't exist
					const char *lpszFilename = strMissions[iter];
					int index = dictFilenames.Find( lpszFilename );
					if ( index == dictFilenames.InvalidIndex() )
					{
						index = dictFilenames.Insert( lpszFilename, new CUtlVector< int > );
					}

					// Add this VPK name into the list of VPKs with this file
					dictFilenames[index]->AddToTail( itr );
				}

				// Add each file into our known dictionary
				FOR_EACH_VEC( strFiles, strItr )
				{		
					// Reject whitelisted files
					const char *lpszFilename = strFiles[strItr];
					if ( mapWhitelist.Find( lpszFilename ) != mapWhitelist.InvalidIndex() )
						continue;

					// Get the file extension type
					char szFileExt[16];
					V_ExtractFileExtension( lpszFilename, szFileExt, sizeof(szFileExt) );
					if ( mapExtWhitelist.Find( szFileExt ) != mapExtWhitelist.InvalidIndex() )
						continue;

					// Add a new entry into the dictionary if it doesn't exist
					int index = dictFilenames.Find( lpszFilename );
					if ( index == dictFilenames.InvalidIndex() )
					{
						index = dictFilenames.Insert( lpszFilename, new CUtlVector< int > );
					}

					if ( !bCheckCampaigns )
					{
						// Add this VPK name into the list of VPKs with this file
						dictFilenames[index]->AddToTail( itr );
					}
				}
				
				// Clean up the data
				strFiles.PurgeAndDeleteElements();
				strMissions.PurgeAndDeleteElements();
			}
		}

		bCheckCampaigns = false;
	}

	// Now, look for collisions in the compiled data
	for ( unsigned int itr = 0; itr < dictFilenames.Count(); itr++ )
	{
		// If it's unique, we're happy
		if ( dictFilenames[itr]->Count() <= 1 )
			continue;

		bCollisionOccurred = true;

		// We've found a collision!
		Msg("File %s collides in VPKs:\n", dictFilenames.GetElementName(itr), dictFilenames[itr]->Count() );
		
		// List every VPK that's in collision with another
		for ( int i = 0; i < dictFilenames[itr]->Count(); i++ )
		{
			// const char *lpszVPKName = dictFilenames[itr]->Element( i );
			int nAddonIndex = dictFilenames[itr]->Element( i );
			char szANSIName[128];
			g_pVGuiLocalize->ConvertUnicodeToANSI( m_addonInfoList[nAddonIndex].szName, szANSIName, sizeof(szANSIName) );
			Msg( "%s\n", szANSIName );

			// Mark that there's a conflict here
			m_addonInfoList[nAddonIndex].bInConflict = true;
		}
	}

	// Give an "all clear" message if things are in a good state
	if ( bCollisionOccurred && bShowWarning )
	{
		// Save our current state because we're about to mess it up
		if ( m_bAddonItemsPopulated )
		{
			SaveEnabledStates();
		}

		// Show them a confirmation prompt
		GenericConfirmation *pConfirmation = 
			static_cast<GenericConfirmation*>( CL4DBasePanel::GetSingleton().OpenWindow( WT_GENERICCONFIRMATION, this, false ) );		

		if ( pConfirmation != NULL )
		{
			GenericConfirmation::Data_t data;
			data.bCancelButtonEnabled = false;
			data.bOkButtonEnabled = true;
			data.pWindowTitle = "#L4D_PLUGIN_WARNING_TITLE";
			data.pMessageText = "#L4D360UI_ADDON_CONFLICT_WARNING";
			pConfirmation->SetUsageData( data );
			m_bWarnedOfCollision = true;
		}
	}

	// Clean up our dynamic memory
	dictFilenames.PurgeAndDeleteElements();
}

class CJpegSourceMgr : public jpeg_source_mgr
{
public:
	CJpegSourceMgr()
	{
		this->init_source = &CJpegSourceMgr::imp_init_source;
		this->fill_input_buffer = &CJpegSourceMgr::imp_fill_input_buffer;
		this->skip_input_data = &CJpegSourceMgr::imp_skip_input_data;
		this->resync_to_restart = &CJpegSourceMgr::imp_resync_to_restart;
		this->term_source = &CJpegSourceMgr::imp_term_source;

		this->next_input_byte = 0;
		this->bytes_in_buffer = 0;
	}

	static void error_exit ( j_common_ptr cinfo )
	{
		/* Always display the message */
		(*cinfo->err->output_message) (cinfo);

		/* Let the memory manager delete any temp files before we die */
		jpeg_destroy(cinfo);

		//exit( EXIT_FAILURE );
		// FIXME: Can't we get a better error than this?
	}

	static void imp_init_source(j_decompress_ptr cinfo)
	{
	}

	static boolean imp_fill_input_buffer(j_decompress_ptr cinfo)
	{
		Assert( false ); // They should never need to call these functions since we give them all the data up front.
		return 0;
	}

	static void imp_skip_input_data(j_decompress_ptr cinfo, long num_bytes)
	{
		Assert( false ); // They should never need to call these functions since we give them all the data up front.
	}

	static boolean imp_resync_to_restart(j_decompress_ptr cinfo, int desired)
	{
		Assert( false ); // They should never need to call these functions since we give them all the data up front.
		return false;
	}

	static void imp_term_source(j_decompress_ptr cinfo)
	{
	}

public:
	//	CUtlVector<char> m_Data;
};

Addons::ConversionErrorType ImgUtl_ReadJPEGAsRGBA( CUtlBuffer &srcBuf, CUtlBuffer &dstBuf, int &width, int &height )
{
#if !defined( _X360 )
	// Point directly to our CUtlBuffer data
	CJpegSourceMgr jpgMgr;
	jpgMgr.bytes_in_buffer = srcBuf.Size();
	jpgMgr.next_input_byte = (unsigned char*) srcBuf.Base();

	// Load the jpeg
	struct jpeg_decompress_struct jpegInfo;
	struct ValveJpegErrorHandler_t jerr;

	memset( &jpegInfo, 0, sizeof( jpegInfo ) );
	jpegInfo.err = jpeg_std_error(&jerr.m_Base);
	jpegInfo.err->error_exit = &ValveJpegErrorHandler;

	// create the decompress struct.
	jpeg_create_decompress(&jpegInfo);

	if ( setjmp( jerr.m_ErrorContext ) )
	{
		// Get here if there is any error
		jpeg_destroy_decompress( &jpegInfo );
		return Addons::CE_ERROR_PARSING_SOURCE;
	}

	// Set our source
	jpegInfo.src = &jpgMgr;

	// read in the jpeg header and make sure that's all good.
	if (jpeg_read_header(&jpegInfo, TRUE) != JPEG_HEADER_OK)
	{
		//fclose( infile );
		//g_pFullFileSystem->Close( fileHandle );
		return Addons::CE_ERROR_PARSING_SOURCE;
	}

	// start the decompress with the jpeg engine.
	if ( !jpeg_start_decompress(&jpegInfo) )
	{
		jpeg_destroy_decompress(&jpegInfo);
		return Addons::CE_ERROR_PARSING_SOURCE;
	}

	// We only support 24-bit JPEG's
	if ( jpegInfo.out_color_space != JCS_RGB || jpegInfo.output_components != 3 )
	{
		jpeg_destroy_decompress(&jpegInfo);
		return Addons::CE_SOURCE_FILE_SIZE_NOT_SUPPORTED;
	}

	// now that we've started the decompress with the jpeg lib, we have the attributes of the
	// image ready to be read out of the decompress struct.
	JSAMPROW row_pointer[1];
	int row_stride;
	int cur_row = 0;

	// image attributes
	int image_height;
	int image_width;

	row_stride = jpegInfo.output_width * 4;
	image_height = jpegInfo.image_height;
	image_width = jpegInfo.image_width;
	int mem_required = jpegInfo.image_height * row_stride;

	// Alloc a temporary buffer to serialize to
	dstBuf.EnsureCapacity( mem_required  );
	unsigned char *pDstBuf = (unsigned char *) dstBuf.PeekPut();

	// read in all the scan lines of the image into our image data buffer.
	bool working = true;
	while (working && (jpegInfo.output_scanline < jpegInfo.output_height))
	{
		unsigned char *pRow = &(pDstBuf[cur_row * row_stride]);
		row_pointer[0] = pRow;
		if ( !jpeg_read_scanlines(&jpegInfo, row_pointer, 1) )
		{
			working = false;
		}

		// Expand the row RGB -> RGBA
		for ( int x = image_width-1 ; x >= 0 ; --x )
		{
			pRow[x*4+3] = 0xff;
			pRow[x*4+2] = pRow[x*3+2];
			pRow[x*4+1] = pRow[x*3+1];
			pRow[x*4] = pRow[x*3];
		}

		++cur_row;
	}

	// Clean up
	jpeg_destroy_decompress(&jpegInfo);

	// Check success status
	if ( !working )
	{
		dstBuf.Purge();
		return Addons::CE_ERROR_PARSING_SOURCE;
	}

	// Place our read point at the end of the file
	dstBuf.SeekPut( CUtlBuffer::SEEK_CURRENT, mem_required );

	// OK!
	width = image_width;
	height = image_height;
	return Addons::CE_SUCCESS;

#else
	errcode = CE_SOURCE_FILE_FORMAT_NOT_SUPPORTED;
	return NULL;
#endif
}
