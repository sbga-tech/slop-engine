// WitchIdle.cpp	
// Witch idle/calm behavior
// Author: Michael Booth, September 2006
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "activitylist.h"
#include "award.h"	// for witch-harassment debugging
#include "director.h"
#include "director_tactical.h"
#include "terrorplayer.h"
#include "soundent.h"

#include "zombiebot/witch/witch.h"
#include "zombiebot/witch/behavior/witchidle.h"
#include "zombiebot/witch/behavior/witchangry.h"
#include "zombiebot/witch/behavior/witchattack.h"
#include "zombiebot/infected/infectedshoved.h"
#include "zombiebot/infected/infectedblinded.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar ZombieWitchPersonalSpace( "z_witch_personal_space", "100", FCVAR_CHEAT );


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchIdle::OnStart( Infected *me, ZombieAction *priorAction )
{
	Witch *witch = (Witch *)me;

	// if we're not calm, go to Angry state to cool off
	if ( witch->GetRageLevel() > 0.0f )
	{
		return ChangeTo( new WitchAngry );
	}

	// relax
	AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch idle, clearing rage and harasser.\n", me->entindex() ) );
	witch->SetHarasser( NULL );

	ZombieBotBody *body = me->GetBodyInterface();
	if ( body )
	{
		body->SetArousal( IBody::NEUTRAL );
		if ( !body->StartActivity( (Activity)ACT_TERROR_WITCH_IDLE ) )
		{
			return ChangeTo( new WitchAngry );
		}
		body->SetDesiredPosture( IBody::SIT );
	}

	// just became calm, wait a few moments before crying
	m_vocalTimer.Start( 2.0f );

	// sad face
	me->SetFlexWeight( "presser", 1.0f );

	m_gunfireReactionTimer.Invalidate();
	m_gunman = NULL;

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchIdle::Update( Infected *me, float interval )
{
	Witch *witch = (Witch *)me;

	// hold still
	me->GetLocomotionInterface()->Stop();
	me->GetLocomotionInterface()->SetVelocity( vec3_origin );
	me->SetAbsVelocity( vec3_origin );

	// sob in despair
	if ( m_vocalTimer.IsElapsed() )
	{
		me->EmitSound( "WitchZombie.Despair" );
		const float time = RandomFloat( 4.0f, 6.0f );
		m_vocalTimer.Start( time );

		CSoundEnt::InsertSound( SOUND_DANGER, me->GetAbsOrigin(), 2048, time, me, SOUNDENT_CHANNEL_SCARY_ZOMBIE_UTTERANCE );
	}

	// survivors who get too close threaten us
	ZombieBotVision *vision = me->GetVisionInterface();
	CBaseEntity *threat = vision->GetPrimaryRecognizedThreat();
	float vocalDelay = 0.0f;

	if ( !threat )
	{
		if ( m_gunfireReactionTimer.HasStarted() && m_gunfireReactionTimer.IsElapsed() )
		{
			// we noticed someone firing their weapon nearby
			threat = m_gunman;
			m_gunfireReactionTimer.Invalidate();
		}

		if ( !threat )
		{
			CTerrorPlayer *player = TheDirector->GetTacticalServices()->GetClosestSurvivor( me->GetPosition() );

			if ( me->IsRangeLessThan( player, ZombieWitchPersonalSpace.GetFloat() ) && vision->IsLineOfSightClearToEntity( player ) )
			{
				// so close she can sense their presence
				threat = player;
			}
		}

		if ( threat )
		{
			// look towards the new threat
			me->GetBodyInterface()->AimHeadTowards( threat, IBody::IMPORTANT );

			me->EmitSound( "WitchZombie.Surprised" );
			vocalDelay = 1.0f;
		}
	}

	if ( threat )
	{
		float threatenRange = witch->IsHostileToMe( threat ) ? ZombieWitchThreatHostileRange.GetFloat() : ZombieWitchThreatNormalRange.GetFloat();

		if ( me->IsRangeLessThan( threat, threatenRange ) )
		{
			AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch set to Angry by %s(%d) for being too close.\n", me->entindex(), ToTerrorPlayer(threat) ? ToTerrorPlayer(threat)->GetPlayerName() : "entity", ToTerrorPlayer(threat) ? ToTerrorPlayer(threat)->GetUserID() : threat->entindex() ) );

			// start to get angry
			return ChangeTo( new WitchAngry( vocalDelay ) );
		}
	}

	if ( witch->GetRageLevel() > 0.0f )
	{
		return ChangeTo( new WitchAngry, "Increased Rage made me angry" );
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchIdle::OnResume( Infected *me, ZombieAction *interruptingAction )
{
	Witch *witch = (Witch *)me;

	// if we're not calm, go to Angry state to cool off
	if ( witch->GetRageLevel() > 0.0f )
	{
		return ChangeTo( new WitchAngry, "Resumed Idle while still mad" );
	}
	
	return Continue();
}


//----------------------------------------------------------------------------------------------
void WitchIdle::OnEnd( Infected *me, ZombieAction *nextAction )
{
	// end sad face
	me->SetFlexWeight( "presser", 0.0f );
}


//----------------------------------------------------------------------------------------------
/**
 * If a Survivor hurts us, attack them
 */
ZombieEventDesiredResult WitchIdle::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	Witch *witch = (Witch *)me;

	// stun the Witch if she's hit with a high-powered rifle shot to the head while calm
	const float stunDamage = 50.0f;
	if ( info.GetDamage() > stunDamage && ( info.GetDamageType() & DMG_BULLET ) && me->GetLastHitGroup() == HITGROUP_HEAD && WitchAttack::IsValidEnemy( info.GetAttacker() ) )
	{
		// ouch! maximum rage!
		witch->ChangeRageLevel( 1.0f );

		me->EmitSound( "WitchZombie.HeadShot" );
		AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch set to Attack after high-powered rifle headshot.\n", me->entindex() ) );
		return TrySuspendFor( new InfectedShoved( info.GetAttacker(), new WitchAttack( info.GetAttacker() ) ), RESULT_IMPORTANT, "Reacting to high-powered rifle headshot" );
	}

	CTerrorPlayer *pAttacker = ToTerrorPlayer( info.GetAttacker() );
	if ( pAttacker && WitchAttack::IsValidEnemy( pAttacker ) )
	{
		if ( !IsInCommentaryMode() || pAttacker->IsBot() )
		{
			AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch set to Attack by %s(%d) for hurting her.\n", me->entindex(), pAttacker->GetPlayerName(), pAttacker->GetUserID() ) );

			return TrySuspendFor( new WitchAttack( pAttacker ), RESULT_IMPORTANT, "Attacking Survivor that injured me" );
		}
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Something bumped into us
 */
ZombieEventDesiredResult WitchIdle::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Something tried to push us
 */
ZombieEventDesiredResult WitchIdle::OnShoved( Infected *me, CBaseEntity *pusher )
{
	if ( pusher &&
		WitchAttack::IsValidEnemy( pusher ) &&
		!(IsInCommentaryMode() && pusher->IsPlayer() && !((CBasePlayer *)pusher)->IsBot()) ) //let it slide for human players in commentary mode)
	{
		// don't touch me!
		AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch set to Attack by %s(%d) for shoving her.\n", me->entindex(), ToTerrorPlayer(pusher) ? ToTerrorPlayer(pusher)->GetPlayerName() : "entity", ToTerrorPlayer(pusher) ? ToTerrorPlayer(pusher)->GetUserID() : pusher->entindex() ) );
		return TrySuspendFor( new WitchAttack( pusher ), RESULT_IMPORTANT, "Someone shoved me!" );
	}
		
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Blinded by the light
 */
ZombieEventDesiredResult WitchIdle::OnBlinded( Infected *me, CBaseEntity *blinder )
{
	// witch is angry after being blinded...
	Witch *witch = (Witch *)me;
	witch->ChangeRageLevel( 1.0f );
	return TryChangeTo( new InfectedBlinded( new WitchAngry, "WitchZombie.GrowlHigh" ), RESULT_CRITICAL );
}

//----------------------------------------------------------------------------------------------
/**
* vomit on me
*/
ZombieEventDesiredResult WitchIdle::OnHitByVomitJar( Infected *me, CBaseEntity *attacker )
{
	Witch *witch = (Witch *)me;
	witch->ChangeRageLevel( 1.0f );

	if ( attacker &&
		WitchAttack::IsValidEnemy( attacker ) &&
		!(IsInCommentaryMode() && attacker->IsPlayer() && !((CBasePlayer *)attacker)->IsBot()) ) //let it slide for human players in commentary mode)
	{
		return TrySuspendFor( new WitchAttack( attacker ), RESULT_IMPORTANT, "Vomit thrown on me" );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchIdle::OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys )
{
	CTerrorPlayer *player = ToTerrorPlayer( source );

	if ( player && player->IsAlive() && player->IsOnASurvivorTeam() )
	{
		// crude "listening" for nearby gunfire
		if ( !m_gunfireReactionTimer.HasStarted() && player->GetTimeSinceLastFiredWeapon() < 1.0f )
		{
			if ( me->GetRangeTo( player ) < ZombieWitchThreatNormalRange.GetFloat() )
			{
				// someone fired their gun near enough to rouse me
				m_gunfireReactionTimer.Start( 0.4f );
				m_gunman = player;

				return TryContinue();
			}
		}
	}
		
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Ordered to attack something
 */
ZombieEventDesiredResult WitchIdle::OnCommandAttack( Infected *me, CBaseEntity *victim )
{
	// Witches should not aggro from IT or PanicEvent. No fun.
	// Only do so if we're already at full rage.
	Witch *witch = (Witch *)me;
	if ( witch->GetRageLevel() >= 1.f )
	{
		return TrySuspendFor( new WitchAttack( victim ), RESULT_IMPORTANT, "I was commanded to attack" );
	}

	return TryContinue();
}

