//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: Spawn a L4D1 survivor
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "info_l4d1_survivor_spawn.h"
#include "terrorplayer.h"
#include "director.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CL4D1SurvivorSpawn )
	DEFINE_INPUTFUNC( FIELD_VOID, "SpawnSurvivor", InputSpawnSurvivor ),
	DEFINE_KEYFIELD( m_character, FIELD_INTEGER, "Character" ),
END_DATADESC()

LINK_ENTITY_TO_CLASS( info_l4d1_survivor_spawn, CL4D1SurvivorSpawn );

//----------------------------------------------------------------------------------------------------
void CL4D1SurvivorSpawn::InputSpawnSurvivor( inputdata_t &inputdata )
{
	if ( m_character >= FIRST_L4D1_SURVIVOR && m_character <= NUM_SURVIVOR_CHARACTERS_INCL_L4D1 )
	{
		TheDirector->AddSurvivorBot( m_character );

		CTerrorPlayer *pSurvivor = CTerrorPlayer::GetPlayerByCharacter( m_character );
		if ( pSurvivor )
		{
			pSurvivor->Teleport( &GetAbsOrigin(), &vec3_angle, &vec3_origin );
		}
	}
}