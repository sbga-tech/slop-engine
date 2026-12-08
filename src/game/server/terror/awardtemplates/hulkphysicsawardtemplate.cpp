// HulkPhysicsAwardTemplate.cpp
// An award given for hitting a survivor with a thrown physics object as a hulk
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "hulkphysicsawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CHulkPhysicsAwardTemplate::CHulkPhysicsAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CHulkPhysicsAwardTemplate::~CHulkPhysicsAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CHulkPhysicsAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_death" );
}

//-----------------------------------------------------------------------------------------------------------
void CHulkPhysicsAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE)  ||  !owner->IsA( ZOMBIE_TANK ) )
		return;

	if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) )
		{
			int type = event->GetInt("type");
			int damage = event->GetInt( "dmg_health" );
			if( type == DMG_CRUSH  &&  damage >= 10 )
			{
				// DMG_CRUSH is exclusively phys object damage.  And we set ourselves as the attacker in the object
				// when we smacked it.
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankPhysics- SUCCESS for hit size %d.\n", owner->GetPlayerName(), owner->GetUserID(), damage ) );
				OnConditionsMet( AWARD_HULK_PHYSICS );
				owner->OnHitSurvivorWithTankPhysics( victim->GetCharacter() );
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated")  ||  FStrEq(eventName, "player_death") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && attacker == owner && ( victim->GetTeamNumber() != owner->GetTeamNumber() ) )
		{
			int type = event->GetInt("type");
			if( type == DMG_CRUSH )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -TankPhysics- SUCCESS FULL for incap or death.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_HULK_PHYSICS_FULL );
			}
		}
	}
}


