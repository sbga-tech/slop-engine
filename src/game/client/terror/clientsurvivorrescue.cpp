//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//=====================================================================================//

#include "cbase.h"
#include "clientsurvivorrescue.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
static CUtlVector< C_SurvivorRescue * > s_activeRescues;

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_SurvivorRescue, DT_SurvivorRescue, CSurvivorRescue)
	RecvPropEHandle( RECVINFO(m_survivor)),
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
C_SurvivorRescue::C_SurvivorRescue()
{
	s_activeRescues.AddToTail( this );
}


//--------------------------------------------------------------------------------------------------------
C_SurvivorRescue::~C_SurvivorRescue()
{
	s_activeRescues.FindAndRemove( this );
}


//--------------------------------------------------------------------------------------------------------
C_BaseEntity *C_SurvivorRescue::GetSurvivorRescueForPlayer( C_TerrorPlayer *pPlayer )
{
	if ( !pPlayer )
		return NULL;

	// There may be rescues in this list with NULL survivors - these represent rescues that have been used
	// and it seems we keep them around to indicate that the closet is burned.
	for ( int i=0; i<s_activeRescues.Count(); ++i )
	{
		if ( s_activeRescues[i]->GetSurvivor() == pPlayer )
		{
			return s_activeRescues[i];
		}
	}

	return NULL;
}