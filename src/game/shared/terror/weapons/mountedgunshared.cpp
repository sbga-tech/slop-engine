//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Mounted gun (adapted from L4D's Minigun)
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "in_buttons.h"
#include "weapon_csbase.h"
#include "ammodef.h"
#include "bullet.h"
#include "fmtstr.h"

#ifdef GAME_DLL

#include "mountedgunserver.h"
#include "terrorplayer.h"
#include "vprof.h"
#include "functorutils.h"

#else

#include "mountedgunclient.h"
#include "clientterrorplayer.h"
#include "input.h"
#include "r_efx.h"
#include "dlight.h"
#include "ieffects.h"
#include "effect_dispatch_data.h"
#include "c_te_effect_dispatch.h"
#include "c_te_legacytempents.h"
#include "fx.h"

#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar MountedGunFireThinkInterval;

#ifdef GAME_DLL

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST(CPropMountedGun, DT_PropMountedGun)
	SendPropExclude( "DT_BaseAnimating", "m_flPoseParameter" ),
END_SEND_TABLE()


#else
//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_PropMountedGun, DT_PropMountedGun, CPropMountedGun)
END_RECV_TABLE()

#endif


//--------------------------------------------------------------------------------------------------------
float CPropMountedGun::UpdatePoseParameter( int index, float currentValue, float target, float rate, float deltaT )
{
	if ( m_pitchPoseParameterIndex < 0 )
		return target;

	float minVal, maxVal, val;
	GetPoseParameterRange( index, minVal, maxVal );

	float scaledTarget = (target + 90.0f) / 180.0f;
	val = minVal + scaledTarget * (maxVal - minVal);

	// smoothly interpolate to the target
	if ( currentValue < target )
	{
		currentValue += deltaT * rate;
		currentValue = MIN( currentValue, target );
	}
	else if ( currentValue > target )
	{
		currentValue -= deltaT * rate;
		currentValue = MAX( currentValue, target );
	}

	SetPoseParameter( index, currentValue );
	return currentValue;
}


//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::UpdatePoseParameters( void )
{
#ifdef GAME_DLL
	const float deltaT = MountedGunFireThinkInterval.GetFloat();
#else
	const float deltaT = gpGlobals->frametime;
#endif

	float PitchRate = 50.0f;
	float YawRate = 50.0f;

	CTerrorPlayer *owner = ToTerrorPlayer( m_owner.Get() );
	QAngle targetAngles( vec3_angle );
	if ( owner )
	{
		PitchRate = 1000.0f;
		YawRate = 1000.0f;
		targetAngles = owner->EyeAngles() - EyeAngles();
	}

	m_pitchPoseParameter = UpdatePoseParameter( m_pitchPoseParameterIndex, m_pitchPoseParameter, AngleNormalize( targetAngles[ PITCH ] ), PitchRate, deltaT );
	m_yawPoseParameter = UpdatePoseParameter( m_yawPoseParameterIndex, m_yawPoseParameter, AngleNormalize( targetAngles[ YAW ] ), YawRate, deltaT );

#ifdef CLIENT_DLL
	ResetPoseParameterInterpolation();
#endif
}


//--------------------------------------------------------------------------------------------------------
// Updates the velocity and position of the rotating barrel
void CPropMountedGun::UpdateBarrelMovement( float deltaT )
{
}

// Not too far away, or the IK won't allow the arms to reach the gun!
ConVar sb_minigun_distance( "sb_minigun_distance", "30.0", FCVAR_CHEAT | FCVAR_REPLICATED );

//--------------------------------------------------------------------------------------------------------
void CPropMountedGun::GetStandPosition( Vector *position ) const
{
	if ( !position )
		return;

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


//--------------------------------------------------------------------------------------------------------
bool CPropMountedGun::ShouldCollide( int collisionGroup, int contentsMask ) const
{
	if ( contentsMask == MASK_L4D_VISION )
		return false;

	return BaseClass::ShouldCollide( collisionGroup, contentsMask );
}
