//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Mounted gun (adapted from L4D's Minigun)
//
// $NoKeywords: $
//=====================================================================================//

#ifndef MOUNTEDGUN_SERVER_H
#define MOUNTEDGUN_SERVER_H

#include "mountedweaponserver.h"

//--------------------------------------------------------------------------------------------------------
class CPropMountedGun : public CBaseMountedWeapon
{
public:
	DECLARE_CLASS( CPropMountedGun, CBaseMountedWeapon );
	DECLARE_SERVERCLASS();

	CPropMountedGun( void );
	~CPropMountedGun();

	virtual void PopulatePoseParameters( void );

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual int	ObjectCaps() { return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE | FCAP_USE_IN_RADIUS; }
	virtual bool OnControls( CBaseEntity *pTest );
	virtual void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	virtual bool OverridePropdata( void ) { return true; }
	virtual int UpdateTransmitState( void );
	virtual int ShouldTransmit( const CCheckTransmitInfo *pInfo );
	virtual	bool ShouldCollide( int collisionGroup, int contentsMask ) const;

	bool IsOccupied( void ) const;

	string_t GetAmmoTypeString() const { return m_ammoType; }

	void AngleThink( void );
	void FireThink( void );
	bool IsOverheated( void ) const { return m_overheated; }

	virtual void GetStandPosition( Vector *position ) const;

	DECLARE_DATADESC();

	void GetAngleConstraints( QAngle &initialAngles, float &flMinYaw, float &flMaxYaw, float &flMinPitch, float &flMaxPitch );

protected:
	void OnFireStart( void );
	void OnFireStop( void );

	void StartRumbleEffect( CTerrorPlayer *pTarget );
	void StopRumbleEffect( CTerrorPlayer *pTarget );

	void UpdateBarrelMovement( float deltaT );
	void UpdateHeat( float deltaT );
	void UpdatePoseParameters( void );
	float UpdatePoseParameter( int index, float currentValue, float target, float rate, float deltaT );


	QAngle m_parentAngles;

	float m_lastFireTime;
	float m_lastThinkTime;

	float m_flBarrelCurrentVelocity;
	float m_flBarrelTargetVelocity;
	float m_flBarrelAngle;

	string_t m_ammoType;

	int m_yawPoseParameterIndex;
	int m_pitchPoseParameterIndex;

	float m_yawPoseParameter;
	float m_pitchPoseParameter;

	CountdownTimer	m_mountCooldownTimer;	// This is used to keep a player on a mounted gun for a small amount of time when they first mount it 
	COutputEvent	m_OnFireStart;
	COutputEvent	m_OnFireStop;

public:
	int m_shellAttachment;
	int m_muzzleFlashAttachment;
};

#endif // MOUNTEDGUN_SERVER_H
