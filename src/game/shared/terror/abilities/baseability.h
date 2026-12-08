// BaseAbility.h
// The factory for dynamically creating abilities
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef BASE_ABILITY_H
#define BASE_ABILITY_H

#ifdef _WIN32
#pragma once
#endif

#include "util_shared.h"

#ifdef CLIENT_DLL 
	#include "c_baseentity.h"
	#include "clientterrorplayer.h"
#else
	struct animevent_t;
	#include "baseentity.h"
	#include "terrorplayer.h"
#endif

#if defined( CLIENT_DLL )
	#define CBaseAbility C_BaseAbility
#endif

class CMoveData;

//-----------------------------------------------------------------------------------------------------------
class CBaseAbility : public CBaseEntity
{
public:
	DECLARE_CLASS( CBaseAbility, CBaseEntity );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();

	static CBaseAbility *CreateForPlayer( CTerrorPlayer *owner );
	virtual void UpdateOnRemove( void );
	virtual void OnOwnerLeaveActiveState( void );
	virtual void OnOwnerChanged( CTerrorPlayer *owner );
#endif

	CBaseAbility();
	virtual ~CBaseAbility();

	virtual bool IsAbilityReadyToFire( void ) const;	// Reload timer okay, plus any other considerations that prevent firing
	virtual void ActivateAbility( void );				// Fire the ability right now
	virtual void UpdateAbility( void );					// Per-think updates to power in progress
	virtual void OnCreate( CTerrorPlayer *owner );		// After the owning player has been completely constructed, we get this
	virtual bool HasAbilityTarget( void ) const;		// If we were to fire right now, would we accomplish something?
	virtual void SetSupressionTimer( float supressionTime );

	virtual float GetActivationTimeRemaining( void ) const;	// Level change needs to know exactly how much time is left on our timer
	void StartActivationTimer( float timeLeft, float originalDuration = 0.0f );	// And then level change needs to jumpstart the timer.  Nobody else outside should need this.

	virtual int GetButton( void ) const;
	virtual void OnButtonPressed( void );	// Activation button just pressed.  Activates power if ready.
	virtual void OnButtonReleased( void ){}	// Activation button just released.  Doesn't do anything in base class.

	virtual bool IsActive( void ) const;

	float GetCountdownDuration( void ) const;

	virtual bool IsPredicted( void ) const;

	virtual Vector *GetJumpVector( bool bForModify );				// Vector we want the player movement to jump
	virtual void OnTouch( CBaseEntity *other );			// Player touched something
	virtual void OnCrouched( void ) {}
	virtual void OnCrouchStart( void ) {}

	virtual float GetSpeedOverride( void ) const;
	virtual float GetMaxSpeedOverride( void ) const;
	virtual float GetFrictionMultiplier( void ) const;
	virtual bool CanPlayerMove( void ) const;

#ifndef CLIENT_DLL
	virtual void OnOwnerTakeDamage( const CTakeDamageInfo &info ) {}
	virtual int UpdateTransmitState( void );
	virtual int ShouldTransmit( const CCheckTransmitInfo *pInfo );
	virtual void Operator_HandleAnimEvent( animevent_t *pEvent, CBaseCombatCharacter *pOperator ) {}
	virtual void OnStunned( float duration ) {}
	virtual bool HandleCustomCollision( CBaseEntity *other, const Vector &impactPos, const Vector &impactDir, trace_t *trace, CMoveData *mv ) { return false; }
	virtual void OnDestroy( void ) {}
	virtual void AbilityDebug( const char *fmt, ... ) {}
	virtual void AbilityDebug( CTerrorPlayer *victim, const char *fmt, ... ) {}
#endif

	bool HasBeenUsed( void ) const
	{
		return m_hasBeenUsed.Get();
	}

#ifdef CLIENT_DLL 
	bool ShouldPredict( void );

	// For Hud Element
	virtual float GetTimerPercent( void ) const;
	virtual const char *GetTimerBaseTexture( void ) const;
	virtual const char *GetTimerProgressTexture( void ) const;

	// For crosshairs
	virtual bool WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTarget ) const;
#endif

	bool IsBeingSuppressed( void ) const
	{
		return m_activationSupressedTimer.HasStarted() && !m_activationSupressedTimer.IsElapsed();
	}

	CTerrorPlayer *GetOwner( void ) const { return m_owner.Get(); }
private:
	CNetworkVarEmbedded( CountdownTimer, m_activationSupressedTimer );
	CNetworkVar( CTerrorPlayerHandle, m_owner );

	CNetworkVarEmbedded( CountdownTimer, m_nextActivationTimer );
	CNetworkVar( bool, m_hasBeenUsed );
};


//-----------------------------------------------------------------------------------------------------------
inline float CBaseAbility::GetCountdownDuration( void ) const
{
	return m_nextActivationTimer.GetCountdownDuration();
}


//-----------------------------------------------------------------------------------------------------------
inline float CBaseAbility::GetSpeedOverride( void ) const
{
	return -1.0f;
}

//-----------------------------------------------------------------------------------------------------------
inline float CBaseAbility::GetMaxSpeedOverride( void ) const
{
	// Returning -1 means "I don't want to override max speed"
	return -1.0f;
}

//-----------------------------------------------------------------------------------------------------------
inline float CBaseAbility::GetFrictionMultiplier( void ) const
{
	return 1.0f;
}

//-----------------------------------------------------------------------------------------------------------
inline void CBaseAbility::SetSupressionTimer( float supressionTime )
{
	m_activationSupressedTimer.Start( supressionTime );
}

//-----------------------------------------------------------------------------------------------------------
inline bool CBaseAbility::CanPlayerMove( void ) const
{
	return true;
}


#endif // BASE_ABILITY_H
