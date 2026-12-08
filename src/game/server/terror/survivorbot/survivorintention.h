// SurvivorIntention.h
// Survivor Bot intentional thinking
// Author: Michael Booth, November 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_BOT_INTENTION_H_
#define _SURVIVOR_BOT_INTENTION_H_

#include "nextbotintentioninterface.h"

class SurvivorBot;


#include "tier0/memdbgon.h"
//----------------------------------------------------------------------------------------------------------------
/**
 * A RecognizedActor is an Actor we are paying attention to
 */
class RecognizedActor
{
public:
	RecognizedActor( CBaseCombatCharacter *who );

	void UpdateVisible( void );						// update internal state of VISIBLE Actor
	void UpdateAudible( void );						// update internal state of AUDIBLE Actor

	bool IsVisible( void ) const;					// return true if this recognized object is currently visible
	void MarkAsNotVisible( void );

	bool WasEverVisible( void ) const;				// return true if this threat has been visible at least once
	bool IsHiddenLessThan( float duration ) const;	// return true if this object has been out of sight for less than 'duration'
	bool IsHiddenGreaterThan( float duration ) const;	// return true if this object has been out of sight for longer than 'duration'
	float GetHiddenDuration( void ) const;			// return duration this object has been out of our sight

	float GetAge( void ) const;						// get "age" in seconds since we first noticed this threat

	CBaseCombatCharacter *GetActor( void ) const;	// get the Actor we have recognized
	const Vector &GetLastKnownPosition( void ) const;		// get last known position of this object
	CNavArea *GetLastKnownArea( void ) const;				// get last known area this object was in

private:
	CHandle< CBaseCombatCharacter > m_who;			// who we are attending to
	Vector m_lastKnownPos;							// where we last saw them
	CNavArea *m_lastKnownArea;						// nav area where we last saw them
	IntervalTimer m_hiddenTimer;					// how long since we last saw this threat
	IntervalTimer m_ageTimer;						// how long has this threat been recognized
	CHandle< CBaseCombatCharacter > m_threatVictim;	// who is being threatened by this Actor
	bool m_isVisible;
};


inline bool RecognizedActor::IsVisible( void ) const
{
	return m_isVisible;
}

inline void RecognizedActor::MarkAsNotVisible( void )
{
	m_isVisible = false;
}

inline bool RecognizedActor::WasEverVisible( void ) const
{
	return m_hiddenTimer.HasStarted();
}

inline bool RecognizedActor::IsHiddenLessThan( float duration ) const
{
	return m_hiddenTimer.IsLessThen( duration );
}

inline bool RecognizedActor::IsHiddenGreaterThan( float duration ) const
{
	return m_hiddenTimer.IsGreaterThen( duration );
}

inline float RecognizedActor::GetHiddenDuration( void ) const
{
	return m_hiddenTimer.GetElapsedTime();
}

inline float RecognizedActor::GetAge( void ) const
{
	return m_ageTimer.GetElapsedTime();
}

inline CBaseCombatCharacter *RecognizedActor::GetActor( void ) const
{
	return m_who;
}

inline const Vector &RecognizedActor::GetLastKnownPosition( void ) const
{
	return m_lastKnownPos;
}

inline CNavArea *RecognizedActor::GetLastKnownArea( void ) const
{
	return m_lastKnownArea;
}



//----------------------------------------------------------------------------------------------------------------
/**
 * The interface for intentional thinking by a Survivor Bot
 */
class SurvivorIntention : public IIntention
{
public:
	DECLARE_CLASS( SurvivorIntention, IIntention );
	
	SurvivorIntention( INextBot *bot );
	virtual ~SurvivorIntention();

	virtual void Reset( void );								// reset to initial state
	virtual void Update( void );							// update internal state

	virtual INextBotEventResponder *FirstContainedResponder( void ) const;
	virtual INextBotEventResponder *NextContainedResponder( INextBotEventResponder *current ) const;

	void PushLegsStack( Action< SurvivorBot > *action );	// push the give action onto the stack and use it as the active behavior
	void PopLegsStack( void );								// pop the leg behavior stack and return to the previous leg behavior
	void ChangeLegs( Action< SurvivorBot > *action );		// replace the top of the leg behavior stack with the given action
	void ResetLegsStack( Action< SurvivorBot > *action );	// delete the leg behavior stack and restart it with the given action
	void DestroyLegsStack( void );							// delete the leg behavior stack

	virtual void OnSound( CBaseEntity *source, const Vector &pos, KeyValues *keys );	// when an entity emits a sound. "pos" is world coordinates of sound. "keys" are from sound's GameData
	virtual void OnInjured( const CTakeDamageInfo &info );								// when bot is damaged by something

	virtual QueryResultType ShouldHurry( const INextBot *me ) const;	// are we in a hurry?
	virtual QueryResultType	IsPositionAllowed( const INextBot *me, const Vector &pos ) const;	// is the a place we can be?

	//------------------------------
	// Attention system
	// This system remembers all nearby threats we have become aware of, and
	// focuses our actions on the most salient one.
	const RecognizedActor *GetThreat( void ) const;			// get most dangerous threat we know of
	const RecognizedActor *GetVisibleThreat( void ) const;	// get most dangerous threat we know of that is also visible
	
	/**
	 * Iterate over each threat, from most dangerous first
	 * to least dangerous last
	 */
	template < typename Functor >
	bool ForEachThreat( Functor &func );

	RecognizedActor *GetUncheckedThreat( void );				// return the most dangerous threat that has not been "checked" (ie: looked at)

	void AddThreat( CBaseCombatCharacter *threat );		// force a new threat to this bot's attention

	bool IsImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *infected ) const;	// return true if given common/Boss infected is in range for an immediate attack
	bool IsDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *infected ) const;				// return true if given common/Boss infected is dangerous, but hasn't reached us yet

protected:
	SurvivorBot *m_survivorBot;
	Behavior< SurvivorBot >	*m_behavior;

	enum { MAX_LEG_STACK_SIZE = 16 };
	Behavior< SurvivorBot >	*m_legsBehavior[ MAX_LEG_STACK_SIZE ];	// lower body behavior
	int m_legsBehaviorIndex; 

	CUtlVector< RecognizedActor > m_recognizedSet;		// the set of threats we are aware of

	RecognizedActor *FindRecognized( CBaseCombatCharacter *who );

	void UpdateThreats( void );

	struct AudibleThreat
	{
		CHandle< CBaseCombatCharacter > m_who;			// who did we hear
		float m_whenAware;								// when will we become aware of them
	};
	CUtlVector< AudibleThreat > m_audibleSet;
	bool IsUnheard( CBaseCombatCharacter *threat ) const;
	
	bool IsBoomerImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *boomer ) const;		// return true if Boomer is in range and can vomit or explode on/near given Survivor
	bool IsSmokerImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *smoker ) const;		// return true if Smoker is in range and can grab the given Survivor with his tongue
	bool IsHunterImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *hunter ) const;		// return true if Hunter is pouncing at the given Survivor
	bool IsChargerImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *chargerActor ) const;
	bool IsSpitterImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *spitterActor ) const;	// Returns true if the spitter is in range to spit.
	bool IsJockeyImmediatelyDangerousTo( const  CTerrorPlayer *survivor, CBaseCombatCharacter *chargerActor ) const;  // returns true if the Jockey is within leap distance
	bool IsTankImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *tank ) const;
	bool IsWitchImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *witch ) const;
	bool IsCommonImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *infected ) const;
};


template < typename Functor > 
bool SurvivorIntention::ForEachThreat( Functor &func )
{
	for( int i=0; i<m_recognizedSet.Count(); ++i )
	{
		if ( m_recognizedSet[i].GetActor() != NULL )
		{
			if ( !func( m_recognizedSet[i] ) )
			{
				return false;
			}
		}
	}

	return true;
}


inline INextBotEventResponder *SurvivorIntention::FirstContainedResponder( void ) const
{
	return m_behavior;
}

inline INextBotEventResponder *SurvivorIntention::NextContainedResponder( INextBotEventResponder *current ) const
{
	if ( current == m_behavior )
	{
		return m_legsBehavior[ m_legsBehaviorIndex ];
	}

	return NULL;
}

inline void SurvivorIntention::PushLegsStack( Action< SurvivorBot > *action )
{
	if ( m_legsBehaviorIndex < MAX_LEG_STACK_SIZE-1 )
	{
		m_legsBehavior[ ++m_legsBehaviorIndex ] = new Behavior< SurvivorBot >( action );
	}
	else
	{
		Assert( false && "PushLegsStack: Overflow" );
		DevMsg( "%3.2f: %s: PushLegsStack: Overflow\n", gpGlobals->curtime, GetBot()->GetDebugIdentifier() );
		if ( action )
		{
			delete action;
		}
	}
}

inline void SurvivorIntention::PopLegsStack( void )
{
	if ( m_legsBehaviorIndex > 0 )
	{
		delete m_legsBehavior[ m_legsBehaviorIndex-- ];

		if ( m_legsBehavior[ m_legsBehaviorIndex ] )
		{
			// resume the old behavior
			m_legsBehavior[ m_legsBehaviorIndex ]->Resume( m_survivorBot );
		}
	}
	else
	{
		Assert( false && "PopLegsStack: Underflow" );
		DevMsg( "%3.2f: %s: PopLegsStack: Underflow\n", gpGlobals->curtime, GetBot()->GetDebugIdentifier() );
	}
}

inline void SurvivorIntention::ChangeLegs( Action< SurvivorBot > *action )
{
	Behavior< SurvivorBot > *old = m_legsBehavior[ m_legsBehaviorIndex ];
	m_legsBehavior[ m_legsBehaviorIndex ] = new Behavior< SurvivorBot >( action );
	if ( old )
	{
		delete old;
	}
}

inline void SurvivorIntention::ResetLegsStack( Action< SurvivorBot > *action )
{
	DestroyLegsStack();

	m_legsBehaviorIndex = 0;
	m_legsBehavior[ m_legsBehaviorIndex ] = new Behavior< SurvivorBot >( action );
}

inline void SurvivorIntention::DestroyLegsStack( void )
{
	while( m_legsBehaviorIndex >= 0 )
	{
		if ( m_legsBehavior[ m_legsBehaviorIndex ] )
		{
			delete m_legsBehavior[ m_legsBehaviorIndex ];
		}
		--m_legsBehaviorIndex;
	}

	m_legsBehaviorIndex = 0;
	m_legsBehavior[0] = NULL;
}

inline const RecognizedActor *SurvivorIntention::GetThreat( void ) const
{
	if ( m_recognizedSet.Count() > 0 && m_recognizedSet[0].GetActor() != NULL )
	{
		return &m_recognizedSet[0];
	}

	return NULL;
}

inline const RecognizedActor *SurvivorIntention::GetVisibleThreat( void ) const
{
	for( int i=0; i<m_recognizedSet.Count(); ++i )
	{
		if ( m_recognizedSet[i].IsVisible() && m_recognizedSet[i].GetActor() != NULL )
		{
			return &m_recognizedSet[i];
		}
	}

	return NULL;
}

inline bool SurvivorIntention::IsUnheard( CBaseCombatCharacter *threat ) const
{
	if ( threat )
	{
		for( int i=0; i<m_audibleSet.Count(); ++i )
		{
			if ( m_audibleSet[i].m_who != NULL && m_audibleSet[i].m_who->entindex() == threat->entindex() )
			{
				// not unheard - we already heard this threat
				return false;
			}
		}
	}

	return true;
}


#include "tier0/memdbgoff.h"


#endif // _SURVIVOR_BOT_INTENTION_H_
