//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: base class for belt items, eg pills and adrenaline
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _BASE_BELT_ITEM_H_
#define _BASE_BELT_ITEM_H_

#ifdef _WIN32
#pragma once
#endif

#include "weapons/terrorweapon.h"
#include "util_shared.h"

#if defined( CLIENT_DLL )
#define CBaseBeltItem C_BaseBeltItem
#endif

class CBaseBeltItem : public CTerrorWeapon
{
public:
	DECLARE_CLASS( CBaseBeltItem, CTerrorWeapon );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#ifndef CLIENT_DLL
	DECLARE_DATADESC();
#endif

	CBaseBeltItem() {}

	virtual bool HasPrimaryAmmo( void );				// Returns true if weapon has ammo
	virtual bool CanBeSelected( void );

	virtual void Spawn( void );

	virtual void PrimaryAttack( void );					// do "+ATTACK"
	virtual void SecondaryAttack( void );				// do "+ATTACK2"
	virtual bool OnHit( trace_t &trace, const Vector &swingVector, bool firstTime );	// deals damage and plays hit effects.  returns true if this hit stops the swing.

	virtual void ItemPostFrame( void );					// called each frame by the player PostThink
	virtual bool CanExtendHelpingHand( void ) const;
	virtual bool CanFidget( void );

	virtual bool Deploy( void );
	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo = NULL );

	virtual void WeaponIdle( void );					// called when no buttons pressed

	virtual bool SendWeaponAnim( int iActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ) { return ACT_DEPLOY_GREN; }

	virtual bool CanUseOnSelf( CTerrorPlayer *pPlayer )	{ return true; }
	virtual void OnStartUse( CTerrorPlayer *pPlayer ) {}

	virtual float GetUseTimerDuration( void );

#ifndef CLIENT_DLL
	virtual void CompleteUse( CTerrorPlayer *pPlayer ) {}
#endif

private:
	CBaseBeltItem( const CBaseBeltItem & ) {}

	CNetworkVarEmbedded( CountdownTimer, m_UseTimer );
};

inline bool CBaseBeltItem::HasPrimaryAmmo( void )
{
	return true;
}

inline bool CBaseBeltItem::CanBeSelected( void )
{
	return true;
}


#endif // _BASE_BELT_ITEM_H_
