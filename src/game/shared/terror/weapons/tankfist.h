// TankFist.h
// Definition of tank's fist weapon
// Author: Graham Smallwood, November 2005
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _WEAPON_HULKCLAW_H_
#define _WEAPON_HULKCLAW_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/claw.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
	#define CTankClaw C_TankClaw
#endif


//-----------------------------------------------------------------------------------------------------------
/**
 * The claw...
 */
class CTankClaw : public CClaw
{
public:
	DECLARE_CLASS( CTankClaw, CClaw );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CTankClaw();

	virtual void Precache( void );
	virtual void ItemPostFrame( void );					// called each frame by the player PostThink
	virtual void ItemBusyFrame( void );					// called each frame by the player PostThink

	virtual void PrimaryAttack( void );					// do "+ATTACK"
	virtual void SecondaryAttack( void );				// do "+ATTACK2"
	virtual Vector ShootPosition( void );
	virtual Vector GetPushDirection( CBaseEntity *struck, Vector swingVector );
	virtual void DoSwing( void );

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_TANK_CLAW; }
	virtual bool CanBeDropped( void ) const				{ return false; }
	virtual bool CanPlayerMove( void ) const;

	virtual bool HasSecondaryAttack( void )
	{
		return false;
	}

#ifdef CLIENT_DLL 
	virtual void DrawCrosshair();
#endif

protected:
	virtual Vector GetSwingForward( void );	// The center of our swing.  For most weapons, this is just our EyeForward
	virtual void TrySwing( float attackInterval, float swingDuration, float range, CBaseEntity *target );	// try to start a swing in PrimaryAttack/SecondaryAttack.  returns true if a swing starts.
	virtual bool OnHit( trace_t &trace, const Vector &swingVector, bool firstTime );	// deals damage and plays hit effects

#ifdef GAME_DLL
	virtual float GetPlayerDamage( CTerrorPlayer *struck ) const;
	virtual void OnPlayerHit( CTerrorPlayer *struck, bool didHitIncapacitate );
#endif

	virtual float SwingYawStart( void ) const;
	virtual float SwingYawEnd( void ) const;

private:
	CTankClaw( const CTankClaw & ) {}

#ifdef GAME_DLL
	float GetPushForce( CBaseEntity *struck, Vector swingVector );
#endif

	virtual void OnSwingStart( void );
	virtual void OnSwingEnd( bool hitAnything );
	virtual void OnWindupFinished( void );
	void SweepFist( const Vector &start, const Vector &end );

	void GroundPound( void );							///< Deal ground pound damage all at once instead of individual tracelines in DoSwing

	bool IsPhysicsTarget( CBaseEntity *entity ) const;

	CountdownTimer m_windupFinishedTimer;
	float m_swingDuration;
	float m_swingPitch;
	CNetworkVar( bool, m_isLowAttack );
	CNetworkVarEmbedded( CountdownTimer, m_lowAttackDurationTimer );
#ifdef GAME_DLL
	CUtlVector< EHANDLE > m_lowAttackTargets;
#endif
	Vector m_lastFistPos;
	bool m_didHitWorld;
	bool m_didHitSurvivor;
};

#endif // _WEAPON_HULKCLAW_H_
