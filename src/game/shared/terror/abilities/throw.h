// Throw.h
// The Hulk ability to spawn a physics object and throw it
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef THROW_H
#define THROW_H

#ifdef _WIN32
#pragma once
#endif

#include "baseability.h"

#if defined( CLIENT_DLL )
#define CThrow C_Throw
#else
struct animevent_t;
class CTankRock;
#endif


//-----------------------------------------------------------------------------------------------------------
class CThrow : public CBaseAbility
{
public:
	DECLARE_CLASS( CThrow, CBaseAbility );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CThrow();
	~CThrow();
	virtual void OnCreate( CTerrorPlayer *owner );
	virtual void ActivateAbility( void );
	virtual void UpdateAbility( void );
	virtual bool HasAbilityTarget( void ) const;
	virtual bool IsActive( void ) const;
	virtual void Precache( void );
	virtual bool IsAbilityReadyToFire( void ) const;

#ifdef CLIENT_DLL 
	// For Hud Element
	virtual const char *GetTimerBaseTexture( void ) const;
	virtual const char *GetTimerProgressTexture( void ) const;
#else
	virtual void OnStunned( float duration );
#endif

private:
	CountdownTimer m_activeTimer;		///< to let the Hulk yell when he throws
	CountdownTimer m_viewmodelAnimTimer;
#ifdef GAME_DLL
	bool m_bNeedToInitializeTimers;
	CountdownTimer m_projectileCreateTimer;
	CountdownTimer m_projectileReleaseTimer;
	CHandle< CTankRock > m_tankRock;
#endif
};

inline bool CThrow::IsActive( void ) const
{
	return !m_activeTimer.IsElapsed();
}


#endif // THROW_H
