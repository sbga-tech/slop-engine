// SmokeCloud.cpp
// Copyright 2008 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "fmtstr.h"
#include "filesystem.h"
#include "terrorplayer.h"
#include "gameeventlistener.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar ZombieCoughCloudRadius( "z_cough_cloud_radius", "175", FCVAR_CHEAT, "How far from center of smoke cloud makes you cough." );
ConVar ZombieCoughCloudInitialCoughDelay( "z_cough_cloud_initial_cough_delay", "0", FCVAR_CHEAT, "You don't cough until smoke cloud exists for this long." );
ConVar ZombieCoughCloudExpire( "z_cough_cloud_expire", "14", FCVAR_CHEAT, "You don't cough after a smoke cloud has existed this long." );

//--------------------------------------------------------------------------------------------------------
class CauseNearbyCoughing
{
public:
	CauseNearbyCoughing( const Vector &pos, CTerrorPlayer *smoker )
	{
		m_pos = pos;
		m_smoker = smoker;
	}

	bool operator() ( CBasePlayer *player )
	{
		if ( player->IsAlive() && IsASurvivorTeam( player->GetTeamNumber() ) )
		{
			if ( (player->EyePosition() - m_pos).IsLengthLessThan( ZombieCoughCloudRadius.GetFloat() ) )
			{
				// in range - check line of sight
				trace_t trace;
				CTraceFilterNoNPCsOrPlayer traceFilter( NULL, COLLISION_GROUP_NONE );
				UTIL_TraceLine( player->EyePosition(), m_pos, MASK_SOLID, &traceFilter, &trace );
				if ( !trace.DidHit() )
				{
					player->Cough( m_smoker );
				}
			}
		}

		return true;
	}

	Vector m_pos;
	CTerrorPlayer *m_smoker;
};


//--------------------------------------------------------------------------------------------------------
// Simple system to track where smokers die and cause survivors inside those areas to cough periodically
// while the smoke cloud particle system is active
class CSmokeCloudSystem : public CAutoGameSystemPerFrame, CGameEventListener
{
public:

	CSmokeCloudSystem( char const *name ) : CAutoGameSystemPerFrame( name )
	{
	}

	virtual void LevelInitPreEntity( void )
	{
		ListenForGameEvent( "player_death" );
		m_thinkTimer.Start( 1.0f );
		m_smokeClouds.RemoveAll();
	}

	virtual void FrameUpdatePostEntityThink( void )
	{
		if ( !m_thinkTimer.IsElapsed() )
			return;

		m_thinkTimer.Start( 1.0f );

		for ( int i=m_smokeClouds.Count()-1; i>=0; --i )
		{
			SmokeCloudType &cloud = m_smokeClouds[i];
			if ( gpGlobals->curtime > cloud.startTime + ZombieCoughCloudExpire.GetFloat() )
			{
				m_smokeClouds.Remove( i );
				continue;
			}

			CauseNearbyCoughing cougher( cloud.pos, cloud.smoker );
			ForEachPlayer( cougher );
		}
	}

	void FireGameEvent( IGameEvent *gameEvent )
	{
		if ( FStrEq( gameEvent->GetName(), "player_death" ) )
		{
			CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByUserId( gameEvent->GetInt( "userid" ) ) );
			if ( player && player->IsA( ZOMBIE_SMOKER ) )
			{
				SmokeCloudType cloud = { player->WorldSpaceCenter(), gpGlobals->curtime, player };
				m_smokeClouds.AddToTail( cloud );
			}
		}
	}

private:
	CountdownTimer m_thinkTimer;

	struct SmokeCloudType
	{
		Vector pos;
		float startTime;
		CHandle< CTerrorPlayer > smoker;
	};
	CUtlVector< SmokeCloudType > m_smokeClouds;
};


//--------------------------------------------------------------------------------------------------------
CSmokeCloudSystem SmokeCloudSystem( "CSmokeCloudSystem" );


//--------------------------------------------------------------------------------------------------------
