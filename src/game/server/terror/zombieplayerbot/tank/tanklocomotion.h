// TankLocomotion.h
// Locomotor for the Tank
// Author: Michael Booth, May 2008

#ifndef _TANK_LOCOMOTION_H_
#define _TANK_LOCOMOTION_H_

#include "nextbotplayerlocomotion.h"

//--------------------------------------------------------------------------------------------------
/**
 * Tank locomotion implementation
 */
class TankLocomotion : public PlayerLocomotion
{
public:
	TankLocomotion( INextBot *bot );
	virtual ~TankLocomotion() { }

	virtual void Reset( void );							// reset to initial state
	virtual void Update( void );						// update internal state

	virtual bool IsOnGround( void ) const;

	virtual void OnAnimationActivityComplete( int activity );
	virtual void OnAnimationActivityInterrupted( int activity );

	virtual bool IsAreaTraversable( const CNavArea *baseArea ) const;	// return true if given area can be used for navigation
	virtual bool IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when = EVENTUALLY ) const; 	// return true if the given entity can be ignored during locomotion

	virtual float GetMaxJumpHeight( void ) const;			// return maximum height of a jump
	virtual bool ClimbUpToLedge( const Vector &landingGoal, const Vector &landingForward, const CBaseEntity *obstacle );	// initiate a jump to an adjacent high ledge, return false if climb can't start
};

inline float TankLocomotion::GetMaxJumpHeight( void ) const
{
	return 200.0f;
}

#endif // _TANK_LOCOMOTION_H_

