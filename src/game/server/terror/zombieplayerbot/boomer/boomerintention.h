// BoomerIntention.h
// Boomer intentional thinking
// Author: Michael Booth, June 2008

#ifndef _BOOMER_INTENTION_H_
#define _BOOMER_INTENTION_H_

#include "nextbotintentioninterface.h"
#include "nextbotbehavior.h"

class Boomer;

//----------------------------------------------------------------------------------------------------------------
/**
 * The interface for intentional thinking by a Boomer
 * We need a specific class for this because the Action system depends on templates
 * which key off of specific types, like "Boomer".
 */
class BoomerIntention : public IIntention
{
public:
	DECLARE_CLASS( BoomerIntention, IIntention );
	
	BoomerIntention( INextBot *bot );
	virtual ~BoomerIntention();

	virtual void Reset( void );								// reset to initial state
	virtual void Update( void );							// update internal state

	virtual INextBotEventResponder *FirstContainedResponder( void ) const;

protected:
	Boomer *m_boomer;
	Behavior< Boomer > *m_behavior;
};

inline INextBotEventResponder *BoomerIntention::FirstContainedResponder( void ) const
{
	return m_behavior;
}

#endif // _BOOMER_INTENTION_H_
