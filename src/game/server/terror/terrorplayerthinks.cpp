// TerrorPlayerThinks.h
// Additional functions for Left4Dead player class.
// Copyright (c) 2008 Valve Corporation.

#include "cbase.h"
#include "zoneswitches.h"
#include "namedpoints.h"
#include "terrorplayer.h"
#include "zombiemanager.h"
#include "vocalizer.h"
#include "functorutils.h"
#include "terrorfunctorutils.h"
#include "zombiecolors.h"
#include "bone_setup.h"
#include "pickupcontroller.h"
#include "weapons/painpills.h"
#include "checkpoint.h"
#include "terror.h"
#include "hierarchy.h"
#include "entityflame.h"
#include "fmtstr.h"
#include "engine/ienginesound.h"
#include "cs_gamerules.h"
#include "terrorammodef.h"
#include "client.h"
#include "team.h"
#include "basecsgrenade_projectile.h"
#include "weapons/terrorweapon.h"
#include "hintmessage.h"
#include "ai_criteria.h"
#include "abilities/baseability.h"
#include "awardpool.h"
#include "weapons/terrorgun.h"
#include "effects/explosion.h"
#include "transitioningplayer.h"
#include "utlmap.h"
#include "datacache/imdlcache.h"
#include "npcevent.h"
#include "eventlist.h"
#include "zombiebot/witch/witch.h"
#include "vphysics/player_controller.h"
#include "playerreport.h"
#include "nextbotmanager.h"
#include "nextbotbodyinterface.h"
#include "music.h"
#include "eventlog.h"
#include "terroractivities.h"
#include "particle_parse.h"
#include "tutor.h"
#include "escaperoute.h"
#include "abilities/tongue.h"
#include "terrorgamerules.h"
#include "weapons/firstaidkit.h"
#include "fogvolume.h"
#include "abilities/vomit.h"
#include "weapons/mountedgunserver.h"
#include "playerspawn.h"
#include "env_tonemap_controller.h"
#include "effects/inferno.h"
#include "te_effect_dispatch.h"
#include "basepropdoor.h"
#include "doors.h"
#include "terrorpanels.h"
#include "survivorbot/survivorbot.h"
#include "ai_basenpc.h"	// vecchecktoss
#include "weapons/pipebombprojectile.h"
#include "bot_util.h"
#include "shared_util.h"
#include "itemweaponspawn.h"
#include "tier0/icommandline.h"
#include "weapon_basecsgrenade.h"
#include "cvisibilitymonitor.h"
#include "colorcorrection.h"
#include "playercollector.h"
#include "func_elevator.h"
#include "director_session.h"
#include "director_challenge.h"

#include "ai_speechqueue.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



ConVar AI_TalkIdleEnabled( "ai_talk_idle_enabled", "1", FCVAR_CHEAT, "Set to 0 to disable TLK_IDLEs on survivors" );
ConVar nav_show_player_area( "nav_show_player_area", "0", FCVAR_CHEAT, "Draws the last known area for the given entindex" );

extern ConVar SurvivorBotNeighborRange;

extern ConVar ZombieScrimmageCreepDelay;
extern ConVar ZombieScrimmageCreepRate;
extern ConVar BoomerShoveInterval;
extern ConVar SurvivorDeathAnims ;

extern ConVar BurnRate ;
extern ConVar BurnMax ;

extern ConVar BBQRate ;
extern ConVar BBQMin ;

extern ConVar ZombieInfectedFlashlight ;

extern ConVar ZombiePush ;

extern ConVar ZombieVomitHitPitchMin ;
extern ConVar ZombieVomitHitPitchMax ;
extern ConVar ZombieVomitHitYawMin ;
extern ConVar ZombieVomitHitYawMax ;

extern ConVar ZombieDebugFog ;
extern ConVar ZombieDiscardMinRange ;

extern ConVar ZombieMobMusicSize ;
extern ConVar MusicDynamicAttackCIRangeMax ;

extern ConVar ZombieFrustration ;
extern ConVar ZombieFrustrationSpawnDelay ;
extern ConVar ZombieFrustrationLOSDelay ;
extern ConVar ZombieFrustrationLifetime ;

extern ConVar ZombieRespawnInterval ;
extern ConVar ZombieRespawnDistance ;

extern ConVar ZombieDamageScreenFadeAlpha ;
extern ConVar ZombieDamageScreenFadeDuration ;

extern ConVar ZombiePounceCrouchDelay;

extern ConVar SurvivorNoPounceOrTongue ;
extern ConVar SurvivorKnockdownRoll ;

extern ConVar SurvivorLedgeScalesHealth ;
extern ConVar ZombieRestrictTeamChange ;
extern ConVar ZombieShowLastArea ;
extern ConVar ZombieLastManRunInterval ;
extern ConVar ZombieRunExertionInterval ;

extern ConVar BoomerShoveMin ;
extern ConVar BoomerShoveMax ;
extern ConVar BoomerShoveInterval ;
extern ConVar BoomerNearDist ;

extern ConVar IntensityEnemyDeathFarRange ;
extern ConVar IntensityEnemyDeathNearRange ;

extern ConVar ClearAreaRange ;

extern ConVar ZombieMinionAimTolerance ;
extern ConVar ZombieMinionLimit ;

extern ConVar ZombieCullTimeout ;

extern ConVar ZombieVomit ;

extern ConVar ZombieNoiseLevelMax;
extern ConVar ZombieNoiseLevelHoldTime;
extern ConVar ZombieNoiseLevelFadeRate;
extern ConVar ZombieNoiseLevelDisplay ;
extern ConVar ZombieNoiseLevelVocalize ;

extern ConVar ZombieReloadChatterShotgunInterval ;
extern ConVar ZombieReloadChatterShotgunAmmoThreshold ;
extern ConVar ZombieReloadChatterIntensity ;
extern ConVar ZombieReloadChatterRecentEnemy ;
extern ConVar ZombieReloadChatterNearbyFriendRange ;
extern ConVar ZombieReloadChatterDebug ;

extern ConVar SurvivorCalmWeaponDelay ;
extern ConVar SurvivorCalmDamageDelay ;
extern ConVar SurvivorCalmIntensity ;
extern ConVar SurvivorCalmRecentEnemyDelay ;
extern ConVar SurvivorCalmNoFlashlight ;
extern ConVar SurvivorCalmDeployDelay ;

extern ConVar SurvivorDebugActiveAreaSet ;
extern ConVar SurvivorDebugVisibility ;

extern ConVar ZombiePlayerZombieLandDelay ;

extern ConVar ZombieShowEscapeRoute ;
extern ConVar ZombieGhostCooldown ;
extern ConVar ZombieGhostGroupSpawn ;
extern ConVar ZombieGhostsSpawnInStart ;
extern ConVar ZombieGhostTravelDistance ;
extern ConVar ZombieGhostOfferSpawnSafetyTime ;
extern ConVar ZombieGhostOfferAcceptanceTime ;
extern ConVar ZombieGhostDuration ;
extern ConVar ZombieGhostSpawnDistance ;
extern ConVar ZombieScrimmageCreepDelay;
extern ConVar ZombieScrimmageCreepRate;
extern ConVar ZombieScrimmageSphere ;
extern ConVar ZombieGhostFinaleSpawnInterval;
extern ConVar ZombieGhostCheckpointSpawnInterval;
extern ConVar ZombieGhostSpawnInterval;
extern ConVar ZombieGhostAheadFlow;
extern ConVar ZombieGhostLineOfScrimmageNear ;
extern ConVar ZombieGhostLineOfScrimmageFar ;
extern ConVar ZombieGhostLineOfScrimmageSafety ;

extern ConVar ZombieDebugSpawnAhead ;
extern ConVar DirectorAFKTimeout ;

extern ConVar ZombieSurvivorLimit ;

extern ConVar ZombieStateDebug ;
extern ConVar ZombieAlertDot ;

extern ConVar SurvivorIncapacitatedHealth ;
extern ConVar SurvivorIncapacitatedDecayRate ;
extern ConVar SurvivorIncapacitatedTonguedDecayRate ;
extern ConVar SurvivorIncapacitatedHopelessDecayRate ;
extern ConVar SurvivorReviveDuration ;
extern ConVar SurvivorReviveContinuousFire;
extern ConVar SurvivorReviveAfterDrag;
extern ConVar SurvivorDragContinuousFire;

// defines duplicated in TerrorPlayer.cpp
#define INCAPACITATED_DECAY_INTERVAL 1.0f
#define REVIVE_KEY_MASK	(IN_ATTACK | IN_USE)
#define DRAG_KEY_MASK (IN_ATTACK2)

extern ConVar SurvivorLedgeGrabHealth;

extern ConVar SurvivorIntensityDecayThreatRange ;
extern ConVar SurvivorStunImmunityDuration ;
extern ConVar SurvivorMaxLungeStaggerDistance ;
extern ConVar SurvivorMinLungeStaggerSpeed ;
extern ConVar SurvivorMaxLungeStaggerSpeed ;
extern ConVar SurvivorMaxTongueStaggerDuration ;
extern ConVar SurvivorMaxTongueStaggerDistance ;

extern ConVar SurvivorItDuration;

extern ConVar ZombieBurningLifetime ;

extern ConVar ZombieHulkDamageSlowMinRange ;
extern ConVar ZombieHulkDamageSlowMaxRange ;
extern ConVar ZombieHulkIncapacitatedHealth ;
extern ConVar ZombieHulkIncapacitatedDecayRate ;
extern ConVar ZombieHulkGrenadeDamage ;
extern ConVar ZombieHulkGrenadeSlowdown ;
extern ConVar ZombieHulkMaxStaggerDistance ;
extern ConVar ZombieHulkMaxStaggerDuration ;
extern ConVar ZombieHulkMaxStaggerFadeDuration ;
extern ConVar ZombieHulkStaggerFadeDuration ;
extern ConVar ZombieHulkStaggerFadeAlpha ;
extern ConVar ZombieHulkHasSpecialBlood ;
extern ConVar ZombieMaxStaggerDuration ;
extern ConVar ZombieTankFootstepShakeAmplitude ;
extern ConVar ZombieTankFootstepShakeDuration ;
extern ConVar ZombieTankFootstepShakeRadius ;
extern ConVar ZombieTankFootstepShakeInterval ;

extern ConVar ZombieSpectatorNightVision ;

extern ConVar ZombieDeafenRadiusOne ;
extern ConVar ZombieDeafenRadiusTwo ;
extern ConVar ZombieDeafenRadiusThree ;

extern ConVar ZombieExplodingInnerRadius ;
extern ConVar ZombieExplodingOuterRadius ;
extern ConVar ZombieExplodingForce ;

extern ConVar ZombieClawHitPitchMin ;
extern ConVar ZombieClawHitPitchMax ;
extern ConVar ZombieClawHitYawMin ;
extern ConVar ZombieClawHitYawMax ;

extern ConVar ZombiePounceDamageDelay ;
extern ConVar ZombiePounceDamageInterval ;
extern ConVar ZombiePounceDamage ;
extern ConVar ZombiePounceAllowPartialHidden ;
extern ConVar ZombiePounceSilenceRange ;

extern ConVar ZombieJockeyRideDamageDelay;
extern ConVar ZombieJockeyRideDamageInterval;
extern ConVar ZombieJockeyRideDamage;

extern ConVar ZombieJockeyStaggerSpeed;
extern ConVar ZombieJockeyStaggerAmount;
extern ConVar ZombieJockeySpeedBlend;

extern ConVar ZombieThrottleHitInterval ;

extern ConVar MusicLargeAreaRevealThreshold ;

extern ConVar god ;
extern ConVar buddha;

extern ConVar ZombiePlayerZombieDebug;
extern ConVar ZombieSurvivorRespawnHealth;
extern ConVar ZombieLungeAttackDelay;
extern ConVar TongueRange;
extern ConVar TongueConeDegrees;
extern ConVar TongueChokeDamageInterval;
extern ConVar TongueChokeDamageAmount;
extern ConVar TongueDragDamageAmount;
extern ConVar SurvivorFogVocalizePercent;

ConVar ShowInfected("z_show_infected", "0", FCVAR_CHEAT);
ConVar l4d_show_weaponequip( "l4d_show_weaponequip", "0" );
ConVar l4d_show_incapupdate( "l4d_show_incapupdate", "0" );

extern void IncapLog( const char *fmt, CTerrorPlayer *p1, CTerrorPlayer *p2 = NULL );

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdatePendingDeafenEffects( void )
{
	if (m_deafenAmount && m_deafenTimer.IsElapsed())
	{
		// time to actually deafen the player
		CSingleUserRecipientFilter user( this );
		enginesound->SetPlayerDSP( user, m_deafenAmount, false );
		
		m_deafenAmount = 0;
	}
}


//--------------------------------------------------------------------------------------------------------
// Emit a sound, restart the vocalize timer, and optionally place a scary sound in the environment
// Helper func -- make a sound (in the thing AIs respond to sense)
// when a zombie makes a scary sound (in the vibrations made by speakers at 
// the player sense).
// So far as I can tell, there is no correspondence whatsoever between channels
// and types as found in sound scripts (for the wavs) and CSoundEnt types and 
// channels as used by AI. So if you emit one, you have to emit the other... 
// I guess?
void CTerrorPlayer::Vocalize( const char *soundName, float vocalizeDuration, float scarySoundDuration )
{
	return Named::OnVocalize.Invoke( [&]() -> void
	{
	if ( vocalizeDuration < 0.0f )
	{
		EmitSound( soundName );
	}
	else if ( vocalizeDuration > 0.0f )
	{
		EmitSound( soundName );
		m_vocalizeTimer.Start( vocalizeDuration );
	}
	else
	{
		const float vocalizeDelay = 0.2f;
		float duration = 0.0f;
		EmitSound( soundName, 0.0f, &duration );
		m_vocalizeTimer.Start( MAX( vocalizeDuration, duration ) + vocalizeDelay );
	}

	if ( scarySoundDuration > 0.0f )
	{
		CSoundEnt::InsertSound( SOUND_DANGER, GetAbsOrigin(), 2048, scarySoundDuration, this, SOUNDENT_CHANNEL_SCARY_ZOMBIE_UTTERANCE );
	}
	}, this, soundName, vocalizeDuration, scarySoundDuration );
}

//--------------------------------------------------------------------------------------------------------
// If it has been several seconds since a spitter's acid hurt us, then make sure the music for that 
// attack has been stopped and then invalidate the timer.
//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateSpitterVictimStatus( void )
{
	if( GetTeamNumber() != TEAM_SURVIVOR )
		return;

	if( gpGlobals->curtime - m_flTimeLastHurtBySpit > 1.0f && m_flTimeLastHurtBySpit >= 0.0f )
	{
		// We have been out of acid for 1 seconds.
		GetMusic()->OnSpitterSpitAttackEnded();

		// Make the timer bogus now.
		m_flTimeLastHurtBySpit = -1;
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateZombieSounds( void )
{
	if ( GetTeamNumber() != TEAM_ZOMBIE )
		return;

	if ( !IsAlive() )
		return;

	if ( IsGhost() )
		return;

	bool isAlert = GetClassState() == ZOMBIE_STATE_ALERT;
	bool isEngaged = GetClassState() == ZOMBIE_STATE_ENGAGED;

	if ( m_vocalizeTimer.IsElapsed() && m_breatheTimer.IsElapsed() )
	{
		switch( GetClass() )
		{
		case ZOMBIE_TANK:
			{
				if ( !IsIncapacitated() )
				{
					if ( GetCustomAbility() && GetCustomAbility()->IsActive() )
						break; // Ability is doing the voices for us.

					if ( IsOnFire() )
					{
						m_breatheTimer.Start( RandomFloat( 3.0f, 5.0f ) );
						Vocalize( "HulkZombie.PainFire", m_breatheTimer.GetRemainingTime(), m_breatheTimer.GetRemainingTime() );
					}
					else
					{
						int randomSound = RandomInt( 0, 100 );
						if ( isAlert || isEngaged )
						{
							Vocalize( "HulkZombie.Yell" );
							m_breatheTimer.Start( RandomFloat( 4.0f, 6.0f ) );
						}
						else if ( randomSound < 25 )
						{
							float time = RandomFloat( 1.0f, 2.0f );
							Vocalize( "HulkZombie.Growl", time ); // sssh, I hear a tank!
							m_breatheTimer.Start( time );
						}
						else
						{
							Vocalize( "HulkZombie.Breathe" );
							m_breatheTimer.Start( RandomFloat( 1.0f, 2.0f ) );
						}
					}
				}

				break;
			}
		case ZOMBIE_BOOMER:
			{
				if ( isAlert || isEngaged )
				{
					Vocalize( "BoomerZombie.Voice" );
					m_breatheTimer.Start( RandomFloat( 1.0f, 2.0f ) );
				}
				else
				{
					float time = RandomFloat( 2.0f, 3.0f );
					Vocalize( "BoomerZombie.Groan", time ); // sssh, I hear a boomer!
					m_breatheTimer.Start( time );
				}

				break;
			}
		case ZOMBIE_CHARGER:
			{
				if ( (m_zombieState == ZOMBIE_STATE_NORMAL || m_zombieState == ZOMBIE_STATE_ALERT || m_zombieState == ZOMBIE_STATE_ENGAGED) && !IsPummeling() )
				{
					float time = RandomFloat( 3.0f, 5.0f );
					Vocalize( "ChargerZombie.Voice", time);
					m_breatheTimer.Start( time );
				}
				break;
			}
		case ZOMBIE_SPITTER:
			{
				if ( m_zombieState == ZOMBIE_STATE_NORMAL || m_zombieState == ZOMBIE_STATE_ALERT )
				{
					float time = RandomFloat( 3.0f, 5.0f );
					Vocalize( "SpitterZombie.Voice", time);
					m_breatheTimer.Start( time );
				}
				break;
			}
		case ZOMBIE_SMOKER:
			{
				if(!GetTongueVictim())
				{
					float time = RandomFloat( 4.0f, 6.0f );
					Vocalize( "SmokerZombie.Breathe", time ); // sssh, I hear a smoker!
					m_breatheTimer.Start( time );
				}
				else
				{
					float time = RandomFloat( 1.0f, 2.0f );
					Vocalize( "SmokerZombie.Attack");
					m_breatheTimer.Start( time );
				}
				break;
			}
		case ZOMBIE_HUNTER:
			{
				// Hunters don't breathe, as a test for now.
//				TerrorNavArea *myArea = (TerrorNavArea *)GetLastKnownArea();
//				if ( myArea && myArea->IsPotentiallyVisibleToTeam(TEAM_SURVIVOR) )
//					break;// We hold our breath in sight of survivors.
//
//				if (isAlert || isEngaged)
//					Vocalize( "PlayerZombie.Rage" );
//				else
//					Vocalize( "PlayerZombie.Breathe" );
				m_breatheTimer.Start( RandomFloat( 4.0f, 6.0f ) );
				break;
			}
		case ZOMBIE_JOCKEY:
			{
				// Jockeys don't breathe, as a test for now.
//				TerrorNavArea *myArea = (TerrorNavArea *)GetLastKnownArea();
//				if ( myArea && myArea->IsPotentiallyVisibleToTeam(TEAM_SURVIVOR) )
//					break;// We hold our breath in sight of survivors.
//
//				if (isAlert || isEngaged)
//					Vocalize( "PlayerZombie.Rage" );
//				else
//					Vocalize( "PlayerZombie.Breathe" );
				m_breatheTimer.Start( RandomFloat( 4.0f, 6.0f ) );
				break;
			}
		default:
			{
				if (isAlert || isEngaged)
					Vocalize( "PlayerZombie.Rage" );
				else
					Vocalize( "PlayerZombie.Breathe" );
				m_breatheTimer.Start( RandomFloat( 4.0f, 6.0f ) );
				break;
			}
		}
	}

	if ( !IsA(ZOMBIE_TANK)  &&  m_vocalizeTimer.IsElapsed() )
	{
		// if zombie just attacked, yell
		// Do this after breath sounds so they don't see the vocalize timer and give up.
		CWeaponCSBase *weapon = GetActiveCSWeapon();
		if ( weapon && weapon->IsAttacking() )
		{
			switch(GetClass()) 
			{
				case ZOMBIE_HUNTER:
				{
					Vocalize( "PlayerZombie.Attack" );
					break;
				}
				case ZOMBIE_SMOKER:
				{
					Vocalize( "SmokerZombie.Attack" );
					break;
				}
				case ZOMBIE_BOOMER:
				{
					Vocalize( "BoomerZombie.Attack" );
					break;
				}
				default:
					break;
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::DecayLineOfScrimmage( void )
{
	if ( IsAlive() || GetTeamNumber() != TEAM_ZOMBIE )
		return;

	if ( !m_lineOfScrimmageTimer.IsElapsed() )
		return;

	m_lineOfScrimmageTimer.Start( 0.5f );

	if ( m_scrimmageType != SCRIMMAGE_LINE )
		return;

	float creepTime = State_ElapsedTime() - ZombieScrimmageCreepDelay.GetFloat();
	if ( creepTime <= 0 )
		return;

	float creepDistance = ZombieScrimmageCreepRate.GetFloat() * creepTime;

	if ( m_lineOfScrimmageFlow > 0 )
	{
		float targetFlow = m_initialLineOfScrimmageFlow - creepDistance;
		float frontFlow;
		Vector frontPos;
		QAngle frontAngles;
		if ( FindPotentialLineOfScrimmage( true, targetFlow, &frontFlow, &frontPos, &frontAngles ) && frontFlow < m_lineOfScrimmageFlow && targetFlow > 0 )
		{
			m_lineOfScrimmageFlow = frontFlow;
			m_lineOfScrimmagePos = frontPos;
			m_lineOfScrimmageAngle = frontAngles;
			UTIL_LogPrintf( "DecayLineOfScrimmage: %s has a front line of scrimmage of %f flow (wanted %f flow)\n", GetPlayerName(), m_lineOfScrimmageFlow, targetFlow );
			UpdateYardLines( 0.0f );
		}
	}

	if ( m_rearLineOfScrimmageFlow > 0 )
	{
		float targetFlow = m_initialRearLineOfScrimmageFlow + creepDistance;
		float frontFlow;
		Vector frontPos;
		QAngle frontAngles;
		if ( FindPotentialLineOfScrimmage( true, targetFlow, &frontFlow, &frontPos, &frontAngles ) && frontFlow > m_rearLineOfScrimmageFlow && targetFlow > 0 )
		{
			m_lineOfScrimmageFlow = frontFlow;
			m_lineOfScrimmagePos = frontPos;
			m_lineOfScrimmageAngle = frontAngles;
			UTIL_LogPrintf( "DecayLineOfScrimmage: %s has a rear line of scrimmage of %f flow (wanted %f flow)\n", GetPlayerName(), m_rearLineOfScrimmageFlow, targetFlow );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateStagger( void )
{
	// purge old shoves
	while ( m_shoveTimes.Count() && m_shoveTimes[0] < gpGlobals->curtime - BoomerShoveInterval.GetFloat() )
	{
		m_shoveTimes.Remove( 0 );

		if ( m_shoveTimes.Count() == 0 )
		{
			// re-calculate the max number of shoves
			m_shoveMaxCount = RandomInt( BoomerShoveMin.GetInt(), BoomerShoveMax.GetInt() );
		}
	}

	
	// check to see if we need to abort our stagger, only used with player zombies
	if ( CTerrorGameRules::HasPlayerControlledZombies() && 
		 m_staggerTimer.HasStarted() && 
		 m_staggerTimer.IsElapsed() && 
		 ( IsA( ZOMBIE_SMOKER ) || IsA( ZOMBIE_HUNTER ) || IsA( ZOMBIE_JOCKEY ) ) )
	{
		SetCycle( 0.99f );
		CancelStagger();

		// Reset lunge timer when the stagger finishes
		if ( IsA( ZOMBIE_HUNTER ) )
		{
			CBaseAbility *lunge = GetCustomAbility();
			if ( lunge )
			{
				lunge->StartActivationTimer( ZombiePounceCrouchDelay.GetFloat() );
			}
		}

		return;
	}

	if ( IsAlive() && GetTeamNumber() == TEAM_ZOMBIE )
	{
		if ( m_iQueuedStaggerType != -1 )
		{
			if ( GetGroundEntity() != NULL )
			{
				DoAnimationEvent( PLAYERANIMEVENT_STAGGER, m_iQueuedStaggerType );

				GetPlayerAnimState()->ClearAccumulatedMotion();

				m_staggerTimer.Start( ZombieMaxStaggerDuration.GetFloat() );

				m_iQueuedStaggerType = -1;
			}
		}
	}
	else
	{
		m_iQueuedStaggerType = -1;
	}
}



//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdatePounce( void )
{
	if ( IsOnASurvivorTeam() )
	{
		// Check queued pounces
		if ( m_queuedPounceTime > 0.0f && m_queuedPounceTime < gpGlobals->curtime )
		{
			CTerrorPlayer *hunter = m_queuedPounceHunter;
			if ( hunter && hunter->IsA( ZOMBIE_HUNTER ) && hunter->IsAlive() && !hunter->IsGhost() && !IsHangingFromLedge() )
			{
				if ( hunter->GetPounceVictim() == NULL && !hunter->IsStaggering() )
				{
					OnShovedByLunge( hunter, false );
					if ( hunter->IsAlive() && !hunter->IsStaggering() )	// this handles us bashing the hunter in OnShovedByLunge (he can be shoved or killed there)
					{
						hunter->OnPouncedOnSurvivor( this );
					}
				}
			}

			// Clear out the queued pounce
			m_queuedPounceHunter = NULL;
			m_queuedPounceTime = 0.0f;
		}
	}

	CTerrorPlayer *victim = GetPounceVictim();

	if ( IsPounceVictim() )
	{
		SetMoveType( MOVETYPE_WALK );
	}

	// Hunters growl if they are crouched and can pounce
	if ( IsAlive() && IsA( ZOMBIE_HUNTER ) )
	{
		if ( victim )
		{
			if ( m_vocalizeTimer.IsElapsed() )
			{
				if ( m_isPouncedOnVictim )
				{
					Vocalize( "HunterZombie.Pounce.shred");
				}
				else
				{
					Vocalize( "HunterZombie.Warn", RandomFloat( 3.0f, 4.5f ) );
				}
			}
		}
		else if ( ( m_nButtons & IN_DUCK ) && !IsGhost() && !IsPouncing() && !victim )
		{
			bool foundTarget = false;

			if ( HasEverSeenThreat() && GetTimeSinceThreatSeen() < 1.0f )
			{
				const float BestDot = 0.8f;
				const float BestRange = ZombiePounceSilenceRange.GetFloat();

				Vector forward;
				AngleVectors( EyeAngles(), &forward );

				for ( int i=0; i<m_threats.Count(); ++i )
				{
					CBaseCombatCharacter *threat = m_threats[i];
					if ( !threat || threat->GetTeamNumber() != TEAM_SURVIVOR || !threat->IsAlive() )
						continue;

					Vector closestPos;
					Vector start = EyePosition();
					Vector end = start + forward * 100.0f;
					Vector testPos;
					CalcClosestPointOnLineSegment( threat->WorldSpaceCenter(), start, end, testPos );

					start = threat->GetAbsOrigin();
					end = start;
					end.z += threat->CollisionProp()->OBBMaxs().z;
					CalcClosestPointOnLineSegment( testPos, start, end, closestPos );

					Vector to = closestPos - EyePosition();
					float range = to.NormalizeInPlace();

					if ( range > BestRange )
					{
						// too far away
						continue;
					}

					if ( to.Dot( forward ) < BestDot )
					{
						// too far to the side
						continue;
					}

					foundTarget = true;
					break;
				}
			}

			if ( foundTarget && (m_vocalizeTimer.IsElapsed() || m_pounceTargetTimer.IsElapsed()) )
			{
				float time = RandomFloat( 3.0f, 4.5f );
				Vocalize( "HunterZombie.Warn", time, time ); // sssh, I hear a hunter!
				m_pounceTargetTimer.Start( m_vocalizeTimer.GetRemainingTime() );
			}
			else if ( m_vocalizeTimer.IsElapsed() )
			{
				float time = RandomFloat( 2.0f, 3.5f );
				Vocalize( "HunterZombie.Growl", time, time ); // sssh, I hear a hunter!
			}
		}
	}


	if ( !victim )
	{
		if ( m_isPouncedOnVictim )
		{
			// was pouncing, but no victim.  he disconnected?
			OnPounceEnded();
		}
		return;
	}

	if ( GetMoveType() == MOVETYPE_NOCLIP )
	{
		OnPounceEnded();
		return;
	}

	// Stick to our victim
	Vector theirOrigin = victim->GetAbsOrigin();
	Vector ourOrigin = GetAbsOrigin();
	Vector delta = ourOrigin - theirOrigin;
	delta *= 0.8f;
	ourOrigin = theirOrigin + delta;
	SetAbsOrigin( ourOrigin );

	SetAbsVelocity( vec3_origin );

	victim->OnKnockedDown( KNOCKDOWN_POUNCE );

	if ( !m_pounceDamageTimer.IsElapsed() )
	{
		return;
	}

	Vector attackVector = Weapon_ShootPosition() - victim->EyePosition();
	if ( attackVector.AsVector2D().IsLengthGreaterThan( 100.0f ) )
	{
		OnPounceEnded();
		return;
	}

	m_pounceDamageTimer.Start( ZombiePounceDamageInterval.GetFloat() );

	bool victimWasIncap = victim->IsIncapacitated();

	float damage = ZombiePounceDamage.GetFloat();
	switch ( GetDifficulty() )
	{
	case DIFFICULTY_HARD:
		damage *= 2.0f;
		break;

	case DIFFICULTY_IMPOSSIBLE:
		damage *= 3.0f;
		break;

	default:
		break;
	}

	if ( victim->IsIncapacitated() )
	{
		damage *= SurvivorIncapacitatedHealth.GetFloat() / victim->GetMaxHealth();
	}
	CTakeDamageInfo damageInfo( this, this, damage, DMG_CLUB );
	CalculateMeleeDamageForce( &damageInfo, attackVector, Weapon_ShootPosition() );
	victim->TakeDamage( damageInfo ); 

	if ( victimWasIncap != victim->IsIncapacitated() )
	{
		victim->m_vocalizeTimer.Start( 2.0f );
	}

	trace_t trace;
	const float rayLength = 80.0f;
	Vector forward;
	EyeVectors( &forward );
	forward.NormalizeInPlace();
	forward.z -= 0.2f;
	UTIL_TraceLine( EyePosition(), EyePosition() + forward * rayLength, MASK_SHOT, this, COLLISION_GROUP_NONE, &trace );
	if ( trace.m_pEnt == victim )
	{
		CDisablePredictionFiltering sendToHunter;
		UTIL_BloodDecalTrace( &trace, victim->BloodColor() );

		// This puts some spray coming off of where the trace hit
		CEffectData	data;
		data.m_vOrigin = trace.endpos;
		data.m_vNormal = forward * -1;
		data.m_nEntIndex = trace.m_pEnt ?  trace.m_pEnt->entindex() : 0;
		data.m_flMagnitude = 20.0f;
		DispatchEffect( "csblood", data );
	}

	BloodyHands_Increment();

	QueueScreenBloodSplatter( 1, 0 ); // blood splatters for me
	victim->QueueScreenBloodSplatter( 1, 0 ); // blood splatters for him

	if ( !victim->IsAlive() || victim->IsHangingFromLedge() )
	{
		BloodyHands_SetToMax();
		OnPounceEnded();
	}
}

void CTerrorPlayer::UpdateLeap( void )
{
	if ( IsJockeyVictim() && !IsHangingFromLedge() )
	{
		SetMoveType( MOVETYPE_WALK );
	}

	if ( IsJockeyAttacker() )
	{
		CTerrorPlayer *pVictim = GetJockeyVictim();

		if ( pVictim->IsIncapacitated() )
		{
			OnRideEnded();
			return;
		}

		// Stick to our victim
		Vector theirOrigin = pVictim->GetAbsOrigin();
		Vector ourOrigin = GetAbsOrigin();

		if ( m_specialAttachTimer.HasStarted() && !m_specialAttachTimer.IsElapsed() )
		{
			// Blend onto the victim
			float fInterpAmount = m_fSpecialAttachTime == 0.0f ? 1.0f : 1.0f - ( m_specialAttachTimer.GetRemainingTime() / m_fSpecialAttachTime );
			ourOrigin = ourOrigin + ( ( theirOrigin - ourOrigin ) * fInterpAmount );
			SetAbsOrigin( ourOrigin );

			if ( m_bSpecialFirmAttach )
				m_bSpecialFirmAttach = false;
		}
		else
		{
			if ( !m_bSpecialFirmAttach )
			{
				m_bSpecialFirmAttach = true;

				SetAbsOrigin( theirOrigin );

				SetParent( pVictim );
				SetMoveType ( MOVETYPE_NONE );
			}
		}

		// Update our wavers
		float fStaggerSpeed = ZombieJockeyStaggerSpeed.GetFloat();
		float fBlendSpeed = ZombieJockeySpeedBlend.GetFloat();

		m_jockeyStaggerValues.x += RandomFloat( fStaggerSpeed, fStaggerSpeed * 2.0f ) * gpGlobals->frametime;
		m_jockeyStaggerValues.y += RandomFloat( fStaggerSpeed, fStaggerSpeed * 2.0f ) * gpGlobals->frametime;
		m_jockeyStaggerValues.z += RandomFloat( fBlendSpeed, fBlendSpeed * 2.0f ) * gpGlobals->frametime;

		// Apply damage if it's time
		if ( m_rideDamageTimer.IsElapsed() )
		{
			bool bVictimWasIncap = pVictim->IsIncapacitated();

			float damage = ZombieJockeyRideDamage.GetFloat();
			switch ( GetDifficulty() )
			{
				case DIFFICULTY_HARD:			damage *= 2.0f;	 break;
				case DIFFICULTY_IMPOSSIBLE:		damage *= 3.0f;	 break;
				default: break;
			}

			if ( pVictim->IsIncapacitated() )
			{
				damage *= SurvivorIncapacitatedHealth.GetFloat() / pVictim->GetMaxHealth();
			}

			Vector vAttackVector = Weapon_ShootPosition() - pVictim->EyePosition();

			CTakeDamageInfo damageInfo( this, this, damage, DMG_CLUB );
			CalculateMeleeDamageForce( &damageInfo, vAttackVector , Weapon_ShootPosition() );
			pVictim->TakeDamage( damageInfo ); 

			if ( bVictimWasIncap != pVictim->IsIncapacitated() )
			{
				pVictim->m_vocalizeTimer.Start( 2.0f );
			}

			// Restart the timer for the next damage tick
			m_rideDamageTimer.Start( ZombieJockeyRideDamageInterval.GetFloat() );
		}
	}
	else if ( IsAlive() && IsA( ZOMBIE_JOCKEY ) && !IsGhost() )
	{
		if ( m_vocalizeTimer.IsElapsed() )			
		{
			float time = RandomFloat( 2.0f, 3.5f );
			Vocalize( "JockeyZombie.Recognize", time, time );
		}
	}
}


void CTerrorPlayer::UpdatePound( void )
{
	if( m_queuedPummelVictim.Get() != NULL )
	{
		assert( GetTeamNumber() == TEAM_ZOMBIE );

		// I have a survivor queued up that I should beat on.
		// Wait until I'm done staggering from the impact.
		if( m_flQueuedPummelTime == -1.0f )
		{
			if( IsStaggering() )
			{
				// Still staggering.
				return;
			}
		}
		else if( gpGlobals->curtime < m_flQueuedPummelTime)
		{
			return;
		}

		CTerrorPlayer *pVictim = GetQueuedPummelVictim();

		// always dequeue the pummel victim and clear FL_FROZEN, which is now set in the interim time between
		// charge and pummel ( whenever we set a queued pummel victim )
		RemoveFlag( FL_FROZEN );
		QueuePummelVictim( NULL );

		if( !pVictim->IsAlive() || !IsAlive() )
		{
			// One of us died.
			return;
		}

		// Get started!
		OnStartPummelingSurvivor( pVictim );
		DoAnimationEvent( PLAYERANIMEVENT_CHARGER_POUND );
		pVictim->DoAnimationEvent( PLAYERANIMEVENT_CHARGER_POUNDED_ME );
		EmitSound( "ChargerZombie.VocalizePummel" );
		ForceExternalView( 5.0f );
		return;
	}

	CTerrorPlayer *pAttacker = GetPummelAttacker();

	if ( pAttacker == NULL )
	{
		return;
	}

	// Stick to our victim
	Vector theirOrigin = pAttacker->GetAbsOrigin();
	Vector ourOrigin = GetAbsOrigin();
	Vector delta = ourOrigin - theirOrigin;
	delta *= 0.8f;
	ourOrigin = theirOrigin + delta;

	SetAbsOrigin( ourOrigin );

	// This used to be done physically, but better to have them move through an obstacle than it
	// is for them to not line up properly.
#if 0
	if ( !(ourOrigin - GetAbsOrigin()).IsZero() )
	{
		trace_t trace;
		CTraceFilterSimple filter( victim, COLLISION_GROUP_PLAYER_MOVEMENT );
		UTIL_TraceEntity( this, ourOrigin, ourOrigin, PlayerSolidMask(), &filter, &trace );
		if ( trace.fraction == 1.0f )
		{
			SetAbsOrigin( trace.endpos );
		}
		else
		{
			UTIL_TraceEntity( this, GetAbsOrigin(), ourOrigin, PlayerSolidMask(), &filter, &trace );
			if ( trace.fraction > 0.0f )
			{
				SetAbsOrigin( trace.endpos );
			}
		}
	}
#endif

	SetAbsVelocity( vec3_origin );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateCarryingSomeone( void )
{
	CTerrorPlayer *pVictim = GetCarryVictim();
	
	if ( pVictim )
	{
		// Stick to our victim
		Vector theirOrigin = pVictim->GetAbsOrigin();
		Vector ourOrigin = GetAbsOrigin();

		if ( m_specialAttachTimer.HasStarted() && !m_specialAttachTimer.IsElapsed() )
		{
			// Blend them onto us
			float fInterpAmount = m_fSpecialAttachTime == 0.0f ? 1.0f : 1.0f - ( m_specialAttachTimer.GetRemainingTime() / m_fSpecialAttachTime );
			theirOrigin = theirOrigin + ( ( ourOrigin - theirOrigin ) * fInterpAmount );
			pVictim->SetAbsOrigin( theirOrigin );

			if ( m_bSpecialFirmAttach )
				m_bSpecialFirmAttach = false;
		}
		else
		{
			if ( !m_bSpecialFirmAttach )
			{
				m_bSpecialFirmAttach = true;

				pVictim->SetAbsOrigin( ourOrigin );

				pVictim->SetParent( this );
				pVictim->SetMoveType ( MOVETYPE_NONE );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateDraggingSomeone( void )
{
	// Call Stop Dragging if it is a peaceful goodbye, or just clear the handle if something went horribly wrong
	// and we can't trust talking to them any more.
	CTerrorPlayer *dragTarget = m_dragTarget.Get();
	if ( dragTarget == NULL )
	{
		// They could disconnect or something.
		m_dragTarget.Set( NULL );
		return;
	}

	if ( dragTarget->m_dragOwner != this )
	{
		// Safety for someone yoinking, or something weird happening on their side to clear us
		m_dragTarget.Set( NULL );
		return;
	}

	if ( !dragTarget->IsAlive() )
	{
		// They died while being dragged
		StopDragging();
		return;
	}

	if ( !dragTarget->IsIncapacitatedOnGround() )
	{
		StopDragging();
		return;
	}

	if ( !IsAlive() )
	{
		// Died trying to save them
		StopDragging();
		return;
	}

	if ( IsIncapacitated() )
	{
		// Went down trying to save them
		StopDragging();
		return;
	}

	if ( GetGroundEntity() == NULL || GetMoveType() == MOVETYPE_LADDER || !IsAbleToMove() || IsImmobilized() )
	{
		// If I jump, fall, get shoved, or get hulked, I let go.
		StopDragging();
		return;
	}

	if ( SurvivorReviveContinuousFire.GetBool() && SurvivorReviveAfterDrag.GetBool() )
	{
		// If we stop moving and we're in hold-button-to-revive/drag mode, switch to reviving
		if ( (m_nButtons & (IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT | IN_JUMP)) == 0 && GetAbsOrigin().IsZero() )
		{
			StartReviving( dragTarget );
			return;
		}
	}

	if ( SurvivorDragContinuousFire.GetBool() )
	{
		// If we let go of the drag key, stop dragging
		if ( (m_nButtons & DRAG_KEY_MASK) == 0 )
		{
			StopDragging();
			return;
		}
	}

	// Otherwise, we do nothing actively.  We just move, and they will follow.
}

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateBeingDragged( void )
{
	if ( !IsIncapacitatedOnGround() || m_dragOwner.Get() == NULL )
	{
		// They could disconnect or something.
		StopBeingDragged();
		return;
	}

// 	FOR_EACH_LL(m_dragPath, it)
// 	{
// 		NDebugOverlay::Box(m_dragPath[it], Vector(-2,-2,-2), Vector(2,2,2), 255, 0, 0, 100, 0.1f);
// 	}
// 
// 	NDebugOverlay::Box( m_dragOwnerLastPosition, Vector(-3,-3,-3), Vector(3,3,3), 0, 255, 0, 200, 0.1f);
// 
// 	engine->Con_NPrintf( 1, "%d", m_dragPath.Count() );

	if ( m_dragOwner.Get()->GetAbsOrigin() != m_dragOwnerLastPosition )
	{
		// They took a step, so we'll follow a step
		Vector nextStep = m_dragPath[ m_dragPath.Head() ];
		m_dragPath.Remove( m_dragPath.Head() );
		m_dragPath.AddToTail( m_dragOwner.Get()->GetAbsOrigin() );

		SetAbsOrigin( nextStep );
		m_dragOwnerLastPosition = m_dragOwner.Get()->GetAbsOrigin();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateCrawling( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateFXVolume( void )
{
	CFogController *pFogController = NULL;
	CPostProcessController *pPostProcessController = NULL;
	CColorCorrection* pColorCorrectionEnt = NULL;

	Vector eyePos;
	CBaseEntity *pViewEntity = GetViewEntity();
	if ( pViewEntity )
	{
		eyePos = pViewEntity->GetAbsOrigin();
	}
	else
	{
		eyePos = EyePosition();
	}

	CFogVolume *pFogVolume = CFogVolume::FindFogVolumeForPosition( eyePos );
	if ( pFogVolume )
	{
		pFogController = pFogVolume->GetFogController();
		pPostProcessController = pFogVolume->GetPostProcessController();
		pColorCorrectionEnt = pFogVolume->GetColorCorrectionController();

		if ( !pFogController )
		{
			pFogController = FogSystem()->GetMasterFogController();
		}

		if ( !pPostProcessController )
		{
			pPostProcessController = PostProcessSystem()->GetMasterPostProcessController();
		}

		if ( !pColorCorrectionEnt )
		{
			pColorCorrectionEnt = ColorCorrectionSystem()->GetMasterColorCorrection();
		}
	}
	else if ( TheFogVolumes.Count() > 0 )
	{
		// If we're not in a fog volume, clear our fog volume, if the map has any.
		// This will get us back to using the master fog controller.
		pFogController = FogSystem()->GetMasterFogController();
		pPostProcessController = PostProcessSystem()->GetMasterPostProcessController();
		pColorCorrectionEnt = ColorCorrectionSystem()->GetMasterColorCorrection();
	}

	if ( pFogController && m_PlayerFog.m_hCtrl.Get() != pFogController )
	{
		m_PlayerFog.m_hCtrl.Set( pFogController );
		if ( ZombieDebugFog.GetBool() )
		{
			DevMsg( "%s entering fog %s\n", GetPlayerName(), pFogVolume ? pFogVolume->GetFogControllerName() : "master volume" );
		}
	}

	if ( pPostProcessController )
	{
		m_hPostProcessCtrl.Set( pPostProcessController );
	}

	if ( pColorCorrectionEnt )
	{
		m_hColorCorrectionCtrl.Set( pColorCorrectionEnt );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Emit OnSound() events into NextBot framework 
 */
void CTerrorPlayer::UpdateSoundPropagation( void )
{
	if ( !m_propagateSoundTimer.IsElapsed() )
	{
		return;
	}

	const float interval = 0.25f;
	m_propagateSoundTimer.Start( interval );

	bool isNoisy = false;

	// gunfire
	if ( GetTimeSinceLastFiredWeapon() < 1.0f )
	{
		isNoisy = true;
	}

	// running footfalls
	const float runningTime = 2.0f;
	if ( IsRunning() && GetRunningTime() > runningTime )
	{
		isNoisy = true;
	}

	if ( isNoisy )
	{
		TheNextBots().OnSound( this, WorldSpaceCenter(), NULL );
	}
}

void CTerrorPlayer::UpdateBloodSpatters( void )
{
	if ( m_queuedBloodSplatters || m_queuedMeleeSlashBloodSplatters || m_queuedMeleeClubBloodSplatters || m_queuedMudSplatters )
	{
		CRecipientFilter filter;
		filter.MakeReliable();
		filter.AddRecipient( this );
		for( int i=1; i <= gpGlobals->maxClients; ++i )
		{
			CBasePlayer *player = UTIL_PlayerByIndex( i );
			if ( !player || player == this )
				continue;

			if ( player->GetObserverMode() == OBS_MODE_IN_EYE && player->GetObserverTarget() == this )
			{
				filter.AddRecipient( player );
			}
		}

		if ( m_queuedBloodSplatters )
		{
			UserMessageBegin( filter, "Splatter" );
				WRITE_BYTE( m_queuedBloodSplatters );
			MessageEnd();
			m_queuedBloodSplatters = 0;
		}

		if ( m_queuedMeleeSlashBloodSplatters )
		{
			UserMessageBegin( filter, "MeleeSlashSplatter" );
				WRITE_BYTE( m_queuedMeleeSlashBloodSplatters );
			MessageEnd();
			m_queuedMeleeSlashBloodSplatters = 0;
		}		

		if ( m_queuedMeleeClubBloodSplatters )
		{
			UserMessageBegin( filter, "MeleeClubSplatter" );
			WRITE_BYTE( m_queuedMeleeClubBloodSplatters );
			MessageEnd();
			m_queuedMeleeClubBloodSplatters = 0;
		}		

		if ( m_queuedMudSplatters )
		{
			UserMessageBegin( filter, "MudSplatter" );
			WRITE_BYTE( m_queuedMudSplatters );
			MessageEnd();
			m_queuedMudSplatters = 0;
		}		
	}
}

				
void CTerrorPlayer::UpdateBeingOnFire( void )
{
	if ( IsOnFire() )
	{
		// If I'm underwater, extinguish flames.
		if ( GetWaterLevel() > WL_NotInWater )
		{
			// kill any flames on us
			Extinguish();
			m_burnPercent = 0.0f;	
		}
		else // Burn my flesh!
		{
			float burn = m_burnPercent;
			burn += BurnRate.GetFloat();
			burn = MIN( burn, BurnMax.GetFloat() );

			m_burnPercent = burn;

			float bbq = m_bbqPercent;
			bbq -= BBQRate.GetFloat();
			bbq = MAX( bbq, BBQMin.GetFloat() );

			m_bbqPercent = bbq;
		}
	}
}

void CTerrorPlayer::UpdateWeaponEquipage( void )
{
	CTerrorWeapon *weapon = assert_cast< CTerrorWeapon * >( GetActiveWeapon() );
	if ( weapon )
	{
		if ( l4d_show_weaponequip.GetBool() )
		{
			int nWeaponCount = WeaponCount();
			for ( int iWeapon = 0; iWeapon < nWeaponCount; ++iWeapon )
			{
				CBaseCombatWeapon *pWeapon = GetWeapon( iWeapon );
				if ( !pWeapon )
					continue;

				Msg ( "%s weapon %d: %s", GetCharacterDisplayName(), iWeapon, pWeapon->GetPrintName() );

				if ( weapon == pWeapon )
					Msg( ", IsActive" );

				if ( pWeapon->IsWeaponVisible() )
					Msg ( ", IsVisible" );

				if ( pWeapon->CanDeploy() )
					Msg( ", CanDeploy" );

				if ( pWeapon->IsDormant() )
					Msg( ", Dormant" );

				Msg( "\n" );
			}
		}

		if ( !weapon->IsWeaponVisible() && weapon->CanDeploy() )
		{
			weapon->Deploy();
		}
		else if ( weapon->IsWeaponVisible() && !weapon->CanDeploy() )
		{
			weapon->Holster( NULL );
		}
		else if ( !weapon->IsWeaponVisible() )
		{
			if ( weapon->GetWeaponID() != WEAPON_PISTOL )
			{
				if ( IsIncapacitated() )
				{
					// If we've somehow got a non-pistol out and we're incap, switch to a pistol.
					CTerrorWeapon *pPistol = GetTerrorWeapon( WEAPON_PISTOL );
					if( !pPistol )
					{
						pPistol = GetTerrorWeapon( WEAPON_PISTOL_MAGNUM );
					}

					if ( pPistol && pPistol->CanDeploy() )
					{
						Weapon_Switch( pPistol );
					}	
				}
				else
				{
					SwitchToNextBestWeapon( weapon );
				}		
			}
		}
	}
	else if ( !IsJockeyVictim() )  // don't try to equip a weapon while ridden
	{
		// Try to equip a new weapon...
		bool switchSuccessful = SwitchToNextBestWeapon( NULL );
		if ( !switchSuccessful )
		{
			// One way to get here is by being incapped with a NULL active weapon (a thrown grenade)
			// The rifle will fail to deploy in SwitchToNextBestWeapon, so we will try the secondary weapon here.
			CBaseCombatWeapon *pWeapon = Weapon_GetSlot( WEAPON_SLOT_SECONDARY );
			if ( pWeapon && pWeapon->CanDeploy() )
			{
				Weapon_Switch( pWeapon );
			}
		}
	}

	// Carried props should never be holstered (except when climbing ladders) - they're either equipped or dropped.
	// This hammer forces the carried prop to be dropped if it's ever in the player's inventory but not the active weapon.
	CBaseCombatWeapon *pCarriedProp = Weapon_GetSlot( WEAPON_SLOT_CARRIED_PROP );
	if ( pCarriedProp && pCarriedProp != weapon )
	{
		DropWeapon( pCarriedProp, true );
	}
}

void CTerrorPlayer::UpdateSpeechFriendlyFire( void ) // say a friendly fire line if appropriate
{
	if ( m_friendlyFireDelayTimer.HasStarted() && m_friendlyFireDelayTimer.IsElapsed() )
	{
		m_friendlyFireDelayTimer.Invalidate();

		// Response rules can't handle more than one damage type at a time.
		// Check for the specific damage types that we're interested in.
		const char *pDamageType = "DMG_GENERIC";
		if ( m_friendlyFireDamageType & DMG_BULLET )
		{
			pDamageType = "DMG_BULLET";
		}
		else if ( m_friendlyFireDamageType & DMG_BLAST )
		{
			pDamageType = "DMG_BLAST";
		}
		else if ( m_friendlyFireDamageType & DMG_BURN )
		{
			pDamageType = "DMG_BURN";
		}

		const char *pSubject = SurvivorCharacterName( m_friendlyFireAttacker );
		const char *pModifiers = UTIL_VarArgs( "Subject:%s,DamageType:%s,Weapon:%s", pSubject, pDamageType, m_friendlyFireWeaponName );

		SpeakIfAllowed( "PlayerFriendlyFire", SPEECH_PRIORITY_NORMAL, pModifiers );
	}
}

#define L4D_SURVIVOR_IDLE_SPEECH_INTERVAL 10
#define L4D_SURVIVOR_REMARK_SPEECH_INTERVAL 1.0f // the average interval between any one given character's tlk_remark polls. (since there are four characters, someone or other is polling every 0.25f)

ConVar chet_debug_idle( "chet_debug_idle", "0", FCVAR_ARCHIVE | FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY , "If set one, many debug prints to help track down the TLK_IDLE issue. Set two for super verbose info" );
float CTerrorPlayer::sm_fNextRemarkPollTime;
SurvivorCharacterType CTerrorPlayer::sm_nNextRemarkPollCharacter;
void CTerrorPlayer::UpdateSpeechIdle( void ) RESTRICT // idle speech if appropriate
{
	// should we remark?
	if ( gpGlobals->curtime > sm_fNextRemarkPollTime && 
		 ( GetCharacter() == sm_nNextRemarkPollCharacter ||
		   GetPlayerByCharacter( sm_nNextRemarkPollCharacter ) == NULL )
		)
	{
		sm_fNextRemarkPollTime = gpGlobals->curtime + L4D_SURVIVOR_REMARK_SPEECH_INTERVAL / NUM_SURVIVOR_CHARACTERS;
		sm_nNextRemarkPollCharacter = (SurvivorCharacterType) ((sm_nNextRemarkPollCharacter + 1) % NUM_SURVIVOR_CHARACTERS);
		if ( UpdateSpeechRemarkUponWorld() ) // if we TLK_REMARK, no need to idle...
		{
			if (chet_debug_idle.GetBool())
			{
				Msg("TLK_IDLE: %s is remarking; will not idle\n", SurvivorCharacterName(GetCharacter()) );
			}
			return; // if we TLK_REMARK, no need to idle...
		}
	}
	
	if ( AI_TalkIdleEnabled.GetBool() )
	{
		if (chet_debug_idle.GetInt() == 2)
		{
			Msg("TLK_IDLE: %s : vocalizetimer(%d), timeToNextVoc(%.1f)\n",
				SurvivorCharacterName(GetCharacter()), m_vocalizeTimer.IsElapsed(), m_fNextIdleVocalizeTime - gpGlobals->curtime);
		}
		if ( m_vocalizeTimer.IsElapsed()  &&
			 gpGlobals->curtime > m_fNextIdleVocalizeTime )
		{
			if (chet_debug_idle.GetBool())
			{
				Msg("TLK_IDLE: %s will SpeakIfAllowed\n", SurvivorCharacterName(GetCharacter()) );
			}	
			SpeakIfAllowed( "TLK_IDLE", SPEECH_PRIORITY_LOW );
			m_fNextIdleVocalizeTime = gpGlobals->curtime + L4D_SURVIVOR_IDLE_SPEECH_INTERVAL + RandomFloat(-2,2);
		}
	}
}

#include "inforemarkable.h"
ConVar rr_remarkable_world_entities_replay_limit( "rr_remarkable_world_entities_replay_limit", "1", FCVAR_CHEAT, "TLK_REMARKs will be dispatched no more than this many times for any given info_remarkable" );
ConVar rr_remarkable_maxdist( "rr_remarkable_maxdist", "1500", FCVAR_CHEAT, "info_remarkables more distant than this from a player will not even be tested to see if a rule matches them." );
bool CTerrorPlayer::UpdateSpeechRemarkUponWorld( void ) RESTRICT
{
	VPROF("CTerrorPlayer::UpdateSpeechRemark");
	// don't remark if the team is frozen (if we're spawning into the safe room)
	if ( TheDirector->GetSessionManager()->IsTeamFrozen() )
		return false;

	// this is somewhat hokey 12am logic -- we're going to iterate over all 
	// the remarkables and ask each of them if they're in sight. It's better
	// to do this the other way (ie the entities would know when they're being
	// looked at) but we don't seem to have a function for that yet. 
	CInfoRemarkable::tRemarkableList *pList = CInfoRemarkable::GetListOfAllThatIsRemarkable();
	const int remarkLimit = rr_remarkable_world_entities_replay_limit.GetInt();
	const float remarkMaxDistSq = rr_remarkable_maxdist.GetFloat() * rr_remarkable_maxdist.GetFloat();
	for ( int i = pList->Head(); pList->IsValidIndex(i); i = pList->Next(i) )
	{
		CInfoRemarkable * RESTRICT remarkable = pList->Element(i);
		float flDistToSqr = (remarkable->GetAbsOrigin() - GetAbsOrigin()).LengthSqr();
 		if ( remarkable->m_iTimesRemarkedUpon < remarkLimit &&
			 flDistToSqr <= remarkMaxDistSq					&&
			 IsInFieldOfView( remarkable )					&&
			 IsLineOfSightClear( remarkable, IGNORE_ACTORS ) )
		{
			// remark upon it
			const char *pModifiers = UTIL_VarArgs( "Subject:%s,Distance:%f", remarkable->GetRemarkContext(), FastSqrtEst(flDistToSqr) );

			if ( SpeakIfAllowed( "TLK_REMARK", SPEECH_PRIORITY_LOW, pModifiers ) )
			{
				remarkable->m_iTimesRemarkedUpon += 1;
				return true;
			}
		}
	}

	// if down here, there was nothing to remark upon.
	return false;
}

void CTerrorPlayer::UpdateTrackingWhoPushedMeOffALedge( void )
{
	// If we're pushed into a ledge grab, he got his credit.  We're done tracking him.
	if ( IsHangingFromLedge() && m_pusher.Get() != NULL )
	{
		m_pusher = NULL;
	}
	else if ( GetGroundEntity() == NULL && m_pusher.Get() != NULL )
	{
		if ( m_pushedTimer.GetRemainingTime() < 2.0f )
		{
			m_pushedTimer.Start( 2.0f );
		}
	}
	else if (GetGroundEntity() != NULL && m_pusher.Get() != NULL && m_pushedTimer.IsElapsed() )
	{
		m_pusher = NULL;
	}
}


void CTerrorPlayer::UpdateFallingFromLedge( void )
{
	if ( m_isFallingFromLedge && (GetGroundEntity() != NULL || GetAbsVelocity().z >= 0.0f) )
	{
		SetAbsVelocity( vec3_origin );
		CBaseEntity *entityToBlame = GetContainingEntity(INDEXENT(0));
		if ( GetRecentPullPlayer() )
			entityToBlame = GetRecentPullPlayer();// Give the smoker the final kill credit for pulling us off.
		TakeDamage( CTakeDamageInfo( entityToBlame, entityToBlame, 1, DMG_FALL ) );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateNoiseLevel( void )
{
	// Glow for zombies when I am IT or dominated
	if ( IsAlive() && ( IsIT() || IsDominatedBySpecialInfected() ) )
	{
		// Keep noise going so we glow
		if ( GetNoiseLevel() < ZombieNoiseLevelMax.GetFloat() * 0.75f )
		{
			CreateNoise( ZombieNoiseLevelVocalize.GetFloat() );
		}
	}

	// // Handle display of noise level if necessary:
	if ( !ZombieNoiseLevelDisplay.GetBool() )
		return;

	float noiseLevel = GetNoiseLevel();
	if ( !noiseLevel )
		return;

	Vector displayPos = GetAbsOrigin() + Vector(0,0,40);
	char noiseText[20];
	float holdTime = ZombieNoiseLevelHoldTime.GetFloat();
	float totalTime = gpGlobals->curtime - m_noiseLevelTime;
	float noiseCountdown = clamp( holdTime - totalTime, 0.0f, holdTime );
	Q_snprintf(noiseText, sizeof(noiseText), "%.1f (%.1f)", noiseLevel, noiseCountdown );
	NDebugOverlay::Text(displayPos, noiseText, false, 0.0f);
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::UpdateHangingFromTongue( void )
{
	if ( IsHangingFromTongue() )	// hanging from a ledge, or at the smoker
	{
		if ( m_painSurpressionTimer.IsElapsed() && GetTongueOwner() )
		{
			m_painSurpressionTimer.Start( RandomFloat( 1.0f, 2.0f ) );
			SpeakIfAllowed( "PlayerChoke", SPEECH_PRIORITY_NORMAL );
		}

		if ( m_chokeTimer.IsElapsed() && GetTongueOwner() )
		{
			m_chokeTimer.Start( TongueChokeDamageInterval.GetFloat() );

			float damage = TongueChokeDamageAmount.GetFloat();
			switch ( GetDifficulty() )
			{
			case DIFFICULTY_HARD:
				damage *= 2.0f;
				break;

			case DIFFICULTY_IMPOSSIBLE:
				damage *= 3.0f;
				break;

			default:
				break;
			}
			TakeDamage( CTakeDamageInfo( GetTongueOwner(), GetTongueOwner(), damage, DMG_CHOKE ) );
		}
	}
	else if ( CTerrorGameRules::HasPlayerControlledZombies() && IsTongueVictim() )	// dragged but not choking yet
	{
		if ( m_tongueDragDamageTimer.IsElapsed() && GetTongueOwner() )
		{
			m_tongueDragDamageTimer.Start( TongueChokeDamageInterval.GetFloat() );

			float damage = TongueDragDamageAmount.GetFloat();

			TakeDamage( CTakeDamageInfo( GetTongueOwner(), GetTongueOwner(), damage, DMG_CHOKE ) );
		}
	}
}

extern ConVar sb_revive_friend_distance;

//--------------------------------------------------------------------------------------------------------
// Stuff PostThink does when we are incap or being revived.
void CTerrorPlayer::UpdateIncapacitatedAndRevival( void )
{
	if ( IsIncapacitated() )
	{
		// if I'm incapacitated, periodically call for help
		if ( m_callForHelpTimer.IsElapsed() && !IsBeingRevived() )
		{
			m_callForHelpTimer.Start( RandomFloat( 5.0f, 10.0f ) );
			SpeakIfAllowed( "PlayerHelp", SPEECH_PRIORITY_NORMAL );
		}

		// Fade out "Down and Beaten" music if we haven't been hurt recently
		if ( m_downAndBeatenTimer.HasStarted() && m_downAndBeatenTimer.IsElapsed() )
		{
			m_downAndBeatenTimer.Invalidate();
			GetMusic()->OnDownAndBeatenEnded();
		}

		// decay incapacitated health if the game hasn't ended and we aren't being healed
		if ( m_incapacitatedDecayTimer.IsElapsed() && !TheDirector->IsFinaleWon() && m_reviveOwner.Get() == NULL && !IsPounceVictim() )
		{
			float delta = SurvivorIncapacitatedDecayRate.GetFloat();

			LiveSurvivorCounter livingSurvivors( LiveSurvivorCounter::SKIP_INCAPACITATED );
			ForEachPlayer( livingSurvivors );
			if ( !livingSurvivors.GetCount() )
			{
				delta = SurvivorIncapacitatedHopelessDecayRate.GetFloat();
			}
			else if ( IsTongueVictim() )
			{
				// With a smoker pulling on our leg, it is harder to hold on.
				delta = SurvivorIncapacitatedTonguedDecayRate.GetFloat();
			}

			bool survivorsStillTransitioning = false;
			int survivorsTransitioning, survivorsTransitioned;
			TransitionedPlayerCount(&survivorsTransitioning, &survivorsTransitioned, TEAM_SURVIVOR);
			if ( survivorsTransitioning - survivorsTransitioned > 0 )
				survivorsStillTransitioning = true;

			CBaseEntity *entityToBlame = GetContainingEntity(INDEXENT(0));

			// Don't bleed if there are players that haven't loaded yet.  Otherwise, you could die before they appear.
			if ( !survivorsStillTransitioning )
			{
				TakeDamage( CTakeDamageInfo( entityToBlame, entityToBlame, delta, DMG_POISON ) );
			}

			if ( IsTongueVictim() )
				GetTongueOwner()->AddSurvivorDamage( delta, false, GetCharacter() );// Smoker gets credit for the draining damage.

			m_incapacitatedDecayTimer.Start( INCAPACITATED_DECAY_INTERVAL );
			GetIntensity()->InhibitDecay( INCAPACITATED_DECAY_INTERVAL );
		}

		if ( IsAlive() && !m_bleedingOutActive && GetHealth() < 10.0f * SurvivorIncapacitatedDecayRate.GetFloat() / INCAPACITATED_DECAY_INTERVAL )
		{
			m_bleedingOutActive = true;
			if ( IsHangingFromLedge() )
			{
				GetMusic()->OnLedgeHangBleedingOut();
			}
			else
			{
				GetMusic()->OnBleedingOut();
			}
		}

		// Allow ledge hangers to revive themselves
		if ( m_reviveTarget.Get() == this )
		{
			if ( m_reviveTimer.IsElapsed() )
			{
				OnRevived();
			}
		}

		// Bleed out particle system
		if ( !m_hasIncapBloodPool && m_incapacitatedTimer.GetElapsedTime() > 1.5f )
		{
			if ( GetAbsVelocity().IsLengthLessThan( 10.0f ) )
			{
				// if we stopped, don't keep checking for flat ground if there isn't any
				m_hasIncapBloodPool = true;

				Vector bleedSpot = GetAbsOrigin();
				QAngle bleedAngles;

				const float flatGroundRadius = 48.0f;
				if ( UTIL_IsGroundLevel( flatGroundRadius, bleedSpot, VEC_DUCK_HULL_MAX.z, MASK_SOLID_BRUSHONLY, this ) )
				{
					trace_t trace;
					UTIL_TraceLine( bleedSpot, bleedSpot + Vector(0,0,-75), MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_DEBRIS, &trace );
					if ( trace.fraction < 1.0f && !trace.startsolid )
					{
						if ( trace.m_pEnt && !trace.m_pEnt->ClassMatches( "prop_*" ) )
						{
							Vector groundBelowUs = trace.endpos;
							VectorAngles( Vector (trace.plane.normal.x, trace.plane.normal.z, -trace.plane.normal.y), bleedAngles );
							CDisablePredictionFiltering sendToSurvivor;
							DispatchParticleEffect( "blood_incapacitated", groundBelowUs, bleedAngles, this );
						}
					}
				}
			}
		}
	}
	else if ( m_reviveTarget.Get() != NULL )
	{
		// finish revival
		if ( m_reviveTimer.IsElapsed() )
		{
			m_reviveTarget.Get()->OnRevived();
		}
		else
		{
			// revivor must hold still
			Vector forward;
			EyeVectors( &forward );	

			const float fMaxReviveRangeSqr = sb_revive_friend_distance.GetFloat() * sb_revive_friend_distance.GetFloat();
			bool bOutOfRange = false;
			if ( GetElevator() )
			{
				// in an elevator, just measure 2D distance
				Vector diff = m_reviveTarget.Get()->GetAbsOrigin() - GetAbsOrigin();
				bOutOfRange = ( diff.Length2DSqr() >  fMaxReviveRangeSqr ) && ( GetFlags() & FL_FROZEN ) == 0;
			}
			else if ( m_reviveTarget.Get()->IsHangingFromLedge() )
			{
				// Get the use point -- !!! THIS NEEDS TO MATCH WHAT'S IN SurvivorReviveFriend::GetUsePoint() !!!
				Vector vHangNormal2D( m_reviveTarget.Get()->GetHangNormal().x, m_reviveTarget.Get()->GetHangNormal().y, 0.0f );
				Vector usePoint = m_reviveTarget.Get()->GetHangPosition() + VEC_VIEW - ( vHangNormal2D * 32.0f );

				// when reviving someone who's hanging, use their hang position to determine whether you can help them up or not, also test from both eye and center position
				bOutOfRange = GetAbsOrigin().DistToSqr( usePoint ) > fMaxReviveRangeSqr && 
							  EyePosition().DistToSqr( usePoint ) > fMaxReviveRangeSqr && 
							  ( GetFlags() & FL_FROZEN ) == 0; 
			}
			else
			{
				// Get the use point -- !!! THIS NEEDS TO MATCH WHAT'S IN SurvivorReviveFriend::GetUsePoint() !!!
				Vector usePoint = m_reviveTarget->Get()->WorldSpaceCenter();

				bOutOfRange = GetAbsOrigin().DistToSqr( usePoint ) > fMaxReviveRangeSqr && 
							  EyePosition().DistToSqr( usePoint ) > fMaxReviveRangeSqr && 
							  ( GetFlags() & FL_FROZEN ) == 0;
			}

			if ( bOutOfRange )
			{
				IncapLog( "%s was moved and stops reviving %s", this, m_reviveTarget.Get() );
				StopRevivingSomeone( STOP_REVIVING_SOUND );
			}
			else if ( IsIncapacitated() )
			{
				IncapLog( "%s was incapacitated and stops reviving %s", this, m_reviveTarget.Get() );
				StopRevivingSomeone( STOP_REVIVING_SOUND );
			}
			else if ( IsFiringWeapon() )
			{
				IncapLog( "%s attacked and stops reviving %s", this, m_reviveTarget.Get() );
				StopRevivingSomeone( STOP_REVIVING_SOUND );
			}
			else if ( IsReloading() )
			{
				IncapLog( "%s reloads and stops reviving %s", this, m_reviveTarget.Get() );
				StopRevivingSomeone( STOP_REVIVING_SOUND );
			}
			else if ( IsShoving() )
			{
				IncapLog( "%s shoved and stops reviving %s", this, m_reviveTarget.Get() );
				StopRevivingSomeone( STOP_REVIVING_SOUND );
			}
			else if ( IsTongueVictim() )
			{
				IncapLog( "%s got pulled and stops reviving %s", this, m_reviveTarget.Get() );
				StopRevivingSomeone( STOP_REVIVING_SOUND );
			}
			else if ( IsPounceVictim() )
			{
				IncapLog( "%s was pounced and stops reviving %s", this, m_reviveTarget.Get() );
				StopRevivingSomeone( STOP_REVIVING_SOUND );
			}
			else if ( SurvivorReviveContinuousFire.GetBool() && (m_nButtons & REVIVE_KEY_MASK) != m_reviveKey )
			{
				IncapLog( "%s stopped holding revive key and stops reviving %s", this, m_reviveTarget.Get() );
				StopRevivingSomeone( STOP_REVIVING_SOUND );
			}
		}
	}
}

bool CTerrorPlayer::UpdateCalmAnimState( void )
{
	if ( !IsOnASurvivorTeam() )
		return false;
	
	if ( TheDirector->IsPlayingIntro() )
		return true;
	
	if (IsIncapacitated() ||
		IsGoingToDie() ||
		IsOnFumes() ||
		( m_calmInhibit.HasStarted() && !m_calmInhibit.IsElapsed() ) ||
		GetIntensity()->GetCurrent() >= SurvivorCalmIntensity.GetFloat() ||
		GetTimeSinceThreatSeen() < SurvivorCalmRecentEnemyDelay.GetFloat() )
	{
		return false;
	}
	else if ( FlashlightIsOn() && SurvivorCalmNoFlashlight.GetBool() )
	{
		InhibitCalm( 4.0f );
		return false;
	}
	else if ( m_isCoughing )
	{
		InhibitCalm( 4.0f );
		return false;
	}
	else if ( GetFOV() != GetDefaultFOV() )
	{
		InhibitCalm( 4.0f );
		return false;
	}
	else if ( GetUseEntity() != NULL )
	{
		return false;
	}
	else
	{
		return true;
	}
}

void CTerrorPlayer::UpdateImpendingCull( void )
{
	// warn about impending culls
	if ( m_isCulling )
	{
		if ( m_cullTimer.HasStarted() && m_cullTimer.IsElapsed() )
		{
			// A bot has gotten too far away in co-op.  Don't relocate him - kill him so he respawns.
			if ( IsBot() && !CTerrorGameRules::HasPlayerControlledZombies() )
			{
				gm_bBeingCulled = true;
				CommitSuicide();
				gm_bBeingCulled = false;
			}

			// too late - time to move
			if ( TheZombieManager->RelocateZombie( this ) )
			{
				CancelRangeCull();
			}
			else
			{
				m_cullTimer.Start( 0.5f ); // try again in a short time
			}
			return;
		}
	}
}

//--------------------------------------------------------------------------------------------------------
/**
* Stop iteration and return false if a player on the given team can see me
*/
class VisibleToTeamScan
{
public:
	VisibleToTeamScan( const CTerrorPlayer *me, int team )
	{
		m_me = const_cast< CTerrorPlayer* >( me );
		m_team = team;
	}

	bool operator() ( CBasePlayer *target )
	{
		if (target->IsAlive() && target->GetTeamNumber() == m_team && target->entindex() != m_me->entindex())
		{
			if ( target->IsAbleToSee( m_me, CBaseCombatCharacter::USE_FOV ) )
				return false;
		}

		return true;
	}

	CTerrorPlayer *m_me;
	int m_team;
};


//--------------------------------------------------------------------------------------------------------
class IncomingMobScan
{
public:
	IncomingMobScan( const CTerrorPlayer *me, int maxCount )
	{
		m_me = me;
		const_cast< CTerrorPlayer * >( m_me )->EyeVectors( &m_forward );
		m_eyes = const_cast< CTerrorPlayer * >( m_me )->EyePosition();
		m_area = static_cast< TerrorNavArea * >( m_me->GetLastKnownArea() );
		m_count = 0;
		m_maxCount = maxCount;
		m_minDistance = 99999.0f;
	}

	bool operator() ( CBaseCombatCharacter *target )
	{
		if ( target->IsAlive() && target->GetTeamNumber() == TEAM_ZOMBIE )
		{
			Infected *bot = target->MyInfectedPointer();
			if ( !bot )
				return true;

			//if ( !bot->IsMobRush() )
			//	return true;

			IBody *body = bot->GetBodyInterface();
			if ( body && body->IsArousal( IBody::NEUTRAL ) )
			{
				// wandering infected - skip it
				m_wanderers.AddToTail(bot);
				return true;
			}

			TerrorNavArea *infectedArea = static_cast< TerrorNavArea * >( bot->GetLastKnownArea() );
			if ( !infectedArea || !m_area || !m_area->IsCompletelyVisible( infectedArea ) )
			{
				return true;
			}

			const Vector &targetSpot = target->EyePosition();
			Vector to = targetSpot - m_eyes;

			// is it in front of me?
			if ( !m_me->IsLookingTowards( to, 0.0f ) )
			{
				// behind me - skip it
				return true;
			}

			// check range
			float range = to.Length();
			if ( range > MusicDynamicAttackCIRangeMax.GetFloat() )
			{
				// too far - skip it
				return true;
			}
			m_attackers.AddToTail(bot);
			m_minDistance = MIN( range, m_minDistance );
			++m_count;

			if ( m_count >= m_maxCount )
			{
				// We've seen enough - stop looking
				return false;
			}
		}

		return true;
	}

	inline int GetCount( void ) const
	{
		return m_count;
	}

	inline float GetRange( void ) const
	{
		return m_minDistance;
	}

	CUtlVector <Infected *> m_wanderers;
	CUtlVector <Infected *> m_attackers;

private:
	const CTerrorPlayer *m_me;
	Vector m_forward;
	Vector m_eyes;
	TerrorNavArea *m_area;
	int m_count;
	int m_maxCount;
	float m_minDistance;
	

};


//--------------------------------------------------------------------------------------------------------
class DangerousZombieScan
{
public:
	DangerousZombieScan( const CTerrorPlayer *me )
	{
		m_me = const_cast< CTerrorPlayer * >( me );
		m_me->EyeVectors( &m_forward );
	}

	bool operator() ( CBaseCombatCharacter *target )
	{
		if ( target->IsAlive() && target->GetTeamNumber() == TEAM_ZOMBIE )
		{
			INextBot *bot = target->MyNextBotPointer();
			if ( bot )
			{
				IBody *body = bot->GetBodyInterface();
				if ( body && body->IsArousal( IBody::NEUTRAL ) )
				{
					// wandering infected - skip it
					return true;
				}
			}

			const Vector &eye = const_cast< CTerrorPlayer * >( m_me )->EyePosition();
			const Vector &targetSpot = target->EyePosition();
			Vector to = targetSpot - eye;

			// is it in front of me?
			if ( !m_me->IsLookingTowards( to, 0.0f ) )
			{
				// behind me - skip it
				return true;
			}

			// check range
			if ( to.IsLengthGreaterThan( SurvivorIntensityDecayThreatRange.GetFloat() ) )
			{
				// too far - skip it
				return true;
			}

			if ( m_me->IsAbleToSee( target, CBaseCombatCharacter::DISREGARD_FOV ) )
			{
				// target is visible
				return false;
			}
		}

		return true;
	}

	CTerrorPlayer *m_me;
	Vector m_forward;
};


//--------------------------------------------------------------------------------------------------------
/**
* Update last visible timestamps of all enemies
*/
void CTerrorPlayer::CheckEnemySightings( void )
{
	VPROF_BUDGET( "CTerrorPlayer::CheckEnemySightings", "ZombieSpiky" );

	Assert ( IsAlive() );


	//---------------------------------------------------------------------------
	if ( m_zombieSightingTimer.IsElapsed() && IsOnASurvivorTeam() )
	{
		const float checkZombieVisibleInterval = 0.1f;
		m_zombieSightingTimer.Start( checkZombieVisibleInterval );

		// tests for mob attack music
		if(!GetMusic()->IsPlayingZombatMusic())
		{

			int numAttacking = TheDirector->GetTacticalServices()->GetCommonInfectedCount(CICT_ONLY_ATTACKERS);
			if(numAttacking > TheDirector->GetMusicDynamicMobSpawnSize() )
			{
				IncomingMobScan incoming( this, ZombieMobMusicSize.GetInt());
				TheNextBots().ForEachCombatCharacter( incoming );
		
				if ( ShowInfected.GetInt() > 0 )
				{
					int attackingSize = incoming.m_attackers.Count();
					DevMsg("***ATTACKING: %i\n", attackingSize);

					//int wandererSize = incoming.m_wanderers.Count();
					//DevMsg("***WANDERING: %i\n", wandererSize);

					for(int i = 0; i < incoming.m_attackers.Count(); i++)
					{
						Infected *bot = incoming.m_attackers[i];
						Vector origin = bot->GetAbsOrigin();
						const float duration = 2.0f;
						const float size = 5.0f;
						// draw green server attacker markers
						NDebugOverlay::Line( origin - Vector( 0, 0, size ), origin + Vector( 0, 0, size ), 255, 0, 0, true, duration );
						NDebugOverlay::Line( origin - Vector( 0, size, 0 ), origin + Vector( 0, size, 0 ), 255, 0, 0, true, duration );
						NDebugOverlay::Line( origin - Vector( size, 0, 0 ), origin + Vector( size, 0, 0 ), 255, 0, 0, true, duration );
					}
					/*for(int i = 0; i < incoming.m_wanderers.Count(); i++)
					{
						Infected *bot = incoming.m_wanderers[i];
						Vector origin = bot->GetAbsOrigin();
						const float duration = 6.0f;
						const float size = 5.0f;
						// draw green server attacker markers
						NDebugOverlay::Line( origin - Vector( 0, 0, size ), origin + Vector( 0, 0, size ), 0, 255, 0, true, duration );
						NDebugOverlay::Line( origin - Vector( 0, size, 0 ), origin + Vector( 0, size, 0 ), 0, 255, 0, true, duration );
						NDebugOverlay::Line( origin - Vector( size, 0, 0 ), origin + Vector( size, 0, 0 ), 0, 255, 0, true, duration );
					}*/
				}

				int incomingSize = incoming.GetCount();
				if( incomingSize >= ZombieMobMusicSize.GetInt())
				{
					m_music.OnMobApproachingNear(incomingSize);
				}
			}
		}
		else
		{
			// check occasionally for seeing no zombies
			const float checkZombieVisibleLongInterval = 1.0f;
			m_zombieSightingTimer.Start( checkZombieVisibleLongInterval );

			IncomingMobScan incoming( this, TheDirector->GetMusicDynamicMobScanStopSize() );
			TheNextBots().ForEachCombatCharacter( incoming );
			int incomingSize = incoming.GetCount();
//			if( incomingSize <= TheDirector->GetMusicDynamicMobScanStopSize() )
//			{
				m_music.OnMobApproachingNear(incomingSize);
//			}
		}
	}

	//---------------------------------------------------------------------------

	static int iRecentFrame;
	if ( ( iRecentFrame != gpGlobals->framecount ) && m_enemySightingTimer.IsElapsed() ) // 1 per frame is fine if framerate * .5 > numplayers, which is hopefully always true given an 8 player limit
	{
		iRecentFrame = gpGlobals->framecount;
		const float checkEnemyVisibleInterval = 0.5f;
		m_enemySightingTimer.Start( checkEnemyVisibleInterval );

		if ( IsOnASurvivorTeam() )
		{
			DangerousZombieScan safe( this );

			if ( ForEachActor( safe ) == false )
			{
				// inhibit intensity decay while we can see dangerous zombies
				GetIntensity()->InhibitDecay( checkEnemyVisibleInterval );
			}
		}

		int enemyTeam = ( IsOnASurvivorTeam() ) ? TEAM_ZOMBIE : TEAM_SURVIVOR;
		VisibleToTeamScan visible( this, enemyTeam );
		if (ForEachPlayer( visible ) == false)
		{
			m_visibleToThreatTimer.Start();
		}

		TargetScan< CBaseCombatCharacter > threatTarget( this, enemyTeam, ZombieAlertDot.GetFloat() );
		ForEachActor( threatTarget );

		// Update m_hasVisibleThreats for snapping weapon to eye angles (high likelyhood of firing, prevents popping)
		bool hasVisibleThreats = false;
		for ( int i=0; i<threatTarget.GetAllTargets().Count(); ++i )
		{
			CBaseCombatCharacter *character = threatTarget.GetAllTargets()[i];
			if ( character->IsPlayer() )
			{
				hasVisibleThreats = true;
				break;
			}
			else
			{
				Infected *infected = character->MyInfectedPointer();
				if ( !infected )
					continue;

				if ( infected->IsA( ZOMBIE_WITCH ) )
				{
					hasVisibleThreats = true;
					break;
				}

				if ( infected->GetBodyInterface()->GetArousal() != IBody::NEUTRAL )
				{
					hasVisibleThreats = true;
					break;
				}
			}
		}

		m_hasVisibleThreats = hasVisibleThreats;

		if ( threatTarget.GetTarget() )
		{
			m_threatSeenTimer.Start();
			m_threatInLOSTimer.Start();
			m_threatDot = threatTarget.GetTargetDot();
			m_threatRange = threatTarget.GetTarget()->WorldSpaceCenter().DistTo( WorldSpaceCenter() );
			m_threats.RemoveAll();
			for ( int i=0; i<threatTarget.GetAllTargets().Count(); ++i )
			{
				m_threats.AddToTail( threatTarget.GetAllTargets()[i] );
			}

			const float MinHelpingHandRangeSquared = 1024*1024;
			if ( GetActiveTerrorWeapon() && threatTarget.GetTarget()->GetAbsOrigin().DistToSqr( GetAbsOrigin() ) < MinHelpingHandRangeSquared )
			{
				GetActiveTerrorWeapon()->SuppressHelpingHands();
			}
		}
		else if ( IsA( ZOMBIE_TANK ) )	// Only tanks need this info currently
		{
			const float MaxRange = 10000.0f;	// need a longer range on this for tank frustration
			TargetScan< CTerrorPlayer > threatTarget( this, enemyTeam, 2.0f, MaxRange );
			ForEachTerrorPlayer( threatTarget );
			if ( threatTarget.GetTarget() )
			{
				m_threatInLOSTimer.Start();
				m_threatDot = threatTarget.GetTargetDot();
				m_threatRange = threatTarget.GetTarget()->WorldSpaceCenter().DistTo( WorldSpaceCenter() );
				m_threats.RemoveAll();
				for ( int i=0; i<threatTarget.GetAllTargets().Count(); ++i )
				{
					m_threats.AddToTail( threatTarget.GetAllTargets()[i] );
				}
			}
		}
		else
		{
			m_threats.RemoveAll();
		}
	}
}

//--------------------------------------------------------------------------------------------------------
class VisibleSurvivorScan
{
public:
	VisibleSurvivorScan( const CTerrorPlayer *me )
	{
		m_me = const_cast< CTerrorPlayer * >( me );
		m_isOrphan = true;
		m_flNeighborRangeSqr = SurvivorBotNeighborRange.GetFloat();
		m_flNeighborRangeSqr *= m_flNeighborRangeSqr;
	}

	bool operator() ( CTerrorPlayer *target )
	{
		if ( target->IsOnASurvivorTeam() && target->entindex() != m_me->entindex() )
		{
			bool bCanSee = m_me->IsAbleToSee( target, CBaseCombatCharacter::DISREGARD_FOV );
			if ( target->IsAlive() )
			{
				if ( bCanSee )
				{
					// I have LOS to at least one friend
					if ( m_me->GetAbsOrigin().DistToSqr( target->GetAbsOrigin() ) < m_flNeighborRangeSqr )
					{
						// they are reasonably close to me, I'm not an orphan
						m_isOrphan = false;
					}

					if ( m_me->IsInFieldOfView( target ) )
					{
						// I have LOS and they are in my FOV
						m_visiblePlayers.AddToTail( target );
						return true;
					}
				}

				// I cant see this player
				m_outOfSightPlayers.AddToTail( target );
			}
			else if ( bCanSee )
			{
				// I see a dead friend
				m_deadPlayers.AddToTail( target );
			}
		}

		return true;
	}

	CUtlVector< CTerrorPlayer * > m_visiblePlayers;
	CUtlVector< CTerrorPlayer * > m_outOfSightPlayers;
	CUtlVector< CTerrorPlayer * > m_deadPlayers;
	CTerrorPlayer *m_me;
	float m_flNeighborRangeSqr;
	bool m_isOrphan;
};


//--------------------------------------------------------------------------------------------------------
/**
* Update last visible timestamps of all friends (Survivor-only)
*/
void CTerrorPlayer::CheckFriendSightings( void )
{
	VPROF_BUDGET( "CTerrorPlayer::CheckFriendSightings", "ZOMBIE" );

	Assert( IsAlive() );

	if ( GetTeamNumber() != TEAM_SURVIVOR )
		return;

	if ( !m_survivorSightingTimer.IsElapsed() )
		return;

	const float checkFriendVisibleInterval = 0.5f;
	m_survivorSightingTimer.Start( checkFriendVisibleInterval );

	VisibleSurvivorScan scan( this );
	ForEachSurvivor( scan );

	for ( int i=0; i<scan.m_outOfSightPlayers.Count(); ++i )
	{
		SurvivorCharacterType character = scan.m_outOfSightPlayers[i]->GetCharacter();
		if ( character >= NUM_SURVIVOR_CHARACTERS )
			continue;

		m_visibleSurvivorTimer[ character ].Invalidate();
		m_deadSurvivorSeen[ character ] = false;
	}

	for ( int i=0; i<scan.m_visiblePlayers.Count(); ++i )
	{
		SurvivorCharacterType character = scan.m_visiblePlayers[i]->GetCharacter();
		if ( character >= NUM_SURVIVOR_CHARACTERS )
			continue;

		if ( !m_visibleSurvivorTimer[ character ].HasStarted() )
		{
			m_visibleSurvivorTimer[ character ].Start();
		}
		m_deadSurvivorSeen[ character ] = false;
	}

	if ( scan.m_isOrphan == false )
	{
		// we are not orphaned, re-zero the timer
		m_orphanTimer.Start();
	}

	const float flMaxDeadPlayerRangeSq = 80.0f * 80.0f;  // only comment on bodies this far away
	for ( int i=0; i<scan.m_deadPlayers.Count(); ++i )
	{
		SurvivorCharacterType character = scan.m_deadPlayers[i]->GetCharacter();
		if ( character >= NUM_SURVIVOR_CHARACTERS )
			continue;

		if ( m_deadSurvivorSeen[ character ] )
			continue;	// don't comment on people we've already talked about

		float flDistSq = scan.m_deadPlayers[i]->m_deathPos.DistToSqr( GetAbsOrigin() );
		if ( flDistSq >= flMaxDeadPlayerRangeSq )
			continue;

		CFmtStr modifiers;
		modifiers.sprintf( "DeadCharacter:%s,Distance:%d", SurvivorCharacterName( character ), (int)sqrt( flDistSq ) );
		if ( SpeakIfAllowed( "PlayerSeeDeadPlayer", SPEECH_PRIORITY_NORMAL, modifiers.Access() ) )
		{
			m_deadSurvivorSeen[ character ] = true;
		}
	}
}

void CTerrorPlayer::UpdateRunningSneakingExertionTimers( void )
{
	// note if we are running
	if ( IsTryingToRun() )
	{
		// make sure we are actually moving and not against a wall
		if ( GetAbsVelocity().IsLengthGreaterThan( GetWalkTopSpeed() ) )
		{
			// we are running
			m_isSneaking = false;

			if ( !m_runTimer.HasStarted() )
			{
				// just started to run
				m_runTimer.Start();
				m_runExertionTimer.Invalidate();
			}
		}
	}
	else
	{
		// not running
		m_runTimer.Invalidate();

		if ( m_nButtons & ( IN_SPEED | IN_DUCK ) )
		{
			// flip this on if we walk or crouchwalk, and only flip it off if we actually run
			m_isSneaking = true;
		}
	}
}

void CTerrorPlayer::UpdateSurvivorRespiration( void ) // coughing and choking, associated speech
{
	// cough
	if ( m_isCoughing && m_coughTimer.IsElapsed() && m_vocalizeTimer.IsElapsed() )
	{
		// force minimum time between coughs so they don't overlap
		m_coughTimer.Start( 1.0f );
		m_vocalizeTimer.Start( 1.0f );

		m_isCoughing = false;
		SpeakIfAllowed( "SurvivorCoughing", SPEECH_PRIORITY_NORMAL );
		CreateNoise(ZombieNoiseLevelVocalize.GetFloat());
	}

	// breathe heavily
	if ( m_runTimer.HasStarted() && m_runTimer.GetElapsedTime() > ZombieLastManRunInterval.GetFloat() && m_runExertionTimer.IsElapsed() )
	{
		m_runExertionTimer.Start( ZombieRunExertionInterval.GetFloat() );

		// emit panting sounds
		if ( GetHealth() + GetHealthBuffer() > 66 )
		{
			SpeakIfAllowed( "PlayerExertionMinor", SPEECH_PRIORITY_LOW );
		}
		else if ( GetHealth() + GetHealthBuffer() > 33 )
		{
			SpeakIfAllowed( "PlayerExertionMajor", SPEECH_PRIORITY_LOW );
		}
		else
		{
			SpeakIfAllowed( "PlayerExertionCritical", SPEECH_PRIORITY_LOW );
		}
	}
}

Color CTerrorPlayer::GetDebugColorForSurvivor( SurvivorCharacterType character, int &r, int &g, int &b )
{
	Color c;

	switch( GetCharacter() )
	{
	case SURVIVOR1:	r=0; g=255; b=0;	break;
	case SURVIVOR2:	r=255; g=0; b=0;	break;
	case SURVIVOR3:	r=0; g=0; b=255;	break;
	case SURVIVOR4:	r=150; g=150; b=0;	break;
	case SURVIVOR5:	r=255; g=255; b=0;	break;
	case SURVIVOR6:	r=255; g=0; b=255;	break;
	case SURVIVOR7:	r=0; g=150; b=150;	break;
	case SURVIVOR8:	r=150; g=0; b=150;	break;
	default:		r=255; g=0; b=255;	break;
	}

	return c;
}

void CTerrorPlayer::UpdateSurvivorDebugDraws( void )
{
	if ( nav_show_player_area.GetInt() == entindex() )
	{
		CNavArea *area = GetLastKnownArea();
		if ( area )
		{
			area->DrawFilled( 0, 0, 255, 50, 0.1f, true );
		}

		if ( IsHangingFromLedge() && m_grabArea != NULL )
		{
			m_grabArea->DrawFilled( 0, 255, 0, 50, 0.1f, true );
		}
	}

	if ( SurvivorDebugActiveAreaSet.GetBool() )
	{
		int r, g, b, a=100;
		GetDebugColorForSurvivor( GetCharacter(), r, g, b );

		if ( SurvivorDebugActiveAreaSet.GetInt() == 1 )
		{
			// show the list
			FOR_EACH_VEC( m_activeSet, it )
			{
				TerrorNavArea *area = (TerrorNavArea *)m_activeSet[ it ];

				area->DrawFilled( r, g, b, a );
			}
		}
		else if ( SurvivorDebugActiveAreaSet.GetInt() == 2 )
		{
			// show all areas in the set
			FOR_EACH_VEC( TheNavAreas, it )
			{
				TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

				if ( area->IsInActiveSet( GetCharacter() ) )
				{
					area->DrawFilled( r, g, b, a );
				}
			}
		}
		else if ( SurvivorDebugActiveAreaSet.GetInt() == 3 )
		{
			// show all areas in the set, that are not in the list
			FOR_EACH_VEC( TheNavAreas, it )
			{
				TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

				if ( area->IsInActiveSet( GetCharacter() ) )
				{
					if ( m_activeSet.Find( area ) == m_activeSet.InvalidIndex() )
					{
						area->DrawFilled( 255, 0, 0, a );
					}
				}
			}
		}
		else if ( SurvivorDebugActiveAreaSet.GetInt() == 4 && this == UTIL_GetListenServerHost() )
		{
			// show all areas in all sets
			FOR_EACH_VEC( TheNavAreas, it )
			{
				TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

				int r, g, b;

				for ( int character=FIRST_L4D2_SURVIVOR; character<NUM_SURVIVOR_CHARACTERS_INCL_L4D1; character++ )
				{
					if ( area->IsInActiveSet( (SurvivorCharacterType)character ) )
					{
						GetDebugColorForSurvivor( (SurvivorCharacterType)character, r, g, b );

						area->DrawFilled( r, g, b, 100 );
					}
				}
			}
		}
	}

	if ( SurvivorDebugVisibility.GetBool() )
	{
		// show current potential visibility for each Survivor
		FOR_EACH_VEC( TheNavAreas, it )
		{
			TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];

			int r, g, b;

			for ( int character=FIRST_L4D2_SURVIVOR; character<NUM_SURVIVOR_CHARACTERS_INCL_L4D1; character++ )
			{
				if ( area->IsPotentiallyVisibleToSurvivor( (SurvivorCharacterType)character ) )
				{
					GetDebugColorForSurvivor( (SurvivorCharacterType)character, r, g, b );

					area->DrawFilled( r, g, b, 100 );
				}
			}
		}
	}

	if ( ZombieShowEscapeRoute.GetBool() )
	{
		TerrorNavArea *myArea = (TerrorNavArea *)GetLastKnownArea();
		TerrorNavArea *area = myArea;
		if ( area )
		{
			Vector from = area->GetCenter();
			CNavArea::MakeNewMarker();
			area->Mark();

			while( ( area = area->GetNextEscapeStep() ) != NULL && 
				!area->IsMarked() &&
				myArea->IsPotentiallyVisible( area ) )
			{
				NDebugOverlay::HorzArrow( from, area->GetCenter(), 10.0f, 255, 255, 0, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
				from = area->GetCenter();
				area->Mark();
			}
		}
	}
}

void CTerrorPlayer::UpdateGameEventsForBeingIT( void )
{
	if ( IsIT() )
	{
		if ( !m_wasIt )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "player_now_it" );
			if ( event )
			{
				event->SetInt( "userid", GetUserID() );
				event->SetBool( "exploded", m_bAttackerExploded );
				if ( m_itSource )
				{
					event->SetInt( "attacker", m_itSource->GetUserID() );
					event->SetBool( "by_boomer", ( m_itSource->GetTeamNumber() == TEAM_ZOMBIE ) );
				}
				else
				{
					event->SetBool( "by_boomer", false );
				}

				gameeventmanager->FireEvent( event );
			}
		}
	}
	else
	{
		if ( m_wasIt )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "player_no_longer_it" );
			if ( event )
			{
				event->SetInt( "userid", GetUserID() );
				gameeventmanager->FireEvent( event );
			}

			if ( IsAlive() )
			{
				GetMusic()->OnITExpired();
			}

			OnITExpired();
		}
	}

	m_wasIt = IsIT();
}

// Boomers make a distinctive noise when falling. Returns isAFallingBoomer.
bool CTerrorPlayer::UpdateZombieBoomerFallNoise( void ) 
{
	// Boomers make a distinctive noise when falling
	if ( IsA( ZOMBIE_BOOMER ) && GetGroundEntity() == NULL && !IsOnLadder() && !IsGhost() && GetAbsVelocity().z < 0.0f )
	{
		if ( !m_isFallingBoomer )
		{
			// is there empty space below us
			trace_t result;
			CTraceFilterNoNPCsOrPlayer traceFilter( this, COLLISION_GROUP_NONE );

			const float hullWidth = 10.0f;
			const float fallHeight = 75.0f;

			UTIL_TraceHull( GetAbsOrigin(), 
				GetAbsOrigin() - Vector( 0, 0, fallHeight ), 
				Vector( -hullWidth, -hullWidth, 0.0f ), 
				Vector( hullWidth, hullWidth, 10.0f ), 
				MASK_OPAQUE | MASK_SOLID, &traceFilter, &result );

			if ( !result.DidHit() )
			{
				Vocalize( "BoomerZombie.Fall" );
				return true;
			}
		}
	}

	return false;
}

void CTerrorPlayer::UpdateZombieFrustration( void )
{
	Assert( !IsIncapacitated() );
	
	if ( ZombieFrustration.GetBool() && IsA( ZOMBIE_TANK ) && !IsBot() && !IsGhost() && TheDirector->IsTankFrustrationEnabled() )
	{
		if ( m_frustrationTimer.HasStarted() && m_frustrationTimer.IsElapsed() && GetTimeSinceThreatInLOS() > ZombieFrustrationLOSDelay.GetFloat() )
		{
			m_frustrationTimer.Start( 1.0f );

			LiveSurvivorCounter counter( LiveSurvivorCounter::SKIP_INCAPACITATED );
			ForEachTerrorPlayer( counter );
			if ( counter.GetCount() == 0 )
			{
				m_frustration = 0;
			}
			else if ( TheDirector->HasAnySurvivorLeftSafeArea() &&
				( g_ZoneServer.TickInCheckpoint() || !TheDirector->IsAnySurvivorInExitCheckpoint() ) &&
				!TheDirector->IsFinaleWon() )
			{
				int frustrationLifetime = ZombieFrustrationLifetime.GetInt();
				int rate = 100 / frustrationLifetime;
				m_frustration = MIN( 100, m_frustration + rate );

				if ( m_frustration >= 100 && !IsOnFire() )
				{
					if ( TheDirector->GetChallengeMode()->TankRun() )
					{
						BaseClass::CommitSuicide();
						return;
					}

					// see if there are any other players who might want the tank
					int numPlayerZombies = 0;
					for( int i = 1; i <= gpGlobals->maxClients; ++i )
					{
						CTerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );

						if ( !player || !IsEntityValid( player ) || player->GetTeamNumber() != TEAM_ZOMBIE || player->IsBot() )
							continue;

						// don't consider players who're already a tank
						if  ( player->IsAlive() && player->IsA( ZOMBIE_TANK ) )
						{
							continue;
						}

						numPlayerZombies++;
					}

					// try giving this tank to someone else
					if ( TheDirector->GetTankLotteryEntryRatio() <= 0.0f && TheDirector->GetTankLotterySelectionRatio() <= 0.0f )
					{

						IGameEvent *gameEvent = gameeventmanager->CreateEvent( "tank_frustrated" );
						if( gameEvent )
						{
							gameEvent->SetInt( "userid", GetUserID() );
							gameeventmanager->FireEvent( gameEvent );
						}

						if ( numPlayerZombies > 0 && TheDirector->GetTankPZAttempts() < VERSUS_TANK_TRANSFER_ATTEMPTS )
						{
							// This is a transfer of ownership, don't restart the stasis period
							TheDirector->TryOfferingTankBot( this, false );
						}
						else
						{
							// otherwise just give up the tank to a bot
							ReplaceWithBot();
							SetPreSpawnClass( ZOMBIE_HUNTER );
							State_Transition( STATE_GHOST );
						}
					}
				}
			}
		}
	}
	else
	{
		m_frustration = 0;
	}
}

void CTerrorPlayer::UpdateZombieIncapacitation( void )
{
	// We bleed out as normal, but if our death anim runs to completion then we'll die early.  And our incapper gets credit for our real death.
	float delta = ZombieHulkIncapacitatedDecayRate.GetFloat();
	if ( IsSequenceFinished() && (m_PlayerAnimState->GetMainActivity() == ACT_TERROR_DIE_WHILE_RUNNING || m_PlayerAnimState->GetMainActivity() == ACT_TERROR_DIE_FROM_STAND ) )
	{
		delta = ZombieHulkIncapacitatedHealth.GetFloat();
	}

	if ( l4d_show_incapupdate.GetBool() )
	{
		Msg( "%s: delta = %f\n", GetCharacterDisplayName(), delta );
	}

	if ( m_incapacitatedCause.Get() )
	{
		TakeDamage( CTakeDamageInfo( m_incapacitatedCause.Get(), m_incapacitatedCause.Get(), delta, DMG_POISON ) );
	}
	else
	{
		TakeDamage( CTakeDamageInfo( GetContainingEntity(INDEXENT(0)), GetContainingEntity(INDEXENT(0)), delta, DMG_POISON ) );
	}

}

void CTerrorPlayer::UpdateZombieDebugDraws( void )
{
	if ( ZombieDebug.GetBool() )
	{
		int r, g, b;

		switch( GetClass() )
		{
		case ZOMBIE_TANK:
			r = 0; g = 255; b = 0;
			break;

		case ZOMBIE_BOOMER:
			r = 255; g = 0; b = 0;
			break;

		case ZOMBIE_SMOKER:
			r = 255; g = 100; b = 0;
			break;

		case ZOMBIE_HUNTER:
			r = 0; g = 0; b = 255;
			break;

		case ZOMBIE_NORMAL:
		default:
			r = 255; g = 255; b = 0;
			break;
		}

		NDebugOverlay::VertArrow( GetAbsOrigin() + Vector( 0, 0, 70 ), GetAbsOrigin(), 30.0f, r, g, b, 255, true, 0.1f );

		if (ZombieDebug.GetBool())
		{
			char str[512];

			TerrorNavArea *area = (TerrorNavArea *)GetLastKnownArea();
			if (area)
			{
				Q_snprintf( str, sizeof(str), "Flow: %3.2f", area->GetFlowDistance() );
			}
			else
			{
				Q_snprintf( str, sizeof(str), "Flow: NULL" );
			}

			NDebugOverlay::EntityText( entindex(), 1, str, 0.1f );
		}
	}
}


void CTerrorPlayer::UpdateSpectatorWantsToPlay( void )
{
	if ( !TheDirector->IsTeamFull( TEAM_SURVIVOR, CDirector::ALL_PLAYERS ) )
	{
		UTIL_LogPrintf( "%s is auto-joining survivors\n", GetPlayerName() );
		HandleCommand_JoinTeam( TEAM_SURVIVOR );
	}
	else if ( TheDirector->HasAnySurvivorLeftSafeArea() && !TheDirector->IsTeamFull( TEAM_ZOMBIE, CDirector::HUMAN_ONLY ) )
	{
		int transitioning, transitioned, numHumans;
		TransitionedPlayerCount( &transitioning, &transitioned, TEAM_ZOMBIE );
		numHumans = UTIL_HumansOnTeam( TEAM_ZOMBIE );

		UTIL_LogPrintf( "%s is auto-joining infected - %d in game, %d/%d transitioning\n",
			GetPlayerName(),
			numHumans, transitioning, transitioned );

		HandleCommand_JoinTeam( TEAM_ZOMBIE );
	}
}

void CTerrorPlayer::UpdateAirMovementResponsibility( void ) // sets m_wasInAir and calls SetResponsibleForAirMovement
{
	if ( m_wasInAir && GetGroundEntity() != NULL )
	{
		// We just landed from being in the air.  If someone was responsible for launching us, then we blame them for one last second
		SetResponsibleForAirMovement( m_airTravelPlayer.Get() );
	}
	else if ( GetGroundEntity() != NULL && m_airTravelTimer.HasStarted() && m_airTravelTimer.IsElapsed() )
	{
		// We are on the ground, so if it has been a while, forget we ever blamed someone for throwing us
		SetResponsibleForAirMovement( NULL );
	}

	Vector currentVelocity = GetAbsVelocity();
	Vector lastVelocity = GetLastVelocity();
	if ( IsAlive() && GetGroundEntity() == NULL && lastVelocity.z >= 0.0f && currentVelocity.z <= 0.0f && !IsHangingFromLedge() )
	{
		// We have reached a jump apex.  Both have an =, because if are in level flight, that would be a big ass apex.
		IGameEvent *event = gameeventmanager->CreateEvent( "player_jump_apex" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}

	m_lastVelocity = currentVelocity;
	m_wasInAir = (GetGroundEntity() == NULL);
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorPlayer::TestWallIntersection( int attachmentIndex )
{
	Vector center = EyePosition();
	Vector attachmentPos;
	if ( !GetAttachment( attachmentIndex, attachmentPos ) )
		return false;

	trace_t trace;
	UTIL_TraceLine( center, attachmentPos, MASK_SOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &trace );
	if ( !trace.startsolid && trace.DidHitWorld() )
	{
		return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
extern ConVar HulkSwingMissInterval;
void CTerrorPlayer::UpdateTankEffects( void )
{
	if ( !m_tankEffectTimer.IsElapsed() )
		return;

	m_tankEffectTimer.Start( 0.1f );

	if ( GetAbsVelocity().IsZero() )
		return;

	if ( !CanAttack() )
		return;

	CTerrorWeapon *weapon = GetActiveTerrorWeapon();
	if ( !weapon || weapon->IsAttacking() || weapon->IsInMeleeAttack() )
		return;

	CBaseAbility *ability = GetCustomAbility();
	if ( !ability || ability->IsActive() )
		return;

	bool shouldSmash = false;

	// Only play one impact effect on the left, either shoulder or elbow
int attachmentIndex = LookupAttachment( "lshoulder" );
	if ( attachmentIndex > 0 )
	{
		shouldSmash = TestWallIntersection( attachmentIndex );
		if ( !shouldSmash )
		{
			attachmentIndex = LookupAttachment( "lelbow" );
			if ( attachmentIndex > 0 )
			{
				shouldSmash = TestWallIntersection( attachmentIndex );
			}
		}
	}

	if ( shouldSmash )
	{
		int sequence = SelectWeightedSequence( ACT_TERROR_SMASH_LEFT );
		if ( sequence > 0 )
		{
			m_tankEffectTimer.Start( 2.0f );
			weapon->SendWeaponAnim( ACT_VM_PRIMARYATTACK );
			weapon->m_flNextPrimaryAttack = fpmax( weapon->m_flNextPrimaryAttack, gpGlobals->curtime + HulkSwingMissInterval.GetFloat() );
			ability->SetSupressionTimer( HulkSwingMissInterval.GetFloat() );
			DoAnimationEvent( PLAYERANIMEVENT_MELEE, sequence );
			Vocalize( "HulkZombie.Attack" );
		}
		return;
	}

	// Only play one impact effect on the right, either shoulder or elbow
	attachmentIndex = LookupAttachment( "rshoulder" );
	if ( attachmentIndex > 0 )
	{
		shouldSmash = TestWallIntersection( attachmentIndex );
		if ( !shouldSmash )
		{
			attachmentIndex = LookupAttachment( "relbow" );
			if ( attachmentIndex > 0 )
			{
				shouldSmash = TestWallIntersection( attachmentIndex );
			}
		}
	}

	if ( shouldSmash )
	{
		int sequence = SelectWeightedSequence( ACT_TERROR_SMASH_RIGHT );
		if ( sequence > 0 )
		{
			m_tankEffectTimer.Start( 2.0f );
			weapon->SendWeaponAnim( ACT_VM_PRIMARYATTACK );
			weapon->m_flNextPrimaryAttack = MAX( weapon->m_flNextPrimaryAttack, gpGlobals->curtime + HulkSwingMissInterval.GetFloat() );
			ability->SetSupressionTimer( HulkSwingMissInterval.GetFloat() );
			DoAnimationEvent( PLAYERANIMEVENT_MELEE, sequence );
			Vocalize( "HulkZombie.Attack" );
		}
	}
}

