// LawRocketLauncher.cpp
// Implementation of the LAW rocket launcher for Terror
// Author: Michael Booth, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/lawrocketlauncher.h"
#include "cs_gamerules.h"
#include "terror/terrorshared.h"
#include "effect_dispatch_data.h"

#if defined( CLIENT_DLL )

#include "clientterrorplayer.h"

#else

#include "terrorplayer.h"
#include "lawrocket.h"

#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


IMPLEMENT_NETWORKCLASS_ALIASED( LawRocketLauncher, DT_WeaponLawRocketLauncher )

BEGIN_NETWORK_TABLE( CLawRocketLauncher, DT_WeaponLawRocketLauncher )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CLawRocketLauncher )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_law_rocket, CLawRocketLauncher );
PRECACHE_WEAPON_REGISTER( weapon_law_rocket );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CLawRocketLauncher )
END_DATADESC()
#endif


//--------------------------------------------------------------------------------------------------
CLawRocketLauncher::CLawRocketLauncher()
{
}


//--------------------------------------------------------------------------------------------------
void CLawRocketLauncher::Precache( void )
{
	BaseClass::Precache();

	PrecacheModel( "models/weapons/w_missile.mdl" );

	PrecacheScriptSound( "LawRocketLauncher.Deploy" );
}


//--------------------------------------------------------------------------------------------------
void CLawRocketLauncher::Spawn( void )
{
	Precache();

	m_iClip1 = -1;
	BaseClass::Spawn();
}


//--------------------------------------------------------------------------------------------------
void CLawRocketLauncher::PrimaryAttack( void )
{
#ifndef CLIENT_DLL
	CTerrorPlayer *player = GetPlayerOwner();
	
	if (player)
	{
		// fire rocket
		player->EmitSound( "LawRocket.Launch" );
		
		// kick view
		player->SetPunchAngle( QAngle( -15.0f, 0, 0 ) );

		Vector forward;
		player->EyeVectors( &forward );
		
		const float emitRange = 20.0f;
		
		// don't shoot through walls
		trace_t result;
		UTIL_TraceLine( player->EyePosition(), player->EyePosition() + emitRange * forward, MASK_PLAYERSOLID, player, COLLISION_GROUP_NONE, &result );
		if (result.DidHit())
		{
			// shot directly into something - detonate!
		}
		else
		{
			CLawRocket::Create( player->EyePosition() + emitRange * forward, player->EyeAngles(), player );
		}
		
		// one shot use
		player->Weapon_Drop( this, NULL, NULL );
		UTIL_Remove( this );
	}
#endif
}


//--------------------------------------------------------------------------------------------------
void CLawRocketLauncher::SecondaryAttack( void )
{
	BaseClass::SecondaryAttack();
}


//--------------------------------------------------------------------------------------------------
bool CLawRocketLauncher::Deploy( void )
{
	EmitSound( "LawRocketLauncher.Deploy" );
	
	return BaseClass::Deploy();
}


//--------------------------------------------------------------------------------------------------
/**
* Called when no buttons are pressed
*/
void CLawRocketLauncher::WeaponIdle( void )
{
}



