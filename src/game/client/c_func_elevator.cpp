// c_func_elevator.cpp
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "c_func_elevator.h"
#undef CFuncElevator

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar cl_elevator_physics( "cl_elevator_physics", "1" );

BEGIN_PREDICTION_DATA_NO_BASE( C_FuncElevator )
	DEFINE_PRED_FIELD_TOL( m_vecNetworkOrigin.x, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.125f ),
	DEFINE_PRED_FIELD_TOL( m_vecNetworkOrigin.y, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.125f ),
	DEFINE_PRED_FIELD_TOL( m_vecNetworkOrigin.z, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.125f ),
	DEFINE_PRED_FIELD_TOL( m_acceleration, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.125f ),
	DEFINE_PRED_FIELD_TOL( m_currentSpeed, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.125f ),
END_PREDICTION_DATA()

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT( C_FuncElevator, DT_FuncElevator, CFuncElevator )
	RecvPropVector( RECVINFO_NAME( m_vecNetworkOrigin, m_vecOrigin ) ),
	RecvPropFloat( RECVINFO( m_acceleration ) ),
	RecvPropFloat( RECVINFO( m_currentSpeed ) ),
	RecvPropFloat( RECVINFO( m_movementStartTime ) ),
	RecvPropFloat( RECVINFO( m_movementStartSpeed ) ),
	RecvPropFloat( RECVINFO( m_movementStartZ ) ),
	RecvPropFloat( RECVINFO( m_destinationFloorPosition ) ),
	RecvPropFloat( RECVINFO( m_maxSpeed ) ),
	RecvPropBool( RECVINFO( m_isMoving ) ),
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
void C_FuncElevator::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	bool bCreate = (type == DATA_UPDATE_CREATED) ? true : false;
	if ( bCreate )
	{
		m_flInterpolation = GetInterpolationAmount( LATCH_SIMULATION_VAR );
	}

	if ( cl_elevator_physics.GetBool() )
	{
		if ( bCreate )
		{
			VPhysicsShadowDataChanged( bCreate, this );
		}
		else if ( VPhysicsGetObject() )
		{
			// this is the "elevator" time we are going to render
			float flTimeNow = GetRenderTime();

			// this is the last network update
			Vector vOrigin = GetNetworkOrigin();
			QAngle angles = GetNetworkAngles();
			
			// Look ahead into the future to set a target for the elevator's physics object
			float flCurrentSimTime = physenv->GetSimulationTime();
			
			// we've already simulated up until here
			float flNextSimTime = physenv->GetNextFrameTime();

			float flStep = physenv->GetSimulationTimestep();

			// look ahead 60ms
			float flDelta = 0.060f - (flNextSimTime - flCurrentSimTime) + gpGlobals->frametime;
			float flTimeToArrive = flNextSimTime;
			while ( flDelta > 0 )
			{
				flTimeToArrive += flStep;
				flDelta -= flStep;
			}

			// Now compute the "elevator" time for the physics time we want
			// and lookup the height at that time
			float flLookaheadTime = flTimeNow + (flTimeToArrive - flCurrentSimTime);
			float flDummyVel = 0;
			vOrigin.z = GetHeightForTime( "PhysicsUpdate", flLookaheadTime, flDummyVel );
			// Now set the physics object target to that future position arriving in the number of steps we looked ahead
			VPhysicsShadowUpdateHierarchy( this, VPhysicsGetObject(), vOrigin, angles, flTimeToArrive - flNextSimTime );
		}
	}
}

float C_FuncElevator::GetRenderTime()
{
	float flRenderTime = gpGlobals->curtime - m_flInterpolation;

	// Since elevator position is predicted, render it in prediction time
	C_BasePlayer *pl = C_BasePlayer::GetLocalPlayer( 0 );
	if ( pl )
	{
		flRenderTime = pl->GetFinalPredictedTime() - TICK_INTERVAL;
		if ( !engine->IsPaused() )
		{
			flRenderTime += ( gpGlobals->interpolation_amount * TICK_INTERVAL );
		}
	}
	return flRenderTime;
}


const Vector &C_FuncElevator::GetRenderOrigin( void )
{
	m_lastRenderOrigin = BaseClass::GetRenderOrigin();
	float dummy;
	float flRenderTime = GetRenderTime();

	m_lastRenderOrigin.z = GetHeightForTime( "GetRenderOrigin", flRenderTime, dummy );
	return m_lastRenderOrigin;
}

bool C_FuncElevator::Interpolate( float currentTime )
{
	bool bret = BaseClass::Interpolate( currentTime );
	SetAbsOrigin( GetRenderOrigin() );
	return bret;
}


