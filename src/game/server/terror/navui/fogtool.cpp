//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "fogtool.h"
#include "terrornav.h"
#include "fogcontroller.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifdef SERVER_USES_VGUI

using namespace vgui;


//--------------------------------------------------------------------------------------------------------
FogEditToolPanel::FogEditToolPanel( vgui::Panel *parent, const char *toolName ) : CNavUIToolPanel( parent, toolName )
{
	m_fogCombo = new CNavUIComboBox( this, "FogCombo", 10, false );
	m_fogEnabled = new CNavUICheckButton( this, "FogEnabled", "Enabled" );
	m_fogBlend = new CNavUICheckButton( this, "FogBlend", "Blended" );
	m_fogPrimaryColor = new CNavUITextEntry( this, "FogPrimaryColor" );
	m_fogSecondaryColor = new CNavUITextEntry( this, "FogSecondaryColor" );
	m_fogDirection = new CNavUITextEntry( this, "FogDirection" );
	m_fogStart = new CNavUITextEntry( this, "FogStart" );
	m_fogEnd = new CNavUITextEntry( this, "FogEnd" );
	m_fogFarZ = new CNavUITextEntry( this, "FogFarZ" );
	LoadControlSettings( "Resource/UI/NavTools/FogEditTool.res" );
	m_isDirtyQueued = false;
}


//--------------------------------------------------------------------------------------------------------
void FogEditToolPanel::Init( void )
{
	engine->ServerCommand( "nav_edit 1\n" );
	engine->ServerCommand( "nav_fog_edit 1\n" );
	SetDirty( false );

	const char *active = TheTerrorNavMesh()->FogPlaceToName( TheTerrorNavMesh()->GetEditFogPlace() );
	if ( !active )
	{
		active = TheTerrorNavMesh()->FogPlaceToName( 1 );
		if ( active )
		{
			engine->ServerCommand( UTIL_VarArgs( "nav_fog_set %s\n", active ) );
		}
	}

	m_cleanFogPlace = TheTerrorNavMesh()->NameToFogPlace( active );
	TheTerrorNavMesh()->GetFogParams( m_cleanFogPlace, &m_cleanFogParams );

	// Populate combo box
	int activeIndex = -1;
	for ( int i=0; i<TheTerrorNavMesh()->GetFogPlaceCount(); ++i )
	{
		const char *name = TheTerrorNavMesh()->FogPlaceToName( i );
		if ( name && *name )
		{
			KeyValues *kv = new KeyValues("UserData", "name", name );
			if ( active && FStrEq( name, active ) )
			{
				activeIndex = m_fogCombo->AddItem( name, kv );
			}
			else
			{
				m_fogCombo->AddItem( name, kv );
			}
			kv->deleteThis();
		}
	}

	m_fogCombo->AddActionSignalTarget( GetVPanel() );

	m_fogCombo->ActivateItemByRow( activeIndex );
	m_fogEnabled->AddActionSignalTarget( GetVPanel() );
	m_fogBlend->AddActionSignalTarget( GetVPanel() );
}


//--------------------------------------------------------------------------------------------------------
void FogEditToolPanel::Shutdown( void )
{
	engine->ServerCommand( "nav_fog_edit 0\n" );
}


//--------------------------------------------------------------------------------------------------------
void FogEditToolPanel::PerformLayout( void )
{
	Panel *parent = GetParent();
	if ( parent )
	{
		int w, h;
		parent->GetSize( w, h );
		SetBounds( 0, 0, w, h );
	}

	BaseClass::PerformLayout();
}


//--------------------------------------------------------------------------------------------------------
void FogEditToolPanel::OnThink( void )
{
	BaseClass::OnThink();

	if ( m_isDirtyQueued )
	{
		m_isDirtyQueued = false;
		SetDirty( m_queuedDirtyVal );
	}
}


//--------------------------------------------------------------------------------------------------------
void FogEditToolPanel::SetDirty( bool val )
{
	m_dirty = val;

	vgui::Button *applyButton = dynamic_cast< vgui::Button * >(FindChildByName( "ApplyChanges" ));
	if ( applyButton )
	{
		applyButton->SetEnabled( m_dirty );
	}
}


//--------------------------------------------------------------------------------------------------------
void FogEditToolPanel::QueueSetDirty( bool val )
{
	m_isDirtyQueued = true;
	m_queuedDirtyVal = val;
}


//--------------------------------------------------------------------------------------------------------
void FogEditToolPanel::OnCommand( const char *command )
{
	if ( FStrEq( "ApplyChanges", command ) )
	{
		SetDirty( false );
		return;
	}

	if ( FStrEq( "RevertChanges", command ) )
	{
		TheTerrorNavMesh()->RevertFogParams( m_cleanFogPlace );
		LoadFogValuesIntoControls();
		QueueSetDirty( false );
		return;
	}

	if ( FStrEq( "SaveMission", command ) )
	{
		engine->ServerCommand( "mission_save\n" );
		SetDirty( false );
		return;
	}

	BaseClass::OnCommand( command );
}


//--------------------------------------------------------------------------------------------------------
void FogEditToolPanel::LoadFogValuesIntoControls( void )
{
	fogparams_t fog;
	if ( TheTerrorNavMesh()->GetFogParams( m_cleanFogPlace, &fog ) )
	{
		m_fogEnabled->SetSelected( fog.enable );
		m_fogBlend->SetSelected( fog.blend );
		m_fogPrimaryColor->SetText( UTIL_VarArgs( "%d %d %d",
			fog.colorPrimary.Get().r,
			fog.colorPrimary.Get().g,
			fog.colorPrimary.Get().b ) );
		m_fogSecondaryColor->SetText( UTIL_VarArgs( "%d %d %d",
			fog.colorSecondary.Get().r,
			fog.colorSecondary.Get().g,
			fog.colorSecondary.Get().b ) );
		m_fogDirection->SetText( UTIL_VarArgs( "%d %d %d",
			(int)fog.dirPrimary.Get()[0],
			(int)fog.dirPrimary.Get()[1],
			(int)fog.dirPrimary.Get()[2] ) );
		m_fogStart->SetText( UTIL_VarArgs( "%d", (int)fog.start.Get() ) );
		m_fogEnd->SetText( UTIL_VarArgs( "%d", (int)fog.end.Get() ) );
		m_fogFarZ->SetText( UTIL_VarArgs( "%d", (int)fog.farz.Get() ) );
	}
}


//--------------------------------------------------------------------------------------------------------
void FogEditToolPanel::OnTextChanged( KeyValues *data )
{
	Panel *panel = reinterpret_cast<vgui::Panel *>( data->GetPtr("panel") );

	vgui::ComboBox *box = dynamic_cast<vgui::ComboBox *>( panel );
	if( box == m_fogCombo )
	{
		KeyValues *kv = box->GetActiveItemUserData();
		if ( kv )
		{
			const char *name = kv->GetString( "name" );
			engine->ServerCommand( UTIL_VarArgs( "nav_fog_set %s\n", name ) );

			// Update settings
			Place fogPlace = TheTerrorNavMesh()->NameToFogPlace( name );
			if ( fogPlace != UNDEFINED_PLACE )
			{
				if ( m_dirty )
				{
					TheTerrorNavMesh()->SetFogParams( m_cleanFogPlace, &m_cleanFogParams );
					SetDirty( false );
				}

				m_cleanFogPlace = fogPlace;
				TheTerrorNavMesh()->GetFogParams( m_cleanFogPlace, &m_cleanFogParams );

				LoadFogValuesIntoControls();
			}
		}

		return;
	}

	vgui::TextEntry *entry = dynamic_cast< vgui::TextEntry * >(panel);
	if ( entry )
	{
		char text[64];
		entry->GetText( text, sizeof( text ) );

		fogparams_t fog;
		Place fogPlace = TheTerrorNavMesh()->GetEditFogPlace();
		if ( !TheTerrorNavMesh()->GetFogParams( fogPlace, &fog ) )
		{
			return;
		}

		if ( entry == m_fogPrimaryColor )
		{
			int r, g, b;
			if ( 3 == sscanf( text, "%d %d %d", &r, &g, &b ) )
			{
				const_cast< color32 * >(&fog.colorPrimary.Get())->r = r;
				const_cast< color32 * >(&fog.colorPrimary.Get())->g = g;
				const_cast< color32 * >(&fog.colorPrimary.Get())->b = b;
			}
		}
		else if ( entry == m_fogSecondaryColor )
		{
			int r, g, b;
			if ( 3 == sscanf( text, "%d %d %d", &r, &g, &b ) )
			{
				const_cast< color32 * >(&fog.colorSecondary.Get())->r = r;
				const_cast< color32 * >(&fog.colorSecondary.Get())->g = g;
				const_cast< color32 * >(&fog.colorSecondary.Get())->b = b;
			}
		}
		else if ( entry == m_fogDirection )
		{
			int x, y, z;
			if ( 3 == sscanf( text, "%d %d %d", &x, &y, &z ) )
			{
				const_cast< Vector * >(&fog.dirPrimary.Get())->Init( x, y, z );
			}
		}
		else if ( entry == m_fogStart )
		{
			*const_cast< float * >(&fog.start.Get()) = atoi( text );
		}
		else if ( entry == m_fogEnd )
		{
			*const_cast< float * >(&fog.end.Get()) = atoi( text );
		}
		else if ( entry == m_fogFarZ )
		{
			*const_cast< float * >(&fog.farz.Get()) = atoi( text );
		}

		fogparams_t oldFog;
		TheTerrorNavMesh()->GetFogParams( fogPlace, &oldFog );
		if ( oldFog != fog )
		{
			SetDirty( true );
		}
		TheTerrorNavMesh()->SetFogParams( fogPlace, &fog );
		return;
	}
}


//--------------------------------------------------------------------------------------------------------
void FogEditToolPanel::OnCheckButtonChecked( vgui::Panel *panel )
{
	vgui::CheckButton *checkButton = dynamic_cast< vgui::CheckButton * >(panel);
	if ( checkButton )
	{
		bool isSelected = checkButton->IsSelected();

		fogparams_t fog;
		Place fogPlace = TheTerrorNavMesh()->GetEditFogPlace();
		if ( !TheTerrorNavMesh()->GetFogParams( fogPlace, &fog ) )
		{
			return;
		}

		if ( checkButton == m_fogEnabled )
		{
			*const_cast< bool * >(&fog.enable.Get()) = isSelected;
		}
		if ( checkButton == m_fogBlend )
		{
			*const_cast< bool * >(&fog.blend.Get()) = isSelected;
		}

		fogparams_t oldFog;
		TheTerrorNavMesh()->GetFogParams( fogPlace, &oldFog );
		if ( oldFog != fog )
		{
			SetDirty( true );
		}
		TheTerrorNavMesh()->SetFogParams( fogPlace, &fog );
		return;
	}
}


//--------------------------------------------------------------------------------------------------------
class SelectFog
{
public:
	SelectFog( Place fogPlace )
	{
		m_fogPlace = fogPlace;
		m_count = 0;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		Place fogPlace = area->GetFogPlace();
		if ( m_fogPlace == fogPlace )
		{
			++m_count;
			TheNavMesh->AddToSelectedSet( area );
		}

		return true;
	}

	int m_count;
	Place m_fogPlace;
};


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( nav_fog_select_place, "Selects all areas with the given fog place.", FCVAR_CHEAT )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	TheNavMesh->ClearSelectedSet();

	if ( args.ArgC() < 2 )
		return;

	const char *fogName = args[1];
	Place fogPlace = TheTerrorNavMesh()->NameToFogPlace( fogName );

	SelectFog fog( fogPlace );
	TheNavMesh->ForAllAreas( fog );

	Msg( "Selected %d %s areas\n", fog.m_count, fogName );
}


//--------------------------------------------------------------------------------------------------------
class CollectFog
{
public:
	CollectFog()
	{
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		Place fogPlace = area->GetFogPlace();
		if ( fogPlace == UNDEFINED_PLACE )
			return true;

		if ( m_fogPlaces.HasElement( fogPlace ) )
			return true;

		m_fogPlaces.AddToTail( fogPlace );

		return true;
	}

	CUtlVector< Place > m_fogPlaces;
};


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( nav_fog_print_used, "Prints out the list of fog names used in the map.", FCVAR_CHEAT )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	CollectFog fog;
	TheNavMesh->ForAllAreas( fog );

	for ( int i=0; i<fog.m_fogPlaces.Count(); ++i )
	{
		const char *fogName = TheTerrorNavMesh()->FogPlaceToName( fog.m_fogPlaces[i] );
		Msg( "%s\n", fogName );
	}
}


//--------------------------------------------------------------------------------------------------------
class ReplaceFog
{
public:
	ReplaceFog( Place sourceFogPlace, Place destFogPlace )
	{
		m_sourceFogPlace = sourceFogPlace;
		m_destFogPlace = destFogPlace;
		m_count = 0;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = (TerrorNavArea *)baseArea;

		Place fogPlace = area->GetFogPlace();
		if ( m_sourceFogPlace == fogPlace )
		{
			++m_count;
			area->SetFogPlace( m_destFogPlace );
		}

		return true;
	}

	int m_count;
	Place m_sourceFogPlace;
	Place m_destFogPlace;
};


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( nav_fog_replace, "Replaces the first fog name with the second in the map.", FCVAR_CHEAT )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	if ( args.ArgC() < 3 )
		return;

	const char *sourceFogName = args[1];
	Place sourceFogPlace = TheTerrorNavMesh()->NameToFogPlace( sourceFogName );
	if ( sourceFogPlace == UNDEFINED_PLACE )
		return;

	const char *destFogName = args[2];
	Place destFogPlace = TheTerrorNavMesh()->NameToFogPlace( destFogName );
	if ( destFogPlace == UNDEFINED_PLACE )
		return;

	TheNavMesh->ClearSelectedSet();

	ReplaceFog fog( sourceFogPlace, destFogPlace );
	TheNavMesh->ForAllAreas( fog );

	Msg( "Replaced %s with %s in %d areas\n", sourceFogName, destFogName, fog.m_count );
}

#endif // SERVER_USES_VGUI

//--------------------------------------------------------------------------------------------------------
