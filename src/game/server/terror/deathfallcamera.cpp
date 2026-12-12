// DeathFallCamera.cpp
// Copyright (c) 2008 Valve Corporation.

#include "cbase.h"
#include "namedpoints.h"
#include "functorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define CAMERA_HIDEHUD_BITS ( HIDEHUD_WEAPONSELECTION | HIDEHUD_FLASHLIGHT | HIDEHUD_HEALTH | \
	HIDEHUD_PLAYERDEAD | HIDEHUD_NEEDSUIT | HIDEHUD_MISCSTATUS | HIDEHUD_CROSSHAIR | HIDEHUD_VEHICLE_CROSSHAIR | HIDEHUD_INVEHICLE )

//--------------------------------------------------------------------------------------------------------
class CDeathFallCamera : public CBaseEntity
{
public:
	DECLARE_CLASS( CDeathFallCamera, CBaseEntity );

	CDeathFallCamera()
	{
		m_fov = 90;
		m_fovSpeed = 1;
	}

	void Spawn( void );

	// Always transmit to clients so they know where to move the view to
	virtual int UpdateTransmitState();

	DECLARE_DATADESC();

	// Input handlers
	void InputEnable( inputdata_t &inputdata );

private:

	void Enable( CBasePlayer *player );

	float m_fov;
	float m_fovSpeed;
};


//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( point_deathfall_camera, CDeathFallCamera );


//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CDeathFallCamera )

	// Inputs
	DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputEnable ),

	DEFINE_KEYFIELD( m_fov, FIELD_FLOAT, "fov" ),
	DEFINE_KEYFIELD( m_fovSpeed, FIELD_FLOAT, "fov_rate" ),

END_DATADESC()


//--------------------------------------------------------------------------------------------------------
void CDeathFallCamera::Spawn( void )
{
	BaseClass::Spawn();

	SetMoveType( MOVETYPE_NOCLIP );
	SetSolid( SOLID_NONE );								// Remove model & collisions
	SetRenderAlpha( 0 );								// The engine won't draw this model if this is set to 0 and blending is on
	m_nRenderMode = kRenderTransTexture;

	DispatchUpdateTransmitState();
}


//--------------------------------------------------------------------------------------------------------
int CDeathFallCamera::UpdateTransmitState( void )
{
	return SetTransmitState( FL_EDICT_ALWAYS );
}


//--------------------------------------------------------------------------------------------------------
void CDeathFallCamera::InputEnable( inputdata_t &inputdata )
{
	CBasePlayer *player = ToBasePlayer( inputdata.pActivator );
	if ( !player )
		return;

	Enable( player );
}


//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void CDeathFallCamera::Enable( CBasePlayer *player )
{
	return Named::CDeathFallCamera_Enable.Invoke( [&]() -> void
	{
	// Hide the player's viewmodel
	if ( player->GetActiveWeapon() )
	{
		player->GetActiveWeapon()->AddEffects( EF_NODRAW );
	}

	player->EnableControl( false );
	player->m_Local.m_bDrawViewmodel = false;
	player->SetViewEntity( this );
	player->m_Local.m_iHideHUD |= CAMERA_HIDEHUD_BITS;

	if ( player->GetFOVOwner() && player->GetFOVOwner() != player )
	{
		player->ClearZoomOwner();
	}
	player->SetFOV( this, m_fov, m_fovSpeed );
	}, this, player );
}


//--------------------------------------------------------------------------------------------------------
