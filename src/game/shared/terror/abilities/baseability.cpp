// BaseAbility.cpp
// The factory for dynamically creating abilities
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "baseability.h"
#include "in_buttons.h"

#include "terrorshared.h"
#include "vomit.h"

#ifdef CLIENT_DLL 
	#include "clientterrorplayer.h"
#else
	#include "terrorplayer.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


IMPLEMENT_NETWORKCLASS_ALIASED( BaseAbility, DT_AbilityBase )

BEGIN_NETWORK_TABLE_NOBASE( CBaseAbility, DT_AbilityBase )
#if !defined( CLIENT_DLL )
	SendPropEHandle (SENDINFO(m_hOwnerEntity)),
	SendPropBool( SENDINFO( m_hasBeenUsed ) ),
	SendPropEHandle( SENDINFO( m_owner ) ),
	SendPropDataTable( SENDINFO_DT( m_nextActivationTimer ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
	SendPropDataTable( SENDINFO_DT( m_activationSupressedTimer ), &REFERENCE_SEND_TABLE(DT_CountdownTimer) ),
#else
	RecvPropEHandle( RECVINFO(m_hOwnerEntity) ),
	RecvPropBool( RECVINFO( m_hasBeenUsed ) ),
	RecvPropEHandle( RECVINFO( m_owner ) ),
	RecvPropDataTable( RECVINFO_DT( m_nextActivationTimer ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
	RecvPropDataTable( RECVINFO_DT( m_activationSupressedTimer ), 0, &REFERENCE_RECV_TABLE(DT_CountdownTimer) ),
#endif
END_NETWORK_TABLE()

#if defined CLIENT_DLL
BEGIN_PREDICTION_DATA_NO_BASE( CBaseAbility )
	DEFINE_PRED_FIELD( m_hasBeenUsed, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_TYPEDESCRIPTION( m_nextActivationTimer, CountdownTimer ),
END_PREDICTION_DATA()
#endif

#ifndef CLIENT_DLL
BEGIN_DATADESC( CBaseAbility )
	DEFINE_FIELD( m_owner, FIELD_EHANDLE ),
END_DATADESC()
#endif

//-----------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------
CBaseAbility::CBaseAbility()
{
	SetPredictionEligible( true );
	m_activationSupressedTimer.Invalidate();
	m_hasBeenUsed = false;
}

//-----------------------------------------------------------------------------------------------------------
CBaseAbility::~CBaseAbility()
{
}

//--------------------------------------------------------------------------------------------------------
int CBaseAbility::GetButton( void ) const
{
	return IN_ATTACK2;
}

//-----------------------------------------------------------------------------------------------------------
void CBaseAbility::OnButtonPressed( void )
{
	if( IsAbilityReadyToFire() )
		ActivateAbility();
}

//-----------------------------------------------------------------------------------------------------------
bool CBaseAbility::IsPredicted( void ) const
{ 
	return true;
}

//-----------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
bool CBaseAbility::ShouldPredict( void )
{
	if ( !GetOwner() )
		return false;

	if ( C_BasePlayer::IsLocalPlayer( GetOwner() ) )
		return true;

	return false;
}
#endif

//-----------------------------------------------------------------------------------------------------------
Vector *CBaseAbility::GetJumpVector( bool bForModify )
{
	return NULL;
}

//-----------------------------------------------------------------------------------------------------------
void CBaseAbility::OnTouch( CBaseEntity *other )
{
}

//-----------------------------------------------------------------------------------------------------------
bool CBaseAbility::IsAbilityReadyToFire( void ) const
{
	if( IsBeingSuppressed() )
		return false;// Something is keeping this ability from running

	if( GetOwner() && GetOwner()->IsIncapacitated() )
		return false;// Sorry, near death.

	Activity mainActivity  = GetOwner()->GetMainActivity();
	if ( GetOwner()->IsMotionControlledXY( mainActivity ) || GetOwner()->IsMotionControlledZ( mainActivity ) )
		return false;

	return m_nextActivationTimer.IsElapsed();
}

//-----------------------------------------------------------------------------------------------------------
bool CBaseAbility::IsActive( void ) const
{
	return false;
}

//-----------------------------------------------------------------------------------------------------------
void CBaseAbility::ActivateAbility( void )
{
	m_hasBeenUsed = true;
}

//-----------------------------------------------------------------------------------------------------------
void CBaseAbility::UpdateAbility( void )
{
}

//-----------------------------------------------------------------------------------------------------------
void CBaseAbility::OnCreate( CTerrorPlayer *owner )
{
	m_owner.GetForModify() = owner;
}

//-----------------------------------------------------------------------------------------------------------
bool CBaseAbility::HasAbilityTarget( void ) const
{
	return false;
}

//-----------------------------------------------------------------------------------------------------------
float CBaseAbility::GetActivationTimeRemaining( void ) const
{
	return m_nextActivationTimer.GetRemainingTime();
}

//-----------------------------------------------------------------------------------------------------------
void CBaseAbility::StartActivationTimer( float timeLeft, float originalDuration )
{
	if ( originalDuration == 0.0f )
	{
		m_nextActivationTimer.Start(timeLeft); 
	}
	else
	{
		m_nextActivationTimer.StartFromTime( gpGlobals->curtime - originalDuration + timeLeft, originalDuration );
	}
}

//-----------------------------------------------------------------------------------------------------------
#ifndef CLIENT_DLL
void CBaseAbility::OnOwnerChanged( CTerrorPlayer *owner )
{
	m_owner.GetForModify() = owner;
	SetOwnerEntity( owner );
}


//-----------------------------------------------------------------------------------------------------------
int	CBaseAbility::UpdateTransmitState( void )
{
	// always call ShouldTransmit() for players
	return SetTransmitState( FL_EDICT_FULLCHECK );
}


//-----------------------------------------------------------------------------------------------------------
int CBaseAbility::ShouldTransmit( const CCheckTransmitInfo *pInfo )
{
	if ( !GetOwner() )
	{
		return FL_EDICT_DONTSEND;
	}

	if ( pInfo->m_pClientEnt == GetOwner()->edict() || GetOwner()->IsSplitScreenUserOnEdict( pInfo->m_pClientEnt ) )
		return FL_EDICT_ALWAYS;

	CBaseEntity *pClient = CBaseEntity::Instance( pInfo->m_pClientEnt );
	if ( pClient && pClient->GetTeamNumber() == GetOwner()->GetTeamNumber() )
	{
		return FL_EDICT_ALWAYS;
	}

	return FL_EDICT_DONTSEND;
}
#endif

//-----------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
float CBaseAbility::GetTimerPercent( void ) const
{
	float percentReady = 1.0f;
	if( m_nextActivationTimer.GetRemainingTime() > 0 )
	{
		percentReady = 1.0f - (m_nextActivationTimer.GetRemainingTime() / m_nextActivationTimer.GetCountdownDuration());
	}

	return percentReady;
}
#endif

#ifdef CLIENT_DLL 
//--------------------------------------------------------------------------------------------------------
const char *CBaseAbility::GetTimerBaseTexture( void ) const
{
	return "sprites/Timers/lunge_clock";
}


//--------------------------------------------------------------------------------------------------------
const char *CBaseAbility::GetTimerProgressTexture( void ) const
{
	return "sprites/Timers/lunge_clock_fill";
}
#endif

//--------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL 
bool CBaseAbility::WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTarget ) const
{
	if ( viableTarget )
		viableTarget->RemoveAll();

	return false;
}
#endif

#ifndef CLIENT_DLL 
//-----------------------------------------------------------------------------------------------------------
CBaseAbility *CBaseAbility::CreateForPlayer( CTerrorPlayer *owner )
{
	if ( owner == NULL || owner->GetTeamNumber() != TEAM_ZOMBIE )
		return NULL;

	const Vector &eyePosition = owner->EyePosition();
	const QAngle &angles = owner->GetAbsAngles();
	CBaseAbility *newAbility = NULL;
	switch ( owner->GetClass() ) 
	{
	case ZOMBIE_BOOMER:
		if( owner->GetVariantType() == VARIANT_BOOMER_LEAKER )
			newAbility = (CBaseAbility *)CBaseEntity::Create( "ability_selfdestruct", eyePosition, angles, owner );
		else
			newAbility = (CBaseAbility *)CBaseEntity::Create( "ability_vomit", eyePosition, angles, owner );
		break;

	case ZOMBIE_SMOKER:
		newAbility = (CBaseAbility *)CBaseEntity::Create( "ability_tongue", eyePosition, angles, owner );
		break;

	case ZOMBIE_HUNTER:
		newAbility = (CBaseAbility *)CBaseEntity::Create( "ability_lunge", eyePosition, angles, owner );
		break;

	case ZOMBIE_TANK:
		newAbility = (CBaseAbility *)CBaseEntity::Create( "ability_throw", eyePosition, angles, owner );
		break;

	case ZOMBIE_SPITTER:
		newAbility = (CBaseAbility *)CBaseEntity::Create( "ability_spit", eyePosition, angles, owner );
		break;

	case ZOMBIE_JOCKEY:
		newAbility = (CBaseAbility *)CBaseEntity::Create( "ability_leap", eyePosition, angles, owner );
		break;

	case ZOMBIE_CHARGER:
		newAbility = (CBaseAbility *)CBaseEntity::Create( "ability_charge", eyePosition, angles, owner );
		break;

	default:
		Assert( false );
		break;
	}

	if ( newAbility )
	{
		newAbility->OnCreate( owner );
	}

	return newAbility;
}

//-----------------------------------------------------------------------------------------------------------
void CBaseAbility::UpdateOnRemove( void )
{
	OnDestroy();

	BaseClass::UpdateOnRemove();
}


//--------------------------------------------------------------------------------------------------------
void CBaseAbility::OnOwnerLeaveActiveState( void )
{
	UTIL_Remove( this );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::AbilityDebug( CTerrorPlayer *victim, const char *fmt, ... )
{
	CBaseAbility *ability = GetCustomAbility();
	if ( !ability )
		return;

	va_list argptr;
	va_start(argptr, fmt);
	char data[ 4096 ];
	int len;
	len = Q_vsnprintf(data, sizeof( data ), fmt, argptr);
	va_end(argptr);

	ability->AbilityDebug( victim, data );
}


#endif
