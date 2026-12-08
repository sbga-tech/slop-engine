//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Base mounted weapon class with common interface 
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"	// must be first

#ifdef GAME_DLL

#include "mountedweaponserver.h"
#include "terrorplayer.h"

#else

#include "mountedweaponclient.h"
#include "clientterrorplayer.h"

#endif

#include "tier0/memdbgon.h"	// must be last



//--------------------------------------------------------------------------------------------------------
void CBaseMountedWeapon::GetStandPosition( Vector *position ) const
{
	if ( !position )
		return;

	extern ConVar sb_minigun_distance;

	Vector forward;
	QAngle angles( vec3_angle );
	angles[ YAW ] = GetAbsAngles()[YAW];
	AngleVectors( angles, &forward );

	float fOffsetDistance = sb_minigun_distance.GetFloat();  

	CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer( m_owner );
	if ( pTerrorPlayer )
	{
		fOffsetDistance *= GetCharacterScale( pTerrorPlayer->GetCharacter() );
	}

	*position = GetAbsOrigin() - forward * fOffsetDistance;
}

