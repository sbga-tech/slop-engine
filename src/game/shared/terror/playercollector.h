#ifndef PLAYERCOLLECTOR_H
#define PLAYERCOLLECTOR_H

#ifdef GAME_DLL
#include "terrorplayer.h"
#else
#include "clientterrorplayer.h"
#endif

//----------------------------------------------------------------------------------------------
/**
 * Collect players into a CUtlVector
 */
class PlayerCollector
{
public:
	enum PlayerStateType
	{
		DEAD	= 0x1,
		ALIVE	= 0x2,
		GHOST	= 0x4,
	};

	enum PlayerControlType
	{
		HUMAN	= 0x1,
		BOT		= 0x2,
	};
	PlayerCollector( int team = TEAM_ANY, int playerState = ALIVE, ZombieClassType onlyZombieClass = NUM_ZOMBIE_CLASSES, int playerControl = HUMAN | BOT )
	{
		m_team = team;
		m_playerState = playerState;
		m_playerControl = playerControl;
		m_onlyZombieClass = onlyZombieClass;
	}

	bool operator() ( CBasePlayer *basePlayer );

	// sort the collected players by distance to the given position, closest first
	void SortByRangeTo( const Vector &pos )
	{
		// implement me
	}

	int m_team;
	int m_playerState;
	int m_playerControl;
	ZombieClassType m_onlyZombieClass;

	CUtlVector< CTerrorPlayer * > m_playerVector;
};

#endif // PLAYERCOLLECTOR_H
