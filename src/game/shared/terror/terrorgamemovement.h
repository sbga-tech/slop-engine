// TerrorGamemovement.h
// Player movement for Terror
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#ifndef TERROR_GAMEMOVEMENT_H
#define TERROR_GAMEMOVEMENT_H

#ifdef _WIN32
#pragma once
#endif

#include "cs_gamemovement.h"

#ifdef CLIENT_DLL
	#include "clientterrorplayer.h"
#else
	#include "terrorplayer.h"
#endif

class CTerrorGameMovement : public CCSGameMovement
{
public:
	DECLARE_CLASS( CTerrorGameMovement, CCSGameMovement );

	CTerrorGameMovement();

	virtual void ProcessMovement( CBasePlayer *pPlayer, CMoveData *pMove );	// entry point to gamemovement code
	virtual void WalkMove( void );
	virtual void WaterMove( void );
	virtual void CheckWaterJump( void );
	virtual void GetWaterCheckPosition( int waterLevel, Vector *pos );
	virtual bool LadderMove( void );
	virtual void AirMove( void );
	virtual void DecayPunchAngle( void );
	virtual void HandleDuckingSpeedCrop( void );
	virtual float GetMinGroundNormalZ( void ) const;
	virtual const Vector &GetPlayerViewOffset( bool ducked ) const;
	virtual void FinishUnDuck( void );
	virtual void FinishDuck( void );
	virtual void OnCrouchStart( void );
	virtual void UnblockPusher( CBasePlayer *pPlayer, CBaseEntity *pPusher );

	virtual void CheckParameters( void );
	virtual bool CheckJumpButton( void );
	virtual void CheckLungeButton( void );
	virtual void CheckFalling( void );
	virtual void HandleCustomCollision( const Vector& start, const Vector& end, trace_t *trace );
	virtual bool CanBeStuck( void );
	virtual bool OnLadder( trace_t &trace );
	// Determine if player is in water, on ground, etc.
	virtual void CategorizePosition( bool bStayOnGround = false );
	virtual void CategorizeGroundSurface( trace_t &pm );
	virtual void SetGroundEntity( trace_t *pm );
	virtual void PlayerRoughLandingEffects( float fvol );
	virtual void PlaySwimSound( void );
	virtual bool CanStayOnGround( void ) const;

	virtual void FullCustomMove( void );
	void LedgeMove( void );

	virtual unsigned int LadderMask( void ) const;

	void UpdatePosition( CTerrorPlayer *movingPlayer, const Vector &currentPosition, const Vector &idealDestination, float impassableSlope, Vector *velocity, trace_t *trace, ITraceFilter *filter, int mask, Vector *stepDir );
	virtual unsigned int PlayerSolidMask( bool brushOnly = false, CBasePlayer *testPlayer = NULL ) const;	///< returns the solid mask for the given player, so bots can have a more-restrictive set

protected:
	virtual ITraceFilter *LockTraceFilter( int collisionGroup );
	virtual void UnlockTraceFilter( ITraceFilter *&pFilter );


	virtual void CheckForLadders( bool wasOnGround );
	virtual void PlayerMove( void );
	virtual void CheckStacking( void );
	virtual float ClimbSpeed( void ) const;

	virtual float GetVelocityModifier( void );

private:

	bool TongueMove( void );	// returns true if tongue movement happened, false if normal movement should still happen
	void UpdatePosition( const Vector &idealDestination, float impassableSlope );
	void PlayerMovementTraceHull( const Vector &start, const Vector &end, const Vector &mins, const Vector &maxs, unsigned int solidMask, ITraceFilter *filter, trace_t *trace );
	void UpdateMinGroundNormalZ( void );

	float EstimateFallingDamage( void );	// returns estimated damage that the player will take from falling

#ifdef GAME_DLL
	enum LedgeGrabType
	{
		LEDGE_NOT_FOUND,
		LADDER_FOUND,
		LEDGE_FOUND,
		LEDGE_NOT_NEEDED,	// safe ground below...
	};
	LedgeGrabType CheckForLedge( const Vector& ledgeDir, float dropDistance, float grabHorizontalReach = 64.0f );
	void CheckForLedges( void );

	enum GrabType
	{
		GRAB_NONE,
		GRAB_LADDERS,
		GRAB_LEDGES,
		GRAB_ALL
	};
	GrabType m_grabType;
#endif

	void UpdateViewOffset( void );

	void AdjustPosture( const trace_t &originalTrace, const Vector &moveGoal, ITraceFilter *filter, bool isStepUpTrace );
	virtual bool CanPlayerSwim( void );
	void DoJump( Vector *lungeVector );	// normal jump if lungeVector is NULL
	int TryOtherPlayerMove( CTerrorPlayer *player, Vector& vecAbsOrigin, Vector& vecVelocity, Vector *pFirstDest = NULL, trace_t *pFirstTrace = NULL );

	CUtlVector< CBaseEntity * > m_touchedEntities;
	CUtlVector< CTerrorPlayer * > m_pushedPlayers;
	CTerrorPlayer *m_terrorPlayer;
	trace_t m_customCollisionTrace;
	float m_minGroundNormalZ;
#ifdef GAME_DLL
	CBaseCombatCharacter *m_movementCauser;
#endif
};

#endif // TERROR_GAMEMOVEMENT_H
