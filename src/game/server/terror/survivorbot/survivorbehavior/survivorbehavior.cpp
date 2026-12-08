// SurvivorBehavior.cpp	
// Basic Survivor behavior
// Author: Michael Booth, November 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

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
#include "survivorbot/survivorbehavior/survivorescapeflames.h"
#include "survivorbot/survivorbehavior/survivorclosedoor.h"
#include "survivorbot/survivorbehavior/checkpointbehavior/survivorcheckpointleaving.h"
#include "survivorbot/survivorbehavior/checkpointbehavior/survivorcheckpointreached.h"
#include "survivorbot/survivorbehavior/elevatorbehavior/survivorelevatorenter.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorescapeladderambush.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"

#include "zombiebot/witch/witch.h"

#include "weapons/terrorweapon.h"
#include "terrorfunctorutils.h"
#include "doors.h"
#include "basepropdoor.h"
#include "terrorgamerules.h"
#include "director_challenge.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar SurvivorBotHindranceRange( "sb_hindrance_range", "150", FCVAR_CHEAT );
ConVar SurvivorBotThreatVeryCloseRange( "sb_threat_very_close_range", "150", FCVAR_CHEAT );

//----------------------------------------------------------------------------------------------
SurvivorAction *SurvivorBehavior::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttack;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorBehavior::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_goalCheckpoint = TheTerrorNavMesh()->GetLastCheckpoint();
	me->FlashlightTurnOn();
	m_didLeaveCheckpoint = false;

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * Basic SurvivorBot behavior when not under attack
 */
SurvivorActionResult SurvivorBehavior::Update( SurvivorBot *me, float interval )
{
	const SurvivorTeamSituation &team = me->GetTeamSituation();

	if ( !TheDirector->HasAnySurvivorLeftSafeArea() && !m_didLeaveCheckpoint )
	{
		// we are in the initial checkpoint/player start of this map
		m_didLeaveCheckpoint = true;
		return SuspendFor( new SurvivorCheckpointLeaving, "Haven't left the initial checkpoint yet" );
	}

	if ( m_goalCheckpoint && m_goalCheckpoint->ContainsArea( (TerrorNavArea *)me->GetLastKnownArea() ) )
	{
		// we have reached the goal checkpoint and the end of the map
		bool bReachedCheckpoint = true;

		if( me->ShouldLeaveSaferoomToHelpTeammates() )
		{
			bReachedCheckpoint = false;
		}

		if( bReachedCheckpoint )
		{
			return SuspendFor( new SurvivorCheckpointReached, "I reached the checkpoint!" );
		}
	}

	// are we on an elevator?
	if ( me->GetMovingPlatform() != NULL )
	{
		// we have entered an elevator
		return SuspendFor( new SurvivorElevatorEnter, "I entered an elevator" );
	}

	// if we're under attack, the only thing we can do is retaliate
	if ( me->IsAvailable() )
	{
		// if someone is in big trouble, help them (time-critical)
		PERFORM( SaveFriendsInImmediateTrouble );

		if ( m_timer.IsElapsed() )
		{
			// throttle behavior checks
			m_timer.Start( RandomFloat( 1.0f, 2.0f ) );

			// keep team healthy
			PERFORM( UseHealingItems );

			// help friends who cant help themselves
			PERFORM( RescueImmobilizedFriends );

			// are there any goodies nearby to collect?
			PERFORM( ScavengeNearbyItems );

			// See if there is something that we should be trying to use to get items or advance the plot
			PERFORM( InteractWithUsables );
		}


		//
		// Close doors behind
		//
		bool shouldCloseDoor = !me->IsInCombat();

		// if we've fallen behind, give up on going back to close doors
		if ( team.m_leader )
		{
			const float nearGroupRange = 750.0f;
			const Path *pathToLeader = team.GetPathToFriend( team.m_leader );
			if ( !pathToLeader || pathToLeader->GetLength() > nearGroupRange )
			{
				shouldCloseDoor = false;
			}
		}

		if ( shouldCloseDoor )
		{
			if ( m_closeDoorTimer.HasStarted() && m_closeDoorTimer.IsElapsed() && m_doorToClose.Get() != NULL )
			{
				m_closeDoorTimer.Invalidate();

				if ( m_doorToClose->IsDoorOpen() && !m_doorToClose->IsDoorClosing() )
				{
					return SuspendFor( new SurvivorCloseDoor( m_doorToClose ), "Closing door behind us" );
				}
			}
		}
		else
		{
			// forget about the door
			m_closeDoorTimer.Invalidate();
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorBehavior::OnResume( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	me->FlashlightTurnOn();

	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorBehavior::OnInjured( SurvivorBot *me, const CTakeDamageInfo &info )
{
	// if we're attacked on a ladder - get off!
	if ( me->GetLocomotionInterface()->IsUsingLadder() )
	{
		return TrySuspendFor( new SurvivorEscapeLadderAmbush, RESULT_CRITICAL, "I'm being attacked while helpless on a ladder!" );
	}

	if( info.GetAttacker() != NULL && info.GetAttacker()->MyInfectedPointer() != NULL )
	{
		me->GetIntentionInterface()->AddThreat( info.GetAttacker()->MyInfectedPointer() );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * We just started to burn!
 */
SurvivorEventDesiredResult SurvivorBehavior::OnIgnite( SurvivorBot *me )
{
	return TrySuspendFor( new SurvivorEscapeFlames, RESULT_CRITICAL, "I'm burning!" );
}

SurvivorEventDesiredResult SurvivorBehavior::OnEnteredSpit( SurvivorBot *me )
{
	return TrySuspendFor( new SurvivorEscapeSpit, RESULT_CRITICAL, "I'm in acid spit!" );
}

//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorBehavior::OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result /*= NULL */ )
{
	IBody *body = me->GetBodyInterface();
	
	if ( other )
	{	
		// don't "press" use every frame, or it will be "held down" and wont trigger "impulse" uses
		if ( ( gpGlobals->framecount & 0x1 ) && me->IsUseableEntity( other, 0 ) && ( FClassnameIs( other, "prop_door*" ) || FClassnameIs( other, "func_door*" ) ) )
		{
			CBasePropDoor *door = dynamic_cast< CBasePropDoor * >( other );

			if ( door )
			{
				if ( door->IsDoorLocked() )
				{
					me->PressUseButton();
				}
				else if ( !door->IsDoorOpen() && !door->IsDoorOpening() && !door->IsDoorClosing() )
				{
					// open it
					body->AimHeadTowards( door->WorldSpaceCenter(), IBody::CRITICAL, 1.0f, &g_SurvivorBotUseOnReply, "Look at door to open it" );
				}
			}
			else	// func_door
			{
				CBaseDoor *door = dynamic_cast< CBaseDoor * >( other );
				if ( door )
				{
					if ( door->m_bLocked )
					{
						me->PressUseButton();
					}
					else
					{
						body->AimHeadTowards( door->WorldSpaceCenter(), IBody::CRITICAL, 1.0f, &g_SurvivorBotUseOnReply, "Look at door to open it" );
					}
				}
			}
		}
		else 
		{
			// We need to package along the amount and type of damage we intend to do
			CTakeDamageInfo info( me, me, me->GetActiveWeapon(), vec3_origin, vec3_origin, ZombieGunDamage.GetFloat(), DMG_CLUB );
			if ( IsBreakableEntity( other, false, false, &info ) && TheDirector->GetChallengeMode()->CanTargetEntity( other ) )
			{
				body->AimHeadTowards( other->WorldSpaceCenter(), IBody::CRITICAL, 1.0f, &g_SurvivorBotMeleeOnReply, "Melee smash breakable in our way" );
			}
		}
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorBehavior::OnShoved( SurvivorBot *me, CBaseEntity *pusher )
{
	// if a human player shoved me, assume we did something bad and apologize
	if ( pusher && pusher->IsPlayer() )
	{
		CTerrorPlayer *player = ToTerrorPlayer( pusher );
		if ( !player->IsFakeClient() )
		{
			me->Say( "SurvivorBotWasShoved", SurvivorBot::SAY_IMPORTANT, RandomFloat( 1.0f, 2.0f ) );
		}
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorBehavior::OnOtherKilled( SurvivorBot *me, CBaseCombatCharacter *victim, const CTakeDamageInfo &info )
{
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * A new threat has come to our attention
 */
SurvivorEventDesiredResult SurvivorBehavior::OnThreatChanged( SurvivorBot *me, CBaseEntity *threat )
{
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorBehavior::OnPickUp( SurvivorBot *me, CBaseEntity *item, CBaseCombatCharacter *giver )
{
	if ( item && giver && !me->IsSelf( giver ) )
	{
		// someone just gave us something - thank them
		me->Say( "SurvivorBotThanksForGift", SurvivorBot::SAY_INTERESTING, RandomFloat( 1.0f, 2.0f ), giver );
	}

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
SurvivorEventDesiredResult SurvivorBehavior::OnSight( SurvivorBot *me, CBaseEntity *subject )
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


//----------------------------------------------------------------------------------------------
class ZombieBossFilter
{
public:
	ZombieBossFilter( ZombieClassType type )
	{
		m_type = type;
	}

	bool operator() ( INextBot *bot )
	{
		if ( bot->GetEntity()->MyCombatCharacterPointer() )
		{
			return bot->GetEntity()->MyCombatCharacterPointer()->IsA( m_type );
		}
		return false;
	}

	ZombieClassType m_type;
};


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorBehavior::OnSpokeConcept( SurvivorBot *me, CBaseCombatCharacter *who, AIConcept_t concept, AI_Response *response )
{
	CTerrorPlayer *them = static_cast< CTerrorPlayer * >( who );

	if ( FStrEq( concept, "PlayerAskReady" ) )
	{
		// bots are always ready, and agree with whatever the player wants to do
		CFmtStr modifiers( "Subject:%s", DescribeSubject( them ) );
		me->SpeakIfAllowed( "SurvivorBotYesReady", SPEECH_PRIORITY_NORMAL, modifiers );
	}
	else if ( FStrEq( concept, "PlayerHurrah" ) )
	{
		// agree with celebrating player
		CFmtStr modifiers( "Subject:%s", DescribeSubject( them ) );
		me->SpeakIfAllowed( "SurvivorBotHurrahAlso", SPEECH_PRIORITY_NORMAL, modifiers );
	}
	else if ( FStrEq( concept, "PlayerWarnWitch" ) )
	{
		// someone warned us about the Witch - attend to her
		ZombieBossFilter witchFilter( ZOMBIE_WITCH );
		INextBot *witch = TheNextBots().GetClosestBot( me->GetAbsOrigin(), witchFilter );
		if ( witch )
		{
			me->GetIntentionInterface()->AddThreat( witch->GetEntity() );
		}
		else if ( me->IsDebugging( NEXTBOT_ERRORS ) )
		{
			DevMsg( "%3.2f: %s: Someone called out 'witch', but there is no Witch!\n", gpGlobals->curtime, me->GetDebugIdentifier() );
		}
	}
	else if ( FStrEq( concept, "PlayerWarnTank" ) )
	{
		// someone warned us about the Tank - attend to him
		ZombieBossFilter tankFilter( ZOMBIE_TANK );
		INextBot *tank = TheNextBots().GetClosestBot( me->GetAbsOrigin(), tankFilter );
		if ( tank )
		{
			me->GetIntentionInterface()->AddThreat( tank->GetEntity() );
		}
		else if ( me->IsDebugging( NEXTBOT_ERRORS ) )
		{
			DevMsg( "%3.2f: %s: Someone called out 'tank', but there is no Tank!\n", gpGlobals->curtime, me->GetDebugIdentifier() );
		}
	}


	if ( FStrEq( concept, "PlayerMoveOn" ) || FStrEq( concept, "PlayerHurryUp" ) ||
		 FStrEq( concept, "PlayerStayTogether" ) || FStrEq( concept, "PlayerFollowMe" ) )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( them ) );

		const float closeRange = 400.0f;
		if ( me->IsDistanceBetweenLessThan( who, closeRange ) )
		{
			me->SpeakIfAllowed( "SurvivorBotReassureNearby", SPEECH_PRIORITY_NORMAL, modifiers );
		}
		else if ( me->IsAvailable() )
		{
			me->SpeakIfAllowed( "SurvivorBotReassureComing", SPEECH_PRIORITY_NORMAL, modifiers );
		}

		// hustle for a bit
		m_hurryTimer.Start( RandomFloat( 10.0f, 20.0f ) );
	}

	// if someone says "thank you" and we recently did them a favor, reply "you're welcome"
	if ( FStrEq( concept, "PlayerThanks" ) && me->IsFriendInMyDebt( them ) )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( them ) );
		me->SpeakIfAllowed( "SurvivorBotYouAreWelcome", SPEECH_PRIORITY_NORMAL, modifiers );
	}

	if ( FStrEq( concept, "PlayerKillThatLight" ) )
	{
		// shut off our flashlight
		me->InhibitFlashlight( RandomFloat( 30.0f, 45.0f ) );

		CFmtStr modifiers( "Subject:%s", DescribeSubject( them ) );
		me->SpeakIfAllowed( "SurvivorBotYesFlashlightOff", SPEECH_PRIORITY_NORMAL, modifiers );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------------------
/**
 * When bot enters a new navigation area
 */
SurvivorEventDesiredResult SurvivorBehavior::OnNavAreaChanged( SurvivorBot *me, CNavArea *newArea, CNavArea *oldArea )
{
	// close doors behind us
	TerrorNavArea *exitedArea = (TerrorNavArea *)oldArea;
	if ( exitedArea && exitedArea->GetDoor() != NULL )
	{
		// is the whole team through the door?
		const SurvivorTeamSituation &team = me->GetTeamSituation();

		if ( team.m_rearFlow >= exitedArea->GetFlowDistance() )
		{
			// everyone is through the door - close it
			CBasePropDoor *door = dynamic_cast< CBasePropDoor * >( exitedArea->GetDoor() );
			if ( door )
			{
				m_closeDoorTimer.Start( RandomFloat( 0.5f, 0.7f ) );
				m_doorToClose = door;
			}
		}
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorBehavior::OnCommandApproach( SurvivorBot *me, const Vector &pos, float range )
{
	return TrySuspendFor( new SurvivorDebugApproach( pos ), RESULT_CRITICAL, "Got debug command to move somewhere" );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Are we in a hurry?
 */
QueryResultType	SurvivorBehavior::ShouldHurry( const INextBot *me ) const
{
	if ( m_hurryTimer.HasStarted() && !m_hurryTimer.IsElapsed() )
	{
		// a human told us to hurry up
		return ANSWER_YES;
	}

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		// always hurry in VS mode
		return ANSWER_YES;
	}

	return ANSWER_UNDEFINED;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if we should wait for 'blocker' that is across our path somewhere up ahead.
 */
QueryResultType SurvivorBehavior::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	if ( blocker == IS_ANY_HINDRANCE_POSSIBLE )
		return ANSWER_YES;

	if ( CTerrorGameRules::IsVersusMode() )
	{
		// in VS, don't wait, push through
		return ANSWER_NO;
	}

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

	// if we're close to the next checkpoint - RUN in there
	SurvivorBot *bot = (SurvivorBot *)me;
	if ( bot->IsNearCheckpoint() )
	{
		return ANSWER_NO;
	}

	// if the team is near the exit checkpoint and at least one human is ahead of us - RUN
	const SurvivorTeamSituation &team = bot->GetTeamSituation();
	if ( team.m_leaderHuman != NULL && bot->IsBehind( team.m_leaderHuman ) && team.IsAnyTeammateNearCheckpoint() )
	{
		return ANSWER_NO;
	}

	// if the rescue vehicle is here - RUUUN!
	if ( TheDirector->IsFinale() && TheDirector->IsFinaleVehicleReady() )
	{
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
Vector SurvivorBehavior::SelectTargetPoint( const INextBot *me, const CBaseCombatCharacter *subject ) const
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
CBaseCombatCharacter *SurvivorBehavior::SelectMoreDangerousThreat( const INextBot *meNextBot, const CBaseCombatCharacter *baseSubject, CBaseCombatCharacter *threat1, CBaseCombatCharacter *threat2 ) const	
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
CBaseCombatCharacter *SurvivorBehavior::SelectCloserThreat( const CTerrorPlayer *subject, CBaseCombatCharacter *threat1, CBaseCombatCharacter *threat2 ) const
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
//----------------------------------------------------------------------------------------------------------
ConVar SurvivorBotDebugApproachWaitTime( "sb_debug_apoproach_wait_time", "5", FCVAR_CHEAT, "How long a SurvivorBot waits once it reaches its debug move-to spot" );

SurvivorDebugApproach::SurvivorDebugApproach( const Vector &pos )
{
	m_pos = pos;
}


//----------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorDebugApproach::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsApproach( m_pos ) );
	return Continue();
}


//----------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorDebugApproach::Update( SurvivorBot *me, float interval )
{
	const float closeRange = 25.0f;
	if ( me->IsRangeLessThan( m_pos, closeRange ) )
	{
		if ( m_timer.HasStarted() )
		{
			if ( m_timer.IsElapsed() )
			{
				return Done( "Debug move to finished" );
			}
		}
		else
		{
			m_timer.Start( SurvivorBotDebugApproachWaitTime.GetFloat() );
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------------------
void SurvivorDebugApproach::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->GetIntentionInterface()->PopLegsStack();
}


//----------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorDebugApproach::OnCommandApproach( SurvivorBot *me, const Vector &pos, float range )
{
	m_pos = pos;
	me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsApproach( pos ) );
	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorDebugApproach::OnCommandApproach( SurvivorBot *me, CBaseEntity *leader )
{
	me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsApproach( leader ) );
	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------------------
QueryResultType SurvivorDebugApproach::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	return ANSWER_NO;
}


//----------------------------------------------------------------------------------------------------------
QueryResultType	SurvivorDebugApproach::ShouldHurry( const INextBot *me ) const
{
	return ANSWER_YES;
}


