// PlayerRespawn.h
// Handle Player respawn logic
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "triggers.h"
#include "player.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "cs_gamerules.h"
#include "cs_player.h"
#include "utlpriorityqueue.h"
#include "team.h"

#include "itemweaponspawn.h"
#include "terror/zombiemanager.h"
#include "terrorfunctorutils.h"
#include "checkpoint.h"
#include "playerspawn.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
/**
 * Teleport all live Survivors to the given checkpoint
 */
class WarpSurvivorsToCheckpoint
{
public:
	WarpSurvivorsToCheckpoint( const Checkpoint *checkpoint )
	{
		m_checkpoint = checkpoint;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if (player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR)
		{
			QAngle angles( vec3_angle );
			Vector spot( vec3_origin );
			m_checkpoint->GetSpawnPosition( &spot, &angles );
			player->Teleport( &spot, &angles, &vec3_origin );
			if ( player->IsIncapacitated() )
			{
				player->OnRevived();
			}
		}
		return true;
	}

	const Checkpoint *m_checkpoint;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Teleport all live Survivors to the area
 */
class WarpSurvivorsToArea
{
public:
	WarpSurvivorsToArea( CNavArea *area )
	{
		m_area = area;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			Vector pos = m_area->GetCenter();
			pos.z += 18.0f;
			Vector dest = pos;
			EntityPlacementTest( player, pos, dest, true );
			player->Teleport( &dest, &vec3_angle, &vec3_origin );
			if ( player->IsIncapacitated() )
			{
				player->OnRevived();
			}
		}
		return true;
	}

	CNavArea *m_area;
};


//--------------------------------------------------------------------------------------------------------
/**
 * Warp all Survivors to the finale radio
 */
void WarpToFinale( void )
{
	CNavArea *area = TheTerrorNavMesh()->GetGoalArea();
	if ( area && !TheTerrorNavMesh()->GetLastCheckpoint() )
	{
		WarpSurvivorsToArea warp( area );
		ForEachTerrorPlayer( warp );
		return;
	}
	DevMsg( "No finale radio could be found.\n" );
}
static ConCommand CmdWarpToFinale( "warp_all_survivors_to_finale", WarpToFinale, "Warp all Survivors to the finale radio", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
/**
 * Warp all Survivors to the battlefield
 */
void WarpToBattlefield( void )
{
	for ( int i=0; i<TheNavAreas.Count(); ++i )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[i];
		if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_BATTLEFIELD ) )
		{
			WarpSurvivorsToArea warp( area );
			ForEachTerrorPlayer( warp );
			return;
		}
	}

	DevMsg( "No battlefield could be found.\n" );
}
static ConCommand CmdWarpToBattlefield( "warp_all_survivors_to_battlefield", WarpToBattlefield, "Warp all Survivors to the battlefield", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
/**
 * Warp all Survivors to the last checkpoint
 */
void WarpToCheckpoint( void )
{
	// find farthest along checkpoint
	const Checkpoint *exitCheckpoint = TheTerrorNavMesh()->GetLastCheckpoint();
	if ( !exitCheckpoint )
	{
		DevMsg( "No exit checkpoint could be found.\n" );
		return;
	}

	// relocate all live Survivors here
	WarpSurvivorsToCheckpoint warp( exitCheckpoint );
	ForEachTerrorPlayer( warp );
}
static ConCommand CmdWarpToCheckpoint( "warp_all_survivors_to_checkpoint", WarpToCheckpoint, "Warp all Survivors to the exit checkpoint", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( warp_all_survivors_here, "Warp all survivors to the player's cursor", FCVAR_CHEAT )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	CBasePlayer *commandIssuer = UTIL_GetCommandClient();
	if( commandIssuer == NULL )
	{
		return;
	}

	trace_t tr;
	Vector forward;
	commandIssuer->EyeVectors( &forward );
	UTIL_TraceLine(commandIssuer->EyePosition(),
		commandIssuer->EyePosition() + forward * 10000,
		MASK_SURVIVORSOLID, commandIssuer, COLLISION_GROUP_NONE, &tr );
	if ( tr.fraction != 1.0 )
	{
		CNavArea *area = TheNavMesh->GetNearestNavArea( tr.endpos );
		if ( area )
		{
			WarpSurvivorsToArea warp( area );
			ForEachTerrorPlayer( warp );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CC_WarpFarSurvivorHere( const CCommand &args )
{
	CTerrorPlayer *me = ToTerrorPlayer( UTIL_GetCommandClient() ); 
	if ( me == NULL )
	{
		return;
	}

	CTerrorPlayer *farSurvivor = NULL;
	float farRange = 0.0f;

	CTeam *survivors = GetGlobalTeam( TEAM_SURVIVOR );
	for ( int i=0; i<survivors->GetNumPlayers(); ++i )
	{
		CTerrorPlayer *player = ToTerrorPlayer( survivors->GetPlayer( i ) );
		if ( player != me && player->IsAlive() )
		{
			float range = ( me->GetAbsOrigin() - player->GetAbsOrigin() ).Length();
			if ( range > farRange )
			{
				farSurvivor = player;
				farRange = range;
			}
		}
	}

	if ( farSurvivor )
	{
		Vector forward;
		me->EyeVectors( &forward );

		trace_t result;
		UTIL_TraceLine( me->EyePosition(), me->EyePosition() + 999999.9f * forward, MASK_L4D_VISION, me, COLLISION_GROUP_NONE, &result );
		if ( result.DidHit() )
		{
			Vector spot = result.endpos + Vector( 0, 0, 10.0f );
			farSurvivor->Teleport( &spot, &vec3_angle, &vec3_origin );

			INextBot *bot = dynamic_cast< INextBot * >( farSurvivor );
			if ( bot )
			{
				bot->Reset();
			}

			if ( farSurvivor->IsIncapacitated() )
			{
				farSurvivor->OnRevived();
			}
		}
	}
}
static ConCommand WarpFarSurvivorHere( "warp_far_survivor_here", CC_WarpFarSurvivorHere, "Teleport the farthest away Survivor to your cursor position", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( warp_to_start_area, "Warp yourself to a survivor spawn area", FCVAR_CHEAT )
{
	CTerrorPlayer *me = ToTerrorPlayer( UTIL_GetCommandClient() ); 
	if ( me == NULL )
	{
		return;
	}

	Vector startSpot;
	QAngle startAngles;
	TerrorNavArea *startArea;
	if ( !GetPlayerSpawnPosition( me->GetCharacter(), &startSpot, &startAngles, &startArea ) || startArea == NULL )
	{
		Warning( "warp_to_start_area: ERROR - Cannot determine start area\n" );
		return;
	}

	me->Teleport( &startSpot, &startAngles, NULL );
	DevMsg( "Start area is %d\n", startArea->GetID() );
}


//--------------------------------------------------------------------------------------------------------
