//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: Used by the engine.dll to call back into the client.dll so that any
//			game specific info related to submitting a bug can be added (entity info under crosshair, etc)
//
// $NoKeywords: $
//===========================================================================//
#include "cbase.h"

#include "playercollector.h"
#include "c_l4d_gamestats.h"
#include "../shared/activitylist.h"
#include "../shared/animation.h"
#include "../shared/terror/terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static void GetClientBugReportInfo( char *buf, int buflen )
{
	CUtlBuffer bugInfo( 0, buflen, CUtlBuffer::TEXT_BUFFER );

	static ConVarRef r_mp_gamemode( "mp_gamemode" );
	bugInfo.Printf( "\n********** Game Mode: %s **********\n", r_mp_gamemode.GetString() );

	PlayerCollector players( TEAM_ANY, PlayerCollector::ALIVE, NUM_ZOMBIE_CLASSES, PlayerCollector::HUMAN | PlayerCollector::BOT );

	ForEachTerrorPlayer( players );

	bugInfo.Printf( "\n-------------- Alive Player Positions --------------\n" );
	for ( int i=0; i < players.m_playerVector.Count(); ++i )
	{

		CTerrorPlayer *pPlayer = players.m_playerVector[i];
		if ( pPlayer )
		{
			Vector vecPos = pPlayer->GetAbsOrigin();
			bugInfo.Printf( "%s\tsetpos %4.2f %4.2f %4.2f\n", pPlayer->GetCharacterDisplayName(), vecPos.x, vecPos.y, vecPos.z );
		}
	}

	bugInfo.Printf( "\n-------------- Dead Player Positions --------------\n" );
	bugInfo.Printf( "%s\n", (char *)C_CL4D_GameStats.m_DeathDataForBugs.Base() );

	//Need to output all the current animations data for all CTerrorPlayer's
	for ( int i=0; i < players.m_playerVector.Count(); ++i )
	{
		CTerrorPlayer *pPlayer = players.m_playerVector[i];
		if ( pPlayer )
		{
			CTerrorPlayerAnimState *animState = pPlayer->GetPlayerAnimState();
			CStudioHdr *pStudioHdr = pPlayer->GetModelPtr();

			if ( pStudioHdr != NULL && animState != NULL )
			{
				int entindex = pPlayer->entindex();

				Vector vVelocity = pPlayer->GetAbsVelocity();

				bugInfo.Printf( "\n\n-------------- %s (%d): frame %d --------------", pPlayer->GetCharacterDisplayName(), entindex, gpGlobals->framecount );
				bugInfo.Printf( "\n%s (%2.2f) %2.2f", ActivityList_NameForIndex( animState->GetMainActivity() ), pPlayer->GetCycle(), pPlayer->m_fServerAnimStartTime.Get() );
				bugInfo.Printf( "\n%s (%d)", GetSequenceName( pStudioHdr, pPlayer->GetSequence() ), pPlayer->GetSequence() );
				bugInfo.Printf( "\nLoc: %2.2f %2.2f %2.2f", pPlayer->GetAbsOrigin().x,  pPlayer->GetAbsOrigin().y, pPlayer->GetAbsOrigin().z );
				bugInfo.Printf( "\nRot: %2.2f %2.2f %2.2f", pPlayer->GetAbsAngles()[ROLL], pPlayer->GetAbsAngles()[PITCH], pPlayer->GetAbsAngles()[YAW] );
				bugInfo.Printf( "\nSpeed: %2.2f (%2.2f max)", vVelocity.Length2D(), animState->GetCurrentMaxGroundSpeed() );
				bugInfo.Printf( "\nEyeYaw: %2.2f, FeetYaw: %2.2f\n", animState->GetEyeYaw(), animState->GetFeetYaw() );

				const MultiPlayerPoseData_t *pPoseParameterData = animState->GetPoseParameterData();
				if ( pPoseParameterData )
				{
					bugInfo.Printf( "\n--- PoseParams ---" );
					bugInfo.Printf( "\nMove: %2.2f %2.2f", pPlayer->GetPoseParameter( pPoseParameterData->m_iMoveX ), pPlayer->GetPoseParameter( pPoseParameterData->m_iMoveY ) );
					bugInfo.Printf( "\nYaw: %2.2f %2.2f", pPlayer->GetPoseParameter( pPoseParameterData->m_iHeadAimYaw), pPlayer->GetPoseParameter( pPoseParameterData->m_iBodyAimYaw ) );
					bugInfo.Printf( "\nPitch: %2.2f %2.2f", pPlayer->GetPoseParameter( pPoseParameterData->m_iHeadAimPitch), pPlayer->GetPoseParameter( pPoseParameterData->m_iBodyAimPitch ) );
					bugInfo.Printf( "\nDismount: %2.2f", pPlayer->GetPoseParameter( pPoseParameterData->m_iDismount ) );
					bugInfo.Printf( "\nTongleAngle: %2.2f, H/V Velocities: %2.2f %2.2f\n", pPlayer->GetPoseParameter( pPoseParameterData->m_iTongueAngle ), pPlayer->GetPoseParameter( pPoseParameterData->m_iHorizVel ), pPlayer->GetPoseParameter( pPoseParameterData->m_iVertVel ) );
				}
				else
				{
					bugInfo.Printf( "\n\n--- NULL POSE PARAMETER!!! ---\n" );
				}
			}
		}
	}

	Q_snprintf( buf, buflen, "%s\n\n\n", (char *)bugInfo.Base() );

}
