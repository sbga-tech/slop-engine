// WitchBurn.cpp	
// Witch behavior while on fire - go berzerk and attack everything
// Author: Michael Booth, October 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "activitylist.h"

#include "director.h"
#include "terrorplayer.h"
#include "music.h"

#include "zombiebot/witch/witch.h"
#include "zombiebot/witch/behavior/witchburn.h"
#include "zombiebot/witch/behavior/witchattack.h"
#include "zombiebot/infected/infectedshoved.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



//----------------------------------------------------------------------------------------------
WitchBurn::WitchBurn( CBaseEntity *fireStarter )
{
	m_fireStarter = fireStarter;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchBurn::OnStart( Infected *me, ZombieAction *priorAction )
{
	m_curve = RandomFloat( -40.0f, 40.0f );

	CBaseEntity *pFireStarter = m_fireStarter.Get();

	if ( me->IsAlive() &&
		(pFireStarter != NULL) && 
		WitchAttack::IsValidEnemy( m_fireStarter ) &&
		!(IsInCommentaryMode() && pFireStarter->IsPlayer() && !((CBasePlayer *)pFireStarter)->IsBot()) ) //let it slide for human players in commentary mode
	{
		return SuspendFor( new WitchAttack( m_fireStarter ), "Attacking person who caught me on fire" );
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * If this is being executed, we've had our revenge, and killed the player
 * who burned us.  Just writhe in the fire until we burn out now.
 */
ZombieActionResult WitchBurn::Update( Infected *me, float interval )
{
	ZombieBotBody *body = me->GetBodyInterface();
	if ( !body->IsActivity( ACT_TERROR_RUN_ON_FIRE ) )
	{
		body->StartActivity( ACT_TERROR_RUN_ON_FIRE, IBody::MOTION_CONTROLLED_XY );
	}

	// curve a bit while burning
	me->SetLocalAngles( me->GetLocalAngles() + QAngle( 0, m_curve * interval, 0 ) );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchBurn::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	// if we're here, our original attacker is dead/gone. just burn out.
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
/**
 * If we bump into someone, attack them
 */
ZombieEventDesiredResult WitchBurn::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	if ( other && other->IsPlayer() )
	{
		// knock actors away as we flail
		CTerrorPlayer *pPlayer = ToTerrorPlayer( other );
		if ( pPlayer )
			pPlayer->OnStaggered( me->GetEntity() );
	}
	
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchBurn::OnShoved( Infected *me, CBaseEntity *other )
{
	// knock the helpless burning witch around
	return TrySuspendFor( new InfectedShoved( other ) );
}


//----------------------------------------------------------------------------------------------
/**
 * Blinded!
 */
ZombieEventDesiredResult WitchBurn::OnBlinded( Infected *me, CBaseEntity *blinder )
{
	return TryToSustain();
}

//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchBurn::OnHitByVomitJar( Infected *me, CBaseEntity *attacker )
{
	return TryToSustain();
}
