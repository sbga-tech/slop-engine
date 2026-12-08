// GotchaAwardTemplate.cpp
// An award given for hitting a survivor through a checkpoint window
// An award given for being that survivor
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "gotchaawardtemplate.h"

#include "basepropdoor.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
// This filter just tries to find the first checkpoint door it can
class CheckpointDoorScan : public IPartitionEnumerator
{
public:
	CheckpointDoorScan()
	{
		m_checkpointDoor = NULL;
	}

	virtual IterationRetval_t EnumElement( IHandleEntity *pHandleEntity )
	{
		CBaseEntity *item = gEntList.GetBaseEntity( pHandleEntity->GetRefEHandle() );

		if( item == NULL )
			return ITERATION_CONTINUE;

		CBasePropDoor *itemAsDoor = dynamic_cast<CBasePropDoor *>(item);

		if( itemAsDoor && itemAsDoor->IsCheckpointDoor() )
		{
			m_checkpointDoor = itemAsDoor;
			return ITERATION_STOP;
		}

		return ITERATION_CONTINUE;
	}

	CBasePropDoor *m_checkpointDoor;
};

//-----------------------------------------------------------------------------------------------------------
CGotchaAwardTemplate::CGotchaAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CGotchaAwardTemplate::~CGotchaAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CGotchaAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_incapacitated" );
}

//-----------------------------------------------------------------------------------------------------------
void CGotchaAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	// This is a red for the survivor, and a green for the zombie at the same time.
// 	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_ZOMBIE) )
// 		return;
// 	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
// 		return;

	if( owner == NULL )
		return;

	if( FStrEq(eventName, "player_hurt") || FStrEq(eventName, "player_incapacitated") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( attacker && victim && attacker->GetTeamNumber() == TEAM_ZOMBIE && victim->GetTeamNumber() == TEAM_SURVIVOR )
		{
			// This awarded if a survivor is in a checkpoint and gets hurt through the window of a checkpoint door
			TerrorNavArea *victimArea = (TerrorNavArea *)victim->GetLastKnownArea();
			TerrorNavArea *attackerArea = (TerrorNavArea *)attacker->GetLastKnownArea();
			if( victimArea && victimArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && attackerArea && !attackerArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			{
				// They are in, and we are out.  Now we can check for a closed door.  It's expensive, but at this point hella rare.
				CheckpointDoorScan doorScan;
				partition->EnumerateElementsInSphere( PARTITION_ENGINE_SOLID_EDICTS, victim->WorldSpaceCenter(), 100.0f, true, &doorScan );
				if( doorScan.m_checkpointDoor && doorScan.m_checkpointDoor->IsDoorClosed() )
				{
					// Yup, victim behind a closed checkpoint door, and we are not in checkpoint.  
					if( victim == owner )
					{
						AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Gotcha- SUCCESS as Survivor.\n", owner->GetPlayerName(), owner->GetUserID() ) );
						OnConditionsMet( AWARD_GOTCHA_SURVIVOR );
					}
					else if( attacker == owner )
					{
						AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Gotcha- SUCCESS as Zombie.\n", owner->GetPlayerName(), owner->GetUserID() ) );
						OnConditionsMet( AWARD_GOTCHA_ZOMBIE );
					}
				}
			}
		}
	}
}



