//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// $NoKeywords: $
//=============================================================================//


#include "cbase.h"
#include "zombiemanager.h"
#include "director.h"
#include "zombiebot/infected/infected.h"
#include "zombiebot/witch/witch.h"
#include "fmtstr.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar witch_rage_ramp_duration( "witch_rage_ramp_duration", "5.0", FCVAR_DEVELOPMENTONLY );

void EnableManualSpawnOverride( void );
void DisableManualSpawnOverride( void );


//--------------------------------------------------------------------------------------------------------
class CInfoZombieSpawn : public CPointEntity
{
public:
	DECLARE_CLASS( CInfoZombieSpawn, CPointEntity );
	DECLARE_DATADESC();

	CInfoZombieSpawn();
	virtual void Spawn( void );
	virtual void Precache( void );
	void SpawnZombie( inputdata_t &inputdata );
	void StartleZombie( inputdata_t &inputdata );

private:
	string_t m_szPopulation;
	bool m_bOfferTank;
	EHANDLE m_hZombie;

	COutputEvent m_OnSpawn[NUM_ZOMBIE_CLASSES];
};


//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( info_zombie_spawn, CInfoZombieSpawn );


//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CInfoZombieSpawn )
	DEFINE_KEYFIELD( m_szPopulation, FIELD_STRING, "population" ),
	DEFINE_KEYFIELD( m_bOfferTank, FIELD_BOOLEAN, "offer_tank" ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SpawnZombie", SpawnZombie ),
	DEFINE_INPUTFUNC( FIELD_STRING, "StartleZombie", StartleZombie ),
	DEFINE_OUTPUT(m_OnSpawn[ZOMBIE_NORMAL],	"OnSpawnNormal" ),
	DEFINE_OUTPUT(m_OnSpawn[ZOMBIE_SMOKER],	"OnSpawnSmoker" ),
	DEFINE_OUTPUT(m_OnSpawn[ZOMBIE_BOOMER],	"OnSpawnBoomer" ),
	DEFINE_OUTPUT(m_OnSpawn[ZOMBIE_HUNTER],	"OnSpawnHunter" ),
	DEFINE_OUTPUT(m_OnSpawn[ZOMBIE_SPITTER], "OnSpawnSpitter" ),
	DEFINE_OUTPUT(m_OnSpawn[ZOMBIE_JOCKEY],	"OnSpawnJockey" ),
	DEFINE_OUTPUT(m_OnSpawn[ZOMBIE_CHARGER], "OnSpawnCharger" ),
	DEFINE_OUTPUT(m_OnSpawn[ZOMBIE_WITCH], "OnSpawnWitch" ),
	DEFINE_OUTPUT(m_OnSpawn[ZOMBIE_TANK], "OnSpawnTank" ),
END_DATADESC()


//--------------------------------------------------------------------------------------------------------
CInfoZombieSpawn::CInfoZombieSpawn()
{
	m_bOfferTank = false;
}

//--------------------------------------------------------------------------------------------------------
void CInfoZombieSpawn::Spawn( void )
{
	BaseClass::Spawn();
	Precache();
}


//--------------------------------------------------------------------------------------------------------
void CInfoZombieSpawn::Precache( void )
{
	if ( m_szPopulation == NULL_STRING )
	{
		return;
	}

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

	const char *populationName = STRING( m_szPopulation );
	KeyValues *population = data->FindKey( populationName, false );
	if ( !population )
	{
		return;
	}

	KeyValues *modelKey = population->GetFirstSubKey();
	while ( modelKey )
	{
		const char *modelBaseName = modelKey->GetName();
		if ( StringHasPrefix( modelBaseName, "common_" ) )
		{
			CFmtStr modelPathName( "models/infected/%s.mdl", modelBaseName );
			PrecacheModel( modelPathName.Access() );
		}

		modelKey = modelKey->GetNextKey();
	}
}


//--------------------------------------------------------------------------------------------------------
void CInfoZombieSpawn::SpawnZombie( inputdata_t &inputdata )
{
	KeyValues *data = TheDirector->GetPopulationData();
	if ( !data )
	{
		DevMsg( "%s failed to spawn: missing director population data\n", GetClassname() );
		return;
	}

	const char *populationName = STRING( m_szPopulation );
	KeyValues *population = data->FindKey( populationName, false );
	if ( !population )
	{
		DevMsg( "%s failed to spawn: invalid population '%s'\n", GetClassname(), populationName );
		return;
	}

	string_t modelName = NULL_STRING;

	ZombieClassType zombieClass = ZOMBIE_NORMAL;
	int currentPercent = 0;
	int targetPercent = RandomInt( 1, 100 );
	KeyValues *modelKey = population->GetFirstSubKey();
	while ( modelKey )
	{
		int modelPercent = modelKey->GetInt();
		if ( currentPercent + modelPercent >= targetPercent )
		{
			const char *modelBaseName = modelKey->GetName();

			CFmtStr modelPathName( "models/infected/%s.mdl", modelBaseName );

			modelName = AllocPooledString( modelPathName.Access() );

			if ( StringHasPrefix( modelBaseName, "hunter" ) )
			{
				zombieClass = ZOMBIE_HUNTER;
			}
			else if ( StringHasPrefix( modelBaseName, "charger" ) )
			{
				zombieClass = ZOMBIE_CHARGER;
			}
			else if ( StringHasPrefix( modelBaseName, "smoker" ) )
			{
				zombieClass = ZOMBIE_SMOKER;
			}
			else if ( StringHasPrefix( modelBaseName, "boomer" ) )
			{
				zombieClass = ZOMBIE_BOOMER;
			}
			else if ( StringHasPrefix( modelBaseName, "witch" ) )
			{
				zombieClass = ZOMBIE_WITCH;
			}
			else if ( StringHasPrefix( modelBaseName, "tank" ) )
			{
				zombieClass = ZOMBIE_TANK;
			}
			break;
		}

		currentPercent += modelPercent;
		modelKey = modelKey->GetNextKey();
	}

	if ( modelName == NULL_STRING )
	{
		DevMsg( "%s failed to spawn: incomplete population '%s'\n", GetClassname(), populationName );
		return;
	}

	const char *modelString = STRING( modelName );
	if ( !modelString )
	{
		DevMsg( "%s failed to spawn: invalid model in population '%s'\n", GetClassname(), populationName );
		return;
	}

	Vector spawnPos( GetAbsOrigin() );
	QAngle spawnAngles( vec3_angle );
	spawnAngles[YAW] = GetAbsAngles()[YAW];

	EnableManualSpawnOverride();

	CBaseEntity *pZombie = NULL;
	if ( IsSpecialType( zombieClass ) )
	{
		pZombie = TheZombieManager->SpawnSpecial( zombieClass, spawnPos, spawnAngles );
	}
	else
	{
		switch ( zombieClass )
		{
		case ZOMBIE_WITCH:
			if ( Q_stristr( modelString, "bride" ) )
			{
				pZombie = TheZombieManager->SpawnWitchBride( spawnPos, spawnAngles );
			}
			else
			{
				pZombie = TheZombieManager->SpawnWitch( spawnPos, spawnAngles );
			}
			break;

		case ZOMBIE_TANK:
			pZombie = TheZombieManager->SpawnTank( spawnPos, spawnAngles );
			if (m_bOfferTank && CTerrorGameRules::HasPlayerControlledZombies())
			{
				TheDirector->TryOfferingTankBot( pZombie );
			}
			break;

		case ZOMBIE_NORMAL:
			{
				pZombie = CreateEntityByName( "infected" );
				if ( pZombie )
				{
					pZombie->SetAbsAngles( spawnAngles );
					pZombie->SetAbsOrigin( spawnPos );

					pZombie->SetModel( STRING( modelName ) );

					DispatchSpawn( pZombie );

					Infected *infected = pZombie->MyInfectedPointer();
					if ( infected )
					{
						infected->AttackSurvivorTeam();
					}
				}
			}
		}
	}


	if ( CBaseCombatCharacter *pSpawnedZombie = ToBaseCombatCharacter( pZombie ) )
	{
		const ZombieClassType eType = pSpawnedZombie->GetClass();
		if ( eType >= 0 && eType < NUM_ZOMBIE_CLASSES )
		{
			m_OnSpawn[eType].FireOutput( inputdata.pActivator, this );
		}
	}


	m_hZombie = pZombie;

	DisableManualSpawnOverride();
}

//--------------------------------------------------------------------------------------------------------
void CInfoZombieSpawn::StartleZombie( inputdata_t &inputdata )
{
	if ( !m_hZombie )
		return;

	// This currently only applies to the witch
	Witch *pWitch = dynamic_cast< Witch* >( m_hZombie.Get() );
	if ( pWitch )
	{
		CBaseEntity *pVictim = inputdata.pActivator;
		const char *pCharacterName = inputdata.value.String();
		if ( pCharacterName && *pCharacterName )
		{
			CBaseEntity *pTarget = gEntList.FindEntityByName( NULL, pCharacterName );
			if ( pTarget )
			{
				pVictim = pTarget;
			}
		}
		pWitch->SetPendingHarasser( pVictim );
		pWitch->StartRageRamp( witch_rage_ramp_duration.GetFloat() );
	}
}

//--------------------------------------------------------------------------------------------------------
