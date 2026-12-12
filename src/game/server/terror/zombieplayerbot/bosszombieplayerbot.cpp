// BossZombiePlayerBot.cpp
// Common functionality of "boss" zombie player-bots (Boomer, Hunter, Smoker, Tank)
// Author: Michael Booth, June 2008

#include "cbase.h"
#include "namedpoints.h"

#include "zombiebot/infected/infected.h"
#include "nextbot.h"
#include "bosszombieplayerbot.h"
#include "director_survival.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieLookAtLocalPlayer;
extern ConVar NextBotBlind;

ConVar BossZombieBotCrouch( "z_boss_crouch", "0", FCVAR_CHEAT, "Forces boss zombie bots to crouch" );
ConVar ZombieLookAtLocalPlayer( "z_look_at_local_player", "0", FCVAR_CHEAT, "For demo purposes" );
ConVar BoomerVomitDelay( "boomer_vomit_delay", "1", FCVAR_CHEAT, "How long the Boomer waits before he vomits on his target on Normal difficulty" );
ConVar ZombieAllowAIToUseAbilities( "z_allow_ai_to_use_abilities", "1", FCVAR_CHEAT, "If zero, Hunters wont pounce, Tanks wont throw rocks, etc" );

extern bool IsInCommentaryMode( void );

//-----------------------------------------------------------------------------------------------------
BossZombiePlayerBot::BossZombiePlayerBot( void )
{
	INextBot::Reset();
}


//-----------------------------------------------------------------------------------------------------
BossZombiePlayerBot::~BossZombiePlayerBot()
{
}




//-----------------------------------------------------------------------------------------------------
void BossZombiePlayerBot::Spawn( void )
{
	BaseClass::Spawn();

	m_humanSpectatorUserID = 0;
	m_reconsiderAttackTargetTimer.Invalidate();

	// PZ's are constantly "on"
	GetBodyInterface()->SetArousal( IBody::INTENSE );
}


//-----------------------------------------------------------------------------------------------------
void BossZombiePlayerBot::PhysicsSimulate( void )
{
	VPROF( "BossZombiePlayerBot::PhysicsSimulate" );

	if ( m_humanSpectatorUserID > 0 )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByUserId( m_humanSpectatorUserID.Get() ) );
		if ( !player || player->GetTeamNumber() != TEAM_SPECTATOR )
		{
			// He decided not to take over after all
			m_humanSpectatorUserID = 0;
		}
	}

	if ( !TheNextBots().GetSelected() || TheNextBots().GetSelected()->IsSelf( this ) )
	{
		if ( BossZombieBotCrouch.GetBool() )
		{
			PressCrouchButton();
		}
	}

	BaseClass::PhysicsSimulate();
}


//--------------------------------------------------------------------------------------------------------
void BossZombiePlayerBot::OnTeamChanged( int oldTeam )
{
	BaseClass::OnTeamChanged( oldTeam );

	int newTeam = GetTeamNumber();
	if ( newTeam != TEAM_UNASSIGNED && newTeam != TEAM_ZOMBIE && ( oldTeam == TEAM_ZOMBIE || oldTeam == TEAM_UNASSIGNED ) )
	{
		// We've been moved from the zombie team.  Bail.
		engine->ServerCommand( UTIL_VarArgs( "kickid %d infected team is full\n", GetUserID() ) );
	}
}


//--------------------------------------------------------------------------------------------------------
void BossZombiePlayerBot::OnPreThinkObserverMode( void )
{
	// We're dead and finished our death cam time, so any ragdolls are safely away.  Time to exit stage right.
	engine->ServerCommand( UTIL_VarArgs( "kickid %d death anim finished\n", GetUserID() ) );
}


//--------------------------------------------------------------------------------------------------------
void BossZombiePlayerBot::OnLeaveActiveState( void )
{
	BaseClass::OnLeaveActiveState();

	// If there's a human waiting to take over, let him in (we're dead, so we don't have to give him our position, health, etc).
	if ( m_humanSpectatorUserID.Get() > 0 )
	{
		CTerrorPlayer *humanSpectator = ToTerrorPlayer( UTIL_PlayerByUserId( m_humanSpectatorUserID.Get() ) );
		if ( humanSpectator )
		{
			humanSpectator->HandleCommand_JoinTeam( TEAM_ZOMBIE );
		}
		m_humanSpectatorUserID = 0;
	}
}


//----------------------------------------------------------------------------------------------
bool BossZombiePlayerBot::SetHumanSpectator( CTerrorPlayer *player )
{
	if ( m_humanSpectatorUserID.Get() > 0 )
		return false;

	m_humanSpectatorUserID = player->GetUserID();
	return true;
}


//----------------------------------------------------------------------------------------------
void BossZombiePlayerBot::ResetHumanSpectator( void )
{
	m_humanSpectatorUserID = 0;
}


//-----------------------------------------------------------------------------------------------------
void BossZombiePlayerBot::Update( void )
{
	if ( ZombieLookAtLocalPlayer.GetBool() )
	{
		CBasePlayer *player = UTIL_GetListenServerHost();
		if ( player )
		{
			GetBodyInterface()->AimHeadTowards( player->EyePosition(), IBody::CRITICAL, 1.0f, NULL, "Watching listen server host" );
		}
	}

	BaseClass::Update();
}


//-----------------------------------------------------------------------------------------------------
const char *BossZombiePlayerBot::GetDebugIdentifier( void ) const
{
	const int nameSize = 256;
	static char name[ nameSize ];

	Q_snprintf( name, nameSize, "%s(#%d)", ZombieClassName( GetClass() ), entindex() );

	return name;
}


//-----------------------------------------------------------------------------------------------------
/**
* Return true if we match the given debug symbol
*/
bool BossZombiePlayerBot::IsDebugFilterMatch( const char *name ) const
{
	const char *className = ZombieClassName( GetClass() );
	if ( className && !Q_strnicmp( name, className, Q_strlen( name ) ) )
	{
		return true;
	}

	return BaseClass::IsDebugFilterMatch( name );
}


//-----------------------------------------------------------------------------------------------------
/**
* Should we ever care about noticing physical contact with this entity?
*/
bool BossZombiePlayerBot::ShouldTouch( const CBaseEntity *object ) const
{
	if( IsInCommentaryMode() && object->IsPlayer() && !((CBasePlayer *)object)->IsBot() ) //Ignore human controlled survivors in commentary mode
		return false;

	return BaseClass::ShouldTouch( object );
}


//----------------------------------------------------------------------------------------------
bool BossZombiePlayerBot::IsBehind( CTerrorPlayer *them ) const
{
	const float flowTolerance = 500.0f;
	if ( them && GetFlowDistance() + flowTolerance < them->GetFlowDistance() )
	{
		// they passed us by
		return true;
	}

	return false;
}


//----------------------------------------------------------------------------------------------
/**
 * ForEachSurvivor() will return true only if this functor returns true
 * for all Survivors.
 */
class AllHumanSurvivorsAreIncapacitatedScan
{
public:
	bool operator() ( CTerrorPlayer *survivor )
	{
		if ( survivor->IsAlive() && !survivor->IsIncapacitated() && !survivor->IsBot() )
		{
			// a human Survivor is still up and about
			return false;
		}
		return true;
	}
};


//----------------------------------------------------------------------------------------------
CTerrorPlayer *BossZombiePlayerBot::ChooseVictim( CTerrorPlayer *currentVictim, int nChooseVictimFlags, CBaseCombatCharacter *pIgnore )
{
	return Named::BossZombiePlayerBot_ChooseVictim.Invoke( [&]() -> CTerrorPlayer *
	{
	bool bIsBlind = NextBotBlind.GetBool();
	CTerrorPlayer *pBot = ToTerrorPlayer( this->GetEntity() );
	if ( pBot && ( pBot->GetSenseFlags() & CTerrorPlayer::CANT_SEE ) )
		bIsBlind = true;

	if ( bIsBlind || m_bCommentaryStatueMode )
	{
		return NULL;
	}

	if ( m_reconsiderAttackTargetTimer.HasStarted() && !m_reconsiderAttackTargetTimer.IsElapsed() )
	{
		// to soon to change victims
		return currentVictim;
	}

	m_reconsiderAttackTargetTimer.Start( 0.3f );

	AllHumanSurvivorsAreIncapacitatedScan allHumansAreIncap;
	bool isOnlyBotsMobile = ForEachSurvivor( allHumansAreIncap );

	CTerrorPlayer *close;

	if( nChooseVictimFlags & CHOOSE_VICTIM_PREFER_HELPLESS )
	{
		ClosestVisibleHelplessSurvivorScan closeScan( GetPosition(), pIgnore, isOnlyBotsMobile, true );
		if( IsInCommentaryMode() )
			ForEachSurvivorBot( closeScan ); //ignore human controlled survivors in commentary mode
		else
			ForEachSurvivor( closeScan );

		close = closeScan.GetPlayer();
	}
	else
	{
		// find closest visible victim, ignoring those on the rescue vehicle
		// ignore incaps if all the humans are down and only bots are mobile
		ClosestVisibleSurvivorScan closeScan( GetPosition(), pIgnore, isOnlyBotsMobile || nChooseVictimFlags & CHOOSE_VICTIM_IGNORE_INCAP, true );
		if( IsInCommentaryMode() )
			ForEachSurvivorBot( closeScan ); //ignore human controlled survivors in commentary mode
		else
			ForEachSurvivor( closeScan );

		close = closeScan.GetPlayer();
	}

	if ( close == NULL )
	{
		if( IsInCommentaryMode() )
			return NULL; //Bail out now. Otherwise we have to hook more general purpose functions to keep ignoring humans in commentary mode

		if( nChooseVictimFlags & CHOOSE_VICTIM_MUST_SEE_VICTIM )
			return NULL;

		// we can see through walls - try again ignoring visibility check
		close = TheDirector->GetTacticalServices()->GetClosestSurvivor( GetPosition(), CDirectorTacticalServices::IGNORE_INCAPACITATED, CDirectorTacticalServices::IGNORE_ON_RESCUE_VEHICLE );
	}

	// if everyone is incapacitated or on the rescue vehicle, or closest mobile Survivor is far away, attack the closest incapacitated Survivor
	const float farAway = 500.0f;
	if ( close == NULL || IsRangeGreaterThan( close, farAway ) )
	{
		if ( ( nChooseVictimFlags & CHOOSE_VICTIM_IGNORE_INCAP ) == 0 )
		{
			// Find incaps, but still ignore survivors on the rescue vehicle
			CTerrorPlayer *down = TheDirector->GetTacticalServices()->GetClosestSurvivor( GetPosition(), CDirectorTacticalServices::INCLUDE_INCAPACITATED, CDirectorTacticalServices::IGNORE_ON_RESCUE_VEHICLE );
			if ( down )
			{
				// if humans are all incapacitated but there are bots mobile, go after the bots so the game doesn't end
				if ( down->IsBot() || !isOnlyBotsMobile )
				{
					// attack the incapacitated victim
					close = down;
				}
			}
		}
	}

	if ( close == NULL )
	{
		// there are no Survivors to attack!
		return NULL;
	}

	if ( currentVictim == NULL || !currentVictim->IsAlive() )
	{
		// we don't currently have a victim, so use the closest survivor
		return close;
	}

	// don't switch victims if our current one is IT
	if ( close && !currentVictim->IsIT() && currentVictim != close )
	{
		bool bCurrentIncap = currentVictim->IsIncapacitated() || currentVictim->IsPounceVictim() || currentVictim->IsTongueVictim() || currentVictim->IsPummelVictim() || currentVictim->IsJockeyVictim();
		bool bCloseIncap = close->IsIncapacitated() || close->IsPounceVictim() || close->IsTongueVictim() || close->IsPummelVictim() || close->IsJockeyVictim();
	

		// switch targets if current one is incap, and new one isn't
		if ( bCurrentIncap && !bCloseIncap && close->IsPlayer() )
		{
			if ( IsDebugging( NEXTBOT_BEHAVIOR ) )
			{
				DevMsg( "%3.2f: %s switching to mobile victim\n", gpGlobals->curtime, GetDebugIdentifier() );
			}

			return close;
		}

		// switch targets if new one is much closer
		float newRange = GetDistanceBetween( close );
		float nowRange = GetDistanceBetween( currentVictim );

		const float switchRange = 200.0f;
		if ( nowRange - newRange > switchRange && GetVisionInterface()->IsAbleToSee( close, IVision::DISREGARD_FOV ) )
		{
			if ( IsDebugging( NEXTBOT_BEHAVIOR ) )
			{
				DevMsg( "%3.2f: %s switching to closer victim\n", gpGlobals->curtime, GetDebugIdentifier() );
			}

			return close;
		}

		// switch targets if new one is directly visible and old one isn't
		if ( GetVisionInterface()->IsAbleToSee( close, IVision::DISREGARD_FOV ) &&
			 !GetVisionInterface()->IsAbleToSee( currentVictim, IVision::DISREGARD_FOV ) )
		{
			if ( IsDebugging( NEXTBOT_BEHAVIOR ) )
			{
				DevMsg( "%3.2f: %s switching to directly visible victim\n", gpGlobals->curtime, GetDebugIdentifier() );
			}

			return close;
		}
	}

	// retain current victim
	return currentVictim;
	}, this, currentVictim, nChooseVictimFlags, pIgnore );
}


//----------------------------------------------------------------------------------------------
bool BossZombiePlayerBot::ShouldAdvanceOnSurvivors( void ) const
{
	// In survival mode we never wait, because the survivors aren't likely to advance to our position
	// In versus mode human players can see our outline so we need to look aggressive by attacking
	return TheDirector->SpecialsShouldAdvanceOnSurvivors();
}

//----------------------------------------------------------------------------------------------
bool BossZombiePlayerBot::ShouldRetreatToCover( void ) const
{
	// In holdout mode the specials should run away during cooldown periods
	return TheDirector->SpecialsShouldRetreatToCover();
}

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
EscapeScan::EscapeScan( BossZombiePlayerBot *me )
{
	m_me = me;
	m_escapeArea = NULL;
	m_rangeSq = 0.0f;
	m_visibleEnemyCount = NUM_SURVIVOR_CHARACTERS;
}


//----------------------------------------------------------------------------------------------
ConVar ZombieDebugEscapeScan( "z_debug_escape_scan", "0", FCVAR_CHEAT );


bool EscapeScan::operator() ( CNavArea *baseArea )
{
	TerrorNavArea *area = static_cast< TerrorNavArea * >( baseArea );
	TerrorNavArea *fromArea = static_cast< TerrorNavArea * >( baseArea->GetParent() );

	if ( ZombieDebugEscapeScan.GetBool() && area && fromArea )
	{
		NDebugOverlay::HorzArrow( fromArea->GetCenter(), area->GetCenter(), 2.0f, 255, 255, 0, 255, true, 99999.9f );
	}
	

	// don't stay in my current area - we're trying to escape somewhere else
	if ( area == m_me->GetLastKnownArea() )
	{
		return true;
	}

	// how many enemies can see this area
	int enemyCount = 0;
	for( int i=0; i<NUM_SURVIVOR_CHARACTERS; ++i )
	{
		if ( area->IsPotentiallyVisibleToSurvivor( (SurvivorCharacterType)i ) )
		{
			++enemyCount;
		}
	}

	if ( enemyCount > m_visibleEnemyCount )
	{
		// worse than what we already found
		return true;
	}

	// find range to survivor team
	CTerrorPlayer *threat = TheDirector->GetTacticalServices()->GetClosestSurvivor( area->GetCenter() );
	float rangeSq = threat ? ( threat->GetAbsOrigin() - area->GetCenter() ).LengthSqr() : 0.0f;

	if ( enemyCount == m_visibleEnemyCount )
	{
		// how far away is it from danger
		if ( rangeSq > m_rangeSq )
		{
			if ( m_me->GetVisionInterface()->IsLineOfSightClear( area->GetCenter() ) )
			{
				// this is farther away - keep it
				m_escapeArea = area;
				m_rangeSq = rangeSq;
			}
		}

		return true;
	}

	// can we reach this area
	InfectedPathCost reachable( m_me );
	if ( reachable( area, fromArea, NULL, NULL, 1.0f ) < 0.0f )
	{
		// not reachable
		return true;
	}

	if ( m_me->GetVisionInterface()->IsLineOfSightClear( area->GetCenter() ) )
	{
		// this area is visible by fewer enemies - keep it
		m_escapeArea = area;
		m_rangeSq = rangeSq;
		m_visibleEnemyCount = enemyCount;
	}

	return true;
}


//----------------------------------------------------------------------------------------------
