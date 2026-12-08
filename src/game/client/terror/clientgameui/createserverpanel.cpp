//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "clientgameui/clientgameuipanel.h"
#include "keyvalues.h"
#include <vgui_controls/imagepanel.h>
#include <vgui_controls/button.h>
#include <vgui/ilocalize.h>
#include "filesystem.h"
#include "tier0/icommandline.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


using namespace vgui;

//--------------------------------------------------------------------------------------------------------
static ClientGameUIPanel *s_createServerPanel = NULL;
class CMissionPanel;


//--------------------------------------------------------------------------------------------------------
class CreateServerPanel : public ClientGameUIPanel
{
	typedef ClientGameUIPanel BaseClass;
public:
	CreateServerPanel();
	~CreateServerPanel()
	{
		s_createServerPanel = NULL;
	}

	virtual void OnCommand( const char *command );
	void SetSelectedChapterIndex( int index );

private:
	void SetChapterPageVisible( int index );
	int m_iCurrentVisibleChapterPage;
	int m_iSelectedChapter;

	void StartGame( void );

	CUtlVector<CMissionPanel *> m_ChapterPanels;
	Button		*m_pPlayButton;
	Button		*m_pNextButton;
	Button		*m_pPrevButton;
};


//--------------------------------------------------------------------------------------------------------
struct mission_t
{
	KeyValues *data;
};
static int __cdecl MissionSortFunc(const void *elem1, const void *elem2)
{
	KeyValues *data1 = ((mission_t *)elem1)->data;
	KeyValues *data2 = ((mission_t *)elem2)->data;

	// Look first at the sortPriority
	int priority1 = data1->GetInt( "SortPriority", 9999 );
	int priority2 = data2->GetInt( "SortPriority", 9999 );
	if ( priority1 != priority2 )
	{
		return priority1 < priority2;
	}

	// Sort by title as a fallback
	return strcmp( data1->GetString( "title" ), data2->GetString( "title" ) );
}


//--------------------------------------------------------------------------------------------------------
// sort function used in displaying chapter list
struct chapter_t
{
	char filename[32];
	int sortPriority;
	char startMap[32];
};
static int __cdecl ChapterSortFunc(const void *elem1, const void *elem2)
{
	chapter_t *c1 = (chapter_t *)elem1;
	chapter_t *c2 = (chapter_t *)elem2;

	return strcmp(c1->filename, c2->filename);
}

//--------------------------------------------------------------------------------------------------------
/**
 * invisible panel used for selecting a chapter panel
 */
class CSelectionOverlayPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CSelectionOverlayPanel, Panel );
public:
	CSelectionOverlayPanel( Panel *parent, CreateServerPanel *selectionTarget, int chapterIndex ) : BaseClass( parent, NULL )
	{
		m_iChapterIndex = chapterIndex;
		m_pSelectionTarget = selectionTarget;
		SetPaintEnabled(false);
		SetPaintBackgroundEnabled(false);
	}

	virtual void OnMousePressed( vgui::MouseCode code )
	{
		if (GetParent()->IsEnabled())
		{
			m_pSelectionTarget->SetSelectedChapterIndex( m_iChapterIndex );
		}
	}

	virtual void OnMouseDoublePressed( vgui::MouseCode code )
	{
		// call the panel
		OnMousePressed( code );
		if (GetParent()->IsEnabled())
		{
			PostMessage( m_pSelectionTarget, new KeyValues("Command", "command", "play") );
		}
	}

private:
	int m_iChapterIndex;
	CreateServerPanel *m_pSelectionTarget;
};

//--------------------------------------------------------------------------------------------------------
/**
 * selectable item with screenshot for an individual chapter in the dialog
 */
class CMissionPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CMissionPanel, vgui::EditablePanel );

	ImagePanel *m_pLevelPicBorder;
	ImagePanel *m_pLevelPic;
	Label *m_pChapterNameLabel;

	Color m_TextColor;
	Color m_DisabledColor;
	Color m_SelectedColor;
	Color m_FillColor;

	char m_szConfigFile[_MAX_PATH];

	bool m_bTeaserChapter;

	char m_startMap[MAX_MAP_NAME];

public:
	CMissionPanel( CreateServerPanel *parent, int chapterIndex, KeyValues *data ) : BaseClass( parent, NULL )
	{
		const char *chapterConfigFile = data->GetString( "Screenshot" );
		const char *chapterName = data->GetString( "Title" );

		KeyValues *maps = data->FindKey( "maps", true );
		V_strncpy( m_startMap, maps->GetString( "1" ), sizeof( m_startMap ) );

		Q_strncpy( m_szConfigFile, chapterConfigFile, sizeof(m_szConfigFile) );

		m_pLevelPicBorder = SETUP_PANEL( new ImagePanel( this, "LevelPicBorder" ) );
		m_pLevelPic = SETUP_PANEL( new ImagePanel( this, "LevelPic" ) );

		m_pChapterNameLabel = new Label( this, "ChapterNameLabel", chapterName );

		SetPaintBackgroundEnabled( false );

		// the image has the same name as the config file
		char szMaterial[_MAX_PATH];
		Q_snprintf( szMaterial, sizeof(szMaterial), "missions/%s", chapterConfigFile );
		char *ext = strstr( szMaterial, "." );
		if ( ext )
		{
			*ext = 0;
		}
		m_pLevelPic->SetImage( szMaterial );

		LoadControlSettings("Resource/MissionPanel.res");

		int px, py;
		m_pLevelPicBorder->GetPos( px, py );
		SetSize( m_pLevelPicBorder->GetWide(), py + m_pLevelPicBorder->GetTall() );

		// create a selection panel the size of the page
		CSelectionOverlayPanel *overlay = new CSelectionOverlayPanel( this, parent, chapterIndex );
		overlay->SetBounds(0, 0, GetWide(), GetTall());
		overlay->MoveToFront();

		// HACK: Detect new episode teasers by the "Coming Soon" text
		wchar_t w_szStrTemp[256];
		m_pChapterNameLabel->GetText( w_szStrTemp, sizeof(w_szStrTemp)  );
		m_bTeaserChapter = !wcscmp(w_szStrTemp, L"Coming Soon");
	}

	virtual void ApplySchemeSettings( IScheme *pScheme )
	{
		m_TextColor = pScheme->GetColor( "NewGame.TextColor", Color(255, 255, 255, 255) );
		m_FillColor = pScheme->GetColor( "NewGame.FillColor", Color(255, 255, 255, 255) );
		m_DisabledColor = pScheme->GetColor( "NewGame.DisabledColor", Color(255, 255, 255, 255) );
		m_SelectedColor = pScheme->GetColor( "NewGame.SelectionColor", Color(255, 255, 255, 255) );

		BaseClass::ApplySchemeSettings( pScheme );
	}

	void SetSelected( bool state )
	{
		// update the text/border colors
		if ( !IsEnabled() )
		{
			m_pChapterNameLabel->SetFgColor( Color(0, 0, 0, 0) );
			m_pLevelPicBorder->SetFillColor( m_DisabledColor );
			m_pLevelPic->SetAlpha( 128 );
			return;
		}

		if ( state )
		{
			m_pChapterNameLabel->SetFgColor( m_SelectedColor );
			m_pLevelPicBorder->SetFillColor( m_SelectedColor );
		}
		else
		{
			m_pChapterNameLabel->SetFgColor( m_TextColor );
			m_pLevelPicBorder->SetFillColor( m_FillColor );
		}
		m_pLevelPic->SetAlpha( 255 );
	}

	const char *GetConfigFile()
	{
		return m_szConfigFile;
	}

	bool IsTeaserChapter()
	{
		return m_bTeaserChapter;
	}

	const char *GetStartMap( void )
	{
		return m_startMap;
	}
};


//--------------------------------------------------------------------------------------------------------
CreateServerPanel::CreateServerPanel() : ClientGameUIPanel( "CreateServer" )
{
	SetDeleteSelfOnClose(true);
	SetBounds(0, 0, 372, 160);
	SetSizeable( false );

	m_iCurrentVisibleChapterPage = 0;
	m_iSelectedChapter = -1;

	SetTitle("#GameUI_NewGame", true);

	m_pNextButton = new Button( this, "Next", "#gameui_next" );
	m_pPrevButton = new Button( this, "Prev", "#gameui_prev" );
	m_pPlayButton = new vgui::Button( this, "Play", "#GameUI_Play" );
	m_pPlayButton->SetCommand( "Play" );

	vgui::Button *cancel = new vgui::Button( this, "Cancel", "#GameUI_Cancel" );
	cancel->SetCommand( "Close" );

	// Read in missions from disk
	CUtlVector< mission_t > missions;

	FileFindHandle_t findHandle = NULL;
	const char *fileName = filesystem->FindFirst( "missions/*.txt", &findHandle );
	char szFullFileName[128];

	while ( fileName )
	{
		V_snprintf( szFullFileName, sizeof(szFullFileName), "missions/%s", fileName );
		KeyValues *data = new KeyValues( "mission" );
		if ( !data->LoadFromFile( filesystem, szFullFileName, "MOD" ) )
		{
			data->deleteThis();
		}
		else
		{
			data->SetString( "filename", szFullFileName );
			mission_t mission;
			mission.data = data;
			missions.AddToTail( mission );
		}
		fileName = filesystem->FindNext(findHandle);
	}

	filesystem->FindClose( findHandle );

	// sort the chapters
	qsort(missions.Base(), missions.Count(), sizeof(mission_t), &MissionSortFunc);

	// add chapters to combobox
	int i;
	for ( i=0; i<missions.Count(); ++i )
	{
		CMissionPanel *missionPanel = SETUP_PANEL( new CMissionPanel( this, i, missions[i].data ) );
		missionPanel->SetVisible( false );

		m_ChapterPanels.AddToTail( missionPanel );
	}

	for ( i=0; i<missions.Count(); ++i )
	{
		missions[i].data->deleteThis();
	}

	LoadControlSettings( "resource/CreateServer.res" );
	InvalidateLayout();

	// set page visible
	SetChapterPageVisible( 0 );

	// start the first item selected
	SetSelectedChapterIndex( 0 );
}


//--------------------------------------------------------------------------------------------------------
void CreateServerPanel::SetChapterPageVisible( int index )
{
	m_iCurrentVisibleChapterPage = index;

	for (int i = 0; i < m_ChapterPanels.Count(); i++)
	{
		if ( i >= index * 3 && i < (index + 1) * 3 )
		{
			m_ChapterPanels[i]->SetPos( (m_ChapterPanels[i]->GetWide() + 16) * (i % 3) + 24, 40 );
			m_ChapterPanels[i]->SetVisible( true );
			m_ChapterPanels[i]->SetSelected( false );
		}
		else
		{
			m_ChapterPanels[i]->SetVisible( false );
		}
	}

	if ( index == 0 )
	{
		m_pPrevButton->SetVisible( false );
		m_pPrevButton->SetEnabled( false );
	}
	else
	{
		m_pPrevButton->SetVisible( true );
		m_pPrevButton->SetEnabled( true );
	}

	if ( ( index + 1 ) * 3 >= m_ChapterPanels.Count() )
	{
		m_pNextButton->SetVisible( false );
		m_pNextButton->SetEnabled( false );
	}
	else if ( index == 0  && m_ChapterPanels.Count() < 4 ) // if there are less than 4 chapters show the next button but disabled
	{
		m_pNextButton->SetVisible( true );
		m_pNextButton->SetEnabled( false );
	}
	else
	{
		m_pNextButton->SetVisible( true );
		m_pNextButton->SetEnabled( true );
	}

	m_pPlayButton->SetEnabled( false );
}


//--------------------------------------------------------------------------------------------------------
void CreateServerPanel::SetSelectedChapterIndex( int index )
{
	m_iSelectedChapter = index;

	for (int i = 0; i < m_ChapterPanels.Count(); i++)
	{
		if ( i == index )
		{
			m_ChapterPanels[i]->SetSelected( true );
		}
		else
		{
			m_ChapterPanels[i]->SetSelected( false );
		}
	}

	m_pPlayButton->SetEnabled( true );
}


//--------------------------------------------------------------------------------------------------------
void CreateServerPanel::StartGame( void )
{
	if ( m_ChapterPanels.IsValidIndex(m_iSelectedChapter) )
	{
		const ConVar *sv_cheats = cvar->FindVar( "sv_cheats" );
		if ( !sv_cheats || !sv_cheats->GetBool() )
		{
			// reset server enforced cvars
//TODO:			ConCommandBase::RevertFlaggedCvars( FCVAR_REPLICATED );	

			// Cheats were disabled; revert all cheat cvars to their default values.
			// This must be done heading into multiplayer games because people can play
			// demos etc and set cheat cvars with sv_cheats 0.
//TODO:			ConCommandBase::RevertFlaggedCvars( FCVAR_CHEAT );
		}

		DevMsg( "FCVAR_CHEAT cvars reverted to defaults.\n" );

		char szMapCommand[1024];

		/*
		// create the command to execute
		V_snprintf(szMapCommand, sizeof( szMapCommand ), "disconnect\nwait\nwait\nsv_lan 1\nsetmaster enable\nmaxplayers %i\nsv_password \"%s\"\nhostname \"%s\"\nprogress_enable\nmap %s\n",
			m_pGameplayPage->GetMaxPlayers(),
			szPassword,
			szHostName,
			m_ChapterPanels[m_iSelectedChapter]->GetStartMap()
			);
			*/

		engine->ClientCmd( szMapCommand );
		OnClose();
	}
}


//--------------------------------------------------------------------------------------------------------
void CreateServerPanel::OnCommand( const char *command )
{
	if ( !stricmp( command, "Play" ) )
	{
		StartGame();
	}
	else if ( !stricmp( command, "Next" ) )
	{
		SetChapterPageVisible( m_iCurrentVisibleChapterPage + 1 );
	}
	else if ( !stricmp( command, "Prev" ) )
	{
		SetChapterPageVisible( m_iCurrentVisibleChapterPage - 1 );
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}


//--------------------------------------------------------------------------------------------------------
void CreateServerCommand( void )
{
	if ( !s_createServerPanel )
	{
		s_createServerPanel = new CreateServerPanel();
	}

	TheClientGameUI()->ShowPanel( s_createServerPanel );
}
ConCommand cl_create_server( "cl_create_server", CreateServerCommand );


//--------------------------------------------------------------------------------------------------------
