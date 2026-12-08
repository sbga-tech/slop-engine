//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "selfdestruct.h"
#include "in_buttons.h"
#include "terroractivities.h"
#include "igamemovement.h"
#include "terrorgamerules.h"
#include "takedamageinfo.h"

LINK_ENTITY_TO_CLASS( ability_selfdestruct, CSelfDestruct );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CSelfDestruct )
END_DATADESC()
#endif


IMPLEMENT_NETWORKCLASS_ALIASED( SelfDestruct, DT_SelfDestruct )

BEGIN_NETWORK_TABLE( CSelfDestruct, DT_SelfDestruct )
#ifdef CLIENT_DLL
RecvPropBool( RECVINFO( m_bHasBeenActivated ) ),
#else
SendPropBool( SENDINFO( m_bHasBeenActivated ) ), 
#endif
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CSelfDestruct )
DEFINE_PRED_FIELD( m_bHasBeenActivated, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()
#endif


//--------------------------------------------------------------------------------------------------------
CSelfDestruct::CSelfDestruct()
{
	m_bHasBeenActivated = false;
	m_TimerSelfDestruct.Invalidate();
}


//--------------------------------------------------------------------------------------------------------
CSelfDestruct::~CSelfDestruct()
{
}

//-----------------------------------------------------------------------------------------------------------
void CSelfDestruct::OnCreate( CTerrorPlayer *owner )
{	
	BaseClass::OnCreate( owner );
	
	// Wait a brief moment so that the user's keypress to spawn
	// in versus mode doesn't instantly explode them.
	StartActivationTimer( 2.0f );
}


//--------------------------------------------------------------------------------------------------------
int CSelfDestruct::GetButton( void ) const
{
	return IN_ATTACK;
}


//--------------------------------------------------------------------------------------------------------
bool CSelfDestruct::IsAbilityReadyToFire( void ) const
{
	if( m_bHasBeenActivated )
		return false;

	if( GetOwner() && GetOwner()->IsGhost() )
		return false;

	return BaseClass::IsAbilityReadyToFire();
}


//--------------------------------------------------------------------------------------------------------
void CSelfDestruct::ActivateAbility( void )
{
	m_bHasBeenActivated = true;
	m_TimerSelfDestruct.Start( 2.0f );
	GetOwner()->AddFlag( FL_FROZEN );

#ifndef CLIENT_DLL
	IGameEvent * event = gameeventmanager->CreateEvent( "ability_use" );
	if( event )
	{
		event->SetInt( "userid", GetOwner()->GetUserID() );
		event->SetString( "ability", GetClassname() );
		event->SetInt( "context", 0 );
		gameeventmanager->FireEvent( event );
	}
#endif

	BaseClass::ActivateAbility();
}


//--------------------------------------------------------------------------------------------------------
bool CSelfDestruct::IsActive( void ) const
{
	return m_bHasBeenActivated;
}

//--------------------------------------------------------------------------------------------------------
void CSelfDestruct::UpdateAbility( void )
{
#if defined( GAME_DLL )
	CTerrorPlayer *pOwner = GetOwner();

	if( m_bHasBeenActivated && m_TimerSelfDestruct.IsElapsed() )
	{
		CTakeDamageInfo info;
		info.SetDamage( 1000.0f );
		info.SetAttacker( pOwner );
		info.SetInflictor( pOwner );
		info.SetDamageType( DMG_GENERIC );
		info.SetDamageForce( Vector(0,0,1) );
		pOwner->TakeDamage( info );
	}
#endif
}


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
float CSelfDestruct::GetTimerPercent( void ) const
{
	return 1.0f;
}
#endif


#ifdef CLIENT_DLL 
//--------------------------------------------------------------------------------------------------------
const char *CSelfDestruct::GetTimerBaseTexture( void ) const
{
	return "HUD/PZ_charge_bg";
}


//--------------------------------------------------------------------------------------------------------
const char *CSelfDestruct::GetTimerProgressTexture( void ) const
{
	return "HUD/PZ_charge_lunge";
}
#endif


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
bool CSelfDestruct::WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTarget ) const
{
	return false;
}
#endif

