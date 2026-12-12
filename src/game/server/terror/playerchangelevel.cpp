// PlayerChangelevel.cpp
// Handles saving/restoring player data across changelevel transitions
// Author: Matthew D. Campbell, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "namedpoints.h"
#include "cs_player.h"
#include "terrorgamerules.h"
#include "weapon_csbase.h"
#include "bot_util.h"
#include "zombiemanager.h"
#include "terrornav.h"
#include "checkpoint.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "abilities/baseability.h"
#include "weapons/terrorgun.h"
#include "weapons/terrormeleeweapon.h"
#include "transitioningplayer.h"
#include "nextbotmanager.h"
#include "datacache/imdlcache.h"
#include "changelevel.h"
#include "survivorbot/survivorbot.h"
#include "terrorfunctorutils.h"
#include "weapons/firstaidkit.h"
#include "fmtstr.h"
#include "team.h"
#include "playerspawn.h"
#include "playerreport.h"
#include "vocalizer.h"
#include "director_challenge.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern CUtlVectorInitialized< const char * > SurvivorModels;
extern CUtlVector< const char * > InfectedModels[NUM_ZOMBIE_CLASSES];
Vector DropToGround( CBaseEntity *pMainEnt, const Vector &vPos, const Vector &vMins, const Vector &vMaxs );
extern ConVar ZombieSurvivorRespawnHealth;
extern void StopTankMusic( void );
extern ConVar SurvivorBotTransition;
static int s_placeholderBotIndex = -1;
extern void Commentary_AbortCurrentNode( void );

//-----------------------------------------------------------------------------------------------------------------------------
enum RestoreState
{
	RESTORE_CONNECTING,
	RESTORE_SPAWNING,
	RESTORE_DONE,
};


//-----------------------------------------------------------------------------------------------------------------------------
bool IsPointInMap( const Vector& pos, CTerrorPlayer *ignore )
{
	trace_t trace;
	UTIL_TraceLine( pos + Vector( 0, 0, 5 ), pos + Vector( 0, 0, -10000 ), MASK_SURVIVORSOLID, ignore, COLLISION_GROUP_NONE, &trace );

	// if the point is in a solid, we're in the map but not in a valid place
	if ( trace.startsolid )
		return false;

	// If there is something solid below this point, it's in the map
	if ( trace.fraction > 0.0f && trace.fraction < 1.0f )
		return true;

	return false;
}


//-----------------------------------------------------------------------------------------------------------------------------
static bool CanPlayerSpawnHere( const Vector &spot, bool crouched, int teamNumber )
{
	int mask = IsASurvivorTeam( teamNumber ) ? MASK_SURVIVORSOLID : MASK_ZOMBIESOLID;

	trace_t trace;
	UTIL_TraceHull( spot, spot,
		(crouched)?VEC_DUCK_HULL_MIN:VEC_HULL_MIN,
		(crouched)?VEC_DUCK_HULL_MAX:VEC_HULL_MAX,
		mask, NULL, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );

	// Open space?
	if ( !trace.startsolid && trace.fraction >= 1.0f )
	{
		trace_t trace;
		UTIL_TraceHull( spot, spot + Vector( 0, 0, -128 ),
			(crouched)?VEC_DUCK_HULL_MIN:VEC_HULL_MIN,
			(crouched)?VEC_DUCK_HULL_MAX:VEC_HULL_MAX,
			mask, NULL, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );

		// Ground underneath?
		if ( !trace.startsolid && trace.fraction < 1.0f )
		{
			return true;
		}
	}

	return false;
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Collect nearby areas a zombie could be moved to
 */
class CollectRespawnAreas
{
public:
	CollectRespawnAreas( int team )
	{
		m_team = team;
	}

	bool operator() ( CNavArea *baseArea )
	{
		TerrorNavArea *area = static_cast< TerrorNavArea * >( baseArea );

		if (area->HasSpawnAttributes( TerrorNavArea::SPAWN_STOP_SCAN ))
		{
			return false;
		}

		if ( IsASurvivorTeam( m_team ) && !area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			return true;
		}

		if ( m_team == TEAM_ZOMBIE && area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			return true;
		}

		m_areas.AddToTail( area );
		return true;
	}

	NavAreaVector *GetAreas( void )
	{
		return &m_areas;
	}

private:
	int m_team;
	NavAreaVector m_areas;
};


//-----------------------------------------------------------------------------------------------------------------------------
bool FindNearbySpawnSpot( CTerrorPlayer *player, Vector *spawnPos, int teamNumber, bool crouched, float range )
{
	CollectRespawnAreas collect( teamNumber );
	Extent e = { *spawnPos - Vector( range, range, range ), *spawnPos + Vector( range, range, range ) };
	TheNavMesh->ForAllAreasOverlappingExtent( collect, e );
	NavAreaVector *respawnAreas = collect.GetAreas();

	CNavArea *startArea = TheNavMesh->GetNearestNavArea( *spawnPos );

	Vector startPos = *spawnPos;
	if ( respawnAreas && respawnAreas->Count() )
	{
		const int maxTries = 100;
		for( int i=0; i<maxTries; ++i )
		{
			int which = RandomInt( 0, respawnAreas->Count()-1 );
			TerrorNavArea *spawnArea = (TerrorNavArea *)(*respawnAreas)[ which ];
			if ( teamNumber == TEAM_ZOMBIE && !(player && player->IsGhost()) && spawnArea->IsPotentiallyVisibleToSurvivorTeam() )
			{
				continue;
			}

			if ( spawnArea->IsBlocked( teamNumber ) || spawnArea->IsDamaging() )
			{
				continue;
			}

			ShortestPathCost cost;
			float distance = startArea ? NavAreaTravelDistance( startArea, spawnArea, cost ) : 0.0f;
			if ( distance < range )
			{
				*spawnPos = spawnArea->FindRandomSpot();
				if ( CanPlayerSpawnHere( *spawnPos, crouched, teamNumber ) )
				{
					UTIL_LogPrintf( "FindNearbySpawnSpot: Moving %s from %s to %s in a nearby nav area (%d) with max range of %f\n",
						(player)?player->GetPlayerName():"BOT", VecToString(startPos), VecToString(*spawnPos), spawnArea->GetID(), range );
					return true;
				}
			}
		}
	}

	return false;
}


//-----------------------------------------------------------------------------------------------------------------------------
// Pick a PLAYER_SPAWN position for survivors after a mid-campaign finale in solo mode
static Vector GetRespawnPos( CTerrorPlayer *player )
{
	if ( player->GetTeamNumber() != TEAM_SURVIVOR )
	{
		return vec3_origin;	// don't spawn PZs after a finale in solo mode
	}

	Vector pos( vec3_origin );
	GetPlayerSpawnPosition( player->GetCharacter(), &pos );
	return pos;
}


//-----------------------------------------------------------------------------------------------------------------------------
static Vector GetSafeSpawnPos( CTerrorPlayer *player, const Vector pos, bool crouched, int teamNumber, QAngle *angles )
{
	Vector clearPos( pos );

	// Map restart can put us out in space, so pick a new spawn pos in the start checkpoint
	if ( TheDirector->IsMapRestart() )
	{
		const Checkpoint *checkpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
		if ( checkpoint )
		{
			checkpoint->GetSpawnPosition( &clearPos, angles );
		}
	}

	if ( teamNumber == TEAM_ZOMBIE )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheTerrorNavMesh()->GetNearestNavArea( pos );
		if ( area && area->IsPotentiallyVisibleToSurvivorTeam() )
		{
			if ( TheDirector->GetTacticalServices()->IsVisibleToTeam( pos, TEAM_SURVIVOR ) || TheDirector->GetTacticalServices()->IsVisibleToTeam( pos + VEC_VIEW, TEAM_SURVIVOR ) )
			{
				// Try to find a safe area
				if ( FindNearbySpawnSpot( player, &clearPos, teamNumber, crouched, 1000.0f ) )
				{
					return clearPos;
				}

				if ( FindNearbySpawnSpot( player, &clearPos, teamNumber, crouched, 2000.0f ) )
				{
					return clearPos;
				}

				if ( FindNearbySpawnSpot( player, &clearPos, teamNumber, crouched, 3000.0f ) )
				{
					return clearPos;
				}

				if ( FindNearbySpawnSpot( player, &clearPos, teamNumber, crouched, 10000.0f ) )
				{
					return clearPos;
				}

				return vec3_origin; // don't spawn in front of survivors.  instead, we'll go to a respawn state.
			}
		}
	}

	if ( !clearPos.IsZero() && UTIL_CanEntityFit(
		player,
		clearPos, (crouched ? VEC_DUCK_HULL_MIN : VEC_HULL_MIN), (crouched ? VEC_DUCK_HULL_MAX : VEC_HULL_MAX) ) )
	{
		UTIL_LogPrintf( "GetSafeSpawnPos: %s ideal pos %s is clear\n", (player)?player->GetPlayerName():"BOT", VecToString(pos) );
		return clearPos;
	}

	// we're starting solid, so try to find a nearby nav area we can spawn on.
	if ( FindNearbySpawnSpot( player, &clearPos, teamNumber, crouched, 150.0f ) )
	{
		return clearPos;
	}

	// Look a little farther if we can't find anything.
	if ( FindNearbySpawnSpot( player, &clearPos, teamNumber, crouched, 1000.0f ) )
	{
		return clearPos;
	}

	UTIL_LogPrintf( "GetSafeSpawnPos: Spawning %s stuck at %s - couldn't find a nearby empty space\n", (player)?player->GetPlayerName() : "BOT", VecToString( pos ) );
	if ( teamNumber == TEAM_ZOMBIE )
		return vec3_origin; // if we're not finding a good spawn point, go to the origin.  We'll key off of that to respawn.

	return pos;
}


//-----------------------------------------------------------------------------------------------------------------------------
CON_COMMAND( test_point, "" )
{
	if ( args.ArgC() != 4 )
	{
		return;
	}

	Vector pos(
		atof( args[1] ),
		atof( args[2] ),
		atof( args[3] ) );

	bool inMap = IsPointInMap( pos, NULL );
	DevMsg( "Pos %f %f %f is%s in the map.\n",
		pos.x, pos.y, pos.z,
		(inMap)?"":" not" );
}


//-----------------------------------------------------------------------------------------------------------------------------
class PlayerSaveData
{
public:
	~PlayerSaveData()
	{
		m_data->deleteThis();
	}

	PlayerSaveData( KeyValues *saveData )
	{
		m_data = saveData->MakeCopy();
	}

	PlayerSaveData( const PlayerSaveData &other )
	{
		m_data = other.m_data->MakeCopy();
	}

	PlayerSaveData( CTerrorPlayer *player, const char *dataTitle = "player" )
	{
		MEM_ALLOC_CREDIT();
		m_data = new KeyValues( dataTitle );

		int i;
		SetInt( "userID", player->GetUserID() );
		SetInt( "reportid", player->GetPlayerReportID() );
		SetInt( "restoreState", RESTORE_CONNECTING );

		const char *str = player->GetPlayerName();
		SetString( "name", str );
		if ( !(player->GetFlags() & FL_FAKECLIENT) )
		{
			str = engine->GetClientConVarValue( player->entindex(), "name" );
		}
		SetString( "idealName", str );

		SetVector( "pos", player->GetAbsOrigin() );
		SetVector( "vel", player->GetAbsVelocity() );
		QAngle tmpAngles = player->GetAbsAngles();
		tmpAngles[YAW] = player->EyeAngles()[YAW];
		SetQAngle( "angles", tmpAngles );
		SetBool( "positionFixedUp", false );

		SetBool( "duckedFlag", (player->GetFlags() & FL_DUCKING) != 0 );
		SetBool( "ducked", player->m_Local.m_bDucked );
		SetBool( "ducking", player->m_Local.m_bDucking );

		if ( TheDirector->IsInTransition() && TheDirector->IsTransitionScenarioRestart() )
		{
			SetInt( "teamNumber", player->GetTeamNumber() );
			SetInt( "playerClass", CS_CLASS_NONE );
			if ( player->IsOnASurvivorTeam() )
			{
				SetString( "modelName", STRING( player->GetModelName() ) );
			}
			else
			{
				SetString( "modelName", "" );
			}
			SetString( "zombieClass", ZombieClassName( NUM_ZOMBIE_CLASSES ) );
			SetInt( "skin", player->m_nSkin );
			UTIL_LogPrintf( "(SKIN) %s saved model [%s] via PlayerSaveData\n", GetString( "idealName" ), GetString( "modelName" ) );

			SetInt( "state", STATE_OBSERVER_MODE );
			SetInt( "health", 1 );
			SetFloat( "healthBuffer", 0.0f );
			SetBool( "fumes", false );

			SetBool( "flashlight", false );
			SetBool( "incapacitated", false );
		}
		else
		{
			SetInt( "teamNumber", player->GetTeamNumber() );
			SetInt( "playerClass", player->PlayerClass() );
			SetInt( "skin", player->m_nSkin );
			SetString( "zombieClass", ZombieClassName( player->GetClass() ) );
			SetString( "modelName", STRING( player->GetModelName() ) );
			UTIL_LogPrintf( "(SKIN) %s saved model [%s] via PlayerSaveData\n", GetString( "idealName" ), GetString( "modelName" ) );

			SetInt( "state", player->State_Get() );
			SetInt( "health", player->GetHealth() );
			SetFloat( "healthBuffer", player->GetHealthBuffer() );
			SetBool( "fumes", player->IsGoingToDie() );

			SetBool( "flashlight", player->FlashlightIsOn() ? true : false );
			SetBool( "incapacitated", player->IsIncapacitated() );
		}

		SetInt( "character", player->GetCharacter() );
		SetInt( "survivorSet", CTerrorGameRules::GetSurvivorSet() );

		SetBool( "hasUsedFlashlight", player->m_hasUsedFlashlight );
		SetInt( "kills", player->FragCount() );
		SetInt( "deaths", player->DeathCount() );
		SetInt( "survivorKills", player->GetSurvivorKills() );
		SetInt( "score", player->GetScore() );
		SetInt( "currentReviveCount", player->m_currentReviveCount );
		SetBool( "thirdStrike", player->m_bIsOnThirdStrike );
		SetInt( "missionReviveCount", player->m_missionReviveCount );

		SetBool( "wantsToPlay", player->WantsToPlay() );

		for ( i=WEAPON_NONE+1; i<WEAPON_MAX; ++i )
		{
			CTerrorWeapon *weapon = player->GetTerrorWeapon( (CSWeaponID)i );
			if ( !weapon )
				continue;

			if ( weapon->GetSlot() == WEAPON_SLOT_FIRSTAID )
			{
				CBaseBackpackItem *pBackpackItem = dynamic_cast< CBaseBackpackItem * >( weapon );
				if ( pBackpackItem && pBackpackItem->IsPerformingAction() )
				{
					continue;
				}
			}

			SetWeapon( (CSWeaponID)i, weapon );
		}

		CWeaponCSBase *weapon = player->GetActiveCSWeapon();
		if ( weapon )
			SetString( "activeWeapon", WeaponIDToAlias( weapon->GetWeaponID() ) );
		else
			SetString( "activeWeapon", WeaponIDToAlias( WEAPON_NONE ) );

		SetInt( "lastPrimaryWeaponId", player->GetLastPrimaryWeaponID() );
		SetInt( "lastPrimaryWeaponAmmo", player->GetLastPrimaryWeaponAmmo() );
		SetInt( "lastSecondaryWeaponId", player->GetLastSecondaryWeaponID() );
		SetBool( "lastHadElites", player->GetLastHadElites() );

		if ( player->m_hRestoreSecondaryWeapon.Get() != NULL )
		{
			CSWeaponID id = player->m_hRestoreSecondaryWeapon->GetWeaponID();
			const char *pWeaponName = WeaponIDToClassname( id );
			if ( id == WEAPON_MELEE )
			{
				CTerrorMeleeWeapon *pMelee = ToTerrorMeleeWeapon( player->m_hRestoreSecondaryWeapon.Get() );
				if ( pMelee )
				{
					pWeaponName = pMelee->GetMeleeWeaponInfo()->GetWeaponName();
				}
			}
			SetString( "restoreSecondaryWeaponName", pWeaponName );
		}

		for ( i=0; i<NUM_ZOMBIE_CLASSES; ++i )
		{
			SetZombieClassFloat( i, "timestamp", gpGlobals->curtime - player->m_classTimestamp[i] );
			SetZombieClassInt( i, "spawns", player->m_classSpawnCount[i] );
		}

		SetFloat( "minDeadDuration", player->m_minDeadDuration );
		SetFloat( "maxDeadDuration", player->m_maxDeadDuration );
		SetFloat( "totalDeadDuration", player->m_totalDeadDuration );
		SetInt( "deadCount", player->m_deadCount );

		if( player->GetCustomAbility() )
		{
			// If we have an ability, record its time left
			float abilityTimerTime = player->GetCustomAbility()->GetActivationTimeRemaining();
			float abilityTimerDuration = player->GetCustomAbility()->GetCountdownDuration();
			if ( abilityTimerTime > 0 && abilityTimerTime < 60.0f && abilityTimerDuration > 0 && abilityTimerDuration < 60.0f )
			{
				SetFloat( "abilityTimerTime", player->GetCustomAbility()->GetActivationTimeRemaining() );
				SetFloat( "abilityTimerDuration", player->GetCustomAbility()->GetCountdownDuration() );
			}
			else
			{
				SetFloat( "abilityTimerTime", 0.0f );
				SetFloat( "abilityTimerDuration", 0.0f );
			}
		}
		else
		{
			SetFloat( "abilityTimerTime", 0.0f );
			SetFloat( "abilityTimerDuration", 0.0f );
		}

		for( int typeIndex = 0; typeIndex < NUM_ZOMBIE_CLASSES; typeIndex++ )
		{
			SetZombieClassInt( typeIndex, "missionZombieKills", player->m_missionZombieKills[typeIndex] );
		}

		for( int awardIndex = 0; awardIndex < AWARD_TYPE_COUNT; awardIndex++ )
		{
			if ( player->m_missionAwardCounts[awardIndex] != 0 )
			{
				SetAwardInt( awardIndex, player->m_missionAwardCounts[awardIndex] );
			}
		}

		SetInt( "tankTickets", player->m_tankTickets );
		SetInt( "missionSurvivorDamage", player->m_missionSurvivorDamage );

		if ( player->m_vocalizer )
		{
			SetBool( "hasSaidScenarioJoin", player->m_vocalizer->HasSaidScenarioJoin() );
		}

		SetInt( "missionIDSpawnedOn", player->m_missionIDSpawnedOn );
		SetInt( "teamSpawnedOn", player->m_teamSpawnedOn );

		SetBool( "idle", player->m_bIdleAfterLevelTransition );
	}

	void GiveWeapon( CTerrorPlayer *player, CSWeaponID weaponID, KeyValues *weaponData )
	{
		if ( weaponID == WEAPON_NONE )
			return;

		const char *pszWeaponName;

		if ( weaponData->GetBool( "meleeWeapon" ) )
		{
			pszWeaponName = weaponData->GetString( "meleeWeaponName" );
		}
		else
		{
			pszWeaponName = UTIL_VarArgs( "weapon_%s", WeaponIDToAlias( weaponID ) );
		}

		CWeaponCSBase *weapon = dynamic_cast< CWeaponCSBase * >( player->GiveNamedItem( pszWeaponName, weaponData->GetInt( "reloaded" ) ) );
		if ( !weapon )
		{
			Warning( "Couldn't give unknown weapon %d\n", weaponID );
			return;
		}

		CTerrorGun *gun = ToTerrorGun(weapon);
		if ( gun )
		{
			if ( weaponData->GetInt( "dual" ) != 0 )
			{
				gun->EquipSecondWeapon();
			}

			if ( weaponData->GetInt( "reloaded" ) != 0 )
			{
				gun->SetHasBeenReloaded( true );
			}

			for ( int i=0; i<NUM_SURVIVOR_UPGRADES; ++i )
			{
				SurvivorUpgradeType upgrade = (SurvivorUpgradeType)i;
				if ( weaponData->GetBool( UTIL_VarArgs( "UPGRADE_%s", UpgradeToString(upgrade) ) ) )
				{
					gun->AddUpgrade( upgrade );
				}
			}

			gun->SetUpgradedPrimaryAmmoCount( weaponData->GetInt( "upgradedAmmoCount" ) );
		}

		weapon->m_iClip1 = weaponData->GetInt( "currentMagazine" );

		int ammoIndex = weapon->GetPrimaryAmmoType();
		if ( ammoIndex != -1 )
		{
			player->SetAmmoCount( weaponData->GetInt( "extraAmmo" ), ammoIndex );
		}
	}

	void RestoreModelData( CTerrorPlayer *player )
	{
		if ( player->IsOnASurvivorTeam() )
		{
			CUtlVector< const char * > *models = &SurvivorModels;
			const char *tmpModelName = GetString( "modelName" );
			if ( models && *tmpModelName )
			{
				for ( int i=0; i<models->Count(); ++i )
				{
					if ( FStrEq( (*models)[i], tmpModelName ) )
					{
						player->SetModel( (*models)[i] );	// need a static string to pass to SetModel...
						break;
					}
				}
			}
		}

		player->m_iClass = GetInt( "playerClass" );
		player->SetModelFromClass();	// has some side effects we might need :(
		CUtlVector< const char * > *models = &SurvivorModels;
		if ( player->GetTeamNumber() == TEAM_ZOMBIE )
		{
			ZombieClassType zombieClass = player->GetClass();
			if ( zombieClass == NUM_ZOMBIE_CLASSES )	// bots being added to the server are of type NUM_ZOMBIE_CLASSES
			{
				zombieClass = ZOMBIE_NORMAL;
			}
			models = &InfectedModels[zombieClass];
			if ( !models->Count() )
			{
				models = &InfectedModels[ ZOMBIE_HUNTER ];
			}
		}

		const char *tmpModelName = GetString( "modelName" );
		if ( models && *tmpModelName )
		{
			for ( int i=0; i<models->Count(); ++i )
			{
				if ( FStrEq( (*models)[i], tmpModelName ) )
				{
					player->SetModel( (*models)[i] );	// need a static string to pass to SetModel...
					break;
				}
			}
		}
		player->SetCharacter( (SurvivorCharacterType)GetInt( "character" ) );

		if ( player->IsOnASurvivorTeam() )
		{
			UTIL_LogPrintf( "(SKIN) Survivor %s changed model to %s (wanted %s) via RestoreModelData\n",
				player->GetPlayerName(), STRING( player->GetModelName() ), GetString( "modelName" ) );
		}

		player->m_nSkin = GetInt( "skin" );
	}

	void ChangeToDeadOnTeam( int team )
	{
		SetInt( "teamNumber", team );
		SetInt( "state", STATE_OBSERVER_MODE );
		SetInt( "health", 0 );
		SetFloat( "healthBuffer", 0 );
		SetBool( "fumes", false );
		SetBool( "incapacitated", false );

		// remove all the weapons
		KeyValues *pData = m_data->FindKey( "weapon" );
		while ( pData )
		{
			m_data->RemoveSubKey( pData );
			pData->deleteThis();

			pData = m_data->FindKey( "weapon" );
		}
	}

	void Restore( CTerrorPlayer *player )
	{
		UTIL_LogPrintf( "Restoring player %s(%d) after changelevel\n", player->GetPlayerName(), player->GetUserID() );
		if ( player->TakeOverBot( true ) )
		{
			ThePlayerReporter->CreateAwardTemplatesForPlayer( player );
			IGameEvent *event = gameeventmanager->CreateEvent( "player_spawn" );
			if ( event )
			{
				event->SetInt("userid", player->GetUserID() );
				gameeventmanager->FireEvent( event );
			}

			player->m_missionIDSpawnedOn = GetInt( "missionIDSpawnedOn" );
			player->m_teamSpawnedOn = GetInt( "teamSpawnedOn" );

			// Record the fact that we took over a bot
			SetBool( "tookOverBot", true );

			if ( GetBool( "idle" ) )
			{
				// force us to go afk on first think
				// delay this so we get a clean initial state - otherwise the specgui thinks we're dead
				player->m_GoAFKTimer.Start( 5.0 );
			}

			return;
		}

		if ( !TheDirector->IsInTransition() )
		{
			// We're coming in late.  Try to rejoin the same team.  If there's no space available, just go spec.
			if ( GetInt( "teamNumber" ) == TEAM_SURVIVOR )
			{
				if ( UTIL_HumansOnTeam( TEAM_SURVIVOR ) >= ZombieSurvivorLimit.GetInt() )
				{
					if ( UTIL_HumansOnTeam( TEAM_ZOMBIE ) >= ZombieMaxPlayerZombies.GetInt() )
					{
						// gotta go spec
						ChangeToDeadOnTeam( TEAM_SPECTATOR );
					}
					else
					{
						// switch from survivor->zombie
						ChangeToDeadOnTeam( TEAM_ZOMBIE );
					}
				}
			}
			else if ( GetInt( "teamNumber" ) == TEAM_ZOMBIE )
			{
				if ( UTIL_HumansOnTeam( TEAM_ZOMBIE ) >= ZombieMaxPlayerZombies.GetInt() )
				{
					if ( UTIL_HumansOnTeam( TEAM_SURVIVOR ) >= ZombieSurvivorLimit.GetInt() )
					{
						// gotta go spec
						ChangeToDeadOnTeam( TEAM_SPECTATOR );
					}
					else
					{
						// switch from zombie->survivor
						ChangeToDeadOnTeam( TEAM_SURVIVOR );
					}
				}
			}
		}

		if ( GetInt( "teamNumber" ) == TEAM_ZOMBIE )
		{
			ChangeToDeadOnTeam( TEAM_ZOMBIE );
		}

		// If we're restoring from a different set of survivor models, fix up the model name
		// The correct model would have been set later on, but if we don't fix this now
		// then it'll first try to load the previous survivor models with is no longer precached
		SurvivorCharacterType oldCharacter = GetCharacterFromModel( GetString( "ModelName" ) );
		SurvivorCharacterType newCharacter = oldCharacter;
		int iSurvivorSet = CTerrorGameRules::GetSurvivorSet();
		if ( GetInt( "SurvivorSet", iSurvivorSet ) != iSurvivorSet )
		{
			switch( oldCharacter )
			{
			case SURVIVOR_COACH:	newCharacter = SURVIVOR_MANAGER; break;
			case SURVIVOR_PRODUCER:	newCharacter = SURVIVOR_TEENGIRL; break;
			case SURVIVOR_MECHANIC:	newCharacter = SURVIVOR_BIKER; break;
			case SURVIVOR_GAMBLER:	newCharacter = SURVIVOR_NAMVET; break;

			case SURVIVOR_MANAGER:	newCharacter = SURVIVOR_COACH; break;
			case SURVIVOR_TEENGIRL:	newCharacter = SURVIVOR_PRODUCER; break;
			case SURVIVOR_BIKER:	newCharacter = SURVIVOR_MECHANIC; break;
			case SURVIVOR_NAMVET:	newCharacter = SURVIVOR_GAMBLER; break;
			}

			SetString( "ModelName", SurvivorModels[newCharacter] );
		}

		player->ChangeTeam( GetInt( "teamNumber" ) );
		player->m_iClass = GetInt( "playerClass" );
		player->SetWantsToPlay( GetBool( "wantsToPlay" ) );
		if ( GetBool( "wantsToPlay" ) )
		{
			UTIL_LogPrintf( "%s is waiting to play\n", GetString( "idealName" ) );
		}

		if ( GetInt( "teamNumber" ) == TEAM_SURVIVOR && GetInt( "state" ) != STATE_ACTIVE )
		{
			if ( !TheDirector->IsInTransition() )
			{
				// respawn late-arriving dead survivors
				UTIL_LogPrintf( "Respawning dead survivor %s\n", GetString( "idealName" ) );
				player->CheckpointRespawn( TheTerrorNavMesh()->GetInitialCheckpoint() );
			}
			else
			{
				// leave 'em dead while we bring across the living guys...
				player->State_Transition( STATE_OBSERVER_MODE );
				player->m_lifeState = LIFE_DEAD;
			}
		}
		else
		{
			UTIL_LogPrintf( "Respawning %s\n", GetString( "idealName" ) );

			if ( player->GetTeamNumber() == TEAM_ZOMBIE )
			{
				player->State_Transition( STATE_OBSERVER_MODE );
				player->m_lifeState = LIFE_DEAD;
			}
			else if ( player->GetTeamNumber() == TEAM_SURVIVOR && GetInt( "state" ) == STATE_ACTIVE )
			{
				player->State_Transition( STATE_ACTIVE );
				player->Spawn();
			}
			else
			{
				player->State_Transition( STATE_OBSERVER_MODE );
				player->m_lifeState = LIFE_DEAD;
			}

			if ( GetBool( "after_finale" ) )
			{
				// Post-finale, players start at full health again
				SetInt( "health", 100 );
				SetFloat( "healthBuffer", 0.0f );
			}

			if ( !player->IsGhost() )
			{
				player->m_iHealth = GetInt( "health" );
				player->SetHealthBuffer( GetFloat( "healthBuffer" ) );
				player->m_isIncapacitated = GetBool( "incapacitated" );
				player->m_isGoingToDie = GetBool( "fumes" );
			}
		}
		RestoreModelData( player );

		if ( !TheDirector->IsTransitionScenarioRestart() && player->IsAlive() )
		{
			// restore ducking state
			MEM_ALLOC_CREDIT();
			player->m_Local.m_bDucked = GetBool( "ducked" );
			player->m_Local.m_bDucking = GetBool( "ducking" );
			if ( GetBool( "duckedFlag" ) )
			{
				player->AddFlag( FL_DUCKING );
				player->SetCollisionBounds( VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
			}
			else
			{
				player->SetCollisionBounds( VEC_HULL_MIN, VEC_HULL_MAX );
			}

			if ( !player->IsGhost() )
			{
				Vector mapDelta = GetTransitionedLandmarkOffset();
				Vector clearPos = GetVector( "pos" );
				QAngle absAngles( GetQAngle( "angles" ) );
				if ( !GetBool( "positionFixedUp" ) )
				{
					clearPos += mapDelta;
					HackRotateAroundLandmark( clearPos, absAngles );
					SetVector( "pos", clearPos );
					SetBool( "positionFixedUp", true );
				}
				Vector savedPos = clearPos;
				if ( GetBool( "after_finale" ) )
				{
					clearPos = GetRespawnPos( player );
				}
				UTIL_LogPrintf( "%s wants to respawn at %f %f %f\n", GetString( "idealName" ), clearPos.x, clearPos.y, clearPos.z );
				clearPos = GetSafeSpawnPos( player, clearPos, GetBool( "duckedFlag" ), GetInt( "teamNumber" ), &absAngles );
				UTIL_LogPrintf( "%s gets respawn pos %f %f %f\n", GetString( "idealName" ), clearPos.x, clearPos.y, clearPos.z );

				if ( IsASurvivorTeam( GetInt( "teamNumber" ) ) )
				{
					SetVector( "vel", vec3_origin );
				}

				Vector tmpVel( GetVector( "vel" ) );
				player->Teleport( &clearPos, &absAngles, &tmpVel );
				player->SetAbsAngles( absAngles );
			}
		}

		// If they're not spawning immediately, give them a viewmodel
		if ( !player->IsAlive() )
		{
			DevMsg( "Creating viewmodels for %s (transitioned dead)\n", GetString( "idealName" ) );
			player->CreateViewModel( 1 );
			player->CreateViewModel();
		}

		player->ResetFragCount();
		player->IncrementFragCount( GetInt( "kills" ) );
		player->ResetDeathCount();
		player->IncrementDeathCount( GetInt( "deaths" ) );
		player->m_survivorKills = GetInt( "survivorKills" );

		// Do not restore score here.  Score is handed out by PlayerReport in response to "player_spawn", which is before this.
		// PlayerReport also handles keeping track of cumulative score, so we need to do nothing.
		// (i.e. Score was saved as 2 before transition.  PlayerReport added 4 points and set to 6.  We don't want to either
		// set score to 2 or add 2 to the score.  It's already restored.)
		//player->SetScore( GetInt( "score" ) );

		player->m_currentReviveCount = GetInt( "currentReviveCount" );
		player->m_missionReviveCount = GetInt( "missionReviveCount" );
		player->m_bIsOnThirdStrike = GetBool( "thirdStrike" );

		if ( GetInt( "restoreState" ) == RESTORE_SPAWNING )
		{
			SetInt( "restoreState", RESTORE_DONE );
		}

		player->SetLastPrimaryWeaponID( (CSWeaponID)GetInt( "lastPrimaryWeaponId", WEAPON_NONE ) );
		player->SetLastPrimaryWeaponAmmo( GetInt( "lastPrimaryWeaponAmmo", 0 ) );
		player->SetLastSecondaryWeaponID( (CSWeaponID)GetInt( "lastSecondaryWeaponId", WEAPON_PISTOL ) );
		player->SetLastHadElites( GetBool( "lastHadElites", false ) );

		if ( !TheDirector->IsTransitionScenarioRestart() && player->IsAlive() && !player->IsGhost() )
		{
			player->RemoveAllWeapons();

			// Remove existing weapon instances and give new ones
			for ( KeyValues *pData = m_data->GetFirstSubKey() ; pData != NULL ; pData = pData->GetNextKey() )
			{
				if ( !Q_stricmp( pData->GetName(), "weapon" ) )
				{
					CSWeaponID weaponID = (CSWeaponID)pData->GetInt( "weaponID", WEAPON_NONE );
					if ( weaponID != WEAPON_NONE )
					{
						GiveWeapon( player, weaponID, pData );
					}
				}
			}

			const char *pWeaponName = GetString( "restoreSecondaryWeaponName", NULL );
			if ( pWeaponName )
			{
				// remove the weapon in secondary slot and restore their real secondary
				CBaseCombatWeapon *pWeapon = player->Weapon_GetSlot( WEAPON_SLOT_SECONDARY );
				if ( pWeapon )
				{
					player->Weapon_Detach( pWeapon );
					UTIL_Remove( pWeapon );
				}

				player->GiveNamedItem( pWeaponName );
			}

			// Set active weapon
			CWeaponCSBase *weapon = player->GetCSWeapon( AliasToWeaponID( GetString( "activeWeapon" ) ) );
			if ( weapon )
			{
				player->Weapon_Switch( weapon );

				if ( GetBool( "incapacitated" ) )
				{
					weapon->Holster( NULL );
				}
			}

			if ( GetBool( "flashlight" ) )
			{
				player->FlashlightTurnOn();
			}
			else
			{
				player->FlashlightTurnOff();
			}
		}

		player->m_hasUsedFlashlight = GetBool( "hasUsedFlashlight" );

		for ( int i=0; i<NUM_ZOMBIE_CLASSES; ++i )
		{
			player->m_classTimestamp[i] = gpGlobals->curtime - GetZombieClassFloat( i, "timestamp" );
			player->m_classSpawnCount.Set( i, GetZombieClassInt( i, "spawns" ) );
		}

		// This is relative to the map START time and cannot be sent across map transitions.
		player->m_timeOfDeath = 0.0f;
		player->m_minDeadDuration = GetFloat( "minDeadDuration" );
		player->m_maxDeadDuration = GetFloat( "maxDeadDuration" );
		player->m_totalDeadDuration = GetFloat( "totalDeadDuration" );
		player->m_deadCount = GetInt( "deadCount" );

		if( player->GetCustomAbility() )
		{
			// At this point in restore, Spawn should have given us our proper ability back.
			player->GetCustomAbility()->StartActivationTimer( GetFloat( "abilityTimerTime" ), GetFloat( "abilityTimerDuration" ) );
		}

		if( (TerrorNavArea *)TheNavMesh->GetNearestNavArea( player->WorldSpaceCenter(), false, 1000, true ) == NULL
			|| !((TerrorNavArea *)TheNavMesh->GetNearestNavArea( player->WorldSpaceCenter(), false, 1000, true ))->HasSpawnAttributes(TerrorNavArea::SPAWN_PLAYER_START) 
			)
		{
			// Until we fix the bug causing a new game coming from any map but 1 thinking it is a transition and not a new game, 
			// I'll just explicitly not restore these if we can tell we are now on map 1.
			// (Don't have a LastKnownArea yet)
			for( int typeIndex = 0; typeIndex < NUM_ZOMBIE_CLASSES; typeIndex++ )
			{
				player->m_missionZombieKills.Set( typeIndex, GetZombieClassInt( typeIndex, "missionZombieKills" ) );
			}

			for( int awardIndex = 0; awardIndex < AWARD_TYPE_COUNT; awardIndex++ )
			{
				player->m_missionAwardCounts.Set( awardIndex, GetAwardInt( awardIndex ) );
			}

			player->m_tankTickets = GetInt( "tankTickets" );
			player->m_missionSurvivorDamage = GetInt( "missionSurvivorDamage" );
		}

		if ( player->m_vocalizer )
		{
			player->m_vocalizer->SetHasSaidScenarioJoin( GetBool( "hasSaidScenarioJoin" ) );
		}

		player->m_missionIDSpawnedOn = GetInt( "missionIDSpawnedOn" );
		player->m_teamSpawnedOn = GetInt( "teamSpawnedOn" );

		if ( player->m_isIncapacitated )
		{
			player->OnRevived();
		}

		CSingleUserRecipientFilter filter( player );
		filter.MakeReliable();
		UserMessageBegin( filter, "TransitionRestore" );
		MessageEnd();

		IGameEvent *event = gameeventmanager->CreateEvent( "player_transitioned" );
		if ( event )
		{
			// An event letting people know this player has finished transitioning
			event->SetInt( "userid", player->GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		if ( GetBool( "idle" ) )
		{
			// force us to go afk on first think
			// delay this so we get a clean initial state - otherwise the specgui thinks we're dead
			player->m_GoAFKTimer.Start( 5.0 );
		}
	}

	// identifying information
	KeyValues *m_data;

	//--------------------------------------------------------------------------------------------------------
	void SetWeapon( CSWeaponID weaponID, CTerrorWeapon *weapon )
	{
		KeyValues *weaponData = new KeyValues( "weapon" );
		m_data->AddSubKey( weaponData );

		weaponData->SetInt( "weaponID", weaponID );

		if ( weaponID == WEAPON_MELEE )
		{
			CTerrorMeleeWeapon *pMelee = ToTerrorMeleeWeapon( weapon );
			if ( pMelee )
			{
				CMeleeWeaponInfo *pInfo = pMelee->GetMeleeWeaponInfo();
				if ( pInfo )
				{
					weaponData->SetBool( "meleeWeapon", true );
					weaponData->SetString( "meleeWeaponName", pInfo->GetWeaponName() );
				}
			}
		}

		weaponData->SetInt( "weaponSlot", weapon->GetSlot() );

		weaponData->SetInt( "currentMagazine", weapon->Clip1() );

		for ( int i=0; i<NUM_SURVIVOR_UPGRADES; ++i )
		{
			SurvivorUpgradeType upgrade = (SurvivorUpgradeType)i;
			if ( weapon->HasUpgrade( upgrade ) )
			{
				weaponData->SetBool( UTIL_VarArgs( "UPGRADE_%s", UpgradeToString(upgrade) ), true );
			}
		}

		weaponData->SetInt( "upgradedAmmoCount", weapon->GetUpgradedPrimaryAmmoCount() );

		int extraAmmo = 0;

		// assume ammo isn't shared between weapons
		int iAmmoIndex = weapon->GetPrimaryAmmoType();
		if( iAmmoIndex != -1 )
		{
			extraAmmo = weapon->GetPlayerOwner()->GetAmmoCount( iAmmoIndex );
		}

		weaponData->SetInt( "extraAmmo", extraAmmo );

		CTerrorGun *gun = ToTerrorGun(weapon);
		if ( gun )
		{
			weaponData->SetInt( "dual", gun->IsDualWielding() );
			weaponData->SetInt( "reloaded", gun->HasBeenReloaded() );
		}
	}

	//--------------------------------------------------------------------------------------------------------
	void SetBool( const char *keyName, bool value )
	{
		m_data->SetInt( keyName, value );
	}

	//--------------------------------------------------------------------------------------------------------
	bool GetBool( const char *keyName, bool defaultValue = false ) const
	{
		return m_data->GetInt( keyName, defaultValue ) != 0;
	}

	//--------------------------------------------------------------------------------------------------------
	void SetInt( const char *keyName, int value )
	{
		m_data->SetInt( keyName, value );
	}

	//--------------------------------------------------------------------------------------------------------
	int GetInt( const char *keyName, int defaultValue = 0 ) const
	{
		return m_data->GetInt( keyName, defaultValue );
	}

	//--------------------------------------------------------------------------------------------------------
	void SetFloat( const char *keyName, float value )
	{
		m_data->SetFloat( keyName, value );
	}

	//--------------------------------------------------------------------------------------------------------
	float GetFloat( const char *keyName, float defaultValue = 0 ) const
	{
		return m_data->GetFloat( keyName, defaultValue );
	}

	//--------------------------------------------------------------------------------------------------------
	void SetVector( const char *keyName, const Vector &value )
	{
		m_data->SetString( keyName, UTIL_VarArgs( "%f %f %f", value.x, value.y, value.z ) );
	}

	//--------------------------------------------------------------------------------------------------------
	Vector GetVector( const char *keyName, const Vector &defaultValue = vec3_origin ) const
	{
		const char *str = GetString( keyName );
		Vector value( defaultValue );

		sscanf( str, "%f %f %f", &value.x, &value.y, &value.z );
		return value;
	}

	//--------------------------------------------------------------------------------------------------------
	void SetQAngle( const char *keyName, const QAngle &value )
	{
		m_data->SetString( keyName, UTIL_VarArgs( "%f %f %f", value.x, value.y, value.z ) );
	}

	//--------------------------------------------------------------------------------------------------------
	QAngle GetQAngle( const char *keyName, const QAngle &defaultValue = vec3_angle ) const
	{
		const char *str = GetString( keyName );
		QAngle value( defaultValue );

		sscanf( str, "%f %f %f", &value.x, &value.y, &value.z );
		return value;
	}

	//--------------------------------------------------------------------------------------------------------
	void SetAwardInt( int awardType, int value )
	{
		m_data->SetInt( UTIL_VarArgs( "award_%d", awardType ), value );
	}

	//--------------------------------------------------------------------------------------------------------
	int GetAwardInt( int awardType ) const
	{
		return m_data->GetInt( UTIL_VarArgs( "award_%d", awardType ), 0 );
	}

	//--------------------------------------------------------------------------------------------------------
	void SetZombieClassInt( int classType, const char *keyName, int value )
	{
		m_data->SetInt( UTIL_VarArgs( "%s_%s", ZombieClassName( (ZombieClassType)classType ), keyName ), value );
	}

	//--------------------------------------------------------------------------------------------------------
	int GetZombieClassInt( int classType, const char *keyName, int defaultValue = 0 ) const
	{
		return m_data->GetInt( UTIL_VarArgs( "%s_%s", ZombieClassName( (ZombieClassType)classType ), keyName ), defaultValue );
	}

	//--------------------------------------------------------------------------------------------------------
	void SetZombieClassFloat( int classType, const char *keyName, float value )
	{
		m_data->SetFloat( UTIL_VarArgs( "%s_%s", ZombieClassName( (ZombieClassType)classType ), keyName ), value );
	}

	//--------------------------------------------------------------------------------------------------------
	float GetZombieClassFloat( int classType, const char *keyName, float defaultValue = 0 ) const
	{
		return m_data->GetFloat( UTIL_VarArgs( "%s_%s", ZombieClassName( (ZombieClassType)classType ), keyName ), defaultValue );
	}

	//--------------------------------------------------------------------------------------------------------
	void SetString( const char *keyName, const char *value )
	{
		m_data->SetString( keyName, value );
	}

	//--------------------------------------------------------------------------------------------------------
	const char *GetString( const char *keyName, const char *defaultValue = "" ) const
	{
		return m_data->GetString( keyName, defaultValue );
	}
};

static CUtlVector< PlayerSaveData > g_SavedPlayers;


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * An info_changelevel is pulling us across a checkpoint transition.  Save off relevant data so we can
 * restore living players afterwards.
 */
void CTerrorPlayer::OnBeginChangeLevel( const char *nextMapName )
{
	// Versus mode handles this in the Director, via PrepareVersusPreChangelevel.
	if ( CTerrorGameRules::IsVersusMode() )
		return;

	// Survivor bots get their own OnBeginChangelevel, so IsBot only catches PZ bots so we don't transition them
	if ( !IsBot() )
	{
		CBaseBackpackItem *pBackpackItem = dynamic_cast< CBaseBackpackItem * >( GetActiveWeapon() );
		if ( pBackpackItem )
		{
			if ( pBackpackItem->IsPerformingAction() )
			{
				pBackpackItem->CompleteAction();

				// In case we're holding down IN_ATTACK, drop the kit so we don't try to transition it
				if ( pBackpackItem->IsPerformingAction() )
				{
					Weapon_Drop( pBackpackItem, NULL, NULL );
					UTIL_Remove( pBackpackItem );
				}
			}
		}

		UpdateMissionStats();

		if ( !TheDirector->IsTransitionScenarioRestart() )
		{
			ShowTransitionStats();
		}

		UTIL_LogPrintf( "Saving %s for transition at %f %f %f\n", GetPlayerName(), GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z );
		MEM_ALLOC_CREDIT();
		PlayerSaveData save( this );
		save.SetString( "targetMap", nextMapName );
		g_SavedPlayers.AddToTail( save );
	}

	AddFlag( FL_FROZEN );
}


//-----------------------------------------------------------------------------------------------------------------------------
class SurvivorBotSaveData : public PlayerSaveData
{
public:
	SurvivorBotSaveData( SurvivorBot *survivorBot ) : PlayerSaveData( survivorBot, "survivorbot" )
	{
	}

	SurvivorBotSaveData( KeyValues *saveData ) : PlayerSaveData( saveData )
	{
	}

	void Restore( SurvivorBot *survivorBot )
	{
		PlayerSaveData::Restore( survivorBot );

		// Now explicitly set our name
		engine->SetFakeClientConVarValue( survivorBot->edict(), "name", GetString( "idealName" ) );
	}

private:
};

static CUtlVector< SurvivorBotSaveData > g_SavedSurvivorBots;
static CUtlVector< SurvivorBotSaveData > g_SavedLevelRestartSurvivorBots;
int GetSavedSurvivorBotCount( void )
{
	return g_SavedSurvivorBots.Count();
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void ResetTransitionedSurvivors()
{
	ClearInfoTransitioningPlayers();
	g_SavedPlayers.Purge();
	g_SavedSurvivorBots.Purge();
	g_SavedLevelRestartSurvivorBots.Purge();
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * Recreates survivor bots after a map transition
 */
void RestoreTransitionedSurvivorBots( void )
{
	return Named::RestoreTransitionedSurvivorBots.Invoke( [&]() -> void
	{
	if ( !g_SavedSurvivorBots.Count() )
	{
		return;
	}

	UTIL_LogPrintf( "Preparing to restore %d survivor bots after map transition...\n", g_SavedSurvivorBots.Count() );

	CTeam *survivors = GetGlobalTeam( TEAM_SURVIVOR );

	for ( int i=0; i<g_SavedSurvivorBots.Count(); ++i )
	{
		// If we somehow got too many players, the sb loses.
		if ( survivors->GetNumPlayers() >= NUM_SURVIVOR_CHARACTERS )
			continue;

		if ( TheDirector->NoSurvivorBots() )
			continue;

		SurvivorBotSaveData &data = g_SavedSurvivorBots[i];
		UTIL_LogPrintf( "Attempting to spawn a survivor bot\n" );
		SurvivorCharacterType botCharacter = (SurvivorCharacterType)data.GetInt( "character" );
		SurvivorBot *bot = NextBotCreatePlayerBot< SurvivorBot >( SurvivorCharacterDisplayName( botCharacter ) );
		if (bot)
		{
			if ( !TheDirector->IsTransitionScenarioRestart() )
			{
				TheDirector->OnPlayerTransitioned();
			}

			bot->SetDoingRestore( true );
			// Restore this now so the JoinTeam doesn't create a new report for this bot
			bot->SetPlayerReportID( data.GetInt( "reportid" ) );
			bot->HandleCommand_JoinTeam( TEAM_SURVIVOR, botCharacter );
			data.Restore( bot );
			bot->SetDoingRestore( false );

			if ( TheDirector->IsInTransition() && !bot->IsAlive() )
			{
				// we transitioned in dead, so respawn us.
				bot->CheckpointRespawn( TheTerrorNavMesh()->GetInitialCheckpoint() );
				bot->m_nSkin = data.GetInt( "skin" );
			}

			// CAB: Healing Gnome mutation does a temp health and revive count restore on transitions
			if ( bot->GetTeamNumber() == TEAM_SURVIVOR && TheDirector->GetChallengeMode()->HealingGnome() )
			{
				bot->AddHealthBuffer( 100.f, bot->GetMaxHealth() );
				bot->SetCurrentReviveCount( 0 );
			}

			const Vector &tmpPos = bot->GetAbsOrigin();
			UTIL_LogPrintf( "Survivor bot restored after map transition at %.0f,%.0f,%.0f!\n", tmpPos.x, tmpPos.y, tmpPos.z );
		}	
	}

	// Save off survivor bot data in case we die and restart on the same map
	MEM_ALLOC_CREDIT();
	g_SavedLevelRestartSurvivorBots.RemoveAll();
	for ( int i=0; i<g_SavedSurvivorBots.Count(); ++i )
	{
		g_SavedLevelRestartSurvivorBots.AddToTail( g_SavedSurvivorBots[i] );
	}
	g_SavedSurvivorBots.Purge();
	}, nullptr );
}


//-----------------------------------------------------------------------------------------------------------------------------
void SurvivorBot::OnBeginChangeLevel( const char *nextMapName )
{
	CBaseBackpackItem *pBackpackItem = dynamic_cast< CBaseBackpackItem * >(GetActiveWeapon());
	if ( pBackpackItem )
	{
		if ( pBackpackItem->IsPerformingAction() )
		{
			pBackpackItem->CompleteAction();

			// In case we're holding down IN_ATTACK, drop the kit so we don't try to transition it
			Weapon_Drop( pBackpackItem, NULL, NULL );
			UTIL_Remove( pBackpackItem );
		}
	}

	if ( GetTeamNumber() != TEAM_SURVIVOR )
	{
		return;	// safety - if we get balanced to the other team, don't try to transition us!
	}

	UpdateMissionStats();

	const Vector &pos = GetAbsOrigin();
	UTIL_LogPrintf( "Saving %s for map transition at %.0f,%.0f,%.0f\n", GetClassString(), pos.x, pos.y, pos.z );
	SurvivorBotSaveData save( this );
	save.SetString( "targetMap", nextMapName );
	g_SavedSurvivorBots.AddToTail( save );

	AddFlag( FL_FROZEN );
}


//-----------------------------------------------------------------------------------------------------------------------------
void CTerrorPlayer::Teleport( const Vector *newPosition, const QAngle *newAngles, const Vector *newVelocity )
{
	BaseClass::Teleport( newPosition, newAngles, newVelocity );
}


//-----------------------------------------------------------------------------------------------------------------------------
void TransitionedPlayerCount( int *totalTransitioned, int *alreadyTransitioned, int teamNumber )
{
	if( totalTransitioned )
		*totalTransitioned = 0;
	if( alreadyTransitioned )
		*alreadyTransitioned = 0;

	if ( !TheDirector->IsInTransition() )
	{
		return;
	}

	for ( int i=0; i<g_SavedPlayers.Count(); ++i )
	{
		if ( g_SavedPlayers[i].GetInt( "teamNumber" ) != teamNumber )
			continue;

		if( totalTransitioned )
			++(*totalTransitioned);

		if ( g_SavedPlayers[i].GetInt( "restoreState" ) != RESTORE_CONNECTING )
		{
			if( alreadyTransitioned )
				++(*alreadyTransitioned);
		}
	}
}

//-----------------------------------------------------------------------------------------------------------------------------
void CTerrorPlayer::SetTransitioned( bool isTransitioned )
{
	m_isTransitioned = isTransitioned;
}

//-----------------------------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::IsTransitioned( void ) const
{
	return m_isTransitioned;
}


//-----------------------------------------------------------------------------------------------------------------------------
void CTerrorPlayer::RestoreSpawn( void )
{
	Spawn();
}


//-----------------------------------------------------------------------------------------------------------------------------
bool IsCharacterUsedByTransitioningPlayer( SurvivorCharacterType character )
{
	if ( !TheDirector->IsInTransition() )
	{
		return false;
	}

	for ( int i=0; i<g_SavedPlayers.Count(); ++i )
	{
		if ( i == s_placeholderBotIndex )
			continue;

		if ( g_SavedPlayers[i].GetInt( "restoreState" ) == RESTORE_CONNECTING && IsASurvivorTeam( g_SavedPlayers[i].GetInt( "teamNumber" ) ) )
		{
			if ( character == (SurvivorCharacterType)( g_SavedPlayers[i].GetInt( "character" ) ) )
			{
				return true;
			}
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
void RemoveTransitioningPlayerRecord( int userID )
{
	for ( int i=0; i<g_SavedPlayers.Count(); ++i )
	{
		if ( g_SavedPlayers[i].GetInt( "userID" ) == userID )
		{
			UTIL_LogPrintf( "Marking transitioning player %d (%s) DONE\n", g_SavedPlayers[i].GetInt( "userID" ), g_SavedPlayers[i].GetString( "name" ) );
			g_SavedPlayers[i].SetInt( "restoreState", RESTORE_DONE );
			return;
		}
	}
}


//-----------------------------------------------------------------------------------------------------------------------------
PlayerSaveData * CTerrorPlayer::TransitionRestore( void )
{
	return Named::CTerrorPlayer_TransitionRestore.Invoke( [&]() -> PlayerSaveData *
	{
	if ( !m_isTransitioned )
		return NULL;

	DevMsg( 1, "[TAKEOVER]: Restoring %s(%d) after transition.\n", GetPlayerName(), GetUserID() );

	PlayerSaveData *data = NULL;
	if ( TheDirector->IsMapRestart() )
	{
		// match up by survivor character in case players have switched around
		if ( IsOnASurvivorTeam() )
		{
			SurvivorCharacterType character = GetCharacter();
			for ( int i=0; i<g_SavedPlayers.Count(); ++i )
			{
				if ( g_SavedPlayers[i].GetInt( "teamNumber" ) == GetTeamNumber() )
				{
					SurvivorCharacterType savedCharacter = (SurvivorCharacterType)g_SavedPlayers[i].GetInt( "character" );
					if ( character == savedCharacter )
					{
						data = &g_SavedPlayers[i];
						break;
					}
				}
			}

			if ( data == NULL )
			{
				for ( int i=0; i<g_SavedLevelRestartSurvivorBots.Count(); ++i )
				{
					if ( g_SavedLevelRestartSurvivorBots[i].GetInt( "teamNumber" ) == GetTeamNumber() )
					{
						SurvivorCharacterType savedCharacter = (SurvivorCharacterType)g_SavedLevelRestartSurvivorBots[i].GetInt( "character" );
						if ( character == savedCharacter )
						{
							data = &g_SavedLevelRestartSurvivorBots[i];
							break;
						}
					}
				}
			}
		}
	}
	else
	{
		for ( int i=0; i<g_SavedPlayers.Count(); ++i )
		{
			if ( g_SavedPlayers[i].GetInt( "userID" ) == GetUserID() )
			{
				data = &g_SavedPlayers[i];
				break;
			}
		}
	}

	if ( data )
	{
		DevMsg( 1, "[TAKEOVER]: Found transition data for %s(%d).\n", GetPlayerName(), GetUserID() );

		SetDoingRestore( true );
		// Keep this outside the restore function, or it can get "restored" into the transition placeholder bot. 
		// If that happens, the bot loses his own report id, and that report is forever leaked.
		SetPlayerReportID( data->GetInt( "reportid" ) );
		data->Restore( this );
		SetDoingRestore( false );

		// CAB: Healing Gnome mutation does a temp health and revive count restore on transitions
		if ( GetTeamNumber() == TEAM_SURVIVOR && TheDirector->GetChallengeMode()->HealingGnome() )
		{
			AddHealthBuffer( 100.f, GetMaxHealth() );
			SetCurrentReviveCount( 0 );
		}

		m_isTransitioned = false;
		return data;
	}
	else
	{
		DevMsg( 1, "[TAKEOVER]: Failed to find transition data for %s(%d).\n", GetPlayerName(), GetUserID() );
	}

	m_isTransitioned = false;
	return NULL;
	}, this );
}


//-----------------------------------------------------------------------------------------------------------------------------
/**
 * We just connected to a server that has transitioned across a checkpoint.  Check if we have relevant data
 * to restore.
 */
bool CTerrorPlayer::OnEndChangeLevel( void )
{
	ResetCheckpointStats();

	UTIL_LogPrintf( "OnEndChangelevel %s(%d): %d saved players:\n", GetPlayerName(), GetUserID(), g_SavedPlayers.Count() );
	for ( int i=0; i<g_SavedPlayers.Count(); ++i )
	{
		PlayerSaveData &data = g_SavedPlayers[i];
		UTIL_LogPrintf( "\t%s(%d), state %d\n", data.GetString( "idealName" ), data.GetInt( "userID" ), data.GetInt( "restoreState" ) );

		if ( data.GetInt( "userID" ) == GetUserID() )
		{

			// Sanity check
			if ( data.GetInt( "restoreState" ) != RESTORE_CONNECTING )
			{
				// This can happen if someone transitions from level A to B, and then a manual changelevel to C happens.
				UTIL_LogPrintf( "Skipping saved player %s(%d) - restore was already done\n", data.GetString( "idealName" ), data.GetInt( "userID" ) );
				continue;
			}

			const char *targetMap = data.GetString( "targetMap" );
			if ( !FStrEq( targetMap, STRING( gpGlobals->mapname ) ) )
			{
				// This can happen if someone is transitioning from level A to B, and a manual changelevel to C happens before he's loaded into B.
				UTIL_LogPrintf( "Skipping saved player %s(%d) - we're on %s and it's only valid for %s\n",
					data.GetString( "idealName" ), data.GetInt( "userID" ),
					STRING( gpGlobals->mapname ), targetMap );
				continue;
			}

			// Found us!  Restore us to our former glory!
			g_SavedPlayers[i].SetInt( "restoreState", RESTORE_SPAWNING );

			g_SavedPlayers[i].SetInt( "userID", GetUserID() );	// fix up userID in solo games

			m_isTransitioned = true;

			InitialSpawn();

			TheDirector->OnPlayerTransitioned();

			PlayerSaveData *save = TransitionRestore();

			if ( GetTeamNumber() == TEAM_SURVIVOR )
			{
				if ( TheDirector->IsInTransition() )
				{
					// If we took over a bot, maintain that bot's life state
					bool bTookOverBot = save && save->GetBool( "tookOverBot" );
					if ( !IsAlive() && !bTookOverBot )
					{
						// we transitioned in dead, so respawn us.
						CheckpointRespawn( TheTerrorNavMesh()->GetInitialCheckpoint() );
						if ( save )
						{
							m_nSkin = save->GetInt( "skin" );
						}
					}
				}
				else if ( !TheDirector->IsInTransition() )
				{
					// TODO: we transitioned in as a survivor after the fact.  Switch us to something else if the survivor team is full.
				}

				TheDirector->OnSurvivorAdded( this ); // adjust difficulty based on how many survivors there are now
			}

			return true;
		}
	}

	return false;
}


//-----------------------------------------------------------------------------------------------------------------------------
class ForceTakeover
{
public:
	ForceTakeover( void )
	{
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( !player->IsBot() )
		{
			player->SetDoingRestore( true );
			player->TakeOverBot();
			player->SetDoingRestore( false );
		}
		return true;
	}
};


//-----------------------------------------------------------------------------------------------------------------------------
class FinishBackpackItems
{
public:
	FinishBackpackItems( void )
	{
	}

	bool operator()( CTerrorPlayer *player )
	{
		CBaseBackpackItem *pBackpackItem = dynamic_cast< CBaseBackpackItem * >(player->GetActiveWeapon());
		if ( pBackpackItem )
		{
			if ( pBackpackItem->IsPerformingAction() )
			{
				pBackpackItem->CompleteAction();
			}
		}

		return true;
	}
};


//-----------------------------------------------------------------------------------------------------------------------------
class PrepareChangelevel
{
	const char *m_nextMapName;

public:
	PrepareChangelevel( const char *nextMapName )
	{
		m_nextMapName = nextMapName;
	}

	bool operator()( CTerrorPlayer *player )
	{
		player->OnBeginChangeLevel( m_nextMapName );
		return true;
	}
};

//-----------------------------------------------------------------------------------------------------------------------------
class NoteIdlePlayers
{
public:
	NoteIdlePlayers( void )
	{
	}

	bool operator()( CTerrorPlayer *player )
	{
		player->NoteIdleState();
		return true;
	}
};


//-----------------------------------------------------------------------------------------------------------------------------
void CTerrorGameRules::OnBeginChangeLevel( const char *nextMapName )
{
	MDLCACHE_CRITICAL_SECTION();

	Commentary_AbortCurrentNode(); //abort any playing node. Looks/sounds better to kill it now than cut off on actual level change

	// build a list of players that need to be transitioned
	UTIL_LogPrintf( "Preparing player entities for changelevel\n" );
	PurgeTransitionRecords();

	NoteIdlePlayers noteIdle;
	ForEachTerrorPlayer( noteIdle, true );

	ForceTakeover takeover;
	ForEachTerrorPlayer( takeover );

	// Finish healing for all survivors before saving any, so Heal Other on a lower entindex() doesn't eat the kit without saving the health bonus
	FinishBackpackItems healFinish;
	ForEachSurvivor( healFinish );

	PrepareChangelevel save( nextMapName );
	ForEachTerrorPlayer( save );

	TheNextBots().OnBeginChangeLevel();
	TheDirector->OnBeginChangeLevel();
}


//-----------------------------------------------------------------------------------------------------------------------------
void CTerrorGameRules::PurgeTransitionRecords( void )
{
	g_SavedPlayers.Purge();
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND( kick_transitioning, "Kick a transitioning player by userID" )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	if ( args.ArgC() == 2 )
	{
		int i;
		int userID = atoi( args[1] );
		for ( i=0; i<g_SavedPlayers.Count(); ++i )
		{
			PlayerSaveData &data = g_SavedPlayers[i];
			if ( data.GetInt( "userID" ) == userID )
			{
				g_SavedPlayers.Remove( i );
				break;
			}
		}

		for ( i=0; i<g_TransitioningPlayers.Count(); ++i )
		{
			CTransitioningPlayer *player = g_TransitioningPlayers[i];
			if ( player->GetUserID() == userID )
			{
				UTIL_Remove( player );
				break;
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void ClearInfoTransitioningPlayers( void )
{
	g_TransitioningPlayers.RemoveAll();
}


//--------------------------------------------------------------------------------------------------------
void CreateInfoTransitioningPlayers( void )
{
	g_TransitioningPlayers.RemoveAll();

	for ( int i=0; i<g_SavedPlayers.Count(); ++i )
	{
		PlayerSaveData &data = g_SavedPlayers[i];
		if ( data.GetInt( "restoreState" ) != RESTORE_CONNECTING )
		{
			// This can happen if someone transitions from level A to B, and then a manual changelevel to C happens.
			UTIL_LogPrintf( "Skipping saved player %s(%d) - restore was already done\n", data.GetString( "idealName" ), data.GetInt( "userID" ) );
			continue;
		}

		const char *targetMap = data.GetString( "targetMap" );
		if ( !FStrEq( targetMap, STRING( gpGlobals->mapname ) ) )
		{
			// This can happen if someone is transitioning from level A to B, and a manual changelevel to C happens before he's loaded into B.
			UTIL_LogPrintf( "Skipping saved player %s(%d) - we're on %s and it's only valid for %s\n",
				data.GetString( "idealName" ), data.GetInt( "userID" ),
				STRING( gpGlobals->mapname ), targetMap );
			continue;
		}

		SurvivorCharacterType character = INVALID_SURVIVOR_CHARACTER;
		if ( data.GetInt( "teamNumber" ) == TEAM_SURVIVOR )
		{
			character = (SurvivorCharacterType)data.GetInt( "character" );

			if ( SurvivorBotTransition.GetBool() && !TheDirector->NoSurvivorBots() )
			{
				s_placeholderBotIndex = i;
				SurvivorBot *bot = NextBotCreatePlayerBot< SurvivorBot >( SurvivorCharacterDisplayName( character ) );
				if ( bot )
				{
					UTIL_LogPrintf( "CREATING BOT %s FOR %s(%d)\n", SurvivorCharacterDisplayName( character ), data.GetString( "idealName" ), data.GetInt( "userID" ) );
					DevMsg( 1, "[TAKEOVER]: Creating placeholder bot %s for %s(%d)\n", SurvivorCharacterDisplayName( character ), data.GetString( "idealName" ), data.GetInt( "userID" ) );
					bot->HandleCommand_JoinTeam( TEAM_SURVIVOR, character, true );
					TheDirector->OnPlayerTransitioned();

					char idealName[MAX_PLAYER_NAME_LENGTH];
					V_strncpy( idealName, data.GetString( "idealName" ), sizeof( idealName ) );
					data.SetString( "idealName", SurvivorCharacterDisplayName( character ) );
					data.SetBool( "sb_transition", true );
					data.Restore( bot );
					data.SetString( "idealName", idealName );

					if ( TheDirector->IsInTransition() && !bot->IsAlive() )
					{
						// we transitioned in dead, so respawn us.
						bot->CheckpointRespawn( TheTerrorNavMesh()->GetInitialCheckpoint() );
						bot->m_nSkin = data.GetInt( "skin" );
					}

					bot->SetHumanSpectatorByUserID( data.GetInt( "userID" ), idealName );
					s_placeholderBotIndex = -1;
					continue;
				}

				s_placeholderBotIndex = -1;
			}
		}

		CTransitioningPlayer *info = (CTransitioningPlayer *)CBaseEntity::Create( "info_transitioning_player", vec3_origin, vec3_angle );

		int teamNumber = data.GetInt( "teamNumber" );
		bool isAlive = data.GetInt( "state" ) == STATE_ACTIVE;
		int health = data.GetInt( "health" );
		if ( teamNumber == TEAM_SURVIVOR && !isAlive )
		{
			isAlive = true;
			if ( TheDirector->IsTransitionScenarioRestart() )
			{
				health = 100;
			}
			else
			{
				health = 50;
			}
		}

		info->Init(
			data.GetString( "idealName" ),
			(teamNumber == TEAM_SURVIVOR)?data.GetInt( "score" ):0,
			data.GetInt( "deaths" ),
			data.GetInt( "userID" ),
			data.GetInt( "teamNumber" ),
			health,
			data.GetFloat( "healthBuffer" ),
			isAlive,
			data.GetBool( "fumes" ),
			data.GetBool( "incapacitated" ),
			false,	// IsIT wears off during the transition... :)
			character );

		Vector mapDelta = GetTransitionedLandmarkOffset();
		Vector clearPos = data.GetVector( "pos" ) + mapDelta;
		QAngle absAngles( data.GetQAngle( "angles" ) );
		HackRotateAroundLandmark( clearPos, absAngles );
		if ( data.GetInt( "state" ) != STATE_ACTIVE )
		{
			const Checkpoint *checkpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
			if ( checkpoint )
			{
				checkpoint->GetSpawnPosition( &clearPos, &absAngles );
				data.SetQAngle( "angles", absAngles );
			}
			else
			{
				clearPos = GetSafeSpawnPos( NULL, vec3_origin, false, data.GetInt( "teamNumber" ), &absAngles );
			}
		}
		else
		{
			clearPos = GetSafeSpawnPos( NULL, clearPos, false, data.GetInt( "teamNumber" ), &absAngles );
		}

		data.SetVector( "pos", clearPos );
		data.SetBool( "positionFixedUp", true );

		Vector renderPos = DropToGround( NULL, clearPos, VEC_HULL_MIN, VEC_HULL_MAX );
		info->SetAbsOrigin( renderPos );
		info->SetAbsAngles( absAngles );

		CSWeaponID primaryWeaponID = WEAPON_NONE;
		CSWeaponID secondaryWeaponID = WEAPON_PISTOL;

		bool hasMolotov = false;
		bool hasGrenade = false;
		bool hasFirstAidKit = false;
		bool hasPainPills = false;

		for ( KeyValues *pData = data.m_data->GetFirstSubKey() ; pData != NULL ; pData = pData->GetNextKey() )
		{
			if ( !Q_strcmp( pData->GetName(), "weapon" ) )
			{
				CSWeaponID iWeaponID = (CSWeaponID)pData->GetInt( "weaponID", WEAPON_NONE );

				if ( iWeaponID == WEAPON_MOLOTOV )
				{
					hasMolotov = true;
				}
				else if ( iWeaponID == WEAPON_PIPE_BOMB )
				{
					hasGrenade = true;
				}
				else if ( iWeaponID == WEAPON_FIRST_AID_KIT )
				{
					hasFirstAidKit = true;
				}
				else if ( iWeaponID == WEAPON_PAIN_PILLS )
				{
					hasPainPills = true;
				}
				else
				{
					int iWeaponSlot = pData->GetInt( "weaponSlot", -1 );

					switch( iWeaponSlot )
					{
					case WEAPON_SLOT_PRIMARY:
						primaryWeaponID = iWeaponID;
						break;

					case WEAPON_SLOT_SECONDARY:
						secondaryWeaponID = iWeaponID;
						break;
					}
				}
			}
		}

		info->InitItems( primaryWeaponID, secondaryWeaponID, hasMolotov, hasGrenade, hasFirstAidKit, hasPainPills );
	}
}


//--------------------------------------------------------------------------------------------------------
void RecreateTransitionedPlayers( KeyValues *saveData )
{
	g_SavedPlayers.Purge();
	g_SavedSurvivorBots.Purge();

	KeyValues *playerKey = saveData->GetFirstSubKey();
	while ( playerKey )
	{
		if ( FStrEq( "player", playerKey->GetName() ) )
		{
			PlayerSaveData save( playerKey );
			g_SavedPlayers.AddToTail( save );
		}
		else if ( FStrEq( "survivorbot", playerKey->GetName() ) )
		{
			SurvivorBotSaveData save( playerKey );
			g_SavedSurvivorBots.AddToTail( save );
		}

		playerKey = playerKey->GetNextKey();
	}
}


//--------------------------------------------------------------------------------------------------------
