//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: CS's custom C_VoteController
//
// $NoKeywords: $
//=============================================================================//

#ifndef C_VoteController_H
#define C_VoteController_H
#ifdef _WIN32
#pragma once
#endif

#include "shareddefs.h"
#include "gameeventlistener.h"

class C_VoteController : public C_BaseEntity, public CGameEventListener
{
	DECLARE_CLASS( C_VoteController, C_BaseEntity );
public:
	DECLARE_CLIENTCLASS();

	C_VoteController();
	virtual ~C_VoteController();

	virtual void Spawn( void );
	virtual void ClientThink( void );

	static void RecvProxy_VoteType( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_VoteYes( const CRecvProxyData *pData, void *pStruct, void *pOut );
	static void RecvProxy_VoteNo( const CRecvProxyData *pData, void *pStruct, void *pOut );

	void FireGameEvent( IGameEvent *event );
protected:
	void ResetData();

	int m_activeIssueIndex;
	int m_onlyTeamToVote;

	int m_votesYes;
	int m_votesNo;
	int m_potentialVotes;

	bool m_votesDirty;	// Received a vote, so remember to tell the Hud
	bool m_typeDirty;	// Vote type changed, so show or hide the Hud
};

#endif // C_VoteController_H
