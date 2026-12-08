// WitchDying.cpp	
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "zombiebot/witch/witch.h"
#include "witchdying.h"
#include "terrorfunctorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
WitchDying::WitchDying( const CTakeDamageInfo &info ) : InfectedDying( info )
{
	const CTerrorPlayer *pTerrorPlayer = dynamic_cast<CTerrorPlayer *>( info.GetAttacker() );
	m_iAttackerUserID = pTerrorPlayer ? pTerrorPlayer->GetUserID() : -1;
}


//----------------------------------------------------------------------------------------------
bool WitchDying::TryToStartDeathThroes( Infected *me )
{
	// If we're smacked by a hulk, ragdoll so we can be thrown
	CTerrorPlayer *attackingPlayer = ToTerrorPlayer( m_info.GetAttacker() );
	if ( attackingPlayer && attackingPlayer->IsA( ZOMBIE_TANK ) )
	{
		return false;
	}
	
	// if we're on fire, just ragdoll
	if ( me->IsOnFire() )
	{
		return false;
	}
	
	// ragdoll immediately if blasted by an explosion
	if ( m_info.GetDamageType() & DMG_BLAST )
	{
		return false;
	}

	// we need a body for death throes
	ZombieBotBody *body = me->GetBodyInterface();
	if ( !body )
		return false;

	if ( !body->IsArousal( IBody::INTENSE ) )
	{
		// just ragdoll if Witch is not in full attack mode
		return false;
	}

	Activity act;
	const float runningSpeed = 150.0f;
	if ( me->GetAbsVelocity().IsLengthGreaterThan( runningSpeed ) )
	{
		act = ACT_TERROR_DIE_WHILE_RUNNING;
		m_curve = RandomFloat( -70.0f, 70.0f );
	}
	else
	{
		act = ACT_TERROR_DIE_FROM_STAND;
		m_curve = 0.0f;
	}

	if ( !body->StartActivity( act, IBody::MOTION_CONTROLLED_XY | IBody::ACTIVITY_UNINTERRUPTIBLE ) )
	{
		return false;
	}
	
	// Success!  Don't ragdoll yet!
	m_info.SetDamageForce( vec3_origin );

	return true;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchDying::OnStart( Infected *me, ZombieAction *priorAction )
{
	bool bOneShotKill = false;

	// Some things take a living infected directly to WitchDying (infected headshots, witch grenade damage etc).
	// We still need an Event_Killed(), so death notices etc work.
	if ( me->m_lifeState == LIFE_ALIVE )
	{
		me->Event_Killed( m_info );
	}

	// Tell everybody that we were killed
	ZombieDeath deathNotice( me, ZOMBIE_WITCH );
	ForEachPlayer( deathNotice );

	// 
	// Determine whether the Witch was killed in one shot
	//
	const Witch *pWitch = dynamic_cast<Witch *>( me );

	// If the killing attacker was the only attacker and the time between first attack and killing attack is less than 50 ms, then she was killed in one shot.
	const float fFirstDamageTime = pWitch->GetFirstDamageTime();
	if ( pWitch && ( pWitch->GetAttackerList().Find( m_iAttackerUserID ) > -1 ) && ( 1 == pWitch->GetAttackerList().Count() ) && ( gpGlobals->curtime < ( 0.100f + fFirstDamageTime ) ) )
	{
		bOneShotKill = true;
	}

	// Dispatch a "witch_killed" event
	IGameEvent *event = gameeventmanager->CreateEvent( "witch_killed" );
	if ( event )
	{
		event->SetInt( "userid", m_iAttackerUserID );
		event->SetInt( "witchid", me->entindex() );
		event->SetBool( "oneshot", bOneShotKill );
		gameeventmanager->FireEvent( event );
	}

	if ( !TryToStartDeathThroes( me ) ) 
	{
		BecomeRagdoll( me );
	}

	// death cry
	me->EmitSound( "WitchZombie.Die" );

	return Continue();
}


