// SmokerLocomotion.h
// Locomotor for the Smoker
// Author: Michael Booth, June 2008

#ifndef _SMOKER_LOCOMOTION_H_
#define _SMOKER_LOCOMOTION_H_

#include "nextbotplayerlocomotion.h"

//--------------------------------------------------------------------------------------------------
/**
* Smoker locomotion implementation
*/
class SmokerLocomotion : public PlayerLocomotion
{
public:
	SmokerLocomotion( INextBot *bot );
	virtual ~SmokerLocomotion() { }

	virtual void Reset( void );							// reset to initial state
	virtual void Update( void );						// update internal state

	virtual bool IsAreaTraversable( const CNavArea *baseArea ) const;	// return true if given area can be used for navigation
	virtual bool IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when = EVENTUALLY ) const; 	// return true if the given entity can be ignored during locomotion
};


#endif // _SMOKER_LOCOMOTION_H_

