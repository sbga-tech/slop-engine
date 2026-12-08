//============ Copyright (c) Valve Corporation, All rights reserved. ============
// Player performance report card

#include "cbase.h"

#include "terrorplayer.h"
#include "playerreport.h"
#include "sharedfunctorutils.h"
#include "awardpool.h"
#include "awardtemplate.h"
#include "playercollector.h"
#include "l4d_gamestats.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define MAX_STRING_SIZE 256

PlayerReporter *ThePlayerReporter = NULL;


//-------------------------------------------------------------------------------------------------
PlayerReport::PlayerReport( int userid, int reportid, int team )
{
	m_userid = userid;
	m_reportid = reportid;
	m_isAlive = false;
	m_team = team;
	m_enterStartAreaLatch = false;
	m_transitionLatch = false;

	for ( int i=0; i<NUM_ZOMBIE_CLASSES; ++i )
	{
		m_zombiesKilled[i] = 0;
		m_damageFromZombie[i] = 0;
	}
	m_survivorsKilled = 0;

	for ( int i = 0; i < AWARD_TYPE_COUNT; ++i )
	{
		m_awardsRecieved[i] = 0;
	}

	m_selfDamage = 0;
	m_damageFromFriends = 0;

	m_firstAidKitsUsedOnSelf = 0;
	m_firstAidKitsUsedOnFriends = 0;
	m_painPillsUsed = 0;
	m_adrenalinesUsed = 0;
	m_defibrillatorsUsed = 0;

	m_grenadesThrown = 0;
	m_molotovsThrown = 0;
	m_boomerBilesThrown = 0;
	m_roundsFired = 0;
	m_roundsHit = 0;
	m_roundsHitHead = 0;
	m_meleeKills = 0;

	m_revivedFriendCount = 0;
	m_incapacitatedCount = 0;
	m_deathCount = 0;

	m_teamAwardTemplatesAreFor = -1;

	// Never be without a set of templates, but could be for the wrong team right now.  Team change will fix that.
	if ( TheAwardPool && TheAwardPool->CreateTemplatesForPlayer( userid, &m_awardTemplates ) )
	{
		m_teamAwardTemplatesAreFor = m_team;
	}

	m_bHitAnyEnemy = false;
	m_bGotAnyHeadshot = false;
}


//-------------------------------------------------------------------------------------------------
PlayerReport::~PlayerReport()
{
	TheAwardPool->DeleteTemplatesForPlayer( m_userid, &m_awardTemplates );
}


//-------------------------------------------------------------------------------------------------
// Return player's accuracy (0 - 100)
//-------------------------------------------------------------------------------------------------
int PlayerReport::GetAccuracy( void ) const
{
	if ( m_roundsFired == 0 )
		return 0;

	return m_roundsHit * 100 / m_roundsFired;
}

//-------------------------------------------------------------------------------------------------
int PlayerReport::GetHeadshotAccuracy( void ) const
{
	if ( m_roundsHit == 0 )
		return 0;

	return m_roundsHitHead * 100 / m_roundsHit;
}

//-------------------------------------------------------------------------------------------------
// Return how much damage this player took
//-------------------------------------------------------------------------------------------------
int PlayerReport::GetTotalDamageTaken( void ) const
{
	Assert( m_selfDamage >= 0 );
	Assert( m_damageFromFriends >= 0 );

	int damage = m_selfDamage + m_damageFromFriends;
	for ( int i = 0; i < NUM_ZOMBIE_CLASSES; ++i )
	{
		damage += m_damageFromZombie[i];
	}
	return damage;
}

//-------------------------------------------------------------------------------------------------
// Return actual player associated with this record
//-------------------------------------------------------------------------------------------------
CTerrorPlayer *PlayerReport::GetPlayer( void ) const
{
	return ToTerrorPlayer(UTIL_PlayerByUserId( m_userid ));
}

//-------------------------------------------------------------------------------------------------
const char *PlayerReport::GetName( void ) const
{
	return GetPlayer() ? GetPlayer()->GetPlayerName() : "";
}

//-------------------------------------------------------------------------------------------------
void PlayerReport::OnScenarioStarted( void )
{	
	m_isAlive = true;
}

//-------------------------------------------------------------------------------------------------
void PlayerReport::OnScenarioFinished( void )
{
}


//-------------------------------------------------------------------------------------------------
// A checkpoint has been reached
//-------------------------------------------------------------------------------------------------
void PlayerReport::OnCheckpointReached( void )
{
	if (m_team == TEAM_SURVIVOR)
	{
		// reset for next leg of the journey
		m_isAlive = true;
	}
}


//-------------------------------------------------------------------------------------------------
void PlayerReport::OnFinaleWon( void )
{
	if (m_team == TEAM_SURVIVOR && m_isAlive)
	{	
		// treat winning a finale as a checkpoint
		OnCheckpointReached();
	}
}


//-------------------------------------------------------------------------------------------------
void PlayerReport::ApplyShotResult( CTerrorPlayer *attacker )
{
	if ( m_bHitAnyEnemy )
	{
		++m_roundsHit;
		attacker->IncrementRoundsHit( 1 );
		
		if ( m_bGotAnyHeadshot )
		{
			++m_roundsHitHead;
		}
	}

	m_bHitAnyEnemy = false;
	m_bGotAnyHeadshot = false;
}


//-------------------------------------------------------------------------------------------------
// Player who this report represents has died
//-------------------------------------------------------------------------------------------------
void PlayerReport::OnDeath( CTerrorPlayer *attacker )
{
	// mark victim as dead
	m_isAlive = false;				
	++m_deathCount;
}

//-------------------------------------------------------------------------------------------------
// Player who this report represents was raised from the dead by a defibrillator
//-------------------------------------------------------------------------------------------------
void PlayerReport::OnDefibrillated( CTerrorPlayer *player )
{
	// mark victim as alive
	m_isAlive = true;
	--m_deathCount;
}

//-------------------------------------------------------------------------------------------------
// The PlayerReporter collects data from the game and updates
// collections of PlayerReport objects.
//-------------------------------------------------------------------------------------------------
PlayerReporter::PlayerReporter( void )
{
	Reset();

	ListenForGameEvent( "player_spawn" );
	ListenForGameEvent( "player_team" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_entered_start_area" );

	ListenForGameEvent( "weapon_fire" );
	ListenForGameEvent( "infected_hurt" );

	ListenForGameEvent( "heal_success" );
	ListenForGameEvent( "revive_success" );
	ListenForGameEvent( "pills_used" );
	ListenForGameEvent( "adrenaline_used" );
	ListenForGameEvent( "award_earned" );
	ListenForGameEvent( "defibrillator_used" );

	ListenForGameEvent( "round_end" );
	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "server_shutdown" );
}


//-------------------------------------------------------------------------------------------------
PlayerReporter::~PlayerReporter()
{
	m_currentList.PurgeAndDeleteElements();
}


//-------------------------------------------------------------------------------------------------
//	Reset to initial state
//-------------------------------------------------------------------------------------------------
void PlayerReporter::Reset( void )
{
}


//-------------------------------------------------------------------------------------------------
// Invoked each frame
//-------------------------------------------------------------------------------------------------
void PlayerReporter::Update( void )
{
}


//-------------------------------------------------------------------------------------------------
// Invoked when this player is done playing on this mission
//-------------------------------------------------------------------------------------------------
void PlayerReporter::OnGameOver( CTerrorPlayer *player )
{
	if ( player->GetTeamNumber() == TEAM_ZOMBIE && !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		return;
	}

	PlayerReport *currentReport = CreateOrFindCurrentReport( player );
	m_currentList.FindAndRemove( currentReport );
	delete currentReport;
}


//-------------------------------------------------------------------------------------------------
// invoked when this player spawns for the first time in a mission
//-------------------------------------------------------------------------------------------------
void PlayerReporter::OnFirstSpawnForMission( CTerrorPlayer *player )
{
	// If he missed the edge triggered game start, he starts now
	if ( TheDirector->IsMissionPlaying() )
	{
		OnMissionStarted( player );
	}
}

//-------------------------------------------------------------------------------------------------
// invoked when a player leaves the server
//-------------------------------------------------------------------------------------------------
void PlayerReporter::OnPlayerDisconnected( CTerrorPlayer *player )
{
	// When a player disconnects, we do one last Current->Full merge, and then write his info to disk for the next time he joins
	AWARD_LOG( 1, UTIL_VarArgs("-Stats- Player %d flushing Report on disconnect.\n", player->GetUserID() ) );
	OnGameOver( player );
}


//-------------------------------------------------------------------------------------------------
// Find existing or else create new mutable report
//-------------------------------------------------------------------------------------------------
PlayerReport *PlayerReporter::CreateOrFindCurrentReport( CTerrorPlayer *player )
{
	if ( player == NULL )
		return NULL;

	if ( player->GetTeamNumber() == TEAM_ZOMBIE && !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		return NULL;
	}

	unsigned int reportid = player->GetPlayerReportID();

	FOR_EACH_LL( m_currentList, it )
	{
		PlayerReport *report = m_currentList[ it ];

		if ( report->GetReportID() == reportid )
		{
			// Make sure the userid is up to date
			report->m_userid = player->GetUserID();
			return report;
		}
	}

	// no such report, create a new one and add it to the list
	PlayerReport *report = new PlayerReport( player->GetUserID(), reportid, player->GetTeamNumber() );
	m_currentList.AddToTail( report );

	return report;
}


//-------------------------------------------------------------------------------------------------
//	Purpose:	To remove bot reports after a map transition, otherwise, a memory leak occurs
//-------------------------------------------------------------------------------------------------
void PlayerReporter::RemoveBotReports()
{
}


//-------------------------------------------------------------------------------------------------
void PlayerReporter::OnMissionAborted( CTerrorPlayer *player )
{
	if ( player->GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( !CTerrorGameRules::HasPlayerControlledZombies() )
		{
			return;
		}
	}
	OnGameOver( player );
}

//-------------------------------------------------------------------------------------------------
// invoked when the player officially starts the mission.  From Director, or spawning for the first time when the game has already started
//	Unlike Win and Loss, this applies to zombies as well as survivors.
//-------------------------------------------------------------------------------------------------
void PlayerReporter::OnMissionStarted( CTerrorPlayer *player )
{

}

//-------------------------------------------------------------------------------------------------
//	Game code calls after team changes, since templates are team specific
//-------------------------------------------------------------------------------------------------
void PlayerReporter::CreateAwardTemplatesForPlayer( CTerrorPlayer *player )
{
	if ( player->GetTeamNumber() == TEAM_ZOMBIE && !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		return;
	}

	PlayerReport *currentReport = CreateOrFindCurrentReport( player );
	if ( player->GetTeamNumber() == currentReport->m_teamAwardTemplatesAreFor )
	{
		// Make sure the userid matches as well
		if ( player->GetUserID() == currentReport->m_awardTemplates[0]->GetOwnerUserID() )
			return;// No need, already made and up to date
	}

	if ( TheAwardPool->CreateTemplatesForPlayer( player->GetUserID(), &currentReport->m_awardTemplates ) )
		currentReport->m_teamAwardTemplatesAreFor = player->GetTeamNumber();
}


//-------------------------------------------------------------------------------------------------
// Process and record game events
//-------------------------------------------------------------------------------------------------
void PlayerReporter::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	//--------------------------------------------------------------------------
	if ( FStrEq( eventName, "player_spawn" ) )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if ( !player )
			return;

		// locate player's record
		PlayerReport *report = CreateOrFindCurrentReport( player );
		if (report)
		{
			report->m_isAlive = true;
			report->m_team = player->GetTeamNumber();
			report->m_enterStartAreaLatch = true;

			if (report->m_transitionLatch)
			{
				// player spawned after map transition
				report->m_transitionLatch = false;
			}			
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "player_team" ) )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		// locate player's record
		PlayerReport *report = CreateOrFindCurrentReport( player );
		if (report)
		{
			if (report->m_team != event->GetInt( "team" ))
			{
				report->m_isAlive = false;
				report->m_team = event->GetInt( "team" );
			}
		}

	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "player_entered_start_area" ) )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		// locate player's record
		PlayerReport *report = CreateOrFindCurrentReport( player );
		if (report)
		{
			if (report->m_enterStartAreaLatch)
			{
				report->m_enterStartAreaLatch = false;

				if (player->GetTeamNumber() == TEAM_SURVIVOR)
				{
					report->OnScenarioStarted();
				}
			}
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "map_transition" ) )
	{
		// checkpoints have now been officially "reached" - map is just about to change
		FOR_EACH_LL( m_currentList, it )
		{
			PlayerReport *report = m_currentList[ it ];
			
			// mark this report as having gone through a transition - when it's player spawns, the checkpoint will be "reached"
			report->m_transitionLatch = true;	

			// A checkpoint is reached at the start of the load, not the end, so if you drop during load you are still scored.
			// And others can see your per-checkpoint stats while you load.
			report->OnCheckpointReached();
		}	
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "player_death" ) )
	{
		CBaseEntity *victim = NULL;
		if ( event->GetInt( "userid" ) )
		{
			victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		}
		else if ( event->GetInt( "entityid" ) )
		{
			victim = UTIL_EntityByIndex( event->GetInt( "entityid" ) );
		}
		else
		{
			return;
		}

		CTerrorPlayer *victimAsPlayer = victim->IsPlayer() ? (CTerrorPlayer *)victim : NULL;

		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		if (victim && attacker && ( victimAsPlayer == NULL || !victimAsPlayer->DidAbort()) )
		{
			// locate attacker's record
			PlayerReport *attackerReport = CreateOrFindCurrentReport( attacker );
			if (attackerReport)
			{			
				if (attacker != victim)
				{
					if (victim->GetTeamNumber() == TEAM_SURVIVOR)
					{
						++attackerReport->m_survivorsKilled;
					}
				}
			}
			
			// if victim was a special zombie type, award kill to everyone who participated
			if (victim->GetTeamNumber() == TEAM_ZOMBIE)
			{
				// what kind of zombie did we kill			
				ZombieClassType which = victimAsPlayer ? victimAsPlayer->GetClass() : ZOMBIE_NORMAL;

				if (which >= 0 && which < NUM_ZOMBIE_CLASSES)
				{
					// just award the attacker
					if (attackerReport)
					{
						++attackerReport->m_zombiesKilled[ which ];
						attacker->ScoreKilledZombie( which );
					}

					if ( !Q_strncmp( event->GetString( "weapon" ), "melee", 5 ) || !Q_strncmp( event->GetString( "weapon" ), "chainsaw", 8 ) )
					{
						++attackerReport->m_meleeKills;
						attacker->IncrementMeleeKills();
					}
				}
			}
		}

		// locate victim's record
		if ( victimAsPlayer )
		{
			PlayerReport *victimReport = CreateOrFindCurrentReport( victimAsPlayer );
			if (victimReport)
			{
				victimReport->OnDeath( attacker );
			}		
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "player_hurt" ) )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		float damage = event->GetInt( "dmg_health" );
		
		if ( victim )
		{
			// clamp the damage if we're doing preposterous amounts like 50,000 hp for falling off
			// a building. Clamping to the player's current GetHealth is incorrect because the damage
			// has already been applied to the health, so the health may be zero or even negative.
			damage = fpmin( damage, victim->GetMaxHealth() );
		
			// locate victims's record
			PlayerReport *victimReport = CreateOrFindCurrentReport( victim );
			PlayerReport *attackerReport = CreateOrFindCurrentReport( attacker );
			
			if (attackerReport)
			{
				// Don't count friendly fire toward accuracy!
				bool bFriendlyFire = attacker && victim->GetTeamNumber() == attacker->GetTeamNumber();

				int dmgType = event->GetInt( "type" );
				if ( dmgType & (DMG_BULLET|DMG_BUCKSHOT) && !bFriendlyFire )
				{
					attackerReport->m_bHitAnyEnemy = true;
					
					if ( event->GetInt( "hitgroup" ) == HITGROUP_HEAD )
					{
						attackerReport->m_bGotAnyHeadshot = true;
					}
				}
			}

			if (victim == attacker)
			{
				// self inflicted damage
				if (victimReport)
				{
					// friendly fire damage!
					victimReport->m_selfDamage += damage;
				}
			}
			else
			{	
				// track friendly fire damage
				if ( attacker && victim->GetTeamNumber() == attacker->GetTeamNumber() )
				{
					if (victimReport)
					{
						// friendly fire damage!
						victimReport->m_damageFromFriends += damage;
					}
				}
				
				// track what kind of zombie injured us			
				if ( attacker && victim->GetTeamNumber() == TEAM_SURVIVOR && attacker->GetTeamNumber() == TEAM_ZOMBIE )
				{
					if (victimReport)
					{
						// what kind of zombie killed us
						int which = attacker->GetClass();

						if (which >= 0 && which < NUM_ZOMBIE_CLASSES)
						{
							victimReport->m_damageFromZombie[ which ] += damage;
						}
					}
				}
				else
				{
					if ( victimReport )
					{
						// attribute this damage to the common hoard
						victimReport->m_damageFromZombie[ZOMBIE_NORMAL] += damage;
					}
				}
			}
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "infected_hurt" ) )
	{
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		if ( attacker )
		{
			PlayerReport *attackerReport = CreateOrFindCurrentReport( attacker );
			
			if ( attackerReport )
			{
				int dmgType = event->GetInt( "type" );
				if ( dmgType & (DMG_BULLET|DMG_BUCKSHOT) )
				{
					attackerReport->m_bHitAnyEnemy = true;
				
					if ( event->GetInt( "hitgroup" ) == HITGROUP_HEAD )
					{
						attackerReport->m_bGotAnyHeadshot = true;
					}
				}
			}
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "pills_used" ) )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );

		// locate player's record
		PlayerReport *report = CreateOrFindCurrentReport( player );
		if (report)
		{			
			++report->m_painPillsUsed;
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq(event->GetName(), "adrenaline_used") )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );

		PlayerReport *report = CreateOrFindCurrentReport( player );
		if ( report )
		{
			++report->m_adrenalinesUsed;
			player->IncrementAdrenalinesUsed();
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "heal_success" ) )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *subject = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );

		// locate player's record
		PlayerReport *report = CreateOrFindCurrentReport( player );
		if (report)
		{
			if (player == subject)
			{
				// healed self
				++report->m_firstAidKitsUsedOnSelf;
			}
			else
			{
				// healed friend
				++report->m_firstAidKitsUsedOnFriends;
			}
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "defibrillator_used" ) )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );

		// locate player's record
		PlayerReport *report = CreateOrFindCurrentReport( player );
		if ( report )
		{
			// This person isn't dead anymore.
			report->OnDefibrillated( player );
		}

		// Now report for the player that used the defibrillator
		player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		report = CreateOrFindCurrentReport( player );
		if ( report )
		{
			++report->m_defibrillatorsUsed;
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "revive_success" ) )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		
		// locate player's record
		PlayerReport *report = CreateOrFindCurrentReport( player );
		if (report)
		{
			++report->m_revivedFriendCount;
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "player_incapacitated" ) )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		// locate player's record
		PlayerReport *report = CreateOrFindCurrentReport( player );
		if (report)
		{
			++report->m_incapacitatedCount;
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "finale_win" ) )
	{
		// all alive survivors get the win
		for ( int i = 1; i <= MAX_PLAYERS; ++i )
		{
			CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByIndex( i );

			if (player && player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR)
			{
				// locate player's record
				PlayerReport *report = CreateOrFindCurrentReport( player );
				if (report)
				{
					report->OnFinaleWon();
				}
			}
			if ( player && player->IsAlive() && player->IsIncapacitated() )
			{
				// If the player is incapped when the survivors escape, count that as a death
				PlayerReport *report = CreateOrFindCurrentReport( player );
				if (report)
				{
					report->OnDeath( NULL );
				}
			}
		}		
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "round_end" ) )
	{
		for ( int i = 1; i <= MAX_PLAYERS; ++i )
		{
			CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByIndex( i );

			if (player)
			{
				// locate player's record
				PlayerReport *report = CreateOrFindCurrentReport( player );
				if (report)
				{
					// if the round ended because all of the survivors are dead (co-op)
					// incapacitated survivors should receive a death point
					int iReason = event->GetInt( "reason" );
					if ( (iReason == SCENARIO_SURVIVORS_DEAD) && player->IsAlive() && player->IsIncapacitated() )
					{
						report->OnDeath( NULL );
					}

					report->OnScenarioFinished();
				}
			}
		}		
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq( eventName, "weapon_fire" ) )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		// locate player's record
		PlayerReport *report = CreateOrFindCurrentReport( player );
		if (report)
		{
			// CAB: removed multiple calls to event->GetString which does a FindKey.
			const char *weaponName = event->GetString( "weapon" );
			
			if ( FStrEq( weaponName, "molotov" ) )
			{
				++report->m_molotovsThrown;
				player->IncrementMolotovsUsed();
			}
			else if ( FStrEq( weaponName, "pipe_bomb" ) )
			{
				++report->m_grenadesThrown;
				player->IncrementPipebombsUsed();
			}
			else if ( FStrEq( weaponName, "vomitjar" ) )
			{
				++report->m_boomerBilesThrown;
				player->IncrementBoomerBilesUsed();
			}
			else
			{
				// sane weapon
				++report->m_roundsFired;
				player->IncrementRoundsFired( 1 );
			}
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq(event->GetName(), "award_earned") )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		int award = event->GetInt("award");

		PlayerReport *report = CreateOrFindCurrentReport( player );
		if (report)
		{
			report->m_awardsRecieved[ award ]++;
		}
	}
	//--------------------------------------------------------------------------
	else if ( FStrEq(event->GetName(), "server_shutdown") )
	{
		if ( !engine->IsDedicatedServer() )
		{
			// A listenserver host doesn't always get his own Disconnect message.  It's a race.
			// So explicitly pack up the host on shutdown.
			CTerrorPlayer *localHost = (CTerrorPlayer *)UTIL_GetListenServerHost();
			if ( localHost )
			{
				OnPlayerDisconnected( localHost );
			}
		}

		// Cleanup after bots, they don't use the OnPlayerDisconnected() path on server shutdown
 		m_currentList.PurgeAndDeleteElements();
	}
}


//-------------------------------------------------------------------------------------------------
void PlayerReporter::ApplyShotResult( CTerrorPlayer *player )
{
	PlayerReport* report = ThePlayerReporter->CreateOrFindCurrentReport( player );
	if ( report )
	{
		report->ApplyShotResult( player );
	}
}


//-------------------------------------------------------------------------------------------------
const char *PlayerReport::PrintInjuries( const char *prefix ) const
{
	static char buffer[ MAX_STRING_SIZE ];

	Q_strncpy( buffer, UTIL_VarArgs( "%s: ", prefix ), MAX_STRING_SIZE );

	if (m_selfDamage)
	{
		Q_strncat( buffer, UTIL_VarArgs( "SELF(%d)  ", m_selfDamage ), MAX_STRING_SIZE );
	}
	if (m_damageFromFriends)
	{
		Q_strncat( buffer, UTIL_VarArgs( "FRIEND(%d)\n", m_damageFromFriends ), MAX_STRING_SIZE );
	}	
	for ( int i=0; i<NUM_ZOMBIE_CLASSES; ++i )
	{
		if (m_damageFromZombie[i])
		{
			Q_strncat( buffer, UTIL_VarArgs( "%s(%d)  ", ZombieClassName( (ZombieClassType)i ), m_damageFromZombie[i] ), MAX_STRING_SIZE );
		}
	}
	
	return buffer;
}


//-------------------------------------------------------------------------------------------------
const char *PlayerReport::PrintVictims( const char *prefix ) const
{
	static char buffer[ MAX_STRING_SIZE ];

	Q_strncpy( buffer, UTIL_VarArgs( "%s: ", prefix ), MAX_STRING_SIZE );

	for ( int i=0; i<NUM_ZOMBIE_CLASSES; ++i )
	{
		if (m_zombiesKilled[i])
		{
			Q_strncat( buffer, UTIL_VarArgs( "%s(%d)  ", ZombieClassName( (ZombieClassType)i ), m_zombiesKilled[i] ), MAX_STRING_SIZE );
		}
	}
	
	return buffer;
}


//-------------------------------------------------------------------------------------------------
const char *PlayerReport::PrintDeath( const char *prefix ) const
{
	static char buffer[ MAX_STRING_SIZE ];
	
	Q_strncpy( buffer, UTIL_VarArgs( "%s: Incapacitated %d times, Died %d times", prefix, m_incapacitatedCount, m_deathCount ), MAX_STRING_SIZE );

	return buffer;
}


//-------------------------------------------------------------------------------------------------
const char *PlayerReport::PrintMedic( const char *prefix ) const
{
	static char buffer[ MAX_STRING_SIZE ];

	Q_strncpy( buffer, UTIL_VarArgs( "%s: ", prefix ), MAX_STRING_SIZE );

	Q_strncat( buffer, UTIL_VarArgs( "Used %d pills. ", m_painPillsUsed ), MAX_STRING_SIZE );
	Q_strncat( buffer, UTIL_VarArgs( "Healed self %dx. ", m_firstAidKitsUsedOnSelf ), MAX_STRING_SIZE );
	Q_strncat( buffer, UTIL_VarArgs( "Healed friends %dx. ", m_firstAidKitsUsedOnFriends ), MAX_STRING_SIZE );

	return buffer;
}


//-------------------------------------------------------------------------------------------------
const char *PlayerReport::PrintSkill( const char *prefix ) const
{
	static char buffer[ MAX_STRING_SIZE ];

	Q_strncpy( buffer, UTIL_VarArgs( "%s: ", prefix ), MAX_STRING_SIZE );

	if (m_roundsFired)
	{
		Q_strncat( buffer, UTIL_VarArgs( "Accuracy = %d%%.  %d rounds fired (%d hits, %d headshots).", GetAccuracy(), m_roundsFired, m_roundsHit, m_roundsHitHead ), MAX_STRING_SIZE );
	}
	else
	{
		Q_strncat( buffer, "No rounds fired", MAX_STRING_SIZE );
	}

	return buffer;
}


//-------------------------------------------------------------------------------------------------
/**
 * Display this report to the given users console
 */
void PlayerReport::Print( CBasePlayer *reader, const char *title ) const
{
	UTIL_MessageText( reader, UTIL_VarArgs( "============= %s =============\n", GetName() ) );

	UTIL_MessageText( reader, PrintVictims( "Victims" ) );

	UTIL_MessageText( reader, PrintInjuries( "Injuries" ) );

	UTIL_MessageText( reader, PrintDeath( "Death" ) );

	UTIL_MessageText( reader, PrintMedic( "Medic" ) );

	UTIL_MessageText( reader, PrintSkill( "Skill" ) );

	UTIL_MessageText( reader, "\n" );
}


//-------------------------------------------------------------------------------------------------
// Compare the first N characters of both strings, where N is the length of
// the shorter string
//-------------------------------------------------------------------------------------------------
inline bool IsPartialMatch( const char *a, const char *b )
{
	if (a == NULL || b == NULL)
		return false;
		
	int length = MIN( strlen(a), strlen(b) );
	
	return !Q_strncmp( a, b, length );
}


//-------------------------------------------------------------------------------------------------
class ReportDump
{
public:
	ReportDump( CBasePlayer *reader, const char *subjectName, const char *args, const char *title )
	{
		m_reader = reader;
		m_subjectName = subjectName;
		m_args = args;
		m_title = title;
	}
	
	void operator() ( const PlayerReport *report )
	{
		if (m_subjectName == NULL || FStrEq( m_subjectName, "me" ))
		{
			// only show target's report
			if ( report->GetUserID() != m_reader->GetUserID() )
				return;
		}
		else if (!FStrEq( m_subjectName, "all" ))
		{
			if (FStrEq( m_subjectName, "survivor" ) && report->m_team != TEAM_SURVIVOR)
			{
				return;
			}
			else if (!FStrEq( m_subjectName, report->GetName() ))
			{
				return;
			}
		}
		
		if (m_args == NULL)
		{
			report->Print( m_reader, m_title );	
		}
		else
		{
			const char *msg = NULL;

			if (IsPartialMatch( m_args, "injuries" ))
			{
				msg = report->PrintInjuries( report->GetName() );
			}
			else if (IsPartialMatch( m_args, "victims" ))
			{
				msg = report->PrintVictims( report->GetName() );
			}
			else if (IsPartialMatch( m_args, "death" ))
			{
				msg = report->PrintDeath( report->GetName() );
			}
			else if (IsPartialMatch( m_args, "medic" ))
			{
				msg = report->PrintMedic( report->GetName() );
			}
			else if (IsPartialMatch( m_args, "victims" ))
			{
				msg = report->PrintVictims( report->GetName() );
			}
			else if (IsPartialMatch( m_args, "skill" ))
			{
				msg = report->PrintSkill( report->GetName() );
			}
			
			if (msg)
			{
//				UTIL_MessageText( m_reader, msg );
			}
		}
	}
	
	CBasePlayer *m_reader;
	const char *m_subjectName;
	const char *m_args;
	const char *m_title;
};

static void ReportStats( const CCommand &args )
{
	CBasePlayer *user = UTIL_GetCommandClient();
	
	if (user == NULL)
		return;

	const char *subject = NULL;	
	if (args.ArgC() >= 2)
	{
		subject = args[1];
	}
	
	const char *argument = NULL;
	if (args.ArgC() >= 3)
	{
		argument = args[2];
	}	

	ReportDump dumper( user, subject, argument, "Results for This Round" );
	ThePlayerReporter->ForEachCurrentReport( dumper );
}

ConCommand CmdDumpReports( "report", ReportStats );

































