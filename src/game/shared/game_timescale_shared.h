//============ Copyright (c) Valve Corporation, All rights reserved. ============
#ifndef GAME_TIMESCALE_SHARED_H
#define GAME_TIMESCALE_SHARED_H
#ifdef _WIN32
#pragma once
#endif

#include "igamesystem.h"


#define GAME_TIMESCALE_DEFAULT_ACCELERATION 0.05f
#define GAME_TIMESCALE_DEFAULT_MIN_BLEND_RATE 0.1f
#define GAME_TIMESCALE_DEFAULT_BLEND_DELTA_MULTIPLIER 3.0f
// So if the desired is 0.6 and the current is 1.0 it will get there in ~ 1.0 /(0.4 * MULT) seconds


//=============================================================================
//
// Smoothly blends the timescale through an engine interface
//
class CGameTimescale : public CAutoGameSystemPerFrame
{
public:

	// Creation/Destruction.
	CGameTimescale();
	~CGameTimescale();


	// Initialization/Shutdown.
	virtual bool Init();	
	virtual void Shutdown();

#ifdef CLIENT_DLL
	virtual void Update( float frametime );
#else
	virtual void FrameUpdatePostEntityThink();
#endif

	// Level init, shutdown
	virtual void LevelInitPostEntity();
	virtual void LevelShutdownPostEntity();


	float GetCurrentTimescale( void ) const { return m_flCurrentTimescale; }
	float GetDesiredTimescale( void ) const { return m_flDesiredTimescale; }

	// Set the timescale to an exact value without doing a ramp in/out blend
	void SetCurrentTimescale( float flTimescale );

	// Sets the desired timescale and will automatically ramp in/out (default values should serve most purposes) to it according to these knobs...
	// flAcceleration: How quickly the change per second goes up to the max
	// flMinBlendRate: Minimum change per second when blending from the current timescale to the desired
	// flBlendDeltaMultiplier: The per frame delta between desired and current is multiplied by this to get the maximum change per second
	// So if the desired is 0.6 and the current is 1.0 it will get there in ~ 1.0 /(0.4 * MULT) seconds
	void SetDesiredTimescale( float flTimescale, 
							  float flAcceleration = GAME_TIMESCALE_DEFAULT_ACCELERATION, 
							  float flMinBlendRate = GAME_TIMESCALE_DEFAULT_MIN_BLEND_RATE, 
							  float flBlendDeltaMultiplier = GAME_TIMESCALE_DEFAULT_BLEND_DELTA_MULTIPLIER );

private:

	void UpdateTimescale( void );
	void ResetTimescale( void );

private:

	float m_flDesiredTimescale;
	float m_flCurrentTimescale;

	float m_flBlendRate;
	float m_flAcceleration;
	float m_flMinBlendRate;
	float m_flBlendDeltaMultiplier;

	float m_flLastUpdateRealtime;
};

CGameTimescale *GameTimescale();

#endif // GAME_TIMESCALE_SHARED_H