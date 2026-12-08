// TerrorEventLog.cpp
// Author: Copyright 2007 Turtle Rock Studios, Inc.
#include "cbase.h"
#include "../eventlog.h"
#include "team.h"
#include "terrorgamerules.h"
#include "keyvalues.h"
#include "terrorplayer.h"
#include "terrorshared.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


#define LOG_DETAIL_ENEMY_ATTACKS		0x01
#define LOG_DETAIL_TEAMMATE_ATTACKS		0x02

ConVar mp_logdetail( "mp_logdetail", "0", FCVAR_NONE, "Logs attacks.  Values are: 0=off, 1=enemy, 2=teammate, 3=both)", true, 0.0f, true, 3.0f );

class CTerrorEventLog : public CEventLog
{
private:
	typedef CEventLog BaseClass;

public:
	virtual ~CTerrorEventLog() {};

public:
	bool PrintEvent( IGameEvent *event )	// override virtual function
	{
		if ( !PrintTerrorEvent( event ) ) // allow Terror to override logging
		{
			return BaseClass::PrintEvent( event );
		}
		else
		{
			return true;
		}
	}

	bool Init()
	{
		BaseClass::Init();

		// listen to Terror events
		ListenForGameEvent( "round_end" );
		ListenForGameEvent( "round_start" );
		ListenForGameEvent( "player_hurt" );
		ListenForGameEvent( "player_incapacitated" );
		ListenForGameEvent( "player_spawn" );

		return true;
	}

protected:

	virtual void FormatPlayer( CBaseEntity *ent, char *str, int len ) const
	{
		Assert( len >= PLAYER_LOGINFO_SIZE );

		int areaID = 0;
		if ( ent && ent->MyCombatCharacterPointer() )
		{
			CNavArea *area = ent->MyCombatCharacterPointer()->GetLastKnownArea();
			if ( area )
			{
				areaID = area->GetID();
			}
		}

		CTerrorPlayer *player = ToTerrorPlayer( ent );
		if ( !player )
		{
			if ( ent && ent->MyCombatCharacterPointer() )
			{
				const char *teamName = "";
				CTeam *team = ent->GetTeam();
				if ( team )
				{
					teamName = team->GetName();
				}
				// If you add to this, make sure Jerry knows so he can update the auto-bug logger.  Also, keep the number of <>
				// fields the same, and in the same order between this and the player one
				V_snprintf( str, len, "\"%s<%i><%s><%s><%s><%s><%d><setpos_exact %2.2f %2.2f %2.2f; setang %2.2f %2.2f %2.2f><Area %d>\"",
					ent->GetClassname(),
					ent->entindex(),
					"", // no network ID string
					teamName,
					ent->GetClassname(),
					ent->IsAlive() ? "ALIVE" : "DEAD",
					ent->GetHealth(),
					ent->GetAbsOrigin().x, ent->GetAbsOrigin().y, ent->GetAbsOrigin().z,
					ent->EyeAngles().x, ent->EyeAngles().y, ent->EyeAngles().z,
					areaID );
			}
			else if ( ent )
			{
				const char *teamName = "";
				CTeam *team = ent->GetTeam();
				if ( team )
				{
					teamName = team->GetName();
				}
				// If you add to this, make sure Jerry knows so he can update the auto-bug logger.  Also, keep the number of <>
				// fields the same, and in the same order between this and the player one
				V_snprintf( str, len, "\"%s<%i><%s><%s><%s><%s><%d><setpos_exact %2.2f %2.2f %2.2f; setang %2.2f %2.2f %2.2f><Area 0>\"",
					ent->GetClassname(),
					ent->entindex(),
					"", // no network ID string
					teamName,
					ent->GetClassname(),
					ent->IsAlive() ? "ALIVE" : "DEAD",
					ent->GetHealth(),
					ent->GetAbsOrigin().x, ent->GetAbsOrigin().y, ent->GetAbsOrigin().z,
					ent->EyeAngles().x, ent->EyeAngles().y, ent->EyeAngles().z );
			}
			else
			{
				return BaseClass::FormatPlayer( ent, str, len );
			}

			return;
		}

		if ( !str || len <= 0 )
		{
			return;
		}

		const char *playerName = "Unknown";
		int userID = 0;
		const char *networkIDString = "";
		const char *teamName = "";
		const char *status = "DEAD";
		const char *character = "";
		Vector eyePos( vec3_origin );
		QAngle eyeAngles( vec3_angle );
		int health = 0;
		int healthBuffer = 0;
		const char *setposCommand = "setpos";

		playerName = player->GetPlayerName();
		userID = player->GetUserID();
		networkIDString = player->GetNetworkIDString();
		CTeam *team = player->GetTeam();
		if ( team )
		{
			teamName = team->GetName();
		}

		switch ( player->GetTeamNumber() )
		{
		case TEAM_SURVIVOR:
		case TEAM_L4D1_SURVIVOR:
			character = SurvivorCharacterName( player->GetCharacter() );
			break;
		case TEAM_ZOMBIE:
			character = player->GetClassString();
			break;
		}

		if ( player->IsAlive() )
		{
			if ( player->IsGhost() )
			{
				status = "GHOST";
			}
			else if ( player->IsHangingFromLedge() )
			{
				status = "HANGING";
			}
			else if ( player->IsIncapacitated() )
			{
				status = "INCAP";
			}
			else if ( player->IsGoingToDie() )
			{
				status = "LIMPING";
			}
			else if ( player->IsOnFumes() )
			{
				status = "FUMES";
			}
			else if ( player->IsOnFire() )
			{
				status = "BURNING";
			}
			else
			{
				status = "ALIVE";
			}

			eyePos = player->EyePosition();
			eyeAngles = player->EyeAngles();
			setposCommand = "setpos_exact";
		}
		else
		{
			eyePos = player->GetAbsOrigin();
			eyeAngles = player->EyeAngles();
		}


		health = player->GetHealth();
		healthBuffer = player->GetHealthBuffer();

		// If you add to this, make sure Jerry knows so he can update the auto-bug logger.  Also, keep the number of <>
		// fields the same, and in the same order between this and the non-player one
		V_snprintf( str, len, "\"%s<%i><%s><%s><%s><%s><%d+%d><%s %2.2f %2.2f %2.2f; setang %2.2f %2.2f %2.2f><Area %d>\"",
			playerName, userID, networkIDString, teamName, character, status, health, healthBuffer,
			setposCommand,
			eyePos.x, eyePos.y, eyePos.z,
			eyeAngles.x, eyeAngles.y, eyeAngles.z,
			areaID );
	}

	bool PrintTerrorEvent( IGameEvent *event )	// print Mod specific logs
	{
		const char *eventName = event->GetName();

		// messages that don't have a user associated to them
		if ( !Q_strncmp( eventName, "round_end", Q_strlen("round_end") ) )
		{
			const int winner = event->GetInt( "winner" );
			const int reason = event->GetInt( "reason" );
			const char *msg = event->GetString( "message" );
			if ( *msg == '#' )
			{
				msg++; // remove the '#' char
			}

			switch( reason )
			{
			case Game_Commencing:
				UTIL_LogPrintf( "World triggered \"Game_Commencing\"\n" );
				return true;
				break;
			}

			CTeam *infected = GetGlobalTeam( TEAM_ZOMBIE );
			CTeam *survivors = GetGlobalTeam( TEAM_SURVIVOR );
			Assert( infected && survivors );

			switch ( winner )
			{
			case WINNER_CT:
				UTIL_LogPrintf( "Team \"%s\" triggered \"%s\" (Infected \"%i\") (Survivor \"%i\")\n", infected->GetName(), msg, infected->GetScore(), survivors->GetScore() );
				break;
			case WINNER_TER:
				UTIL_LogPrintf( "Team \"%s\" triggered \"%s\" (Infected \"%i\") (Survivor \"%i\")\n", survivors->GetName(), msg, infected->GetScore(), survivors->GetScore() );
				break;
			case WINNER_DRAW:
			default:
				UTIL_LogPrintf( "World triggered \"%s\" (Infected \"%i\") (Survivor \"%i\")\n", msg, infected->GetScore(), survivors->GetScore() );
				break;
			}	

			UTIL_LogPrintf( "Team \"Infected\" scored \"%i\" with \"%i\" players\n", infected->GetScore(), infected->GetNumPlayers() );
			UTIL_LogPrintf( "Team \"Survivor\" scored \"%i\" with \"%i\" players\n", survivors->GetScore(), survivors->GetNumPlayers() );
			
			UTIL_LogPrintf("World triggered \"Round_End\"\n");
			return true;
		}
		else if ( !Q_strncmp( eventName, "server_", strlen("server_")) )
		{
			return false; // ignore server_ messages
		}
		
		if ( FStrEq( eventName, "player_hurt" ) )
		{
			const int userid = event->GetInt( "userid" );
			CBasePlayer *pPlayer = UTIL_PlayerByUserId( userid );
			if ( !pPlayer )
			{
				return false;
			}
			const char *weapon = event->GetString( "weapon" );
			CBaseEntity *pAttacker = NULL;
			if( event->GetInt("attacker" ) != 0 )
				pAttacker = UTIL_PlayerByUserId( event->GetInt("attacker" ) );
			else
				pAttacker = UTIL_EntityByIndex( event->GetInt("attackerentid" ) );
			if ( !pAttacker )
			{
				return false;
			}

			bool isTeamAttack = ( (pPlayer->GetTeamNumber() == pAttacker->GetTeamNumber() ) && (pPlayer != pAttacker) );
			int detail = mp_logdetail.GetInt();
			if ( ( isTeamAttack && ( detail & LOG_DETAIL_TEAMMATE_ATTACKS ) ) ||
				( !isTeamAttack && ( detail & LOG_DETAIL_ENEMY_ATTACKS ) ) )
			{
				int hitgroup = event->GetInt( "hitgroup" );
				const char *hitgroupStr = "GENERIC";
				switch ( hitgroup )
				{
				case HITGROUP_GENERIC:
					hitgroupStr = "generic";
					break;
				case HITGROUP_HEAD:
					hitgroupStr = "head";
					break;
				case HITGROUP_CHEST:
					hitgroupStr = "chest";
					break;
				case HITGROUP_STOMACH:
					hitgroupStr = "stomach";
					break;
				case HITGROUP_LEFTARM:
					hitgroupStr = "left arm";
					break;
				case HITGROUP_RIGHTARM:
					hitgroupStr = "right arm";
					break;
				case HITGROUP_LEFTLEG:
					hitgroupStr = "left leg";
					break;
				case HITGROUP_RIGHTLEG:
					hitgroupStr = "right leg";
					break;
				}

				char attackerDetails[PLAYER_LOGINFO_SIZE];
				char victimDetails[PLAYER_LOGINFO_SIZE];
				FormatPlayer( pAttacker, attackerDetails, sizeof( attackerDetails ) );
				FormatPlayer( pPlayer, victimDetails, sizeof( victimDetails ) );
				UTIL_LogPrintf( "(DAMAGE)%s attacked %s with \"%s\" (damage \"%d\") (damage_armor \"%d\") (health \"%d\") (armor \"%d\") (hitgroup \"%s\")\n",  
					attackerDetails,
					victimDetails,
					weapon,
					event->GetInt( "dmg_health" ),
					event->GetInt( "dmg_armor" ),
					event->GetInt( "health" ),
					event->GetInt( "armor" ),
					hitgroupStr );
			}
			return true;
		}
		else if ( FStrEq( eventName, "player_incapacitated" ) )
		{
			const char *victimName;
			const char *victimIDString;
			const char *victimTeamName;
			int victimid = event->GetInt( "userid" );
			CBaseEntity *victim = NULL;
			if( victimid )
			{
				// Player incapped
				CBasePlayer *pPlayer = UTIL_PlayerByUserId( victimid );
				victim = pPlayer;
				if ( !pPlayer )
				{
					return false;
				}
				victimName = pPlayer->GetPlayerName();
				victimIDString = pPlayer->GetNetworkIDString();
				victimTeamName = pPlayer->GetTeam()->GetName();
			}
			else
			{
				return false;
			}

			const char *weapon = event->GetString( "weapon" );
			CBaseEntity *pAttacker = NULL;
			if( event->GetInt("attacker" ) )
				pAttacker = UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
			else
				pAttacker = UTIL_EntityByIndex( event->GetInt( "attackerentid" ) );

			char attackerDetails[PLAYER_LOGINFO_SIZE];
			char victimDetails[PLAYER_LOGINFO_SIZE];
			FormatPlayer( pAttacker, attackerDetails, sizeof( attackerDetails ) );
			FormatPlayer( victim, victimDetails, sizeof( victimDetails ) );

			if ( victim == pAttacker )  
			{  
				UTIL_LogPrintf( "(INCAP)%s incapped self with \"%s\"\n",  
					victimDetails,
					weapon
					);
			}
			else if ( pAttacker )
			{
				UTIL_LogPrintf( "(INCAP)%s was incapped by %s with \"%s\"\n",  
					victimDetails,
					attackerDetails,
					weapon
					);								
			}
			else if ( victim )
			{
				UTIL_LogPrintf( "(INCAP)%s was incapped from unknown attacker (probably World)\n",  
					victimDetails
					);								
			}
		}
		else if ( !Q_strncmp( eventName, "player_death", Q_strlen("player_death") ) )
		{
			const char *victimName;
			const char *victimIDString;
			const char *victimTeamName;
			int victimid = event->GetInt( "userid" );
			CBaseEntity *victim = NULL;
			if( victimid )
			{
				// Player dying
				CBasePlayer *pPlayer = UTIL_PlayerByUserId( victimid );
				victim = pPlayer;
				if ( !pPlayer )
				{
					return false;
				}
				victimName = pPlayer->GetPlayerName();
				victimIDString = pPlayer->GetNetworkIDString();
				victimTeamName = pPlayer->GetTeam()->GetName();
			}
			else if( event->GetInt( "entityid" ) )
			{
				// Bot dying
				victimid = event->GetInt( "entityid" );
				victim = UTIL_EntityByIndex( victimid );

				if ( !victim )
				{
					return false;
				}
				victimName = event->GetString( "victimname" );
				victimIDString = "";
				victimTeamName = victim->GetTeam()->GetName();
			}
			else
			{
				return false;
			}

			const char *weapon = event->GetString( "weapon" );
			const bool headShot = (event->GetInt( "headshot" ) == 1);
			CBaseEntity *pAttacker = NULL;
			if( event->GetInt( "attacker" ) != 0 )
				pAttacker = UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
			else
				pAttacker = UTIL_EntityByIndex( event->GetInt( "attackerentid" ) );

			char attackerDetails[PLAYER_LOGINFO_SIZE];
			char victimDetails[PLAYER_LOGINFO_SIZE];
			FormatPlayer( pAttacker, attackerDetails, sizeof( attackerDetails ) );
			FormatPlayer( victim, victimDetails, sizeof( victimDetails ) );

			if ( victim == pAttacker )  
			{  
				UTIL_LogPrintf( "(DEATH)%s committed suicide with \"%s\"\n",  
								victimDetails,
								weapon
								);
			}
			else if ( pAttacker )
			{
				UTIL_LogPrintf( "(DEATH)%s killed %s with \"%s\"%s\n",  
								attackerDetails,
								victimDetails,
								weapon,
								headShot ? " (headshot)":""
								);								
			}
			else if ( victim )
			{
				UTIL_LogPrintf( "(DEATH)%s died from unknown attacker (probably World)\n",  
								victimDetails
								);								
			}

			return true;
		}
		else if ( FStrEq( eventName, "player_spawn" ) )
		{
			int userID = event->GetInt( "userid" );
			CBasePlayer *player = UTIL_PlayerByUserId( userID );
			if ( !player )
				return false;

			char playerDetails[PLAYER_LOGINFO_SIZE];
			FormatPlayer( player, playerDetails, sizeof( playerDetails ) );

			UTIL_LogPrintf( "%s spawned\n", playerDetails );
			return true;
		}
		else if ( !Q_strncmp( eventName, "round_start", Q_strlen("round_start") ) )
		{
			UTIL_LogPrintf("World triggered \"Round_Start\"\n");
			return true;
		}

		return false;
	}

};

CTerrorEventLog g_TerrorEventLog;

//-----------------------------------------------------------------------------
// Singleton access
//-----------------------------------------------------------------------------
IGameSystem* GameLogSystem()
{
	return &g_TerrorEventLog;
}

CEventLog *TheLog( void )
{
	return &g_TerrorEventLog;
}

