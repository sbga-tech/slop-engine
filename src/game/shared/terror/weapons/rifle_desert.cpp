//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: AssaultRifle alternate weapon, Desert Rifle
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/rifle_desert.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( Rifle_Desert, DT_Rifle_Desert )

BEGIN_NETWORK_TABLE( CRifle_Desert, DT_Rifle_Desert )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
	BEGIN_PREDICTION_DATA( CRifle_Desert )
		DEFINE_FIELD( m_flBurstShot1, FIELD_FLOAT ),
		DEFINE_FIELD( m_flBurstShot2, FIELD_FLOAT ),
		DEFINE_FIELD( m_flBurstResetTime, FIELD_FLOAT ),
	END_PREDICTION_DATA()
#else
	BEGIN_DATADESC( CRifle_Desert )
	END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_rifle_desert, CRifle_Desert );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_rifle_desert );

//--------------------------------------------------------------------------------------------------------
bool CRifle_Desert::Deploy( void )
{
	m_flBurstShot1 = 0;
	m_flBurstShot2 = 0;
	m_flBurstResetTime = 0;

	return BaseClass::Deploy();
}

//--------------------------------------------------------------------------------------------------------
void CRifle_Desert::PrimaryAttack( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	if ( !player->CanAttack() )
	{
		//DebugFireFailure( player, "!player->CanAttack()" );
		return;
	}

	// holstered weapon...
	if ( !IsWeaponVisible() )
	{
		//DebugFireFailure( player, "!IsWeaponVisible()" );
		return;
	}

	if ( m_flBurstResetTime > gpGlobals->curtime )
		return;

	if ( HelpingHandPrimaryAttack() )
	{
		return;
	}

#ifdef CLIENT_DLL
	//Msg( "(%.2f) CLIENT shot 1\n", gpGlobals->curtime );
#else
	//Msg( "(%.2f) SERVER shot 1\n", gpGlobals->curtime );
#endif

	FireBullet();
	float flFireRate = GetRateOfFire();
	m_flBurstShot1 = gpGlobals->curtime + flFireRate;
	m_flBurstShot2 = gpGlobals->curtime + flFireRate * 2;
	m_flBurstResetTime = gpGlobals->curtime + 0.35;

	m_flNextPrimaryAttack = m_flBurstShot1;
}

//--------------------------------------------------------------------------------------------------------
void CRifle_Desert::SecondaryAttack( void )
{
	BaseClass::SecondaryAttack();

	m_flBurstShot1 = 0;
	m_flBurstShot2 = 0;
	m_flBurstResetTime = 0;
}

//--------------------------------------------------------------------------------------------------------
void CRifle_Desert::ItemPostFrame()
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( player && player->CanAttack() )
	{
		if ( m_flBurstShot1 > 0 && m_flBurstShot1 < gpGlobals->curtime )
		{
#ifdef CLIENT_DLL
			//Msg( "(%.2f) CLIENT shot 2\n", gpGlobals->curtime );
#else
			//Msg( "(%.2f) SERVER shot 2\n", gpGlobals->curtime );
#endif
			FireBullet();
			m_flBurstShot1 = 0.0f;
		}

		if ( m_flBurstShot2 > 0 && m_flBurstShot2 < gpGlobals->curtime )
		{
#ifdef CLIENT_DLL
			//Msg( "(%.2f) CLIENT shot 3 (%.2f)\n", gpGlobals->curtime, m_flBurstShot2 );
#else
			//Msg( "(%.2f) SERVER shot 3\n", gpGlobals->curtime );
#endif
			FireBullet();
			m_flBurstShot2 = 0.0f;
		}
	}
	else
	{
		m_flBurstShot1 = 0;
		m_flBurstShot2 = 0;
		m_flBurstResetTime = 0;
	}

	BaseClass::ItemPostFrame();
}