// Vocalizer.cpp
// Vocalization emitter
// Author: Michael Booth, August 2005, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "in_buttons.h"
#include "tier0/vprof.h"

#include "cs_player.h"
#include "zombiemanager.h"

#include "weapon_csbase.h"
#include "bot_util.h"
#include "fogcontroller.h"

#include "terror.h"
#include "zombiebot/infected/infected.h"
#include "vocalizer.h"
#include "soundent.h"
#include "terrorfunctorutils.h"
#include "basepropdoor.h"

#include "tutor.h"
#include "team.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar ViewMotionThreshold( "shout_view_motion_threshold", "0.01", FCVAR_CHEAT );
ConVar AimTolerance( "shout_view_target_threahold", "0.01", FCVAR_CHEAT );
ConVar ThreatRange( "shout_threat_range", "500", FCVAR_CHEAT );
ConVar MinWarnInterval( "shout_min_warn_interval", "10", FCVAR_CHEAT );
ConVar MinSpecialWarnInterval( "shout_min_special_warn_interval", "5", FCVAR_CHEAT );
ConVar MaxWarnRange( "shout_max_warn_range", "2000", FCVAR_CHEAT );
ConVar MinUseRange( "shout_min_use_range", "200", FCVAR_CHEAT );
ConVar MakeWayInterval( "shout_make_way_interval", "2", FCVAR_CHEAT );
ConVar GoingToDieInterval( "shout_going_to_die_interval", "20", FCVAR_CHEAT );
ConVar SurvivorFogVocalizePercent("survivor_fog_vocalize_percent", ".23", FCVAR_CHEAT, "The percent of the fog end distance that stops vocalizations.");


bool Vocalizer::s_bAnyoneHasSaidCheckpointLine = false;

//--------------------------------------------------------------------------------------------------------
Vocalizer::Vocalizer( CTerrorPlayer *me )
{
	m_me = me;
	m_priorForward = vec3_origin;
	m_friendWeAreTouching = NULL;
	m_threat = NULL;
	m_friend = NULL;	
	m_lastSpecialZombieHeard = NULL;
	m_hasSaidScenarioJoin = false;
	m_nearEndOfMap = false;
	m_pszQueuedEndOfMapConcept = NULL;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Find enemies attacking the given friend
 */
class FriendThreatenedScan
{
public:
	FriendThreatenedScan( CCSPlayer *me, CCSPlayer *victim )
	{
		m_me = me;
		m_victim = victim;
		m_threat = NULL;
		m_threatRange = 999999.9f;
		m_isBehind = false;
	}
	
	bool operator() ( CBaseCombatCharacter *threat )
	{
		if ( threat->IsAlive() && threat->GetTeamNumber() == TEAM_ZOMBIE )
		{
			CTerrorPlayer *threatPlayer = ToTerrorPlayer( threat );
			if ( threatPlayer && threatPlayer->IsGhost() )
				return true;

			Vector to = m_victim->GetAbsOrigin() - threat->GetAbsOrigin();
			float range = to.NormalizeInPlace();
			
			if ( range > ThreatRange.GetFloat() )
				return true;
			
			if ( range > m_threatRange )
				return true;
		
			Vector velForward = threat->GetAbsVelocity();
			float speed = velForward.NormalizeInPlace();
			
			const float cos45 = 0.7071f;
			const float minSpeed = 75.0f;
			if ( speed > minSpeed && DotProduct( to, velForward ) > cos45 )
			{
				// check LOS
				trace_t trace;
				CTraceFilterNoNPCsOrPlayer traceFilter( m_me, COLLISION_GROUP_NONE );
				UTIL_TraceLine( m_me->EyePosition(), threat->WorldSpaceCenter(), MASK_L4D_VISION, &traceFilter, &trace );
				if ( !trace.DidHit() )
				{
					// can see threat
					m_threat = threat;
					m_threatRange = range;
					
					// is threat from behind
					Vector forward;
					m_victim->EyeVectors( &forward );				
					m_isBehind = (DotProduct( to, forward ) > 0.0f);
				}
			}
		}
		return true;
	}

	CCSPlayer *m_me;	
	CCSPlayer *m_victim;
	
	CBaseCombatCharacter *m_threat;
	float m_threatRange;
	bool m_isBehind;
};


//--------------------------------------------------------------------------------------------------------
class SpecialSpottedScan
{
public:
	SpecialSpottedScan( ZombieClassType zombieClass, int spawnID )
	{
		m_zombieClass = zombieClass;
		m_spawnID = spawnID;
		m_spotted = false;
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( !player->IsOnASurvivorTeam() || !player->IsAlive() )
			return true;

		if ( player->GetSpottedSpawnID( m_zombieClass ) == m_spawnID )
		{
			m_spotted = true;
			return false;
		}

		return true;
	}

	int IsAlreadySpotted( void ) const
	{
		return m_spotted;
	}

private:
	ZombieClassType m_zombieClass;
	int m_spawnID;
	bool m_spotted;
};


//--------------------------------------------------------------------------------------------------------
bool Vocalizer::TryToWarnAboutSpecial( CBaseCombatCharacter *threat )
{
	Infected * infected = dynamic_cast< Infected * >( threat );
	CTerrorPlayer *playerInfected = ( threat->IsPlayer() ? ToTerrorPlayer( threat ) : NULL );
	
	if ( infected == NULL && playerInfected == NULL )
	{
		return false;
	}

	if ( playerInfected && playerInfected->IsIncapacitated() )
	{
		// Nobody cares if it is dying.
		return false;
	}

	if ( playerInfected && playerInfected->IsGhost() )
	{
		return false;
	}

	ZombieClassType threatClass = ( infected ) ? infected->GetClass() : playerInfected->GetClass();
	if ( threatClass == ZOMBIE_NORMAL )
	{
		if ( infected->IsUncommonCommon() && UncommonGenderToString( infected->GetGender() )[0] )
		{
			SpecialSpottedScan scan( threatClass, threat->GetSpawnID() );
			ForEachTerrorPlayer( scan );

			const char *concept = scan.IsAlreadySpotted() ? "PlayerAlsoWarnSpecial" : "PlayerWarnSpecial";

			char context[256];
			V_snprintf( context, 256, "SpecialType:%s", UncommonGenderToString( infected->GetGender() ) );

			// if we're teaching the player about this special, don't announce it
			if ( Say( concept, SPEECH_PRIORITY_NORMAL, context ) )
			{
				m_specialSpottedTimer[ threatClass ].Start();
				m_specialSpottedSpawnID[ threatClass ] = threat->GetSpawnID();
			}

			return true;
			
		}
		else
		{
			// No need to warn about common infected.
			return false;
		}
	}
	else if ( m_specialSpottedSpawnID[ threatClass ] != threat->GetSpawnID() && 
		 m_specialSpottedTimer[ threatClass ].IsGreaterThen( MinSpecialWarnInterval.GetFloat() ) )
	{
		SpecialSpottedScan scan( threatClass, threat->GetSpawnID() );
		ForEachTerrorPlayer( scan );

		const char *concept = scan.IsAlreadySpotted() ? "PlayerAlsoWarnSpecial" : "PlayerWarnSpecial";

		char context[256];
		V_snprintf( context, 256, "SpecialType:%s", ZombieClassName( threatClass ) );

		// if we're teaching the player about this special, don't announce it
		if ( TheTutor().GiveBossInfectedLesson( threatClass, threat ) || Say( concept, SPEECH_PRIORITY_NORMAL, context ) )
		{
			m_specialSpottedTimer[ threatClass ].Start();
			m_specialSpottedSpawnID[ threatClass ] = threat->GetSpawnID();

			// Seeing the witch trumps hearing it
			if ( threatClass == ZOMBIE_WITCH )
			{
				m_lastSpecialZombieHeard = threat;
			}
		}
		
		return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
void Vocalizer::Update( void ) RESTRICT
{
	VPROF( "Vocalizer::Update" );
	
	// only living Survivors can vocalize
	if ( !m_me->IsAlive() || !m_me->IsOnASurvivorTeam() )
		return;

	//
	// Check for movement blockage
	// This happens before the throttle because it's cheap and we need it to be responsive
	//
	CBaseEntity *touchedFriend = m_friendWeAreTouching;
	CBasePlayer *touchedFriendPlayer = ToBasePlayer( touchedFriend );
	if ( m_friendWeAreTouching.Get() )
	{
		// reset the latch
		m_friendWeAreTouching = NULL;
	}
	else
	{
		// not touching a friend - clear the timer
		m_touchFriendTimer.Start();
	}

	CBaseEntity *touchedEntity = m_otherWeAreTouching;
	if ( m_otherWeAreTouching.Get() )
	{
		// reset the latch
		m_otherWeAreTouching = NULL;
	}
	else
	{
		// not touching a friend - clear the timer
		m_touchOtherTimer.Start();
	}

	if ( touchedFriend && !m_me->IsSneaking() )
	{
		// if we have been in contact too long, and we're trying to move but can't, yell
		const float touchTime = 0.5f;
		const float stopSpeed = 30.0f;

		if ( (m_me->m_nButtons & (IN_FORWARD | IN_MOVELEFT | IN_MOVERIGHT | IN_BACK)) &&
			m_moveTimer.IsElapsed() &&
			m_me->GetAbsVelocity().Length() < stopSpeed )
		{
			// If we're bumping into a friend + something else, yell immediately - we're in tight quarters
			if ( m_touchFriendTimer.GetElapsedTime() > touchTime || touchedEntity )
			{
				if ( touchedFriend && !touchedFriendPlayer )
				{
					// We are bumping into a transitioning player.  Wait longer, then move him to a new spot.
					const float RelocateInterval = 1.0f;
					if ( m_touchFriendTimer.GetElapsedTime() > RelocateInterval )
					{
						const Checkpoint *checkpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
						if ( checkpoint )
						{
							Vector pos;
							QAngle angles;
							checkpoint->GetSpawnPosition( &pos, &angles );
							angles[PITCH] = 0.0f;
							angles[ROLL] = 0.0f;

							touchedFriend->SetAbsOrigin( pos );
							touchedFriend->SetAbsAngles( angles );
						}
					}
					return;
				}

				const char *phrase = (m_me->m_nButtons & IN_BACK) ? "PlayerBackUp" : "PlayerEmphaticGo";

				if ( Say( phrase ) )
				{
					m_moveTimer.Start( MakeWayInterval.GetFloat() );			

					IGameEvent * event = gameeventmanager->CreateEvent( "player_blocked" );
					if ( event )
					{
						event->SetInt("userid", m_me->GetUserID() );
						if( touchedFriendPlayer )
							event->SetInt("blocker", touchedFriendPlayer->GetUserID() );
						gameeventmanager->FireEvent( event );
					}

					return;
				}
			}
		}
	}


	if (!m_updateTimer.IsElapsed())
		return;

	if ( m_me->IsSneaking() )
	{
		return;
	}

	if ( m_me->IsPounceVictim() || m_me->IsTongueVictim() )
	{
		return;
	}

	const float updateInterval = 0.2f;
	m_updateTimer.Start( updateInterval );

	//
	// Handle "pointing at" vocalizations
	//
	Vector forward;
	m_me->EyeVectors( &forward );
	
	float error = DotProduct( forward, m_priorForward );

	m_priorForward = forward;

	m_threat = NULL;
	m_friend = NULL;

	if (error > (1.0f - ViewMotionThreshold.GetFloat()))
	{
		// view is steady
		
		// view must remain steady for a short duration before we can vocalize
		const float minStableTime = 0.2f;
		if (m_viewStableTimer.GetElapsedTime() < minStableTime)
			return;
		
		//
		// Warn if we spot a special zombie type
		//
		TargetScan< CBaseCombatCharacter > threatTarget( m_me, TEAM_ZOMBIE, AimTolerance.GetFloat(), MaxWarnRange.GetFloat() );
		ForEachActor( threatTarget );
		
		if ( threatTarget.GetTarget() )
		{
			CBaseCombatCharacter *threat = threatTarget.GetTarget();
			
			bool beyondFog = m_me->GetFogObscuredRatio( threat ) > SurvivorFogVocalizePercent.GetFloat();
			if ( !beyondFog )
			{
				m_threat = threat;

				if ( TryToWarnAboutSpecial( threat ) )
				{
					return;
				}
			}
		}
		
		
		
		TargetScan< CTerrorPlayer > friendTarget( m_me, TEAM_SURVIVOR, AimTolerance.GetFloat(), MaxWarnRange.GetFloat() );
		ForEachTerrorPlayer( friendTarget );
		
		m_friend = friendTarget.GetTarget();

		//
		// Warn friends of incoming threats
		//
		if ( m_warnTimer.IsElapsed() )
		{
			if ( friendTarget.GetTarget() )
			{
				// we are pointing at a friend, check if he is in danger
				FriendThreatenedScan threatScan( m_me, friendTarget.GetTarget() );
				ForEachActor( threatScan );
				
				if ( threatScan.m_threat )
				{
					// friend is threatened
					if ( threatScan.m_isBehind )
					{
						/// @todo Need a "behind you!"
						if ( Say( "PlayerLookOut" ) )
						{
							m_warnTimer.Start( MinWarnInterval.GetFloat() );
						}
						return;
					}
				}
			}
		}
	}
	else
	{
		// view is not stable - restart the timer
		m_viewStableTimer.Start();
	}
	
	// Listen for a witch or other scary zombie in the area
	if ( m_zombieWarningSoundListenTimer.IsElapsed() )
	{
		m_zombieWarningSoundListenTimer.Start( 10.0f );

		CSound *pSound = CSoundEnt::GetLoudestSoundOfType( SOUND_DANGER, m_me->GetAbsOrigin() );
		if ( pSound )
		{
			if ( pSound->SoundChannel() == SOUNDENT_CHANNEL_SCARY_ZOMBIE_UTTERANCE && pSound->m_hOwner != m_lastSpecialZombieHeard )
			{
				// determine what kind of zombie we heard and build appropriate context modifiers.
				char zombieHearContext[256];
				zombieHearContext[0] = '\000';

				CBaseEntity *soundOwner = pSound->m_hOwner.Get();
				CBaseCombatCharacter *pZom = (soundOwner) ? soundOwner->MyCombatCharacterPointer() : NULL;
				AssertMsg1( pZom, "Received a SOUNDENT_CHANNEL_SCARY_ZOMBIE from something that is not a zombie. (%s)\n", pSound->m_hOwner->GetDebugName() );
				
				if ( pZom && pZom->IsAlive() )
				{
					ZombieClassType zombieType = m_me->ClassifyZombie( pZom );

					if ( zombieType != ZOMBIE_NORMAL && zombieType != NUM_ZOMBIE_CLASSES )
					{
						Q_strcpy( zombieHearContext, "zombieclass:" );
						Q_strcat( zombieHearContext, ZombieClassName( zombieType ), 256 );
					}
				}

				if ( zombieHearContext[0] != '\000' && Say( "PlayerWarnHearZombie", SPEECH_PRIORITY_NORMAL, zombieHearContext ) )
				{
					// Don't warn again for the same zombie
					m_lastSpecialZombieHeard = pSound->m_hOwner;
					return;
				}
			}
		}
	}

	// tell friends if we're about to die when our pain pills wear off, but not if we're currently being patched up
	const float safeTime = 5.0f;
	if( m_sickTimer.IsElapsed() && m_me->IsGoingToDie() && !m_me->IsIncapacitated() && (m_me->GetTimeSinceThreatSeen() > safeTime) && !m_me->IsActionBeingPerformedOnMe( USE_ACTION_HEALING ) && !m_me->IsPerformingActionOnSelf( USE_ACTION_HEALING )  )
	{
		if (Say( "PlayerGoingToDie" ))
		{
			m_sickTimer.Start( GoingToDieInterval.GetFloat() );
			return;
		}
	}
	else if ( m_me->IsIncapacitated() )
	{
		const float ReviveDelay = 1.0f;	// don't say "I feel terrible" until revive sfx have a chance
		if ( m_sickTimer.GetRemainingTime() < ReviveDelay )
		{
			m_sickTimer.Start( ReviveDelay );
		}
	}

	if ( !m_hasSaidScenarioJoin )
	{
		// To say lines like "Man, we'll never make it to the hospital." and "Okay, let's go die."
		const char *concept = "ScenarioJoin";
		if ( GetGlobalTeam( TEAM_SURVIVOR ) && GetGlobalTeam( TEAM_SURVIVOR )->GetNumPlayers() == NUM_SURVIVOR_CHARACTERS )
			concept = "ScenarioJoinLast";// I am the last survivor in

		const char *originalMapName = TheDirector->GetOriginalMapName();
		CFmtStrN<64> tmpStr( "ScenarioName:%s", originalMapName );

		Say( concept, SPEECH_PRIORITY_NORMAL, tmpStr.Access() );
		m_hasSaidScenarioJoin = true; // don't keep retrying if there is no response
	}

	if ( m_pszQueuedEndOfMapConcept != NULL )
	{
		TerrorNavArea *area = m_me->GetLastKnownArea();
		if ( area && ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) || area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) ) )
		{
			m_pszQueuedEndOfMapConcept = NULL;
			m_nearEndOfMap = true;
		}
		else
		{
			if ( s_bAnyoneHasSaidCheckpointLine || Say( m_pszQueuedEndOfMapConcept ) )
			{
				s_bAnyoneHasSaidCheckpointLine = true;
				m_pszQueuedEndOfMapConcept = NULL;
				m_nearEndOfMap = true;
				return;
			}
		}
	}

	if ( !m_me->IsIncapacitated() && TheDirector->IsFinaleVehicleReady() )
	{
		if ( m_escapeTimer.IsElapsed() )
		{
			if ( Say( "PlayerGetToRescueVehicle", SPEECH_PRIORITY_NORMAL ) )
			{
				m_escapeTimer.Start( 5.0f );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when we are injured by something
 */
void Vocalizer::OnInjured( const CTakeDamageInfo &info )
{
}


//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when we are touching something
 */
void Vocalizer::OnTouch( CBaseEntity *other )
{
	if ( !m_me->IsOnASurvivorTeam() )
		return;

	//Color clr = GetClientColor( m_me );
	//ConColorMsg( clr, "%3.1f: %s Vocalizer::OnTouch( %s )\n", gpGlobals->curtime, m_me->GetPlayerName(), (other) ? other->GetClassname() : "(NULL)" );

	if ( m_friendWeAreTouching.Get() == NULL && ( other->IsPlayer() || other->ClassMatches( "info_transitioning_player" ) ) )
	{
		if ( IsASurvivorTeam( other->GetTeamNumber() ) )
		{
			m_friendWeAreTouching = other;
		}
		else
		{
			m_otherWeAreTouching = other;
		}
	}
	else
	{
		m_otherWeAreTouching = other;
	}
}


//--------------------------------------------------------------------------------------------------------
/**
* Invoked when +use key is pressed
*/
bool Vocalizer::OnUse( void )
{
	if ( ! ( m_me->m_afButtonPressed & IN_USE ) )
		return false;

	// only Survivors can vocalize
	if ( !m_me->IsOnASurvivorTeam() )
		return false;

	if ( m_me->GetUseEntity() )
		return false;

	if ( m_threat != NULL )
	{
		Say( "PlayerLook" );
		return true;
	}
	
	if ( m_friend == NULL )
		return false;

	const float giveRange = 500.0f;
	Vector to = m_friend->GetAbsOrigin() - m_me->GetAbsOrigin();
	if ( !to.IsLengthLessThan( giveRange ) )
		return false;

	// If we have something out to give them, say so.
	CWeaponCSBase *weapon = m_me->GetActiveCSWeapon();
	if ( !weapon )
		return false;

	if ( weapon->GetWeaponID() == WEAPON_FIRST_AID_KIT ||
		 weapon->GetWeaponID() == WEAPON_PAIN_PILLS ||
		 weapon->GetWeaponID() == WEAPON_PIPE_BOMB ||
		 weapon->GetWeaponID() == WEAPON_MOLOTOV || 
		 weapon->GetWeaponID() == WEAPON_VOMITJAR )
	{
		if ( !m_friend->Weapon_SlotOccupied( weapon ) )
		{
			Say( "PlayerItemForYou" );
			return true;
		}

		// pain pills and first aid share a slot.
		if ( weapon->GetWeaponID() == WEAPON_FIRST_AID_KIT || 
			 weapon->GetWeaponID() == WEAPON_PAIN_PILLS )
		{
			if ( !m_friend->GetCSWeapon( weapon->GetWeaponID() ) )
			{
				Say( "PlayerItemForYou" );
				return true;
			}
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
void Vocalizer::OnSpawn( void )
{
	m_nearEndOfMap = false;
	m_pszQueuedEndOfMapConcept = NULL;
	s_bAnyoneHasSaidCheckpointLine = false; // this will reinitialize to false every time a vocalizer is spawned,
	// but that's fine, since it happens at the beginning of the map when the survivors are spawned in.
}


//--------------------------------------------------------------------------------------------------------
void Vocalizer::UpdateEndOfMap( TerrorNavArea *enteredArea )
{
	if ( m_nearEndOfMap || m_pszQueuedEndOfMapConcept != NULL )
		return;

	if ( !m_me->IsAlive() )
		return;

	if ( m_me->GetTeamNumber() != TEAM_SURVIVOR )
		return;

	if ( !m_me->HasDoneOnLeavingCheckpoint() )
		return;

	if ( !enteredArea )
		return;

	// we re-entered the starting checkpoint
	if ( enteredArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && enteredArea->GetFlowDistance() < TheTerrorNavMesh()->GetMaxNonCheckpointFlowDistance() )
		return;

	// We're in the checkpoint/finale already
	const float StartingFlowDistance = 1000.0f;	// distance area must be from start of map
	if ( enteredArea->GetFlowDistance() > StartingFlowDistance && ( enteredArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) || enteredArea->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) ) )
	{
		m_pszQueuedEndOfMapConcept = ( enteredArea->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE )) ?
			"PlayerNearFinale" : "PlayerNearCheckpoint" ;
		if ( s_bAnyoneHasSaidCheckpointLine || Say( m_pszQueuedEndOfMapConcept , SPEECH_PRIORITY_UNINTERRUPTABLE ) )
		{
			s_bAnyoneHasSaidCheckpointLine = true;
			m_pszQueuedEndOfMapConcept = NULL;
			m_nearEndOfMap = true;
		}
		return;
	}

	float currentFlowDistance = m_me->GetFlowDistance();
	const float NearFlowDistance = 1000.0f;		// distance we must be to area
	const NavAreaVector &activeAreas = m_me->GetActiveAreaSet();
	for ( int i=0; i<activeAreas.Count(); ++i )
	{
		TerrorNavArea *area = (TerrorNavArea *)activeAreas[i];
		if ( area->GetFlowDistance() > StartingFlowDistance && ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) || area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) ) )
		{
			if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && area->GetFlowDistance() < TheTerrorNavMesh()->GetMaxNonCheckpointFlowDistance() )
				continue;

			bool isNearEnd = ( area->GetFlowDistance() < currentFlowDistance + NearFlowDistance );
			isNearEnd = isNearEnd && m_me->IsInFieldOfView( area->GetCenter() );
			isNearEnd = isNearEnd && area->IsPartiallyVisible( m_me->EyePosition() );

			if ( isNearEnd )
			{
				m_pszQueuedEndOfMapConcept = (area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE )) ?
					"PlayerNearFinale" : "PlayerNearCheckpoint" ;
				if ( s_bAnyoneHasSaidCheckpointLine || Say( m_pszQueuedEndOfMapConcept , SPEECH_PRIORITY_UNINTERRUPTABLE ) )
				{
					s_bAnyoneHasSaidCheckpointLine = true;
					m_pszQueuedEndOfMapConcept = NULL;
					m_nearEndOfMap = true;
				}
				break;
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * We have moved into a new nav area
 */
void Vocalizer::OnNavAreaChanged( CNavArea *enteredArea, CNavArea *leftArea )
{
	UpdateEndOfMap( (TerrorNavArea *)enteredArea );
}


//--------------------------------------------------------------------------------------------------------
bool Vocalizer::Say( const char *sound, SpeechPriorityType priority, const char *modifiers )
{
	if ( m_me->IsGhost() )
		return false;

	if ( m_me->IsSpeaking() || m_me->GetVocalizeDuration() > 0.0f )
		return false;
 
	return m_me->SpeakIfAllowed( sound, priority, modifiers );
}

