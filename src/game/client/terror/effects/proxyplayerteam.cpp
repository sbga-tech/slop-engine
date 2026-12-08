// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include <keyvalues.h>
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterialsystem.h"
#include "functionproxy.h"
#include "toolframework_client.h"
#include "clientterrorplayer.h"

#include "imaterialproxydict.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// forward declarations
void ToolFramework_RecordMaterialParams( IMaterial *pMaterial );


//--------------------------------------------------------------------------------------------------------
// Returns the player team
class CPlayerTeamProxy : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );

private:
	int m_team;
};


//--------------------------------------------------------------------------------------------------------
bool CPlayerTeamProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	m_team = pKeyValues->GetInt( "team", 0 );
	return true;
}


//--------------------------------------------------------------------------------------------------------
void CPlayerTeamProxy::OnBind( void *pC_BaseEntity )
{
	// How we see things depends on the team of the player we are, or are watching.
	C_BaseEntity* pPlayer = C_BasePlayer::GetLocalOrSpectatedPlayer();
	if (!pPlayer)
		return;

	// Value is 1 if the team of the local player matches what the material asked.  0 if no match.
	SetFloatResult( 1.0f * (pPlayer->GetTeamNumber() == m_team) );
}


//--------------------------------------------------------------------------------------------------------
EXPOSE_MATERIAL_PROXY( CPlayerTeamProxy, PlayerTeam );


//--------------------------------------------------------------------------------------------------------
// Returns the player class
class CPlayerZombieClassProxy : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );

private:
	ZombieClassType m_zombieClass;
};


//--------------------------------------------------------------------------------------------------------
bool CPlayerZombieClassProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	m_zombieClass = GetZombieClassFromName( pKeyValues->GetString( "class" ) );
	return true;
}


//--------------------------------------------------------------------------------------------------------
void CPlayerZombieClassProxy::OnBind( void *pC_BaseEntity )
{
	// How we see things depends on the team of the player we are, or are watching.
	C_TerrorPlayer* pPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();
	if (!pPlayer)
		return;

	// Value is 1 if the team of the local player matches what the material asked.  0 if no match.
	SetFloatResult( 1.0f * ( pPlayer->GetTeamNumber() == TEAM_ZOMBIE && pPlayer->IsA( m_zombieClass ) && pPlayer->IsAlive() ) );
}


//--------------------------------------------------------------------------------------------------------
// Note: Don't make the string just "PlayerClass", since it's case-sensitive, and some of our other KeyValues use "playerClass".
EXPOSE_MATERIAL_PROXY( CPlayerZombieClassProxy, ZombiePlayerClass );
