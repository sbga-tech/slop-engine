//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: Spawn a L4D1 survivor
//
// $NoKeywords: $
//=====================================================================================//

#ifndef INFO_L4D1_SURVIVOR_SPAWN_H
#define INFO_L4D1_SURVIVOR_SPAWN_H

#include "baseentity.h"

//--------------------------------------------------------------------------------------------------------
class CL4D1SurvivorSpawn : public CBaseEntity
{
public:
	DECLARE_CLASS( CL4D1SurvivorSpawn, CBaseEntity );

	CL4D1SurvivorSpawn() {}

	void InputSpawnSurvivor( inputdata_t &inputdata );

	DECLARE_DATADESC();

private:
	SurvivorCharacterType m_character;
};

#endif // INFO_L4D1_SURVIVOR_SPAWN_H
