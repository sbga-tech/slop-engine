//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef CHARGE_H
#define CHARGE_H

#include "baseability.h"

#if defined( CLIENT_DLL )
#define CCharge C_Charge
#endif

//--------------------------------------------------------------------------------------------------------
class CCharge : public CBaseAbility
{
public:
	DECLARE_CLASS( CCharge, CBaseAbility );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CCharge();
	~CCharge();
	virtual void OnCreate( CTerrorPlayer *owner );
	virtual int GetButton( void ) const;
	virtual void ActivateAbility( void );
	virtual void UpdateAbility( void );
	virtual bool HasAbilityTarget( void ) const;
	virtual void OnTouch( CBaseEntity *other );
	virtual bool IsAbilityReadyToFire( void ) const;
	virtual bool IsActive( void ) const;

	virtual bool IsPredicted( void ) const { return true; }

	virtual float GetSpeedOverride( void ) const;
	virtual float GetMaxSpeedOverride( void ) const;

	void MarkSurvivorAsHit( int nSurvivorCharacter );
	bool HasAlreadyHitSurvivor( int nSurvivorCharacter );
	bool DidLastChargeHitAnySurvivors();
	void ClearAllSurvivorHits();

	float CalculateChargeProgress( bool bCompensate = true ) const;

	void UpdateChargeTarget();

	void ResetChargeTimer();

#ifdef CLIENT_DLL 
	// For Hud Element
	virtual float GetTimerPercent( void ) const;
	virtual const char *GetTimerBaseTexture( void ) const;
	virtual const char *GetTimerProgressTexture( void ) const;

	// For crosshairs
	virtual bool WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTarget ) const;
#else
	virtual void OnOwnerTakeDamage( const CTakeDamageInfo &info );
	virtual void OnStunned( float duration );
	virtual bool HandleCustomCollision( CBaseEntity *other, const Vector &impactPos, const Vector &impactDir, trace_t *trace, CMoveData *mv );

	void DoImpactProbe();
	void ImpactStagger();
	void ImpactRumble();
#endif

private:
	CNetworkVar( float, m_chargeStartTime );
	CNetworkVar( bool, m_isCharging );	// DO NOT SET DIRECTLY. Use BeginCharge/EndCharge instead

	void BeginCharge( void );
	void EndCharge( void );

	CNetworkVar( CTerrorPlayerHandle, m_hPotentialTarget );// The entity we'd most likely hit if we charged now.

	// We store the position where the charger was standing at the instant the charge began,
	// so that we know how far the charger has traveled. We mainly use this to make the
	// charge fail if the distance was too short to have reasonably built up enough
	// momentum to knock a survivor down.
	Vector	m_vecChargeStartPosition;

	// We sample position periodically to figure out if something weird has stopped me from moving.
	Vector	m_vecLastSampledPosition;

	CountdownTimer	m_TimerNextImpactSound;
	CountdownTimer  m_TimerNextPositionSample;

	bool m_bHasHitSurvivor[ NUM_SURVIVOR_CHARACTERS_INCL_L4D1 ];

	bool m_bWasCarryingSurvivor; //Was I carrying a survivor last frame?

	Vector m_vecPositionWhereVictimWasGrabbed;
};

#endif//CHARGE_H