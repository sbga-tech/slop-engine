//========= Copyright c 1996-2008, Valve Corporation, All rights reserved. ============//
//
// $NoKeywords: $
// CInfectedZoo
//				defines an entity that spawns all possible zombie variations
//				it assumes a map has a plane with a corner of origin
//				and extending into positive X and Y directions
//				every possible variation of zombie is spawned
//=============================================================================//

#include "cbase.h"
#include "baseentity.h"
#include "utllinkedlist.h"

#include "zombiemanager.h"
#include "director.h"
#include "zombiebot/infected/infected.h"
#include "utlstringmap.h"

#include "fmtstr.h"
#include "datacache/imdlcache.h"
#include "terror/flex_expresser.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar sv_zoo_spacing( "sv_zoo_spacing", "64", FCVAR_DEVELOPMENTONLY, "How much space between models in a row" );
ConVar sv_zoo_spacing_wrap( "sv_zoo_spacing_wrap", "80", FCVAR_DEVELOPMENTONLY, "How much space between wrapped rows" );
ConVar sv_zoo_spacing_rows( "sv_zoo_spacing_rows", "192", FCVAR_DEVELOPMENTONLY, "How much space between subsequent rows" );
ConVar sv_zoo_tint_loop( "sv_zoo_tint_loop", "1", FCVAR_DEVELOPMENTONLY, "1: Tint colors will loop across model variations in a row, 0: will use sv_zoo_tint_clr" );
ConVar sv_zoo_tint_clr( "sv_zoo_tint_clr", "153 153 153 255", FCVAR_DEVELOPMENTONLY, "Tint color to force on all model variations (needs sv_zoo_tint_loop 0)" );
ConVar sv_zoo_wrap_skin( "sv_zoo_wrap_skin", "1", FCVAR_DEVELOPMENTONLY, "Whether model rows wrap when changing skins" );
ConVar sv_zoo_model_filter( "sv_zoo_model_filter", "", FCVAR_DEVELOPMENTONLY, "Only models matching the substring will be displayed" );

class CInfectedZooMaker : public CPointEntity
{
public:
	DECLARE_CLASS( CInfectedZooMaker, CPointEntity );
	DECLARE_DATADESC();

	CInfectedZooMaker();

	virtual void Spawn( void );
	virtual void Precache( void );

	void PerformSpawn( void );
	int PerformSpawnModel( char const *szModel, int nModel, int &row );

	void Input_SpawnAll( inputdata_t &inputdata );

protected:
	typedef CUtlStringMap< int > MMap;
	MMap m_models;
};


//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( info_infected_zoo_maker, CInfectedZooMaker );


//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CInfectedZooMaker )
	DEFINE_INPUTFUNC( FIELD_VOID, "SpawnAll", Input_SpawnAll ),
END_DATADESC()


//--------------------------------------------------------------------------------------------------------
CInfectedZooMaker::CInfectedZooMaker() :
	CPointEntity(),
	m_models()
{
}

//--------------------------------------------------------------------------------------------------------
void CInfectedZooMaker::Spawn( void )
{
	static ConVarRef refDirectorNoSB( "director_no_survivor_bots", true );
	static ConVarRef refDirectorNoSZ( "director_no_specials", true );
	static ConVarRef refDirectorNoCull( "z_no_cull", true );

	if ( refDirectorNoSB.IsValid() )
		refDirectorNoSB.SetValue( 1 );
	if ( refDirectorNoSZ.IsValid() )
		refDirectorNoSZ.SetValue( 1 );
	if ( refDirectorNoCull.IsValid() )
		refDirectorNoCull.SetValue( 1 );

	engine->ServerCommand( "director_stop\nnb_delete_all\n" );

	BaseClass::Spawn();
	Precache();
}


//--------------------------------------------------------------------------------------------------------
void CInfectedZooMaker::Precache( void )
{
	BaseClass::Precache();

	if ( !TheDirector )
	{
		return;
	}

	KeyValues *data = TheDirector->GetPopulationData();
	if ( !data )
	{
		return;
	}

	for ( KeyValues *pZone = data->GetFirstSubKey(); pZone; pZone = pZone->GetNextKey() )
	{
		for ( KeyValues *pModel = pZone->GetFirstSubKey(); pModel; pModel = pModel->GetNextKey() )
		{
			const char *modelBaseName = pModel->GetName();
			if ( StringHasPrefix( modelBaseName, "common_" ) &&
				 !m_models.Defined( modelBaseName ) )
			{
				CFmtStr modelPathName( "models/infected/%s.mdl", modelBaseName );
				PrecacheModel( modelPathName.Access() );
				m_models[ pModel->GetName() ] = 1;
			}
		}
	}

	SetThink( &CInfectedZooMaker::PerformSpawn );
	SetNextThink( gpGlobals->curtime + 1.0 );
}

//--------------------------------------------------------------------------------------------------------
void CInfectedZooMaker::Input_SpawnAll( inputdata_t &inputdata )
{
	engine->ServerCommand( "director_stop\nnb_delete_all\n" );
	
	SetThink( &CInfectedZooMaker::PerformSpawn );
	SetNextThink( gpGlobals->curtime + 0.5 );
}

//--------------------------------------------------------------------------------------------------------
void CInfectedZooMaker::PerformSpawn()
{
	SetThink( NULL );

	int numSpawned = 0;
	int row = 0;

	for ( int k = 0; k < m_models.GetNumStrings(); ++ k )
	{
		const char *szModel = m_models.String( k );
		int nModel = PerformSpawnModel( szModel, k, row );
		numSpawned += nModel;
	}

	Msg( "[Zoo] spawned a total of %d different infected.\n", numSpawned );
}

struct InfectedZooVariations_t
{
	int numSkins;
	int numColors;
	int numBodyGroups[3];

	void Cycle( int &x, int const &cap )
	{
		if ( ++x >= cap )
			x = 0;
	}

	bool Advance( int &x, int const &cap, int const &incr)
	{
		x += incr;
		if ( x < cap )
			return true;
		
		x = 0;
		return false;
	}

	bool Next( InfectedZooVariations_t const &total )
	{
		Cycle( numColors, total.numColors );

		return
			Advance( numBodyGroups[0], total.numBodyGroups[0], 1 ) ||
			Advance( numBodyGroups[1], total.numBodyGroups[1], 1 ) ||
			Advance( numBodyGroups[2], total.numBodyGroups[2], 1 ) ||
			Advance( numSkins, total.numSkins, 4 ) ||
			// Advance( numColors, total.numColors ) ||
			0;
	}
};

static InfectedZooVariations_t *s_pVariations = NULL;
static InfectedZooVariations_t *s_pCreatePuppet = NULL;

int CInfectedZooMaker::PerformSpawnModel( char const *szModel, int nModel, int &row )
{
	char const *szFilter = sv_zoo_model_filter.GetString();
	if ( szFilter && *szFilter )
	{
		// Check if filtering specific models
		if ( !strstr( szModel, szFilter ) )
			return 0;
	}

	CFmtStr modelPathName( "models/infected/%s.mdl", szModel );
	string_t modelName = AllocPooledString( modelPathName.Access() );
	const char *modelString = STRING( modelName );
	Msg( "[Zoo] Spawning `%s`...\n", modelString );
	
	Vector spawnPos( row, 0.0f, 0.0f );
	QAngle spawnAngles( vec3_angle );

	InfectedZooVariations_t varTotal = {0}, varCurrent = {0};
	s_pVariations = &varTotal;
	s_pCreatePuppet = &varCurrent;

	int numSpawned = 0;
	int nSkinSpawned = 0;

	extern void EnableManualSpawnOverride();
	EnableManualSpawnOverride();

	for ( ; ; )
	{
		if ( numSpawned && sv_zoo_wrap_skin.GetBool() &&
			( nSkinSpawned != s_pCreatePuppet->numSkins ) )
		{
			// Wrap to next row
			spawnPos.x += sv_zoo_spacing_wrap.GetFloat();
			spawnPos.y = 0;
		}
		nSkinSpawned = s_pCreatePuppet->numSkins;

		CBaseEntity *pEntity = CreateEntityByName( "info_infected_zoo_puppet" );
		++ numSpawned;
		if ( !pEntity )
			break;

		pEntity->SetAbsAngles( spawnAngles );
		pEntity->SetAbsOrigin( spawnPos );

		pEntity->SetModel( modelString );

		DispatchSpawn( pEntity );

		// Remove the variations query
		s_pVariations = NULL;

		// Advance the current puppet
		if ( !varCurrent.Next( varTotal ) )
			break;

		// Advance spawn position
		spawnPos.y += sv_zoo_spacing.GetFloat();
	}

	extern void DisableManualSpawnOverride();
	DisableManualSpawnOverride();
	Msg( "[Zoo] `%s` spawned %d variations.\n", modelString, numSpawned );

	s_pVariations = NULL;
	s_pCreatePuppet = NULL;

	row = spawnPos.x + sv_zoo_spacing_rows.GetFloat();

	return numSpawned;
}



//
// Zoo puppet
//

class CInfectedZooPuppet : public Infected
{
public:
	DECLARE_CLASS( CInfectedZooPuppet, Infected );
	virtual void Spawn( void );
	
	virtual void Update( void ) {}
	virtual int OnTakeDamage_Alive( const CTakeDamageInfo &info ) { return 0; }
	virtual int OnTakeDamage_Dying( const CTakeDamageInfo &info ) { return 0; }
	virtual void Event_Killed( const CTakeDamageInfo &info ) {}
	virtual void HandleAnimEvent( animevent_t *event ) {}
	virtual void OnNavAreaChanged( CNavArea *enteredArea, CNavArea *leftArea ) {}
	virtual void Touch( CBaseEntity *other ) {}
	virtual void Ignite( float flFlameLifetime, bool bNPCOnly = true, float flSize = 0.0f, bool bCalledByLevelDesigner = false ) {}
	virtual void Ignite( float flFlameLifetime, CBaseEntity *pAttacker ) {}
};

LINK_ENTITY_TO_CLASS( info_infected_zoo_puppet, CInfectedZooPuppet );


void CInfectedZooPuppet::Spawn()
{
	BaseClass::Spawn();

	MDLCACHE_CRITICAL_SECTION();
	CStudioHdr *pHdr = GetModelPtr();
	if ( !pHdr )
		return;

	extern color32 const * InfectedRandomColorArray( int *pNumColors );

	int numColors;
	color32 const *clrRandom = InfectedRandomColorArray( &numColors );

	char const *arrBodyGroups[3] = { "Head", "UpperBody", "LowerBody" };

	if ( s_pVariations )
	{
		s_pVariations->numSkins = pHdr->numskinfamilies();
		s_pVariations->numColors = numColors;

		memset( s_pVariations->numBodyGroups, 0, sizeof( s_pVariations->numBodyGroups ) );

		for ( int k = 0; k < ARRAYSIZE( arrBodyGroups ); ++ k )
		{
			char const *bg = arrBodyGroups[k];
			int idx = FindBodygroupByName( bg );
			if ( idx < 0 )
				continue;
			
			s_pVariations->numBodyGroups[k] = CountBodyGroupVariants( idx );
		}
	}

	if ( s_pCreatePuppet )
	{
		m_nSkin = s_pCreatePuppet->numSkins;
		
		if ( sv_zoo_tint_loop.GetBool() )
		{
			m_clrRender.Set( clrRandom[ s_pCreatePuppet->numColors ] );
		}
		else
		{
			char const *szClr = sv_zoo_tint_clr.GetString();
			color32 clrTint = { 255, 255, 255, 255 };
			
			int clrsParsed[4];
			int numClrsParsed = sscanf( szClr,
				"%d %d %d %d",
				clrsParsed, clrsParsed + 1, clrsParsed + 2, clrsParsed + 3 );

			if ( numClrsParsed > 0 )
				clrTint.r = clrsParsed[0];
			if ( numClrsParsed > 1 )
				clrTint.g = clrsParsed[1];
			if ( numClrsParsed > 2 )
				clrTint.b = clrsParsed[2];
			if ( numClrsParsed > 3 )
				clrTint.a = clrsParsed[3];

			m_clrRender.Set( clrTint );
		}

		for ( int k = 0; k < ARRAYSIZE( arrBodyGroups ); ++ k )
		{
			char const *bg = arrBodyGroups[k];
			int idx = FindBodygroupByName( bg );
			if ( idx < 0 )
				continue;
			
			int idxPart = FindBodyGroupVariant( idx, s_pCreatePuppet->numBodyGroups[k] + 1 );
			if ( idxPart >= 0 )
				SetBodygroup( idx, idxPart );
		}
	}
}

