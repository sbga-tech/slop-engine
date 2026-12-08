// JockeyIntention.h
// Jockey intentional thinking

#ifndef _JOCKEY_INTENTION_H_
#define _JOCKEY_INTENTION_H_

#include "nextbotintentioninterface.h"
#include "nextbotbehavior.h"

class Jockey;

//----------------------------------------------------------------------------------------------------------------
/**
 * The interface for intentional thinking by a Jockey
 * We need a specific class for this because the Action system depends on templates
 * which key off of specific types, like "Jockey".
 */
class JockeyIntention : public IIntention
{
public:
	DECLARE_CLASS( JockeyIntention, IIntention );
	
	JockeyIntention( INextBot *bot );
	virtual ~JockeyIntention();

	virtual void Reset( void );								// reset to initial state
	virtual void Update( void );							// update internal state

	virtual INextBotEventResponder *FirstContainedResponder( void ) const;

protected:
	Jockey *m_jockey;
	Behavior< Jockey > *m_behavior;
};

inline INextBotEventResponder *JockeyIntention::FirstContainedResponder( void ) const
{
	return m_behavior;
}

#endif // _JOCKEY_INTENTION_H_
