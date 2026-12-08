#include "cbase.h"
// memdbgon must be the last include file in a .cpp file!!!

#ifndef PLAYERCOLLECTOR_H
#include "playercollector.h"
#endif

#include "tier0/memdbgon.h"

bool PlayerCollector::operator() ( CBasePlayer *basePlayer )
{
	CTerrorPlayer *player = ToTerrorPlayer( basePlayer );

	if ( m_team == TEAM_ANY || player->GetTeamNumber() == m_team )
	{
		if ( m_team == TEAM_ZOMBIE && m_onlyZombieClass != NUM_ZOMBIE_CLASSES )
		{
			if ( player->GetClass() != m_onlyZombieClass )
			{
				return true;
			}
		}

		if ( !player->IsBot() && (m_playerControl & HUMAN) == 0 )
		{
			return true;
		}

		if ( player->IsBot() && (m_playerControl & BOT) == 0 )
		{
			return true;
		}

		if ( !player->IsAlive() && (m_playerState & DEAD) != 0 )
		{
			m_playerVector.AddToTail( player );
		}

		if ( player->IsAlive() && !player->IsGhost() && (m_playerState & ALIVE) != 0 )
		{
			m_playerVector.AddToTail( player );
		}

		if ( player->IsAlive() && player->IsGhost() && (m_playerState & GHOST) != 0 )
		{
			m_playerVector.AddToTail( player );
		}
	}

	return true;
}
