//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Baseclass for first aid kit, other backpack items with similar ui
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif
#include "in_buttons.h"
#include "weapons/basebackpackitem.h"
#include "tier0/vprof.h"

#if defined( CLIENT_DLL )
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#endif // CLIENT_DLL

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( BaseBackpackItem, DT_BaseBackpackItem )

BEGIN_NETWORK_TABLE( CBaseBackpackItem, DT_BaseBackpackItem )
#if !defined( CLIENT_DLL )
SendPropBool( SENDINFO( m_bPerformingAction ) ),
#else
RecvPropBool( RECVINFO( m_bPerformingAction ) ),
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CBaseBackpackItem )
DEFINE_PRED_FIELD( m_bPerformingAction, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CBaseBackpackItem )
END_DATADESC()
#endif

acttable_t CBaseBackpackItem::m_acttable[] = 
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

IMPLEMENT_ACTTABLE( CBaseBackpackItem );

ConVar adrenaline_backpack_speedup( "adrenaline_backpack_speedup", "0.5", FCVAR_CHEAT | FCVAR_REPLICATED, "Percent of normal backpack item use duration to use when affected by Adrenaline", true, 0.01, true, 1.0 );

//--------------------------------------------------------------------------------------------------
void CBaseBackpackItem::Spawn( void )
{
	Precache();

	BaseClass::Spawn();

	m_bPerformingAction = false;
	m_actionTimer.Invalidate();
}


//--------------------------------------------------------------------------------------------------
bool CBaseBackpackItem::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	StopAction();
	return BaseClass::Holster( pSwitchingTo );
}


//--------------------------------------------------------------------------------------------------
void CBaseBackpackItem::Drop( const Vector &vecVelocity )
{
	StopAction();
	BaseClass::Drop( vecVelocity );
}


//--------------------------------------------------------------------------------------------------
void CBaseBackpackItem::PrimaryAttack( void )
{
	CTerrorPlayer *player = ToTerrorPlayer( GetPlayerOwner() );
	if ( !player )
		return;

	if ( HelpingHandPrimaryAttack() )
	{
		return;
	}

	// Players must release the fire button to try healing again.  This is how pistols fire
	// just one bullet per button press.
	player->m_iShotsFired = 1;

	if ( m_bPerformingAction )
	{
		// We are already healing someone
		return;
	}

	StartAction( PERFORM_ACTION_ON_SELF, ACTION_TRIGGER_PRIMARY_ATTACK );
}


//--------------------------------------------------------------------------------------------------
void CBaseBackpackItem::SecondaryAttack( void )
{
	CTerrorPlayer *player = ToTerrorPlayer( GetPlayerOwner() );
	if ( !player )
		return;

	if ( m_bPerformingAction )
	{
		// We are already healing someone
		return;
	}

#ifdef GAME_DLL
	if ( player->IsInCombat() )
	{
		BaseClass::SecondaryAttack();
		return;
	}
#endif

	if ( StartAction( PERFORM_ACTION_ON_OTHER, ACTION_TRIGGER_SECONDARY_ATTACK ) )
	{
		m_flNextSecondaryAttack = 0.0f;
		return;
	}

	BaseClass::SecondaryAttack();
}


//--------------------------------------------------------------------------------------------------
bool CBaseBackpackItem::UseAction( void )
{
	CTerrorPlayer *player = ToTerrorPlayer( GetPlayerOwner() );
	if ( !player )
		return false;

	if ( m_bPerformingAction )
	{
		// We are already performing an action
		return false;
	}

	return StartAction( PERFORM_ACTION_ON_SELF, ACTION_TRIGGER_USE );
}


//--------------------------------------------------------------------------------------------------
/**
* Called when no buttons are pressed
*/
void CBaseBackpackItem::WeaponIdle( void )
{
}


//--------------------------------------------------------------------------------------------------
bool CBaseBackpackItem::CanExtendHelpingHand( void ) const
{
	return !IsPerformingAction() && BaseClass::CanExtendHelpingHand();
}

//--------------------------------------------------------------------------------------------------
bool CBaseBackpackItem::ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target )
{
	if ( player->GetCurrentUseAction() != USE_ACTION_NONE )
		return false;

	if ( target->IsPlayer() )
	{
		CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( target );

		if ( !pTargetPlayer->IsOnASurvivorTeam() || pTargetPlayer->IsIncapacitated() )
			return false;

		// If they are pounced, we should bash them instead
		if ( pTargetPlayer->IsDominatedBySpecialInfected() )
			return false;

		if ( pTargetPlayer->GetCurrentUseAction() != USE_ACTION_NONE )
			return false;
	}

	// Can't start an action while staggering
	if ( player->GetPlayerAnimState()->IsStaggering() )
		return false;

	return true;
}

ConVar	z_use_belt_item_tolerance( "z_use_belt_item_tolerance", "0.98", FCVAR_CHEAT | FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );

//--------------------------------------------------------------------------------------------------
CBaseEntity *CBaseBackpackItem::GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType )
{
	return ( actionType != PERFORM_ACTION_ON_SELF ) ? pOwner->FindUseEntity( PLAYER_USE_RADIUS, 0.0f, z_use_belt_item_tolerance.GetFloat(), NULL, true ) : pOwner;
}

//--------------------------------------------------------------------------------------------------
bool CBaseBackpackItem::StartAction( BackpackItemActionType actionType, BackpackItemActionTrigger triggerType )
{
#ifdef GAME_DLL
	return Named::CBaseBackpackItem_StartAction.Invoke( [&]() -> bool
	{
#endif
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return false;

	CBaseEntity *target = GetTargetEntity( player, actionType );
	if ( !target )
		return false;

	if ( !ShouldStartAction( actionType, player, target ) )
		return false;

	m_bPerformingAction = true;

	float flDuration = GetActionDuration();

	if ( player->IsAdrenalineActive() )
	{
		flDuration *= adrenaline_backpack_speedup.GetFloat();
	}

#ifndef CLIENT_DLL
	m_actionTimer.Start( flDuration );

	player->StartUseAction( GetUseAction(), target, flDuration );
#endif

	m_actionType = actionType;

	OnStartAction( actionType, player, target, flDuration );

	return true;
#ifdef GAME_DLL
	}, this, actionType, triggerType );
#endif
}

//--------------------------------------------------------------------------------------------------
/**
* Called each frame by the player PostThink
*/
void CBaseBackpackItem::ItemPostFrame( void )
{
	VPROF( "CBaseBackpackItem::ItemPostFrame" );

#ifdef CLIENT_DLL
	BaseClass::ItemPostFrame();
#else

	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	int buttons = player->m_nButtons;

	BaseClass::ItemPostFrame();

	if ( !m_bPerformingAction )
		return;

	ActionUpdate( buttons );

	if ( m_actionTimer.IsElapsed() )
	{
		player->m_nButtons = buttons;
		CompleteAction();
	}
#endif
}

#ifndef CLIENT_DLL

//--------------------------------------------------------------------------------------------------
/**
* Should we continue performing this action on the target?
*/
bool CBaseBackpackItem::ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState )
{
	if ( target->IsPlayer() )
	{
		CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( target );

		if ( !pTargetPlayer->IsAlive() || pTargetPlayer->IsIncapacitated() || !pTargetPlayer->IsOnASurvivorTeam() )
		{
			return false;
		}
	}

	if ( ( iButtonState & GetActionButtonMask( m_actionType ) ) == 0 )
		return false;

	// patient must hold still - but they are locked? confusion
	if ( player->IsMoving() && !player->IsIncapacitated() )
		return false;

	return true;
}

//--------------------------------------------------------------------------------------------------
int CBaseBackpackItem::GetActionButtonMask( BackpackItemActionType actionType )
{
	if ( actionType == PERFORM_ACTION_ON_SELF )
	{
		return IN_ATTACK;
	}
	else
	{
		return IN_ATTACK2;
	}
}

void CBaseBackpackItem::ActionUpdate( int iButtonState )
{
	CTerrorPlayer *player = ToTerrorPlayer( GetPlayerOwner() );
	if ( !player )
	{
		StopAction();
		return;
	}

	CBaseEntity *target = player->GetEntityIAmPerformingActionOn();
	if ( !target )
	{
		StopAction();
		return;
	}

	if ( !ShouldContinueAction( player, target, iButtonState ) )
	{
		StopAction();
		return;
	}
}

//--------------------------------------------------------------------------------------------------
void CBaseBackpackItem::ResetActionProgress( void )
{
	if ( !m_bPerformingAction )
		return;

	m_actionTimer.Reset();
}

#endif // CLIENT_DLL

//--------------------------------------------------------------------------------------------------
void CBaseBackpackItem::StopAction( void )
{
#ifndef CLIENT_DLL
	if ( !m_bPerformingAction )
	{
		return;
	}

	m_bPerformingAction = false;

	// shut off progress meters
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	player->SetProgressBarTime( 0 );

	player->StopUseActions();

	OnStopAction( player );

	m_actionTimer.Invalidate();
#endif
}

//--------------------------------------------------------------------------------------------------------
#ifndef CLIENT_DLL
void CBaseBackpackItem::CompleteAction( void )
{
	CTerrorPlayer * RESTRICT player = GetPlayerOwner();
	if ( !player )
		return;

	CBaseEntity * RESTRICT target = player->GetEntityIAmPerformingActionOn();

	if ( !target )
		return;

	if ( target->IsPlayer() )
	{
		CTerrorPlayer *pTargetPlayer = ToTerrorPlayer( target );

		if ( !pTargetPlayer->IsAlive() || pTargetPlayer->IsIncapacitated() || !pTargetPlayer->IsOnASurvivorTeam() )
		{
			return;
		}
	}

	m_actionTimer.Invalidate();

	// call Drop, which calls StopAction, which cleans up.
	player->Weapon_Drop( this, NULL, NULL );	
	UTIL_Remove(this);

	OnActionComplete( player, target );	
}
#endif

//--------------------------------------------------------------------------------------------------------
bool CBaseBackpackItem::ShouldHideWeapon( void ) const
{
	return ( IsPerformingAction() );
}

//--------------------------------------------------------------------------------------------------------
bool CBaseBackpackItem::OnHit( trace_t &trace, const Vector &swingVector, bool firstTime ) 
{
	return BaseClass::OnHit( trace, swingVector, firstTime );
}


//--------------------------------------------------------------------------------------------------------
bool CBaseBackpackItem::SendWeaponAnim( int iActivity )
{
	iActivity = TranslateViewmodelActivity( (Activity)iActivity );
	return BaseClass::SendWeaponAnim( iActivity );
}

//--------------------------------------------------------------------------------------------------------
Activity CBaseBackpackItem::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_PRIMARYATTACK_RIFLE;
	}
}

//--------------------------------------------------------------------------------------------------------
