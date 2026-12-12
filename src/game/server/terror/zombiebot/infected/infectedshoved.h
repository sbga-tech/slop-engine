// InfectedShoved.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_SHOVED_H_
#define _INFECTED_SHOVED_H_

#include "activitylist.h"

#include "infected.h"
#include "infectedalert.h"
#include "infectedflee.h"
#include "namedpoints.h"

extern ConVar ZombieShoveFriendSpeed;


//----------------------------------------------------------------------------------------------
/**
 * Stumble backwards from a shove
 */
class InfectedShoved : public ZombieAction
{
public:
	InfectedShoved( CBaseEntity *pusher, ZombieAction *nextAction = NULL )
	{
		m_pusher = pusher;
		if ( pusher )
		{
			m_pusherPosition = pusher->WorldSpaceCenter();
		}
		else
		{
			m_pusherPosition = vec3_origin;
		}

		m_nextAction = nextAction;
	}

	//---------------------------------------------------------------------------------
	~InfectedShoved()
	{
		if ( m_nextAction )
		{
			// Shove Action was ended before it completed - destroy unused nextAction
			delete m_nextAction;
			m_nextAction = NULL;
		}
	}

	//---------------------------------------------------------------------------------
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction )
	{
		if ( me->HasInfectedFlags( INFECTED_FLAG_FLEE ) )
		{
			CTerrorPlayer *pPusher = ToTerrorPlayer( m_pusher );
			if ( pPusher && pPusher->IsOnASurvivorTeam() )
			{
				if ( m_nextAction)
					delete m_nextAction;

				m_nextAction = new InfectedFlee();
			}
		}

		// start reaction		
		ILocomotion *mover = me->GetLocomotionInterface();

		if ( mover->IsUsingLadder() ||			// cant be shoved on a ladder
			 !StartShovedActivity( me ) )		// cant do shove animation for some reason
		{
			// change to "next" Action if we have one
			if ( m_nextAction )
			{
				ZombieAction *next = m_nextAction;

				// clear the pointer since it is becoming active
				m_nextAction = NULL;

				return ChangeTo( next );
			}

			return Done();
		}
		
		me->EmitSound( "Weapon.HitInfected" );

		if ( me->IsA( ZOMBIE_WITCH ) )
		{
			if ( !me->IsOnFire() )
			{
				me->EmitSound( "WitchZombie.Rage" );
			}
		}
		else
		{
			me->Vocalize( "Zombie.Shoved", MUST_SAY );
		}
		
		return Continue();
	}


	//---------------------------------------------------------------------------------
	virtual ZombieEventDesiredResult OnAnimationActivityComplete( Infected *me, int activity )
	{
		bool isDone = false;
		
		switch ( activity )
		{
			case ACT_TERROR_SHOVED_FORWARD:
			case ACT_TERROR_SHOVED_BACKWARD:
			case ACT_TERROR_SHOVED_LEFTWARD:
			case ACT_TERROR_SHOVED_RIGHTWARD:
			case ACT_TERROR_SHOVED_BACKWARD_INTO_WALL:
			case ACT_TERROR_SHOVED_FORWARD_INTO_WALL:
			case ACT_TERROR_SHOVED_LEFTWARD_INTO_WALL:
			case ACT_TERROR_SHOVED_RIGHTWARD_INTO_WALL:
				isDone = true;
				break;

			case ACT_TERROR_SHOVED_BACKWARD_FROM_SIT:
			case ACT_TERROR_SHOVED_LEFTWARD_FROM_SIT:
			case ACT_TERROR_SHOVED_RIGHTWARD_FROM_SIT:
				// this activity ends with us standing
				me->GetBodyInterface()->SetDesiredPosture( IBody::STAND );
				isDone = true;
				break;
		}
		
		if ( isDone )
		{
			// change to "next" Action if we have one
			if ( m_nextAction )
			{
				ZombieAction *next = m_nextAction;

				// clear the pointer since it is becoming active
				m_nextAction = NULL;

				return TryChangeTo( next );
			}

			return TryDone();
		}
		
		return TryContinue();
	}


	//---------------------------------------------------------------------------------
	virtual ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *pusher )
	{
		return Named::InfectedShoved_OnShoved.Invoke( [&]() -> ZombieEventDesiredResult
		{
		// re-shove
		StartShovedActivity( me );

		return TryToSustain();
		}, this, me, pusher );
	}


	//---------------------------------------------------------------------------------
	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info )
	{
		// don't react until shove is completed
		return TryToSustain();
	}


	//---------------------------------------------------------------------------------
	virtual ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result = NULL )
	{
		float speed = me->GetAbsVelocity().Length();
		
		if ( speed > ZombieShoveFriendSpeed.GetFloat() )
		{
			INextBot *them = dynamic_cast< INextBot * >( other );
			if ( them )
			{
				// we were shoved into another NextBot - shove them, too
				them->OnShoved( me );
			}
		}
		
		// if we stumble into a wall, react to it
		const float bumpSpeed = 50.0f;
		if ( speed > bumpSpeed && 
			 result && 
			 result->DidHitWorld() && 
			 !result->startsolid &&
			 result->plane.normal.z < 0.5f )
		{	
			IBody *body = me->GetBodyInterface();
			if ( body )
			{
				if ( body->IsActivity( ACT_TERROR_SHOVED_BACKWARD ) )
				{
					body->StartActivity( ACT_TERROR_SHOVED_BACKWARD_INTO_WALL, IBody::MOTION_CONTROLLED_XY );
				}
				else if ( body->IsActivity( ACT_TERROR_SHOVED_FORWARD ) )
				{
					body->StartActivity( ACT_TERROR_SHOVED_FORWARD_INTO_WALL, IBody::MOTION_CONTROLLED_XY );
				}
				else if ( body->IsActivity( ACT_TERROR_SHOVED_LEFTWARD ) )
				{
					body->StartActivity( ACT_TERROR_SHOVED_LEFTWARD_INTO_WALL, IBody::MOTION_CONTROLLED_XY );
				}
				else if ( body->IsActivity( ACT_TERROR_SHOVED_RIGHTWARD ) )
				{
					body->StartActivity( ACT_TERROR_SHOVED_RIGHTWARD_INTO_WALL, IBody::MOTION_CONTROLLED_XY );
				}
			}
		}
		
		return TryToSustain();
	}


	//---------------------------------------------------------------------------------
	/**
	 * Don't collide with others if we're both stumbling from a shove
	 */
	virtual bool IsAbleToBlockMovementOf( const INextBot *botInMotion ) const
	{
		if ( botInMotion )
		{
			IBody *theirBody = const_cast< INextBot * >( botInMotion )->GetBodyInterface();
			if ( theirBody )
			{
				if ( theirBody->IsActivity( ACT_TERROR_SHOVED_FORWARD ) ||
					 theirBody->IsActivity( ACT_TERROR_SHOVED_BACKWARD ) ||
					 theirBody->IsActivity( ACT_TERROR_SHOVED_LEFTWARD ) ||
					 theirBody->IsActivity( ACT_TERROR_SHOVED_RIGHTWARD ) )
				{
					// we're both being shoved - don't block
					return false;
				}
			}
		}
		
		return true;
	}


	virtual const char *GetName( void ) const	{ return "InfectedShoved"; }
	
private:
	CHandle< CBaseEntity > m_pusher;
	Vector m_pusherPosition;			// because pusher may be deleted by the time we need it (ie: grenades)
	ZombieAction *m_nextAction;
	
	/**
	 * Start appropriate animation based on direction of the shove
	 */
	bool StartShovedActivity( Infected *me )
	{
		// start reaction		
		IBody *body = me->GetBodyInterface();

		Vector to = m_pusherPosition - me->GetAbsOrigin();
		to.z = 0.0f;
		to.NormalizeInPlace();

		Vector forward = me->GetEntity()->BodyDirection2D();

		const float c45 = 0.7071f;
		float dotForward = DotProduct( to, forward );

		if ( dotForward > c45 )
		{
			if ( body->IsActualPosture( IBody::STAND ) )
			{
				if ( !body->StartActivity( ACT_TERROR_SHOVED_BACKWARD, IBody::MOTION_CONTROLLED_XY ) )
				{
					return false;
				}

				// make sure desired posture matches in case we were in the process of changing it
				body->SetDesiredPosture( IBody::STAND );
			}
			else if ( body->IsActualPosture( IBody::SIT ) )
			{
				if ( !body->StartActivity( ACT_TERROR_SHOVED_BACKWARD_FROM_SIT, IBody::MOTION_CONTROLLED_XY ) )
				{
					// no sitting stumble - fall back to standing stumble
					if ( !body->StartActivity( ACT_TERROR_SHOVED_BACKWARD, IBody::MOTION_CONTROLLED_XY ) )
					{
						return false;
					}

					// make sure desired posture matches in case we were in the process of changing it
					body->SetDesiredPosture( IBody::STAND );
				}

				// make sure desired posture matches in case we were in the process of changing it
				body->SetDesiredPosture( IBody::SIT );
			}
			else
			{
				return false;
			}

			// align angles to pushaway vector
			QAngle angles;
			VectorAngles( to, angles );
			me->SetAbsAngles( angles );
		}
		else if ( dotForward < -c45 )
		{
			if ( body->IsActualPosture( IBody::STAND ) || body->IsActualPosture( IBody::SIT ) )
			{
				if ( !body->StartActivity( ACT_TERROR_SHOVED_FORWARD, IBody::MOTION_CONTROLLED_XY ) )
				{
					return false;
				}

				// make sure desired posture matches in case we were in the process of changing it
				body->SetDesiredPosture( IBody::STAND );
			}
			else
			{
				return false;
			}

			// align angles to pushaway vector
			QAngle angles;
			VectorAngles( -to, angles );
			me->SetAbsAngles( angles );
		}
		else
		{
			Vector side( -forward.y, forward.x, 0.0f );

			if ( DotProduct( to, side ) > c45 )
			{
				if ( body->IsActualPosture( IBody::STAND ) )
				{
					if ( !body->StartActivity( ACT_TERROR_SHOVED_RIGHTWARD, IBody::MOTION_CONTROLLED_XY ) )
					{
						return false;
					}

					// make sure desired posture matches in case we were in the process of changing it
					body->SetDesiredPosture( IBody::STAND );
				}
				else if ( body->IsActualPosture( IBody::SIT ) )
				{
					if ( !body->StartActivity( ACT_TERROR_SHOVED_RIGHTWARD_FROM_SIT, IBody::MOTION_CONTROLLED_XY ) )
					{
						// no sitting stumble - fall back to standing stumble
						if ( !body->StartActivity( ACT_TERROR_SHOVED_RIGHTWARD, IBody::MOTION_CONTROLLED_XY ) )
						{
							return false;
						}

						// make sure desired posture matches in case we were in the process of changing it
						body->SetDesiredPosture( IBody::STAND );
					}

					// make sure desired posture matches in case we were in the process of changing it
					body->SetDesiredPosture( IBody::SIT );
				}
				else
				{
					return false;
				}

				// align angles to pushaway vector
				QAngle angles;
				VectorAngles( Vector( to.y, -to.x, 0 ), angles );
				me->SetAbsAngles( angles );
			}
			else
			{
				if ( body->IsActualPosture( IBody::STAND ) )
				{
					if ( !body->StartActivity( ACT_TERROR_SHOVED_LEFTWARD, IBody::MOTION_CONTROLLED_XY ) )
					{
						return false;
					}

					// make sure desired posture matches in case we were in the process of changing it
					body->SetDesiredPosture( IBody::STAND );
				}
				else if ( body->IsActualPosture( IBody::SIT ) )
				{
					if ( !body->StartActivity( ACT_TERROR_SHOVED_LEFTWARD_FROM_SIT, IBody::MOTION_CONTROLLED_XY ) )
					{
						// no sitting stumble - fall back to standing stumble
						if ( !body->StartActivity( ACT_TERROR_SHOVED_LEFTWARD, IBody::MOTION_CONTROLLED_XY ) )
						{
							return false;
						}

						// make sure desired posture matches in case we were in the process of changing it
						body->SetDesiredPosture( IBody::STAND );
					}

					// make sure desired posture matches in case we were in the process of changing it
					body->SetDesiredPosture( IBody::SIT );
				}
				else
				{
					return false;
				}

				// align angles to pushaway vector
				QAngle angles;
				VectorAngles( Vector( -to.y, to.x, 0 ), angles );
				me->SetAbsAngles( angles );
			}
		}

		return true;
	}
};



#endif // _INFECTED_SHOVED_H_