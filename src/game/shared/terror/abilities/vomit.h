// Vomit.h
// The Boomer ability to vomit out a stream that blinds and attracts enemies
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _VOMIT_H_
#define _VOMIT_H_

#ifdef _WIN32
#pragma once
#endif

#include "baseability.h"

#if defined( CLIENT_DLL )
#define CVomit C_Vomit
#else
struct animevent_t;
#endif


//-----------------------------------------------------------------------------------------------------------
class CVomit : public CBaseAbility
{
public:
	DECLARE_CLASS( CVomit, CBaseAbility );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CVomit();
	~CVomit();
	virtual void OnCreate(CTerrorPlayer *owner);
	virtual int GetButton( void ) const;
	virtual void ActivateAbility( void );
	virtual void UpdateAbility( void );
	virtual bool HasAbilityTarget() const;
	virtual bool IsAbilityReadyToFire( void ) const;

	virtual void Precache( void );

	virtual bool IsActive( void ) const;

	void StartVomitEffect( void );
	void StopVomitEffect( void );

#ifdef CLIENT_DLL 
	// For Hud Element
	virtual float GetTimerPercent( void ) const;
	virtual const char *GetTimerBaseTexture( void ) const;
	virtual const char *GetTimerProgressTexture( void ) const;

	// For crosshairs
	virtual bool WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTargets ) const;
#else
	virtual void Operator_HandleAnimEvent( animevent_t *pEvent, CBaseCombatCharacter *pOperator );
	virtual void OnStunned( float duration );
	virtual unsigned int PhysicsSolidMaskForEntity( void ) const;
#endif

private:
	CTerrorPlayer *FindVomitTarget( void ) const;

	CNetworkVar( bool, m_isSpraying );
	CNetworkVarEmbedded( CountdownTimer, m_attackDuration );
	CNetworkVarEmbedded( CountdownTimer, m_nextSpray );
};

#endif // _VOMIT_H_
