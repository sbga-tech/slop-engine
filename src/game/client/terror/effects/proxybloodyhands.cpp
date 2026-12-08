// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "functionproxy.h"
#include "clientterrorplayer.h"
#include "terrorviewmodel.h"

#include "imaterialproxydict.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
class CProxyBloodyHands : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );
};


//--------------------------------------------------------------------------------------------------------
bool CProxyBloodyHands::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CProxyBloodyHands::OnBind( void *pC_BaseEntity )
{
	if (!pC_BaseEntity)
		return;

	Assert( m_pResult );

	C_BaseEntity *pEntity = BindArgToEntity( pC_BaseEntity );
	C_TerrorPlayer *player = ToTerrorPlayer( pEntity );
	if ( player )
	{
		SetFloatResult( player->GetBloodyHandsPercent() );
		return;
	}

	// is it a ragdoll?
	C_ClientRagdoll *pRagdoll = dynamic_cast< C_ClientRagdoll * >( pEntity );
	if ( pRagdoll )
	{
		SetFloatResult( pRagdoll->m_bloodyHandsPercent );
		return;
	}

	// is it a viewmodel?
	CTerrorViewModel *pViewModel = dynamic_cast< CTerrorViewModel * > ( pEntity );
	if ( pViewModel )
	{
		C_TerrorPlayer *pOwner = ToTerrorPlayer( pViewModel->GetOwner() );

		float flPlayerPercent = 0.0f;
		float flWeaponPercent = 0.0f;

		// Hunters store their bloodiness in the player object
		if ( pOwner )
			flPlayerPercent = pOwner->GetBloodyHandsPercent();

		// Melee weapons store it in the weapon
		CTerrorWeapon *pWeapon = pViewModel->GetOwningTerrorWeapon();
		if ( pWeapon )
		{
			flWeaponPercent = pWeapon->GetBloodyWeaponPercent();
		}

		SetFloatResult( MAX( flPlayerPercent, flWeaponPercent ) );

		return;
	}

	// is it a weapon?
	CTerrorWeapon *pWeapon = dynamic_cast< CTerrorWeapon * >( pEntity );
	if ( pWeapon )
	{
		SetFloatResult( pWeapon->GetBloodyWeaponPercent() );
		return;
	}

	// All others get no blood! ( like weapon spawns )
	SetFloatResult( 0.0f );
}


//--------------------------------------------------------------------------------------------------------
EXPOSE_MATERIAL_PROXY( CProxyBloodyHands, BloodyHands );
