//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef WEAPON_BASECSGRENADE_H
#define WEAPON_BASECSGRENADE_H
#ifdef _WIN32
#pragma once
#endif


#include "weapons/terrorweapon.h"


#ifdef CLIENT_DLL
	
	#define CBaseCSGrenade C_BaseCSGrenade

#endif


class CBaseCSGrenade : public CTerrorWeapon
{
public:
	DECLARE_CLASS( CBaseCSGrenade, CTerrorWeapon );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

	CBaseCSGrenade();

	virtual void	Precache();

	bool			Deploy();
	bool			Holster( CBaseCombatWeapon *pSwitchingTo );

	//--------------------------------------------------------------------------------------------------------
	virtual bool CanExtendHelpingHand( void ) const
	{
		if ( m_bRedraw || m_bPinPulled || m_isGoingToRoll || m_fThrowTime > 0.0f )
		{
			return false;
		}

		return BaseClass::CanExtendHelpingHand();
	}

	virtual void PrimaryAttack();
	virtual Activity WeaponTranslateMainActivity( Activity actDesired );
	virtual Activity GetGrenadePrimeActivity( Activity mainActivity );
	virtual Activity GetGrenadeThrowActivity( Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_DEPLOY_GREN; }

	bool			Reload();

	virtual void	ItemPostFrame();
	
	void			DecrementAmmo( CBaseCombatCharacter *pOwner );
	virtual void	StartGrenadeThrow();
	virtual void	ThrowGrenade();
	virtual void	DropGrenade();

	bool IsPinPulled() const;
	bool IsBeingThrown() const { return m_fThrowTime > 0; }

#ifdef GAME_DLL
	void GiveDefaultAmmo( void );
#endif

#ifndef CLIENT_DLL
	DECLARE_DATADESC();

	virtual bool AllowsAutoSwitchFrom( void ) const;

	int		CapabilitiesGet();
	
	// Each derived grenade class implements this.
	virtual void EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer );
#endif

protected:
	CNetworkVar( bool, m_bRedraw );	// Draw the weapon again after throwing a grenade
	CNetworkVar( bool, m_bPinPulled );	// Set to true when the pin has been pulled but the grenade hasn't been thrown yet.
	CNetworkVar( bool, m_bHoldingLoop );
	CNetworkVar( float, m_fThrowTime ); // the time at which the grenade will be thrown.  If this value is 0 then the time hasn't been set yet.
	CNetworkVar( bool, m_isGoingToRoll );	// true if player has right-clicked and will roll this grenade when released

private:
	CBaseCSGrenade( const CBaseCSGrenade & ) {}

#ifdef GAME_DLL
	bool m_hasGivenDefaultAmmo;
#endif
};


inline bool CBaseCSGrenade::IsPinPulled() const
{
	return m_bPinPulled;
}


#endif // WEAPON_BASECSGRENADE_H
