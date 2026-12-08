// Director.cpp
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "shared_util.h"
#include "director_music.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar MusicBankMinDuration( "music_bank_min_duration", "900" );
ConVar MusicBankMaxDuration( "music_bank_max_duration", "900" );

//--------------------------------------------------------------------------------------------------------
/**
* Knuth-shuffle the order of the music banks
*/
static void ShuffleMusic( CUtlVector< char * > *banks )
{
	int count = banks->Count();
	for( int i=0; i<count-1; ++i )
	{
		int r = RandomInt( i, count-1 );
		char *tmp = (*banks)[i];
		(*banks)[i] = (*banks)[r];
		(*banks)[r] = tmp;
	}
}


//--------------------------------------------------------------------------------------------------------
/**
* Knuth-shuffle the order of the music banks, keeping the last one last to prevent duplicates
*/
static void ShuffleMusicNoDuplicates( CUtlVector< char * > *banks )
{
	if ( banks->Count() < 2 )
		return;

	int count = banks->Count();
	for( int i=0; i<count-2; ++i )
	{
		int r = RandomInt( i, count-1 );
		char * tmp = (*banks)[i];
		(*banks)[i] = (*banks)[r];
		(*banks)[r] = tmp;
	}
}


//--------------------------------------------------------------------------------------------------------
static void CollectMusicBanks( const char *prefix, KeyValues *musicScript, CUtlVector< char * > *banks )
{
	for ( int i=0; i<banks->Count(); ++i )
	{
		delete[] (*banks)[i];
	}
	banks->RemoveAll();

	while ( musicScript )
	{
		if ( musicScript->GetFirstSubKey() )
		{
			const char *eventName = musicScript->GetName();
			if ( !V_strnicmp( eventName, prefix, V_strlen( prefix ) ) )
			{
				string_t musicName = AllocPooledString( eventName );
				banks->AddToTail( CloneString( eventName ) );
			}
			musicScript = musicScript->GetNextKey();
		}
	}

	ShuffleMusic( banks );

	const int BanksPerMission = 4;
	while ( banks->Count() > BanksPerMission )
	{
		delete[] (*banks)[0];
		banks->FastRemove( 0 );	// just remove from the head - it's already sorted, so we're effectively removing random elements
	}
}

//--------------------------------------------------------------------------------------------------------
CDirectorMusicBanks::CDirectorMusicBanks()
{
	m_savedMusicBankTime = 0.0f;
}

void CDirectorMusicBanks::OnBeginTransition( bool continuing )
{
	if ( continuing )
	{
		// Save off timers etc to restore when the survivors leave the checkpoint
		m_savedMusicBankTime = m_musicBankTimer.GetRemainingTime();
	}
}


void CDirectorMusicBanks::UpdateMusic( void )
{
	if ( m_musicBankTimer.IsElapsed() )
	{
		m_musicBankTimer.Start( RandomFloat( MusicBankMinDuration.GetFloat(), MusicBankMaxDuration.GetFloat() ) );

		++m_activeDisturbingAtmosphere;
		if ( m_activeDisturbingAtmosphere >= m_disturbingAtmosphereBanks.Count() )
		{
			ShuffleMusicNoDuplicates( &m_disturbingAtmosphereBanks );
			m_activeDisturbingAtmosphere = 0;
		}

		++m_activeMomentOfSilence;
		if ( m_activeMomentOfSilence >= m_momentOfSilenceBanks.Count() )
		{
			ShuffleMusicNoDuplicates( &m_momentOfSilenceBanks );
			m_activeMomentOfSilence = 0;
		}

		++m_activeReveal;
		if ( m_activeReveal >= m_revealBanks.Count() )
		{
			ShuffleMusicNoDuplicates( &m_revealBanks );
			m_activeReveal = 0;
		}
	}
}


void CDirectorMusicBanks::OnRoundStart( void )
{
	if ( !GetOuter()->IsCheckpointStart() )
	{
		MEM_ALLOC_CREDIT();
		KeyValues *musicScript = new KeyValues( "game_sounds_music.txt" );
		if ( musicScript->LoadFromFile( filesystem, "scripts/game_sounds_music.txt" ) )
		{
			CUtlVector< string_t > banks;
			CollectMusicBanks( "Event.DisturbingAtmosphere", musicScript, &m_disturbingAtmosphereBanks );
			CollectMusicBanks( "Event.MomentOfSilence", musicScript, &m_momentOfSilenceBanks );
			CollectMusicBanks( "Event.Reveal", musicScript, &m_revealBanks );

			m_activeDisturbingAtmosphere = 0;
			m_activeMomentOfSilence = 0;
			m_activeReveal = 0;
		}

		musicScript->deleteThis();

		m_musicBankTimer.Start( RandomFloat( MusicBankMinDuration.GetFloat(), MusicBankMaxDuration.GetFloat() ) );
	}
	else
	{
		m_musicBankTimer.Start( m_savedMusicBankTime );
	}
}

void CDirectorMusicBanks::OnServerShutdown( void )
{
	m_savedMusicBankTime = 0.0f;
}

