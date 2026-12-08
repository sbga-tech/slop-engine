// CarriedPropWeapon.cpp
// Copyright (c) 2008 Valve Corporation.

#include "cbase.h"
#include "carriedpropweapon.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
void CCarriedPropWeapon::Equip( CBaseCombatCharacter *pOwner )
{
	// Turn off glows when the prop become a view model
#ifdef GAME_DLL
	m_iGlowState = GlowProp()->GetGlowState();
#endif
	GlowProp()->SetGlowState( GLOWSTATE_OFF );

	BaseClass::Equip( pOwner );
}

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------------
bool CCarriedPropWeapon::DropCarriedProp( bool bThrow )
{
	CTerrorPlayer *pOwner = ToTerrorPlayer( GetOwner() );
	if ( !pOwner )
		return false;

	// Restore the glow state and drop the weapon
	GlowProp()->SetGlowState( m_iGlowState );

	CBaseCombatWeapon *pLastWeapon = pOwner->Weapon_GetLast();

	pOwner->DropWeapon( this, bThrow );

	if ( pLastWeapon )
	{
		pOwner->Weapon_Switch( pLastWeapon );
	}

	return true;
}
#endif

//--------------------------------------------------------------------------------------------------------
