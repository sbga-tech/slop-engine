// ZombieBotVision.h
// Zombie Bot vision implementation
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _ZOMBIE_BOT_VISION_H_
#define _ZOMBIE_BOT_VISION_H_

#include "nextbotvisioninterface.h"

class Infected;
class IBody;

const float VISION_NEVER_SEEN = FLT_MAX;

//----------------------------------------------------------------------------------------------------------------
/**
 * Very simplified vision system for common infected
 */
class ZombieBotVision : public IVision
{
public:
	ZombieBotVision( INextBot *bot );
	virtual ~ZombieBotVision() { }

	virtual void Reset( void );								// reset to initial state
	virtual void Update( void );							// update internal state

	virtual CBaseEntity *GetPrimaryRecognizedThreat( void ) const;	// return the biggest threat we are aware of
	virtual float GetTimeSinceVisible( int team ) const;			// return time since we saw any member of the given team

	virtual CBaseEntity *GetClosestRecognized( int team = TEAM_ANY ) const;		// return the closest recognized entity
	virtual int GetRecognizedCount( int team, float rangeLimit = -1.0f ) const;	// return the number of actors on the given team visible to us closer than rangeLimit

	virtual CBaseEntity *GetClosestRecognized( const INextBotEntityFilter &filter ) const;	// return the closest recognized entity that passes the given filter

	virtual float GetMaxVisionRange( void ) const;			// return maximum distance vision can reach
	virtual float GetMinRecognizeTime( void ) const;		// return VISUAL reaction time

	virtual bool IsNoticed( CBaseEntity *subject ) const;	// return true if we 'notice' the subject, even if we have clear LOS
	virtual bool IsIgnored( CBaseEntity *subject ) const;	// return true to ignore this entity

	virtual float GetDefaultFieldOfView( void ) const;

protected:
	virtual float GetNearNoticeRange( void ) const;			// anything closer than this range is always noticed

private:
	CHandle< CBaseEntity > m_subject;						// who we see (or NULL)
	float m_subjectRangeSq;									// distance squared to subject

	CountdownTimer m_updateTimer;
	IntervalTimer m_timeSinceVisibleTimer;

	float m_neutralReactionTime;
	float m_alertReactionTime;
};


inline CBaseEntity *ZombieBotVision::GetPrimaryRecognizedThreat( void ) const
{
	return m_subject;
}

inline float ZombieBotVision::GetTimeSinceVisible( int team ) const
{
	if ( team == TEAM_ZOMBIE )
	{
		return 0.0f;
	}

	return ( m_timeSinceVisibleTimer.HasStarted() ) ? m_timeSinceVisibleTimer.GetElapsedTime() : VISION_NEVER_SEEN;
}

inline CBaseEntity *ZombieBotVision::GetClosestRecognized( int team ) const
{
	if ( team == TEAM_ZOMBIE )
	{
		return NULL;
	}

	return m_subject;
}

inline int ZombieBotVision::GetRecognizedCount( int team, float rangeLimit ) const
{
	if ( team == TEAM_ZOMBIE )
	{
		return 0;
	}

	if ( m_subject == NULL )
	{
		return 0;
	}

	if ( rangeLimit > 0.0f && m_subjectRangeSq > rangeLimit * rangeLimit )
	{
		return 0;
	}

	return 1;
}

inline CBaseEntity *ZombieBotVision::GetClosestRecognized( const INextBotEntityFilter &filter ) const
{
	return m_subject;
}

inline float ZombieBotVision::GetDefaultFieldOfView( void ) const
{
	return 180.0f;
}

#endif // _ZOMBIE_BOT_VISION_H_
