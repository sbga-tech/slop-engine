// InfectedAttack.cpp	
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "animation.h"
#include "studio.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "activitylist.h"

#include "obstacle_pushaway.h"
#include "npcevent.h"
#include "eventlist.h"
#include "doors.h"
#include "basepropdoor.h"

#include "infected.h"
#include "infectedattack.h"

#include "nextbotpathfollow.h"
#include "nextbotutil.h"
#include "terrorplayer.h"
#include "director.h"
#include "director_tactical.h"
#include "zombiemanager.h"

#include "infectedwander.h"
#include "infectedalert.h"
#include "infectedchangeposture.h"
#include "infectedshoved.h"
#include "infectedbackoff.h"
#include "infectedblinded.h"
#include "infectedflee.h"

#include "hierarchy.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar ZombieForceAttackFromSoundRange;
extern ConVar ZombieDoorPoundDamage;
extern ConVar ZombieNoCull;
extern ConVar god;

ConVar ChaseLeadTime( "nb_chase_lead_time", "2.0", FCVAR_CHEAT );
ConVar ZombieMaxPathLength( "z_max_path_length", "5000", FCVAR_CHEAT );		// this is *path* length, not euclidean distance

ConVar ZombieAttackMinRange( "z_attack_min_range", "10", FCVAR_REPLICATED );
ConVar ZombieAttackMaxRange( "z_attack_max_range", "20", FCVAR_REPLICATED );
ConVar ZombieAttackOnTheRunRange( "z_attack_on_the_run_range", "35", FCVAR_REPLICATED );
ConVar ZombieAttackInterval( "z_attack_interval", "1", FCVAR_REPLICATED );
ConVar ZombieAttackChangeTargetRange( "z_attack_change_target_range", "100", FCVAR_REPLICATED );

ConVar ZombiePushAwayForce( "z_pushaway_force", "100", FCVAR_CHEAT, "How hard the infected shove non-IT Survivors out of their way to reach the IT victim" );
ConVar ZombieDebugCull( "z_debug_cull", 0, FCVAR_CHEAT );
static ConVar z_debug_stuck( "z_debug_stuck", 0, FCVAR_DEVELOPMENTONLY );

ConVar ZombieDestroyOnAttack( "z_destroy_on_attack", "0", FCVAR_CHEAT, "When an infected starts punching its victim, destroy it. Useful for demos." );
extern ConVar ZombiePreventBurrowing;

ConVar ZombieShoveFriendSpeed( "z_shove_friend_speed", "130", FCVAR_CHEAT );

ConVar z_attack_infected_it_damage( "z_attack_infected_it_damage", "10", FCVAR_CHEAT, "Damage done per claw hit by infected on other infected who are IT" );


//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
/**
 * Run them down
 */
class ChaseVictim : public ZombieAction
{
public:
	ChaseVictim( InfectedAttack *parent );

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual ZombieActionResult OnSuspend( Infected *me, ZombieAction *interruptingAction );
	virtual ZombieActionResult OnResume( Infected *me, ZombieAction *interruptingAction );
	virtual void OnEnd( Infected *me );

	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnAnimationEvent( Infected *me, animevent_t *event );
	virtual ZombieEventDesiredResult OnCommandAttack( Infected *me, CBaseEntity *victim );	// commanded to attack the victim

	virtual bool IsAbleToBlockMovementOf( const INextBot *botInMotion ) const	{ return !m_chasePath.IsValid(); }

	virtual const char *GetName( void ) const	{ return "ChaseVictim"; }

private:
	InfectedAttack *m_attackAction;
	
	InfectedChasePath m_chasePath;

	CountdownTimer m_attackTimer;
	CountdownTimer m_doorUseTimer;
	CountdownTimer m_rageTimer;
};


//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
/**
 * We lost our chase subject - stop running.
 */
class LostVictim : public ZombieAction
{
public:
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *prevAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	virtual ZombieActionResult OnResume( Infected *me, ZombieAction *interruptingAction );
	
	virtual ZombieEventDesiredResult OnAnimationActivityComplete( Infected *me, int activity );
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );

	virtual const char *GetName( void ) const	{ return "LostVictim"; }

private:
	CountdownTimer m_timer;
};


//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
/**
 * Hit them!
 */
class PunchVictim : public ZombieAction
{
public:
	PunchVictim( InfectedAttack *parent, CBaseEntity *target )
	{
		m_attackAction = parent;
		m_punchTarget = target;
	}

	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *prevAction );
	virtual ZombieActionResult Update( Infected *me, float interval );
	
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual ZombieEventDesiredResult OnAnimationEvent( Infected *me, animevent_t *event );
	virtual ZombieEventDesiredResult OnCommandAttack( Infected *me, CBaseEntity *victim );	// commanded to attack the victim

	virtual const char *GetName( void ) const	{ return "PunchVictim"; }

private:
	InfectedAttack *m_attackAction;
	CountdownTimer m_overkillTimer;
	IntervalTimer m_punchingDuration;
	CountdownTimer m_rageTimer;
	EHANDLE m_punchTarget;				// need separate target for breakables such as doors between us and our true victim
};

class ChangeSurvivorZombatMusicSuffix
{
public:
	ChangeSurvivorZombatMusicSuffix( char *pszNewSuffix )
	{
		m_pszNewSuffix = pszNewSuffix;
	}

	bool operator() ( CTerrorPlayer *pSurvivor )
	{
		pSurvivor->GetMusic()->SetCustomZombatSuffix( m_pszNewSuffix );
		return true;
	}

private:
	char *m_pszNewSuffix;
};

//----------------------------------------------------------------------------------------------
// Helper functions for the clown/jimmy
//----------------------------------------------------------------------------------------------
void CreateAttractGoal( Infected *me )
{
	// Don't create an attract goal if I'm part of a mob. We don't want to redirect all of the 
	// other mob members to follow us, we want them to go on and attack their intended victim.
	if( ( me->GetGender() == GENDER_CLOWN || me->GetGender() == GENDER_JIMMY ) && !me->HasInfectedFlags( INFECTED_FLAG_MOB_MEMBER ) )
	{
		CUtlVector<CBaseEntity *>vChildren;
		GetAllChildren( me, vChildren );

		if( vChildren.Count() < 1 )
		{
			CBaseEntity *pTarget = CreateEntityByName( "info_goal_infected_chase" );
			if ( pTarget )
			{
				DispatchSpawn( pTarget );
				Vector vecSrc = me->WorldSpaceCenter();
				pTarget->Teleport( &vecSrc, &vec3_angle, &vec3_origin );
				variant_t emptyVariant;
				pTarget->AcceptInput( "Enable", me, me, emptyVariant, 0 );
				pTarget->SetParent( me );

				if( !TheDirector->IsFinale() )
				{
					if ( me->GetGender() == GENDER_CLOWN )
					{
						// Don't play clown music over and over in the finale.
						ChangeSurvivorZombatMusicSuffix changeToClown( "clown" );
						ForEachSurvivor( changeToClown );
					}
				}
			}
		}
	}
}
void DestroyAttractGoal( Infected *me )
{
	if( ( me->GetGender() == GENDER_CLOWN ) || ( me->GetGender() == GENDER_JIMMY ) )
	{
		CUtlVector<CBaseEntity *>vChildren;
		GetAllChildren( me, vChildren );
		assert( vChildren.Count() <= 1 );
		for( int i = 0 ; i < vChildren.Count() ; i++ )
		{
			UTIL_Remove( vChildren[ i ] );
			ChangeSurvivorZombatMusicSuffix changeToNormal( "" );
			ForEachSurvivor( changeToNormal );
		}
	}
}

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
/**
 * ChaseVictim
 */
ChaseVictim::ChaseVictim( InfectedAttack *parent )
{
	m_attackAction = parent;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult ChaseVictim::OnStart( Infected *me, ZombieAction *priorAction )
{
	if( ( me->GetGender() == GENDER_CLOWN ) || ( me->GetGender() == GENDER_JIMMY ) )
	{
		// As a clown, when I start running around mad, I annoy other infected and they
		// follow me. So look and see if I have yet to create the info_infected_goal and 
		// create it if I have not.

		// Firstly, do not do this unless I'm going to run pretty far to get to my victim
		// otherwise we'll effectively pull off any commons that may be attacking right now.
		CBaseEntity *pVictim = m_attackAction->GetVictim();

		if( pVictim == NULL || me->GetRangeSquaredTo( pVictim ) > Square( 360.0f ) )
		{
			CreateAttractGoal( me );
		}
	}

	me->ClearImmobileStatus();
	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult ChaseVictim::Update( Infected *me, float interval )
{
	VPROF_BUDGET( "InfectedAttack::ChaseVictim::Update", "NextBot" );

	ZombieBotLocomotion *mover = me->GetLocomotionInterface();
	IBody *body = me->GetBodyInterface();
	IVision *vision = me->GetVisionInterface();

	CBaseEntity *victim = m_attackAction->GetVictim();

	// attack the IT victim, unless we are chasing a Pipe Bomb
	if ( !victim || !FClassnameIs( victim, "pipe_bomb*" ) )
	{
		CBaseCombatCharacter *vomitVictim = TheDirector->GetTacticalServices()->GetClosestCharacterWhoIsIT( me );
		if ( vomitVictim )
		{
			victim = vomitVictim;
		}
	}

	// if we lost our victim, we're done	
	if ( victim == NULL )
	{
		return ChangeTo( new LostVictim, "Victim pointer is NULL" );
	}

	// if our victim is dead, we're done
	if ( victim->MyCombatCharacterPointer() && !victim->IsAlive() )
	{
		return ChangeTo( new LostVictim, "Victim died" );
	}

	if ( !TheDirector->IsBackgroundMap() )
	{
		//
		// If I've been stuck for too long, cull me
		// We do this here so we don't get culled if we're banging on a door, etc.
		// We use Infected::IsImmobile() since the stuck duration of chasePath
		// gets reset every repath.
		//
		const float maxStuckTime = 3.0f;
		if ( !ZombieNoCull.GetBool() && me->IsImmobile() && me->GetImmobileDuration() > maxStuckTime )
		{
			TerrorNavArea *area = (TerrorNavArea *)me->GetLastKnownArea();
			if ( !area || !area->IsPotentiallyVisibleToSurvivorTeam() )
			{
				if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR ) )
				{
					if ( ZombieDebugCull.GetBool() || z_debug_stuck.GetBool() )
					{
						Vector victimPos = victim ? victim->GetAbsOrigin() : vec3_origin;
						Warning( "%3.2f: Culled stuck mob rusher at ( %g, %g, %g ), target at ( %g %g %g )\n", gpGlobals->curtime, me->GetAbsOrigin().x, me->GetAbsOrigin().y, me->GetAbsOrigin().z,
							victimPos.x, victimPos.y, victimPos.z );
						NDebugOverlay::Circle( me->GetAbsOrigin(), Vector( 1, 0, 0 ), Vector( 0, -1, 0 ), 5.0f, 255, 0, 0, 255, true, 60.0f );
						NDebugOverlay::Circle( victimPos, Vector( 1, 0, 0 ), Vector( 0, -1, 0 ), 5.0f, 255, 255, 0, 255, true, 60.0f );
						NDebugOverlay::Line( me->GetAbsOrigin(), victimPos, 255, 255, 255, true, 60.0f );
					}

					CTerrorPlayer *pTerrorPlayerVictim = ToTerrorPlayer( victim );
					if ( pTerrorPlayerVictim && pTerrorPlayerVictim->IsIT() )
					{
						// We're nuking someone who was trying to attack the IT, so increase the pending mob count to compensate
						TheZombieManager->SetPendingMobCount( TheZombieManager->GetPendingMobCount() + 1 );
					}

					// If Jimmy gets deleted because he's stuck, make another one
					if ( me->GetGender() == GENDER_JIMMY )
					{
						TheZombieManager->SetJimmySpawned( false );
					}

					// I am not visible to the Survivors
					// remove me
					UTIL_Remove( me );

					return Done();
				}
				else
				{
					if ( z_debug_stuck.GetBool() )
					{
						Vector victimPos = victim ? victim->GetAbsOrigin() : vec3_origin;
						Warning( "%3.2f: Stuck mob rusher at ( %g, %g, %g ), target at ( %g %g %g )\n", gpGlobals->curtime, me->GetAbsOrigin().x, me->GetAbsOrigin().y, me->GetAbsOrigin().z,
							victimPos.x, victimPos.y, victimPos.z );
						NDebugOverlay::Circle( me->GetAbsOrigin(), Vector( 1, 0, 0 ), Vector( 0, -1, 0 ), 5.0f, 255, 0, 255, 255, true, 60.0f );
						NDebugOverlay::Circle( victimPos, Vector( 1, 0, 0 ), Vector( 0, -1, 0 ), 5.0f, 255, 255, 0, 255, true, 60.0f );
						NDebugOverlay::Line( me->GetAbsOrigin(), victimPos, 255, 255, 255, true, 60.0f );
					}
				}
			}
			else
			{
				// stuck but potentially visible, become calm so finale/etc doesn't get hung up waiting for my attack
				return Done();
			}
		}
	}


	body->AimHeadTowards( victim, IBody::IMPORTANT, 0.1f, NULL, "Watch our victim" );


	// if we've reached them, hit them
	if ( mover->IsOnGround() && !mover->IsUsingLadder() )
	{
		const float stoppedSpeed = 50.0f;

		if( !(victim->GetAbsOrigin().z > me->EyePosition().z) )
		{
			// Don't try to hit anyone that's clearly much higher than me.
			// (don't scratch at ankles) (sjb)
			if ( victim->GetAbsVelocity().IsLengthLessThan( stoppedSpeed ) && 
				me->IsRangeLessThan( victim, ZombieAttackMinRange.GetFloat() ) )
			{
				// stand and slug them
				mover->SetAcceleration( vec3_origin );
				mover->SetVelocity( vec3_origin );

				return SuspendFor( new PunchVictim( m_attackAction, victim ) );
			}
			else if ( me->IsRangeLessThan( victim, ZombieAttackOnTheRunRange.GetFloat() ) )
			{
				if ( !victim->IsPlayer() || !ToTerrorPlayer( victim )->IsIncapacitated() )
				{
					// start swinging if we get close - overlay punched onto running animation
					if ( m_attackTimer.IsElapsed() && !me->IsPlayingGesture( ACT_TERROR_ATTACK ) )
					{
						// don't swing unless we can see them
						if ( vision->IsInFieldOfView( victim ) )
						{
							me->AddGesture( ACT_TERROR_ATTACK );

							// throttle how often they can swing
							m_attackTimer.Start( ZombieAttackInterval.GetFloat() );
						}
					}
				}
			}
		}
	}

	// if we get very close to another victim, attack them unless our current victim is "IT"
	// do not change victims if our current victim is a non-player (pipe bombs)
	if ( victim->IsPlayer() && !ToTerrorPlayer( victim )->IsIT() )
	{
		// do we see a closer victim?
		CBaseCombatCharacter *threat = (CBaseCombatCharacter *)vision->GetPrimaryRecognizedThreat();
		if ( threat && ( threat != victim ) && InfectedAttack::IsValidEnemy( threat ) )
		{
			if ( me->GetRangeSquaredTo( threat ) < me->GetRangeSquaredTo( victim ) )
			{
				// new threat is closer than current victim - check if it is very nearby
				if ( me->IsRangeLessThan( threat, ZombieAttackChangeTargetRange.GetFloat() ) )
				{
					victim = m_attackAction->ChangeVictim( threat );
				}
			}
		}
	}
	

	// move near our victim
	me->GetLocomotionInterface()->Run();

	InfectedPathCost cost( me );
	m_chasePath.Update( me, victim, cost );

	// avoid other zombies so we don't "antline"
	AvoidNeighbors( me, victim, &m_chasePath );

	// set animation state	
	if ( !mover->IsClimbingOrJumping() && !mover->IsUsingLadder() && mover->IsOnGround() )
	{
		if ( m_chasePath.WasUpdateSuccessful() )
		{
			if ( me->HasInfectedFlags( INFECTED_FLAG_CRAWL_MOVE ) )
			{
				if ( !body->IsActivity( ACT_TERROR_CRAWL_RUN ) )
				{
					body->StartActivity( ACT_TERROR_CRAWL_RUN );
				}
			}
			else if ( body->IsActualPosture( IBody::STAND ) )
			{
				if ( !body->IsActivity( ACT_TERROR_RUN_INTENSE ) )
				{
					body->StartActivity( ACT_TERROR_RUN_INTENSE );
				}
			}
			else if ( !body->IsActivity( ACT_TERROR_CROUCH_RUN_INTENSE ) )
			{
				body->StartActivity( ACT_TERROR_CROUCH_RUN_INTENSE );
			}
		}
		else
		{
			// no path to our victim - watch him
			if ( !body->IsActivity( ACT_TERROR_UNABLE_TO_REACH_TARGET ) )
			{
				body->StartActivity( ACT_TERROR_UNABLE_TO_REACH_TARGET, IBody::MOTION_CONTROLLED_XY );
			}

			// face the target of our anger
			QAngle angles;
			Vector to = victim->GetAbsOrigin() - me->GetAbsOrigin();
			VectorAngles( to, angles );
			
			QAngle myAngles = me->GetAbsAngles();
			myAngles.y = angles.y;
			
			me->SetAbsAngles( myAngles );
		}
	}

	// yell and scream
	if ( m_rageTimer.IsElapsed() )
	{
		if ( vision && vision->GetPrimaryRecognizedThreat() == NULL )
		{
			me->Vocalize( "Zombie.Rage" );
		}
		else
		{
			me->Vocalize( "Zombie.RageAtVictim" );
		}
		m_rageTimer.Start( RandomFloat( 1.0f, 2.0f ) );
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult ChaseVictim::OnSuspend( Infected *me, ZombieAction *interruptingAction )
{
	me->SetAbsVelocity( vec3_origin );
	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult ChaseVictim::OnResume( Infected *me, ZombieAction *interruptingAction )
{
	me->ClearImmobileStatus();
	return Continue();
}


//----------------------------------------------------------------------------------------------
void ChaseVictim::OnEnd( Infected *me )
{
	me->SetAbsVelocity( vec3_origin );
}


//----------------------------------------------------------------------------------------------
/**
 * Commanded to attack the given victim - probably cause by Boomer vomit making someone IT
 */
ZombieEventDesiredResult ChaseVictim::OnCommandAttack( Infected *me, CBaseEntity *victim )
{
	if ( victim && victim->IsAlive() && InfectedAttack::IsValidEnemy( victim ) )
	{
		// update our victim
		m_attackAction->ChangeVictim( victim );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult ChaseVictim::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	VPROF_BUDGET( "InfectedAttack::ChaseVictim::OnContact", "NextBot" );

	if ( other )
	{	
		if ( (FClassnameIs( other, "prop_door*" ) || FClassnameIs( other, "func_door*" )) && me->IsUseableEntity( other ) )
		{
			CBasePropDoor *door = dynamic_cast< CBasePropDoor * >( other );

			if ( door )
			{
				if ( door->IsDoorClosed() )
				{
					// bash on the locked door
					return TrySuspendFor( new PunchVictim( m_attackAction, door ) );
				}
				else if ( door->IsDoorOpen() )
				{
					if ( me->GetLocomotionInterface()->IsStuck() )
					{
						// touched an open door that is blocking us - destroy it
						CTakeDamageInfo info( me, me, 2000.0f, DMG_CLUB );
						CalculateMeleeDamageForce( &info, me->GetLocomotionInterface()->GetGroundMotionVector(), me->Weapon_ShootPosition() );
						door->TakeDamage( info );
					}
				}
			}
			else	// func_door
			{
				CBaseDoor *door = dynamic_cast< CBaseDoor * >( other );
				if ( door )
				{
					if ( door->m_bLocked )
					{
						// bash on the locked door
						return TrySuspendFor( new PunchVictim( m_attackAction, door ) );
					}
					else if ( m_doorUseTimer.IsElapsed() )
					{
						// open it
						m_doorUseTimer.Start( 1.0f );

						me->UseEntity( door );
					}
				}
			}
		}
		else if ( ( FClassnameIs( other, "prop_wall_breakable" ) ) )
		{
			// Only try to break stuff if our path is taking us right through it
			const float MinBreakDot = 0.99f;
			Vector forward = me->GetLocomotionInterface()->GetMoveVector();
			
			if ( !result || result->startsolid || DotProduct( forward, result->plane.normal ) < -MinBreakDot )
			{
				// attack breakables in our way
				return TrySuspendFor( new PunchVictim( m_attackAction, other ) );
			}
		}
		else if ( IsBreakableEntity( other, false, IS_MOB_RUSH ) )
		{
			if ( !me->GetLocomotionInterface()->IsStuck() )
			{
				// make sure it's a breakable wall if we're not stuck
				if ( other->IsAIWalkable() )
				{
					return TryContinue();
				}
			}

			// Only try to break stuff if we're facing right at this breakable wall, or we're stuck and facing in the general direction
			const float MinBreakDot = me->GetLocomotionInterface()->IsStuck() ? 0.0f : 0.9f;

			Vector forward;
			me->GetVectors( &forward, NULL, NULL );

			if ( !result || result->startsolid || DotProduct( forward, result->plane.normal ) < -MinBreakDot )
			{
				// attack breakables in our way
				return TrySuspendFor( new PunchVictim( m_attackAction, other ) );
			}
		}
		
		if ( other->IsPlayer() )
		{
			CTerrorPlayer *playerContacted = ToTerrorPlayer( other );
			CBaseEntity *currentVictim = m_attackAction->GetVictim();

			if ( currentVictim && currentVictim->IsPlayer() && playerContacted->IsOnASurvivorTeam() &&
				ToTerrorPlayer( currentVictim )->IsIT() && currentVictim->entindex() != playerContacted->entindex() &&
				playerContacted->IsAbleToMove() )
			{
				// our current victim is IT, and we just bumped into someone else
				// shove them out of the way
				Vector toBlocker = playerContacted->GetAbsOrigin() - me->GetAbsOrigin();
				toBlocker.NormalizeInPlace();
				toBlocker.z += 0.33f;

				Vector push = ZombiePushAwayForce.GetFloat() * toBlocker;
				Vector oldVelocity = playerContacted->GetAbsVelocity();
				Vector newVelocity = oldVelocity + push;

				// Cap the velocity, so we don't fling survivors skyward
				const float MaxSpeed = SURVIVOR_RUN_SPEED;
				float oldSpeed = oldVelocity.Length();
				float newSpeed = newVelocity.NormalizeInPlace();
				newSpeed = MIN( MaxSpeed, newSpeed );
				newSpeed = MAX( oldSpeed, newSpeed );
				newVelocity *= newSpeed;

				playerContacted->SetAbsVelocity( newVelocity );
			}
			else if ( playerContacted->GetTeamNumber() == TEAM_SURVIVOR && InfectedAttack::IsValidEnemy( playerContacted ) )
			{
				// attack Survivor we bumped into
				m_attackAction->ChangeVictim( playerContacted );
			}
		}
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult ChaseVictim::OnAnimationEvent( Infected *me, animevent_t *event )
{
	if ( event->event == AE_ATTACK_HIT )
	{
		// land the punch
		m_attackAction->OnPunch( me, m_attackAction->GetVictim() );
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
/**
 * LostVictim - subtask for ChaseVictim
 */
ZombieActionResult LostVictim::OnStart( Infected *me, ZombieAction *prevAction )
{
	me->SetIdleBodyGroupVariant( "Head", "Head" );

	IBody *body = me->GetBodyInterface();

	// start the animation
	if ( me->GetLocomotionInterface()->IsRunning() )
	{
		if ( body->StartActivity( ACT_TERROR_RUN_INTENSE_TO_STAND_ALERT, IBody::MOTION_CONTROLLED_XY ) )
		{
			m_timer.Start( 5.0f );
			return Continue();
		}
	}

	return Done();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult LostVictim::Update( Infected *me, float interval )
{
	// if we are no longer stumbling to a stop for any reason, we're done
	if ( !me->GetBodyInterface()->IsActivity( ACT_TERROR_RUN_INTENSE_TO_STAND_ALERT ) )
	{
		return Done( "No longer stumbling to a stop" );
	}

	// sanity
	if ( m_timer.IsElapsed() )
	{
		return Done( "Spent too long in this state" );
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult LostVictim::OnResume( Infected *me, ZombieAction *interruptingAction )
{
	return Done();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult LostVictim::OnAnimationActivityComplete( Infected *me, int activity )
{
	// we must check specific activity, since involuntary activities (like falling) can also invoke this
	if ( activity == ACT_TERROR_RUN_INTENSE_TO_STAND_ALERT )
	{
		// we're finished stopping
		return TryDone();
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult LostVictim::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	// we're finished stopping
	return TryDone();
}


//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
ZombieActionResult PunchVictim::OnStart( Infected *me, ZombieAction *prevAction )
{
	if ( ZombieDestroyOnAttack.GetInt() == 1 )
	{
		UTIL_Remove( me );
	}
	else if ( ZombieDestroyOnAttack.GetInt() == 2 )
	{
		CBaseEntity *attacker = ( m_punchTarget != NULL ) ? m_punchTarget.Get() : me;
		CTakeDamageInfo info( attacker, attacker, 1000, DMG_BULLET );
		me->TakeDamage( info );
	}

	m_punchingDuration.Start();
	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * PunchVictim - subtask for ChaseVictim
 */
ZombieActionResult PunchVictim::Update( Infected *me, float interval )
{
	VPROF_BUDGET( "InfectedAttack::PunchVictim::Update", "NextBot" );

	CBaseEntity *victim = m_punchTarget;

	if ( victim == NULL )
	{
		// lost our victim
		return Done();
	}

	me->GetBodyInterface()->AimHeadTowards( victim, IBody::IMPORTANT, 0.1f, NULL, "Watch our victim" );

	// yell and scream
	if ( m_rageTimer.IsElapsed() )
	{
		me->Vocalize( "Zombie.RageAtVictim" );
		m_rageTimer.Start( RandomFloat( 1.0f, 2.0f ) );
	}

	// if victim is not a player, keep attacking until the object is gone
	// for bots, this will be when they ragdoll
	if ( victim->IsPlayer() )
	{
		if ( victim->IsAlive() )
		{
			// keep attacking for a bit after we kill our victim
			m_overkillTimer.Start( RandomFloat( 1.0f, 2.0f ) );
		}
		else if ( m_overkillTimer.IsElapsed() )
		{
			// player has died, and our overkill timer is up - stop attacking
			return Done();
		}	
	}
	else if ( victim->GetSolidFlags() & FSOLID_NOT_SOLID )
	{
		// has become a ragdoll
		return Done();
	}

	
	CTerrorPlayer *playerVictim = ( victim->IsPlayer() ) ? ToTerrorPlayer( victim ) : NULL;

	if ( me->IsRangeGreaterThan( victim, ZombieAttackMaxRange.GetFloat() ) )
	{
		// too far away - resume Chase
		return Done();
	}
	else
	{
		IBody *body = me->GetBodyInterface();
		if ( body )
		{
			ILocomotion *mover = me->GetLocomotionInterface();

			// start swinging
			if ( playerVictim )
			{
				if( ( me->GetGender() == GENDER_CLOWN ) || ( me->GetGender() == GENDER_JIMMY ) )
				{
					// Now that I'm fighting a survivor, destroy the info_goal_infected_chase that 
					// is parented to me, which will unleash the commons that are following me to
					// start attacking the survivors along with me.
					DestroyAttractGoal( me );
				}

				// wait for in-progress swing (from running attack) to finish
				if ( !me->IsPlayingGesture( ACT_TERROR_ATTACK ) )
				{
					if ( playerVictim->IsIncapacitated() && !playerVictim->IsHangingFromTongue() )
					{
						// kick 'em while they are down
						if ( !body->IsActivity( ACT_TERROR_ATTACK_LOW_CONTINUOUSLY ) )
						{
							body->StartActivity( ACT_TERROR_ATTACK_LOW_CONTINUOUSLY, IBody::MOTION_CONTROLLED_XY );
						}
					}
					else
					{
						if ( !body->IsActivity( ACT_TERROR_ATTACK_CONTINUOUSLY ) )
						{
							body->StartActivity( ACT_TERROR_ATTACK_CONTINUOUSLY, IBody::MOTION_CONTROLLED_XY );
						}
					}
				}

				// face our victim
				if ( mover )
				{
					mover->FaceTowards( victim->WorldSpaceCenter() );
				}
			}			
			else	// not attacking a player
			{
				if ( FClassnameIs( victim, "func_door*" ) ||
					 FClassnameIs( victim, "prop_door*" ) )
				{
					CBasePropDoor *door = dynamic_cast< CBasePropDoor * >( victim );

					// pounding on a door
					if ( door && door->IsCheckpointExitDoor() )
					{
						// reach through the bars, since door is unbreakable
						if ( !body->IsActivity( ACT_TERROR_REACH_THROUGH_DOOR ) )
						{
							body->StartActivity( ACT_TERROR_REACH_THROUGH_DOOR, IBody::MOTION_CONTROLLED_XY );
						}
					}
					else
					{
						if ( !body->IsActivity( ACT_TERROR_ATTACK_DOOR_CONTINUOUSLY ) )
						{
							body->StartActivity( ACT_TERROR_ATTACK_DOOR_CONTINUOUSLY, IBody::MOTION_CONTROLLED_XY );
						}
					}

					// align to the door surface
					if ( mover )
					{
						// hack for now - assumes AABB doors
						Vector mins, maxs;
						victim->CollisionProp()->WorldSpaceSurroundingBounds( &mins, &maxs );
						
						float xSize = abs( maxs.x - mins.x );
						float ySize = abs( maxs.y - mins.y );
						
						Vector target = me->GetPosition();
						const float farAway = 1000.0f;
						
						if ( xSize > ySize )
						{
							// door along X
							if ( me->GetPosition().y < victim->WorldSpaceCenter().y )
							{
								target.y += farAway;
							}
							else
							{
								target.y -= farAway;
							}								
						}
						else
						{
							// door along Y
							if ( me->GetPosition().x < victim->WorldSpaceCenter().x )
							{
								target.x += farAway;
							}
							else
							{
								target.x -= farAway;
							}								
						}
						
						mover->FaceTowards( target );
					}
				}
				else
				{
					INextBot *them = dynamic_cast< INextBot * >( victim );
					
					if ( them )
					{
						IBody *theirBody = them->GetBodyInterface();
						if ( theirBody && theirBody->IsActualPosture( IBody::STAND ) )
						{
							if ( !body->IsActivity( ACT_TERROR_ATTACK_CONTINUOUSLY ) )
							{
								body->StartActivity( ACT_TERROR_ATTACK_CONTINUOUSLY, IBody::MOTION_CONTROLLED_XY );
							}
						}
						else
						{
							if ( !body->IsActivity( ACT_TERROR_ATTACK_LOW_CONTINUOUSLY ) )
							{
								body->StartActivity( ACT_TERROR_ATTACK_LOW_CONTINUOUSLY, IBody::MOTION_CONTROLLED_XY );
							}
						}					
					}
					else
					{
						// attacking an object
						if ( victim->WorldSpaceCenter().z < me->GetLocomotionInterface()->GetFeet().z )
						{
							if ( !body->IsActivity( ACT_TERROR_ATTACK_LOW_CONTINUOUSLY ) )
							{
								body->StartActivity( ACT_TERROR_ATTACK_LOW_CONTINUOUSLY, IBody::MOTION_CONTROLLED_XY );
							}
						}
						else if ( !body->IsActivity( ACT_TERROR_ATTACK_CONTINUOUSLY ) )
						{
							body->StartActivity( ACT_TERROR_ATTACK_CONTINUOUSLY, IBody::MOTION_CONTROLLED_XY );
						}
						
						// give up after a short time to allow bot to re-evaluate whether to keep attacking this object
						const float giveUpTime = 3.0f;
						if ( m_punchingDuration.IsGreaterThen( giveUpTime ) )
						{
							return Done();
						}
					}

					// face our victim
					if ( mover )
					{
						mover->FaceTowards( victim->WorldSpaceCenter() );
					}
				}			
			}		
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult PunchVictim::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	// ignore contact during our punch
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult PunchVictim::OnAnimationEvent( Infected *me, animevent_t *event )
{
	if ( event->event == AE_ATTACK_HIT )
	{
		// land the punch
		m_attackAction->OnPunch( me, m_punchTarget );
		return TryToSustain();
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult PunchVictim::OnCommandAttack( Infected *me, CBaseEntity *victim )
{
	// new attack command - stop current attack if victim has changed
	if ( victim && m_punchTarget.Get() && victim->entindex() != m_punchTarget->entindex() && InfectedAttack::IsValidEnemy( victim ) )
	{
		// update our victim
		m_attackAction->ChangeVictim( victim );

		return TryDone();
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
/**
 * Attack the given victim
 */
InfectedAttack::InfectedAttack( CBaseEntity *victim )
{
	m_victim = victim;
	
	m_didAttackPlayer = ( victim ) ? victim->IsPlayer() : false;
}


//----------------------------------------------------------------------------------------------
ZombieAction *InfectedAttack::InitialContainedAction( Infected *me )
{
	return new ChaseVictim( this );
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedAttack::OnStart( Infected *me, ZombieAction *priorAction )
{
	VPROF_BUDGET( "InfectedAttack::OnStart", "NextBot" );

	me->SetAlertBodyGroupVariant( "Head", "Head" );

	IBody *body = me->GetBodyInterface();
	if ( body )
	{
		if ( !body->IsArousal( IBody::INTENSE ) )
		{
			// get excited
			body->SetArousal( IBody::INTENSE );

			me->Vocalize( "Zombie.BecomeEnraged", MUST_SAY );
		}
		
		// stand up
		if ( body->IsActualPosture( IBody::SIT ) || body->IsActualPosture( IBody::LIE ) )
		{
			return SuspendFor( new InfectedChangePosture( IBody::STAND ) );
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedAttack::Update( Infected *me, float interval )
{
	VPROF_BUDGET( "InfectedAttack::Update", "NextBot" );

	// In VS mode, players can switch to the infected side at any time. 
	// If they do switch teams, we need to give up attacking them.
	bool didVictimSwapTeams = ( m_victim.Get() != NULL && m_victim->IsPlayer() && !IsASurvivorTeam( m_victim->GetTeamNumber() ) );

	if ( GetActiveChildAction() == NULL || didVictimSwapTeams )
	{
		// victim is lost or dead
		if ( m_didAttackPlayer )
		{
			return ChangeTo( new InfectedAlert( me->GetPosition() + 100.0f * me->GetLocomotionInterface()->GetGroundMotionVector(), InfectedAlert::HEARD_NOISE ) );
		}
		else
		{
			// was brawling - don't notice Survivors
			IVision *vision = me->GetVisionInterface();
			if ( vision )
			{
				vision->Reset();
			}
			
			return ChangeTo( new InfectedWander );
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAttack::OnShoved( Infected *me, CBaseEntity *pusher )
{
	DestroyAttractGoal( me );
	return TrySuspendFor( new InfectedShoved( pusher ), RESULT_IMPORTANT );
}


//----------------------------------------------------------------------------------------------
/**
 * Blinded by the light
 */
ZombieEventDesiredResult InfectedAttack::OnBlinded( Infected *me, CBaseEntity *blinder )
{
	// become alert after blindness wears off
	DestroyAttractGoal( me );
	Vector lookat = blinder ? blinder->WorldSpaceCenter() : me->WorldSpaceCenter();
	return TryChangeTo( new InfectedBlinded( new InfectedAlert( lookat, InfectedAlert::WAS_INJURED ), "Zombie.IgniteScream" ) );
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAttack::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAttack::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	if ( me->HasInfectedFlags( INFECTED_FLAG_FLEE ) )
	{
		return TryChangeTo( new InfectedFlee() );
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
/**
 * Send the data to everyone but the given player
 */
class CEveryoneExceptUserFilter : public CRecipientFilter
{
public:
	CEveryoneExceptUserFilter( CBasePlayer *user)
	{
		AddAllPlayers();
		RemoveRecipient( user );
	}
};


//------------------------------------------------------------------------------------------
static bool IsAbleToReachEntity( const Vector &eyePos, CBaseEntity *subject )
{
	/// @todo check more points
	trace_t result;
	NextBotTraceFilterIgnoreActors filter( subject, COLLISION_GROUP_NONE );

	UTIL_TraceLine( eyePos, subject->WorldSpaceCenter(), MASK_SOLID | CONTENTS_MONSTER, &filter, &result );

	return ( result.fraction >= 1.0f && !result.startsolid );
}


//----------------------------------------------------------------------------------------------
bool InfectedAttack::IsUnderground( Infected *me ) const
{
	if ( !ZombiePreventBurrowing.GetBool() )
		return false;

	IBody *body = me->GetBodyInterface();
	ILocomotion *mover = me->GetLocomotionInterface();
	if ( !body || !mover )
		return false;

	// Test for spawns under displacement surfaces.
	// This happens if a nav area is underneath a displacement surface, and is a pain because the space
	// underneath a displacement is not 'solid'.
	Vector start = me->GetAbsOrigin();
	Vector end = start + Vector( 0, 0, 500.0f );
	CTraceFilterNoNPCsOrPlayer filter( NULL, COLLISION_GROUP_PLAYER_MOVEMENT );
	trace_t trace;

	// Skip the lowest StepHeight section of the hull, since it is valid for that to be embedded in solid.
	Vector mins( body->GetHullMins() );
	Vector maxs( body->GetHullMaxs() );
	mins.z += mover->GetStepHeight() + 0.1f;
	maxs.z = MAX( mins.z, maxs.z );

	UTIL_TraceHull( start, end, mins, maxs, MASK_ZOMBIESOLID_BRUSHONLY, &filter, &trace );

	if ( trace.fraction > 0 )
	{
		end = start;
		start = trace.endpos;
		UTIL_TraceHull( start, end, mins, maxs, MASK_ZOMBIESOLID_BRUSHONLY, &filter, &trace );
		if ( trace.fraction < 1 && trace.IsDispSurface() )
		{
			CNavArea *area = me->GetLastKnownArea();
			int areaID = (area) ? area->GetID() : -1;
			Warning( "Zombie tried to attack from under displacement in nav area %d, setpos %.1f %.1f %.1f\n",
				areaID, start.x, start.y, start.z );
			return true;
		}
	}

	return false;
}


//----------------------------------------------------------------------------------------------
/**
 * Deal punch damage to the given victim
 */
void InfectedAttack::OnPunch( Infected *me, CBaseEntity *victim )
{
	VPROF_BUDGET( "InfectedAttack::OnPunch", "NextBot" );

	if ( victim == NULL )
		return;

	DestroyAttractGoal( me );
		
	if ( me->IsRangeLessThan( victim, ZombieAttackMaxRange.GetFloat() ) )
	{
		// Check whether the punch can reach (vs solids) rather than whether we can see the pos.
		if ( IsAbleToReachEntity( me->EyePosition(), victim ) )
		{	
			if( ( victim->GetGender() == GENDER_CLOWN ) || ( victim->GetGender() == GENDER_JIMMY ) )
			{
				// Stagger so that I don't stop the clown/jimmy.
				me->OnShoved( victim );
			}

			Vector forward; 
			AngleVectors( me->EyeAngles(), &forward );

			// pound on doors
			if ( FClassnameIs( victim, "func_door*" ) || 
				 FClassnameIs( victim, "prop_door*" ) )
			{
				CBasePropDoor *door = dynamic_cast< CBasePropDoor * >( victim );

				if ( door )
				{
					door->OnInfectedAttack();
				}
				else
				{
					victim->EmitSound( "WoodenDoor.Pound" );
				}

				// pound on the door
				CTakeDamageInfo info( me, me, ZombieDoorPoundDamage.GetFloat(), DMG_CLUB );
				CalculateMeleeDamageForce( &info, forward, me->Weapon_ShootPosition() );
				victim->TakeDamage( info );
			}
			else
			{
				float damage;

				if ( Infected *pInfected = victim->MyInfectedPointer() ) 
				{
					damage = ( pInfected->IsIT() ) ? z_attack_infected_it_damage.GetFloat() : TheDirector->GetZombieBreakableDamage();
				}
				else
				{
					damage = ( victim->IsPlayer() ) ? TheDirector->GetZombieAttackDamage( ToTerrorPlayer( victim ) ) : TheDirector->GetZombieBreakableDamage();
				}

				CTakeDamageInfo info( me, me, damage, DMG_CLUB );
				CalculateMeleeDamageForce( &info, forward, me->Weapon_ShootPosition() );

				// Glass breakable surfaces only take blast or slash damage in TakeDamage.  Otherwise we'd
				// need to use TraceAttack to hurt it.  This is the smaller change.
				if ( FClassnameIs( victim, "func_breakable_surf" ) )
				{
					info.SetDamageType( DMG_SLASH );
				}

				victim->TakeDamage( info );

				if ( victim->IsPlayer() )
				{
					// If we try to attack while burrowing, just delete ourselves instead
					if ( IsUnderground( me ) )
					{
						TerrorNavArea *area = (TerrorNavArea *)me->GetLastKnownArea();
						if ( area )
						{
							// respawn me when we can
							area->AddSpawnCount( 1 );
						}

						// sacrifice me
						UTIL_Remove( me );
					}
					else if ( !god.GetBool() )
					{
						CTerrorPlayer *player = ToTerrorPlayer( victim );

						// send body thud to everyone else
						CSoundParameters params;
						if ( player->GetParametersForSound( "Zombie.Punch", params, NULL ) )
						{
							CEveryoneExceptUserFilter filter( player );
							player->EmitSound( filter, player->entindex(), "Zombie.Punch" );
						}
						
						// send crunchy painful sound to us
						player->EmitPrivateSound( "Player.HitInternal" );

						if ( ( me->GetGender() == GENDER_CRAWLER ) || ( me->GetGender() == GENDER_JIMMY ) )  // jimmy has greasy fingers
						{
							player->QueueScreenBloodSplatter( 1, 0, CTerrorPlayer::MUD_SPLATTER );
						}
					}
				}
				else if ( victim->MyCombatCharacterPointer() != NULL )
				{
					// slugged another actor
					victim->EmitSound( "Zombie.Punch" );
				}
				else
				{
					me->EmitSound( "Zombie.ClawScrape" );
				}
			}
		}
	}
	else
	{
		me->EmitSound( "Zombie.AttackMiss" );
	}
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedAttack::OnSuspend( Infected *me, ZombieAction *interruptingAction )
{
	// remove any punches when we are shoved or otherwise change our behavior
	me->RemoveGesture( ACT_TERROR_ATTACK );
	
	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAttack::OnLeaveGround( Infected *me, CBaseEntity *ground )
{
	// remove any punches when we jump, fall, or climb
	me->RemoveGesture( ACT_TERROR_ATTACK );

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedAttack::OnLandOnGround( Infected *me, CBaseEntity *ground )
{
	if ( ground && ground->IsPlayer() )
	{
		// we landed on a player - stumble off
		return TrySuspendFor( new InfectedShoved( ground ), RESULT_CRITICAL, "Landed on a player's head" );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * When an entity emits a sound. "pos" is world coordinates of sound. "keys" are from sound's GameData
 */
ZombieEventDesiredResult InfectedAttack::OnSound( Infected *me, CBaseEntity *source, const Vector &pos, KeyValues *keys )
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
					// The source is attached to a clown!  Or the baddass that is Jimmy Gibbs.
					if( me->GetGender() == GENDER_CLOWN || me->GetGender() == GENDER_JIMMY || !me->IsLineOfSightClear( source->GetParent() ) )
					{
						// Commons do not chase clowns they cannot see
						// Clowns do not chase themselves or other clowns.
						// Jimmy does not chase himself
						return TryToSustain();
					}
				}

				ChangeVictim( source );
			}
		}
	}

	return TryToSustain();
}

//----------------------------------------------------------------------------------------------
bool InfectedAttack::IsValidEnemy( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return false;

	if ( !pEntity->IsAlive() )
		return false;

	if ( pEntity->IsPlayer() && pEntity->GetTeamNumber() == TEAM_L4D1_SURVIVOR )
		return false;

	return true;
}
