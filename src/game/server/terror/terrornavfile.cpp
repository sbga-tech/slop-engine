// TerrorNavFile.cpp
// Save/Load functionality for the Terror nav mesh
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "nav_mesh.h"
#include "nav_pathfind.h"
#include "terrornav.h"
#include "terrorgamerules.h"

extern ConVar NavMaxViewDistance;
extern ConVar ZombiePopulation;

extern int AreaSortFunc(const TerrorNavArea::AreaBindInfo *pLeft, const TerrorNavArea::AreaBindInfo *pRight);

//--------------------------------------------------------------------------------------------------------------
//
// The 'place directory' is used to save and load places from
// nav files in a size-efficient manner that also allows for the 
// order of the place ID's to change without invalidating the
// nav files.
//
// The place directory is stored in the nav file as a list of 
// place name strings.  Each nav area then contains an index
// into that directory, or zero if no place has been assigned to 
// that area.
//
class TerrorPlaceDirectory
{
public:

	typedef unsigned short IndexType;	// Stored as UnsignedShort - change and you'll have to version

	void Reset( void )
	{
		m_directory.RemoveAll();
	}

	/// return true if this place is already in the directory
	bool IsKnown( Place place ) const
	{
		return m_directory.HasElement( place );
	}

	/// return the directory index corresponding to this Place (0 = no entry)
	IndexType GetIndex( Place place ) const
	{
		if (place == UNDEFINED_PLACE)
			return 0;

		int i = m_directory.Find( place );

		if (i < 0)
		{
			AssertMsg( false, "TerrorPlaceDirectory::GetIndex failure" );
			return 0;
		}

		return (IndexType)(i+1);
	}

	/// add the place to the directory if not already known
	void AddPlace( Place place )
	{
		if (place == UNDEFINED_PLACE)
			return;

		Assert( place < 1000 );

		if (IsKnown( place ))
			return;

		m_directory.AddToTail( place );
	}

	/// given an index, return the Place
	Place IndexToPlace( IndexType entry ) const
	{
		if (entry == 0)
			return UNDEFINED_PLACE;

		int i = entry-1;

		if (i >= m_directory.Count())
		{
			AssertMsg( false, "TerrorPlaceDirectory::IndexToPlace: Invalid entry" );
			return UNDEFINED_PLACE;
		}

		return m_directory[ i ];
	}

	/// store the directory
	void Save( CUtlBuffer &fileBuffer )
	{
		// store number of entries in directory
		IndexType count = (IndexType)m_directory.Count();
		fileBuffer.PutUnsignedShort( count );

		// store entries		
		for( int i=0; i<m_directory.Count(); ++i )
		{
			const char *placeName = TheTerrorNavMesh()->FogPlaceToName( m_directory[i] );
			if ( !placeName )
			{
				placeName = "";
			}

			// store string length followed by string itself
			unsigned short len = (unsigned short)(strlen( placeName ) + 1);
			fileBuffer.PutUnsignedShort( len );
			fileBuffer.Put( placeName, len );
		}
	}

	/// load the directory
	void Load( CUtlBuffer &fileBuffer )
	{
		// read number of entries
		IndexType count = fileBuffer.GetUnsignedShort();

		m_directory.RemoveAll();

		// read each entry
		char placeName[256];
		unsigned short len;
		for( int i=0; i<count; ++i )
		{
			len = fileBuffer.GetUnsignedShort();
			fileBuffer.Get( placeName, len );

			AddPlace( TheTerrorNavMesh()->NameToFogPlace( placeName ) );
		}
	}

private:
	CUtlVector< Place > m_directory;
};

static TerrorPlaceDirectory fogPlaceDirectory;



//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::Save( CUtlBuffer &fileBuffer, unsigned int version ) const
{
	CNavArea::Save( fileBuffer, version );

	// save attribute flags
	unsigned int attributes = m_spawnAttributes & SPAWN_SAVED_ATTRIBUTES;
	fileBuffer.PutUnsignedInt( attributes );
	
	// store fog place dictionary entry
	TerrorPlaceDirectory::IndexType entry = fogPlaceDirectory.GetIndex( GetFogPlace() );
	fileBuffer.PutUnsignedShort( entry );

	// save visible area set
	unsigned int visibleAreaCount = m_potentiallyVisibleAreas.Count();
	fileBuffer.PutUnsignedInt( visibleAreaCount );

	for ( int vit=0; vit<m_potentiallyVisibleAreas.Count(); ++vit )
	{
		TerrorNavArea *area = m_potentiallyVisibleAreas[ vit ].GetArea();
		
		unsigned int id = (area) ? area->GetIndex() : TheNavAreas.InvalidIndex();
		
		fileBuffer.PutUnsignedInt( id );
		fileBuffer.PutUnsignedChar( m_potentiallyVisibleAreas[ vit ].GetVisibilityType() );
	}

	// store area we inherit visibility from
	unsigned int id = ( m_pInheritVisibilityFrom ) ? m_pInheritVisibilityFrom->GetID() : 0;
	fileBuffer.PutUnsignedInt( id );
}


//--------------------------------------------------------------------------------------------------------
#include "memdbgoff.h" // for placement new to work
NavErrorType TerrorNavArea::Load( CUtlBuffer &fileBuffer, unsigned int version, unsigned int subVersion )
{
	if ( IsExternalArtBuild() )
	{
		return NAV_OK;
	}

	m_potentiallyVisibleAreas.RemoveAll();

	// load base class data
	CNavArea::Load( fileBuffer, version, subVersion );

	if ( subVersion > TheNavMesh->GetSubVersionNumber() )
	{
		Warning( "Unknown NavArea sub-version number\n" );
		return NAV_INVALID_FILE;
	}
	else if ( subVersion == 0 )
	{
		// no data
		return NAV_OK;
	}

	m_spawnAttributes = fileBuffer.GetUnsignedInt();
	if ( !fileBuffer.IsValid() )
	{
		Warning( "Can't read spawn attributes\n" );
		return NAV_INVALID_FILE;
	}

	if ( subVersion >= 2 )
	{
		if ( subVersion <= 9 )
		{
			// skip past group mutex ID
			fileBuffer.GetUnsignedInt();
		}

		if ( subVersion >= 4 )
		{
			if ( subVersion <= 9 )
			{
				// skip past shuffle ID
				fileBuffer.GetUnsignedInt();
			}

			if ( subVersion >= 5 && subVersion < 13 )
			{
				// skip past older format TerrorNavArea-specific attributes
				fileBuffer.GetUnsignedInt();
			}
		}
	}

	// Remove NAV_TANK_ONLY and NAV_MOB_ONLY from the loaded data.  Entities are created prior
	// to loading the map, and we'll scan for them in PostLoadEntityScan.
	unsigned int maskToRemove = NAV_MOB_ONLY|NAV_TANK_ONLY;
	SetAttributes( GetAttributes() & (~(maskToRemove)) );

	// load fog data
	if ( subVersion >= 8 )
	{
		TerrorPlaceDirectory::IndexType entry = fileBuffer.GetUnsignedShort();

		// convert entry to actual Place
		SetFogPlace( fogPlaceDirectory.IndexToPlace( entry ) );
	}

	// Skip past obsolete generator data
	if ( HasSpawnAttributes( SPAWN_GENERATOR ) && subVersion <= 9 )
	{
		fileBuffer.GetInt();
		fileBuffer.GetInt();
		fileBuffer.GetFloat();
		fileBuffer.GetFloat();
		fileBuffer.GetInt();

		RemoveSpawnAttributes( SPAWN_GENERATOR );
	}
	
	// skip past trigger target IDs
	if ( subVersion >= 3 && subVersion <= 9 )
	{
		unsigned char count = fileBuffer.GetUnsignedChar();	
		
		int i;
		for( i=0; i<count; ++i )
		{
			fileBuffer.GetUnsignedInt();
		}
	}

	// load visibility information
	if ( subVersion >= 6 )
	{
		// read visible area set
		unsigned int visibleAreaCount = fileBuffer.GetUnsignedInt();
		if ( !IsX360() )
		{
			m_potentiallyVisibleAreas.EnsureCapacity( visibleAreaCount );
		}
		else
		{
			size_t nBytes = visibleAreaCount * sizeof(AreaBindInfo); 
			m_potentiallyVisibleAreas.~CAreaBindInfoArray();
			new ( &m_potentiallyVisibleAreas ) CAreaBindInfoArray( (AreaBindInfo *)engine->AllocLevelStaticDataName( nBytes, "navvis"  ), visibleAreaCount );
		}
		
		for( unsigned int j=0; j<visibleAreaCount; ++j )
		{
			AreaBindInfo info;
			int id;
			unsigned char attributes;
			id = fileBuffer.GetUnsignedInt();

			if ( subVersion >= 9 )
			{
				attributes = fileBuffer.GetUnsignedChar();
			}
			else
			{
				attributes = POTENTIALLY_VISIBLE;
			}
			
			if ( subVersion >= 14 )
			{
				m_potentiallyVisibleAreas.AddToTail( AreaBindInfo( id, (TerrorNavArea::VisibilityType)attributes ) );
			}
			else
			{
				TheTerrorNavMesh()->SetRequiresReanalyze();
			}
		}
	}

	if ( subVersion >= 11 )
	{
		// read area from which we inherit visibility
		m_idInheritVisibilityFrom = fileBuffer.GetUnsignedInt();
	}
	else
	{
		// no inheritance
		m_idInheritVisibilityFrom = 0;
	}

	return NAV_OK;
}
#include "memdbgon.h"


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked after all areas have been loaded - for pointer binding, etc
 */
NavErrorType TerrorNavArea::PostLoad( void )
{
	CNavArea::PostLoad();
	
	// convert visible ID's to pointers to actual areas
	for ( int it=0; it<m_potentiallyVisibleAreas.Count(); ++it )
	{
		AreaBindInfo &info = m_potentiallyVisibleAreas[ it ];
		info.PostLoad();		
	}

	m_pInheritVisibilityFrom = (TerrorNavArea *)TheNavMesh->GetNavAreaByID( m_idInheritVisibilityFrom );
	Assert( m_pInheritVisibilityFrom != this );

	// remove any invalid areas from the list
	AreaBindInfo bad( NULL, TerrorNavArea::NOT_VISIBLE );
	while( m_potentiallyVisibleAreas.FindAndRemove( bad ) );

	if ( !TheDirector->AllowSurvivorRescue() )
	{
		RemoveSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_CLOSET );
	}

	if ( m_potentiallyVisibleAreas.Count() )
	{
		m_potentiallyVisibleAreas.Sort( &AreaSortFunc );
	}

	return NAV_OK;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Load navigation data from a file
 */
NavErrorType TerrorNavMesh::Load( void )
{
	if ( IsExternalArtBuild() )
	{
		return NAV_OK;
	}

	TerrorNavArea::gm_wanderingPopulationRequests.RemoveAll();

	// revert maximum visibility range - the mesh load will override if one is stored
	NavMaxViewDistance.SetValue( 0.0f );	

	LoadFogPlaceDatabase();
	fogPlaceDirectory.Reset();

	return CNavMesh::Load();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked after all areas have been loaded - for pointer binding, etc
 */
NavErrorType TerrorNavMesh::PostLoad( unsigned int version )
{
	// extend
	NavErrorType result = CNavMesh::PostLoad( version );

	// Nav mesh gets loaded after entities are created - look up entities we care about
	PostLoadEntityScan();

	// Paint spawn attributes from any func_nav_attribute_region entities in the map
	CBaseEntity *attributeRegionEntity = NULL;
	while ( ( attributeRegionEntity = gEntList.FindEntityByClassname( attributeRegionEntity, "func_nav_attribute_region" ) ) != NULL )
	{
		variant_t emptyVariant;
		attributeRegionEntity->AcceptInput( "ApplyNavAttributes", NULL, NULL, emptyVariant, 0 );
	}
	attributeRegionEntity = NULL;
	while ( ( attributeRegionEntity = gEntList.FindEntityByClassname( attributeRegionEntity, "point_nav_attribute_region" ) ) != NULL )
	{
		variant_t emptyVariant;
		attributeRegionEntity->AcceptInput( "ApplyNavAttributes", NULL, NULL, emptyVariant, 0 );
	}

	return result;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Returns sub-version number of data format used by derived classes
 */
unsigned int TerrorNavMesh::GetSubVersionNumber( void ) const
{
	// 1: Initial version
	// 2: Added mutex group IDs
	// 3: Added target area IDs
	// 4: Added shuffle group IDs
	// 5: Added navigation attributes
	// 6: Added visible area sets
	// 7: Added maximum range for visible area sets
	// 8: Added fog Place names
	// 9: Added attribute bits to intra-area visibility data
	// 10: Removed shuffle groups, generators, mutex groups, triggers
	// 11: Added visibility inheritance to decrease visibility memory usage
	// 12: Added a default population
	// 13: Removed attributes from TerrorNavArea, made them extra attributes bits on NavArea instead, widened NavArea attribute bits from unsigned short to int
	// 14: changed visibility to encode as offset into nav areas rather than by area ID

	// IMPORTANT: If this sub-version changes, the swap function in makegamedata 
	// must be updated to match. If not, this will break the Xbox 360.
	return 14;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Store custom mesh data for derived classes
 */
void TerrorNavMesh::SaveCustomData( CUtlBuffer &fileBuffer ) const
{
	// store current max visibility range
	float range = NavMaxViewDistance.GetFloat();
	fileBuffer.PutFloat( range );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Load custom mesh data for derived classes
 */
void TerrorNavMesh::LoadCustomData( CUtlBuffer &fileBuffer, unsigned int subVersion )
{
	if ( subVersion < 7 )
		return;

	float range = fileBuffer.GetFloat();

	NavMaxViewDistance.SetValue( range );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Store custom mesh data for derived classes
 */
void TerrorNavMesh::SaveCustomDataPreArea( CUtlBuffer &fileBuffer ) const
{
	// Store the default population
	fileBuffer.PutString( ZombiePopulation.GetString() );

	//
	// Build a directory of the Fog Places in this map
	//
	fogPlaceDirectory.Reset();

	FOR_EACH_VEC( TheNavAreas, nit )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ nit ];

		Place place = area->GetFogPlace();

		if (place)
		{
			fogPlaceDirectory.AddPlace( place );
		}
	}

	fogPlaceDirectory.Save( fileBuffer );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Load custom mesh data for derived classes
 */
void TerrorNavMesh::LoadCustomDataPreArea( CUtlBuffer &fileBuffer, unsigned int subVersion )
{
	if ( subVersion < 8 )
		return;

	if ( subVersion >= 12 )
	{
		char buffer[64];
		fileBuffer.GetString( buffer, sizeof( buffer ) );
		ZombiePopulation.SetValue( buffer );
	}
	else
	{
		ZombiePopulation.Revert();
	}


	fogPlaceDirectory.Load( fileBuffer );
}



//--------------------------------------------------------------------------------------------------------
void TerrorNavArea::Dump( CUtlBuffer &fileBuffer ) const
{
	CNavArea::Dump( fileBuffer );

	fileBuffer.Printf( "Terror Spawn Attribute Flags: 0x%08x\n", m_spawnAttributes & SPAWN_SAVED_ATTRIBUTES );
}


//--------------------------------------------------------------------------------------------------------

