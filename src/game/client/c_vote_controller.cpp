//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: CS's custom C_VoteController
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "c_vote_controller.h"
#include "shareddefs.h"
#include "hud.h"
#include "cdll_client_int.h"
#include "igameevents.h"
#include "clientterrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_VoteController, DT_VoteController, CVoteController)
	RecvPropInt( RECVINFO( m_activeIssueIndex ), 0, C_VoteController::RecvProxy_VoteType ),
	RecvPropInt( RECVINFO( m_onlyTeamToVote ) ),

	RecvPropInt( RECVINFO( m_votesYes ), 0, C_VoteController::RecvProxy_VoteYes ),
	RecvPropInt( RECVINFO( m_votesNo ), 0, C_VoteController::RecvProxy_VoteNo ),
	RecvPropInt( RECVINFO( m_potentialVotes ) )
END_RECV_TABLE()

//-----------------------------------------------------------------------------
void C_VoteController::RecvProxy_VoteType( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_VoteController *me = (C_VoteController *)pStruct;

	if(me->m_activeIssueIndex == pData->m_Value.m_Int)
		return;

	me->m_activeIssueIndex = pData->m_Value.m_Int;
	me->m_typeDirty = true;

	// Since the contents of a new vote are in three parts, we can't directly send an event to the Hud
	// because we don't really know if we have all three parts yet.  So we'll mark dirty, and our think
	// can notice that and send the event.
}

//-----------------------------------------------------------------------------
void C_VoteController::RecvProxy_VoteYes( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_VoteController *me = (C_VoteController *)pStruct;

	if(me->m_votesYes == pData->m_Value.m_Int)
		return;

	me->m_votesYes = pData->m_Value.m_Int;
	me->m_votesDirty = true;
	me->SetNextClientThink( gpGlobals->curtime + 0.001 );
}

//-----------------------------------------------------------------------------
void C_VoteController::RecvProxy_VoteNo( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_VoteController *me = (C_VoteController *)pStruct;

	if(me->m_votesNo == pData->m_Value.m_Int)
		return;

	me->m_votesNo = pData->m_Value.m_Int;
	me->m_votesDirty = true;
	me->SetNextClientThink( gpGlobals->curtime + 0.001 );

}

//-----------------------------------------------------------------------------
C_VoteController::C_VoteController()
{
	ResetData();

	ListenForGameEvent( "vote_cast_yes" );
	ListenForGameEvent( "vote_cast_no" );
}

//-----------------------------------------------------------------------------
C_VoteController::~C_VoteController()
{
}

//-----------------------------------------------------------------------------
void C_VoteController::ResetData()
{
	m_activeIssueIndex = INVALID_ISSUE;
	m_onlyTeamToVote = TEAM_INVALID;

	m_votesYes = 0;
	m_votesNo = 0;
	m_potentialVotes = 0;

	m_votesDirty = false;
	m_typeDirty = false;
}

//-----------------------------------------------------------------------------
void C_VoteController::Spawn( void )
{
	ResetData();

	BaseClass::Spawn();

	SetNextClientThink(gpGlobals->curtime);
}

//-----------------------------------------------------------------------------
void C_VoteController::ClientThink()
{
	BaseClass::ClientThink();

	if( m_typeDirty )
	{
		m_typeDirty = false;
		m_votesDirty = true;
	}
	
	if( m_votesDirty )
	{
		if ( m_potentialVotes > 0 )
		{
			DevMsg("Vote count: %d Yes (possible %d), %d No\n", m_votesYes, m_potentialVotes, m_votesNo);

			IGameEvent *event = gameeventmanager->CreateEvent("vote_changed");
			if ( event )
			{
				event->SetInt( "yesVotes", m_votesYes );
				event->SetInt( "noVotes", m_votesNo );
				event->SetInt( "potentialVotes", m_potentialVotes );
				gameeventmanager->FireEventClientSide( event );
			}
		}

		m_votesDirty = false;
	}

	SetNextClientThink(gpGlobals->curtime + 0.5f);

}

//-----------------------------------------------------------------------------------------------------------------------------
void C_VoteController::FireGameEvent( IGameEvent *event )
{
	// Route all voting events through the host player!!!
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( 0 );

	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
		return;

	int team = event->GetInt( "team", TEAM_UNASSIGNED );

	if ( team > TEAM_UNASSIGNED && team != localPlayer->GetTeamNumber() )
	{
		return;
	}

	if( FStrEq(eventName, "vote_cast_no") )
	{
		localPlayer->EmitSound("Vote.Cast.No");
	}
	else if( FStrEq(eventName, "vote_cast_yes") )
	{
		localPlayer->EmitSound("Vote.Cast.Yes");
	}
}