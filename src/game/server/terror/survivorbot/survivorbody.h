// SurvivorBody.h
// Body interface for SurvivorBots
// Author: Michael Booth, August 2008

#ifndef _SURVIVOR_BODY_H_
#define _SURVIVOR_BODY_H_

#include "nextbotplayerbody.h"


//----------------------------------------------------------------------------------------------------------------
class SurvivorBody : public PlayerBody
{
public:
	DECLARE_CLASS( SurvivorBody, PlayerBody );

	SurvivorBody( INextBot *bot );
	virtual ~SurvivorBody();

	virtual void Upkeep( void );									// lightweight update guaranteed to occur every server tick

	virtual float GetMaxHeadAngularVelocity( void ) const;			// return max turn rate of head in degrees/second
};


#endif // _SURVIVOR_BODY_H_
