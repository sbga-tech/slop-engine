//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "weapons/gnome.h"

#ifdef GAME_DLL
#include "director_challenge.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( Gnome, DT_Gnome )

BEGIN_NETWORK_TABLE( CGnome, DT_Gnome )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CGnome )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_gnome, CGnome );
PRECACHE_WEAPON_REGISTER( weapon_gnome );

acttable_t CGnome::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_GNOME,					false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_GNOME,			false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_GNOME,			false },
	{ ACT_WALK,								ACT_WALK_GNOME,					false },
	{ ACT_RUN,								ACT_RUN_GNOME,					false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_GNOME,			false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_GNOME,			false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_GNOME,			false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_GNOME,			false },
	{ ACT_WALK_CALM,						ACT_WALK_CALM_GNOME,			false },
	{ ACT_RUN_CALM,							ACT_RUN_CALM_GNOME,				false },
	{ ACT_JUMP,								ACT_JUMP_GNOME,					false },
};

IMPLEMENT_ACTTABLE( CGnome );

#ifdef GAME_DLL

BEGIN_DATADESC( CGnome )
END_DATADESC()

//--------------------------------------------------------------------------------------------------------
void CGnome::Spawn( void )
{
	BaseClass::Spawn();

	if ( TheDirector->GetChallengeMode()->VIPTarget() || TheDirector->GetChallengeMode()->HealingGnome() )
	{
		GlowProp()->SetGlowState( GLOWSTATE_ON );
	}
}

//--------------------------------------------------------------------------------------------------------
const char *CGnome::GetPropName( void ) const
{
	return "models/props_junk/gnome.mdl";
}

#endif

//--------------------------------------------------------------------------------------------------------
Activity CGnome::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_IDLE:
		return ACT_VM_IDLE_GASCAN;
	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_GASCAN;
	case ACT_VM_PULLPIN:
		return ACT_VM_PULLPIN_GASCAN;
	case ACT_VM_THROW:
		return ACT_VM_THROW_GASCAN;
	case ACT_VM_MELEE:
		return ACT_VM_MELEE_GASCAN;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}


//--------------------------------------------------------------------------------------------------------
Activity CGnome::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return ACT_MELEE_SWEEP_GNOME;

	default:
		return ACT_INVALID;
	}
}

//--------------------------------------------------------------------------------------------------------
Activity CGnome::GetDeployActivity( void )
{
	return ACT_VM_DEPLOY_GASCAN;
}

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------------
void CGnome::Equip( CBaseCombatCharacter *pOwner )
{
	if ( TheDirector->GetChallengeMode()->VIPTarget() )
	{
		CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer( pOwner );
		if ( pTerrorPlayer )
		{
			pTerrorPlayer->SetVIPTarget( true );
		}
	}
	else if ( TheDirector->GetChallengeMode()->HealingGnome() )
	{
		CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer( pOwner );
		if ( pTerrorPlayer )
		{
			pTerrorPlayer->SetGnomeHealTarget( true );
		}
	}

	BaseClass::Equip( pOwner );
}

//--------------------------------------------------------------------------------------------------
bool CGnome::DropCarriedProp( bool bThrow )
{
	if ( TheDirector->GetChallengeMode()->VIPTarget() )
	{
		CTerrorPlayer* pTerrorOwner = ToTerrorPlayer( GetOwnerEntity() );
		if ( pTerrorOwner )
		{
			pTerrorOwner->SetVIPTarget( false );
		}
	}
	else if ( TheDirector->GetChallengeMode()->HealingGnome() )
	{
		CTerrorPlayer* pTerrorOwner = ToTerrorPlayer( GetOwnerEntity() );
		if ( pTerrorOwner )
		{
			pTerrorOwner->SetGnomeHealTarget( false );
		}
	}

	if ( TheDirector->GetChallengeMode()->VIPTarget() )
	{
		// Don't let players throw the gnome so they're force to carry it forward
		bThrow = false;
	}

	return BaseClass::DropCarriedProp( bThrow );
}
#endif