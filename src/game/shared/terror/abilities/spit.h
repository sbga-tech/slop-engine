//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Spit ability
//
// $NoKeywords: $
//=============================================================================//
#ifdef _WIN32
#pragma once
#endif

#ifndef SPIT_H
#define SPIT_H

#include "baseability.h"

#if defined( CLIENT_DLL )
#define CSpitAbility C_SpitAbility
#endif

//--------------------------------------------------------------------------------------------------------
class CSpitAbility : public CBaseAbility
{
public:
	DECLARE_CLASS( CSpitAbility, CBaseAbility );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CSpitAbility();
	~CSpitAbility();

	virtual void OnCreate( CTerrorPlayer *owner );
	virtual int GetButton( void ) const;
	virtual void ActivateAbility( void );
	virtual void UpdateAbility( void );
	virtual bool IsAbilityReadyToFire( void ) const;
	virtual bool IsActive( void ) const;

	virtual bool IsPredicted( void ) const { return true; }

	virtual void OnStunned( float duration );


#ifdef GAME_DLL
	Vector GetSpitSourcePosition( void );
#endif//GAME_DLL

#ifdef CLIENT_DLL 
	// For Hud Element
	virtual float GetTimerPercent( void ) const;
	virtual const char *GetTimerBaseTexture( void ) const;
	virtual const char *GetTimerProgressTexture( void ) const;
	virtual bool WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTarget ) const;
	virtual bool HasAbilityTarget( void ) const;
#endif

private:
	CNetworkVar( bool, m_bHasBeenActivated );
	CountdownTimer m_spitTimer;
};


#endif//SPIT_H