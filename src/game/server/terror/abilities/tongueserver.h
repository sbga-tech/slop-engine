// Tongue.h
// The Smoker ability to grab players with his tongue
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef TONGUE_SERVER_H
#define TONGUE_SERVER_H

#ifdef _WIN32
#pragma once
#endif

#include "abilities/tongue.h"

//-----------------------------------------------------------------------------------------------------------
class CTongue : public CBaseAbility
{
public:
	DECLARE_CLASS( CTongue, CBaseAbility );
	DECLARE_NETWORKCLASS(); 
	DECLARE_DATADESC();

	CTongue();
	virtual ~CTongue();

	virtual void OnCreate( CTerrorPlayer *owner );
	virtual void ActivateAbility();
	virtual void UpdateAbility();
	virtual bool HasAbilityTarget() const;
	virtual void OnTouch( CBaseEntity *other );
	virtual int GetButton( void ) const;
	virtual void OnButtonPressed( void );
	virtual bool IsAbilityReadyToFire( void ) const;
	virtual void OnOwnerLeaveActiveState( void );

	void State_Transition( TongueState newState );	// Cleanup the previous state and enter a new state.
	TongueState State_Get() const;				// Get the current state.
	float State_ElapsedTime( void ) const			// how long we've been in the current state
	{
		return m_playerStateDuration.GetElapsedTime();
	}

	Vector GetTonguePullDestination( bool bActual ) const;
	const Vector &GetTonguePullDestinationGround( void );
	void ResetTongueTimer( void ); // Some external events can break our connection, so they need to reset our targeting timer just like we would of if we had letGo
	bool IsTongueActive( void ) const;
	bool IsTongueThirdPerson( void ) const;
	void SnapTongueBackToMouth( void );

	virtual void OnTongueShot( CTerrorPlayer *shooter, float damage, const Vector &pos, const Vector &bulletDir );
	virtual void OnDestroy( void );
	virtual void AbilityDebug( const char *fmt, ... );
	virtual void AbilityDebug( CTerrorPlayer *victim, const char *fmt, ... );

	int GetNumSegments( void ) const;
	Vector GetSegmentStart( int segment ) const;
	Vector GetSegmentEnd( int segment ) const;

	//Used for VS achievement.
	Vector GetVictimOriginalPosition( void ) { return m_vVictimOriginalPosition; }
	
private:
	void UpdateAirChoke( void );	// Check to see if we can choke the victim right now
	bool UpdateGroundChoke( void );	// Check to see if we can choke the victim right now
	bool UpdateBend( void );		// Check to see if we need to bend or break the tongue now.  

	friend class SurvivorReplacement;
	friend class ZombieReplacement;
	virtual int ShouldTransmit( const CCheckTransmitInfo *pInfo );	// needs to be sent to tongue victim also
	void UpdateTongueTarget( void );						// The server is in charge of targeting, and will tell the client about it
	virtual void OnOwnerTakeDamage( const CTakeDamageInfo &info );
	void PrintDebugInfo( void );

	CTerrorPlayer *GetCurrentTongueTarget( void ) const;	// Client and server can ask who the current target is.
	CTerrorPlayer *GetCurrentTongueTipTarget( void ) const;	// Client and server can ask who the current flying-to target is.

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

	//-----------------------------------------------------------------------------------------------------------
	// Function table for each ability state.
	class CTongueStateInfo
	{
	public:
		const char *m_pStateName;

		void (CTongue::*pfnEnterState)();	// Init and deinit the state.
		void (CTongue::*pfnPreThink)();	// Do a PreThink() in this state.
		void (CTongue::*pfnLeaveState)( TongueState newState );
	};

	CNetworkVar( TongueState, m_tongueState );
	CTongueStateInfo *m_pCurStateInfo;				// This can be NULL if no state info is defined for m_iPlayerState.
	IntervalTimer m_playerStateDuration;			// how long we've been in the current state

	void State_Enter( TongueState newState );		// Initialize the new state.
	void State_Leave( TongueState newState );		// Cleanup the previous state.
	void State_PreThink();							// Update the current state.

	// Find the state info for the specified state.
	static CTongueStateInfo* State_LookupInfo( TongueState state );

	void OnEnterInMouthState( void );
	void OnUpdateInMouthState( void );
	void OnLeaveInMouthState( TongueState newState );

	void OnEnterMisfireState( void );
	void OnUpdateMisfireState( void );
	void OnLeaveMisfireState( TongueState newState );

	void OnEnterExtendingState( void );
	void OnUpdateExtendingState( void );
	void OnLeaveExtendingState( TongueState newState );

	void OnEnterAttachedToTargetState( void );
	void OnUpdateAttachedToTargetState( void );
	void OnLeaveAttachedToTargetState( TongueState newState );

	void OnEnterDroppingToGroundState( void );
	void OnUpdateDroppingToGroundState( void );
	void OnLeaveDroppingToGroundState( TongueState newState );

	float GetAbilityActivationDelay( void );

	bool TestBend( const Vector &end, const Vector &movementDir );
	CNetworkArray( Vector, m_bendPositions, MAX_TONGUE_BEND_POINTS );
	CNetworkVar( int, m_bendPointCount );				// total number of bend points

	CNetworkVector( m_tipPosition );

	// We need these in several places
	Vector m_smokerEyePositionZOnly;
	Vector m_targetEyePositionZOnly;

	Vector m_tongueVelocity;					// The tongue tip's current velocity, so we can fall realistically if we drop to the ground
	float m_tongueHealth;						// track damage to attached tongues so we can shoot them

	void UpdateStats( void );
	SurvivorCharacterType m_pulledSurvivor;
	SurvivorCharacterType m_hungSurvivor;

	Vector m_cachedDestination;
	Vector m_destinationGroundPos;

	Vector m_vVictimOriginalPosition; //Used for achievements.
};

#endif // TONGUE_SERVER_H
