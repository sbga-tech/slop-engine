// TankIntention.h
// Tank intentional thinking
// Author: Michael Booth, May 2008

#ifndef _TANK_INTENTION_H_
#define _TANK_INTENTION_H_

#include "nextbotintentioninterface.h"
#include "nextbotbehavior.h"

class Tank;

//----------------------------------------------------------------------------------------------------------------
/**
 * The interface for intentional thinking by a Tank
 * We need a specific class for this because the Action system depends on templates
 * which key off of specific types, like "Tank".
 */
class TankIntention : public IIntention
{
public:
	DECLARE_CLASS( TankIntention, IIntention );
	
	TankIntention( INextBot *bot );
	virtual ~TankIntention();

	virtual void Reset( void );								// reset to initial state
	virtual void Update( void );							// update internal state

	virtual INextBotEventResponder *FirstContainedResponder( void ) const;

protected:
	Tank *m_tank;
	Behavior< Tank > *m_behavior;
};

inline INextBotEventResponder *TankIntention::FirstContainedResponder( void ) const
{
	return m_behavior;
}

#endif // _TANK_INTENTION_H_
