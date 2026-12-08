//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: new survivor behavior for l4d1 survivors
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "strtools.h"

#include "datacache/imdlcache.h"

#include "func_break.h"
#include "func_breakablesurf.h"
#include "func_elevator.h"
#include "obstacle_pushaway.h"

#include "checkpoint.h"
#include "survivorbot/survivorbot.h"
#include "survivorbot/survivorbehavior/survivorbehavior.h"
#include "survivorbot/survivorbehavior/l4d1survivorbehavior.h"
#include "survivorbot/survivorbehavior/l4d1survivorminigunattack.h"

#include "survivorbot/survivorbehavior/survivorescapeflames.h"
#include "survivorbot/survivorbehavior/survivorclosedoor.h"
#include "survivorbot/survivorbehavior/checkpointbehavior/survivorcheckpointleaving.h"
#include "survivorbot/survivorbehavior/checkpointbehavior/survivorcheckpointreached.h"
#include "survivorbot/survivorbehavior/elevatorbehavior/survivorelevatorenter.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorescapeladderambush.h"
#include "survivorbot/survivorbehavior/survivorgiveitem.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"

#include "zombiebot/witch/witch.h"

#include "weapons/terrorweapon.h"
#include "terrorfunctorutils.h"
#include "doors.h"
#include "basepropdoor.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar SurvivorBotHindranceRange;

//----------------------------------------------------------------------------------------------
SurvivorAction *L4D1SurvivorBehavior::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttack;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult L4D1SurvivorBehavior::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	me->FlashlightTurnOn();

	return Continue();
}

ConVar l4d1_survivor_give_item( "l4d1_survivor_give_item", "0", FCVAR_DEVELOPMENTONLY );

//----------------------------------------------------------------------------------------------
/**
* Basic SurvivorBot behavior when not under attack
*/
SurvivorActionResult L4D1SurvivorBehavior::Update( SurvivorBot *me, float interval )
{
	//const SurvivorTeamSituation &team = me->GetTeamSituation();

	/*
	if ( !TheDirector->HasAnySurvivorLeftSafeArea() )
	{
		// we are in the initial checkpoint/player start of this map
		return SuspendFor( new SurvivorCheckpointLeaving, "Haven't left the initial checkpoint yet" );
	}*/
	
	/*
	// are we on an elevator?
	if ( me->GetMovingPlatform() != NULL )
	{
		// we have entered an elevator
		return SuspendFor( new SurvivorElevatorEnter, "I entered an elevator" );
	}*/
	
	// if we're under attack, the only thing we can do is retaliate
	if ( me->IsAvailable() )
	{
		// if someone is in big trouble, help them (time-critical)
		//PERFORM( SaveFriendsInImmediateTrouble );

		if ( m_timer.IsElapsed() )
		{
			// throttle behavior checks
			m_timer.Start( RandomFloat( 1.0f, 2.0f ) );

			// are there any goodies nearby to collect?
			PERFORM( L4D1_ScavengeNearbyItems );

			if ( me->GetCharacter() == SURVIVOR_MANAGER )
			{
				// find a minigun to use
				PERFORM( L4D1_InteractWithUsables );
			}
			else
			{
				if ( l4d1_survivor_give_item.GetBool() )
				{
					return SuspendFor( new SurvivorAttractAndGiveItem );
				}

				if ( !me->GetLocomotionInterface()->IsAttemptingToMove() && TheDirector->L4D1SurvivorClaimItemGiveIfSet() )
				{
					return SuspendFor( new SurvivorAttractAndGiveItem );
				}
			}			
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult L4D1SurvivorBehavior::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	me->FlashlightTurnOn();

	return Continue();
}

//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult L4D1SurvivorBehavior::OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result /*= NULL */ )
{
	return TryContinue();
}

//----------------------------------------------------------------------------------------------
/**
* Count the number of threatening Infected
*/
class ThreatCounter
{
public:
	ThreatCounter( void )
	{
		m_count = 0;
	}

	bool operator() ( CBaseEntity *who, const Vector &pos, float when )
	{
		INextBot *bot = who->MyNextBotPointer();
		if ( bot && bot->GetBodyInterface()->IsArousal( IBody::INTENSE ) )
		{
			++m_count;
		}
		return true;
	}

	int m_count;
};


//----------------------------------------------------------------------------------------------
/**
* We have recognized something in our visual field
*/
SurvivorEventDesiredResult L4D1SurvivorBehavior::OnSight( SurvivorBot *me, CBaseEntity *subject )
{
	ThreatCounter threatCounter;
	me->GetVisionInterface()->ForEachRecognized( threatCounter );

	// if we see a lot of Infected, warn the team
	const int many = 8;
	if ( threatCounter.m_count >= many )
	{
		me->Say( "SurvivorBotWarnIncoming", SurvivorBot::SAY_IMPORTANT, RandomFloat( 0.5f, 1.0f ) );
	}

	return TryContinue();
}

//----------------------------------------------------------------------------------------------------------
/**
* Are we in a hurry?
*/
QueryResultType	L4D1SurvivorBehavior::ShouldHurry( const INextBot *me ) const
{
	return ANSWER_UNDEFINED;
}


//----------------------------------------------------------------------------------------------------------
/**
* Return true if we should wait for 'blocker' that is across our path somewhere up ahead.
*/
QueryResultType L4D1SurvivorBehavior::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	if ( blocker == IS_ANY_HINDRANCE_POSSIBLE )
		return ANSWER_YES;

	if ( me->IsRangeGreaterThan( blocker, SurvivorBotHindranceRange.GetFloat() ) )
	{
		// too far away
		return ANSWER_NO;
	}

	// wait for fellow Survivors to move out of the way
	if ( IsASurvivorTeam( blocker->GetTeamNumber() ) )
	{
		// tangled paths thru a close knot of friends make this very problematic
		// for now, friends never hinder us
		return ANSWER_NO;
	}

	if ( blocker->GetTeamNumber() == TEAM_ZOMBIE )
	{
		// the Infected always hinder us
		if ( !blocker->MyCombatCharacterPointer()->IsA( ZOMBIE_TANK ) && 
			!blocker->MyCombatCharacterPointer()->IsA( ZOMBIE_WITCH ) &&
			me->GetVisionInterface()->IsAbleToSee( blocker, IVision::DISREGARD_FOV ) )
		{
			return ANSWER_YES;
		}
	}

	return ANSWER_UNDEFINED;
}


//----------------------------------------------------------------------------------------------------------
/**
* Given a subject, return the world space position we should aim at
*/
Vector L4D1SurvivorBehavior::SelectTargetPoint( const INextBot *me, const CBaseCombatCharacter *subject ) const
{
	if ( subject == NULL )
	{
		return vec3_origin;
	}

	Vector targetPoint = subject->GetAbsOrigin();

	Vector threatMins, threatMaxs;
	subject->CollisionProp()->WorldSpaceAABB( &threatMins, &threatMaxs );

	// about eye-height
	float zOffset = 0.85f;

	if ( subject->IsA( ZOMBIE_WITCH ) || subject->IsA( ZOMBIE_HUNTER ) )
	{
		// aim low since they are usually crouched or even lower
		zOffset = 0.25f;
	}
	else if ( subject->IsA( ZOMBIE_JOCKEY ) )
	{
		// aim low on a jockey as long as he's not riding someone
		const CTerrorPlayer *pJockey = ToTerrorPlayer( subject );
		if ( pJockey && !pJockey->IsJockeyAttacker() )
		{
			zOffset = 0.25f;
		}
	}
	else if ( const_cast< CBaseCombatCharacter * >( subject )->MyInfectedPointer() )
	{
		Infected *infected = const_cast< CBaseCombatCharacter * >( subject )->MyInfectedPointer();

		if ( infected->IsStumbling() )
		{
			MDLCACHE_CRITICAL_SECTION();

			// stumblers often fall to the ground - aim carefully
			Vector pos;
			QAngle angles;
			const_cast< CBaseCombatCharacter * >( subject )->GetAttachment( "Head", pos, angles );

			return pos;			
		}
		else if ( infected->GetLocomotionInterface()->IsScrambling() )
		{
			MDLCACHE_CRITICAL_SECTION();

			// aim at climber's heads
			Vector pos;
			QAngle angles;
			const_cast< CBaseCombatCharacter * >( subject )->GetAttachment( "Head", pos, angles );

			return pos;			
		}
		else
		{
			switch( infected->GetBodyInterface()->GetActualPosture() )
			{
			case IBody::STAND:
				zOffset = 0.6f;
				break;

			case IBody::CROUCH:
			case IBody::SIT:
				zOffset = 0.5f;
				break;

			case IBody::LIE:
				zOffset = 0.25f;
				break;
			}
		}
	}

	targetPoint.z += zOffset * ( threatMaxs.z - threatMins.z );

	return targetPoint;
}


//----------------------------------------------------------------------------------------------------------
/**
* Return the more dangerous of the two threats
*/
CBaseCombatCharacter *L4D1SurvivorBehavior::SelectMoreDangerousThreat( const INextBot *meNextBot, const CBaseCombatCharacter *baseSubject, CBaseCombatCharacter *threat1, CBaseCombatCharacter *threat2 ) const	
{
	const SurvivorBot *me = meNextBot->MySurvivorBotPointer();
	const CTerrorPlayer *subject = ToTerrorPlayer( baseSubject );

	if ( me->GetIntentionInterface()->IsImmediatelyDangerousTo( subject, threat1 ) )
	{
		if ( me->GetIntentionInterface()->IsImmediatelyDangerousTo( subject, threat2 ) )
		{
			// both are immediately dangerous
			return SelectCloserThreat( subject, threat1, threat2 );
		}

		return threat1;
	}
	else if ( me->GetIntentionInterface()->IsImmediatelyDangerousTo( subject, threat2 ) )
	{
		return threat2;
	}

	// neither are immediately dangerous

	ZombieClassType type1 = me->ClassifyZombie( threat1 );
	ZombieClassType type2 = me->ClassifyZombie( threat2 );

	// Tanks are always dangerous. If one is active, pay attention to it.
	if ( type1 != type2 )
	{
		if ( type1 == ZOMBIE_TANK )
		{
			return threat1;
		}
		else if ( type2 == ZOMBIE_TANK )
		{
			return threat2;
		}
	}

	// choose the more dangerous of the two threats, even if neither are immediately dangerous to me
	if ( me->GetIntentionInterface()->IsDangerousTo( subject, threat1 ) )
	{
		if ( me->GetIntentionInterface()->IsDangerousTo( subject, threat2 ) )
		{
			// both are dangerous, attend to the closer one
			return SelectCloserThreat( subject, threat1, threat2 );
		}

		return threat1;
	}
	else if ( me->GetIntentionInterface()->IsDangerousTo( subject, threat2 ) )
	{
		return threat2;
	}

	// neither are dangerous - just pick the closer one
	return SelectCloserThreat( subject, threat1, threat2 );
}


//----------------------------------------------------------------------------------------------------------
CBaseCombatCharacter *L4D1SurvivorBehavior::SelectCloserThreat( const CTerrorPlayer *subject, CBaseCombatCharacter *threat1, CBaseCombatCharacter *threat2 ) const
{
	float range1 = ( subject->GetAbsOrigin() - threat1->GetAbsOrigin() ).LengthSqr();
	float range2 = ( subject->GetAbsOrigin() - threat2->GetAbsOrigin() ).LengthSqr();

	if ( range1 < range2 )
	{
		return threat1;
	}

	return threat2;
}

//----------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult L4D1SurvivorBehavior::OnCommandApproach( SurvivorBot *me, const Vector &pos, float range )
{
	return TrySuspendFor( new SurvivorDebugApproach( pos ), RESULT_CRITICAL, "Got debug command to move somewhere" );
}