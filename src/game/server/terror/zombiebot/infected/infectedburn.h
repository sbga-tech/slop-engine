// InfectedBurn.h
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _INFECTED_BURN_H_
#define _INFECTED_BURN_H_

#include "infected.h"

//----------------------------------------------------------------------------------------------
/**
 * Run around on fire until we die
 */
class InfectedBurn : public ZombieAction
{
public:
	virtual ZombieActionResult OnStart( Infected *me, ZombieAction *priorAction )
	{
		m_curve = RandomFloat( -40.0f, 40.0f );
		m_lifeTimer.Start( RandomFloat( 5.0f, 8.0f ) );
		m_inFireTimer.Invalidate();
		
		return Continue();
	}
	
	virtual ZombieActionResult Update( Infected *me, float interval )
	{
		ZombieBotBody *body = me->GetBodyInterface();
		if ( body && !body->IsActivity( ACT_TERROR_RUN_ON_FIRE ) && !body->IsActivity( ACT_TERROR_LADDER_DISMOUNT ) )
		{
			body->StartActivity( ACT_TERROR_RUN_ON_FIRE, IBody::MOTION_CONTROLLED_XY );
		}

		if ( m_inFireTimer.IsElapsed() )
		{
			// curve a bit while burning
			me->SetLocalAngles( me->GetLocalAngles() + QAngle( 0, m_curve * interval, 0 ) );
		}

		// scream in pain
		if ( m_screamTimer.IsElapsed() )
		{
			if ( !UTIL_IsLowViolence() )
			{
				me->Vocalize( "Zombie.IgniteScream", MUST_SAY );
			}
			m_screamTimer.Start( RandomFloat( 1.0f, 3.0f ) );
		}

		if ( m_lifeTimer.IsElapsed() )
		{
			// burned up - become a ragdoll
			CTakeDamageInfo info;
			me->BecomeRagdoll( info, vec3_origin );
			return Done();
		}

		return Continue();
	}

	//----------------------------------------------------------------------------------------------
	/**
	 * If we bump anything, ragdoll
	 */
	ZombieEventDesiredResult OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
	{
		CTakeDamageInfo info;
		me->BecomeRagdoll( info, vec3_origin );
		return TryDone();
	}

	//----------------------------------------------------------------------------------------------
	/**
	 * If we are shoved, ragdoll
	 */
	ZombieEventDesiredResult OnShoved( Infected *me, CBaseEntity *other )
	{
		CTakeDamageInfo info;
		me->BecomeRagdoll( info, vec3_origin );
		return TryDone();
	}

	//----------------------------------------------------------------------------------------------
	/**
	 * We can still be injured by other things while burning
	 */
	virtual ZombieEventDesiredResult OnInjured( Infected *me, const CTakeDamageInfo &info )
	{
		if ( info.GetDamageType() & DMG_BURN )
		{
			// still in the fire
			m_inFireTimer.Start( RandomFloat( 0.3f, 0.6f ) );
		}

		// headshots still pop heads, even on fire
		if ( me->GetLastHitGroup() == HITGROUP_HEAD )
		{
			return TryChangeTo( me->CreateDeathAction( info ), RESULT_CRITICAL );
		}

		return TryContinue();
	}


	virtual const char *GetName( void ) const	{ return "InfectedBurn"; }

private:
	float m_curve;					// rotation we add as we move around	
	CountdownTimer m_screamTimer;
	CountdownTimer m_lifeTimer;
	CountdownTimer m_inFireTimer;	
};


#endif // _INFECTED_BURN_H_
