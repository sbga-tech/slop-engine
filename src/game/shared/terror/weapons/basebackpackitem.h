//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _BASE_BACKPACK_ITEM_H_
#define _BASE_BACKPACK_ITEM_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/terrorweapon.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CBaseBackpackItem C_BaseBackpackItem
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#endif

//-----------------------------------------------------------------------------------------------------------
/**
* The first aid kit
*/
class CBaseBackpackItem : public CTerrorWeapon
{
public:
	DECLARE_CLASS( CBaseBackpackItem, CTerrorWeapon );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CBaseBackpackItem() {}

	virtual bool HasPrimaryAmmo( void );				// Returns true is weapon has ammo
	virtual bool CanBeSelected( void );

	virtual void Spawn( void );

	virtual void PrimaryAttack( void );					// do "+ATTACK"
	virtual void SecondaryAttack( void );
	virtual bool UseAction( void );
	virtual bool OnHit( trace_t &trace, const Vector &swingVector, bool firstTime );	// deals damage and plays hit effects.  returns true if this hit stops the swing.

	virtual void ItemPostFrame( void );					// called each frame by the player PostThink

	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo = NULL );
	virtual void Drop( const Vector &vecVelocity );

	virtual void WeaponIdle( void );					// called when no buttons pressed

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_NONE; }

	virtual bool SendWeaponAnim( int iActivity );
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_DEPLOY_GREN; }

	virtual bool CanExtendHelpingHand( void ) const;
	virtual bool CanFidget( void );

	bool IsPerformingAction( void ) const
	{
		return m_bPerformingAction;
	}

	virtual bool ShouldHideWeapon( void ) const;

#ifndef CLIENT_DLL

	void CompleteAction( void );
	void ResetActionProgress( void );

#endif

	enum BackpackItemActionType
	{
		PERFORM_ACTION_ON_SELF,
		PERFORM_ACTION_ON_OTHER
	};
	virtual CBaseEntity *GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType );

protected:

	enum BackpackItemActionTrigger
	{
		ACTION_TRIGGER_PRIMARY_ATTACK,
		ACTION_TRIGGER_SECONDARY_ATTACK,
		ACTION_TRIGGER_USE,
	};

	virtual bool ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target );
	virtual bool StartAction( BackpackItemActionType actionType, BackpackItemActionTrigger triggerType );
	virtual void OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration ) {}

	void StopAction( void );

	virtual float GetActionDuration( void ) { return 0.0f; }

#ifndef CLIENT_DLL
	void ActionUpdate( int iButtonState );

	virtual TerrorPlayerUseAction GetUseAction( void ) const { Assert(0); return USE_ACTION_NONE; }
	virtual int GetActionButtonMask( BackpackItemActionType actionType );

	virtual bool ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState );
	virtual void OnActionComplete( CTerrorPlayer *player, CBaseEntity *target ) {}
	virtual void OnStopAction( CTerrorPlayer *player ) {}
#endif

protected:
	CNetworkVar( bool, m_bPerformingAction );
	CountdownTimer m_actionTimer;							// when healing

	BackpackItemActionType m_actionType;

private:
	CBaseBackpackItem( const CBaseBackpackItem & ) {}
};

inline bool CBaseBackpackItem::HasPrimaryAmmo( void )
{
	return true;
}

inline bool CBaseBackpackItem::CanBeSelected( void )
{
	return true;
}

inline bool CBaseBackpackItem::CanFidget( void )
{
	return false;
}

#endif // _BASE_BACKPACK_ITEM_H_
