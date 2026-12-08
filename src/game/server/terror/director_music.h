// Director.h
// Drama manager for Terror
// Author: Michael Booth, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef DIRECTOR_MUSIC_H
#define DIRECTOR_MUSIC_H

#include "director.h"


class CDirectorMusicBanks : public CDirectorComponent
{
	DECLARE_CLASS( CDirectorMusicBanks, CDirectorComponent )
public:
	CDirectorMusicBanks();
	virtual void OnBeginTransition( bool continuing );
	virtual void OnRoundStart( void );											// A new round is starting.  This can either be a mission start, or transitioning into a checkpoint
	virtual void OnServerShutdown( void );

	const char *GetDisturbingAtmosphere( void ) const;
	const char *GetMomentOfSilence( void ) const;
	const char *GetReveal( void ) const;

	void UpdateMusic( void );

private:
	// Music Banks.  Stored as char * instead of string_t to survive changelevels.
	CUtlVector< char * > m_disturbingAtmosphereBanks;
	int m_activeDisturbingAtmosphere;

	CUtlVector< char * > m_momentOfSilenceBanks;
	int m_activeMomentOfSilence;

	CUtlVector< char * > m_revealBanks;
	int m_activeReveal;

	CountdownTimer m_musicBankTimer;
	float m_savedMusicBankTime;								// for maintaining state across changelevels, if desired

};

inline const char *CDirectorMusicBanks::GetDisturbingAtmosphere( void ) const
{
	if ( m_disturbingAtmosphereBanks.Count() )
	{
		return m_disturbingAtmosphereBanks[ m_activeDisturbingAtmosphere ];
	}

	return NULL;
}

inline const char *CDirectorMusicBanks::GetMomentOfSilence( void ) const
{
	if ( m_momentOfSilenceBanks.Count() )
	{
		return m_momentOfSilenceBanks[ m_activeMomentOfSilence ];
	}

	return NULL;
}

inline const char *CDirectorMusicBanks::GetReveal( void ) const
{
	if ( m_revealBanks.Count() )
	{
		return m_revealBanks[ m_activeReveal ];
	}

	return NULL;
}

#endif // DIRECTOR_MUSIC_H
