// ClientItemWeaponSpawn.cpp
// A usable entity that can spawn multiple copies of an item
// Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "clientitemweaponspawn.h"
#include "weapon_csbasegun.h"
#include "buy_presets/buy_presets.h"
#include "vgui_controls/controls.h"
#include "vgui/ilocalize.h"
#include "bot/shared_util.h"
#include "ammodef.h"
#include <ctype.h>
#include "iclientalphaproperty.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#ifdef CWeaponSpawn
#undef CWeaponSpawn
#endif

ConVar weapon_spawn_fade_distance( "weapon_spawn_fade_distance", "1000", 0, "Maximum visible distance of weapon spawns" );

//----------------------------------------------------------------------------
CStudioHdr *C_WeaponSpawn::OnNewModel( void )
{
	CStudioHdr *pHdr = BaseClass::OnNewModel();

	float flFadeDist = weapon_spawn_fade_distance.GetFloat();
	SetDistanceFade( flFadeDist * 0.75f, flFadeDist );

	return pHdr;
}

//----------------------------------------------------------------------------
C_BaseEntity::UseType C_WeaponSpawn::GetUseType( CBaseEntity *pActivator )
{
	if ( IsEffectActive( EF_NODRAW ) || IsDormant() )
	{
		return USE_DUPLICATE;
	}

	if ( !pActivator || !pActivator->IsPlayer() )
		return USE_DUPLICATE;

	CSWeaponID weaponID = (CSWeaponID)m_weaponID.Get();
	int maxAmmo = -1;
	CCSWeaponInfo *info = GetWeaponInfo( weaponID );
	if ( info && GetAmmoDef() )
	{
		maxAmmo = GetAmmoDef()->MaxCarry( info->iAmmoType, pActivator->MyCombatCharacterPointer() );
	}
	return GetUseTypeForWeapon( pActivator, weaponID, -1, maxAmmo, NULL, false );
}

UsePriorityType C_WeaponSpawn::GetUsePriority( CBaseEntity *pActivator )
{
	if ( IsEffectActive( EF_NODRAW ) || IsDormant() )
	{
		return USE_PRIORITY_LOW;
	}

	return USE_PRIORITY_NORMAL;
}


//--------------------------------------------------------------------------------------------------------
wchar_t *C_WeaponSpawn::GetUseString( CBaseEntity *pActivator )
{
	return L"";
}


//--------------------------------------------------------------------------------------------------------
int C_WeaponSpawn::ObjectCaps( void )
{
	if ( IsEffectActive( EF_NODRAW ) || IsDormant() )
	{
		return BaseClass::ObjectCaps();
	}

	return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE | FCAP_USE_IN_RADIUS;
}


//-----------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_WeaponSpawn, DT_WeaponSpawn, CWeaponSpawn)
	RecvPropInt( RECVINFO(m_weaponID) ),
END_RECV_TABLE()

//-----------------------------------------------------------------------------
class C_WeaponAmmoSpawn : public C_WeaponSpawn
{
public:
	DECLARE_CLASS( C_WeaponAmmoSpawn, C_WeaponSpawn );
	DECLARE_CLIENTCLASS();

	virtual bool InSameTeam( C_BaseEntity *other ) { return true; }

	virtual int ObjectCaps( void ) { return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE | FCAP_USE_IN_RADIUS; }
};

//-----------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_WeaponAmmoSpawn, DT_WeaponAmmoSpawn, CWeaponAmmoSpawn)
END_RECV_TABLE()


//-----------------------------------------------------------------------------
class C_WeaponScavengeItemSpawn : public C_WeaponSpawn
{
public:
	DECLARE_CLASS( C_WeaponScavengeItemSpawn, C_WeaponSpawn );
	DECLARE_CLIENTCLASS();
};

//-----------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_WeaponScavengeItemSpawn, DT_ScavengeItemSpawn, CWeaponScavengeItemSpawn)
END_RECV_TABLE()

//-----------------------------------------------------------------------------


class C_BaseUpgradeItem : public C_WeaponSpawn
{
public:
	DECLARE_CLASS( C_BaseUpgradeItem, C_WeaponSpawn );
	DECLARE_CLIENTCLASS();

	virtual UseType GetUseType( CBaseEntity *pActivator );

private:
	int m_iUsedBySurvivorsMask;
};

C_BaseEntity::UseType C_BaseUpgradeItem::GetUseType( CBaseEntity *pActivator )
{
	C_TerrorPlayer *pPlayer = ToTerrorPlayer( pActivator );
	if ( !pPlayer )
		return USE_NO_GLOW;

	SurvivorCharacterType character = pPlayer->GetCharacter();
	// have they used it already?
	if ( m_iUsedBySurvivorsMask & (1<<(int)character) )
		return USE_NO_GLOW;

	return BaseClass::GetUseType( pActivator );
}

//-----------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_BaseUpgradeItem, DT_BaseUpgradeItem, CBaseUpgradeItem)
	RecvPropInt( RECVINFO( m_iUsedBySurvivorsMask ) ),
END_RECV_TABLE()