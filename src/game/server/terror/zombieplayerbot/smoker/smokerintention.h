// SmokerIntention.h
// Smoker intentional thinking
// Author: Michael Booth, June 2008

#ifndef _SMOKER_INTENTION_H_
#define _SMOKER_INTENTION_H_

#include "nextbotintentioninterface.h"
#include "nextbotbehavior.h"

class Smoker;

//----------------------------------------------------------------------------------------------------------------
/**
 * The interface for intentional thinking by a Smoker
 * We need a specific class for this because the Action system depends on templates
 * which key off of specific types, like "Smoker".
 */
class SmokerIntention : public IIntention
{
public:
	DECLARE_CLASS( SmokerIntention, IIntention );

	SmokerIntention( INextBot *bot );
	virtual ~SmokerIntention();

	virtual void Reset( void );								// reset to initial state
	virtual void Update( void );							// update internal state

	virtual INextBotEventResponder *FirstContainedResponder( void ) const;

protected:
	Smoker *m_smoker;
	Behavior< Smoker > *m_behavior;
};

inline INextBotEventResponder *SmokerIntention::FirstContainedResponder( void ) const
{
	return m_behavior;
}

#endif // _SMOKER_INTENTION_H_
