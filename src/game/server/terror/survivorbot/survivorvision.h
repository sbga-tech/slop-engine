// SurvivorVision.h
// Survivor Bot vision implementation
// Author: Michael Booth, November 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_BOT_VISION_H_
#define _SURVIVOR_BOT_VISION_H_

#include "nextbotvisioninterface.h"

//----------------------------------------------------------------------------------------------------------------
/**
 * The interface for HOW the bot sees (near sighted? night vision? etc)
 */
class SurvivorVision : public IVision
{
public:
	SurvivorVision( INextBot *bot );
	virtual ~SurvivorVision() { }

	virtual void Reset( void );								///< reset to initial state

	virtual float GetMaxVisionRange( void ) const;			///< return maximum distance vision can reach
	virtual float GetMinRecognizeTime( void ) const;			///< return VISUAL reaction time

	virtual bool IsNoticed( CBaseEntity *subject ) const;	///< return true if we 'notice' the subject, even if we have clear LOS
	virtual bool IsIgnored( CBaseEntity *subject ) const;	///< return true to ignore this entity

	virtual float GetDefaultFieldOfView( void ) const;
	virtual float GetFieldOfView( void ) const;
	virtual void SetFieldOfView( float horizAngle );

private:
	float m_FOV;
	float m_cosHalfFOV;					// the cosine of FOV/2
	float m_reactionTime;
};


inline float SurvivorVision::GetDefaultFieldOfView( void ) const
{
	return 90.0f;
}


inline float SurvivorVision::GetFieldOfView( void ) const
{
	return m_FOV;
}


inline void SurvivorVision::SetFieldOfView( float horizAngle )
{
	m_FOV = horizAngle;
	m_cosHalfFOV = cos( m_FOV/2.0f );
}


inline float SurvivorVision::GetMinRecognizeTime( void ) const
{
	return m_reactionTime;
}


#endif // _SURVIVOR_BOT_VISION_H_
