// JockeyLocomotion.h
// Locomotor for the Jockey

#ifndef _JOCKEY_LOCOMOTION_H_
#define _JOCKEY_LOCOMOTION_H_

#include "nextbotplayerlocomotion.h"

//--------------------------------------------------------------------------------------------------
/**
 * Jockey locomotion implementation
 */
class JockeyLocomotion : public PlayerLocomotion
{
public:
	JockeyLocomotion( INextBot *bot );
	virtual ~JockeyLocomotion() { }

	virtual void Reset( void );							// reset to initial state
	virtual void Update( void );						// update internal state

	virtual bool IsAreaTraversable( const CNavArea *baseArea ) const;	// return true if given area can be used for navigation
	virtual bool IsEntityTraversable( CBaseEntity *obstacle, TraverseWhenType when = EVENTUALLY ) const; 	// return true if the given entity can be ignored during locomotion
};

#endif // _JOCKEY_LOCOMOTION_H_

