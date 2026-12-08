// Intensity.cpp
// Emotional intensity tracker
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "director.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


ConVar IntensityFactor( "intensity_factor", "0.25", FCVAR_CHEAT, "How quickly intensity increases" );
ConVar IntensityDecay( "intensity_decay_time", "30", FCVAR_CHEAT, "Seconds to decay full intensity to zero" );
ConVar IntensityAveragingDamp( "intensity_averaged_following_decay", "20", FCVAR_CHEAT, "Seconds for the 'time averaged intensity' to meet the baseline intensity" );
ConVar IntensityLock( "intensity_lock", "-1", FCVAR_CHEAT, "Lock players' intensities at this value" );


//-------------------------------------------------------------------------------------------------
Intensity::Intensity( void )
{
	Reset();
}


//-------------------------------------------------------------------------------------------------
Intensity::~Intensity()
{
}


//-------------------------------------------------------------------------------------------------
void Intensity::Reset( void )
{
	m_intensity = 0.0f;
	m_timeAveragedIntensity = 0.0f;
	m_timer.Start();
}


//-------------------------------------------------------------------------------------------------
/**
 * Per tick processing
 */
void Intensity::Update( void )
{
	float deltaT = m_timer.GetElapsedTime();
	m_timer.Start();

	if (m_decayInhibitTimer.IsElapsed())
	{
		m_intensity -= deltaT / IntensityDecay.GetFloat();
		if (m_intensity < 0.0f)
		{
			m_intensity = 0.0f;
		}
	}

	float timeAvgDifference = m_intensity - m_timeAveragedIntensity;
	if (timeAvgDifference < 0.000001f)
		m_timeAveragedIntensity = m_intensity;
	else
		m_timeAveragedIntensity += ExponentialDecay( timeAvgDifference, IntensityAveragingDamp.GetFloat(), deltaT );

	if ( IntensityLock.GetFloat() >= 0.0f )
	{
		m_timeAveragedIntensity = m_intensity = IntensityLock.GetFloat();
	}
}


//-------------------------------------------------------------------------------------------------
void Intensity::Increase( IntensityType i )
{
	float value = 0.0f;
	
	switch( i )
	{
		case MILD:
			value = 0.05f;
			break;
		
		case MODERATE:
			value = 0.2f;
			break;
			
		case HIGH:
			value = 0.5f;
			break;
			
		case EXTREME:
			value = 1.0f;
			break;
		
		case MAXIMUM:
			// force intensity to max
			value = 999999.9f;
			break;
	}
	
	m_intensity += IntensityFactor.GetFloat() * value;
	if (m_intensity > 1.0f)
	{
		m_intensity = 1.0f;
	}
	
	// dont decay immediately
	const float inhibitTime = 5;
	InhibitDecay( inhibitTime );

	if ( IntensityLock.GetFloat() >= 0.0f )
	{
		m_timeAveragedIntensity = m_intensity = IntensityLock.GetFloat();
	}
}
