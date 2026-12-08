// Lunge.h
// The Hunter ability to jump really far and push survivors around
// Author: Graham Smallwood, April 2006
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef _LUNGE_H_
#define _LUNGE_H_

#ifdef _WIN32
#pragma once
#endif

#include "baseability.h"

#if defined( CLIENT_DLL )
#define CLunge C_Lunge
#endif

//--------------------------------------------------------------------------------------------------------
class CLunge : public CBaseAbility
{
public:
	DECLARE_CLASS( CLunge, CBaseAbility );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CLunge();
	~CLunge();
	virtual void OnCreate( CTerrorPlayer *owner );
	virtual int GetButton( void ) const;
	virtual void ActivateAbility( void );
	virtual void UpdateAbility( void );
	virtual bool HasAbilityTarget( void ) const;
	virtual Vector *GetJumpVector( bool bForModify );
	virtual void OnTouch( CBaseEntity *other );
	virtual bool IsAbilityReadyToFire( void ) const;
	virtual bool IsActive( void ) const;
	virtual void OnCrouched( void );
	virtual void OnCrouchStart( void );

	virtual bool			IsPredicted( void ) const { return true; }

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
#endif

private:
	bool CanLungeAgain( void ) const;

	CNetworkVarEmbedded( CountdownTimer, m_lungeAgainTimer );
	CNetworkVar( float, m_lungeStartTime );
	CNetworkVar( Vector, m_queuedLunge );
	CNetworkVar( bool, m_isLunging );	// DO NOT SET DIRECTLY. Use BeginLunge/EndLunge instead

	bool m_interrupted;

	void BeginLunge( void );
	void EndLunge( void );

	CountdownTimer m_cooldownTimer;
	bool m_didLungeIntoPlayer;
	bool m_didLungeIntoDoor;
};

#endif
