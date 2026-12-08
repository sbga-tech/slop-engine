// HunterLocomotion.h
// Locomotor for the Hunter
// Author: Michael Booth, June 2008

#ifndef _HUNTER_LOCOMOTION_H_
#define _HUNTER_LOCOMOTION_H_

#include "nextbotplayerlocomotion.h"

//--------------------------------------------------------------------------------------------------
/**
 * Hunter locomotion implementation
 */
class HunterLocomotion : public PlayerLocomotion
{
public:
	HunterLocomotion( INextBot *bot );
	virtual ~HunterLocomotion() { }

	virtual void Reset( void );							// reset to initial state
	virtual void Update( void );						// update internal state

	virtual bool IsAreaTraversable( const CNavArea *baseArea ) const;	// return true if given area can be used for navigation
	virtual bool IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when = EVENTUALLY ) const; 	// return true if the given entity can be ignored during locomotion
};


#endif // _HUNTER_LOCOMOTION_H_

