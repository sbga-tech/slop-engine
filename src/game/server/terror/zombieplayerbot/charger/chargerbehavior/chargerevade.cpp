//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=====================================================================================//
// In the evade behavior, a Charger whose 'cover is blown' seeks to escape the Survivor's
// gunfire and try for an attack at a later time. Where possible, the Charger's special
// ability is used in an evasive fashion, to quickly escape danger.
//=====================================================================================//
#include "cbase.h"
#include "director.h"
#include "abilities/baseability.h"
#include "nextbot/nextbotbodyinterface.h"
#include "nextbot/nextbotvisioninterface.h"
#include "nextbot/nextbotlocomotioninterface.h"

#include "../charger.h"
#include "chargerevade.h"
#include "chargerchargeatvictim.h"
#include "nextbot/behavior/behaviormoveto.h"
#include "zombiebot/infected/infected.h"		// for path cost

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar ZombieAttackFlowRange;

//----------------------------------------------------------------------------------------------
ChargerEvade::ChargerEvade( void ) 
{
}


//----------------------------------------------------------------------------------------------
// If we show up here, we know that the attack behavior has decided to execute an evasive 
// maneuver rather than a sloppy attack. Be aware that a charger under sustained fire could
// hammer the CPU here if there's no place to hide.
//----------------------------------------------------------------------------------------------
ActionResult< Charger > ChargerEvade::OnStart( Charger *me, Action< Charger > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	// find an area that we can see, but the fewest other Survivors can
	// !!!LATER - maybe it's best to hide from the last survivor to harm us?
	float maxRange = 1800.0f;// 150 feet

	EscapeScan escape( me );

	SearchSurroundingAreas( me->GetLastKnownArea(), me->GetAbsOrigin(), escape, maxRange );

	if ( escape.m_escapeArea && escape.m_visibleEnemyCount == 0 )
	{
		// found somewhere to escape to 
		m_goalArea = escape.m_escapeArea;

		// build path to cover
		InfectedPathCost cost( me );
		m_evadePath.Compute( me, m_goalArea->GetCenter(), cost );

		return Continue();
	}


	// Nowhere to go.
	return Done("Noplace to evade to!");
}


//----------------------------------------------------------------------------------------------
ActionResult< Charger > ChargerEvade::Update( Charger *me, float interval )
{
	if ( !m_evadePath.IsValid() )
	{
		return Done( "Path Invalid" );
	}

	// Keep moving!
	m_evadePath.Update( me );

	if ( me->GetLocomotionInterface()->IsStuck() && me->GetLocomotionInterface()->GetStuckDuration() > 3.0f )
	{
		return Done( "Stuck!" );
	}

	if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR, VMT_DISREGARD_FOV ) )
	{
		me->SetAbsVelocity( vec3_origin );
		me->TryToAmbush( true );
		return Done( "Stopping because I reached a hidden place");
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerEvade::OnInjured( Charger *me, const CTakeDamageInfo &info )
{
	// Try to ignore and sustain evasive action.
	return TryToSustain( RESULT_IMPORTANT );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerEvade::OnContact( Charger *me, CBaseEntity *other, CGameTrace *result )
{
#if 0 // Not seeing any trouble here (sjb)
	if ( other && other->IsPlayer() )
	{
		CTerrorPlayer *player = ToTerrorPlayer( other );
		if ( player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			// We have bumped a survivor.
			Msg(">>>>Evading Charger has bumped a survivor!\n");
		}
	}
#endif

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerEvade::OnShoved( Charger *me, CBaseEntity *pusher )
{
	// As soon as possible, try to continue evading!
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
/**
* Commanded to attack, probably due to Charger vomit IT
*/
EventDesiredResult< Charger > ChargerEvade::OnCommandAttack( Charger *me, CBaseEntity *victim )
{
	Msg(">>>>Evading charger ignoring command to attack!\n");
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
* For debugging
*/
EventDesiredResult< Charger > ChargerEvade::OnCommandApproach( Charger *me, const Vector &pos, float range )
{
	return TrySuspendFor( new BehaviorMoveTo< Charger, InfectedPathCost >( pos ), RESULT_CRITICAL, "Debug move to" );
}

