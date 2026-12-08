// Tongue.h
// The Smoker ability to grab players with his tongue
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef TONGUE_CLIENT_H
#define TONGUE_CLIENT_H

#ifdef _WIN32
#pragma once
#endif

#include "abilities/tongue.h"

#define CTongue C_Tongue

//-----------------------------------------------------------------------------------------------------------
class C_Tongue : public C_BaseAbility
{
public:
	DECLARE_CLASS( C_Tongue, C_BaseAbility );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

	C_Tongue();
	virtual ~C_Tongue();

	virtual void OnCreate( C_TerrorPlayer *owner );
	virtual void ActivateAbility();
	virtual bool HasAbilityTarget() const;
	virtual int GetButton( void ) const;
	virtual void OnButtonPressed( void );
	virtual bool IsAbilityReadyToFire( void ) const;
	virtual bool Simulate( void );
	virtual void OnSetDormant( bool bDormant );
	virtual void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );
	virtual void UpdateOnRemove();

	TongueState State_Get() const;				// Get the current state.

	Vector GetTonguePullDestination( bool bActual ) const;
	const Vector &GetTonguePullDestinationGround( void );
	void ResetTongueTimer( void ); // Some external events can break our connection, so they need to reset our targeting timer just like we would of if we had letGo
	bool IsTongueActive( void ) const;
	bool IsTongueThirdPerson( void ) const;
	void SnapTongueBackToMouth( void );

	// For Hud Element
	virtual float GetTimerPercent() const;
	virtual const char *GetTimerBaseTexture( void ) const;
	virtual const char *GetTimerProgressTexture( void ) const;
	const Vector &GetForcedLookLocation( void ) const;

	// For crosshairs
	virtual bool WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTargets ) const;

private:
	void UpdateAirChoke( void );	// Check to see if we can choke the victim right now
	void UpdateGroundChoke( void );	// Check to see if we can choke the victim right now
	void UpdateBend( void );		// Check to see if we need to bend or break the tongue now.  

	C_TerrorPlayer *GetCurrentTongueTarget( void ) const;	// Client and server can ask who the current target is.
	C_TerrorPlayer *GetCurrentTongueTipTarget( void ) const;	// Client and server can ask who the current flying-to target is.

	float GetAbilityActivationDelay( void );

	CNetworkVar( int, m_tongueGrabStartingHealth );		// How much health I had when I grabbed someone.
	CNetworkVar( float, m_tongueHitRange );				// How far away the victim was when I grabbed him
	CNetworkVar( float, m_tongueHitTimestamp );			// And when did I hit him
	CNetworkVar( bool, m_tongueHitWasAmbush );			// And did I hit him from behind?
	CNetworkVar( float, m_tongueVictimDistance );		// How far away our victim is
	CNetworkVar( float, m_tongueVictimPositionTime );	// And when our victim was there
	CNetworkVar( float, m_tongueVictimLastOnGroundTime ); // Constantly updated when victim is on the ground to know when he was lifted up.

	CNetworkVar( CTerrorPlayerHandle, m_potentialTarget );	// The valid entity that we would shoot if we were to shoot right now.
	CNetworkVar( CTerrorPlayerHandle, m_currentTipTarget );	// The entity that our in-process, unattached tongue is homing in on
	CountdownTimer m_retrieveTongueTimer;		// Time we leave the tongue floppy before sucking it back up
	IntervalTimer m_victimStuckTimer;			// The running time that our tongue victim has been unable to move
	IntervalTimer m_tipOutOfLOSTimer;			// We can forgive being out of LOS for a moment before we give up.
	Vector m_tongueVictimPreviousPosition;		// We keep a running record of this so we can know which way to back up if we hit a wall and bend.

	CNetworkVar( TongueState, m_tongueState );

	Vector m_bendPositions[MAX_TONGUE_BEND_POINTS];
	CNetworkVar( int, m_bendPointCount );				// total number of bend points

	CNetworkVector( m_tipPosition );

	TongueState m_lastTongueState;
	CUtlReference<CNewParticleEffect> m_tongueParticleEffect[MAX_TONGUE_BEND_POINTS + 1];
	void UpdateParticles( void );
	void RemoveAllParticles( void );
	void DropParticlesToGround( void );

	Vector GetSegmentStart( int segment ) const;
	Vector GetSegmentEnd( int segment ) const;
	mutable Vector m_savedStart[MAX_TONGUE_BEND_POINTS + 1];
	mutable Vector m_savedEnd[MAX_TONGUE_BEND_POINTS + 1];

	Vector m_cachedDestination;
	Vector m_destinationGroundPos;
};

#endif // TONGUE_CLIENT_H
