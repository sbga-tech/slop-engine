// SharedMusic.cpp
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "sharedmusic.h"

#ifdef CLIENT_DLL
#include "clientterrorplayer.h"
#include "clientmusic.h"
#include "c_basetempentity.h"
#else
#include "terrorplayer.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#ifdef CLIENT_DLL
ConVar MusicDebug( "cl_music_debug", "0" );
#else
ConVar MusicDebug( "sv_music_debug", "0" );
#endif

#ifdef GAME_DLL
ConVar MusicManagerOn( "music_manager", "1", FCVAR_CHEAT, "Using the new music manager system." );
#endif

ConVar MusicIntensityOverride( "music_intensity_override", "-1", FCVAR_CHEAT | FCVAR_REPLICATED, "Overrides the player's music intensity track for testing" );
ConVar MusicIntensityThreshold( "music_intensity_threshold", "0.3", FCVAR_CHEAT | FCVAR_REPLICATED );


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::GetMusicIntensity( void ) const
{
#ifdef GAME_DLL
	float intensity = m_intensity.GetCurrent();
#else
	float intensity = GetIntensity();
#endif

	if ( !IsAlive() || GetTeamNumber() != TEAM_SURVIVOR )
	{
		intensity = 0.0f;
	}

	if ( IsHangingFromLedge() )
	{
		intensity = 1.0f;
	}

	if ( MusicIntensityOverride.GetFloat() >= 0.0f )
	{
		intensity = MusicIntensityOverride.GetFloat();
	}

	return intensity;
}


//--------------------------------------------------------------------------------------------------------
void MusicMsg( char *format, ... )
{
	if ( !MusicDebug.GetBool() )
		return;

	static char string[512];
	va_list argptr;
	va_start( argptr, format );
	_vsnprintf( string, sizeof( string ), format, argptr );
	va_end( argptr );

#ifdef GAME_DLL
	UTIL_LogPrintf( "%s", string );
#endif

#ifdef GAME_DLL
	Color musicColor( 0, 255, 192, 255 );
#else
	Color musicColor( 0, 192, 255, 255 );
#endif

	ConColorMsg( musicColor, "%f: %s", gpGlobals->curtime, string );
}


//--------------------------------------------------------------------------------------------------------
const char *FormatMusicParameters( int parameters, float priority )
{
	static char str[256];
	str[0] = 0;

#ifndef CLIENT_DLL
	V_snprintf( str, sizeof( str ), "pri: %.1f", priority );
#endif

	if ( parameters & NO_INTENSITY_TRACK )
	{
		V_strncat( str, " ", sizeof( str ) );
		V_strncat( str, "NO_INTENSITY_TRACK", sizeof( str ) );
	}

	if ( parameters & INTENSITY_CEILING )
	{
		V_strncat( str, " ", sizeof( str ) );
		V_strncat( str, "INTENSITY_CEILING", sizeof( str ) );
	}

	if ( parameters & INTENSITY_FLOOR )
	{
		V_strncat( str, " ", sizeof( str ) );
		V_strncat( str, "INTENSITY_FLOOR", sizeof( str ) );
	}

	if ( parameters & AFTER_DEATH )
	{
		V_strncat( str, " ", sizeof( str ) );
		V_strncat( str, "AFTER_DEATH", sizeof( str ) );
	}

	if ( parameters & AFTER_MISSION_END )
	{
		V_strncat( str, " ", sizeof( str ) );
		V_strncat( str, "AFTER_MISSION_END", sizeof( str ) );
	}

	return str;
}

// --------------------------------------------------------------------

// void SetCurrentCheckPointCue(const char *sound)
// {

	// if(Q_stristr(sound, "0"))
	// {
		// int checkPointMusicIndex = MissionStartMusic.GetInt();
		// sprintf(currentCheckPointCue, "Event.StartPointIntro%i", checkPointMusicIndex);
		// // sprintf(msStr2, "Event.CheckPointBaseLoop%i", checkpointMusic);

		// checkPointMusicIndex++;

		// if(checkPointMusicIndex > 1)
			// checkPointMusicIndex = 0;
	
		// MissionStartMusic.SetValue(checkPointMusicIndex);
	// }
	// else
	// {
		// int checkPointMusicIndex = CheckPointMusicIndex.GetInt();
		// sprintf(currentCheckPointCue, "Event.CheckPointIntro%i", checkPointMusicIndex);
		// // sprintf(msStr2, "Event.CheckPointBaseLoop%i", checkPointMusicIndex);

		// checkPointMusicIndex++;
		// if(checkPointMusicIndex > 1)
			// checkPointMusicIndex = 0;

		// CheckPointMusicIndex.SetValue(checkPointMusicIndex);
	// }	
// }


// //--------------------------------------------------------------------------------------------------------
