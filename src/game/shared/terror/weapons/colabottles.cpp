//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "weapons/colabottles.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar cola_bottles_use_duration( "cola_bottles_use_duration", "1.95", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar cola_bottles_use_range( "cola_bottles_use_range", "75", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar cola_bottles_use_tolerance( "cola_bottles_use_tolerance", "0.1", FCVAR_CHEAT | FCVAR_REPLICATED );

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( ColaBottles, DT_ColaBottles )

BEGIN_NETWORK_TABLE( CColaBottles, DT_ColaBottles )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CColaBottles )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_cola_bottles, CColaBottles );
PRECACHE_WEAPON_REGISTER( weapon_cola_bottles );

acttable_t CColaBottles::m_acttable[] = 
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

IMPLEMENT_ACTTABLE( CColaBottles );

#ifdef GAME_DLL

BEGIN_DATADESC( CColaBottles )
END_DATADESC()


//--------------------------------------------------------------------------------------------------------
const char *CColaBottles::GetPropName( void ) const
{
	return "models/w_models/weapons/w_cola.mdl";
}

#endif

void CColaBottles::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( "Player.UsingColaBottles" );
}

//--------------------------------------------------------------------------------------------------------
Activity CColaBottles::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return ACT_MELEE_SWEEP_COLA;

	default:
		return ACT_INVALID;
	}
}

//--------------------------------------------------------------------------------------------------------
Activity CColaBottles::GetDeployActivity( void )
{
	return ACT_VM_DRAW;
}

#ifdef GAME_DLL

//--------------------------------------------------------------------------------------------------------
TerrorPlayerUseAction CColaBottles::GetUseAction( void ) const
{
	return USE_ACTION_COLA_BOTTLES;
}

//--------------------------------------------------------------------------------------------------
void CColaBottles::OnStopAction( CTerrorPlayer *player )
{
	BaseClass::OnStopAction( player );

	player->DoAnimationEvent( PLAYERANIMEVENT_USE_COLA_END );
	player->StopSound( "Player.UsingGasCan" );
}

//--------------------------------------------------------------------------------------------------
void CColaBottles::OnActionComplete( CTerrorPlayer *player, CBaseEntity *target )
{
	BaseClass::OnActionComplete( player, target );
}

#endif	// GAME_DLL


//--------------------------------------------------------------------------------------------------
CBaseEntity *CColaBottles::GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType )
{
	return FindPropUseTarget( pOwner, cola_bottles_use_range.GetFloat(), cola_bottles_use_tolerance.GetFloat(), FCAP_PROP_USE_COLA );
}

//--------------------------------------------------------------------------------------------------
bool CColaBottles::ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target )
{
	// If we didn't find a point_prop_use_target, we won't have come this far
	/*
	if ( target )
	{
		CPointPropUseTarget *pUseTarget = assert_cast< CPointPropUseTarget* >( target );
		if ( pUseTarget && !pUseTarget->CanUse() && pUseTarget->GetUseActionOwner() != this )
		{
			// Fire of a gameinstructor message explaining only one user at a time.
			IGameEvent *event = gameeventmanager->CreateEvent( "gascan_pour_blocked" );
			if ( event )
			{
				event->SetInt( "userid", player->GetUserID() );
				gameeventmanager->FireEvent( event );
			}

			m_bUseTargetOccupied = true;
			return false;
		}
	}
	*/

	return BaseClass::ShouldStartAction( actionType, player, target );
}

//--------------------------------------------------------------------------------------------------
bool CColaBottles::StartAction( BackpackItemActionType actionType, BackpackItemActionTrigger triggerType )
{
	// cola bottles can only be used with primary attack
	if ( actionType == PERFORM_ACTION_ON_OTHER )
		return false;

	return BaseClass::StartAction( actionType, triggerType );
}

//--------------------------------------------------------------------------------------------------
void CColaBottles::OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration )
{
#ifdef GAME_DLL
	player->EmitSound( "Player.UsingColaBottles" );
	player->SpeakIfAllowed( "PlayerUsingColaBottles", SPEECH_PRIORITY_NORMAL );
#endif

	BaseClass::OnStartAction( actionType, player, target, flActionDuration );
}

//--------------------------------------------------------------------------------------------------
float CColaBottles::GetActionDuration( void )
{
	return cola_bottles_use_duration.GetFloat();
}
