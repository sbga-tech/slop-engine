// WitchAngry.cpp	
// Something is irritating the Witch...
// Author: Michael Booth, September 2006
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "activitylist.h"
#include "award.h"
#include "director.h"
#include "terrorplayer.h"

#include "zombiebot/witch/witch.h"
#include "zombiebot/witch/behavior/witchidle.h"
#include "zombiebot/witch/behavior/witchangry.h"
#include "zombiebot/witch/behavior/witchattack.h"
#include "zombiebot/witch/behavior/witchretreat.h"
#include "zombiebot/infected/infectedshoved.h"
#include "zombiebot/infected/infectedblinded.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------------
WitchAngry::WitchAngry( float vocalDelay )
{
	m_vocalTimer.Start( vocalDelay );
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchAngry::OnStart( Infected *me, ZombieAction *priorAction )
{
	ZombieBotBody *body = me->GetBodyInterface();
	if ( body )
	{
		body->SetArousal( IBody::ALERT );
		body->StartActivity( ACT_TERROR_WITCH_ANGRY, IBody::MOTION_CONTROLLED_XY );
		body->SetDesiredPosture( IBody::STAND );
	}
	
	// we need this because OnContact is invoked AFTER Update
	m_minAngryTimer.Start( 1.0f );
	
	m_lastRage = 0.0f;
	
	// angry face
	me->SetFlexWeight( "wrinkler", 1.0f );

	// dialogue
	g_ResponseQueueManager.GetQueue()->Add( "WitchStartAngry", NULL, 0.0f, kDRT_ANY, me );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult WitchAngry::Update( Infected *me, float interval )
{
	Witch *witch = (Witch *)me;
	
	Growl( witch );

	// If we were injured by a Survivor very recently, attack!
	// This is used when we are shoved by an explosion. Once we recover, the injured event is in the past.
	if ( me->GetTimeSinceLastInjury( TEAM_SURVIVOR ) < 5.0f && 
		 me->GetLastAttacker() && 
		 WitchAttack::IsValidEnemy( me->GetLastAttacker() ) &&
		 !(IsInCommentaryMode() && me->GetLastAttacker()->IsPlayer() && !((CBasePlayer *)me->GetLastAttacker())->IsBot() ) ) //ignore attacks from humans in commentary mode
	{
		return SuspendFor( new WitchAttack( me->GetLastAttacker() ), "Resumed Angry when recently attacked" );
	}


	ZombieBotVision *vision = me->GetVisionInterface();
	CBaseEntity *threat = vision->GetPrimaryRecognizedThreat();
	if ( threat )
	{
		const float bufferRange = 50.0f;
		float nonThreatenRange = bufferRange + ( witch->IsHostileToMe( threat ) ? ZombieWitchThreatHostileRange.GetFloat() : ZombieWitchThreatNormalRange.GetFloat() );
		if ( me->IsRangeGreaterThan( threat, nonThreatenRange ) )
		{
			// no threat
			threat = NULL;
		}
	}


	if ( threat )
	{
		// look at the threat
		me->GetBodyInterface()->AimHeadTowards( threat, IBody::IMPORTANT, 1.0f );
	}

	if ( m_minAngryTimer.IsElapsed() && !threat )
	{
		// no threats visible, and no-one is touching me - calm down
		witch->ChangeRageLevel( -ZombieWitchRelaxRate.GetFloat() * interval );
		
		if ( witch->GetRageLevel() <= 0.0f )
		{
			// completely calm again
			AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch set to Idle for calming down.\n", me->entindex() ) );
			return ChangeTo( new WitchIdle );
		}
	}
	else
	{
		float annoyFactor = 1.0f;
		
		if ( threat )
		{
			if ( witch->IsHostileToMe( threat ) )
			{
				CBaseCombatCharacter *actor = threat->MyCombatCharacterPointer();
				
				if ( actor && actor->IsLookingTowards( me, DIRECTLY_AT_ME ) )
				{
					// hate flashlight pointing at me, etc
					annoyFactor = ZombieWitchHostileAtMeAnger.GetFloat();
				}
				else
				{
					// annoyed by nearby flashlights, gunfire, etc
					annoyFactor = 0.5f * ZombieWitchHostileAtMeAnger.GetFloat();
				}
			}
			
			float range = witch->GetRangeTo( threat );
			if ( range > ZombieWitchThreatNormalRange.GetFloat() )
			{
				// scale down as we reach perimeter
				annoyFactor *= 1.0f - ( range - ZombieWitchThreatNormalRange.GetFloat() ) / ( ZombieWitchThreatHostileRange.GetFloat() - ZombieWitchThreatNormalRange.GetFloat() );
			}

			if ( GetDifficulty() == DIFFICULTY_EASY )
			{
				// Witches are less sensitive in EASY
				annoyFactor *= 0.5f;
			}
		}
		
		// get angry
		witch->ChangeRageLevel( annoyFactor * ZombieWitchAngerRate.GetFloat() * interval );

		if ( threat )
			AWARD_LOG( 3, UTIL_VarArgs( "(%d) -WitchHarassment- Witch set to Rage of %.2f by %s(%d) by being annoying.\n", me->entindex(), witch->GetRageLevel(), ToTerrorPlayer(threat) ? ToTerrorPlayer(threat)->GetPlayerName() : "entity", ToTerrorPlayer(threat) ? ToTerrorPlayer(threat)->GetUserID() : threat->entindex() ) );
		else
			AWARD_LOG( 3, UTIL_VarArgs( "(%d) -WitchHarassment- Witch set to Rage of %.2f with no threatening cause.\n", me->entindex(), witch->GetRageLevel() ) );
	}
	
	if ( m_minAngryTimer.IsElapsed() && witch->GetRageLevel() >= 1.0f && WitchAttack::IsValidEnemy( threat ) )
	{
		// attack!
		AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch set to Attack by %s(%d) for maxing out Rage.\n", me->entindex(), ToTerrorPlayer(threat) ? ToTerrorPlayer(threat)->GetPlayerName() : "entity", ToTerrorPlayer(threat) ? ToTerrorPlayer(threat)->GetUserID() : threat->entindex() ) );
		return SuspendFor( new WitchAttack( threat ) );
	}

	return Continue();
}


//--------------------------------------------------------------------------------------------------------------
ZombieActionResult WitchAngry::OnSuspend( Infected *me, ZombieAction *interruptingAction )
{
	// end angry face
	me->SetFlexWeight( "wrinkler", 0.0f );

	return Continue();
}


//--------------------------------------------------------------------------------------------------------------
ZombieActionResult WitchAngry::OnResume( Infected *me, ZombieAction *interruptingAction )
{
	// restart angry face
	me->SetFlexWeight( "wrinkler", 1.0f );

	return Continue();
}



//--------------------------------------------------------------------------------------------------------------
void WitchAngry::OnEnd( Infected *me, ZombieAction *nextAction )
{
	// end angry face
	me->SetFlexWeight( "wrinkler", 0.0f );
}


//--------------------------------------------------------------------------------------------------------------
/**
 * Growl proportional to our rage
 */
void WitchAngry::Growl( Witch *me )
{
	float rage = me->GetRageLevel();
	
	// growl at survivors threatening us
	const char *sfx = NULL;

	const float rageLow = 0.3f;
	const float rageMedium = 0.6f;

	if ( rage < rageLow )
	{
		sfx = "WitchZombie.GrowlLow";
	}
	else if ( rage < rageMedium )
	{
		sfx = "WitchZombie.GrowlMedium";

		if ( m_lastRage < rageLow )
		{
			// always growl if we crossed a rage threshold going up
			m_vocalTimer.Invalidate();
		}
	}
	else
	{
		sfx = "WitchZombie.GrowlHigh";

		if ( m_lastRage < rageMedium )
		{
			// always growl if we crossed a rage threshold going up
			m_vocalTimer.Invalidate();
		}
	}

	if ( m_vocalTimer.IsElapsed() )
	{
		// growl and scream in rage
		me->EmitSound( sfx );

		if ( rage < rageMedium )
		{
			m_vocalTimer.Start( RandomFloat( 0.75f, 1.5f ) );
		}
		else
		{
			// high rage sounds are a bit longer and are scream-y instead of growl-y
			m_vocalTimer.Start( RandomFloat( 1.5f, 2.0f ) );
		}
	}

	ZombieBotBody *body = me->GetBodyInterface();
	if ( body )
	{
		const float ragePostureChange = 0.54f;

		if ( m_lastRage < ragePostureChange && rage >= ragePostureChange )
		{
			// switch to very agitated animation 
			if ( !body->IsActivity( ACT_TERROR_WITCH_ANGRY_HIGH ) )
			{
				body->StartActivity( ACT_TERROR_WITCH_ANGRY_HIGH, IBody::MOTION_CONTROLLED_XY );
			}
		}
		else if ( m_lastRage >= ragePostureChange && rage < ragePostureChange )
		{
			// switch to calmer animation 
			if ( !body->IsActivity( ACT_TERROR_WITCH_ANGRY ) )
			{
				body->StartActivity( ACT_TERROR_WITCH_ANGRY, IBody::MOTION_CONTROLLED_XY );
			}
		}
	}


	m_lastRage = rage;
}


//----------------------------------------------------------------------------------------------
/**
 * If a Survivor hurts us, attack them
 */
ZombieEventDesiredResult WitchAngry::OnInjured( Infected *me, const CTakeDamageInfo &info )
{
	// ouch! maximum rage!
	Witch *witch = (Witch *)me;
	witch->ChangeRageLevel( 1.0f );

	if ( info.GetAttacker() &&
		WitchAttack::IsValidEnemy( info.GetAttacker() ) &&
		!(IsInCommentaryMode() && info.GetAttacker()->IsPlayer() && !((CBasePlayer *)info.GetAttacker())->IsBot()) ) //ignore human players in commentary mode
	{
		AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch set to Attack by %s(%d) for hurting her.\n", me->entindex(), ToTerrorPlayer(info.GetAttacker()) ? ToTerrorPlayer(info.GetAttacker())->GetPlayerName() : "entity", ToTerrorPlayer(info.GetAttacker()) ? ToTerrorPlayer(info.GetAttacker())->GetUserID() : info.GetAttacker()->entindex() ) );
		return TrySuspendFor( new WitchAttack( info.GetAttacker() ) );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Something bumped into us
 */
ZombieEventDesiredResult WitchAngry::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	if ( other && other->IsAlive() && other->IsPlayer() )
	{
		// get angry fast if someone's touching me
		Witch *witch = (Witch *)me;
		witch->ChangeRageLevel( ZombieWitchHostileAtMeAnger.GetFloat() * ZombieWitchAngerRate.GetFloat() * gpGlobals->frametime );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Something tried to push us
 */
ZombieEventDesiredResult WitchAngry::OnShoved( Infected *me, CBaseEntity *pusher )
{
	// ouch! maximum rage!
	Witch *witch = (Witch *)me;
	witch->ChangeRageLevel( 1.0f );

	if ( pusher &&
		WitchAttack::IsValidEnemy( pusher ) &&
		!(IsInCommentaryMode() && pusher->IsPlayer() && !((CBasePlayer *)pusher)->IsBot()) ) //let it slide for human players in commentary mode)
	{
		// don't wake up when shoved by PZs
		CTerrorPlayer *pPlayer = dynamic_cast<CTerrorPlayer*>( pusher );
		if ( pPlayer && pPlayer->GetTeamNumber() == TEAM_ZOMBIE )
			return TryContinue();

		// dont touch me!
		AWARD_LOG( 2, UTIL_VarArgs( "(%d) -WitchHarassment- Witch set to Attack by %s(%d) for shoving her.\n", me->entindex(), ToTerrorPlayer(pusher) ? ToTerrorPlayer(pusher)->GetPlayerName() : "entity", ToTerrorPlayer(pusher) ? ToTerrorPlayer(pusher)->GetUserID() : pusher->entindex() ) );
		return TrySuspendFor( new WitchAttack( pusher ) );
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * Blinded by the light
 */
ZombieEventDesiredResult WitchAngry::OnBlinded( Infected *me, CBaseEntity *blinder )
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
ZombieEventDesiredResult WitchAngry::OnHitByVomitJar( Infected *me, CBaseEntity *attacker )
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
ZombieEventDesiredResult WitchAngry::OnCommandAttack( Infected *me, CBaseEntity *victim )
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

