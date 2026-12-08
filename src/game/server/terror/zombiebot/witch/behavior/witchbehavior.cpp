// WitchBehavior.cpp	
// Author: Michael Booth, September 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "zombiebot/witch/witch.h"
#include "witchbehavior.h"
#include "zombiebot/witch/behavior/witchidle.h"
#include "zombiebot/witch/behavior/witchburn.h"
#include "zombiebot/witch/behavior/witchattack.h"
#include "zombiebot/witch/behavior/witchdying.h"
#include "zombiebot/witch/behavior/witchwander.h"
#include "zombiebot/infected/infectedshoved.h"
#include "world.h"// for time of day.
#include "music.h"

#include "entityflame.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar witch_force_wander( "witch_force_wander", "0", FCVAR_CHEAT );


//----------------------------------------------------------------------------------------------
ZombieAction *WitchBehavior::InitialContainedAction( Infected *me )
{
	// Start wandering in the day time!
	if( witch_force_wander.GetBool() || IsTimeOfDayBetween( TIME_MORNING, TIME_DUSK ) )
	{
		return new WitchWander;
	}

	// Start sitting, sobbing.
	return new WitchIdle;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchBehavior::Update( Infected *me, float interval )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * Burning Witches makes them mad
 */
ZombieEventDesiredResult WitchBehavior::OnIgnite( Infected *me )
{
	CBaseEntity *fireStarter = NULL;

	if ( me && me->GetEffectEntity() )
	{
		CEntityFlame *flame = dynamic_cast< CEntityFlame * >( me->GetEffectEntity() );
		if ( flame )
		{
			fireStarter = flame->GetAttacker();
		}
	}

	if( fireStarter == NULL || !WitchAttack::IsValidEnemy( fireStarter ) )
	{
		// Still haven't figured out who ignited us. Probably hit by an incendiary bullet. 
		// Make the witch continue to chase her original harasser
		fireStarter = ( (Witch*)me )->GetHarasser();
	}

	// Witch moves slowly while on fire
	me->GetLocomotionInterface()->SetSpeedLimit( ZombieWitchSpeedInjured.GetFloat() );

	return TrySuspendFor( new WitchBurn( fireStarter ), RESULT_CRITICAL, "Caught on fire!" );
}


//----------------------------------------------------------------------------------------------
/**
 * Invoked when bot is damaged by something
 */
ZombieEventDesiredResult WitchBehavior::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	// stun the Witch if she's hit with an explosion
	float damageRatio = info.GetDamage() / ( info.GetMaxDamage() + 0.001f );
	if ( info.GetDamageType() & DMG_BLAST && damageRatio > 0.5f )
	{
		WitchLocomotion *mover = ( WitchLocomotion * )me->GetLocomotionInterface();
		
		if ( mover )
		{
			// Witch moves slowly after being hurt by explosion
			mover->SetSpeedLimit( ZombieWitchSpeedInjured.GetFloat() );
		}

		if ( info.GetInflictor() )
		{
			// look towards the new threat
			me->GetBodyInterface()->AimHeadTowards( info.GetInflictor(), IBody::IMPORTANT );
		}

		me->EmitSound( "WitchZombie.Rage" );
		return TrySuspendFor( new InfectedShoved( info.GetInflictor() ) );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Invoked when bot is killed
 */
ZombieEventDesiredResult WitchBehavior::OnKilled( Infected *me, const CTakeDamageInfo &info )
{
	return TryChangeTo( new WitchDying( info ), RESULT_DEATH );
}
