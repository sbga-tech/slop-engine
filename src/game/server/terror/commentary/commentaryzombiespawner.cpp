//===== Copyright © 1996-2008, Valve Corporation, All rights reserved. ======//
//
// Purpose: Entity for manually spawning zombies in specific locations.
//				Intended for use only with commentary mode.
//
// $NoKeywords: $
//===========================================================================//

#include "cbase.h"
#include "basecombatcharacter.h"
#include "terrorplayer.h"
#include "zombiemanager.h"
#include "director.h"
#include "zombiebot/infected/infected.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern void EnableManualSpawnOverride( void );
extern void DisableManualSpawnOverride( void );


//--------------------------------------------------------------------------------------------------------
class CCommentaryZombieSpawner : public CPointEntity
{
public:
	DECLARE_CLASS( CCommentaryZombieSpawner, CPointEntity );
	DECLARE_DATADESC();

	virtual void DeathNotice ( CBaseEntity *pVictim );

	void InputSpawnZombie( inputdata_t &inputdata );
	COutputEvent m_OnSpawnedZombieDeath;
};


//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( commentary_zombie_spawner, CCommentaryZombieSpawner );


//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CCommentaryZombieSpawner )
DEFINE_INPUTFUNC( FIELD_STRING, "SpawnZombie", InputSpawnZombie ),
DEFINE_OUTPUT(m_OnSpawnedZombieDeath, "OnSpawnedZombieDeath"),
END_DATADESC()

//--------------------------------------------------------------------------------------------------------
void CCommentaryZombieSpawner::DeathNotice( CBaseEntity *pVictim )
{
	if( !pVictim->IsMarkedForDeletion() ) //we get one notice on Event_Killed(), one in UpdateOnRemove(), we only care about Event_Killed()
	{
		m_OnSpawnedZombieDeath.FireOutput( pVictim, this );
	}
}

//--------------------------------------------------------------------------------------------------------
void CCommentaryZombieSpawner::InputSpawnZombie( inputdata_t &inputdata )
{
	const char *szInput = inputdata.value.String();
	if( (szInput == NULL) || (szInput[0] == 0 ) )
		return;

	//first argument is zombie type, second (if it exists) is zombie name
	int iStringLength = V_strlen( szInput ) + 1;
	char *szZombieType = (char *)stackalloc( iStringLength );
	memcpy( szZombieType, szInput, iStringLength );
	char *szZombieTargetName = szZombieType;
	while( *szZombieTargetName != '\0' )
	{
		if( (*szZombieTargetName == ' ') || (*szZombieTargetName == ',') || (*szZombieTargetName == ';') ) //look for common separators
		{
			*szZombieTargetName = '\0';
			++szZombieTargetName;
			break;
		}
		++szZombieTargetName;
	}

	Vector spawnPos( GetAbsOrigin() );
	QAngle spawnAngles( vec3_angle );
	spawnAngles[YAW] = GetAbsAngles()[YAW];

	EnableManualSpawnOverride();

	CBaseCombatCharacter *pSpawnedZombie = NULL;

	if( V_stricmp( szZombieType, "boomer" ) == 0 )
	{
		pSpawnedZombie = TheZombieManager->SpawnSpecial( ZOMBIE_BOOMER, spawnPos, spawnAngles );
	}
	else if( V_stricmp( szZombieType, "charger" ) == 0 )
	{
		pSpawnedZombie = TheZombieManager->SpawnSpecial( ZOMBIE_CHARGER, spawnPos, spawnAngles );
	}
	else if( V_stricmp( szZombieType, "hunter" ) == 0 )
	{
		pSpawnedZombie = TheZombieManager->SpawnSpecial( ZOMBIE_HUNTER, spawnPos, spawnAngles );
	}
	else if( V_stricmp( szZombieType, "jockey" ) == 0 )
	{
		pSpawnedZombie = TheZombieManager->SpawnSpecial( ZOMBIE_JOCKEY, spawnPos, spawnAngles );
	}
	else if( V_stricmp( szZombieType, "smoker" ) == 0 )
	{
		pSpawnedZombie = TheZombieManager->SpawnSpecial( ZOMBIE_SMOKER, spawnPos, spawnAngles );
	}	
	else if( V_stricmp( szZombieType, "spitter" ) == 0 )
	{
		pSpawnedZombie = TheZombieManager->SpawnSpecial( ZOMBIE_SPITTER, spawnPos, spawnAngles );
	}	
	else if( V_stricmp( szZombieType, "tank" ) == 0 )
	{
		pSpawnedZombie = TheZombieManager->SpawnTank( spawnPos, spawnAngles );
	}
	else if( V_stricmp( szZombieType, "witch" ) == 0 )
	{
		pSpawnedZombie = TheZombieManager->SpawnWitch( spawnPos, spawnAngles );
	}
	else if( V_strnicmp( szZombieType, "common_", 7 ) == 0 )
	{
		//common_infected
		pSpawnedZombie = (CBaseCombatCharacter *)CreateEntityByName( "infected" );
		if ( pSpawnedZombie )
		{
			pSpawnedZombie->SetAbsAngles( spawnAngles );
			pSpawnedZombie->SetAbsOrigin( spawnPos );

			char szModel[256];
			V_snprintf( szModel, 256, "models/infected/%s.mdl", szZombieType );
			PrecacheModel( szModel );
			pSpawnedZombie->SetModel( szModel );

			DispatchSpawn( pSpawnedZombie );
		}
	}

	if( pSpawnedZombie )
	{
		if( szZombieTargetName[0] != '\0' )
		{
			//Name the zombie. I named mine Boston Joe
			pSpawnedZombie->SetName( AllocPooledString( szZombieTargetName ) );
		}

		pSpawnedZombie->SetOwnerEntity( this );
	}	

	DisableManualSpawnOverride();
}

