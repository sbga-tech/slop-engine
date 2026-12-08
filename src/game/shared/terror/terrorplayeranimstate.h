//========= Copyright © 1996-2004, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
//=============================================================================
#ifndef TERRORPLAYERANIMSTATE_H
#define TERRORPLAYERANIMSTATE_H
#ifdef _WIN32
#pragma once
#endif

#include "convar.h"
#include "multiplayer_animstate.h"
#include "base_playeranimstate.h"

#if defined( CLIENT_DLL )
class C_TerrorPlayer;
#define CTerrorPlayer C_TerrorPlayer
#else
class CTerrorPlayer;
#endif

// ------------------------------------------------------------------------------------------------ //
// CPlayerAnimState declaration.
// ------------------------------------------------------------------------------------------------ //
class CTerrorPlayerAnimState : public CMultiPlayerAnimState
{
public:

	DECLARE_CLASS( CTerrorPlayerAnimState, CMultiPlayerAnimState );

	CTerrorPlayerAnimState( CTerrorPlayer *pPlayer );
	~CTerrorPlayerAnimState();

	virtual void ClearAnimationState();

	virtual void Update( float fEyeYaw, float fEyePitch );
	virtual void DoAnimationEvent( PlayerAnimEvent_t event, int nData = 0 );

	virtual void RestartMainSequence();
	virtual void ComputeMainSequence();

	virtual void ResetMainActivity();

	virtual Activity CalcMainActivity();

#ifdef GAME_DLL

	void UpdateChainsaw();

	Activity HandleActivity_Death();
	Activity HandleActivity_Spit();
	Activity HandleActivity_HitByCharger();
	Activity HandleActivity_CarriedByCharger();
	Activity HandleActivity_PummeledByCharger();		// I'm being pummeled
	Activity HandleActivity_SlammedIntoWall();			// Charger slammed me into a wall.
	Activity HandleActivity_SlammedIntoGround();		// '' '' ground
	Activity HandleActivity_PunchedByTank();
	Activity HandleActivity_PouncedByHunter();
	Activity HandleActivity_RiddenByJockey();
	Activity HandleActivity_TongueAttacked();
	Activity HandleActivity_Incapacitated();
	Activity HandleActivity_Falling();
	Activity HandleActivity_Ladders();
	Activity HandleActivity_Push();
	Activity HandleActivity_Stagger();
	Activity HandleActivity_Resurrection();

	Activity HandleActivity_Tank();
	Activity HandleActivity_Charging();
	Activity HandleActivity_Pouncing();
	Activity HandleActivity_Riding();
	Activity HandleActivity_Pummeling();			// I'm pummeling someone
	Activity HandleActivity_TongueAttack();
#endif

	bool	HandleMoving( Activity &idealActivity );
	bool	HandleJumping( Activity &idealActivity );
	bool	HandleSwimming( Activity &idealActivity ) { return false; }
	bool	HandleDucking( Activity &idealActivity );

	void ZeroLookYawAndPitch();
	void UpdateFootYaw();
	void ConvergeAngles( float fGoal, float fBias, float fRate, float fMaxRate, float dt, float& fCurrent );

	float GetLookRange();

	virtual void ComputePoseParam_AimPitch( CStudioHdr *pStudioHdr );
	virtual void ComputePoseParam_AimYaw( CStudioHdr *pStudioHdr );
	virtual void ComputePoseParam_MoveYaw( CStudioHdr *pStudioHdr );

	virtual Activity TranslateActivity( Activity actDesired );
	virtual Activity UnTranslateActivity( Activity actTranslated ) const;

	void  UpdateFidgeting();
	float CalculateLadderDismount();

	virtual float GetCurrentMaxGroundSpeed();

	float GetTurnRate();

	bool ShouldLockEyeYaw() const;
	bool ShouldForceFeetToEyes() const;
	bool ShouldAimQuickly();
	bool ShouldHideWeapon() const;
	bool ShouldLoopClientActivity( Activity activity ) const;

	bool IsMainActivityComplete() const;
	bool IsOnGround() const;
	bool IsOnLadder() const;
	bool IsDucking() const;

	bool IsDead() const;
	bool IsChainsawing() const;
	bool IsHealing() const;
	bool IsHitByCharger() const;
	bool IsPummeled() const;
	bool IsPounded() const;
	bool IsPunchedByTank() const;
	bool IsPouncedOn() const;
	bool IsJockeyRidden() const;
	bool IsTongueAttacked() const;
	bool IsCarriedByCharger() const;
	bool IsSlammedIntoGround() const;

	bool IsPouncing() const;
	bool IsRiding() const;
	bool IsCharging() const;
	bool IsPummeling() const;
	bool IsPounding() const;
	bool IsTonguing() const;
	bool IsTongueReelingIn() const;
	bool IsTongueAttacking() const;
	bool IsRockThrowing() const;
	bool IsTankClimbing() const;
	bool IsRaging() const;
	bool IsStaggering() const;

	bool IsHangingFromLedge() const;
	bool IsClimbingLedge() const;

	bool IsThrowingGrenade() const;

	virtual void GetAccumulatedMotion( Vector *delta ) const;
	virtual void ClearAccumulatedMotion( void );

	virtual float GetEyeYaw() { return m_flEyeYaw; }
	virtual float GetFeetYaw() { return m_flCurrentFeetYaw; }

	virtual void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );

	virtual void OnGestureStart( int iGestureSlot, Activity iGestureActivity, int iGestureSequence );
	virtual void OnGestureStop( int iGestureSlot );
	void HandleNetGesture( int gestureSlot, Activity gestureActivity );

#ifdef GAME_DLL
	void SetCustomSequence( int nSequence, float fCycle = 0.0f );
	int  GetCustomSequence();
	void CancelCustomSequence();

	bool IsPlayingCustomSequence() { return m_bCustomSequence; }

#endif

	float GetNormalizedPoseParameter( int iPoseParameter );

	void DebugShowAnimState( int entindex, CStudioHdr *pStudioHdr, bool bServer );

	void CheckDumpInternalState();
	void DumpInternalState();

protected:
	virtual int  GetGestureSequence( int iGestureSlot, Activity iGestureActivity, CBasePlayer *pPlayer );

private:

	CTerrorPlayer *m_pPlayer;

	float m_lastMotionAccumulationCycle;
	Vector m_accumulatedMotion;

	Vector2D m_vJockeyCurrentPoseParams;

	float m_flLastTurnTime;

	float m_flHeadYawSpeed;
	float m_flBodyYawSpeed;
	float m_flHeadPitchSpeed;
	float m_flBodyPitchSpeed;
	float m_flAimSpeedMultiplier;

	bool  m_bInAir;
	float m_flAirStartTime;

	bool m_bCustomSequence;

#ifdef GAME_DLL
	bool m_bDead;
	bool m_bHealing;
	bool m_bIsResurrecting;
	bool m_bHitByCharger;
	bool m_bPummeledByCharger;
	bool m_bSlammedIntoWall;
	bool m_bSlammedIntoGround;
	bool m_bPummelLanded;
	bool m_bPoundedByCharger;
	bool m_bCarriedByCharger;
	bool m_bPunchedByTank;
	bool m_bSpitting;
	bool m_bPouncedOn;
	bool m_bTongueAttacked;
	bool m_bChainsawStart;

	bool m_bPouncing;
	bool m_bRiding;
	bool m_bRidden;
	bool m_bTonguing;
	bool m_bCharging;
	bool m_bPummeling;
	bool m_bPounding;
	bool m_bTongueReelingIn;
	bool m_bTongueAttacking;
	int  m_iRockThrowType;
	int  m_iClimbType;
	int  m_iRageType;
	int  m_iStaggerType;

	bool			m_bFidgeting;
	CountdownTimer	m_fidgetTimer;
#endif

	CountdownTimer m_hideWeaponTimer;
};

CTerrorPlayerAnimState *CreateTerrorPlayerAnimState( CTerrorPlayer *pPlayer );

#if defined( CLIENT_DLL )
#undef CTerrorPlayer
#endif

#endif // TERRORPLAYERANIMSTATE_H
