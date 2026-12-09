//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"

#include <convar.h>
#include "cdll_int.h"
#include <ienginevgui.h>
#include "filesystem.h"
#include <vgui/isystem.h>
#include "perfwizardpanel.h"
#include "vgui_int.h"

#include <vgui_controls/label.h>
#include <vgui_controls/urllabel.h>
#include <vgui_controls/combobox.h>
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <vgui_controls/scrollbar.h>
#include <vgui_controls/buildgroup.h>
#include <vgui_controls/imagelist.h>
#include <vgui_controls/textimage.h>
#include <vgui_controls/button.h>
#include <vgui_controls/checkbutton.h>
#include <vgui_controls/frame.h>
#include <vgui/ipanel.h>
#include <vgui/iinput.h>
#include <igameuifuncs.h>
#include <modes.h>
#include "materialsystem/materialsystem_config.h"
#include "cdll_client_int.h"
#include "tier0/icommandline.h"

#include <keyvalues.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar cl_perf_wizard_enable( "cl_perf_wizard_enable", "1", FCVAR_ARCHIVE, "Enables a performance-tuning wizard" );

static void UpdateApplied( void );

//--------------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------------
struct RatioToAspectMode_t
{
	int anamorphic;
	float aspectRatio;
};
RatioToAspectMode_t g_RatioToAspectModes[] =
{
	{	0,		4.0f / 3.0f },
	{	1,		16.0f / 9.0f },
	{	2,		16.0f / 10.0f },
	{	2,		1.0f },
};

//--------------------------------------------------------------------------------------------------------------
int GetScreenAspectMode( int width, int height )
{
	float aspectRatio = (float)width / (float)height;

	// just find the closest ratio
	float closestAspectRatioDist = 99999.0f;
	int closestAnamorphic = 0;
	for (int i = 0; i < ARRAYSIZE(g_RatioToAspectModes); i++)
	{
		float dist = fabs( g_RatioToAspectModes[i].aspectRatio - aspectRatio );
		if (dist < closestAspectRatioDist)
		{
			closestAspectRatioDist = dist;
			closestAnamorphic = g_RatioToAspectModes[i].anamorphic;
		}
	}

	return closestAnamorphic;
}

//--------------------------------------------------------------------------------------------------------------
void GetResolutionName( vmode_t *mode, char *sz, int sizeofsz )
{
	Q_snprintf( sz, sizeofsz, "%i x %i", mode->width, mode->height );
}

//--------------------------------------------------------------------------------------------------------------
bool GetNextSmallerResolution( int& width, int& height, bool& windowed )
{
	// get full video mode list
	vmode_t *plist = NULL;
	int count = 0;
	gameuifuncs->GetVideoModes( &plist, &count );

	// Get the current resolution
	const MaterialSystem_Config_t &config = materials->GetCurrentConfigForVideoCard();
	int currentWidth = config.m_VideoMode.m_Width;
	int currentHeight = config.m_VideoMode.m_Height;
	windowed = config.Windowed();

	int currentAspectMode = GetScreenAspectMode( currentWidth, currentHeight );

	width = 0;
	height = 0;

	// Iterate modes, looking for one that is just smaller than currentWidth and currentHeight while retaining the aspect ratio
	for (int i = 0; i < count; i++, plist++)
	{
		int aspectMode = GetScreenAspectMode( plist->width, plist->height );
		if ( aspectMode != currentAspectMode )
		{
			continue;
		}

		if ( plist->width < width || plist->width > currentWidth )
		{
			continue;
		}

		if ( plist->height < height || plist->height > currentHeight )
		{
			continue;
		}

		if ( plist->width == currentWidth && plist->height == currentHeight )
		{
			continue; // width or height can be the same, but not both
		}

		width = plist->width;
		height = plist->height;
	}

	if ( !width || !height )
		return false;

	return true;
}

//--------------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------------
class PerfWizardPanel : public vgui::Frame
{
	typedef vgui::Frame BaseClass;
public:
	PerfWizardPanel( const KeyValues *level, bool isUndo );
	virtual ~PerfWizardPanel();

	virtual void ShowWindow( void );
	void DoModal( void );
	virtual void PerformLayout( void );

	virtual void OnCommand( const char *command );

	virtual void OnThink( void );

private:
	void ApplyLevel( void );
	void ShowDetails( bool details, bool center = false );

	KeyValues *m_level;
	bool m_shouldCenter;
	bool m_shouldReposition;
	int m_newX;
	int m_newY;
	bool m_isUndo;
};

static PerfWizardPanel *s_perfWizardPanel = NULL;

//--------------------------------------------------------------------------------------------------------------
PerfWizardPanel::PerfWizardPanel( const KeyValues *level, bool isUndo ) : vgui::Frame( NULL, "PerfWizardPanel", true )
{
	if ( s_perfWizardPanel )
	{
		s_perfWizardPanel->SetParent( (vgui::Panel *)NULL );
		s_perfWizardPanel->DeletePanel();
	}

	m_level = level->MakeCopy();
	s_perfWizardPanel = this;
	m_isUndo = isUndo;

	ShowDetails( false, true );
}

//--------------------------------------------------------------------------------------------------------------
PerfWizardPanel::~PerfWizardPanel()
{
	s_perfWizardPanel = NULL;

	m_level->deleteThis();
}

//--------------------------------------------------------------------------------------------------------------
void PerfWizardPanel::ShowDetails( bool details, bool center )
{
	if ( center )
	{
		m_shouldCenter = true;
		m_shouldReposition = false;
	}
	else
	{
		m_shouldCenter = false;
		m_shouldReposition = true;
		GetPos( m_newX, m_newY );
	}

	if ( details )
	{
		if ( m_isUndo )
		{
			LoadControlSettings( "resource/PerfUndoPanelDetails.res" );
		}
		else
		{
			LoadControlSettings( "resource/PerfWizardPanelDetails.res" );
		}
	}
	else
	{
		if ( m_isUndo )
		{
			LoadControlSettings( "resource/PerfUndoPanel.res" );
		}
		else
		{
			LoadControlSettings( "resource/PerfWizardPanel.res" );
		}
	}

	vgui::Label *desc = dynamic_cast< vgui::Label * >(FindChildByName( "Description" ));
	if ( desc )
	{
		desc->SetText( m_level->GetWString( "Description" ) );
	}

	InvalidateLayout();
}

//--------------------------------------------------------------------------------------------------------------
void PerfWizardPanel::PerformLayout( void )
{
	BaseClass::PerformLayout();

	if ( m_shouldCenter )
	{
		m_shouldCenter = false;

		int x, y, w, h;
		GetBounds(x, y, w, h);

		int screenWide, screenTall;
		vgui::surface()->GetScreenSize( screenWide, screenTall );
		if ( x + w/2 != screenWide/2 )
		{
			SetPos( screenWide/2 - w/2, screenTall/2 - h/2 );
			GetBounds(x, y, w, h);
		}
	}
	else if ( m_shouldReposition )
	{
		SetPos( m_newX, m_newY );
	}
}

//--------------------------------------------------------------------------------------------------------------
void PerfWizardPanel::OnThink( void )
{
	// bail out if we've somehow gotten into a level (command-line launch?)
	if ( IsVisible() && engine->GetLevelName() && *engine->GetLevelName() )
	{
		SetVisible( false );
		OnCommand( "close" );
		return;
	}

	// We are created early on - it we don't pull ourselves to the front after a bit, we'll be darkened
	// when the main menu fades in.
	if ( gpGlobals->realtime < 2.0f )
	{
		MoveToFront();
	}

	BaseClass::OnThink();
}

//--------------------------------------------------------------------------------------------------------------
void PerfWizardPanel::ShowWindow( void )
{
	SetVisible( true );
	SetEnabled( true );
	MoveToFront();

	InvalidateLayout();
}

//--------------------------------------------------------------------------------------------------------------
void PerfWizardPanel::DoModal( void )
{
	ShowWindow();
	vgui::input()->SetAppModalSurface(GetVPanel());
}

//--------------------------------------------------------------------------------------------------------------
void PerfWizardPanel::OnCommand( const char *command )
{
	if ( !Q_strcmp( command, "showdetails" ) )
	{
		ShowDetails( true );
		return;
	}

	if ( !Q_strcmp( command, "hidedetails" ) )
	{
		ShowDetails( false );
		return;
	}

	if ( !Q_strcmp( command, "trynewlevel" ) )
	{
		ApplyLevel();
	}

	if ( !Q_strcmp( command, "trynewlevel" ) || !Q_strcmp( command, "keepcurrent" ) )
	{
		// set the cl_perf_wizard_enable ConVar
		vgui::CheckButton *check = dynamic_cast< vgui::CheckButton * >( FindChildByName( "DontAskCheckButton" ) );
		if ( check && check->IsSelected() )
		{
			cl_perf_wizard_enable.SetValue( 0 );
		}

		// regardless of if we rolled back or not, we're done with this info.
		if ( m_isUndo )
		{
			filesystem->RemoveFile( "cfg/perfundo.vdf", "MOD" );
			filesystem->RemoveFile( "cfg/perfdata.vdf", "MOD" );
		}
	}

	BaseClass::OnCommand(command);

	Close();
}

//--------------------------------------------------------------------------------------------------------------
void PerfWizardPanel::ApplyLevel( void )
{
	KeyValues *undo = new KeyValues( "perfundo" );
	undo->SetString( "Description", m_level->GetString( "UndoDescription" ) );
	bool changed = false;

	KeyValues *criteria = m_level->FindKey( "ConVars", false );
	if ( criteria )
	{
		for ( KeyValues *convars = criteria->GetFirstSubKey(); convars != NULL; convars = convars->GetNextKey() )
		{
			const ConVar *cv = cvar->FindVar( convars->GetName() );
			if ( !cv )
				continue;

			if ( !Q_stricmp( cv->GetString(), convars->GetString() ) )
				continue;

			changed = true;

			KeyValues *undoConVars = undo->FindKey( "ConVars", true );
			if ( undoConVars )
			{
				undoConVars->SetString( cv->GetName(), cv->GetString() );
			}

			engine->ClientCmd( VarArgs( "%s %s\n", convars->GetName(), convars->GetString() ) );
		}
	}

	criteria = m_level->FindKey( "Resolution", false );
	if ( criteria )
	{
		int width, height;
		bool windowed;

		bool found = false;
		if ( m_isUndo )
		{
			width = criteria->GetInt( "width" );
			height = criteria->GetInt( "height" );
			windowed = (criteria->GetInt( "windowed" ) != 0);

			const MaterialSystem_Config_t &config = materials->GetCurrentConfigForVideoCard();
			found = width > 0 && height > 0 && 
				( width != config.m_VideoMode.m_Width ||
				height != config.m_VideoMode.m_Height ||
				windowed != config.Windowed() );
		}
		else
		{
			found = GetNextSmallerResolution( width, height, windowed );
		}

		if ( found )
		{
			changed = true;

			KeyValues *undoResolution = undo->FindKey( "Resolution", true );
			if ( undoResolution )
			{
				const MaterialSystem_Config_t &config = materials->GetCurrentConfigForVideoCard();
				undoResolution->SetInt( "width", config.m_VideoMode.m_Width );
				undoResolution->SetInt( "height", config.m_VideoMode.m_Height );
				undoResolution->SetInt( "windowed", windowed );
			}

			// set mode
			char szCmd[ 256 ];
			Q_snprintf( szCmd, sizeof( szCmd ), "mat_setvideomode %i %i %i\n", width, height, windowed ? 1 : 0 );
			engine->ClientCmd( szCmd );
		}
	}

	if ( changed )
	{
		if ( !m_isUndo )
		{
			undo->SaveToFile( filesystem, "cfg/perfundo.vdf", "MOD" );
			UpdateApplied();
		}
		undo->deleteThis();

		engine->ClientCmd( "host_writeconfig\n" );
		engine->ClientCmd( "mat_savechanges\n" );
	}
}

//--------------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------------
class PerfWizard : public IPerfWizard
{
public:
	PerfWizard() : m_done( false ) {}
	virtual void Start( void );
	virtual void Update( void );
	virtual void VGui_Shutdown( void );

	void UpdateApplied( void );

private:
	bool m_done;
	bool m_updateApplied;
	float m_levelInitTime;
};

//--------------------------------------------------------------------------------------------------------------
static PerfWizard s_perfWizard;
IPerfWizard *ThePerfWizard( void )
{
	return &s_perfWizard;
}

//--------------------------------------------------------------------------------------------------------------
void UpdateApplied( void )
{
	s_perfWizard.UpdateApplied();
}

//--------------------------------------------------------------------------------------------------------------
void PerfWizard::UpdateApplied( void )
{
	m_updateApplied = true;	// we've applied an update this session
	m_levelInitTime = 0.0f;	// we haven't been in a game since we applied an update
	m_done = false;			// we need to try opening the dialog again later
}

//--------------------------------------------------------------------------------------------------------------
bool IsFPSAcceptableForLevel( KeyValues *level, int minAveragedClientFPS )
{
	int acceptableFPS = level->GetInt( "acceptableFPS" );
	if ( minAveragedClientFPS >= acceptableFPS )
	{
		return true;	// we've got better FPS than this level - stop here
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------------
bool AreCriteriaMetForLevel( KeyValues *level )
{
	KeyValues *criteria = level->FindKey( "ConVars", false );
	if ( criteria )
	{
		for ( KeyValues *convars = criteria->GetFirstSubKey(); convars != NULL; convars = convars->GetNextKey() )
		{
			const ConVar *cv = cvar->FindVar( convars->GetName() );
			if ( !cv )
				continue;

			if ( !Q_stricmp( cv->GetString(), convars->GetString() ) )
				continue;

			return false;
		}
	}

	criteria = level->FindKey( "Resolution", false );
	if ( criteria )
	{
		int width, height;
		bool windowed;
		if ( GetNextSmallerResolution( width, height, windowed ) )
		{
			return false;
		}
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------------
void PerfWizard::Start( void )
{
}

//--------------------------------------------------------------------------------------------------------------
void PerfWizard::Update( void )
{
	if ( m_done )
	{
		return;
	}

	if ( engine->IsDrawingLoadingImage() || (engine->GetLevelName() && *engine->GetLevelName()) )
	{
		if ( m_updateApplied && engine->GetLevelName() && *engine->GetLevelName() && m_levelInitTime == 0.0f )
		{
			m_levelInitTime = gpGlobals->realtime;
		}

		return;
	}

	if ( m_updateApplied )
	{
		// We made changes this session.  Watch for us to play a level and disconnect.
		if ( m_levelInitTime > 0.0f && m_levelInitTime < gpGlobals->realtime + 30.0f )
		{
		}
		else
		{
			m_levelInitTime = 0.0f;
			return;
		}
	}

	m_done = true;

	KeyValues *undo = new KeyValues( "perfundo" );
	if ( undo->LoadFromFile( filesystem, "cfg/perfundo.vdf", "MOD" ) )
	{
		s_perfWizardPanel = new PerfWizardPanel( undo, true );
		s_perfWizardPanel->SetParent( enginevgui->GetPanel( PANEL_GAMEUIDLL ) );
		s_perfWizardPanel->ShowWindow();

		undo->deleteThis();
		return;
	}
	undo->deleteThis();

	if ( !cl_perf_wizard_enable.GetBool() )
	{
		return;
	}

	if ( CommandLine()->FindParm( "-makereslists" ) )
	{
		return;
	}

	KeyValues *data = new KeyValues( "GameInfo" );
	if ( data->LoadFromFile( filesystem, "GameInfo.txt", "MOD" ) )
	{
		if ( !data->GetInt( "perfwizard" ) )
		{
			data->deleteThis();
			return;
		}
	}
	data->deleteThis();

	data = new KeyValues( "perfdata" );
	if ( data->LoadFromFile( filesystem, "cfg/perfdata.vdf", "MOD" ) )
	{
		float minAveragedClientFPS = data->GetFloat( "minAveragedClientFPS" );

		KeyValues *levels = new KeyValues( "perflevels" );
		if ( levels->LoadFromFile( filesystem, "resource/perflevels.vdf", "MOD" ) )
		{
			KeyValues *level = levels->GetFirstSubKey();
			while ( level )
			{
				if ( IsFPSAcceptableForLevel( level, minAveragedClientFPS ) )
				{
					break;
				}

				if ( !AreCriteriaMetForLevel( level ) )
				{
					s_perfWizardPanel = new PerfWizardPanel( level, false );
					s_perfWizardPanel->SetParent( enginevgui->GetPanel( PANEL_GAMEUIDLL ) );
					s_perfWizardPanel->ShowWindow();
					break;
				}

				level = level->GetNextKey();
			}
		}

		levels->deleteThis();
	}

	data->deleteThis();
}

//--------------------------------------------------------------------------------------------------------------
void PerfWizard::VGui_Shutdown( void )
{
	if ( s_perfWizardPanel )
	{
		s_perfWizardPanel->SetParent( (vgui::Panel *)NULL );
		s_perfWizardPanel->DeletePanel();
		s_perfWizardPanel = NULL;
	}
}

//--------------------------------------------------------------------------------------------------------------
