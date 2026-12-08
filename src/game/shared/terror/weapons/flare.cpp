// Flare.cpp
// Implementation of the Flare for Terror
// Author: Matthew Campbell, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapon_csbase.h"
#include "weapons/flare.h"

#ifndef CLIENT_DLL
	#include "hl2/weapon_flaregun.h" // for the cflare projectile
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


IMPLEMENT_NETWORKCLASS_ALIASED( FlareWeapon, DT_FlareWeapon )

BEGIN_NETWORK_TABLE( CFlareWeapon, DT_FlareWeapon )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CFlareWeapon )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_flare, CFlareWeapon );
PRECACHE_WEAPON_REGISTER( weapon_flare );


#ifndef CLIENT_DLL

BEGIN_DATADESC( CFlareWeapon )
END_DATADESC()

//--------------------------------------------------------------------------------------------------
void CFlareWeapon::EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer )
{
	CFlare *pFlare = CFlare::Create( vecSrc, vecAngles, pPlayer, FLARE_DURATION );

	if ( pFlare == NULL )
		return;

	pFlare->SetAbsVelocity( vecVel );
	pFlare->ApplyLocalAngularVelocityImpulse( angImpulse );	
	if ( m_isGoingToRoll )
	{
		pFlare->SetFriction( 0.85f );
		pFlare->SetMoveType( MOVETYPE_FLYGRAVITY, MOVECOLLIDE_FLY_BOUNCE );
	}
}


#endif


//--------------------------------------------------------------------------------------------------
void CFlareWeapon::SecondaryAttack( void )
{
}


