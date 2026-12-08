// c_func_elevator.cpp
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef C_FUNC_ELEVATOR_H
#define C_FUNC_ELEVATOR_H

#include "c_basedoor.h"

#if defined( CLIENT_DLL )
#define CFuncElevator C_FuncElevator
#endif

//--------------------------------------------------------------------------------------------------------
class C_FuncElevator: public C_BaseToggle
{
public:
	DECLARE_CLASS( C_FuncElevator, C_BaseToggle );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_vecVelocity );
	IMPLEMENT_NETWORK_VAR_FOR_DERIVED( m_fFlags );

	C_FuncElevator();
	~C_FuncElevator();

	// Prediction stuff
	virtual void		OnDataChanged( DataUpdateType_t type );

	float				GetCurrentSpeed( void ) const;			///< Returns the z velocity of the elevator, or 0 if the elevator is stopped

	virtual const Vector &GetRenderOrigin( void );
	virtual bool Interpolate( float currentTime );
	float				GetCurrentHeight( char const *pContext );
	bool				IsMoving( void ) const;					// Returns true if the elevator is in motion

	float				GetHeightForTime( char const *pContext, float t, float &flVelocity ) const;
	float				GetRenderTime();

	virtual bool	IsElevator( void ) const { return true; }
	float				GetCachedInterpolationAmount() const { return m_flInterpolation; }

	static int GetElevatorCount();
	static CFuncElevator *GetElevator( int index );
	static CUtlVector< CFuncElevator * >	s_Elevators;

private:
	Vector m_lastRenderOrigin;
	float m_destinationFloorPosition;
	float m_maxSpeed;
	float m_acceleration;
	float m_currentSpeed;
	float m_movementStartTime;
	float m_movementStartSpeed;
	float m_movementStartZ;
	bool m_isMoving;

	float	m_flInterpolation;
};


//--------------------------------------------------------------------------------------------------------
inline float C_FuncElevator::GetCurrentSpeed( void ) const
{
	return m_currentSpeed;
}


#endif // C_FUNC_ELEVATOR_H
