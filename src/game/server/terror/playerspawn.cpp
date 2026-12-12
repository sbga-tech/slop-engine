// PlayerSpawn.cpp
// Determines where players initially start
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "serverhooks.h"
static ServerHooks::CNamedPoint s_GetPlayerSpawnPosition( "GetPlayerSpawnPosition",
	ServerHooks::Type::Void, ServerHooks::Type::Bool,
	ServerHooks::CParameter{ ServerHooks::Type::Int },
	ServerHooks::CParameter{ ServerHooks::Type::Triple, ServerHooks::Pass::Pointer },
	ServerHooks::CParameter{ ServerHooks::Type::Triple, ServerHooks::Pass::Pointer },
	ServerHooks::CParameter{ ServerHooks::Type::Address, ServerHooks::Pass::Pointer } );
#include "zoneswitches.h"
#include "terror.h"
#include "terrornav.h"
#include "nav_pathfind.h"
#include "datacache/imdlcache.h"
#include "fmtstr.h"
#include "playerspawn.h"
#include "checkpoint.h"
#include "survivorposition.h"
#include "itemweaponspawn.h"
#include "director.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
bool IsAreaConnectedToNonCheckpointArea( TerrorNavArea *area )
{
	for ( int dir=0; dir<NUM_DIRECTIONS; ++dir )
	{
		const NavConnectVector *connectList = area->GetAdjacentAreas( NavDirType(dir) );
		if ( connectList )
		{
			FOR_EACH_VEC( (*connectList), it )
			{
				NavConnect connect = (*connectList)[ it ];
				if ( connect.area )
				{
					TerrorNavArea *terrorNavArea = static_cast< TerrorNavArea * >(connect.area);
					if ( !terrorNavArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
					{
						return true;
					}
				}
			}
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
void FindWeaponSpawnLookAtAngles( const Vector &spawnPosition, QAngle *spawnAngles )
{
	if ( !spawnAngles )
		return;

	int i;
	CWeaponSpawn *bestWeaponSpawn = NULL;
	float bestDistance = 1000.0f;
	for ( i=0; i<TheWeaponSpawns.Count(); ++i )
	{
		CWeaponSpawn *weaponSpawn = TheWeaponSpawns[i];
		if ( FStrEq( "weapon_ammo_spawn", weaponSpawn->GetClassname() ) )
			continue;

		if ( weaponSpawn->WorldSpaceCenter().DistToSqr( spawnPosition ) < bestDistance * bestDistance )
		{
			if ( weaponSpawn->FVisible( spawnPosition + VEC_VIEW ) )
			{
				bestDistance = weaponSpawn->WorldSpaceCenter().DistTo( spawnPosition );
				bestWeaponSpawn = weaponSpawn;
			}
		}
	}

	if ( bestWeaponSpawn )
	{
		Vector eyesToWeaponSpawn = bestWeaponSpawn->WorldSpaceCenter() - (spawnPosition + VEC_VIEW);
		VectorAngles( eyesToWeaponSpawn, *spawnAngles );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Return a valid spawn point
 */
bool GetPlayerSpawnPosition( SurvivorCharacterType survivor, Vector *spawnPosition, QAngle *spawnAngles, TerrorNavArea **spawnArea )
{
	return s_GetPlayerSpawnPosition.Invoke( [&]() -> bool
	{
	//DevMsg( "Finding spawn position for (%d)%s\n", survivor, SurvivorCharacterName(survivor) );


	// First pass - look for an info_survivor_position in a Checkpoint area (apartment etc intros have this setup)
	CUtlVector< CSurvivorPosition* > vecGameModeSurvivorPositions;
	CUtlVector< CSurvivorPosition* > vecGeneralSurvivorPositions;
	CSurvivorPosition *pFinalPosition = NULL;

	const bool bWantsSpawnCheckpoint = !CTerrorGameRules::IsSurvivalMode();
	const bool bWantsL4D1Survivors = CTerrorGameRules::FastGetSurvivorSet() == L4D1_SURVIVORS;
	const bool bWantsL4D2Survivors = CTerrorGameRules::FastGetSurvivorSet() == L4D2_SURVIVORS;

	CSurvivorPosition *pSurvivorPosition = NULL;
	static CGameString survivorPositionStr( "info_survivor_position" );
	const char *pGameMode = TheDirector->GetGameModeBase();
	while( ( pSurvivorPosition = (CSurvivorPosition *)gEntList.FindEntityByClassnameFast( pSurvivorPosition, survivorPositionStr ) ) != NULL )
	{
		const char *pszSurvivorName = pSurvivorPosition->GetSurvivorName();
		SurvivorCharacterType positionCharacter = ( pszSurvivorName ) ? GetCharacterFromName( pszSurvivorName ) : INVALID_SURVIVOR_CHARACTER;

		if ( bWantsL4D2Survivors && positionCharacter >= FIRST_L4D1_SURVIVOR && positionCharacter < NUM_SURVIVOR_CHARACTERS_INCL_L4D1 )
		{
			// Don't use positions that are assigned for L4D1 survivors
			continue;
		}	
		else if ( bWantsL4D1Survivors && positionCharacter >= FIRST_L4D2_SURVIVOR && positionCharacter <= LAST_L4D2_SURVIVOR )
		{
			// Don't use positions that are assigned for L4D2 survivors
			continue;
		}	
		else if ( pSurvivorPosition->GetGameMode() )
		{
			// This position is tagged for a specific game mode
			if ( FStrEq( pGameMode, pSurvivorPosition->GetGameMode() ) )
			{
				vecGameModeSurvivorPositions.AddToTail( pSurvivorPosition );
			}
		}
		else
		{
			// This position is open for use by anyone. Make sure it suits our needs
			TerrorNavArea *area = static_cast< TerrorNavArea * >( TheNavMesh->GetNearestNavArea( pSurvivorPosition, 0 ) );
			bool bSpawnCheckpointFound = area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT );
			if ( bSpawnCheckpointFound == bWantsSpawnCheckpoint )
			{
				vecGeneralSurvivorPositions.AddToTail( pSurvivorPosition );
			}
		}
	}

	bool bGameModePositionsFound = vecGameModeSurvivorPositions.Count() > 0;
	CUtlVector< CSurvivorPosition* > &vecSurvivorPositions = bGameModePositionsFound ? vecGameModeSurvivorPositions : vecGeneralSurvivorPositions;

	// check for a named position for this survivor
	FOR_EACH_VEC( vecSurvivorPositions, iter )
	{
		CSurvivorPosition *pTestPosition = vecSurvivorPositions[iter];
		SurvivorCharacterType positionCharacter = ( pTestPosition->GetSurvivorName() ) ? GetCharacterFromName( pTestPosition->GetSurvivorName() ) : INVALID_SURVIVOR_CHARACTER;
		if ( positionCharacter != INVALID_SURVIVOR_CHARACTER && survivor == positionCharacter )
		{
			pFinalPosition = pTestPosition;
			break;
		}
	}

	if ( !pFinalPosition )
	{
		// Loop forever through the available survivor positions
		static int idx = -1;
		if ( g_Zone.FirstSpawn && vecSurvivorPositions.Count() )
		{
			pFinalPosition = vecSurvivorPositions[0];
		}
		else if ( vecSurvivorPositions.Count() )
		{
			++idx;
			if ( idx >= vecSurvivorPositions.Count() )
			{
				idx = 0;
			}
			pFinalPosition = vecSurvivorPositions[idx];
		}
	}

	if ( pFinalPosition )
	{
		// We found an appropriate info_survivor_position.  That's where we spawn.
		if ( spawnPosition )
		{
			*spawnPosition = pFinalPosition->GetAbsOrigin();
		}

		if ( spawnAngles )
		{
			*spawnAngles = pFinalPosition->GetAbsAngles();
		}

		if ( spawnArea )
		{
			*spawnArea = static_cast< TerrorNavArea * >(TheNavMesh->GetNearestNavArea( pFinalPosition ));
		}


		//DevMsg( "Using info_survivor_position %s for (%d)%s\n", pFinalPosition->GetDebugName(), survivor, SurvivorCharacterName(survivor) );
		return true;
	}

	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		// No spawn positions - find a good location near the finale or battlefield area for the initial spawn
		FOR_EACH_VEC( TheNavAreas, it )
		{
			TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
			if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLESTATION ) )
			{
				if ( spawnPosition )
				{
					*spawnPosition = area->GetCenter() + Vector( 0, 0, StepHeight );
				}

				if ( spawnAngles )
				{
					*spawnAngles = vec3_angle;
					FindWeaponSpawnLookAtAngles( area->GetCenter() + Vector( 0, 0, StepHeight ), spawnAngles );
				}

				if ( spawnArea )
				{
					*spawnArea = area;
				}

				//DevMsg( "Using BATTLESTATION area %d for (%d)%s\n", area->GetID(), survivor, SurvivorCharacterName(survivor) );
				return true;
			}
		}
	}

	// Second pass - look for a Checkpoint nav area that doesn't belong to an outgoing transition
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[it]);
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_PLAYER_START ) )
		{
			if ( spawnPosition )
			{
				*spawnPosition = area->GetCenter() + Vector( 0, 0, StepHeight );
			}

			if ( spawnAngles )
			{
				*spawnAngles = vec3_angle;
				FindWeaponSpawnLookAtAngles( area->GetCenter() + Vector( 0, 0, StepHeight ), spawnAngles );
			}

			if ( spawnArea )
			{
				*spawnArea = area;
			}

			//DevMsg( "Using PLAYER_START area %d for (%d)%s\n", area->GetID(), survivor, SurvivorCharacterName(survivor) );
			return true;
		}

		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			if ( IsAreaConnectedToNonCheckpointArea( area ) )
			{
				continue;
			}

			Vector center = area->GetCenter() + Vector( 0, 0, HalfHumanHeight );
			const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( center );
			if ( checkpoint )
			{
				if ( !checkpoint->IsOutwardFacing() )
				{
					QAngle angles;
					if ( checkpoint->GetSpawnPosition( &center, &angles, &area ) )
					{

						if ( spawnPosition )
						{
							*spawnPosition = center;
						}

						if ( spawnAngles )
						{
							*spawnAngles = angles;
						}

						if ( spawnArea )
						{
							*spawnArea = area;
						}

						//DevMsg( "Using checkpoint area %d for (%d)%s\n", area->GetID(), survivor, SurvivorCharacterName(survivor) );
						return true;
					}
				}
			}
		}
	}

	// look for an info_player_start for debugging
	CBaseEntity *start = gEntList.FindEntityByClassname( NULL, "info_player_start" );
	if ( start )
	{
		if ( spawnPosition )
		{
			*spawnPosition = start->GetAbsOrigin();
		}

		if ( spawnAngles )
		{
			*spawnAngles = vec3_angle;
			FindWeaponSpawnLookAtAngles( start->GetAbsOrigin(), spawnAngles );
		}

		if ( spawnArea )
		{
			TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavMesh->GetNearestNavArea( start->GetAbsOrigin() ));
			*spawnArea = area;
		}

		//DevMsg( "Using info_player_start %s for (%d)%s\n", start->GetDebugName(), survivor, SurvivorCharacterName(survivor) );
		return true;
	}

	// No?  Any random area?
	if ( TheNavAreas.Count() )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavAreas[0]);
		if ( spawnPosition )
		{
			*spawnPosition = area->GetCenter() + Vector( 0, 0, HalfHumanHeight );
		}

		if ( spawnAngles )
		{
			*spawnAngles = vec3_angle;
			FindWeaponSpawnLookAtAngles( area->GetCenter() + Vector( 0, 0, HalfHumanHeight ), spawnAngles );
		}

		if ( spawnArea )
		{
			*spawnArea = area;
		}

		return true;
	}

	// Bah...
	Warning( "GetPlayerSpawnPosition: No spawn zones\n" );
	return false;
	}, nullptr, survivor, spawnPosition, spawnAngles, spawnArea );
}

