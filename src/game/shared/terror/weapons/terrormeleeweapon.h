//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Purpose: Weapon Base Melee 
//
//=============================================================================

#ifndef L4D_BASE_MELEE_H
#define L4D_BASE_MELEE_H
#ifdef _WIN32
#pragma once
#endif

#include "terrorweapon.h"
#include "npcevent.h"
#include "meleeweaponinfo.h"

#if defined( CLIENT_DLL )
#define CTerrorMeleeWeapon C_TerrorMeleeWeapon
#endif

#define FIRST_MELEE_DAMAGE_AE	AE_MELEE_DAMAGE_CENTER
#define LAST_MELEE_DAMAGE_AE	AE_MELEE_DAMAGE_NW

//=============================================================================
//
// Weapon Base Melee Class
//
class CTerrorMeleeWeapon : public CTerrorWeapon
{
public:

	DECLARE_CLASS( CTerrorMeleeWeapon, CTerrorWeapon );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

#if !defined( CLIENT_DLL ) 
	DECLARE_DATADESC();
#endif

	CTerrorMeleeWeapon();

	virtual bool CanBeSelected()								{ return true; }
	virtual bool ShouldDrawCrosshair( void )					{ return true; }
	virtual bool CanFidget( void )								{ return false; }
	virtual CSWeaponID GetWeaponID( void ) const				{ return WEAPON_MELEE; }
	virtual bool CanExtendHelpingHand( void ) const				{ return true; }

	virtual void Precache();
	virtual void Spawn();
	virtual void PrimaryAttack();
	virtual bool HasSecondaryMelee( void );
	virtual void SecondaryAttack( void );

#if defined( GAME_DLL )
	virtual void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
#endif

#if defined( CLIENT_DLL )
	CHudTexture const *GetSpriteActive( void ) const;
	CHudTexture const *GetSpriteInactive( void ) const;
#endif

	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo = NULL );

	virtual void ItemPostFrame( void );

	virtual char const *GetShootSound( int iIndex ) const;
	const char *GetViewModel( int viewmodelindex /* = 0  */ ) const;
	const char *GetWorldModel( void ) const;

	Activity GetPrimaryAttackActivity( CMeleeWeaponInfo *pInfo );
	Activity GetSecondaryAttackActivity( CMeleeWeaponInfo *pInfo );
	Activity GetViewmodelMeleeActivity( void );

	PlayerAnimEvent_t GetPlayerAnimEvent( CMeleeWeaponInfo *pInfo );

	melee_anim_t *GetMeleeAnimInfo();

	// Damage

	void RememberEntityAsHitThisSwing( IHandleEntity *pHandleEntity );
	bool WasEntityHitThisSwing( IHandleEntity *pHandleEntity );

	void ResetHitEntities( void );

	void SetMeleeWeaponInfoHandle( MELEE_WEAPON_INFO_HANDLE hInfo );
	MELEE_WEAPON_INFO_HANDLE GetMeleeWeaponInfoHandle( void ) const;
	CMeleeWeaponInfo *GetMeleeWeaponInfo( void ) const;

	// ONLY use this in GiveNamedItem()! ! !
	void SetMapScriptName( string_t strName )	{ m_strMapSetScriptName = strName; }

	virtual Activity WeaponTranslateMainActivity( Activity actDesired );
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponBaseShoveActivity();
	

	virtual Activity GetDeployActivity( void );

	// IResponseRulesWeaponSource
	virtual const char *GetResponseRulesWeaponName( void ) const;

public:	

	CTerrorWeaponInfo *m_pWeaponInfo;

protected:
	void StartMeleeSwing( CTerrorPlayer *pPlayer, bool bIsPrimaryAttack );
	void DoMeleeSwing( void );
	bool TestMeleeSwingCollision( const Vector &swingVector );

	float GetSwingYawForDirection( MeleeSwingDirection direction );
	float GetSwingPitchForDirection( MeleeSwingDirection direction );

	bool ShouldHitEntity( CBaseEntity *pVictim );

#if defined( GAME_DLL )
	float GetDamageForVictim( CBaseEntity *pVictim );
#endif

private:
	CTerrorMeleeWeapon( const CTerrorMeleeWeapon & ) {}

private:
	CNetworkVar( MELEE_WEAPON_INFO_HANDLE, m_hMeleeWeaponInfo );

	string_t	m_strMapSetScriptName;

	// a list of entities that we have hit already in this swing
	CUtlVector< IHandleEntity * > m_HitEntities;

	CNetworkVar( int, m_iNextPrimaryAttackIndex );
	CNetworkVar( int, m_iNextStrongAttackIndex );
	CNetworkVar( int, m_iNextSecondaryAttackIndex );

	CNetworkVar( bool, m_bInMeleeSwing );

	CNetworkVarEmbedded( CountdownTimer, m_meleeSwingTimer );

	Vector m_vecLastSwing;

	melee_anim_t	*m_pCurrentAttackAnim;

	float m_flCurrentSwingPercentage;

	CNetworkVar( float, m_flLastAttackTime );
};

//--------------------------------------------------------------------------------------------------------
inline Activity CTerrorMeleeWeapon::GetDeployActivity( void )
{
	return ACT_VM_DRAW;
}

inline CTerrorMeleeWeapon *ToTerrorMeleeWeapon( CBaseCombatWeapon *pWeapon )
{
	if ( !pWeapon )
		return NULL;

	return dynamic_cast< CTerrorMeleeWeapon * >( pWeapon );
}

#endif // L4D_BASE_MELEE_H
