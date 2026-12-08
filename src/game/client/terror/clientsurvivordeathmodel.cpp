//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//=====================================================================================//

#include "cbase.h"
#include "clientsurvivordeathmodel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_SurvivorDeathModel, DT_SurvivorDeathModel, CSurvivorDeathModel)
	RecvPropInt( RECVINFO(m_nCharacterType)),
END_RECV_TABLE()

CUtlVector< C_SurvivorDeathModel * > g_DeadSurvivors;

//--------------------------------------------------------------------------------------------------------
C_SurvivorDeathModel::C_SurvivorDeathModel()
{
	g_DeadSurvivors.AddToTail( this );
}

//--------------------------------------------------------------------------------------------------------
C_SurvivorDeathModel::~C_SurvivorDeathModel()
{
	g_DeadSurvivors.FindAndRemove( this );
}

//--------------------------------------------------------------------------------------------------------
C_TerrorPlayer *C_SurvivorDeathModel::GetPlayer( void )
{
	return C_TerrorPlayer::GetPlayerByCharacter( m_nCharacterType );
}

//------------------------------------------------------------------------------
// old school
//------------------------------------------------------------------------------
void C_SurvivorDeathModel::ReceiveMessage( int classID, bf_read &msg )
{
	if ( classID != GetClientClass()->m_ClassID )
	{
		// message is for subclass
		BaseClass::ReceiveMessage( classID, msg );
		return;
	}

	// do shock animation
	int sequence = SelectWeightedSequence( ACT_TERROR_DEFIBRILLATOR_SHOCK );
	ResetSequence( sequence );
	SetCycle( 0.0f );
}