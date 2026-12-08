// BoomerLocomotion.h
// Locomotor for the Boomer
// Author: Michael Booth, June 2008

#ifndef _BOOMER_LOCOMOTION_H_
#define _BOOMER_LOCOMOTION_H_

#include "nextbotplayerlocomotion.h"

//--------------------------------------------------------------------------------------------------
/**
 * Boomer locomotion implementation
 */
class BoomerLocomotion : public PlayerLocomotion
{
public:
	BoomerLocomotion( INextBot *bot );
	virtual ~BoomerLocomotion() { }

	virtual void Reset( void );							// reset to initial state
	virtual void Update( void );						// update internal state

	virtual bool IsAreaTraversable( const CNavArea *baseArea ) const;	// return true if given area can be used for navigation
	virtual bool IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when = EVENTUALLY ) const; 	// return true if the given entity can be ignored during locomotion
};


#endif // _BOOMER_LOCOMOTION_H_

