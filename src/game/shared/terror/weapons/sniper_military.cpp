//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: l4d2 new sniper rifle
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "sniper_military.h"
#include "terrorgamerules.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_NETWORKCLASS_ALIASED( Sniper_Military, DT_Sniper_Military )

BEGIN_NETWORK_TABLE( CSniper_Military, DT_Sniper_Military )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CSniper_Military )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CSniper_Military )
END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_sniper_military, CSniper_Military );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_sniper_military );

acttable_t CSniper_Military::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_SNIPER_MILITARY,			false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_SNIPER_MILITARY,		false },
	{ ACT_RUN,								ACT_RUN_SNIPER_MILITARY,			false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_SNIPER_MILITARY,	false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_SNIPER_MILITARY,		false },
	{ ACT_WALK,								ACT_WALK_SNIPER_MILITARY,			false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_SNIPER_MILITARY,	false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_SNIPER_MILITARY,	false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_SNIPER_MILITARY,		false },
	{ ACT_WALK_CALM,						ACT_RUN_SNIPER_MILITARY,			false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_SNIPER_MILITARY,		false },
	{ ACT_JUMP,								ACT_JUMP_RIFLE,						false },
};

IMPLEMENT_ACTTABLE( CSniper_Military );

//--------------------------------------------------------------------------------------------------------
Activity CSniper_Military::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch( vmActivity )
	{
	case ACT_VM_PRIMARYATTACK:
		return ACT_VM_PRIMARYATTACK_LAYER;
	}

	// Skip base sniper rifle
	return CTerrorGun::TranslateViewmodelActivity( vmActivity );
}

//--------------------------------------------------------------------------------------------------------
Activity CSniper_Military::WeaponTranslateMainActivity( Activity actDesired )
{
	if ( IsOwnerZoomed() )
	{
		switch( actDesired )
		{
		case ACT_IDLE:
			return ACT_IDLE_SNIPER_MILITARYZOOMED;
		case ACT_CROUCHIDLE:
			return ACT_CROUCHIDLE_SNIPER_MILITARYZOOMED;
		case ACT_IDLE_INJURED:
			return ACT_IDLE_INJURED_SNIPER_MILITARYZOOMED;
		}
	}

	return BaseClass::WeaponTranslateMainActivity( actDesired );
}