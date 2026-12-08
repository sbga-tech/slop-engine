// WitchWander.cpp	
// Can't reach our attacker, so retreat to a safe place
// Author: Michael Booth, September 2006
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "activitylist.h"
#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "music.h"
#include "terrornav.h"

#include "zombiebot/infected/infected.h"
#include "zombiebot/witch/witch.h"
#include "zombiebot/witch/behavior/witchangry.h"
#include "zombiebot/witch/behavior/witchwander.h"
#include "zombiebot/witch/behavior/witchattack.h"
#include "zombiebot/infected/infectedblinded.h"
#include "terrorfunctorutils.h"
#include "soundent.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar z_witch_wander_hear_radius( "z_witch_wander_hear_radius", "72", FCVAR_CHEAT );
ConVar z_witch_wander_personal_space( "z_witch_wander_personal_space", "240", FCVAR_CHEAT );
ConVar z_witch_wander_personal_time( "z_witch_wander_personal_time", "10", FCVAR_CHEAT );

ConVar z_witch_wander_music_min_interval( "z_witch_wander_music_min_interval", "3.0", FCVAR_CHEAT );
ConVar z_witch_wander_music_max_interval( "z_witch_wander_music_max_interval", "20.0", FCVAR_CHEAT );
ConVar z_witch_wander_music_min_dist( "z_witch_wander_music_min_dist", "90000", FCVAR_CHEAT );
ConVar z_witch_wander_music_max_dist( "z_witch_wander_music_max_dist", "2000000", FCVAR_CHEAT );


#define WITCH_SLOW_WALK_SPEED 35.0f


class WanderingWitchPathCost : public IPathCost
{
public:
	WanderingWitchPathCost( INextBot *me )
	{
		m_me = me;
		m_mover = me->GetLocomotionInterface();

		CBaseCombatCharacter *pBCC = me->GetEntity();

		m_player = ToTerrorPlayer( pBCC );
	}

	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length ) const
	{
		TerrorNavArea *terrorArea = (TerrorNavArea *)area;

		// Do not break down walls
		if ( terrorArea->HasAttributes( TerrorNavArea::NAV_BREAKABLEWALL ) )
		{
			return -1.0f;
		}

		if ( terrorArea->HasSpawnAttributes( TerrorNavArea::SPAWN_NOTHREAT ) )
		{
			// Do not pass through areas marked NOTHREAT.
			return -1.0f;
		}

#if 0//DISABLE - This doesn't work because witches mark their OWN area damaging, and the areas around her. She can never path out of her area!
		// Do not pass through fire.
		if ( area->IsDamaging() )
		{
			return -1.0f;
		}
#endif//DISABLE

		// check if we can use this area
		if ( !m_mover->IsAreaTraversable( terrorArea ) )
		{
			return -1.0f;
		}

		if ( fromArea == NULL )
		{
			// first area in path, no cost
			return 0.0f;
		}
		else
		{
			// compute distance traveled along path so far
			float range;

			if ( ladder )
			{
				// Don't climb ladders while wandering.
				return -1;
			}
			else
			{
				float deltaZ = fromArea->GetZDeltaAtEdgeToArea( *area );

				if ( fabs( deltaZ ) > 16.0f )
				{
					// too high to jump, climb or walk off of
					return -1.0f;
				}

				// 'range' is cost of moving between these areas
				range = ( length > 0.0f ) ? length : (terrorArea->GetCenter() - fromArea->GetCenter()).Length();

				// Note using fsel rather than floating point compare to avoid penalties on 360 [7/28/2008 tom]
				// Made dropping down more expensive for wandering witches because it looks bad (sjb)
				deltaZ = fsel( deltaZ, deltaZ, deltaZ * 5.0f );

				// jumping up to ledges takes time - incur additional cost
				const float minClimb = 24.0f;
				const float costAtMaxClimb = 1.0f + 3.0f;
				deltaZ *= fsel( deltaZ - minClimb, costAtMaxClimb, 1.0f );

				// include between-area link cost
				float deltaZAbs = fabs( deltaZ );
				if( deltaZAbs > 3.0f )
				{
					range += deltaZAbs;
				}
			}

			float cost = range + fromArea->GetCostSoFar();

			return cost;
		}
	}

private:
	INextBot *m_me;
	CTerrorPlayer *m_player;
	ILocomotion *m_mover;
	float m_climbPreference;
};



//----------------------------------------------------------------------------------------------
CNavArea *WitchWander::FindWanderArea( Infected *me ) const
{
	CNavArea *wanderArea = NULL;

	// Collect all nav areas within 50 feet.
	NavAreaCollector collector;
	collector.m_area.EnsureCapacity( 1000 );

	SearchSurroundingAreas( me->GetLastKnownArea(), me->GetAbsOrigin(), collector, 960.0f );

	// Scramble the contents of the vector
	for( int i = 0 ; i < collector.m_area.Count() ; i++ )
	{
		int x = RandomInt( 0, collector.m_area.Count() - 1 );

		CNavArea *pSwap = collector.m_area[ x ];
		collector.m_area[ x ] = collector.m_area[ i ];
		collector.m_area[ i ] = pSwap;
	}

	// Try to pick one
	for( int i = 0 ; i < collector.m_area.Count() ; i++ )
	{
		TerrorNavArea *pCandidate = (TerrorNavArea*)collector.m_area[ i ];

		if( pCandidate != NULL && pCandidate != me->GetLastKnownArea() && !pCandidate->IsDamaging() && pCandidate->GetSizeX() >= 36.0f && pCandidate->GetSizeY() >= 36.0f )
		{
			if( fabs(pCandidate->GetCenter().z - me->GetAbsOrigin().z) <= 120.0f )
			{
				if( pCandidate != NULL && !pCandidate->HasSpawnAttributes( TerrorNavArea::SPAWN_NOTHREAT ) )
				{
					// Try to stay more-or-less on the same plane.
					return pCandidate;
				}
			}
		}
	}

	return wanderArea;
}


//----------------------------------------------------------------------------------------------
bool WitchWander::BuildWanderPath( Infected *me )
{
	// find a place
	CNavArea *wanderArea = FindWanderArea( me );

	// build a path there
	if ( wanderArea )
	{
		WanderingWitchPathCost cost( me );

		Vector vecDelta(0,0,0);

		vecDelta.x = RandomFloat( wanderArea->GetSizeX() * -0.25f, wanderArea->GetSizeX() * 0.25f );
		vecDelta.y = RandomFloat( wanderArea->GetSizeY() * -0.25f, wanderArea->GetSizeY() * 0.25f );

		if( m_wanderPath.Compute( me, wanderArea->GetCenter() + vecDelta, cost ) )
		{
			m_nNumFailures = 0;
			return true;
		}
	}

	m_nNumFailures++;
	m_wanderPath.Invalidate();

	if( m_nNumFailures > 10 )
	{
		Msg("Witch %d failing excessively!\n", me->entindex() );
	}

	return false;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchWander::OnStart( Infected *me, ZombieAction *priorAction )
{
	ZombieBotBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::NEUTRAL );
	body->SetDesiredPosture( IBody::STAND );

	m_vocalTimer.Start( 2.0f );
	m_retryTimer.Start( RandomFloat( 0.0f, 1.0f ) );

	m_musicTimer.Start( );

	m_NearbySurvivorTimer.Invalidate();

	m_nNumFailures = 0;

	m_hAggressionTarget = NULL;

	body->StartActivity( ACT_TERROR_WITCH_WANDER_IDLE );
	me->GetLocomotionInterface()->Stop();

	me->AddInfectedFlags( INFECTED_FLAG_WITCH_WANDERING );

	return Continue();
}

//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchWander::OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys )
{
	CTerrorPlayer *pPlayer = ToTerrorPlayer( source );

	if ( pPlayer && pPlayer->IsAlive() && pPlayer->IsOnASurvivorTeam() )
	{
		if( me->GetRangeSquaredTo( pPlayer ) <= Square( z_witch_wander_hear_radius.GetFloat() ) && me->IsLineOfSightClear( pPlayer->EyePosition() ) )
		{
			if( pPlayer->GetTimeSinceLastFiredWeapon() < 0.2f )
			{
				m_hAggressionTarget = source;
			}
		}
	}

	return TryContinue();
}

class WitchWanderMusic
{
public:
	WitchWanderMusic( int iEntIndex )
	{
		m_iEntIndex = iEntIndex;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->IsOnASurvivorTeam() )
		{
			// don't play alert music if warning music is playing
			// note: warning music should stop alert music through music system
			if( !player->GetMusic()->IsPlayingWWitchMusic())
			{
				player->GetMusic()->PlayMusic( "Event.WanderingWitch", m_iEntIndex, -1.0, false, true );
			}
		}
		return true;
	}
	int m_iEntIndex;
};

//----------------------------------------------------------------------------------------------
ZombieActionResult WitchWander::Update( Infected *me, float interval )
{
	static CountdownTimer m_masterMusicTimer;

	ILocomotion *mover = me->GetLocomotionInterface();
	IBody *body = me->GetBodyInterface();


	Witch *witch = (Witch *)me;

	if( m_hAggressionTarget.IsValid() )
	{
		// We are startled. Play an animation and then transition out of this behavior.
		if( !body->IsActivity( ACT_TERROR_WITCH_WANDER_ACQUIRE ) )
		{
			// Play the startled animation.
			bool bActivityStartSuccess = body->StartActivity( ACT_TERROR_WITCH_WANDER_ACQUIRE );
			if ( bActivityStartSuccess )
			{				
				m_wanderPath.Invalidate();
				mover->Stop();
				mover->Reset();
				me->SetAbsVelocity( vec3_origin );			
				me->EmitSound( "WitchZombie.Scream" );
			
				return Continue();
			}
		}
		else
		{
			// Wait for the animation to finish.
			if( me->IsSequenceFinished() )
			{
				if( m_hAggressionTarget.IsValid() && WitchAttack::IsValidEnemy( m_hAggressionTarget.Get() ) )
				{
					// Make sure nothing happened to our target in the meantime. 
					me->RemoveInfectedFlags( INFECTED_FLAG_WITCH_WANDERING );
					return SuspendFor( new WitchAttack( m_hAggressionTarget.Get() ), "Attacking Survivor that stayed close for too long" );
				}
			}

			return Continue();
		}		
	}

	// Make sure no survivors have stayed close to me for too long. Do this first because
	// we want control over the vocal timer.
	VisibleSurvivorsInRangeScan nearbySurvivor( me->GetAbsOrigin(), z_witch_wander_personal_space.GetFloat() );
	ForEachSurvivor( nearbySurvivor );
	CTerrorPlayer *pNearestSurvivor = nearbySurvivor.GetPlayer();
	if( pNearestSurvivor != NULL && me->GetRangeTo( pNearestSurvivor ) <= z_witch_wander_personal_space.GetFloat() )
	{
		// Someone is in my personal space. Start counting down if I haven't.
		if( !m_NearbySurvivorTimer.HasStarted() )
		{
			m_NearbySurvivorTimer.Start( z_witch_wander_personal_time.GetFloat() );
		}
		else if( m_NearbySurvivorTimer.IsElapsed() )
		{
			// Survivors have stayed too close for too long. Get Upset at the nearest one.
			m_hAggressionTarget = pNearestSurvivor;
		}
		else
		{
			body->AimHeadTowards( pNearestSurvivor, IBody::CRITICAL, 0.1f );

			float pose = 1.0f - m_NearbySurvivorTimer.GetRemainingRatio();
			witch->SetWanderRageLevel( pose );

			// Timer has started and is running here
			if( m_vocalTimer.IsElapsed() )
			{
				if( m_NearbySurvivorTimer.GetRemainingRatio() < 0.25f )
				{
					me->EmitSound( "WitchZombie.GrowlHigh" );
				}
				else if( m_NearbySurvivorTimer.GetRemainingRatio() < 0.5f )
				{
					me->EmitSound( "WitchZombie.GrowlMedium" );
				}
				else
				{
					me->EmitSound( "WitchZombie.GrowlLow" );
				}

				m_vocalTimer.Start( RandomFloat( 1.0f, 2.0f ) );
			}
		}
		// save for retrieval by music system
		me->SetWitchNearbySurvivorRatio( m_NearbySurvivorTimer.GetRemainingRatio() );
	}
	else
	{
		// Dirty the timer
		m_NearbySurvivorTimer.Invalidate();

		float flRage = witch->GetWanderRageLevel();
		if( flRage > 0.0f )
		{
			// Not especially timing-sensitive.
			flRage -= 0.1f;
		}
		if( flRage < 0 )
		{
			flRage = 0.0f;
		}

		witch->SetWanderRageLevel( flRage );

		// reset for music system
		me->SetWitchNearbySurvivorRatio( 1.0 );

		// Do some generic crying whilst wandering around.
		if ( m_vocalTimer.IsElapsed() )
		{
			me->EmitSound( "WanderWitchZombie.Despair" );
			const float time = RandomFloat( 4.0f, 6.0f );
			m_vocalTimer.Start( time );

			CSoundEnt::InsertSound( SOUND_DANGER, me->GetAbsOrigin(), 2048, time, me, SOUNDENT_CHANNEL_SCARY_ZOMBIE_UTTERANCE );
		}

		// set shorter wait time based on closest survivor
		float fClosestSq = nearbySurvivor.GetClosest();
		float time = RemapVal( fClosestSq, z_witch_wander_music_min_dist.GetFloat() , z_witch_wander_music_max_dist.GetFloat(), z_witch_wander_music_min_interval.GetFloat(), z_witch_wander_music_max_interval.GetFloat() );

		// Play some per witch music to all survivors
		if ( m_musicTimer.IsGreaterThen( time ) && m_masterMusicTimer.IsElapsed() && !m_NearbySurvivorTimer.HasStarted() )
		{
			WitchWanderMusic music( me->entindex() );
			ForEachTerrorPlayer( music );
			
			m_musicTimer.Start();

			// master timer is static for multiple witch case
			m_masterMusicTimer.Start( RandomFloat( 0.25 ));
		}
	}

	// update survivors "in witch space" list for aggro music
	for( int i = 0; i < nearbySurvivor.m_playersInRange.Count(); i++)
	{
		CTerrorPlayer *pPlayerInRange = nearbySurvivor.m_playersInRange[i];
		if( pPlayerInRange )
		{
			pPlayerInRange->GetMusic()->AddWitchInRange( me->GetRefEHandle() );
		}
	}
	for( int i = 0; i < nearbySurvivor.m_playersOutOfRange.Count(); i++)
	{
		CTerrorPlayer *pPlayerOutOfRange = nearbySurvivor.m_playersOutOfRange[i];
		if( pPlayerOutOfRange )
		{
			pPlayerOutOfRange->GetMusic()->RemoveWitchInRange( me->GetRefEHandle() );
		}
	}

	if ( !m_wanderPath.IsValid() )
	{
		if( !body->IsActivity(ACT_TERROR_WITCH_WANDER_IDLE) )
		{
			body->StartActivity( ACT_TERROR_WITCH_WANDER_IDLE );
			mover->Stop();
			me->SetAbsVelocity( vec3_origin );
		}

		if( m_retryTimer.IsElapsed() )
		{
			// try to build a path to a new wander spot.
			if( !BuildWanderPath( me ) )
			{
				m_retryTimer.Start( RandomInt( 3.0f, 6.0f ) );
			}
			else
			{
				// Start walking
				// Set this position to invalid, we'll start to maintain it as we move.
				m_vecLastPosition = vec3_origin;
			}
		}
	}
	else
	{
		assert( m_wanderPath.IsValid() );

		// follow our path
		m_wanderPath.Update( me );	

		// set animation state	
		if ( !mover->IsClimbingOrJumping() && !mover->IsUsingLadder() && mover->IsOnGround() )
		{	
			if( me->GetAbsOrigin() == m_vecLastPosition )
			{
				// We are walking in place for some reason. Give up.
				m_wanderPath.Invalidate();
				m_retryTimer.Start( RandomFloat( 1.0f, 2.0f ) );
			}
			else
			{
				m_vecLastPosition = me->GetAbsOrigin();
			}

			if (!body->IsActivity( ACT_TERROR_WITCH_WANDER_WALK ) )
			{
				body->StartActivity( ACT_TERROR_WITCH_WANDER_WALK );
				mover->SetSpeedLimit( WITCH_SLOW_WALK_SPEED );

				// Zap our stuck monitor.
				m_vecLastPosition = vec3_origin;
			}
		}
		else
		{
			// We're climbing or something. Stop doing the checks for whether we're stuck
			// in one place.
			m_vecLastPosition = vec3_origin;
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
void WitchWander::OnEnd( Infected *me, ZombieAction *nextAction )
{
	me->GetLocomotionInterface()->SetSpeedLimit( ZombieWitchSpeed.GetFloat() );
}

ZombieActionResult WitchWander::OnSuspend( Infected *me, ZombieAction *interruptingAction )
{
	me->GetLocomotionInterface()->SetSpeedLimit( ZombieWitchSpeed.GetFloat() );
	return Continue();
}

ZombieActionResult WitchWander::OnResume( Infected *me, ZombieAction *interruptingAction )
{
	me->AddInfectedFlags( INFECTED_FLAG_WITCH_WANDERING );
	m_wanderPath.Invalidate();
	m_retryTimer.Start( RandomFloat( 1.0f, 2.0f ) );
	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchWander::OnMoveToSuccess( Infected *me, const Path *path )
{
	m_retryTimer.Start( RandomFloat( 6.0f, 10.0f ) );
	m_wanderPath.Invalidate();
	me->GetLocomotionInterface()->Stop();
	IBody *body = me->GetBodyInterface();
	body->StartActivity( ACT_TERROR_WITCH_WANDER_IDLE );

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchWander::OnMoveToFailure( Infected *me, const Path *path, MoveToFailureType reason )
{
	if( !BuildWanderPath( me ) )
	{
		IBody *body = me->GetBodyInterface();
		m_wanderPath.Invalidate();
		me->GetLocomotionInterface()->Stop();
		body->StartActivity( ACT_TERROR_WITCH_WANDER_IDLE );
		m_retryTimer.Start( RandomFloat( 3.0f, 6.0f ) );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchWander::OnAnimationEvent( Infected *me, animevent_t *event )
{
	if ( event->event == AE_ATTACK_HIT )
	{
		// NULL means we can't hit any players - only non-player entities
		((Witch *)me)->DoAttack( NULL );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchWander::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	if ( other )
	{	
		if ( other->IsPlayer() && IsASurvivorTeam( other->GetTeamNumber() ) )
		{
			m_hAggressionTarget = other;
		}

		if ( IsBreakableEntity( other, false, IS_MOB_RUSH ) || 
			FClassnameIs( other, "prop_door*" ) || 
			FClassnameIs( other, "func_door*" ) )
		{
			// Try to build a different path.
			BuildWanderPath( me );
		}
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchWander::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	CTerrorPlayer *player = ToTerrorPlayer( info.GetAttacker() );

	if ( player && player->IsOnASurvivorTeam() && !IsInCommentaryMode() && !player->IsBot() )
	{
		// Cheat, don't let bots piss off witches. This is mainly for the case where the bot fires at another enemy
		// and the bullet passes through the original target and then strikes a witch (sjb)
		m_hAggressionTarget = player;
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult WitchWander::OnShoved( Infected *me, CBaseEntity *pusher )
{
	// keep on retreating
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
/**
* vomit on me
*/
ZombieEventDesiredResult WitchWander::OnHitByVomitJar( Infected *me, CBaseEntity *attacker )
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
/**
* Ordered to attack something
*/
ZombieEventDesiredResult WitchWander::OnCommandAttack( Infected *me, CBaseEntity *victim )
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


float WitchLocomotion::GetGroundAcceleration( void ) const 
{ 
	if ( m_speedLimit <= WITCH_SLOW_WALK_SPEED )
	{
		return 10.0f; 
	}

	return BaseClass::GetGroundAcceleration();
}

float WitchLocomotion::GetYawRate( void ) const 
{ 
	if ( m_speedLimit <= WITCH_SLOW_WALK_SPEED )
	{
		return 45.0f; 
	}

	return BaseClass::GetYawRate(); 
}

