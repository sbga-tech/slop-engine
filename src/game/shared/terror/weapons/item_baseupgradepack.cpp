//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: backpack item, ammo pack
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "in_buttons.h"
#include "weapons/item_baseupgradepack.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "tier0/vprof.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"

#if defined( CLIENT_DLL )
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#include "director.h"
#include "terrorfunctorutils.h"
#include "ai_criteria.h"
#include "ai_speechqueue.h"
#include "ammodef.h"
#endif // CLIENT_DLL

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar upgrade_pack_use_duration( "upgrade_pack_use_duration", "1.9", FCVAR_CHEAT | FCVAR_REPLICATED );

IMPLEMENT_NETWORKCLASS_ALIASED( ItemBaseUpgradePack, DT_ItemBaseUpgradePack )

BEGIN_NETWORK_TABLE( CItemBaseUpgradePack, DT_ItemBaseUpgradePack )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CItemBaseUpgradePack )
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CItemBaseUpgradePack )
END_DATADESC()
#endif

acttable_t CItemBaseUpgradePack::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_FIRSTAIDKIT,			false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_FIRSTAIDKIT,		false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_FIRSTAIDKIT,		false },
	{ ACT_WALK,								ACT_WALK_FIRSTAIDKIT,			false },
	{ ACT_RUN,								ACT_RUN_FIRSTAIDKIT,			false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_FIRSTAIDKIT,	false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_FIRSTAIDKIT,	false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_FIRSTAIDKIT,	false },
	{ ACT_IDLE_CALM,						ACT_IDLE_FIRSTAIDKIT,			false },
	{ ACT_WALK_CALM,						ACT_WALK_FIRSTAIDKIT,			false },
	{ ACT_RUN_CALM,							ACT_RUN_FIRSTAIDKIT,			false },
	{ ACT_JUMP,								ACT_JUMP_ITEM,					false },
};

IMPLEMENT_ACTTABLE( CItemBaseUpgradePack );


void CItemBaseUpgradePack::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( "Player.AmmoPackUse" );
}

//--------------------------------------------------------------------------------------------------
CBaseEntity *CItemBaseUpgradePack::GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType )
{
	if ( actionType == PERFORM_ACTION_ON_SELF )
	{
		return pOwner;
	}

	return NULL;
}

//--------------------------------------------------------------------------------------------------
void CItemBaseUpgradePack::OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration )
{
#ifndef CLIENT_DLL

	player->EmitSound( "Player.AmmoPackUse" );

	// tell others we're deploying something
	player->SpeakIfAllowed( "PlayerDeployingUpgradeAmmo", SPEECH_PRIORITY_NORMAL );

	// emit event	
	IGameEvent *event = gameeventmanager->CreateEvent( "upgrade_pack_begin" );
	if( event )
	{
		event->SetInt( "userid", player->GetUserID() );
		gameeventmanager->FireEvent( event );
	}

#endif
}

#ifndef CLIENT_DLL

ConVar upgradepack_forward_dist( "upgradepack_forward_dist", "30", FCVAR_CHEAT );
ConVar upgradepack_max_drop_dist( "upgradepack_max_drop_dist", "30", FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------
void CItemBaseUpgradePack::OnActionComplete( CTerrorPlayer *player, CBaseEntity *target )
{
	// spawn our upgrade entity
	const char *pszSpawnItemClassname = GetEntityClassnameToCreate();
	if ( pszSpawnItemClassname && *pszSpawnItemClassname )
	{
		CBaseEntity *pNewEntity = CreateEntityByName( pszSpawnItemClassname );

		if( !pNewEntity )
		{
			Msg("Failed to spawn item by class %s\n", pszSpawnItemClassname );
			UTIL_Remove( this );
			return;
		}

		Vector vecOrigin = player->GetAbsOrigin();
		QAngle vecAngles = player->GetAbsAngles();

		pNewEntity->SetAbsAngles( vecAngles );	
		pNewEntity->SetAbsOrigin( vecOrigin );

		DispatchSpawn( pNewEntity );

		// Try to move some number of units in front of the player
		Vector forward;
		AngleVectors( vecAngles, &forward, NULL, NULL );
		
		Vector vecDesired = vecOrigin + forward * upgradepack_forward_dist.GetFloat();

		CTraceFilterSimpleList filter( COLLISION_GROUP_DEBRIS );
		filter.AddEntityToIgnore( player );
		filter.AddEntityToIgnore( pNewEntity );

		trace_t tr;
		UTIL_TraceEntity( pNewEntity, vecOrigin, vecDesired, MASK_SOLID, &filter, &tr );

		//Drop this position to the ground - if it is too far below the player, just deploy at his origin		
		UTIL_TraceEntity( pNewEntity, tr.endpos, tr.endpos + Vector( 0, 0, -upgradepack_max_drop_dist.GetFloat() ), MASK_SOLID, &filter, &tr );

		if ( tr.fraction < 1.0 )
		{
			pNewEntity->SetAbsOrigin( tr.endpos );
		}
		else
		{
			// deployed in a chasm. Go back to spawning at the player's feet
			pNewEntity->SetAbsOrigin( vecOrigin );
		}

		// if deployed on certain types of entities, parent it
		if ( tr.DidHitNonWorldEntity() )
		{
			bool bAttach = false;

			// if we are a commonly used entity that players stand on while it moves
			if ( tr.m_pEnt->ClassMatches( "func_movelinear" ) || tr.m_pEnt->ClassMatches( "func_tracktrain" ) || tr.m_pEnt->ClassMatches( "func_elevator" )  )
			{
				bAttach = true;
			}
			else if ( tr.m_pEnt->ClassMatches( "prop_dynamic" ) && tr.m_pEnt->GetParent() )
			{
				// Or we are a prop dynamic parented to a moving entity
				if ( tr.m_pEnt->GetParent()->ClassMatches( "func_movelinear" ) || tr.m_pEnt->GetParent()->ClassMatches( "func_tracktrain" ) || tr.m_pEnt->GetParent()->ClassMatches( "func_elevator" )  )
				{
					bAttach = true;
				}
			}

			if ( bAttach )
			{
				pNewEntity->SetParent( tr.m_pEnt );
			}
		}

		IGameEvent *event = gameeventmanager->CreateEvent( "upgrade_pack_used" );
		if( event )
		{
			event->SetInt( "userid", player->GetUserID() );
			event->SetInt( "upgradeid", pNewEntity->entindex() );
			gameeventmanager->FireEvent( event );
		}
	}	

	CCSWeaponInfo *pInfo = GetWeaponInfo( GetWeaponID() );
	if ( pInfo )
	{
		player->SpeakIfAllowed( "PlayerUpgradeAmmoDeployed", SPEECH_PRIORITY_NORMAL, CFmtStr( "Type:%s", pInfo->GetResponseRulesName() ) );
	}
}

//--------------------------------------------------------------------------------------------------
void CItemBaseUpgradePack::OnStopAction( CTerrorPlayer *player )
{
	BaseClass::OnStopAction( player );

	player->DoAnimationEvent( PLAYERANIMEVENT_HEAL_END );
	player->StopSound( "Player.AmmoPackUse" );
}

#endif

//--------------------------------------------------------------------------------------------------
float CItemBaseUpgradePack::GetActionDuration( void )
{
	return upgrade_pack_use_duration.GetFloat();
}

//--------------------------------------------------------------------------------------------------------
Activity CItemBaseUpgradePack::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return ACT_MELEE_SWEEP_UPGRADE_PACK;

	default:
		return ACT_PRIMARYATTACK_RIFLE;
	}
}