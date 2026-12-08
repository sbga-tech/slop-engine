//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//=====================================================================================//

#ifndef CLIENT_SURVIVOR_RESCUE_H
#define CLIENT_SURVIVOR_RESCUE_H


#include "cbase.h"
#include "clientterrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
class C_SurvivorRescue : public C_BaseFlex
{
public:
	DECLARE_CLASS( C_SurvivorRescue, C_BaseFlex );
	DECLARE_CLIENTCLASS();

	C_SurvivorRescue();
	virtual ~C_SurvivorRescue();

	C_TerrorPlayer *GetSurvivor( void )
	{
		if ( IsDormant() )
			return NULL;

		return m_survivor.Get();
	}

	static C_BaseEntity *GetSurvivorRescueForPlayer( C_TerrorPlayer *pPlayer );

private:
	CNetworkHandle( CTerrorPlayer, m_survivor );
};

#endif	// CLIENT_SURVIVOR_RESCUE_H