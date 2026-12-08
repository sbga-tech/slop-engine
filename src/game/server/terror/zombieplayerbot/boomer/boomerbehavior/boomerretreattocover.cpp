// BoomerRetreatToCover.cpp	
// Author: Michael Booth, June 2008

#include "cbase.h"

#include "../boomer.h"
#include "boomerretreattocover.h"
#include "boomerhide.h"
#include "abilities/baseability.h"

#include "zombiebot/infected/infected.h"

#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieVomitRange;
extern ConVar BoomerVomitDelay;


//----------------------------------------------------------------------------------------
BoomerRetreatToCover::BoomerRetreatToCover( TerrorNavArea *goalArea )
{
	m_goalArea = goalArea;
}


//----------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerRetreatToCover::OnStart( Boomer *me, Action< Boomer > *priorAction )
{
	if ( m_goalArea == NULL )
	{
		return Done( "No escape found!" );
	}

	// build path to cover
	InfectedPathCost cost( me );
	m_escapePath.Compute( me, m_goalArea->GetCenter(), cost );

	return Continue();
}


//----------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerRetreatToCover::Update( Boomer *me, float interval )
{
	if ( !m_escapePath.IsValid() )
	{
		return Done( "Path not valid" );
	}

	// flee!
	m_escapePath.Update( me );

	if ( me->GetLocomotionInterface()->IsStuck() && me->GetLocomotionInterface()->GetStuckDuration() > 3.0f )
	{
		return Done( "Stuck!" );
	}

	if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR, VMT_DISREGARD_FOV ) )
	{
		me->SetAbsVelocity( vec3_origin );
		return ChangeTo( new BoomerHide, "Reached opportunistic cover" );
	}

	// if the Director wants us to back off, just keep running
	if ( !me->ShouldBackOff() )
	{
		// if a victim gets close enough, give up and attack
		CTerrorPlayer *victim = me->ChooseVictim( NULL );

		if ( victim && me->IsRangeLessThan( victim, ZombieVomitRange.GetFloat() ) && me->GetVisionInterface()->IsLineOfSightClearToEntity( victim ) )
		{
			return Done( "Victim is close, attack!" );
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Boomer > BoomerRetreatToCover::OnShoved( Boomer *me, CBaseEntity *pusher )
{
	return TryDone( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Boomer > BoomerRetreatToCover::OnInjured( Boomer *me, const CTakeDamageInfo &info )
{
	// keep on fleeing
	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Boomer > BoomerRetreatToCover::OnMoveToSuccess( Boomer *actor, const Path *path )
{
	return TryDone( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Boomer > BoomerRetreatToCover::OnMoveToFailure( Boomer *actor, const Path *path, MoveToFailureType reason )
{
	if ( reason == FAIL_NO_PATH_EXISTS )
	{
		// Add a medium chunk to the exploit tracker (used in Survival mode)
		TerrorGameRules()->IncreaseSurvivalExploitAmount( 1.6f, ( path ? path->GetSubject() : NULL ) );
	}

	return TryDone( RESULT_CRITICAL );
}
