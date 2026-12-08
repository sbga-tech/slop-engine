// ZombieBotBody.cpp
// Implementation of the common infected "body" interface
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "activitylist.h"
#include "animation.h"
#include "studio.h"
#include "npcevent.h"
#include "eventlist.h"
#include "datacache/imdlcache.h"
#include "terrorplayer.h"

#include "nextbot.h"
#include "nextbotvisioninterface.h"

#include "zombiebot/zombiebotbody.h"
#include "zombiebot/zombiebotlocomotion.h"
#include "zombiebot/zombiebotactivityflags.h"

#include "zombiebot/infected/infected.h"

#include "tier0/vprof.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar ZombieMove( "z_infected_move", "1", FCVAR_CHEAT );

ConVar ZombieFallingLandHardSpeed( "z_falling_land_hard_speed", "200", FCVAR_CHEAT, "Minimum falling speed to cause a 'hard' landing animation to occur" );

// don't move these too low, or zombies will "fall" after climbing a wall or ladder, which really slows them down
ConVar ZombieFallingLandSpeed( "z_falling_land_speed", "200", FCVAR_CHEAT, "Minimum falling speed to cause a landing animation to occur" );
ConVar ZombieFallingLandForwardSpeed( "z_falling_land_forward_speed", "200", FCVAR_CHEAT, "Minimum falling speed to cause a stumbling forward landing animation to occur" );

ConVar ZombieVocalizeShotInterval( "z_vocalize_shot_interval", ".5", FCVAR_CHEAT, "The minimum time between vocalizing being shot" );
ConVar ZombieVocalizeBurnMinInterval( "z_vocalize_burn_min_interval", "2", FCVAR_CHEAT, "The minimum time between vocalizing being burned" );
ConVar ZombieVocalizeBurnMaxInterval( "z_vocalize_burn_max_interval", "3", FCVAR_CHEAT, "The maximum time between vocalizing being burned" );

ConVar ZombieTouchTriggerDelay( "sv_zombie_touch_trigger_delay", "0.5", FCVAR_CHEAT, "Time between trigger tests for infected. This is throttled for perf reasons." );

//---------------------------------------------------------------------------------------------------------------------------
ZombieBotBody::ZombieBotBody( INextBot *bot ) : IBody( bot )
{
	m_nextBot = NULL;
	m_moveXPoseParameter = 0;
	m_moveYPoseParameter = 0;
	m_bodyYawPoseParameter = 0;
	m_bodyPitchPoseParameter = 0;
	m_leanYawPoseParameter = 0;
	m_leanPitchPoseParameter = 0;
	m_vecLastTriggerTouchPosition = vec3_invalid;
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Reset locomotor to initial state
 */
void ZombieBotBody::Reset( void )
{
	MDLCACHE_CRITICAL_SECTION();

	m_nextBot = static_cast< NextBotCombatCharacter * >( GetBot()->GetEntity() );

	m_eyeOffset = vec3_origin;
	m_viewVector = Vector( 1.0f, 0, 0 );
	
	m_desiredPosture = STAND;
	m_actualPosture = STAND;
	m_isChangingPosture = false;

	float halfWidth = GetHullWidth()/2.0f;
	Vector mins( -halfWidth, -halfWidth, 0 );
	Vector maxs( halfWidth, halfWidth, GetStandHullHeight() );
	GetBot()->GetEntity()->SetCollisionBounds( mins, maxs );

	m_arousal = NEUTRAL;

	m_animActivity = ACT_TERROR_IDLE_NEUTRAL;
	m_desiredAnimActivity = ACT_TERROR_IDLE_NEUTRAL;
	m_animSequence = 1;
	m_activityFlags = 0;
	m_desiredActivityFlags = IBody::MOTION_CONTROLLED_XY;
	
	m_hasMotionControlOverride = false;

	// stagger trigger touch timers
	float delay = m_nextBot->entindex() * 0.1f;
	delay = delay - floor( delay );
	m_triggerTouchTimer.Start( delay );
	m_vecLastTriggerTouchPosition = m_nextBot->GetPosition();
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Move the body to a new position.
 * If the body is not currently movable or if it
 * is in a motion-controlled animation activity 
 * the position will not be changed and false will be returned.
 */
bool ZombieBotBody::SetPosition( const Vector &pos )
{
	VPROF( "ZombieBotBody::SetPosition" );
	if ( !ZombieMove.GetBool() )
		return true;

	// can't prevent position changes during MOTION_CONTROLLED animation because
	// we use the locomotor during that time for collision detection

	// still need to reposition for gravity even when changing posture
// 	if ( !IsPostureMobile() )
// 	{
// 		return false;
// 	}

	if ( false ) //!m_hasMotionControlOverride && ( HasActivityType( MOTION_CONTROLLED_XY ) || HasActivityType( MOTION_CONTROLLED_Z ) ) )
	{
		/*
		 * BAD. Can't pick and choose the axes of movement independently,
		 * or you could end up inside another object
		 */
		Vector constrainedPos = pos;
		const Vector &originalPos = m_nextBot->GetPosition();

		if ( HasActivityType( MOTION_CONTROLLED_XY ) )
		{
			constrainedPos.x = originalPos.x;
			constrainedPos.y = originalPos.y;
		}
		
		if ( HasActivityType( MOTION_CONTROLLED_Z ) )
		{
			constrainedPos.z = originalPos.z;
		}
		
		m_nextBot->SetAbsOrigin( constrainedPos );
	}
	else
	{
		// We need to touch triggers for checkpoint info_changelevel entities etc
		// Limit the rate to not impact perf
		if ( m_triggerTouchTimer.IsElapsed() )
		{
			if ( m_triggerTouchTimer.HasStarted() == false )
			{
				// If we haven't done this before, prev = current.
				m_vecLastTriggerTouchPosition = pos;
			}

			m_triggerTouchTimer.Start( ZombieTouchTriggerDelay.GetFloat() );

			Assert( m_vecLastTriggerTouchPosition.IsValid() );
			m_nextBot->PhysicsTouchTriggers( &m_vecLastTriggerTouchPosition );
			m_vecLastTriggerTouchPosition = pos;
		}

		m_nextBot->SetAbsOrigin( pos );
	}
	
	return true;
}


//--------------------------------------------------------------------------------------------------------------------------
/**
 * Return the eye position of the bot in world coordinates
 */
const Vector &ZombieBotBody::GetEyePosition( void ) const
{
	m_eyePosition = m_eyeOffset + GetBot()->GetEntity()->GetAbsOrigin();
	return m_eyePosition;
}

CBaseEntity *ZombieBotBody::GetEntity( void )
{
	return GetBot()->GetEntity();
}

//---------------------------------------------------------------------------------------------------------------------------
/**
 * Return the view unit direction vector in world coordinates
 */
const Vector &ZombieBotBody::GetViewVector( void ) const
{
	return m_viewVector;
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Aim the bot's head towards the given goal
 */
void ZombieBotBody::AimHeadTowards( const Vector &lookAtPos, LookAtPriorityType priority, float duration, INextBotReply *replyWhenAimed, const char *reason )
{
	VPROF_BUDGET( "ZombieBotBody::AimHeadTowards( pos )", "NextBot" );

	// snap view vector towards lookAtPos
	m_viewVector = lookAtPos - GetEyePosition();
	m_viewVector.NormalizeInPlace();

	QAngle angles;
	VectorAngles( m_viewVector, angles );

	const QAngle myAngles = m_nextBot->GetLocalAngles();

	float deltaYaw = UTIL_AngleDiff( angles.y, myAngles.y );	
	m_nextBot->SetPoseParameter( m_bodyYawPoseParameter, deltaYaw );

	float deltaPitch = UTIL_AngleDiff( angles.x, myAngles.x );	
	m_nextBot->SetPoseParameter( m_bodyPitchPoseParameter, deltaPitch );

	if ( replyWhenAimed )
	{
		replyWhenAimed->OnSuccess( GetBot() );
	}
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Continually aim the bot's head towards the given subject
 */
void ZombieBotBody::AimHeadTowards( CBaseEntity *subject, LookAtPriorityType priority, float duration, INextBotReply *replyWhenAimed, const char *reason )
{
	AimHeadTowards( subject->EyePosition(), priority, duration, replyWhenAimed, reason );

	Infected *me = m_nextBot->MyInfectedPointer();
	if ( me )
	{
		me->SetClientLookatTarget( subject );
	}
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Return the Activity we should animate to attain the desired posture
 */
Activity ZombieBotBody::GetPostureTransitionActivity( PostureType desiredPosture ) const
{
	if (desiredPosture == SIT)
	{
		if (m_actualPosture == SIT)
		{
			// already in desired posture
			return ACT_INVALID;
		}
		else if (m_actualPosture == LIE)
		{
			// lie->sit
			return ACT_TERROR_LIE_TO_SIT;
		}
		else
		{
			// stand->sit
			return ACT_TERROR_SIT_FROM_STAND;
		}
	}
	else if (desiredPosture == LIE)			
	{
		if (m_actualPosture == SIT)
		{
			// sit->lie
			return ACT_TERROR_SIT_TO_LIE;
		}
		else if (m_actualPosture == LIE)
		{
			// already in desired posture
			return ACT_INVALID;
		}
		else
		{
			// stand->lie
			return ACT_TERROR_LIE_FROM_STAND;
		}
	}
	else	// standing
	{
		if ( m_actualPosture == SIT )
		{
			// sit->stand
			if (GetArousal() == NEUTRAL)
			{			
				return ACT_TERROR_SIT_TO_STAND;
			}
			else
			{
				return ACT_TERROR_SIT_TO_STAND_ALERT;
			}
		}
		else if (m_actualPosture == LIE)
		{
			// lie->stand
			if (GetArousal() == NEUTRAL)
			{			
				return ACT_TERROR_LIE_TO_STAND;
			}
			else
			{
				return ACT_TERROR_LIE_TO_STAND_ALERT;
			}
		}
		else
		{
			// already in desired posture
			return ACT_INVALID;	
		}
	}
	
	return ACT_INVALID;	
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Start a posture change
 */
void ZombieBotBody::SetDesiredPosture( IBody::PostureType desiredPosture )
{
	Activity transition = GetPostureTransitionActivity( desiredPosture );
	if ( transition != ACT_INVALID )
	{
		StartActivity( transition, MOTION_CONTROLLED_XY );
		m_nextBot->SetPlaybackRate( 1.0f );
		m_desiredPosture = desiredPosture;
	}
	else
	{
		// no transition exists - jump directly to posture
		m_desiredPosture = desiredPosture;
		m_actualPosture = desiredPosture;

		float halfWidth = GetHullWidth()/2.0f;
		Vector mins( -halfWidth, -halfWidth, 0 );
		Vector maxs( halfWidth, halfWidth, GetHullHeight() );
		GetBot()->GetEntity()->SetCollisionBounds( mins, maxs );
	}
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Return true if this activity is transitory and our 
 * prior activity should resume once this is done
 * @todo Make an Activity stack?
 */
bool ZombieBotBody::IsActivityTransitory( Activity act ) const
{
	switch( act )
	{
		case ACT_TERROR_FALL:
		case ACT_TERROR_FACE_LEFT_NEUTRAL:
		case ACT_TERROR_FACE_LEFT_ALERT:
		case ACT_TERROR_FACE_LEFT_INTENSE:
		case ACT_TERROR_FACE_RIGHT_NEUTRAL:
		case ACT_TERROR_FACE_RIGHT_ALERT:
		case ACT_TERROR_FACE_RIGHT_INTENSE:
		case ACT_TERROR_ABOUT_FACE_NEUTRAL:
		case ACT_TERROR_ABOUT_FACE_ALERT:
		case ACT_TERROR_ABOUT_FACE_INTENSE:
			return true;
	}

	return IsActivityLandingAfterFalling( act );
}


//----------------------------------------------------------------------------------------------
/**
 * Return true if this activity is some form of landing onto the ground after a fall.
 * This includes falling itself for those cases where the fall wasn't hard enough
 * to play a specific landing animation.
 */
bool ZombieBotBody::IsActivityLandingAfterFalling( Activity act ) const
{
	return ( act == ACT_TERROR_FALL ||
			 act == ACT_TERROR_JUMP_LANDING_HARD_NEUTRAL ||
			 act == ACT_TERROR_JUMP_LANDING_NEUTRAL || 
			 act == ACT_TERROR_JUMP_LANDING_HARD ||
			 act == ACT_TERROR_JUMP_LANDING );
}


//----------------------------------------------------------------------------------------------
int ZombieBotBody::SelectAnimationSequence( Activity activity ) const
{
	Infected *me = dynamic_cast< Infected * >( GetBot()->GetEntity() );

	// for death animations, select sequence that matches damage location
	if ( me && ( activity == ACT_TERROR_DIE_WHILE_RUNNING || activity == ACT_TERROR_DIE_FROM_STAND ) )
	{
		bool isFrontalHit = true;
		CBaseCombatCharacter *attacker = me->GetLastAttacker();
		if ( attacker )
		{
			Vector toAttacker = attacker->GetAbsOrigin() - me->GetAbsOrigin();
			Vector forward;

			me->GetVectors( &forward, NULL, NULL );

			isFrontalHit = ( DotProduct( forward, toAttacker ) > 0.0f );
		}

		Animevent hitPositionCategory = AE_INVALID;

		if ( me->IsAmbushVictim() )
		{
			// died from melee ambush
			hitPositionCategory = ( isFrontalHit ) ? AE_HIT_FRONT : AE_HIT_BACK;
		}
		else
		{
			switch( me->GetLastHitGroup() )
			{
			case HITGROUP_HEAD:
				hitPositionCategory = ( isFrontalHit ) ? AE_HIT_HEAD_FRONT : AE_HIT_HEAD_BACK;
				break;

			case HITGROUP_CHEST:
				hitPositionCategory = ( isFrontalHit ) ? AE_HIT_CHEST : AE_HIT_BACK_UPPER;
				break;

			case HITGROUP_STOMACH:
				hitPositionCategory = ( isFrontalHit ) ? AE_HIT_STOMACH : AE_HIT_BACK_LOWER;
				break;

			case HITGROUP_LEFTARM:
				hitPositionCategory = ( isFrontalHit ) ? AE_HIT_SHOULDER_LEFT_FRONT : AE_HIT_SHOULDER_LEFT_BACK;
				break;

			case HITGROUP_RIGHTARM:
				hitPositionCategory = ( isFrontalHit ) ? AE_HIT_SHOULDER_RIGHT_FRONT : AE_HIT_SHOULDER_RIGHT_BACK;
				break;

			case HITGROUP_LEFTLEG:
				hitPositionCategory = ( isFrontalHit ) ? AE_HIT_LEG_LEFT_FRONT : AE_HIT_LEG_LEFT_BACK;
				break;

			case HITGROUP_RIGHTLEG:
				hitPositionCategory = ( isFrontalHit ) ? AE_HIT_LEG_RIGHT_FRONT : AE_HIT_LEG_RIGHT_BACK;
				break;
			}
			/*
			AE_HIT_ARM_RIGHT_SEVERED,
			AE_HIT_ARM_LEFT_SEVERED,
			AE_HIT_LEG_RIGHT_SEVERED,
			AE_HIT_LEG_LEFT_SEVERED,
			*/
		}


		if ( hitPositionCategory != AE_INVALID )
		{
			// collect set of sequences which contain the anim event associated with this hit location
			CUtlVector< int > matchingSequences;
			CStudioHdr *model = m_nextBot->GetModelPtr();

			for( int i = 0; i < model->GetNumSeq(); ++i )
			{
				int seqActivity = GetSequenceActivity( model, i );

				if ( seqActivity == activity )
				{
					mstudioseqdesc_t &seqdesc = model->pSeqdesc( i );

					for ( int index = 0; index < (int)seqdesc.numevents; ++index )
					{
						mstudioevent_t *animEvent = seqdesc.pEvent( index );

						if ( animEvent && 
							( animEvent->type & AE_TYPE_NEWEVENTSYSTEM ) &&
							animEvent->event == hitPositionCategory )
						{
							// found a sequence with the desired anim event
							matchingSequences.AddToTail( i );
						}
					}
				}
			}

			if ( matchingSequences.Count() > 0 )
			{
				// select from the potential candidates at random
				return matchingSequences[ RandomInt( 0, matchingSequences.Count()-1 ) ];
			}
		}
	}

	// no match - use old system
	return ::SelectWeightedSequence( m_nextBot->GetModelPtr(), activity, m_nextBot->GetSequence() );
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Begin an animation activity, return false if we cant do that right now
 */
bool ZombieBotBody::StartActivity( Activity act, unsigned int flags )
{
	// if we're given the same activity, it's already started
	/*
	if ( act == m_animActivity )
	{
		return true;
	}
	*/
	if ( HasActivityType( ACTIVITY_UNINTERRUPTIBLE ) )
	{
		// can't interrupt current animation
		GetBot()->DebugConColorMsg( NEXTBOT_ANIMATION, Color( 255, 0, 0, 255 ),
			"IBody::StartActivity %s failed, current activity %s is ACTIVITY_UNINTERRUPTIBLE\n",
			ActivityList_NameForIndex( act ),
			ActivityList_NameForIndex( m_animActivity ) );
		return false;
	}

	/// @todo Define explicit animation transition system
	if ( m_animActivity == ACT_TERROR_FALL )
	{
		// falling is uninterruptible until we hit the ground, or a ladder
		ILocomotion *mover = GetBot()->GetLocomotionInterface();
		if ( mover && ( !mover->IsOnGround() && !mover->IsUsingLadder() ) )
		{
			GetBot()->DebugConColorMsg( NEXTBOT_ANIMATION, Color( 255, 0, 0, 255 ), "IBody::StartActivity failed, actor is falling\n" );
			return false;
		}
	}

	// use global function to retain randomness	
	MDLCACHE_CRITICAL_SECTION();

	if( act == ACT_TERROR_SHOVED_BACKWARD && m_nextBot->GetGender() == GENDER_RIOT_CONTROL && RandomInt( 1, 100 ) <= 50 )
	{
		// Riot guys tend to play more of the stumbles that expose their backside (sjb)
		switch( RandomInt(0,1) )
		{
		case 0:
			m_animSequence = m_nextBot->LookupSequence( "shoved_backward_04g" );
			break;
		case 1:
			m_animSequence = m_nextBot->LookupSequence( "shoved_backward_04j" );
			break;
		}
	}
	else
	{
		m_animSequence = SelectAnimationSequence( act );
	}
	
	if ( m_animSequence == ACTIVITY_NOT_AVAILABLE )
	{
		GetBot()->DebugConColorMsg( NEXTBOT_ANIMATION, Color( 255, 0, 0, 255 ), "IBody::StartActivity failed, activity not available\n" );
		return false;
	}

	if ( m_animActivity != ACT_INVALID )
	{
		// inform bot that the the current animation is being replaced
		GetBot()->OnAnimationActivityInterrupted( m_animActivity );
	}

	m_nextBot->SetPlaybackRate( 1.0f );
	m_nextBot->SetSequence( m_animSequence );
	m_nextBot->SetCycle( 0 );
	m_nextBot->ResetSequenceInfo();
	
	m_activityFlags = flags;
	m_animActivity = act;
	Assert( m_activityFlags == GetActivityFlags( act ) );
	
	/**
	 * @todo Need to differentiate between 'normal' activities like WALK_IDLE
	 * and 'transient' activities like FALL
	 */
	if ( !IsActivityTransitory( act ) && !( flags & ACTIVITY_TRANSITORY ) )
	{
		m_desiredAnimActivity = act;
		m_desiredActivityFlags = flags;
	}

	switch( m_animActivity )
	{
		case ACT_TERROR_SIT_FROM_STAND:
		case ACT_TERROR_SIT_TO_STAND:
		case ACT_TERROR_SIT_TO_STAND_ALERT:
		case ACT_TERROR_SIT_TO_LIE:
		case ACT_TERROR_LIE_FROM_STAND:
		case ACT_TERROR_LIE_TO_STAND:
		case ACT_TERROR_LIE_TO_STAND_ALERT:
		case ACT_TERROR_LIE_TO_SIT:
			m_isChangingPosture = true;
			break;
		
		default:
			m_isChangingPosture = false;
			break;
	}
		
	return true;
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Update body state
 */
void ZombieBotBody::Update( void )
{
	VPROF_BUDGET( "ZombieBotBody::Update", "NextBotExpensive" );

	// fudge in case frametime is zero (during pauses, etc)
	const float deltaT = GetUpdateInterval();

	ILocomotion *mover = GetBot()->GetLocomotionInterface();
	Infected *me = static_cast< Infected * >( GetBot()->GetEntity() );

	// update eye position and view vector
	if ( m_eyeAttachmentIndex && m_eyePollTimer.IsElapsed() )
	{		
		// getting the actual eye attachment position is INSANELY expensive
		m_nextBot->GetAttachment( m_eyeAttachmentIndex, m_eyeOffset, &m_viewVector );
		m_eyeOffset -= m_nextBot->GetAbsOrigin();

		// no need to be faster rate than this, even if attacking
		m_eyePollTimer.Start( me->GetEyeOffsetUpdateInterval() );
				
		if ( GetBot()->IsDebugging( NEXTBOT_LOOK_AT ) )
		{
			Vector eyePos = mover->GetFeet() + m_eyeOffset;
			NDebugOverlay::Line( eyePos, eyePos + 50.0f * m_viewVector, 255, 100, 0, false, 0.1f );
		}
	}

	// motion controlled animation drives the locomotor
	if ( HasActivityType( MOTION_CONTROLLED_XY | MOTION_CONTROLLED_Z ) )
	{
		bool ignored;
		Vector newPos;
		QAngle newAngles;

		if ( m_nextBot->GetIntervalMovement( deltaT, ignored, newPos, newAngles ) )
		{
			// override position and angles
			Vector oldPos = m_nextBot->GetAbsOrigin();
			
			Vector vel = (newPos - oldPos) / deltaT;
			
			if ( !HasActivityType( MOTION_CONTROLLED_XY ) )
			{
				// don't control XY velocity
				vel.x = m_nextBot->GetAbsVelocity().x;
				vel.y = m_nextBot->GetAbsVelocity().y;
			}
				
			if ( !HasActivityType( MOTION_CONTROLLED_Z ) )
			{
				// don't control Z velocity
				vel.z = m_nextBot->GetAbsVelocity().z;
			}
		
			m_nextBot->SetAbsVelocity( vel );
			
			m_nextBot->SetAbsAngles( newAngles );
			
			// use locomotor to move bot to handle collisions, falling, etc
			ILocomotion *mover = GetBot()->GetLocomotionInterface();
			if ( mover && !vel.IsZero() )
			{
				//
				// Ugly hack to allow Locomotor to temporarily
				// be able to change our position even though
				// we are in MOTION_CONTROL
				//
				m_hasMotionControlOverride = true;
				
				mover->DriveTo( newPos );
				
				m_hasMotionControlOverride = false;
			}
		}
	}

	// fall if we're plummeting through the air
	const float fallingSpeed = -5.0f;
	if ( !mover->IsOnGround() && !mover->IsUsingLadder() && m_nextBot->GetAbsVelocity().z < fallingSpeed )
	{
		// activity finished, but we're still in the air, we must fall
		StartActivity( ACT_TERROR_FALL );
	}


	// check if current animation has finished
	if ( m_nextBot->IsSequenceFinished() && !m_nextBot->SequenceLoops() )
	{
		// resume after a hard landing
		if ( IsActivityLandingAfterFalling( m_animActivity ) )
		{
			// need to clear here because landing hard is uninterruptable
			m_animActivity = ACT_INVALID;
			m_activityFlags = 0;

			// resume desired activity
			StartActivity( m_desiredAnimActivity, m_desiredActivityFlags );
		}
		else
		{
			// TRACKING DOWN LOOPING STAGGER ANIMS...
			//bool wasFinished = m_animActivity == ACT_INVALID;

			Activity finishedActivity = m_animActivity;
			if ( m_animActivity == ACT_INVALID )
			{
				// If we cleared the main activity to ACT_INVALID below last frame, and no
				// OnAnimationActivityComplete handler called StartActivity, we'll be on
				// the previous animation still, so we need to grab it's Activity from the
				// model and re-send that to OnAnimationActivityComplete.
				finishedActivity = m_nextBot->GetSequenceActivity( m_nextBot->GetSequence() );
			}

			// Unless m_animActivity has been cleared to ACT_INVALID, it should match the
			// entity's actual sequence.
			Assert( m_animActivity == ACT_INVALID || m_nextBot->GetSequenceActivity( m_nextBot->GetSequence() ) == m_animActivity );

			// clear the activity BEFORE invoking the event, since the event
			// can cause the activity to be changed
			m_animActivity = ACT_INVALID;
			m_activityFlags = 0;
			
// 			if ( !mover->IsOnGround() )
// 			{
// 				// activity finished, but we're still in the air, we must fall
// 				StartActivity( ACT_TERROR_FALL );
// 			}
			
			// inform bot that the animation is done
			GetBot()->OnAnimationActivityComplete( finishedActivity );

			/*
			// TRACKING DOWN LOOPING STAGGER ANIMS...
			if ( m_animActivity == ACT_INVALID && wasFinished )
			{
				switch ( m_nextBot->GetSequenceActivity( m_nextBot->GetSequence() ) )
				{
				case ACT_TERROR_SHOVED_FORWARD:
				case ACT_TERROR_SHOVED_BACKWARD:
				case ACT_TERROR_SHOVED_LEFTWARD:
				case ACT_TERROR_SHOVED_RIGHTWARD:
				case ACT_TERROR_SHOVED_BACKWARD_INTO_WALL:
				case ACT_TERROR_SHOVED_FORWARD_INTO_WALL:
				case ACT_TERROR_SHOVED_LEFTWARD_INTO_WALL:
				case ACT_TERROR_SHOVED_RIGHTWARD_INTO_WALL:
				case ACT_TERROR_SHOVED_BACKWARD_FROM_SIT:
				case ACT_TERROR_SHOVED_LEFTWARD_FROM_SIT:
				case ACT_TERROR_SHOVED_RIGHTWARD_FROM_SIT:
					{
						CUtlVector< const INextBot::NextBotDebugLineType * > lines;
						GetBot()->GetDebugHistory( NEXTBOT_DEBUG_ALL, &lines );

						Warning( "------------------ infected %d is stuck in a shoved anim!\n", GetBot()->GetEntity()->entindex() );
						for ( int i=0; i<lines.Count(); ++i )
						{
							Msg( "%s", lines[i]->data );
						}

						Assert( false );
					}
					break;

				default:
					break;
				}
			}
			*/
		}
		
		// did we just finish a posture change
		if ( m_isChangingPosture )
		{
			// posture transition complete
			m_actualPosture = m_desiredPosture;
			m_isChangingPosture = false;

			float halfWidth = GetHullWidth()/2.0f;
			Vector mins( -halfWidth, -halfWidth, 0 );
			Vector maxs( halfWidth, halfWidth, GetHullHeight() );
			GetBot()->GetEntity()->SetCollisionBounds( mins, maxs );
				
			if ( m_actualPosture == SIT )
			{
				StartActivity( ACT_TERROR_SIT_IDLE, MOTION_CONTROLLED_XY );
			}
			else if ( m_actualPosture == LIE )
			{
				StartActivity( ACT_TERROR_LIE_IDLE, MOTION_CONTROLLED_XY );
			}
			else 
			{
				StartActivity( ACT_TERROR_IDLE_NEUTRAL, MOTION_CONTROLLED_XY );
			}
		}
	}
	
	if ( HasActivityType( ENTINDEX_PLAYBACK_RATE ) )
	{
		// Hash by a multiple of entindex() so adjacent entindices get divergent rates, based on the assumption that
		// there's a high likelyhood that adjacent wanderers will have been populated at similar times and have similar
		// entindices.
		float hashVal = FastCos( (float)m_nextBot->entindex() );
		float rate = RemapVal( hashVal, -1, 1, 0.9, 1.1 );
		m_nextBot->SetPlaybackRate( rate );
	}

	if ( m_isChangingPosture || 
		 m_actualPosture == SIT || 
		 m_actualPosture == LIE ||
		 HasActivityType( MOTION_CONTROLLED_XY | MOTION_CONTROLLED_Z ) )
	{
		m_nextBot->StudioFrameAdvance();
		m_nextBot->DispatchAnimEvents( m_nextBot );
		return;
	}

	// set lean	
	const QAngle &lean = mover->GetDesiredLean();
	m_nextBot->SetPoseParameter( m_leanYawPoseParameter, lean.y );
	m_nextBot->SetPoseParameter( m_leanPitchPoseParameter, lean.x );

	Infected *infected = m_nextBot->MyInfectedPointer();
	if ( infected )
	{
		infected->SetClientLeanYaw( lean.y );
	}

	//
	// Update the pose parameters
	//
	Vector forward, right, up;
	m_nextBot->GetVectors( &forward, &right, &up );
	
	// move_x == 1.0 at full forward motion and -1.0 in full reverse
	if ( m_moveXPoseParameter >= 0 )
	{
		float forwardVel = DotProduct( m_nextBot->GetAbsVelocity(), forward );
		
		m_nextBot->SetPoseParameter( m_moveXPoseParameter, forwardVel / mover->GetRunSpeed() );
	}

	if ( m_moveYPoseParameter >= 0 )
	{
		float sideVel = DotProduct( m_nextBot->GetAbsVelocity(), right );

		m_nextBot->SetPoseParameter( m_moveYPoseParameter, sideVel / mover->GetRunSpeed() );
	}


	//
	// Match animation to movement rate to avoid feet-slippage	
	// apparently the ground speed changes during the sequence, so we have to recompute it
	//
	float speed = m_nextBot->GetAbsVelocity().Length();
	float animSpeed = m_nextBot->m_flGroundSpeed;
	
	if ( !HasActivityType( ENTINDEX_PLAYBACK_RATE ) && (HasActivityType( MOTION_CONTROLLED_XY ) || speed <= animSpeed || animSpeed <= 0.0f || !mover->IsOnGround()) )
	{
		// foot sync is handled by the move_x and move_y pose parameters
		m_nextBot->SetPlaybackRate( 1.0f );
	}
	else
	{
		// Clamp playback rate to avoid datatable warnings.  Anything faster would look silly, anyway.
		float playbackRate = clamp( speed / animSpeed, -4, 12 );
		m_nextBot->SetPlaybackRate( playbackRate );
	}
	
	// move the animation ahead in time	
	{
		m_nextBot->StudioFrameAdvance();
		m_nextBot->DispatchAnimEvents( m_nextBot );
	}
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Width of bot's collision hull in XY plane
 */
float ZombieBotBody::GetHullWidth( void ) const
{
	return 26.0f;
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Height of bot's current collision hull based on posture
 */
float ZombieBotBody::GetHullHeight( void ) const
{
	switch( GetActualPosture() )
	{
	case LIE:
		return 16.0f;

	case SIT:
	case CROUCH:
		return GetCrouchHullHeight();

	case STAND:
	default:
		return GetStandHullHeight();
	}
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Height of bot's collision hull when standing
 */
float ZombieBotBody::GetStandHullHeight( void ) const
{
	return 68.0f; // 72.0f;
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Height of bot's collision hull when crouched
 */
float ZombieBotBody::GetCrouchHullHeight( void ) const
{
	return 32.0f; // 48.0f;
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Return current collision hull minimums based on actual body posture
 */
const Vector &ZombieBotBody::GetHullMins( void ) const
{
	m_hullMins.x = -GetHullWidth()/2.0f;
	m_hullMins.y = m_hullMins.x;
	m_hullMins.z = 0.0f;

	return m_hullMins;
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Return current collision hull maximums based on actual body posture
 */
const Vector &ZombieBotBody::GetHullMaxs( void ) const
{
	m_hullMaxs.x = GetHullWidth()/2.0f;
	m_hullMaxs.y = m_hullMaxs.x;
	m_hullMaxs.z = GetHullHeight();

	return m_hullMaxs;
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Invoked when bot leaves ground for any reason
 */
void ZombieBotBody::OnLeaveGround( CBaseEntity *ground )
{
	// we can't fall if we own the Z motion
	if ( !HasActivityType( MOTION_CONTROLLED_Z ) )
	{
		// don't fall if we're in contact with a steep slope

		// Jumping up leaves the ground, too
//		StartActivity( ACT_TERROR_FALL );
	}
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Invoked when bot lands on the ground after being in the air
 */
void ZombieBotBody::OnLandOnGround( CBaseEntity *ground )
{
	if ( HasActivityType( MOTION_CONTROLLED_Z ) )
	{
		return;
	}

	if ( GetBot()->GetLocomotionInterface()->GetGroundSpeed() > ZombieFallingLandForwardSpeed.GetFloat() ) 
	{
		if ( m_nextBot->GetAbsVelocity().z < -ZombieFallingLandHardSpeed.GetFloat() )
		{
			// landing animation
			StartActivity( ACT_TERROR_JUMP_LANDING_HARD, MOTION_CONTROLLED_XY | ACTIVITY_UNINTERRUPTIBLE );
		}
		else if ( m_nextBot->GetAbsVelocity().z < -ZombieFallingLandSpeed.GetFloat() )
		{
			// landing animation
			StartActivity( ACT_TERROR_JUMP_LANDING, MOTION_CONTROLLED_XY | ACTIVITY_UNINTERRUPTIBLE );
		}
		else
		{
			// resume what we were doing
			StartActivity( m_desiredAnimActivity, m_desiredActivityFlags );
		}
	}
	else
	{
		if ( m_nextBot->GetAbsVelocity().z < -ZombieFallingLandHardSpeed.GetFloat() )
		{
			// landing animation
			StartActivity( ACT_TERROR_JUMP_LANDING_HARD_NEUTRAL, MOTION_CONTROLLED_XY | ACTIVITY_UNINTERRUPTIBLE );
		}
		else if ( m_nextBot->GetAbsVelocity().z < -ZombieFallingLandSpeed.GetFloat() )
		{
			// landing animation
			StartActivity( ACT_TERROR_JUMP_LANDING_NEUTRAL, MOTION_CONTROLLED_XY | ACTIVITY_UNINTERRUPTIBLE );
		}
		else
		{
			// resume what we were doing
			StartActivity( m_desiredAnimActivity, m_desiredActivityFlags );
		}
	}
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Invoked when bot is injured
 */

// these cache away string lookups
static int g_InfectedHurtEvent = 0;
static HSOUNDSCRIPTHANDLE g_InfectedIgniteScream = SOUNDEMITTER_INVALID_HANDLE;
static HSOUNDSCRIPTHANDLE g_InfectedBulletImpact = SOUNDEMITTER_INVALID_HANDLE;
static HSOUNDSCRIPTHANDLE g_ZombieShot = SOUNDEMITTER_INVALID_HANDLE;

void ZombieBotBody::OnInjured( const CTakeDamageInfo &info )
{
	// fire damage may catch us on fire
	if ( info.GetDamageType() & DMG_BURN )
	{
		if ( !m_nextBot->IsOnFire() )
		{
			m_nextBot->Ignite( 9999.0f, info.GetAttacker() );
			if ( !UTIL_IsLowViolence() )
			{
				m_nextBot->EmitSound( "Zombie.IgniteScream", g_InfectedIgniteScream );
			}
		}

		const int InfectedScorchRate = 5;
		const int InfectedDarkestScorch = 75; // lowest RGB we can scorch to (HL2 zombies scorch to 50, but that's very dark)
		m_nextBot->Scorch( InfectedScorchRate, InfectedDarkestScorch );
	}
	else if ( info.GetDamageType() & DMG_BULLET )
	{
		m_nextBot->EmitSound( "Zombie.BulletImpact", g_InfectedBulletImpact );
	}

	// fire an event for sharpshooter award
	if( m_nextBot->m_lifeState == LIFE_ALIVE )
	{
		// vocalize taking the hit
		if(m_vocalizeInjuryTimer.IsElapsed() && (info.GetDamageType() & DMG_BURN) == 0)
		{
			m_vocalizeInjuryTimer.Start(ZombieVocalizeShotInterval.GetFloat());
			m_nextBot->EmitSound( "Zombie.Shot", g_ZombieShot );
		}

		// update survivor
		CTerrorPlayer *pPlayer = ToTerrorPlayer( info.GetAttacker() );
		if ( pPlayer && pPlayer->IsOnASurvivorTeam() )
		{
			Music *pMusic = pPlayer->GetMusic();
			if( pMusic )
			{
				float damage = info.GetDamage();
				pMusic->m_doDamage += damage;
			}
		}

		IGameEvent * event = gameeventmanager->CreateEvent( "infected_hurt", false, &g_InfectedHurtEvent );
		if ( event )
		{
			CBaseEntity * attacker = info.GetAttacker();
			if ( attacker && attacker->IsPlayer() )
			{
				CBasePlayer *player = ToBasePlayer( attacker );
				event->SetInt("attacker", player->GetUserID() );
			}
			else
			{
				event->SetInt("attacker", 0 ); // hurt by "world"
			}

			if ( (info.GetDamageType() & (DMG_BLAST|DMG_BURN)) != 0 )
			{
				event->SetInt( "hitgroup", HITGROUP_GENERIC );
			}
			else
			{
				event->SetInt( "hitgroup", m_nextBot->GetLastHitGroup() );
			}

			event->SetInt("entityid", m_nextBot->entindex() );
			event->SetInt("amount", info.GetDamage() );
			event->SetInt("type", info.GetDamageType() );

			gameeventmanager->FireEvent( event );
		}

		// Send the burned event
		if ( info.GetDamageType() & DMG_BURN ) 
		{
			// Send a burning Infected event
			IGameEvent *burnEvent = gameeventmanager->CreateEvent( "zombie_ignited" );
			if ( burnEvent )
			{
				CBaseEntity * attacker = info.GetAttacker();

				if ( attacker && attacker->IsPlayer() )
				{
					CBasePlayer *player = ToBasePlayer( attacker );
					burnEvent->SetInt("userid", player->GetUserID() );
				}
				else
				{
					burnEvent->SetInt("userid", 0 ); // hurt by "world"
				}

				burnEvent->SetInt( "gender", m_nextBot->GetGender() );
				burnEvent->SetInt( "entityid", m_nextBot->entindex() );
				burnEvent->SetString( "victimname", "Infected" );
				burnEvent->SetBool( "fire_ammo", (info.GetDamageType() & DMG_BULLET) != 0 );
				gameeventmanager->FireEvent( burnEvent );
			}
		}
	}
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * Invoked when the bot's model has been changed
 */
void ZombieBotBody::OnModelChanged( void )
{
	CBaseCombatCharacter *me = GetBot()->GetEntity();
	
	if ( me == NULL )
		return;

	m_eyeAttachmentIndex = me->LookupAttachment( "forward" );

	m_moveXPoseParameter = me->LookupPoseParameter( "move_x" );
	m_moveYPoseParameter = me->LookupPoseParameter( "move_y" );
	m_bodyYawPoseParameter = me->LookupPoseParameter( "body_yaw" );
	m_bodyPitchPoseParameter = me->LookupPoseParameter( "body_pitch" );
	m_leanYawPoseParameter = me->LookupPoseParameter( "lean_yaw" );
	m_leanPitchPoseParameter = me->LookupPoseParameter( "lean_pitch" );
}


//---------------------------------------------------------------------------------------------------------------------------
/**
 * When a QC-file animation event is triggered by the current animation sequence
 */
void ZombieBotBody::OnAnimationEvent( animevent_t *event )
{
	NextBotCombatCharacter *pEntity = m_nextBot ? m_nextBot->GetEntity() : NULL;
	if ( pEntity && !pEntity->IsA( ZOMBIE_WITCH ) )
		return;

	// emit footsteps
	switch ( event->event )
	{
	case AE_FOOTSTEP_LEFT:
	case AE_FOOTSTEP_RIGHT:
		{
			bool isLeftFoot = (event->event == AE_FOOTSTEP_LEFT);

			NextBotCombatCharacter *pEntity = m_nextBot ? m_nextBot->GetEntity() : NULL;
			if ( pEntity )
			{
				bool kneesInWater, feetInWater;
				switch( pEntity->GetWaterLevel() )
				{
					case WL_NotInWater:	default:	feetInWater = kneesInWater = false; break;
					case WL_Feet:					feetInWater = true; kneesInWater = false; break;
					case WL_Waist: case WL_Eyes:	feetInWater = kneesInWater = true; break;			
				}

				pEntity->PlayFootstepSound( pEntity->GetAbsOrigin(), isLeftFoot, feetInWater, kneesInWater, false );
			}
			break;
		}
	}
}

