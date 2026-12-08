//========= Copyright © 1996-2007, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "cbase.h"

#include "terrorplayer.h"
#include "playerspawn.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
static void FinishClientPutInServer( CTerrorPlayer *pPlayer )
{
	// See if this player came across a transition
	bool continuingPlayer = false;
	if ( TheDirector->IsTransitioned() )
	{
		continuingPlayer = ToTerrorPlayer( pPlayer )->OnEndChangeLevel();
	}

	if ( !continuingPlayer )
	{
		pPlayer->InitialSpawn();

		// When the player first joins the server, they go spectate until the director moves them
		pPlayer->m_takedamage = DAMAGE_NO;
		pPlayer->pl.deadflag = true;
		pPlayer->m_lifeState = LIFE_DEAD;
		pPlayer->AddEffects( EF_NODRAW );
		pPlayer->ChangeTeam( TEAM_UNASSIGNED );
		pPlayer->SetThink( NULL );

		QAngle eyeAngles( vec3_angle );
		Vector eyePos( vec3_origin );

		CBaseEntity *target = NULL;
		if ( gpGlobals->eLoadType == MapLoad_Background )
		{
			static CGameString pointViewcontrolStr( "point_viewcontrol" );
			target = gEntList.FindEntityByClassnameFast( NULL, pointViewcontrolStr );
		}

		if ( target )
		{
			eyePos = target->GetAbsOrigin();
			eyeAngles = target->GetAbsAngles();
		} 
		else
		{
			GetPlayerSpawnPosition( INVALID_SURVIVOR_CHARACTER, &eyePos, &eyeAngles );
		}

		pPlayer->Teleport( &eyePos, &eyeAngles, &vec3_origin );
		pPlayer->SetMoveType( MOVETYPE_NONE );
	}

	pPlayer->m_iNumSpawns = 0;

	// Clear out our view entity in case we were looking through a camera on the previous level.
	// The engine holds on to this data via edicts, so looking through another ent's eyes will
	// end up looking through a completely different ent after the changelevel.
	pPlayer->SetViewEntity( NULL );

	if ( !TheDirector->IsTransitioned() )
	{
		UTIL_LogPrintf( "FinishClientPutInServer %s(%d): looking for bots to take over\n", pPlayer->GetPlayerName(), pPlayer->GetUserID() );

		bool bRet = pPlayer->TakeOverBot( true );

		// If we are joining while the credits are rolling just show the campaign's logo.
		if ( bRet == false && TheDirector->IsPlayingOuttroStatsCrawl() && CTerrorGameRules::IsGenericCooperativeMode() )
		{
			CSingleUserRecipientFilter playerfilter( pPlayer );

			UserMessageBegin( playerfilter, "JoinLateMsg" );
			MessageEnd();
		}
	}

	char sName[128];
	V_strncpy( sName, pPlayer->GetPlayerName(), sizeof( sName ) );

	// Bots don't have GetPlayerName set up yet, so just key off their name convar.
	if ( sName[0] == 0 )
	{
		const char *name = engine->GetClientConVarValue( pPlayer->entindex(), "name" );
		V_strncpy( sName, name, sizeof( sName ) );
	}

	// First parse the name and remove any %'s
	for ( char *pApersand = sName; pApersand != NULL && *pApersand != 0; pApersand++ )
	{
		// Replace it with a space
		if ( *pApersand == '%' )
				*pApersand = ' ';
	}

	// don't notify of generic-named bots joining the server
	if ( !pPlayer->IsNetClient() && ( V_stristr( sName, "Zombie" ) || V_stristr( sName, "Survivor" ) ) )
	{
		return;
	}

	if ( developer.GetInt() > 1 || pPlayer->IsNetClient() )
	{
		// notify other clients of player joining the game
		UTIL_ClientPrintAll( HUD_PRINTNOTIFY, "#Game_connected", sName[0] != 0 ? sName : "<unconnected>" );
	}
}


//--------------------------------------------------------------------------------------------------------
// called when each player connects (before he loads the map)
void ClientPutInServer( edict_t *pEdict, const char *playername )
{
	// Detect if this player is active already (splitscreen 2nd player can get two ClientPutInServer calls).
	// If so, bail so we don't have a duplicate CTerrorPlayer floating around not tied to an edict_t, but
	// still on the survivor team, which would leave us with 3 real survivors.
	CTerrorPlayer *pPlayer = ToTerrorPlayer( CBaseEntity::Instance( pEdict ) );
	if ( pPlayer )
	{
		Warning( "Second ClientPutInServer for %s\n", playername );
		pPlayer->SetPlayerName( playername );
		return;
	}

	// Allocate a CTerrorPlayer for pEdict, and call spawn
	pPlayer = CTerrorPlayer::CreatePlayer( "player", pEdict );

	pPlayer->SetPlayerName( playername );
}


//--------------------------------------------------------------------------------------------------------
// called when each player finishes loading the map and is ready to play
void ClientActive( edict_t *pEdict, bool bLoadGame )
{
	// Can't load games in L4D!
	Assert( !bLoadGame );

	CTerrorPlayer *pPlayer = ToTerrorPlayer( CBaseEntity::Instance( pEdict ) );

	// Detect if this player is active already (splitscreen 2nd player can get two ClientActive calls).
	// If so, bail so we don't slam this player to TEAM_UNASSIGNED and do the auto-team assignment again,
	// which would leave us with 3 survivors.
	if ( pPlayer->GetTeamNumber() != TEAM_UNASSIGNED )
	{
		Warning( "Second ClientActive on %s\n", pPlayer->GetPlayerName() );
		return;
	}

	if ( TheDirector->IsTransitioned() )
	{
		const char *playername = engine->GetClientConVarValue( ENTINDEX( pEdict ), "name" );

		char trimmedName[MAX_PLAYER_NAME_LENGTH];
		Q_strncpy( trimmedName, playername, sizeof( trimmedName ) );
		pPlayer->PlayerData()->netname = AllocPooledString( trimmedName );
	}

	FinishClientPutInServer( pPlayer );
}


//--------------------------------------------------------------------------------------------------------
// Returns the descriptive name of this .dll.  E.g., Half-Life, or Team Fortress 2
const char *GetGameDescription( void )
{
	static char szDescription[128]="";
#ifdef _DEMO
	Q_snprintf( szDescription, ARRAYSIZE( szDescription ), "Left 4 Dead 2 Demo" );
#else
	Q_snprintf( szDescription, ARRAYSIZE( szDescription ), "Left 4 Dead 2" );
#endif
	return szDescription;
}


//--------------------------------------------------------------------------------------------------------
// Precache game-specific models & sounds
void ClientGamePrecache( void )
{
	// Materials used by the client effects
	CBaseEntity::PrecacheModel( "sprites/white.vmt" );

	// Legacy temp ents sounds
	CBaseEntity::PrecacheScriptSound( "Bounce.PistolShell" );
	CBaseEntity::PrecacheScriptSound( "Bounce.RifleShell" );
	CBaseEntity::PrecacheScriptSound( "Bounce.ShotgunShell" );

	// DSP presets - don't want people avoiding the deafening + ear ring
	engine->ForceExactFile( "scripts/dsp_presets.txt" );

	// Game Instructor lessons - don't want people making simple scripted wall hacks
	engine->ForceExactFile( "scripts/instructor_lessons.txt" );
}


//-----------------------------------------------------------------------------
// REMOVE ME - WE ONLY CALL Spawn()
void respawn( CBaseEntity *pEdict, bool fCopyCorpse )
{
	if ( fCopyCorpse )
	{// make a copy of the dead body for appearances sake
		dynamic_cast< CBasePlayer* >( pEdict )->CreateCorpse();
	}

	// respawn player
	if ( TheDirector->IsTransitioned() )
	{
		ToTerrorPlayer(pEdict)->RestoreSpawn();
	}
	else
	{
		pEdict->Spawn();
	}
}


//--------------------------------------------------------------------------------------------------------
void GameStartFrame( void )
{
	// L4D has nothing to do here
}


//--------------------------------------------------------------------------------------------------------
// instantiate the proper game rules object
void InstallGameRules()
{
	CreateGameRulesObject( "CTerrorGameRules" );
}


//--------------------------------------------------------------------------------------------------------
