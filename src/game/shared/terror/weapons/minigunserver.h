//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef MINIGUN_SERVER_H
#define MINIGUN_SERVER_H

#include "mountedweaponserver.h"

//--------------------------------------------------------------------------------------------------------
class CPropMinigun : public CBaseMountedWeapon
{
public:
	DECLARE_CLASS( CPropMinigun, CBaseMountedWeapon );
	DECLARE_SERVERCLASS();

	CPropMinigun( void );
	~CPropMinigun();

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


	void AngleThink( void );
	void FireThink( void );

	virtual void GetStandPosition( Vector *position ) const;

	DECLARE_DATADESC();

protected:
	void OnFireStart( void );
	void OnFireStop( void );

	void UpdateBarrelMovement( float deltaT );
	void UpdateHeat( float deltaT );
	void UpdatePoseParameters( void );
	float UpdatePoseParameter( int index, float currentValue, float target, float rate, float deltaT );


	QAngle m_parentAngles;

	float m_lastFireTime;
	QAngle m_lastFireAngle;
	float m_lastThinkTime;

	float m_flBarrelCurrentVelocity;
	float m_flBarrelTargetVelocity;
	float m_flBarrelAngle;

	string_t m_ammoType;

	int m_yawPoseParameterIndex;
	int m_pitchPoseParameterIndex;

	float m_yawPoseParameter;
	float m_pitchPoseParameter;

	COutputEvent	m_OnFireStart;
	COutputEvent	m_OnFireStop;
};

#endif // MINIGUN_SERVER_H
