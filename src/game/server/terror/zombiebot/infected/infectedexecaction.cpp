// InfectedExecAction.cpp	
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "activitylist.h"
#include "datacache/imdlcache.h"

#include "infected.h"
#include "infectedexecaction.h"
#include "infectedbehavior.h"
#include "terroractivities.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------
InfectedExecAction::InfectedExecAction( void )
{
}


//----------------------------------------------------------------------------------------
ZombieAction *InfectedExecAction::InitialContainedAction( Infected *me )
{
	return new InfectedBehavior;
}


//----------------------------------------------------------------------------------------
ZombieActionResult InfectedExecAction::Update( Infected *me, float interval )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
void SpawnGib( CBaseAnimating *me, const char *attachmentName, const char *modelName, const Vector &velocity )
{
	MDLCACHE_CRITICAL_SECTION();

	int modelIndex = modelinfo->GetModelIndex( modelName );
	int attachmentIndex = me->LookupAttachment( attachmentName );
	if ( modelIndex > 0 && attachmentIndex > 0 )
	{
		Vector position;
		QAngle angles;
		me->GetAttachment( attachmentIndex, position, angles );

		CPASFilter filter( me->WorldSpaceCenter() );
		te->PhysicsProp( filter, -1, modelIndex, 0, position, angles, velocity, 0, EF_NOSHADOW );
	}
}

ConVar z_minigun_atomize( "z_minigun_atomize", "0", FCVAR_NONE, "minigun should atomize zombies" );

//----------------------------------------------------------------------------------------------
/**
 * When bot is damaged by something
 */
ZombieEventDesiredResult InfectedExecAction::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	bool shouldGib = info.IsFatalBlastDamage();

	if ( info.GetDamageType() & ( DMG_BULLET | DMG_BUCKSHOT ) && info.GetDamage() >= me->GetHealth() )
	{
		CTerrorPlayer *pPlayer = ToTerrorPlayer( info.GetAttacker() );

		if ( pPlayer && pPlayer->IsOnASurvivorTeam() && pPlayer->IsUsingMountedGun() && z_minigun_atomize.GetBool() )
		{
			shouldGib = true;
		}
	}

	if ( shouldGib )
	{
		// break body into parts
		
		// Limb velocity is in the direction of the damage force, with a sane magnitude.  
		/*
		Vector limbVelocity = info.GetDamageForce() * 5.0f;

		me->SetDamagedBodyGroupVariant( "Head", "Head" );
		me->EmitSound( "Zombie.HeadlessCough" );
		int gibs = Infected::LIMB_HEAD;

		if ( RandomInt( 0, 100 ) > 50 )
		{
			me->SetDamagedBodyGroupVariant( "UpperBody", "LArm" );
			gibs |= Infected::LIMB_LEFT_ARM;
		}
		else
		{
			me->SetDamagedBodyGroupVariant( "UpperBody", "RArm" );
			gibs |= Infected::LIMB_RIGHT_ARM;
		}

		if ( RandomInt( 0, 100 ) > 50 )
		{
			me->SetDamagedBodyGroupVariant( "LowerBody", "LLeg" );
			gibs |= Infected::LIMB_LEFT_LEG;
		}
		else
		{
			me->SetDamagedBodyGroupVariant( "LowerBody", "RLeg" );
			gibs |= Infected::LIMB_RIGHT_LEG;
		}

		me->SetLimbGibs( gibs );
		me->SetLimbForce( limbVelocity );
		*/

		// we are gibbing ourselves, we might as well also die...
		me->m_iHealth = -1;

		me->BecomeRagdoll( info, info.GetDamageForce() );

		return TryDone( RESULT_CRITICAL );
	}

	if ( info.IsImpactDamage() )
	{
		// flinch from injury
		me->AddGesture( ACT_TERROR_FLINCH );
	}

	return TryContinue();
}


