// NextBotIntentionInterface.h
// Interface for intentional thinking
// Author: Michael Booth, April 2005
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _NEXT_BOT_INTENTION_INTERFACE_H_
#define _NEXT_BOT_INTENTION_INTERFACE_H_

#include "nextbotcomponentinterface.h"
#include "nextbotcontextualqueryinterface.h"
#include "nextbotbehavior.h"

class INextBot;

//----------------------------------------------------------------------------------------------------------------
/**
 * The interface for intentional thinking.
 * The assumption is that this is a container for one or more concurrent Behaviors.
 * The "primary" Behavior is the FirstContainedResponder, and so on.  
 * IContextualQuery requests are prioritized in contained responder order, such that the first responder
 * that returns a definitive answer is accepted.  WITHIN a given responder (ie: a Behavior), the deepest child
 * Behavior in the active stack is asked first, then its parent, and so on, allowing the most specific active
 * Behavior to override the query responses of its more general parent Behaviors.
 */
class IIntention : public INextBotComponent, public IContextualQuery
{
public:
	IIntention( INextBot *bot ) : INextBotComponent( bot ) { }
	virtual ~IIntention() { }

	virtual void Reset( void )  { INextBotComponent::Reset(); }	// reset to initial state
	virtual void Update( void ) { }								// update internal state

	virtual const char *GetDebugString( void ) const;			// return string describing current internal behavior state, for debugging

	// IContextualQuery propagation --------------------------------
	virtual QueryResultType			ShouldPickUp( const INextBot *me, CBaseEntity *item ) const;		// if the desired item was available right now, should we pick it up?
	virtual QueryResultType			ShouldHurry( const INextBot *me ) const;							// are we in a hurry?
	virtual QueryResultType			IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;		// return true if we should wait for 'blocker' that is across our path somewhere up ahead.
	virtual Vector					SelectTargetPoint( const INextBot *me, const CBaseCombatCharacter *subject ) const;		// given a subject, return the world space position we should aim at
	virtual QueryResultType			IsPositionAllowed( const INextBot *me, const Vector &pos ) const;	// is the a place we can be?
	virtual const Path *			QueryCurrentPath( const INextBot *me ) const;						// return the path we plan on following
	virtual CBaseCombatCharacter *	SelectMoreDangerousThreat( const INextBot *me, 
															   const CBaseCombatCharacter *subject,		// the subject of the danger
															   CBaseCombatCharacter *threat1, 
															   CBaseCombatCharacter *threat2 ) const;	// return the more dangerous of the two threats, or NULL if we have no opinion
	// NOTE: As further queries are added, update the Behavior class to propagate them
};

inline const char *IIntention::GetDebugString( void ) const
{
	static CFmtStrN< 1024 > str;

	str.Clear();
	bool isStart = true;

	for ( INextBotEventResponder *sub = FirstContainedResponder(); sub; sub = NextContainedResponder( sub ) )
	{
		if ( isStart )
			str.sprintf( "%s", sub->GetDebugString() );
		else
			str.sprintf( "%s, %s", str.Access(), sub->GetDebugString() );
	}

	return str;
}


inline QueryResultType IIntention::ShouldPickUp( const INextBot *me, CBaseEntity *item ) const
{
	for ( INextBotEventResponder *sub = FirstContainedResponder(); sub; sub = NextContainedResponder( sub ) )
	{
		const IContextualQuery *query = dynamic_cast< const IContextualQuery * >( sub );
		if ( query )
		{
			// return the response of the first responder that gives a definitive answer
			QueryResultType result = query->ShouldPickUp( me, item );
			if ( result != ANSWER_UNDEFINED )
			{
				return result;
			}
		}
	}	
	return ANSWER_UNDEFINED;
}


inline QueryResultType IIntention::ShouldHurry( const INextBot *me ) const
{
	for ( INextBotEventResponder *sub = FirstContainedResponder(); sub; sub = NextContainedResponder( sub ) )
	{
		const IContextualQuery *query = dynamic_cast< const IContextualQuery * >( sub );
		if ( query )
		{
			// return the response of the first responder that gives a definitive answer
			QueryResultType result = query->ShouldHurry( me );
			if ( result != ANSWER_UNDEFINED )
			{
				return result;
			}
		}
	}	
	return ANSWER_UNDEFINED;
}


inline QueryResultType IIntention::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	for ( INextBotEventResponder *sub = FirstContainedResponder(); sub; sub = NextContainedResponder( sub ) )
	{
		const IContextualQuery *query = dynamic_cast< const IContextualQuery * >( sub );
		if ( query )
		{
			// return the response of the first responder that gives a definitive answer
			QueryResultType result = query->IsHindrance( me, blocker );
			if ( result != ANSWER_UNDEFINED )
			{
				return result;
			}
		}
	}	
	return ANSWER_UNDEFINED;
}


inline QueryResultType IIntention::IsPositionAllowed( const INextBot *me, const Vector &pos ) const
{
	for ( INextBotEventResponder *sub = FirstContainedResponder(); sub; sub = NextContainedResponder( sub ) )
	{
		const IContextualQuery *query = dynamic_cast< const IContextualQuery * >( sub );
		if ( query )
		{
			// return the response of the first responder that gives a definitive answer
			QueryResultType result = query->IsPositionAllowed( me, pos );
			if ( result != ANSWER_UNDEFINED )
			{
				return result;
			}
		}
	}	
	return ANSWER_UNDEFINED;
}

inline const Path * IIntention::QueryCurrentPath( const INextBot *me ) const
{
	for ( INextBotEventResponder *sub = FirstContainedResponder(); sub; sub = NextContainedResponder( sub ) )
	{
		const IContextualQuery *query = dynamic_cast< const IContextualQuery * >( sub );
		if ( query )
		{
			// return the response of the first responder that gives a definitive answer
			const Path *result = query->QueryCurrentPath( me );
			if ( result != NULL )
			{
				return result;
			}
		}
	}	
	return NULL;
}


#endif // _NEXT_BOT_INTENTION_INTERFACE_H_
