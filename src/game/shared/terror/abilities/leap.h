
#ifndef _LEAP_H_
#define _LEAP_H_

#ifdef _WIN32
#pragma once
#endif

#include "baseability.h"

#if defined( CLIENT_DLL )
#define CLeap C_Leap
#endif

//--------------------------------------------------------------------------------------------------------
class CLeap : public CBaseAbility
{
public:
	DECLARE_CLASS( CLeap, CBaseAbility );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CLeap();
	~CLeap();
	virtual void OnCreate( CTerrorPlayer *owner );
	virtual int GetButton( void ) const;
	virtual void ActivateAbility( void );
	virtual void UpdateAbility( void );
	virtual bool HasAbilityTarget( void ) const;
	virtual Vector *GetJumpVector( bool bForModify );
	virtual bool IsAbilityReadyToFire( void ) const;
	virtual bool IsActive( void ) const;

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
	virtual void OnTouch( CBaseEntity *pOther );
#endif

	void SetOverrideJumpDir( const Vector &vJumpDir ) { m_vJumpDirOverride = vJumpDir; }
	void ClearOverrideJumpDir() { m_vJumpDirOverride = vec3_origin; }

private:
	bool CanLeapAgain( void ) const;

	CNetworkVarEmbedded( CountdownTimer, m_leapAgainTimer );
	CNetworkVar( float, m_leapStartTime );
	CNetworkVar( Vector, m_queuedLeap );
	CNetworkVar( bool, m_isLeaping );	// DO NOT SET DIRECTLY. Use BeginLeap/EndLeap instead

	bool m_interrupted;

	void BeginLeap( void );
	void EndLeap( void );

	CountdownTimer m_cooldownTimer;
	bool m_didLeapIntoPlayer;
	bool m_didLeapIntoDoor;

	Vector m_vJumpDirOverride;

	CountdownTimer m_inAirTimer;
};

#endif
