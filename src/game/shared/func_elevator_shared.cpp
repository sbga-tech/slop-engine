// func_elevator_shared.cpp
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "tier0/vprof.h"

#ifdef CLIENT_DLL
#include "c_func_elevator.h"
#define CFuncElevator C_FuncElevator
#define HumanHeight VEC_HULL_MAX.z
#include "prediction.h"
#include "c_playerresource.h"
#else
#include "func_elevator.h"
#include "nav.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"
		
CUtlVector< CFuncElevator * >	CFuncElevator::s_Elevators;
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CFuncElevator::CFuncElevator()
{
	s_Elevators.AddToTail( this );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CFuncElevator::~CFuncElevator()
{
	s_Elevators.FindAndRemove( this );
}

int CFuncElevator::GetElevatorCount()
{
	return s_Elevators.Count();
}

CFuncElevator *CFuncElevator::GetElevator( int index )
{
	if ( index < 0 || index >= s_Elevators.Count() )
		return NULL;

	return s_Elevators[ index ];
}

//--------------------------------------------------------------------------------------------------------
bool CFuncElevator::IsMoving( void ) const
{
	return m_isMoving && ( gpGlobals->curtime >= m_movementStartTime );
}

float CFuncElevator::GetHeightForTime( char const *pContext, float t, float &flVelocity ) const
{
	flVelocity = 0.0f;

	if ( !IsMoving()  )
	{
		return GetAbsOrigin().z;
	}

	// How long have we been moving since the m_movementStartTime
	float flElapsed = t - m_movementStartTime;
	if ( flElapsed <= 0.0f )
	{
		return m_movementStartZ;
	}

	// What is the target speed in the direction we are moving
	float flTargetSpeed = ( m_movementStartZ > m_destinationFloorPosition ) ? -m_maxSpeed : m_maxSpeed;

	float flAccelerationPeriod = m_maxSpeed / m_acceleration;

	// Still ramping up?
	if ( flElapsed < flAccelerationPeriod )
	{
		// During the acceleration period we go from m_movementStartSpeed to targetSpeed linearly
		float flEndSpeed = flTargetSpeed * ( flElapsed / flAccelerationPeriod );
		float flAvgSpeed = ( m_movementStartSpeed + flEndSpeed ) * 0.5f;
		flVelocity = flEndSpeed;
		return m_movementStartZ + flAvgSpeed * flElapsed;
	}

	// Remove acceleration period from time
	flElapsed -= flAccelerationPeriod;

	// We're moving at the target speed, assume the accel period moved us up by the average speed
	float flAccelerationFinishedZ = m_movementStartZ + ( m_movementStartSpeed + flTargetSpeed ) * 0.5f * flAccelerationPeriod;

	// Now move constant velocity
	float flCurrentZ = flAccelerationFinishedZ + ( flTargetSpeed * flElapsed );
	if ( ( flTargetSpeed > 0.0f && flCurrentZ >= m_destinationFloorPosition ) ||
		 ( flTargetSpeed < 0.0f && flCurrentZ <= m_destinationFloorPosition ) )
	{
		flVelocity = 0.0f;
		return m_destinationFloorPosition;
	}

	// Deceleration is inverse of acceleration
	float flDecelerationDistance = flTargetSpeed * 0.5f * flAccelerationPeriod;
	float flDistanceRemaining = m_destinationFloorPosition - flCurrentZ;
	if ( fabs( flDistanceRemaining ) >= fabs( flDecelerationDistance ) )
	{
		// We're at the target speed
		flVelocity = flTargetSpeed;
		return flCurrentZ;
	}

	// Deceleration period
	float flDecelerationStartZ = m_destinationFloorPosition - flDecelerationDistance;

	// Distance traveled at full speed
	float flDistanceTraveled = flDecelerationStartZ - flAccelerationFinishedZ;
	flElapsed -= ( flDistanceTraveled / flTargetSpeed );

	// We got to the end
	if ( flElapsed >= flAccelerationPeriod )
	{
		flVelocity = 0.0f;
		return m_destinationFloorPosition;
	}

	float flStartSpeed = flTargetSpeed;
	float flEndSpeed = flTargetSpeed * ( 1.0f - flElapsed / flAccelerationPeriod );
	float flAvgSpeed = ( flStartSpeed + flEndSpeed ) * 0.5f;

	flVelocity = flEndSpeed;
	return flDecelerationStartZ +  flAvgSpeed * flElapsed;
}


//--------------------------------------------------------------------------------------------------------
float CFuncElevator::GetCurrentHeight( char const *pContext )
{
	return GetHeightForTime( pContext, gpGlobals->curtime, m_currentSpeed );
}


