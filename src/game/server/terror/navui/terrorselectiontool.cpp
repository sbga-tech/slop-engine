//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "terrorselectiontool.h"
#include "nav_mesh.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifdef SERVER_USES_VGUI

using namespace vgui;


//--------------------------------------------------------------------------------------------------------
TerrorSelectionToolPanel::TerrorSelectionToolPanel( vgui::Panel *parent, const char *toolName ) : SelectionToolPanel( parent, toolName )
{
	m_maxLightEntry = dynamic_cast< vgui::TextEntry * >( FindChildByName( "MaxLight", true ) );
	m_minLightEntry = dynamic_cast< vgui::TextEntry * >( FindChildByName( "MinLight", true ) );

	if ( m_maxLightEntry )
	{
		m_maxLightEntry->SetText( "1" );
	}

	if ( m_minLightEntry )
	{
		m_minLightEntry->SetText( "0" );
	}
}


//--------------------------------------------------------------------------------------------------------
bool TerrorSelectionToolPanel::IsAreaMatchingSpawnAttribute( CNavArea *test, const char *attributeName, TerrorNavArea::SpawnAttributeType attribute )
{
	if ( !IsCheckButtonChecked( attributeName ) )
	{
		return true;
	}

	TerrorNavArea *startArea = static_cast< TerrorNavArea * >(m_floodStartArea);
	TerrorNavArea *testArea = static_cast< TerrorNavArea * >(test);

	if ( startArea->HasSpawnAttributes( attribute ) != testArea->HasSpawnAttributes( attribute ) )
	{
		return false;
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool TerrorSelectionToolPanel::IsFloodSelectable( CNavArea *area )
{
	TerrorNavArea *testArea = static_cast< TerrorNavArea * >(area);

	if ( IsCheckButtonChecked( "Fog" ) )
	{
		TerrorNavArea *startArea = static_cast< TerrorNavArea * >(m_floodStartArea);

		if ( startArea->GetFogPlace() != testArea->GetFogPlace() )
		{
			return false;
		}
	}

	if ( !IsAreaMatchingSpawnAttribute( area, "Finale", TerrorNavArea::SPAWN_FINALE ) )
		return false;

	if ( !IsAreaMatchingSpawnAttribute( area, "Battlefield", TerrorNavArea::SPAWN_BATTLEFIELD ) )
		return false;

	if ( !IsAreaMatchingSpawnAttribute( area, "NoMobs", TerrorNavArea::SPAWN_NO_MOBS ) )
		return false;

	if ( !IsAreaMatchingSpawnAttribute( area, "RescueVehicle", TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
		return false;

	if ( !IsAreaMatchingSpawnAttribute( area, "RescueCloset", TerrorNavArea::SPAWN_RESCUE_CLOSET ) )
		return false;

	if ( !IsAreaMatchingSpawnAttribute( area, "Empty", TerrorNavArea::SPAWN_EMPTY ) )
		return false;

	if ( !IsAreaMatchingSpawnAttribute( area, "Obscured", TerrorNavArea::SPAWN_OBSCURED)  )
		return false;

	if ( !IsAreaMatchingSpawnAttribute( area, "NotClearable", TerrorNavArea::SPAWN_NOT_CLEARABLE ) )
		return false;

	if ( !IsAreaMatchingSpawnAttribute( area, "StopScan", TerrorNavArea::SPAWN_STOP_SCAN ) )
		return false;

	if ( !IsAreaMatchingSpawnAttribute( area, "Checkpoint", TerrorNavArea::SPAWN_CHECKPOINT ) )
		return false;

	if ( !IsAreaMatchingSpawnAttribute( area, "PlayerStart", TerrorNavArea::SPAWN_PLAYER_START ) )
		return false;

	float maxLight = 1.0f;
	float minLight = 0.0f;
	if ( m_maxLightEntry )
	{
		maxLight = m_maxLightEntry->GetValueAsFloat();
	}
	if ( m_minLightEntry )
	{
		minLight = m_minLightEntry->GetValueAsFloat();
	}

	maxLight = clamp( maxLight, 0, 1 );
	minLight = clamp( minLight, 0, 1 );

	for ( int i=0; i<NUM_CORNERS; ++i )
	{
		const Vector &pos = testArea->GetCorner( (NavCornerType)i );
		float lightIntensity = testArea->GetLightIntensity( pos );
		if ( lightIntensity < minLight || lightIntensity > maxLight )
		{
			return false;
		}
	}

	return BaseClass::IsFloodSelectable( area );
}

#endif // SERVER_USES_VGUI

//--------------------------------------------------------------------------------------------------------
