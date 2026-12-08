// HunterIntention.h
// Hunter intentional thinking
// Author: Michael Booth, June 2008

#ifndef _HUNTER_INTENTION_H_
#define _HUNTER_INTENTION_H_

#include "nextbotintentioninterface.h"
#include "nextbotbehavior.h"

class Hunter;

//----------------------------------------------------------------------------------------------------------------
/**
 * The interface for intentional thinking by a Hunter
 * We need a specific class for this because the Action system depends on templates
 * which key off of specific types, like "Hunter".
 */
class HunterIntention : public IIntention
{
public:
	DECLARE_CLASS( HunterIntention, IIntention );
	
	HunterIntention( INextBot *bot );
	virtual ~HunterIntention();

	virtual void Reset( void );								// reset to initial state
	virtual void Update( void );							// update internal state

	virtual INextBotEventResponder *FirstContainedResponder( void ) const;

protected:
	Hunter *m_hunter;
	Behavior< Hunter > *m_behavior;
};

inline INextBotEventResponder *HunterIntention::FirstContainedResponder( void ) const
{
	return m_behavior;
}

#endif // _HUNTER_INTENTION_H_
