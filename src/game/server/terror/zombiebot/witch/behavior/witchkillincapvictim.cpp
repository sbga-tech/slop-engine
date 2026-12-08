// WitchKillIncapVictim.cpp	
// The Witch has incapacitated her victim, and will now kill them
// Author: Michael Booth, May 2008

#include "cbase.h"

#include "activitylist.h"
#include "award.h"
#include "director.h"
#include "terrorplayer.h"
#include "music.h"

#include "zombiebot/infected/infectedstandingactivity.h"
#include "zombiebot/witch/witch.h"
#include "zombiebot/witch/behavior/witchkillincapvictim.h"
#include "zombiebot/witch/behavior/witchretreat.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar WitchDamagePerKillHit( "z_witch_damage_per_kill_hit", "30", FCVAR_CHEAT );
extern ConVar SurvivorIncapacitatedHealth;

//----------------------------------------------------------------------------------------------
WitchKillIncapVictim::WitchKillIncapVictim( CBaseEntity *victim )
{
	m_victim = victim;
}


//----------------------------------------------------------------------------------------------
/**
 * We can only get here if we've attacked and incapacited our victim.  Now we're going to finish them off.
 */
ZombieActionResult WitchKillIncapVictim::OnStart( Infected *me, ZombieAction *priorAction )
{
	ZombieBotBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );
	body->StartActivity( ACT_TERROR_WITCH_KILL_LOOP, IBody::MOTION_CONTROLLED_XY );

	me->EmitSound( "WitchZombie.Scream" );
	m_vocalTimer.Start( 1.0f );
	
	// rage face
	me->SetFlexWeight( "bite", 1.0f );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchKillIncapVictim::Update( Infected *me, float interval )
{
	IBody *body = me->GetBodyInterface();

	// if we lose our m_victim, retreat
	if ( m_victim.Get() == NULL )
	{
		AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch retreating after target lost.\n", me->entindex() ) );
		return ChangeTo( new WitchRetreat, "Victim became NULL" );
	}

	// If a smoker or charger moved our victim, respond by dropping back into attack behavior
	// and chasing them to their new location to resume scratching them.
	if ( me->GetRangeSquaredTo( m_victim ) > Square( 60.0f ) )
	{
		return Done( "Someone moved our victim" );
	}

	// look at our victim
	body->AimHeadTowards( m_victim, IBody::IMPORTANT );

	// orient our body to face our victim
	me->GetLocomotionInterface()->FaceTowards( m_victim->WorldSpaceCenter() );

#ifdef ENABLE_AWARD_LOGGING
	CTerrorPlayer *playerVictim = ToTerrorPlayer( m_victim.Get() );
#endif

	if ( !m_victim->IsAlive() )
	{
		// we have slain a Survivor - retreat!
		AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch retreating after slaying %s(%d).\n", me->entindex(), playerVictim->GetPlayerName(), playerVictim->GetUserID() ) );

		if ( me->IsOnFire() )
		{
			return Done( "Victim is dead, and I'm on fire" );
		}

		return ChangeTo( new WitchRetreat, "Retreating in horror from killing a Survivor" );
	}
		
	// stay angry
	Witch *witch = (Witch *)me;
	witch->ChangeRageLevel( 1.0f );

	// yell and holler
	if ( m_vocalTimer.IsElapsed() )
	{
		me->EmitSound( "WitchZombie.KillingFrenzy" );
		m_vocalTimer.Start( RandomFloat( 0.5f, 1.0f ) );
	}

	// stand still
	me->SetAbsVelocity( vec3_origin );

	// set animation state	
	if ( !body->IsActivity( ACT_TERROR_WITCH_KILL_LOOP ) )
	{
		body->StartActivity( ACT_TERROR_WITCH_KILL_LOOP, IBody::MOTION_CONTROLLED_XY );
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
void WitchKillIncapVictim::OnEnd( Infected *me, ZombieAction *nextAction )
{
	// stop any attacks in progress (ie: don't finish our swing as we die)
	me->RemoveGesture( ACT_TERROR_ATTACK );

	// lose rage face
	me->SetFlexWeight( "bite", 0.0f );
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchKillIncapVictim::OnAnimationEvent( Infected *me, animevent_t *event )
{
	if ( event->event == AE_ATTACK_HIT && m_victim != NULL )
	{
		float damage = WitchDamagePerKillHit.GetFloat();
		switch ( GetDifficulty() )
		{
		case DIFFICULTY_EASY:
			damage *= 0.5f;
			break;

		case DIFFICULTY_HARD:
			damage *= 2;
			break;

		case DIFFICULTY_IMPOSSIBLE:
			// Witches kill instead of incapping, but an incap could shoot her and aggro her, in which case
			// she does massive damage to the incap.
			damage = SurvivorIncapacitatedHealth.GetInt();
			break;
		}

		CTakeDamageInfo info( me, me, damage, DMG_SLASH );
		m_victim->TakeDamage( info );

		// hit fleshy victim
		m_victim->EmitSound( "WitchZombie.ShredVictim" );
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchKillIncapVictim::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchKillIncapVictim::OnShoved( Infected *me, CBaseEntity *pusher )
{
	// Stagger anyone who tries to bash a witch while she's working someone over
	CTerrorPlayer *player = ToTerrorPlayer( pusher );
	if ( player && !player->IsStaggering() )
	{
		player->OnStaggered( me->GetEntity() );
	}

	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
/**
 * Ordered to attack something
 */
ZombieEventDesiredResult WitchKillIncapVictim::OnCommandAttack( Infected *me, CBaseEntity *victim )
{
	// already attacking
	return TryToSustain();
}

