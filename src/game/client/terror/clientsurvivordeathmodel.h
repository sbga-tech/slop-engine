//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//=====================================================================================//

#ifndef CLIENT_SURVIVOR_DEATH_MODEL_H
#define CLIENT_SURVIVOR_DEATH_MODEL_H

#include "cbase.h"
#include "clientterrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
class C_SurvivorDeathModel : public C_BaseFlex
{
public:
	DECLARE_CLASS( C_SurvivorDeathModel, C_BaseFlex );
	DECLARE_CLIENTCLASS();

	C_SurvivorDeathModel();
	~C_SurvivorDeathModel();

	C_TerrorPlayer *GetPlayer( void );

	virtual void ReceiveMessage( int classID, bf_read &msg );

	// so we match the usable state of the server and correctly predict the helping hand
	virtual int	ObjectCaps( void ) { return BaseClass::ObjectCaps() | FCAP_DONT_SAVE; }

private:
	CNetworkVar( SurvivorCharacterType, m_nCharacterType );
};

extern CUtlVector< C_SurvivorDeathModel * > g_DeadSurvivors;

#endif	// CLIENT_SURVIVOR_DEATH_MODEL_H