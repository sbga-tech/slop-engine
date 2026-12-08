//===== Copyright © 1996-2008, Valve Corporation, All rights reserved. ======//
//
//			ambient_music: a music emitter used for L4D2 music gamesounds.
//
//
//===========================================================================//

#include "cbase.h"
#include "ambientmusic.h"
#include "terror/terrorplayer.h"


LINK_ENTITY_TO_CLASS( ambient_music, CAmbientMusic );


BEGIN_DATADESC( CAmbientMusic )
DEFINE_KEYFIELD( m_iszSound, FIELD_SOUNDNAME, "message" ),
// Inputs
DEFINE_INPUTFUNC(FIELD_VOID, "PlaySound", InputPlaySound ),
DEFINE_INPUTFUNC(FIELD_VOID, "StopSound", InputStopSound ),
END_DATADESC()


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
class PlayMusic
{
public:

	PlayMusic( const char *szMusicName, bool bStop, int iIndex )
	{
		m_szMusicName = szMusicName;
		m_bStop = bStop;
		m_iIndex = iIndex;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive())
		{
			if(!m_bStop)
			{
				player->GetMusic()->PlayMusic( m_szMusicName, m_iIndex, -1.0, false, true);
			}
			else
			{
				player->GetMusic()->StopMusic( m_szMusicName );
			}
		}
		return true;
	}

	const char *m_szMusicName;
	bool m_bStop;
	int m_iIndex;
};

void PlayMusicToPlayers( const char *szMusicName, bool stop, int iIndex )
{
//	DevMsg("PLAY: %s : %i\n", szMusicName, iIndex);
	PlayMusic music( szMusicName, stop, iIndex );
	ForEachTerrorPlayer( music );
}
void CMD_PlayMusic( const CCommand &args )
{
	if ( args.ArgC() < 2 )
	{
		Msg("USAGE: sv_play_music <name of gamesound music>\n");
		return;
	}

	PlayMusicToPlayers(args[1], false, 0);
}
ConCommand sv_play_music( "sv_play_music", CMD_PlayMusic, "Play some music through the music engine", FCVAR_CHEAT );

void CMD_StopMusic( const CCommand &args )
{
	if ( args.ArgC() < 2 )
	{
		Msg("USAGE: sv_stop_music <name of gamesound music>\n");
		return;
	}

	PlayMusicToPlayers(args[1], true, 0);
}
ConCommand sv_stop_music( "sv_stop_music", CMD_StopMusic, "Stop some music through the music engine", FCVAR_CHEAT );


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Spawn
//-----------------------------------------------------------------------------
void CAmbientMusic::Spawn( void )
{
	BaseClass::Spawn();

	SetSolid( SOLID_NONE );
	SetMoveType( MOVETYPE_NONE );

	Precache( );
}

void CAmbientMusic::Precache( void )
{
}

//------------------------------------------------------------------------------
// Purpose:
//------------------------------------------------------------------------------
void CAmbientMusic::Activate( void )
{
	BaseClass::Activate();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CAmbientMusic::UpdateOnRemove( void )
{
	BaseClass::UpdateOnRemove();
}

//-----------------------------------------------------------------------------
// Purpose: Input handler that begins playing the sound.
//-----------------------------------------------------------------------------
void CAmbientMusic::InputPlaySound( inputdata_t &inputdata )
{
	int index = entindex();
	DevMsg("InputPlaySound: %s : %i\n", STRING(m_iszSound), index);
	PlayMusicToPlayers( STRING(m_iszSound), false, index );
}


//-----------------------------------------------------------------------------
// Purpose: Input handler that stops playing the sound.
//-----------------------------------------------------------------------------
void CAmbientMusic::InputStopSound( inputdata_t &inputdata )
{
	int index = entindex();
	PlayMusicToPlayers( STRING(m_iszSound), true, index );
}

