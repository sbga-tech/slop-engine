//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef TF_PLAYERANIMSTATE_H
#define TF_PLAYERANIMSTATE_H
#ifdef _WIN32
#pragma once
#endif

#if 0 

#include "convar.h"
#include "iplayeranimstate.h"
#include "base_playeranimstate.h"

#ifdef CLIENT_DLL
	class C_BaseAnimatingOverlay;
	class C_WeaponCSBase;
	#define CBaseAnimatingOverlay C_BaseAnimatingOverlay
	#define CWeaponCSBase C_WeaponCSBase
	#define CCSPlayer C_CSPlayer
#else
	class CBaseAnimatingOverlay;
	class CWeaponCSBase; 
	class CCSPlayer;
#endif


// When moving this fast, he plays run anim.
#define ARBITRARY_RUN_SPEED		175.0f

enum
{
	FIRESEQUENCE_LAYER = AIMSEQUENCE_LAYER,
	FIREFADESEQUENCE_LAYER,
	RELOADSEQUENCE_LAYER,
	RELOADALTSEQUENCE_LAYER,
	GRENADESEQUENCE_LAYER,
	FLINCHSEQUENCE_LAYER,
	FIDGETSEQUENCE_LAYER,
	TURNSEQUENCE_LAYER,
	GESTURESEQUENCE_LAYER,
	NUM_LAYERS_WANTED
};


enum PlayerAnimEvent_t
{
	PLAYERANIMEVENT_FIRE_GUN_PRIMARY=0,
	PLAYERANIMEVENT_FIRE_GUN_SECONDARY,
	PLAYERANIMEVENT_THROW_GRENADE,
	PLAYERANIMEVENT_JUMP,
	PLAYERANIMEVENT_RELOAD,
	PLAYERANIMEVENT_RELOAD_START,	///< w_model partial reload for shotguns
	PLAYERANIMEVENT_RELOAD_LOOP,	///< w_model partial reload for shotguns
	PLAYERANIMEVENT_RELOAD_END,		///< w_model partial reload for shotguns
	PLAYERANIMEVENT_MELEE,
	PLAYERANIMEVENT_MELEE_SWEEP,
	PLAYERANIMEVENT_MELEE_SHOVE,
	PLAYERANIMEVENT_MELEE_STRAIGHT,
	PLAYERANIMEVENT_MELEE_STOMP,
	PLAYERANIMEVENT_HEAL_SELF_START,
	PLAYERANIMEVENT_HEAL_FRIEND_START,
	PLAYERANIMEVENT_HEAL_INCAPACITATED_START,
	PLAYERANIMEVENT_HEAL_INCAPACITATED_ABOVE_START,
	PLAYERANIMEVENT_HEAL_END,
	PLAYERANIMEVENT_REVIVE_START,	// we are being revived, and should start standing up
	PLAYERANIMEVENT_REVIVE_CANCEL,	// we were being revived, but it was canceled and we should flop back down
	PLAYERANIMEVENT_REVIVE_END,		// we have been successfully revived
	PLAYERANIMEVENT_FLINCH_FRONT,
	PLAYERANIMEVENT_FLINCH_BACK,
	PLAYERANIMEVENT_TUG,
	PLAYERANIMEVENT_FIDGET,
	PLAYERANIMEVENT_PICKUP_ITEM,
	PLAYERANIMEVENT_DEPLOY,
	PLAYERANIMEVENT_HULK_THROW,
	PLAYERANIMEVENT_POUNCE_ATTACK,
	PLAYERANIMEVENT_GRENADE_HAULBACK,
	PLAYERANIMEVENT_GRENADE_HOLD_LOOP,
	PLAYERANIMEVENT_GRENADE_TOSS,
	PLAYERANIMEVENT_GRENADE_CANCEL,
	PLAYERANIMEVENT_ATTACK_CANCEL,
	PLAYERANIMEVENT_GESTURE,

	PLAYERANIMEVENT_COUNT
};


class ICSPlayerAnimState : virtual public IPlayerAnimState
{
public:
	// This is called by both the client and the server in the same way to trigger events for
	// players firing, jumping, throwing grenades, etc.
	// Returns the sequence started, if any.
	virtual int DoAnimationEvent( PlayerAnimEvent_t event, int nData = 0, int *newSequence = NULL, int *newLayer = NULL ) = 0;
	
	// Returns true if we're playing the grenade prime or the first part of the throw animation.
	virtual bool IsThrowingGrenade() = 0;

	// TERROR: returns true if we're playing the grenade throw follow-thru
	virtual bool IsPlayingGrenadeThrowAnim( void ) const = 0;

	// TERROR: returns true if we're healing
	virtual bool IsHealing( void ) const = 0;

	// TERROR: returns true if we're jumping
	virtual bool IsJumping( void ) const = 0;

	// TERROR: returns true if we have reached the idle phase of the incap anim
	virtual bool IsIncapAnimFinished( void ) const = 0;

	virtual bool IsClimbingLedge( void ) const = 0;

	virtual void GetAccumulatedMotion( Vector *delta ) const = 0;

	virtual void ClearAccumulatedMotion( void ) = 0;

	virtual bool ShouldHideWeapon( void ) const = 0;

	virtual void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options ) = 0;

	virtual void OnStaggerStart( void ) = 0;

	virtual void OnMainSequenceChanged( int sequence ) = 0;
};


// This abstracts the differences between CS players and hostages.
class ICSPlayerAnimStateHelpers
{
public:
	virtual CWeaponCSBase* CSAnim_GetActiveWeapon() = 0;
	virtual bool CSAnim_CanMove() = 0;
};

ICSPlayerAnimState* CreatePlayerAnimState( CBaseAnimatingOverlay *pEntity, ICSPlayerAnimStateHelpers *pHelpers, LegAnimType_t legAnimType, bool bUseAimSequences );

// If this is set, then the game code needs to make sure to send player animation events
// to the local player if he's the one being watched.
extern ConVar cl_showanimstate;

#endif 

#endif