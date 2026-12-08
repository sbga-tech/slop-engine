//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#ifdef _WIN32
#pragma once
#endif

#ifndef SELFDESTRUCT_H
#define SELFDESTRUCT_H

#include "baseability.h"

#if defined( CLIENT_DLL )
#define CSelfDestruct C_SelfDestruct
#endif

//--------------------------------------------------------------------------------------------------------
class CSelfDestruct : public CBaseAbility
{
public:
	DECLARE_CLASS( CSelfDestruct, CBaseAbility );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CSelfDestruct();
	~CSelfDestruct();

	virtual void OnCreate( CTerrorPlayer *owner );
	virtual int GetButton( void ) const;
	virtual void ActivateAbility( void );
	virtual void UpdateAbility( void );
	virtual bool IsAbilityReadyToFire( void ) const;
	virtual bool IsActive( void ) const;

	virtual bool IsPredicted( void ) const { return true; }

#ifdef CLIENT_DLL 
	// For Hud Element
	virtual float GetTimerPercent( void ) const;
	virtual const char *GetTimerBaseTexture( void ) const;
	virtual const char *GetTimerProgressTexture( void ) const;
	virtual bool WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTarget ) const;
#endif

private:
	CNetworkVar( bool, m_bHasBeenActivated );
	CountdownTimer	m_TimerSelfDestruct;
};


#endif//SELFDESTRUCT_H