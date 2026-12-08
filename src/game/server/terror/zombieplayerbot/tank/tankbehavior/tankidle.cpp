// TankIdle.cpp	
// The Tank has not yet seen any Survivors
// Author: Michael Booth, May 2008

#include "cbase.h"

#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "director.h"
#include "abilities/baseability.h"

#include "nextbot/nextbot.h"
#include "nextbot/nextbotbodyinterface.h"
#include "nextbot/nextbotvisioninterface.h"
#include "nextbot/nextbotlocomotioninterface.h"

#include "nextbot/nextbotbehavior.h"
#include "nextbot/path/nextbotpathfollow.h"
#include "nextbot/behavior/behaviormoveto.h"
#include "zombiebot/infected/infected.h"

#include "../tank.h"
#include "tankidle.h"
#include "tankattack.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar NextBotBlind;


//----------------------------------------------------------------------------------------------
TankIdle::TankIdle( void )
{
}


//----------------------------------------------------------------------------------------------
ActionResult< Tank > TankIdle::OnStart( Tank *me, Action< Tank > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::NEUTRAL );
	body->SetDesiredPosture( IBody::STAND );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ActionResult< Tank > TankIdle::Update( Tank *me, float interval )
{
	// don't check my FOV, etc, we care more that a Survivor saw me than I saw a Survivor
	if ( TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR, VMT_DISREGARD_FOV | VMT_DISREGARD_LIGHT | VMT_DISREGARD_OBSCURED ) )
	{
		// we see something to smash - attack!
		return ChangeTo( new TankAttack, "We see a victim!" );
	}

	CTerrorPlayer *leader = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();
	if ( leader && leader->GetFlowDistance() > me->GetFlowDistance() + 500.0f )
	{
		// the team has passed me by - attack!
		return ChangeTo( new TankAttack, "The Survivors have passed me by!" );
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Tank > TankIdle::OnInjured( Tank *me, const CTakeDamageInfo &info )
{
	// Send the 'tank_ignited' event if we get burn damage
	if ( info.GetDamageType() & DMG_BURN )
	{
		const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( info.GetAttacker() );

		if ( attackingPlayer )
		{
			// Send a burning witch event
			IGameEvent *event = gameeventmanager->CreateEvent( "zombie_ignited" );
			if ( event )
			{
				event->SetInt( "userid", attackingPlayer->GetUserID() );
				event->SetInt( "entityid", me->entindex() );
				event->SetString( "victimname", "Tank" );
				gameeventmanager->FireEvent( event );
			}
		}
	}


	if ( info.GetAttacker() && IsASurvivorTeam( info.GetAttacker()->GetTeamNumber() ) )
	{
		// a Survivor hurt us - attack!
		return TryChangeTo( new TankAttack, RESULT_CRITICAL, "Ouch!" );
	}

	// keep on attacking
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Tank > TankIdle::OnContact( Tank *me, CBaseEntity *other, CGameTrace *result )
{
	CTerrorPlayer *player = ToTerrorPlayer( other );
	if ( player && player->IsOnASurvivorTeam() )
	{
		// a Survivor touched us - attack!
		return TryChangeTo( new TankAttack, RESULT_CRITICAL, "Don't touch me!" );
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Tank > TankIdle::OnShoved( Tank *me, CBaseEntity *pusher )
{
	// somebody shoved me - attack!
	return TryChangeTo( new TankAttack, RESULT_CRITICAL, "Don't push me!" );
}


//----------------------------------------------------------------------------------------------
/**
 * Commanded to attack, probably due to Boomer vomit IT
 */
EventDesiredResult< Tank > TankIdle::OnCommandAttack( Tank *me, CBaseEntity *victim )
{
	// do NOT attack if a PanicEvent was triggered - too harsh
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * For debugging
 */
EventDesiredResult< Tank > TankIdle::OnCommandApproach( Tank *me, const Vector &pos, float range )
{
	return TrySuspendFor( new BehaviorMoveTo< Tank, InfectedPathCost >( pos ), RESULT_CRITICAL, "Debug move to" );
}
