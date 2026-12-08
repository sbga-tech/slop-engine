//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "in_buttons.h"
#include "weapon_csbase.h"
#include "ammodef.h"
#include "bullet.h"
#include "fmtstr.h"

#ifdef GAME_DLL

#include "minigunserver.h"
#include "terrorplayer.h"
#include "vprof.h"
#include "functorutils.h"

#else

#include "minigunclient.h"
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

ConVar MinigunSpinUpSpeed( "z_minigun_spin_up_speed", "15", FCVAR_REPLICATED );
ConVar MinigunSpinDownSpeed( "z_minigun_spin_down_speed", "4", FCVAR_REPLICATED );
ConVar MinigunFiringSpeed( "z_minigun_firing_speed", "15", FCVAR_REPLICATED );
ConVar MinigunStandDistance( "z_minigun_stand_distance", "36", FCVAR_REPLICATED );
ConVar MinigunSpread( "z_minigun_spread", "7", FCVAR_REPLICATED, "Minigun spray in degrees from forward" );
ConVar MinigunDebug( "z_minigun_debug", "0", FCVAR_REPLICATED );

#ifdef GAME_DLL

extern ConVar MinigunFireThinkInterval;

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST(CPropMinigun, DT_PropMinigun)
	SendPropExclude( "DT_BaseAnimating", "m_flPoseParameter" ),
	SendPropBool( SENDINFO(m_overheated) ),
	SendPropFloat( SENDINFO(m_heat), 16, SPROP_CHANGES_OFTEN, 0.0f, 1.0f ),
END_SEND_TABLE()

#else

IMPLEMENT_CLIENTCLASS_DT(C_PropMinigun, DT_PropMinigun, CPropMinigun)
	RecvPropBool( RECVINFO(m_overheated) ),
	RecvPropFloat( RECVINFO(m_heat) ),
END_RECV_TABLE()

#endif


//--------------------------------------------------------------------------------------------------------
float CPropMinigun::UpdatePoseParameter( int index, float currentValue, float target, float rate, float deltaT )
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
void CPropMinigun::UpdatePoseParameters( void )
{
#ifdef GAME_DLL
	const float deltaT = MinigunFireThinkInterval.GetFloat();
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
void CPropMinigun::UpdateBarrelMovement( float deltaT )
{
	float acceleration = ( (m_firing) ? MinigunSpinUpSpeed.GetFloat() : MinigunSpinDownSpeed.GetFloat() ) * deltaT;

	if ( m_firing )
	{
		m_flBarrelTargetVelocity = MinigunFiringSpeed.GetFloat();
	}
	else
	{
		m_flBarrelTargetVelocity = 0.0f;
	}

	float oldVelocity = m_flBarrelCurrentVelocity;
	if ( m_flBarrelCurrentVelocity != m_flBarrelTargetVelocity )
	{
		// update barrel velocity to bring it up to speed or to rest
		m_flBarrelCurrentVelocity = Approach( m_flBarrelTargetVelocity, m_flBarrelCurrentVelocity, acceleration );
	}

	// Set up callbacks
	if ( m_flBarrelCurrentVelocity != oldVelocity )
	{
		if ( m_flBarrelCurrentVelocity == m_flBarrelTargetVelocity && m_flBarrelTargetVelocity > 0.0f )
		{
			OnFireStart();
		}
		else if ( oldVelocity == MinigunFiringSpeed.GetFloat() && m_flBarrelTargetVelocity == 0.0f )
		{
			OnFireStop();
		}
	}

	// update the barrel rotation based on current velocity
	m_flBarrelAngle += m_flBarrelCurrentVelocity * deltaT;
}


//--------------------------------------------------------------------------------------------------------
void CPropMinigun::GetStandPosition( Vector *position ) const
{
	if ( !position )
		return;

	Vector forward;
	QAngle angles( vec3_angle );
	angles[ YAW ] = GetAbsAngles()[YAW];
	AngleVectors( angles, &forward );

	*position = GetAbsOrigin() - forward * MinigunStandDistance.GetFloat();
}


//--------------------------------------------------------------------------------------------------------
bool CPropMinigun::ShouldCollide( int collisionGroup, int contentsMask ) const
{
	if ( contentsMask == MASK_L4D_VISION )
		return false;

	return BaseClass::ShouldCollide( collisionGroup, contentsMask );
}

