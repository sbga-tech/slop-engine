//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "weapon_csbase.h"
#include "weapons/item_vomitjar.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"

#ifndef CLIENT_DLL
#include "vomitjarprojectile.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


IMPLEMENT_NETWORKCLASS_ALIASED( Item_VomitJar, DT_Item_VomitJar )

BEGIN_NETWORK_TABLE( CItem_VomitJar, DT_Item_VomitJar )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CItem_VomitJar )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_vomitjar, CItem_VomitJar );
PRECACHE_WEAPON_REGISTER( weapon_vomitjar );


#ifndef CLIENT_DLL

BEGIN_DATADESC( CItem_VomitJar )
END_DATADESC()

//--------------------------------------------------------------------------------------------------------
void CItem_VomitJar::EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer )
{
	CVomitJarProjectile::Create( vecSrc, vecAngles, vecVel, angImpulse, pPlayer );
}

#endif	// !CLIENT_DLL


//--------------------------------------------------------------------------------------------------------
void CItem_VomitJar::SecondaryAttack( void )
{
	if ( IsPinPulled() || IsBeingThrown() )
		return;

	BaseClass::SecondaryAttack();
}


//--------------------------------------------------------------------------------------------------------
Activity CItem_VomitJar::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return BaseClass::GetWeaponFireActivity( animEvent, mainActivity );

	default:
		return ACT_INVALID;
	}
}


//--------------------------------------------------------------------------------------------------------
bool CItem_VomitJar::SendWeaponAnim( int iActivity )
{
	iActivity = TranslateViewmodelActivity( (Activity)iActivity );
	return BaseClass::SendWeaponAnim( iActivity );
}


//--------------------------------------------------------------------------------------------------------
Activity CItem_VomitJar::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_IDLE:
		return ACT_VM_IDLE_MOLOTOV;

	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_MOLOTOV;
	case ACT_VM_DEPLOY_MOLOTOV:
		return ACT_VM_DEPLOY_MOLOTOV_LAYER;

	case ACT_VM_PULLPIN:
		return ACT_VM_PULLPIN_MOLOTOV;
	case ACT_VM_PULLPIN_MOLOTOV:
		return ACT_VM_PULLPIN_MOLOTOV_LAYER;

	case ACT_VM_THROW:
		return ACT_VM_THROW_MOLOTOV;
	case ACT_VM_THROW_MOLOTOV:
		return ACT_VM_THROW_MOLOTOV_LAYER;

	case ACT_VM_MELEE:
		return ACT_VM_MELEE_MOLOTOV;
	case ACT_VM_MELEE_MOLOTOV:
		return ACT_VM_MELEE_MOLOTOV_LAYER;

	case ACT_VM_HELPINGHAND_EXTEND:
		return ACT_VM_HELPINGHAND_EXTEND_MOLOTOV;
	case ACT_VM_HELPINGHAND_EXTEND_MOLOTOV:
		return ACT_VM_HELPINGHAND_EXTEND_MOLOTOV_LAYER;
	case ACT_VM_HELPINGHAND_LOOP:
		return ACT_VM_HELPINGHAND_LOOP_MOLOTOV;
	case ACT_VM_HELPINGHAND_LOOP_MOLOTOV:
		return ACT_VM_HELPINGHAND_LOOP_MOLOTOV_LAYER;
	case ACT_VM_HELPINGHAND_RETRACT:
		return ACT_VM_HELPINGHAND_RETRACT_MOLOTOV;
	case ACT_VM_HELPINGHAND_RETRACT_MOLOTOV:
		return ACT_VM_HELPINGHAND_RETRACT_MOLOTOV_LAYER;

	case ACT_VM_ITEMPICKUP_EXTEND:
		return ACT_VM_ITEMPICKUP_EXTEND_MOLOTOV;
	case ACT_VM_ITEMPICKUP_EXTEND_MOLOTOV:
		return ACT_VM_ITEMPICKUP_EXTEND_MOLOTOV_LAYER;
	case ACT_VM_ITEMPICKUP_LOOP:
		return ACT_VM_ITEMPICKUP_LOOP_MOLOTOV;
	case ACT_VM_ITEMPICKUP_LOOP_MOLOTOV:
		return ACT_VM_ITEMPICKUP_LOOP_MOLOTOV_LAYER;
	case ACT_VM_ITEMPICKUP_RETRACT:
		return ACT_VM_ITEMPICKUP_RETRACT_MOLOTOV;
	case ACT_VM_ITEMPICKUP_RETRACT_MOLOTOV:
		return ACT_VM_ITEMPICKUP_RETRACT_MOLOTOV_LAYER;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}

//--------------------------------------------------------------------------------------------------------
