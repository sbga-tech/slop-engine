// NextBotVisionInterface.h
// Visual information query interface for bots
// Author: Michael Booth, April 2005
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _NEXT_BOT_VISION_INTERFACE_H_
#define _NEXT_BOT_VISION_INTERFACE_H_

#include "nextbotcomponentinterface.h"

class IBody;
class INextBotEntityFilter;

//----------------------------------------------------------------------------------------------------------------
/**
 * The interface for HOW the bot sees (near sighted? night vision? etc)
 */
class IVision : public INextBotComponent
{
public:
	IVision( INextBot *bot ) : INextBotComponent( bot ) { }
	virtual ~IVision() { }

	virtual void Reset( void );									// reset to initial state
	virtual void Update( void );								// update internal state

	/**
	 * Iterate each interesting entity we are visually aware of.
	 * If functor returns false, stop iterating and return false.
	 */
	template < typename Functor >
	bool ForEachRecognized( Functor &func );

	virtual CBaseEntity *GetPrimaryRecognizedThreat( void ) const;	// return the biggest threat we are aware of
	virtual float GetTimeSinceVisible( int team ) const;		// return time since we saw any member of the given team

	virtual CBaseEntity *GetClosestRecognized( int team = TEAM_ANY ) const;	// return the closest recognized entity
	virtual int GetRecognizedCount( int team, float rangeLimit = -1.0f ) const;	// return the number of actors on the given team visible to us closer than rangeLimit

	virtual CBaseEntity *GetClosestRecognized( const INextBotEntityFilter &filter ) const;	// return the closest recognized entity that passes the given filter

	virtual float GetMaxVisionRange( void ) const;				// return maximum distance vision can reach
	virtual float GetMinRecognizeTime( void ) const;			// return VISUAL reaction time

	/**
	 * IsAbleToSee() returns true if the viewer can ACTUALLY SEE the subject or position,
	 * taking into account blindness, smoke effects, invisibility, etc.
	 * If 'visibleSpot' is non-NULL, the highest priority spot on the subject that is visible is returned.
	 */ 
	enum FieldOfViewCheckType { USE_FOV, DISREGARD_FOV };
	virtual bool IsAbleToSee( CBaseEntity *subject, FieldOfViewCheckType checkFOV, Vector *visibleSpot = NULL ) const;
	virtual bool IsAbleToSee( const Vector &pos, FieldOfViewCheckType checkFOV ) const;

	virtual bool IsNoticed( CBaseEntity *subject ) const;		// return true if we 'notice' the subject, even if we have clear LOS
	virtual bool IsIgnored( CBaseEntity *subject ) const;		// return true to completely ignore this entity

	/**
	 * Check if 'subject' is within the viewer's field of view
	 */
	virtual bool IsInFieldOfView( const Vector &pos ) const;
	virtual bool IsInFieldOfView( CBaseEntity *subject ) const;
	virtual float GetDefaultFieldOfView( void ) const;			// return default FOV in degrees
	virtual float GetFieldOfView( void ) const;					// return FOV in degrees
	virtual void SetFieldOfView( float horizAngle );			// angle given in degrees

	virtual bool IsLineOfSightClear( const Vector &pos ) const;	// return true if the ray to the given point is unobstructed

	/**
	 * Returns true if the ray between the position and the subject is unobstructed.
	 * A visible spot on the subject is returned in 'visibleSpot'.
	 */
	virtual bool IsLineOfSightClearToEntity( CBaseEntity *subject, Vector *visibleSpot = NULL ) const;

	/// @todo: Implement LookAt system
	virtual bool IsLookingAt( const Vector &pos, float cosTolerance = 0.95f ) const;					// are we looking at the given position
	virtual bool IsLookingAt( const CBaseCombatCharacter *actor, float cosTolerance = 0.95f ) const;	// are we looking at the given actor

private:
	IBody *m_body;
	
	CountdownTimer m_scanTimer;			// for throttling update rate
	
	float m_FOV;						// current FOV in degrees
	float m_cosHalfFOV;					// the cosine of FOV/2
	
	struct RecognizeInfo
	{
		EHANDLE m_who;					// who we recognize
		Vector m_pos;					// where they were when we saw them
		float m_recognizeTime;			// earliest time we can become aware of them
	};
	CUtlVector< RecognizeInfo > m_recognizedSet;		// the set of enemies/friends we are visually aware of
	void UpdateRecognizedSet( void );

	EHANDLE m_threat;
	
	float m_lastUpdateTimestamp;
	IntervalTimer m_notVisibleTimer[ MAX_TEAMS ];		// for tracking interval since last saw a member of the given team
};


inline float IVision::GetDefaultFieldOfView( void ) const
{
	return 90.0f;
}

inline float IVision::GetFieldOfView( void ) const
{
	return m_FOV;
}


inline float IVision::GetTimeSinceVisible( int team ) const
{
	if ( team == TEAM_ANY )
	{
		// return minimum time	
		float time = 9999999999.9f;
		for( int i=0; i<MAX_TEAMS; ++i )
		{
			if ( m_notVisibleTimer[i].HasStarted() )
			{
				if ( time > m_notVisibleTimer[i].GetElapsedTime() )
				{
					team = m_notVisibleTimer[i].GetElapsedTime();
				}
			}
		}
		return time;
	}
	
	if ( team >= 0 && team < MAX_TEAMS )
	{
		return m_notVisibleTimer[ team ].GetElapsedTime();
	}
	
	return 0.0f;
}


template < typename Functor > 
bool IVision::ForEachRecognized( Functor &func )
{
	for( int i=0; i<m_recognizedSet.Count(); ++i )
	{
		if ( m_recognizedSet[i].m_recognizeTime <= gpGlobals->curtime )
		{
			if ( m_recognizedSet[i].m_who.Get() != NULL )
			{
				if ( func( m_recognizedSet[i].m_who, m_recognizedSet[i].m_pos, m_recognizedSet[i].m_recognizeTime ) == false )
				{
					return false;
				}
			}
		}
	}
	
	return true;
}

inline bool IVision::IsNoticed( CBaseEntity *subject ) const
{
	return true;
}

inline bool IVision::IsIgnored( CBaseEntity *subject ) const
{
	return false;
}

inline float IVision::GetMaxVisionRange( void ) const
{
	return 0.0f;
}

inline float IVision::GetMinRecognizeTime( void ) const
{
	return 0.0f;
}


#endif // _NEXT_BOT_VISION_INTERFACE_H_
