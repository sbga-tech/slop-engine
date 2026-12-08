// SmokerRetreatToCover.cpp	
// Author: Michael Booth, June 2008

#include "cbase.h"

#include "../smoker.h"
#include "smokerretreattocover.h"
#include "abilities/baseability.h"

#include "zombiebot/infected/infected.h"

#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar TongueRange;

ConVar SmokerEscapeRange( "Smoker_escape_range", "750", FCVAR_CHEAT );


//----------------------------------------------------------------------------------------
ActionResult< Smoker > SmokerRetreatToCover::OnStart( Smoker *me, Action< Smoker > *priorAction )
{
	// find an area that we can see, but the fewest other Survivors can
	EscapeScan escape( me );
	SearchSurroundingAreas( me->GetLastKnownArea(), me->GetAbsOrigin(), escape, SmokerEscapeRange.GetFloat() );

	if ( escape.m_escapeArea == NULL )
	{
		return Done( "No escape found!" );
	}

	// build path to cover
	SmokerPathCost cost( me, TheDirector->GetTacticalServices()->GetClosestSurvivor( me ) );
	m_escapePath.Compute( me, escape.m_escapeArea->GetCenter(), cost );

	return Continue();
}


//----------------------------------------------------------------------------------------
ActionResult< Smoker > SmokerRetreatToCover::Update( Smoker *me, float interval )
{
	if ( !m_escapePath.IsValid() )
	{
		Done( "Path not valid" );
	}

	// flee!
	m_escapePath.Update( me );

	if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR, VMT_DISREGARD_FOV ) )
	{
		Done( "Reached opportunistic cover" );
	}

	// if a victim gets close enough, give up and attack
	CTerrorPlayer *victim = me->ChooseVictim( NULL );
	CBaseAbility *ability = me->GetCustomAbility();

	if ( victim && ability && 
		 ability->IsAbilityReadyToFire() && 
		 me->IsRangeLessThan( victim, TongueRange.GetFloat() ) && 
		 me->GetVisionInterface()->IsLineOfSightClearToEntity( victim ) )
	{
		return Done( "Opportunistic attack possible, giving up" );
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Smoker > SmokerRetreatToCover::OnShoved( Smoker *me, CBaseEntity *pusher )
{
	return TryDone( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Smoker > SmokerRetreatToCover::OnInjured( Smoker *me, const CTakeDamageInfo &info )
{
	// keep on fleeing
	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Smoker > SmokerRetreatToCover::OnMoveToSuccess( Smoker *actor, const Path *path )
{
	return TryDone( RESULT_CRITICAL, "Reached end of path" );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Smoker > SmokerRetreatToCover::OnMoveToFailure( Smoker *actor, const Path *path, MoveToFailureType reason )
{
	if ( reason == FAIL_NO_PATH_EXISTS )
	{
		// Add a medium chunk to the exploit tracker (used in Survival mode)
		TerrorGameRules()->IncreaseSurvivalExploitAmount( 1.6f, ( path ? path->GetSubject() : NULL ) );
	}

	return TryDone( RESULT_CRITICAL, "Path failed" );
}
