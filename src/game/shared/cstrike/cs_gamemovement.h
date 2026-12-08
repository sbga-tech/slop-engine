//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#if !defined( CS_GAMEMOVEMENT_H )
#define CS_GAMEMOVEMENT_H

#ifdef _WIN32
#pragma once
#endif

#include "igamemovement.h"
#include "gamemovement.h"

#ifdef CLIENT_DLL
	#include "c_cs_player.h"
#else
	#include "cs_player.h"
#endif

enum PlayerAnimEvent_t;

class CCSGameMovement : public CGameMovement
{
public:
	DECLARE_CLASS( CCSGameMovement, CGameMovement );

	CCSGameMovement();

	virtual void ProcessMovement( CBasePlayer *pPlayer, CMoveData *pMove );
	virtual bool CanAccelerate();
	virtual bool CheckJumpButton( void );
	virtual void ReduceTimers( void );
	virtual void WalkMove( void );
	virtual void AirMove( void );
	virtual bool LadderMove( void );
	virtual void DecayPunchAngle( void );
	virtual void CheckParameters( void );

	// Ducking
	virtual void Duck( void );
	virtual void FinishUnDuck( void );
	virtual void FinishDuck( void );
	virtual bool CanUnduck();
	virtual void HandleDuckingSpeedCrop();
	virtual void OnCrouchStart( void ) {}

	virtual bool OnLadder( trace_t &trace );
	virtual float	LadderDistance( void ) const
	{
		if ( player->GetMoveType() == MOVETYPE_LADDER )
			return 10.0f;
		return 2.0f;
	}

	virtual unsigned int LadderMask( void ) const
	{
		return MASK_DEFAULTPLAYERSOLID & ( ~CONTENTS_PLAYERCLIP );
	}

	virtual float ClimbSpeed( void ) const;
	virtual float LadderLateralMultiplier( void ) const;

protected:

	bool HandleFastDuck( bool bEnterDuck );

	virtual void PlayerMove();

	virtual void CheckForLadders( bool wasOnGround );
	virtual unsigned int PlayerSolidMask( bool brushOnly = false, CBasePlayer *testPlayer = NULL ) const;	///< returns the solid mask for the given player, so bots can have a more-restrictive set

	void MaintainAutoDuckJump( void );
	void ComputeSpeeds( void );
	void ComputeAngles( void );
	virtual void CheckStacking( void );

	virtual float GetVelocityModifier( void );

	CCSPlayer *m_pCSPlayer;
};

#endif // CS_GAMEMOVEMENT_H
