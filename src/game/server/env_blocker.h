//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef ENV_BLOCKER_H
#define ENV_BLOCKER_H

#ifdef _WIN32
#pragma once
#endif

#include "baseentity.h"
#include "entityoutput.h"


// ENV_BLOCKER
class CEnv_Blocker : public CBaseEntity
{
public:
	DECLARE_CLASS( CEnv_Blocker, CBaseEntity );

	void Spawn( void );
	void SetBlockState( void );
	void InputTurnOn( inputdata_t &inputdata );
	void InputTurnOff( inputdata_t &inputdata );

	virtual bool	ShouldCollide( int collisionGroup, int contentsMask ) const;
	virtual int		DrawDebugTextOverlays();

	DECLARE_DATADESC();

	bool	m_bBlocked;
	int		m_nBlockType;

};


// only encodes 0-7 values now
#define ENV_BLOCKER_BLOCKTYPE_BITS 3

class CEnvPhysicsBlocker : public CBaseEntity
{
public:
	DECLARE_CLASS( CEnvPhysicsBlocker, CBaseEntity );

	void Spawn( void );
	void SetBlockState( void );
	void InputTurnOn( inputdata_t &inputdata );
	void InputTurnOff( inputdata_t &inputdata );

	virtual bool	ShouldCollide( int collisionGroup, int contentsMask ) const;
	DECLARE_SERVERCLASS();
	int UpdateTransmitState()
	{
		return SetTransmitState( FL_EDICT_PVSCHECK );
	}

	DECLARE_DATADESC();

	CNetworkVector( m_vMins );
	CNetworkVector( m_vMaxs );
	CNetworkVar( int, m_nBlockType );
	CNetworkVar( bool, m_bBlocked );
};


#endif //ENV_BLOCKER_H