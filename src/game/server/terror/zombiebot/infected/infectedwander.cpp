// ZombieWanderBehavior.cpp	
// Infected wandering behavior
// Author: Michael Booth, April 2005
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "director.h"

#include "infected.h"
#include "infectedwander.h"

#include "infectedstanddazed.h"
#include "infectedattack.h"
#include "infectedalert.h"
#include "infectedshoved.h"
#include "infectedliedown.h"
#include "infectedsitdown.h"
#include "infectedblinded.h"
#include "infectedshamble.h"
#include "infectedflee.h"
#include "terrorfunctorutils.h"

#include "terrorplayer.h"
#include "zombiebot/witch/witch.h"

#include "particle_parse.h"

#include "director_session.h"
#include "director_survival.h"

#include "world.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar ZombieHearGunfireRange( "z_hear_gunfire_range", "200", FCVAR_CHEAT );
ConVar ZombieHearRunnerNearRange( "z_hear_runner_near_range", "500", FCVAR_CHEAT );
ConVar ZombieHearRunnerFarRange( "z_hear_runner_far_range", "750", FCVAR_CHEAT );

ConVar ZombieBrawlChance( "z_brawl_chance", "2", FCVAR_CHEAT );
ConVar ZombieAlertRange( "z_alert_range", "1000", FCVAR_CHEAT );

ConVar ZombieAttentionRangeSittingModifier( "z_attention_range_sitting_modifier", "0.35", FCVAR_CHEAT );
ConVar ZombieAttentionRangeLyingModifier( "z_attention_range_lying_modifier", "0.15", FCVAR_CHEAT );

ConVar ZombieMustWander( "z_must_wander", "0", FCVAR_CHEAT, "For testing.  0: default.  1: wandering zombies don't sit/lie down.  -1: wandering zombies always sit/lie down." );
ConVar ZombieForceAttackFromSoundRange( "z_force_attack_from_sound_range", "750", FCVAR_CHEAT );

ConVar ZombieStandStill( "z_stand_still", "0", FCVAR_CHEAT, "For testing.  0: default.  1: unalerted common infected will stand still instead of wandering, turning, sitting, etc." );

extern ConVar NavLyingDownPercent;

//----------------------------------------------------------------------------------------------
InfectedWander::InfectedWander( ZombieAction *initialAction )
{
	// optional initial action for debugging
	m_initialAction = initialAction;
}


//----------------------------------------------------------------------------------------------
/**
 * Create and return the Behavior's initial Action
 */
ZombieAction *InfectedWander::InitialContainedAction( Infected *me )
{
	// if we have a debug initial action, use it
	if ( m_initialAction )
	{
		return m_initialAction;
	}

	if ( ZombieStandStill.GetInt() > 0 )
	{
		return new InfectedStandDazed;
	}

	int value = RandomInt( 0, 100 );

	TerrorNavArea *pNavArea = me->GetLastKnownArea();
	if ( pNavArea && pNavArea->HasSpawnAttributes( TerrorNavArea::SPAWN_LYINGDOWN ) && ( value <  NavLyingDownPercent.GetInt() ) )
	{
		return new InfectedLieDown;
	}

	bool bAlwaysWander = false;

	if ( IsTimeOfDayBetween( TIME_MORNING, TIME_DUSK ) )
	{
		// No sitting or lying down in the daytime.
		bAlwaysWander = true;
	}

	if ( ZombieMustWander.GetInt() > 0 || TheDirector->GetSessionManager()->AreAnyLowViolenceClientsConnected() || bAlwaysWander )
	{
		return new InfectedStandDazed;
	}
	else if ( ZombieMustWander.GetInt() < 0 )
	{
		// forced to NOT wander
		return new InfectedSitDown;
	}

	if ( me->IsOutside() )
	{
		// prefer to wander outside
		if ( value < 5 )
		{
			return new InfectedLieDown;
		}
		else if ( value < 10 )
		{
			return new InfectedSitDown;
		}
	}
	else
	{
		// prefer to lay about inside
		if ( value < 15 )
		{
			return new InfectedLieDown;
		}
		else if ( value < 30 )
		{
			return new InfectedSitDown;
		}
	}

	return new InfectedStandDazed;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedWander::OnStart( Infected *me, ZombieAction *priorAction )
{
	me->SetIdleBodyGroupVariant( "Head", "Head" );

	ZombieBotBody *body = me->GetBodyInterface();
	if ( body )
	{
		body->SetArousal( IBody::NEUTRAL );
	}

	// if we were just alert, ignore alert friends for a bit to avoid
	// never-ending cascade of group alertness
	m_ignoreFriendsTimer.Start( RandomFloat( 8.0f, 12.0f ) );

	m_breatheTimer.Start( RandomFloat( 0.0f, 6.0f ) );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedWander::OnResume( Infected *me, ZombieAction *interruptingAction )
{
	// restart our wandering
	return ChangeTo( new InfectedWander );
}


//----------------------------------------------------------------------------------------------
float InfectedWander::GetAttentionModifier( Infected *me ) const
{
	if ( me->GetBodyInterface()->IsActualPosture( IBody::LIE ) )
	{
		return ZombieAttentionRangeLyingModifier.GetFloat();
	}
	else if ( !me->GetBodyInterface()->IsActualPosture( IBody::STAND ) )
	{
		return ZombieAttentionRangeSittingModifier.GetFloat();
	}

	return 1.0f;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedWander::Update( Infected *me, float interval )
{
	VPROF_BUDGET( "InfectedWander::Update", "NextBot" );

	ZombieBotVision *vision = me->GetVisionInterface();

	if ( IsAlerted() )
	{
		if ( m_alertTimer.IsElapsed() )
		{
#if 0
			// reaction time is up - become alert
			if( IsTimeOfDayBetween( TIME_MORNING, TIME_DUSK ) )
			{
				ClosestVisibleSurvivorScan closestSurvivor( me->GetAbsOrigin() );

				ForEachSurvivor( closestSurvivor );

				if( closestSurvivor.GetPlayer() != NULL && me->GetRangeSquaredTo( closestSurvivor.GetPlayer() ) > Square( 20.0f * 12.0f ) )
				{
					// Shamble
					return ChangeTo( new InfectedShamble() );
				}
			}
#endif

			return ChangeTo( new InfectedAlert( m_interestingSpot, InfectedAlert::HEARD_NOISE ) );
		}
	}
	else
	{
		// always attack if we are in the finale or survival mode
		if ( TheDirector->IsFinale() || TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() )
		{
			CTerrorPlayer *victim = TheDirector->GetTacticalServices()->GetRandomSurvivor();
			if ( victim )
			{
				BecomeAlert( me, victim->WorldSpaceCenter() );
			}
		}

		// recognizing enemies causes us to become alert
		if ( vision->GetPrimaryRecognizedThreat() )
		{
			BecomeAlert( me, vision->GetPrimaryRecognizedThreat()->EyePosition() );
		}
	}
	
	// make noise
	if ( m_breatheTimer.IsElapsed() )
	{
		m_breatheTimer.Start( RandomFloat( 4.0f, 6.0f ) );

		if( me->GetGender() == GENDER_CLOWN && RandomInt( 1, 100 ) < 50 )
		{
			// Squirt blood from my flower
			DispatchParticleEffect( "blood_spray_clown", PATTACH_POINT_FOLLOW, me, me->LookupAttachment( "flower" ) );
			me->EmitSound( "Blood.Spurt" );
		}

		if ( me->GetBodyInterface()->IsActualPosture( IBody::STAND ) )
		{
			me->Vocalize( "Zombie.Wander" );
		}
		else
		{
			me->Vocalize( "Zombie.Sleeping" );
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * If a Survivor hurts us, attack them
 */
ZombieEventDesiredResult InfectedWander::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	CBaseEntity *attacker = info.GetAttacker();
	if ( attacker )
	{
		if ( attacker->IsPlayer() )
		{
			CTerrorPlayer *player = ToTerrorPlayer( attacker );
			
			if ( player->IsOnASurvivorTeam() )
			{
				// someone attacked us - become alert
				if ( me->HasInfectedFlags( INFECTED_FLAG_FLEE ) )
				{
					return TryChangeTo( new InfectedFlee() );
				}
				else
				{
					if ( me->ReactToSurvivorContact() )
					{
						return TryChangeTo( new InfectedAlert( player->ActualEyePosition(), InfectedAlert::WAS_INJURED ) );		
					}
				}
			}
		}
		else 
		{
			INextBot *them = dynamic_cast< INextBot * >( attacker );
			if ( them )
			{
				// an infected slugged us - retaliate
				return TryChangeTo( new InfectedAttack( them->GetEntity() ) );
			}			
		}
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * If an excited friend bumps into us, become alert
 */
ZombieEventDesiredResult InfectedWander::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	if ( other && other->IsAlive() )
	{
		if ( other->IsPlayer() )
		{
			CTerrorPlayer *player = ToTerrorPlayer( other );

			if ( player->IsOnASurvivorTeam() )
			{
				// wake up - a survivor bumped into me!
				if ( me->HasInfectedFlags( INFECTED_FLAG_FLEE ) )
				{
					return TryChangeTo( new InfectedFlee() );
				}
				else
				{
					if ( me->ReactToSurvivorContact() )
					{
						return TryChangeTo( new InfectedAttack( player ) );
					}
				}
			}
			else
			{
				// get out of the way of PZs
				return TrySuspendFor( new InfectedShoved( other ) );
			}
		}
		else
		{
			INextBot *them = dynamic_cast< INextBot * >( other );
			if ( them )
			{
				IBody *body = them->GetBodyInterface();

				if ( them->GetEntity()->IsOnFire() || ( body && body->IsArousal( IBody::INTENSE ) ) )
				{
					// get out of the way
					return TrySuspendFor( new InfectedShoved( other ) );
				}
				else if ( m_ignoreFriendContactTimer.IsElapsed() )
				{
					// don't attack witches
					if ( RandomInt( 0, 100 ) < ZombieBrawlChance.GetInt() && dynamic_cast< Witch * >( them ) == NULL )
					{
						// dont touch me!
						return TryChangeTo( new InfectedAttack( them->GetEntity() ) );
					}
					else
					{
						// ignore bumps for a bit
						m_ignoreFriendContactTimer.Start( 3.0f );
					}
				}
			}
		}
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedWander::OnShoved( Infected *me, CBaseEntity *pusher )
{
	CTerrorPlayer *playerPusher = ToTerrorPlayer( pusher );
	
	// if a Survivor whacks us when we don't expect it, die
	if ( me->ShouldDoBashSideEffects() && playerPusher && playerPusher->IsOnASurvivorTeam() )
	{
		Vector to = playerPusher->GetAbsOrigin() - me->GetAbsOrigin();
		to.z = 0.0f;
		to.NormalizeInPlace();

		Vector forward = me->GetEntity()->BodyDirection2D();

		const float c45 = 0.7071f;
		float dotForward = DotProduct( to, forward );

		if ( me->GetBodyInterface()->IsActualPosture( IBody::LIE ) || dotForward < -c45 )
		{
			me->OnAmbushed( playerPusher );
		}
		else
		{
			// shoved from the front - stumble and then become alert
			ZombieAction *pNextAction = me->ReactToSurvivorContact() ? new InfectedAlert( pusher->GetAbsOrigin(), InfectedAlert::HEARD_NOISE ) : NULL;
			return TrySuspendFor( new InfectedShoved( pusher, pNextAction ) );
		}
	}
	else
	{
		if ( !me->GetBodyInterface()->IsActualPosture( IBody::LIE ) )
		{
			// stumble and then become alert
			ZombieAction *pNextAction = me->ReactToSurvivorContact() ? new InfectedAlert( pusher->GetAbsOrigin(), InfectedAlert::HEARD_NOISE ) : NULL;
			return TrySuspendFor( new InfectedShoved( pusher, pNextAction ) );
		}
	}
		
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Someone else has died
 */
ZombieEventDesiredResult InfectedWander::OnOtherKilled( Infected *me, CBaseCombatCharacter *victim, const CTakeDamageInfo &info )
{
	if ( true || IsAlerted() )
	{
		// we're already becoming alert by something else
		return TryContinue();
	}

	// did a fellow infected die nearby?
	if ( victim->GetTeamNumber() == TEAM_ZOMBIE && 
		 me->IsRangeLessThan( victim, GetAttentionModifier( me ) * ZombieAlertRange.GetFloat() ) )
	{
		if ( info.GetAttacker() && IsASurvivorTeam( info.GetAttacker()->GetTeamNumber() ) )
		{
			// ignore melee stealth kills unless they are very close
			const float noticeAmbushRange = 300.0f;
			if ( info.GetDamageType() == DMG_CLUB && me->IsRangeGreaterThan( victim, noticeAmbushRange ) )
			{
				return TryContinue();
			}

			if ( !me->IsHiddenByFog( victim ) )
			{
				if ( me->GetVisionInterface()->IsLineOfSightClearToEntity( victim ) )
				{
					// we noticed a friend die at a Survivor's hand - become alert
					if ( me->ReactToSurvivorVisibility() )
					{
						BecomeAlert( me, victim->WorldSpaceCenter() );
					}
				}
			}
		}
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * A sound has been emitted by something
 */
ZombieEventDesiredResult InfectedWander::OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys )
{
	// attack pipe bombs
	if ( keys && !me->HasInfectedFlags( INFECTED_FLAG_UNDISTRACTABLE ) )
	{
		KeyValues *reaction = keys->FindKey( "Reaction" );

		if ( reaction )
		{
			if ( ( FStrEq( "SeekAndDestroy", reaction->GetString() ) && me->IsRangeLessThan( source, ZombieForceAttackFromSoundRange.GetFloat() ) ) ||
				 FStrEq( "ChaseFromAnywhere", reaction->GetString() ) )
			{
				// an entity has emitted a sound that causes us to attack it
				if( source->GetParent() && ( source->GetParent()->GetGender() == GENDER_CLOWN || source->GetParent()->GetGender() == GENDER_JIMMY ) )
				{
					// The source is attached to a clown!  Or Jimmy Gibbs, holy crap!
					if( me->GetGender() == GENDER_CLOWN || !me->IsLineOfSightClear( source->GetParent() ) )
					{
						// Commons do not chase clowns they cannot see
						// Clowns do not chase themselves or other clowns.
						// Jimmy does not chase himself.
						return TryToSustain();
					}
				}

				return TryChangeTo( new InfectedAttack( source ), RESULT_IMPORTANT, "Heard a sound that forced me to attack its source" );
			}
		}
	}

	CTerrorPlayer *player = ToTerrorPlayer( source );
	if ( player && player->IsAlive() && player->IsOnASurvivorTeam() && me->ReactToSurvivorNoise() )
	{
		// crude "listening" for nearby gunfire
		if ( player->GetTimeSinceLastFiredWeapon() < 1.0f )
		{
			if ( me->GetRangeTo( player ) < GetAttentionModifier( me ) * ZombieHearGunfireRange.GetFloat() )
			{
				// someone fired their gun near enough to rouse me
				BecomeAlert( me, player->WorldSpaceCenter() );
				return TryContinue();
			}
		}

		// "listen" for running footfalls
		const float runningTime = 2.0f;
		if ( player->IsRunning() && player->GetRunningTime() > runningTime )
		{
			// TODO: Check travel distance here!

			if ( me->GetRangeTo( player ) < ZombieHearRunnerNearRange.GetFloat() )
			{
				// someone is running near me
				BecomeAlert( me, player->WorldSpaceCenter() );
				return TryContinue();
			}

			if ( me->GetRangeTo( player ) < ZombieHearRunnerFarRange.GetFloat() )
			{
				Vector to = player->GetAbsOrigin() - me->GetAbsOrigin();
				to.NormalizeInPlace();

				Vector vel = player->GetAbsVelocity();
				vel.NormalizeInPlace();

				const float twentyDegrees = 0.9396f;
				if ( DotProduct( to, vel ) < -twentyDegrees )
				{
					// someone is running at me
					BecomeAlert( me, player->WorldSpaceCenter() );
				}
			}
		}
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Ordered to attack something
 */
ZombieEventDesiredResult InfectedWander::OnCommandAttack( Infected *me, CBaseEntity *victim )
{
	if ( victim && victim->IsAlive() )
	{
		return TryChangeTo( new InfectedAttack( victim ) );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedWander::OnCommandString( Infected *me, const char *command )
{
	if ( FStrEq( "z_sit_down", command ) )
	{
		return TryChangeTo( new InfectedWander( new InfectedSitDown ) );
	}

	if ( FStrEq( "z_lie_down", command ) )
	{
		return TryChangeTo( new InfectedWander( new InfectedLieDown ) );
	}

	if ( FStrEq( "z_stand", command ) )
	{
		return TryChangeTo( new InfectedWander( new InfectedStandDazed ) );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Blinded by the light
 */
ZombieEventDesiredResult InfectedWander::OnBlinded( Infected *me, CBaseEntity *blinder )
{
	// become alert after blindness wears off
	Vector lookat = blinder ? blinder->WorldSpaceCenter() : me->WorldSpaceCenter();
	ZombieAction *pNextAction = me->ReactToSurvivorVisibility() ? new InfectedAlert( lookat, InfectedAlert::WAS_INJURED ) : NULL;
	return TryChangeTo( new InfectedBlinded( pNextAction, "Zombie.IgniteScream" ) );
}


//----------------------------------------------------------------------------------------------
/**
 * Become alert after a short reaction time delay
 */
void InfectedWander::BecomeAlert( Infected *me, const Vector &interestingSpot )
{
	if ( IsAlerted() )
	{
		return;
	}

	float reactionModifier = 1.0f;
	if ( me->GetBodyInterface()->IsActualPosture( IBody::LIE ) )
	{
		reactionModifier = 3.0f;
	}
	else if ( !me->GetBodyInterface()->IsActualPosture( IBody::STAND ) )
	{
		reactionModifier = 2.0f;
	}
	else if ( IsTimeOfDayBetween( TIME_MORNING, TIME_DUSK ) )
	{
		// React more quickly in daytime.
		reactionModifier = 0.5f;
	}


	m_alertTimer.Start( reactionModifier * RandomFloat( 0.3f, 1.0f ) );
	m_interestingSpot = interestingSpot;
}


