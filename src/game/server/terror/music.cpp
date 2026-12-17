// Music.cpp
// Encapsulation of the musical soundtrack controller
// Author: Michael Booth, Copyright 2006 Turtle Rock Studios, Inc.

#ifdef POSIX
#undef fopen
#endif
#include "cbase.h"

#include "soundenvelope.h"

#include "music.h"
#include "sharedmusic.h"
#include "terrorplayer.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "keyvalues.h"
#include "soundchars.h"
#include "functorutils.h"
#include "fmtstr.h"
#include "director.h"
#include "team.h"
#include "zombiebot/infected/infected.h"
#include "zombiemanager.h"
#include "zombiebot/witch/witch.h"
#include <algorithm>
#include "terrorgamerules.h"
#include "checkpoint.h"
#include "world.h"
#include "weapon_csbase.h"
#include "director_tactical.h"
#include "director_music.h"
#include "querycache.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"




extern ISoundEmitterSystemBase *soundemitterbase;
extern ConVar MusicDebug;
extern ConVar MusicIntensityThreshold;
extern ConVar MusicManagerOn;

ConVar MusicCalmMinInterval( "music_calm_min_interval", "45", FCVAR_CHEAT, "Minimum time between DisturbingAtmosphere performances" );

ConVar MusicMinPendingThreatTime( "music_min_pending_threat_time", "10", FCVAR_CHEAT, "Minimum time until the next mob or boss. Used when deciding to play MomentOfSilence" );
ConVar MusicMinSafeTime( "music_min_safe_time", "3", FCVAR_CHEAT, "Minimum time that we haven't seen a threat or been injured. Used when deciding to play MomentOfSilence" );

ConVar MusicMomentOfSilenceStartDelay( "music_moment_of_silence_start_delay", "60", FCVAR_CHEAT, "Minimum time before we can play a MomentOfSilence after leaving a Checkpoint" );
ConVar MusicMomentOfSilenceRepeatInterval( "music_moment_of_silence_repeat_interval", "600", FCVAR_CHEAT, "Minimum time between successive MomentOfSilence performances" );

ConVar MusicLargeAreaRevealRepeatInterval( "music_large_area_reveal_repeat_threshold", "60", FCVAR_CHEAT, "The minimum time in seconds between performances of this music" );

// damage meter
ConVar MusicDynamicDamageDecayTime( "music_dynamic_damage_decay", "10.0", FCVAR_CHEAT );
ConVar MusicDynamicDamageIncrement( "music_dynamic_damage_increment", ".1", FCVAR_CHEAT );

// ducking based on damage and attackingCI close
ConVar MusicDynamicCIDuckDamageMin("music_dynamic_damage_duck_damage_min", "0.5", FCVAR_CHEAT );
ConVar MusicDynamicCIDuckDamageMax("music_dynamic_damage_duck_damage_max", "1.0", FCVAR_CHEAT );
ConVar MusicDynamicCIDuckMin("music_dynamic_damage_duck_min", "0.0", FCVAR_CHEAT );
ConVar MusicDynamicCIDuckMax("music_dynamic_damage_duck_max", "0.37", FCVAR_CHEAT );

//?
ConVar MusicDynamicMobDamageMin("music_dynamic_mob_damage_min", "0.6", FCVAR_CHEAT );
ConVar MusicDynamicMobDamageMax("music_dynamic_mob_damage_max", "1.0", FCVAR_CHEAT );
ConVar MusicDynamicMobMin("music_dynamic_mob_min", "0.5", FCVAR_CHEAT );
ConVar MusicDynamicMobMax("music_dynamic_mob_max", "1.0", FCVAR_CHEAT );
ConVar MusicDynamicMobDecayTime( "music_dynamic_mob_decay", "15", FCVAR_CHEAT );
ConVar MusicDynamicMobIncrement( "music_dynamic_mob_increment", ".1", FCVAR_CHEAT );

ConVar MusicDynamicMobSmall( "music_dynamic_mob_small", "20", FCVAR_CHEAT, "Spawning a small mob" );
ConVar MusicDynamicMobMed( "music_dynamic_mob_med", "29", FCVAR_CHEAT, "Spawning a med mob" );
ConVar MusicDynamicMobLarge( "music_dynamic_mob_large", "49", FCVAR_CHEAT, "Spawning a large mob" );

// old convars from MATTC
ConVar ZombieMobMusicSize( "z_mob_music_size", "2", FCVAR_CHEAT, "Spotting a mob this large plays music" );
// ConVar ZombieMobMusicRange( "z_mob_music_range", "750", FCVAR_CHEAT, "Spotting a mob this close plays a different music cue" );

// this is for combat zombies "close" music scaling
// volume
ConVar MusicDynamicMobActionMin("music_dynamic_mob_action_min", "0.0", FCVAR_CHEAT );
ConVar MusicDynamicMobActionMax("music_dynamic_mob_action_max", "1.0", FCVAR_CHEAT );
// proximity
ConVar MusicDynamicMobActionCloseMin("music_dynamic_mob_action_close_min", "0.0", FCVAR_CHEAT );
ConVar MusicDynamicMobActionCloseMax("music_dynamic_mob_action_close_max", "0.42", FCVAR_CHEAT );
ConVar MusicDynamicMobActionDecayTime( "music_dynamic_mob_action_decay", "15", FCVAR_CHEAT );
ConVar MusicDynamicMobActionIncrement( "music_dynamic_mob_action_increment", ".1", FCVAR_CHEAT );


// infected "in range" the outer edge of testing
ConVar MusicDynamicAttackCIRangeMax("music_dynamic_attack_CI_distmax", "2400", FCVAR_CHEAT);
ConVar MusicDynamicAttackCIRangeNum("music_dynamic_attack_CI_num", "30", FCVAR_CHEAT);

// infected "near"
ConVar MusicDynamicAttackCINearMax("music_dynamic_attack_CI_near_distmax", "300", FCVAR_CHEAT);
ConVar MusicDynamicAttackCINearDecay("music_dynamic_attack_CI_near_decay", ".2", FCVAR_CHEAT);

// infected close
ConVar MusicDynamicAttackCICloseMax("music_dynamic_attack_CI_close_distmax", "600", FCVAR_CHEAT);
ConVar MusicDynamicAttackCICloseDecay("music_dynamic_attack_CI_close_decay", ".2", FCVAR_CHEAT);

// infected very close
ConVar MusicDynamicAttackCIVeryCloseMax("music_dynamic_attack_CI_veryclose_distmax", "94", FCVAR_CHEAT);
ConVar MusicDynamicAttackCIVeryCloseDecay("music_dynamic_attack_CI_veryclose_decay", ".2", FCVAR_CHEAT);

// special infected "in range"
ConVar MusicDynamicSIInRangeMax("music_dynamic_SI_inrange_distmax", "2400", FCVAR_CHEAT);
ConVar MusicDynamicSICloseMax("music_dynamic_SI_close_distmax", "1200", FCVAR_CHEAT);
ConVar MusicDynamicSIFarMin("music_dynamic_SI_far_distmin", "1800", FCVAR_CHEAT);

// gunfire meters
ConVar MusicDynamicGunFireDecayTime( "music_dynamic_gunfire_decay", "1", FCVAR_CHEAT );
ConVar MusicDynamicGunFireIncrement( "music_dynamic_gunfire_increment", ".4", FCVAR_CHEAT );
ConVar MusicDynamicGunFireSlowDecayTime( "music_dynamic_gunfireslow_decay", "3", FCVAR_CHEAT );
ConVar MusicDynamicGunFireSlowIncrement( "music_dynamic_gunfireslow_increment", ".3", FCVAR_CHEAT );

// "doing damage" meter
ConVar MusicDynamicDoDamageDecayTime( "music_dynamic_dodamage_decay", "4", FCVAR_CHEAT );
ConVar MusicDynamicDoDamageIncrement( "music_dynamic_dodamage_increment", ".02", FCVAR_CHEAT );

// success meter
ConVar MusicDynamicSoloSuccessDecayTime( "music_dynamic_solosuccess_decay", "4", FCVAR_CHEAT );
ConVar MusicDynamicSoloSuccessIncrement( "music_dynamic_solosuccess_increment", "1.0", FCVAR_CHEAT );
ConVar MusicDynamicSoloSuccessDamageMin( "music_dynamic_solosuccess_damagemin", ".3", FCVAR_CHEAT );

ConVar MusicDynamicCISightDecayTime( "music_dynamic_CI_sight_decay", "8", FCVAR_CHEAT );

// Calm, action + threat
ConVar MusicDynamicActionDecay("music_dynamic_action_decay", "10", FCVAR_CHEAT);
ConVar MusicDynamicThreatDecay("music_dynamic_threat_decay", "6", FCVAR_CHEAT);
ConVar MusicDynamicCalmDecay("music_dynamic_calm_decay", "15", FCVAR_CHEAT);
ConVar MusicDynamicAmbientDecay("music_dynamic_ambient_decay", "7", FCVAR_CHEAT);

// ambient volume mapping
ConVar MusicDynamicAmbientInMin("music_dynamic_ambient_in_min", ".5", FCVAR_CHEAT);
ConVar MusicDynamicAmbientInMax("music_dynamic_ambient_in_max", ".8", FCVAR_CHEAT);
ConVar MusicDynamicAmbientOutMin("music_dynamic_ambient_out_min", "0.0", FCVAR_CHEAT);
ConVar MusicDynamicAmbientOutMax("music_dynamic_ambient_out_max", "1.0", FCVAR_CHEAT);

ConVar MusicDynamicAmbientVolMinAlert("music_dynamic_ambient_vol_min_alert", "0.4", FCVAR_CHEAT);

// Pz music alert intervals
ConVar MusicDynamicPZBPM("music_dynamic_PZ_BPM", "80", FCVAR_CHEAT);
ConVar MusicDynamicPZIntervalRandMultMax("music_dynamic_PZ_interval_randmultmax", "5", FCVAR_CHEAT);
ConVar MusicDynamicPZIntervalBeats("music_dynamic_specials_interval_beats", "5", FCVAR_CHEAT);

// choir
ConVar MusicDynamicMobChoirBPM("music_dynamic_mob_choir_BPM", "90", FCVAR_CHEAT);
ConVar MusicDynamicMobChoirIntervalBeats("music_dynamic_mob_choir_interval_beats", "16", FCVAR_CHEAT);
ConVar MusicDynamicMobChoirIntervalRandMultMax("music_dynamic_mob_choir_interval_randmultmax", "3", FCVAR_CHEAT);

ConVar MusicDynamicWitchNearMax("music_dynamic_witch_near_max", "1800", FCVAR_CHEAT);
ConVar MusicDynamicWitchNearMin("music_dynamic_witch_near_min", "360", FCVAR_CHEAT);
ConVar MusicDynamicWitchAlertInterval("music_dynamic_witch_alert_interval", "37", FCVAR_CHEAT);


// whole dynamic music system on or off
ConVar MusicDynamicOn( "music_dynamic_on", "1", FCVAR_CHEAT );
ConVar MusicDynamicDataDebug( "music_dynamic_debug", "0", FCVAR_CHEAT, "Draw parameter meters" );

ConVar MixDynamicCullMaxCIEmitters("mix_dynamic_cull_max_CI_emitters", "0", FCVAR_CHEAT);
ConVar MixDynamicMaxCIEmitters("mix_dynamic_max_CI_emitters", "30", FCVAR_CHEAT);
ConVar MixDynamicDebugCI("mix_dynamic_debug_CI", "0", FCVAR_CHEAT);
ConVar MixDynamicNumAttackVoxCI("mix_dynamic_num_attack_vox_CI", "2", FCVAR_CHEAT);

ConVar MusicDynamicUpdateInterval("music_dynamic_update_interval", ".1", FCVAR_CHEAT, "interval between music status/action update");

ConVar MusicDynamicUseScavengeBeat("music_dynamic_scavenge_beat", "1", FCVAR_CHEAT, "play beat music during scavenge mode");

extern ConVar ZombieVomitRange;
extern ConVar TongueRange;


void DEBUG_DrawScalarMeter( float fvalue, const char *title, int entryIndex , int totalEntries)
{
	float flXpos, flYpos;
	float duration = .1;
	int r,g,b,a;
	int ab;
	flXpos = .001;
	flYpos = 0;
	float inset = .8;
	
	// char bartext[MXR_DEBUG_VOLSCALE*3];


	// get y pos for this entry
	float entryYPos =  (((float)entryIndex / (float)totalEntries) * inset) + ((1.0-inset) *0.5);


	r = 255; g = 10; b = 10; a = 255; ab = 255;
	
	// Q_snprintf( text, 128, title, i);
	debugoverlay->AddScreenTextOverlay(flXpos, ((1.0-inset) *0.5)- 0.02, duration, r, g, b,a,  "0.0"); 
	debugoverlay->AddScreenTextOverlay(flXpos+.125, ((1.0-inset) *0.5)- 0.02, duration, r, g, b,a,  "0.25"); 
	debugoverlay->AddScreenTextOverlay(flXpos+.25, ((1.0-inset) *0.5)- 0.02, duration, r, g, b,a,  "0.5"); 
	debugoverlay->AddScreenTextOverlay(flXpos+.375, ((1.0-inset) *0.5)- 0.02, duration, r, g, b,a,  "0.75"); 
	debugoverlay->AddScreenTextOverlay(flXpos+.5, ((1.0-inset) *0.5)- 0.02, duration, r, g, b,a,  "1.0"); 

	debugoverlay->AddScreenTextOverlay(flXpos + 0.995, ((1.0-inset) *0.5)- 0.02, duration, r, g, b,a,  "0.0"); 
	debugoverlay->AddScreenTextOverlay(flXpos+.875, ((1.0-inset) *0.5)- 0.02, duration, r, g, b,a,  "0.25"); 
	debugoverlay->AddScreenTextOverlay(flXpos+.75, ((1.0-inset) *0.5)- 0.02, duration, r, g, b,a,  "0.5"); 
	debugoverlay->AddScreenTextOverlay(flXpos+.625, ((1.0-inset) *0.5)- 0.02, duration, r, g, b,a,  "0.75"); 


	r = 200; g = 255; b = 90; a = 255; ab = 255;
	
	// Q_snprintf( text, 128, title, i);
	debugoverlay->AddScreenTextOverlay(flXpos, entryYPos, duration, r, g, b,a,  title); 
	
	int steps = 50;
	float offsety = .01;
	for(int i = 0; i < steps; i++)
	{

		float offsetx = (float)i * (1.0 / 50);
		if(offsetx > fvalue)
			break;
		r = 0; g = 255; b = 0; a = 255; ab = 255;
		if(offsetx > .5)
			r = 255;
		if(offsetx > .75)
			g = 0;

		debugoverlay->AddScreenTextOverlay(flXpos+(offsetx * .5), entryYPos+offsety, duration, r, g, b,a,  "+"); 
	}
}

//--------------------------------------------------------------------------------------------------------
//
//
//--------------------------------------------------------------------------------------------------------
class SurvivorMusic
{
public:
	SurvivorMusic( const char *szGameSound )
	{
		m_szGameSound = szGameSound;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			player->GetMusic()->PlayMusic(m_szGameSound);
		}
		return true;
	}

	const char *m_szGameSound;
};

void PlayMusicToSurvivors(const char *szGameSound)
{
	SurvivorMusic music(szGameSound);
	ForEachTerrorPlayer( music );
}

//--------------------------------------------------------------------------------------------------------
//
// finale music
//--------------------------------------------------------------------------------------------------------
class CustomFinaleMusic
{
public:
	CustomFinaleMusic( const char *szGameSound )
	{
		m_szGameSound = szGameSound;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() )
		{
			MusicMsg( "%s CustomFinaleMusic: %s\n", player->GetPlayerName(), m_szGameSound );
			player->GetMusic()->PlayMusic(m_szGameSound);
		}
		return true;
	}

	const char *m_szGameSound;
};

void PlayCustomFinaleMusic(const char *szGameSound)
{
	CustomFinaleMusic music(szGameSound);
	ForEachTerrorPlayer( music );
}



//-------------------------------------------------------------------------------------------------------------
BEGIN_SEND_TABLE_NOBASE( Music, DT_Music )
	// SendPropBool( SENDINFO( nv_m_fadeOutOldMusic ) ),
	// SendPropStringT( SENDINFO(nv_m_activeWaveName) ),
	// SendPropInt( SENDINFO( nv_m_activeMusicParameters ), 5, SPROP_UNSIGNED ),
	// SendPropDataTable( SENDINFO_DT(nv_m_activeMusicTimer), &REFERENCE_SEND_TABLE(DT_IntervalTimer) ),
	// SendPropFloat( SENDINFO( nv_m_activeMusicVolume ), 8, 0, 0, 1 ),
	// SendPropInt( SENDINFO( nv_m_attackingInfectedCount ), 5, SPROP_UNSIGNED ),
	SendPropFloat( SENDINFO( nv_m_zombatMusic3 ), 8, 0, 0, 1 ),
	SendPropFloat( SENDINFO( nv_m_CIDamageDuck ), 8, 0, 0, 1 ),
	SendPropFloat( SENDINFO( nv_m_CIDamageMob ), 8, 0, 0, 1 ),
	SendPropFloat( SENDINFO( nv_m_zombatMusic2 ), 8, 0, 0, 1 ),
	SendPropInt( SENDINFO( nv_m_inCheckpoint ),5, SPROP_UNSIGNED),
	SendPropFloat( SENDINFO( nv_m_ambientVolume ), 8, 0, 0, 1 ),
	SendPropFloat( SENDINFO( nv_m_witchRage ), 8, 0, 0, 1 ),
	SendPropFloat( SENDINFO( m_fNVAdrenaline ), 8, 0, 0, 1 ),

END_SEND_TABLE()


//-------------------------------------------------------------------------------------------------------------
Music::Music( CTerrorPlayer *me )
{
	m_nPlayerIndexEncodeBits = Q_log2( MAX_PLAYERS ) + 1;
	m_me = me;
	Init();
}


//-------------------------------------------------------------------------------------------------------------
Music::~Music()
{
	StopPlaying("all", -1.0);
}


//-------------------------------------------------------------------------------------------------------------
// Static method
void Music::PrecacheMusic( void )
{
	COM_TimestampedLog( "Music::Precache - Start" );
	MEM_ALLOC_CREDIT();
	KeyValues *musicScript = new KeyValues( "game_sounds_music.txt" );
	if ( musicScript->LoadFromFile( filesystem, "scripts/game_sounds_music.txt" ) )
	{
		KeyValues *pMusicEvents = musicScript;
		while ( pMusicEvents )
		{
			if ( pMusicEvents->GetFirstSubKey() )
			{
				const char *eventName = pMusicEvents->GetName();
				PrecacheMusicEvent( eventName );
				pMusicEvents = pMusicEvents->GetNextKey();
			}
		}
	}

	musicScript->deleteThis();
	COM_TimestampedLog( "Music::Precache - Finish" );
}


//--------------------------------------------------------------------------------------------------------
// Static method
void Music::PrecacheMusicEvent( const char *musicName )
{
	AllocPooledString( musicName );
	CBaseEntity::PrecacheScriptSound( musicName );

	int index = soundemitterbase->GetSoundIndex( musicName );
	if ( soundemitterbase->IsValidIndex( index ) )
	{
		CSoundParametersInternal *params = soundemitterbase->InternalGetParametersForSound( index );
		if ( params )
		{
			int waveCount = params->NumSoundNames();
			if ( waveCount )
			{
				for( int wave = 0; wave < waveCount; wave++ )
				{
					const char *baseWaveName = soundemitterbase->GetWaveName( params->GetSoundNames()[ wave ].symbol );
					AllocPooledString( baseWaveName );
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void Music::Init( void )
{

	m_gunFireMeter.Reset();
	m_gunFireSlowMeter.Reset();
	m_damageMeter.Reset();
	m_doDamageMeter.Reset();
	m_doDamageSlowMeter.Reset();
	m_soloSuccessMeter.Reset();
	m_mobRulesMeter.Reset();
	m_zombieSightMeter.Reset();
	m_threatMeter.Reset();
	m_actionMeter.Reset();
	m_calmMeter.Reset();
	m_ambientMeter.Reset();


	m_attackCICloseMeter = 0.0;
	m_attackCIVeryCloseMeter = 0.0;
	m_playingZombatMusic = 0.0;


	m_smokerAlertMinIntervalTimer.Reset();
	m_boomerAlertMinIntervalTimer.Reset();
	m_hunterAlertMinIntervalTimer.Reset();
	m_chargerAlertMinIntervalTimer.Reset();
	m_spitterAlertMinIntervalTimer.Reset();
	m_jockeyAlertMinIntervalTimer.Reset();


	m_pounced = false;
	m_ridden = false;
	m_pummeled = false;
	m_tongued = false;
	m_puked = false;

	// these both get set before being used
	nv_m_witchRage = 0.0;
	nv_m_ambientVolume = 0.0;
	m_ambientMusicPlayed = false;

	// spread update weight out across all players
	m_updateIntervalTimer.Start((MusicDynamicUpdateInterval.GetFloat() / 8.0) * (float) m_me->entindex());

	m_zombieChoirEntTimer.Start(0.1);
	m_calmTimer.Start(3.0);
	m_ambientMusicTimer.Start( MusicCalmMinInterval.GetFloat() );
	m_safeMusicTimer.Start( MusicCalmMinInterval.GetFloat() + 10.0 );
	m_mobChoirTimer.Start(MusicDynamicMobChoirIntervalBeats.GetFloat() * ((float)RandomInt(1,MusicDynamicMobChoirIntervalRandMultMax.GetInt())) * (60.0 / MusicDynamicMobChoirBPM.GetFloat()));
	m_largeRevealTimer.Start( MusicLargeAreaRevealRepeatInterval.GetFloat() );


	m_isAmbientMusicPending = false;
	m_isSafeMusicPending = false;

	m_mobApproachingNear = 0;
	nv_m_inCheckpoint = NOT_IN_CHECKPOINT;
	m_doDamage = 0.0;
	m_firedWeapon = false;
	nv_m_CIDamageDuck = 1.0;
	nv_m_CIDamageMob = 0.0;
	nv_m_zombatMusic = 0.0;
	nv_m_zombatMusic2 = 0.0;
	nv_m_zombatMusic3 = 0.0;
	m_CIDamageMobLast = 0.0;
	m_bStopZombatMusic = true;
	m_tankAttacking = false;
	m_witchAttacking = false;
	m_witchBurning = false;
	m_witchExists = false;
	m_zombieChoirEntIndex = 0;

	m_fNVAdrenaline = 0;

	m_mobSpawned = false;
	m_tankExists = false;

	Q_strncpy(m_szCustomZombatString, "", CUSTOM_SUFFIX_SIZE);

	m_wanderWitchMusicTimer.Reset();
	m_bPlayingWWitchMusic = false;

	m_hWitchesInRange.RemoveAll();

}
void Music::Reset( void )
{
	Init();
	SendCommand( "Reset", NULL, NULL, -1 );
}

static void WriteSong( char const *pchSoundName )
{
	unsigned int hash = soundemitterbase->HashSoundName( pchSoundName );
	bool bValidHash = soundemitterbase->IsValidHash( hash );
	if ( bValidHash )
	{
		WRITE_UBITLONG( 1, 1 );
		WRITE_UBITLONG( hash, 32 );
	}
	else
	{
		WRITE_UBITLONG( 0, 1 );
		WRITE_STRING( pchSoundName );
	}
}
//--------------------------------------------------------------------------------------------------------
void Music::PlayMusic( const char *sound, int iEntIndex, float fadeTime, bool bBroadcastToOthers, bool position )
{
	Play( sound, iEntIndex, fadeTime, bBroadcastToOthers, position );
}
//--------------------------------------------------------------------------------------------------------
void Music::Play( const char *sound, int emitIndex, float fadeTime, bool bBroadcastToOthers, bool position )
{
	if(!MusicManagerOn.GetInt())
		return;
	
	if(!m_me)
	{
		MusicMsg("!m_me\n");
		return;
	}

	// L4D1 survivors are non-spectatable bots
	if ( m_me->GetTeamNumber() == TEAM_L4D1_SURVIVOR )
		return;
	
	if ( !sound )
		return;

	if(emitIndex < 0)
	{
		MusicMsg("Invalid emit entity index: %i\n", emitIndex);
		return;
	}

	int meIndex = m_me->entindex();
	if(meIndex < 0)
	{
		MusicMsg("Invalid play entity index: %i\n", meIndex);
		return;
	}

	// specialty commands skip parameters
	if(!Q_stristr(sound, "Checkpoint"))
	{
	
		// does sound actually exist?
		CSoundParameters params;
		if ( !CBaseEntity::GetParametersForSound( sound, params, NULL ) )
		{
			MusicMsg("PlayCommand: Unable to find sound %s\n", sound);
			return;
		}
		// pre-check sound parameters
		if ( params.gameData )
		{
			// Look up parameters from sound script
			int parameters = 0;
			const char *parametersString = params.gameData->GetString( "MusicParameters", "" );
			if ( parametersString && *parametersString )
			{
				if ( V_stristr( parametersString, "AFTER_DEATH" ) )
				{
					parameters |= AFTER_DEATH;
				}
				if ( V_stristr( parametersString, "AFTER_MISSION_END" ) )
				{
					parameters |= AFTER_MISSION_END;
				}
			}
			if ( !m_me->IsAlive() && !(parameters & AFTER_DEATH) )
				return;
			
			if ( TheDirector->IsMissionOver() && !(parameters & AFTER_MISSION_END) )
				return;
		}
	}

	// set recipients to all players as all need to be updated by each
	CRecipientFilter filter;
	for( int i=1; i <= gpGlobals->maxClients; ++i )
	{
		CBasePlayer *player = UTIL_PlayerByIndex( i );

		// players only
		if ( !player)
			continue;
		if ( !player->IsPlayer())
			continue;

		if ( player->IsSplitScreenPlayer() )
			continue;

		filter.AddRecipient( player );
	}
	filter.MakeReliable();

	// are we sending position?
	CBaseEntity *entity = NULL;
	if(position)
	{
		entity = UTIL_EntityByIndex( emitIndex );
	}

	// See if sound is in dictionary
	if ( !bBroadcastToOthers )
	{
		// receiving function uses index to determine character class
		UserMessageBegin( filter, "MusicCmd" );
			WRITE_UBITLONG( entity ? MUSIC_PLAYPOS : MUSIC_PLAY, MUSIC_CMD_ENCODE_BITS );
			WRITE_UBITLONG( meIndex, m_nPlayerIndexEncodeBits );
			WriteSong(sound);
			WRITE_FLOAT(fadeTime);
			WRITE_UBITLONG( emitIndex + 1, MUSIC_ENTITY_INDEX_BITS );
			if(entity)
			{
				WRITE_VEC3_INTEGRAL(entity->GetAbsOrigin());
			}
		MessageEnd();
	}
	else
	{
		CTeam *team = GetGlobalTeam( TEAM_SURVIVOR );

		int i;
		for( i = 0; i < team->GetNumPlayers(); ++i )
		{
			if (team->GetPlayer(i)->IsAlive())
			{
				int curIndex = team->GetPlayer(i)->entindex();

				// put together message
				int meIndex = m_me->entindex();
				if(meIndex == curIndex)
					continue;

				// one message per player
				UserMessageBegin( filter, "MusicCmd" );
					WRITE_UBITLONG( entity ? MUSIC_PLAYPOS : MUSIC_PLAY, MUSIC_CMD_ENCODE_BITS );
					WRITE_UBITLONG( curIndex, m_nPlayerIndexEncodeBits );
					WriteSong(sound);
					WRITE_FLOAT(fadeTime);
					WRITE_UBITLONG( emitIndex + 1, MUSIC_ENTITY_INDEX_BITS );
					if(entity)
					{
						WRITE_VEC3_INTEGRAL(entity->GetAbsOrigin());
					}
				MessageEnd();
			}
		}
	}
}
 
void Music::StopMusic( const char *sound, float fadeTime , bool track )
{
	StopPlaying( sound, fadeTime, track );
}
//--------------------------------------------------------------------------------------------------------
void Music::StopPlaying( const char *sound, float fade, bool track )
{
	if(!MusicManagerOn.GetInt())
		return;
	
	char entIndex = (char) m_me->entindex();

	CRecipientFilter filter;
	for( int i=1; i <= gpGlobals->maxClients; ++i )
	{
		CBasePlayer *player = UTIL_PlayerByIndex( i );
		if ( !player )
			continue;

		if ( !player->IsPlayer())
			continue;

		if ( player->IsSplitScreenPlayer() )
              continue;

		filter.AddRecipient( player );
	}

	filter.MakeReliable();
	UserMessageBegin( filter, "MusicCmd" );
		WRITE_UBITLONG( track ? MUSIC_STOPTRACK : MUSIC_STOP, MUSIC_CMD_ENCODE_BITS );
		WRITE_UBITLONG( entIndex, m_nPlayerIndexEncodeBits );
		WriteSong(sound);
		WRITE_FLOAT(fade);
	MessageEnd();

}

//--------------------------------------------------------------------------------------------------------
void Music::SendCommand( const char *cmd, const char *pArgOne, const char *pArgTwo, int iEntityArg )
{
	if(!MusicManagerOn.GetInt())
		return;
	
	char entIndex = (char) m_me->entindex();

	CRecipientFilter filter;
	for( int i=1; i <= gpGlobals->maxClients; ++i )
	{
		CBasePlayer *player = UTIL_PlayerByIndex( i );
		if ( !player )
			continue;

		if ( !player->IsPlayer())
			continue;

		if ( player->IsSplitScreenPlayer() )
              continue;

		filter.AddRecipient( player );
	}

	filter.MakeReliable();
	UserMessageBegin( filter, "MusicCmd" );
		WRITE_UBITLONG( MUSIC_CMD, MUSIC_CMD_ENCODE_BITS );
		WRITE_UBITLONG( entIndex, m_nPlayerIndexEncodeBits );
		WRITE_STRING(cmd);
		WRITE_STRING(pArgOne);
		WRITE_STRING(pArgTwo);
		WRITE_UBITLONG( iEntityArg + 1, MUSIC_ENTITY_INDEX_BITS );
	MessageEnd();

}


float ScalarDeltaMeter::UpdateMeterMax(float value, float decayTime, bool slowIn, bool reverse)
{
	float oldMeter = m_meter;

	if((!reverse && value > m_meter) ||
		(reverse && value < m_meter) )
	{
		// needs slowin logic
		m_meter = clamp(value, 0.0, 1.0);
		if(reverse)
		{
			m_decayTimer.Start(decayTime*(1.0 - m_meter));
		}
		else
		{
			m_decayTimer.Start(decayTime*m_meter);
		}
	}
	else
	{
		if(slowIn)
			m_meter = SimpleSplineRemapVal( clamp(m_decayTimer.GetRemainingTime(), 0.0, decayTime), 0.0, decayTime, 0.0, 1.0);
		else
			m_meter = RemapVal( clamp(m_decayTimer.GetRemainingTime(), 0.0, decayTime), 0.0, decayTime, 0.0, 1.0);

		if(reverse)
		{
			m_meter = 1.0 - m_meter;
		}
	}

	m_meter = clamp(m_meter, 0.0, 1.0);
	return m_meter - oldMeter;
}

float ScalarDeltaMeter::UpdateMeter(float deltaValue, float incrementFactor, float decayTime, bool slowIn, bool reverse)
{
	float oldMeter = m_meter;

	// TODO: reverse not implemented!
	if(deltaValue > 0.0)
	{		
		// needs slowin logic
		m_meter += deltaValue * incrementFactor;
		m_meter = clamp(m_meter, 0.0, 1.0);
		m_decayTimer.Start(decayTime*m_meter);
	}
	else
	{
		if(slowIn)
			m_meter = SimpleSplineRemapVal( clamp(m_decayTimer.GetRemainingTime(), 0.0, decayTime), 0.0, decayTime, 0.0, 1.0);
		else
			m_meter = RemapVal( clamp(m_decayTimer.GetRemainingTime(), 0.0, decayTime), 0.0, decayTime, 0.0, 1.0);

	}
	m_meter = clamp(m_meter, 0.0, 1.0);
	return m_meter - oldMeter;
}

// calculates delta
float ScalarDeltaMeter::UpdateMeterDelta(float curValue, float incrementFactor, float decayTime, bool slowIn, bool invertDelta, bool reverse)
{
	// TODO: reverse not implemented!
	if(m_oldValue == 0.0)
	{
		m_oldValue = curValue;
		return 0.0;
	}
	float deltaValue;
	if(invertDelta)
		deltaValue = m_oldValue - curValue;
	else
		deltaValue = curValue - m_oldValue;

	m_oldValue = curValue;

	return UpdateMeter(deltaValue, incrementFactor, decayTime, slowIn);
}


// ducking mechanism
float GetDuckValue(float value, float threshMin, float threshMax, float duckMin, float duckMax)
{
	return 1.0 - RemapVal( clamp(value, threshMin, threshMax), threshMin, threshMax, duckMin, duckMax);
}
float ClampRemap(float value, float threshMin, float threshMax, float duckMin, float duckMax)
{
	return RemapVal( clamp(value, threshMin, threshMax), threshMin, threshMax, duckMin, duckMax);
}

//----------------------------------------------------------------------------------------------------------
class InfectedCollector
{
public:

	InfectedCollector() : m_commonInfectedVector(0,32) {}

	bool operator() ( INextBot *bot )
	{
		CBaseCombatCharacter *pBCC = bot->GetEntity();
		Infected *infected = ( pBCC ) ? pBCC->MyInfectedPointer() : NULL;
		if ( infected && !infected->IsMarkedForDeletion() )
		{
			m_commonInfectedVector.AddToTail( infected );
		}
		return true;
	}
	CUtlVector< Infected * > m_commonInfectedVector;
};


struct CIEntry
{
public:
	CIEntry() {}

	Infected *m_infected;
	float m_dist;
};


inline bool InfectedDistLessFunc( const CIEntry &left, const CIEntry &right )
{
	return left.m_dist < right.m_dist;
}

void Music::CollectZombieData(void)
{
	float CIRangeMax = MusicDynamicAttackCIRangeMax.GetFloat();
	float attackCINearMax = MusicDynamicAttackCINearMax.GetFloat();
	float attackCICloseMax = MusicDynamicAttackCICloseMax.GetFloat();
	float attackCIVeryCloseMax = MusicDynamicAttackCIVeryCloseMax.GetFloat();

	// percentage of total per
	float incrementPerAttackCI = 1.0 / MusicDynamicAttackCIRangeNum.GetFloat();

	// prep
	//m_CIAllDistList.RemoveAll();
	//m_CIAllList.RemoveAll();
	//m_CIAttackDistList.RemoveAll();
	m_CIAttackList.RemoveAll();
	m_CIWanderList.RemoveAll();

	m_CITotalDistList.RemoveAll();
	m_CITotalList.RemoveAll();

	InfectedCollector collector;
	TheNextBots().ForEachBot( collector );

	m_cumAttackCIVeryClose = 0.0;
	m_numAttackCIVeryClose = 0;
	m_cumAttackCIClose = 0.0;
	m_numAttackCIClose = 0;
	m_cumAttackCINear = 0.0;
	m_numAttackCINear = 0;
	m_cumAttackCIWithTarget = 0.0;
	m_numAttackCIWithTarget = 0;
	m_numAllCIInRange = 0;
	m_numAttackCIInRange = 0;
	m_numWanderCIInRange = 0;
	m_numAttackCITotal = 0;
	m_numWanderCITotal = 0;
	m_numCITotal = collector.m_commonInfectedVector.Count();

	// sort the whole mess first
	CUtlVector<CIEntry> sortedList;
	sortedList.EnsureCapacity( m_numCITotal );

	for( int i = 0; i < m_numCITotal; i++)
	{	
		Infected *infected = collector.m_commonInfectedVector[i];
		if ( infected->IsDying() )
			continue;

		float dist = infected->GetRangeTo(m_me->GetAbsOrigin());
		int index = sortedList.AddToTail();
		sortedList[index].m_dist = dist;
		sortedList[index].m_infected = infected;
	}

	int idx = 0;
	if ( sortedList.Count () )
	{
		std::make_heap( sortedList.Base(), sortedList.Base() + sortedList.Count(), InfectedDistLessFunc ); 
		std::sort_heap( sortedList.Base(), sortedList.Base() + sortedList.Count(), InfectedDistLessFunc ); 

		m_CITotalList.EnsureCapacity( sortedList.Count() );
		m_CITotalDistList.EnsureCapacity( sortedList.Count() );

		for ( int i = 0; i < sortedList.Count(); i++ )
		{
			Infected *infected = sortedList[i].m_infected;
			float dist = sortedList[i].m_dist;
			
			// not excluding anything
			m_CITotalList.AddToTail(infected);
			m_CITotalDistList.AddToTail(dist);

			// this stuff only applies to common infected
			if(infected->GetClass() == ZOMBIE_NORMAL)
			{
				if(infected->GetBodyInterface()->IsArousal( IBody::INTENSE ))
				{
					m_numAttackCITotal++;

					if(dist < CIRangeMax)
					{
						m_CIAttackList.AddToTail(infected);
						//m_CIAttackDistList.AddToTail(dist);
						m_numAttackCIInRange++;
						if(MixDynamicDebugCI.GetInt() > 0 && m_me->entindex() == 1)
							NDebugOverlay::Cross3D(infected->GetAbsOrigin(), 24, 255, 0, 255, true, 0.02);


						// ------------------------------------------------------------------
						// "near" infected
						// ------------------------------------------------------------------
						if(dist <= attackCINearMax)
						{
							m_numAttackCINear++;
							m_cumAttackCINear += (1.0 - RemapVal(dist, 0.0, attackCINearMax, 0.0, 1.0))* incrementPerAttackCI;
						}

						// ------------------------------------------------------------------
						// "close" infected
						// ------------------------------------------------------------------
						if(dist <= attackCICloseMax)
						{
							m_numAttackCIClose++;
							m_cumAttackCIClose += (1.0 - RemapVal(dist, 0.0, attackCICloseMax, 0.0, 1.0))* incrementPerAttackCI;
						}

						// ------------------------------------------------------------------
						// very "close" infected
						// ------------------------------------------------------------------
						if(dist <= attackCIVeryCloseMax)
						{					
							m_numAttackCIVeryClose++;
							m_cumAttackCIVeryClose += (1.0 - RemapVal(dist, 0.0, attackCIVeryCloseMax, 0.0, 1.0))* incrementPerAttackCI;
						}

						// ------------------------------------------------------------------
						// infected with a target
						// ------------------------------------------------------------------
						CBaseEntity *threat = infected->GetVisionInterface()->GetPrimaryRecognizedThreat();
						if(threat)
						{
							m_numAttackCIWithTarget++;
							m_cumAttackCIWithTarget +=  1.0 / 30.0;
						}

							// cull unwanted zombie sound
						if(idx < MixDynamicMaxCIEmitters.GetInt())
						{
							infected->m_mixDynamicFilter.AddRecipient( m_me );
							idx++;
							if(MixDynamicDebugCI.GetInt() > 0 && m_me->entindex() == 1 )
								NDebugOverlay::Cross3D(infected->GetAbsOrigin(), 48, 0, 0, 255, true, .02);
						}
						else
						{
							infected->m_mixDynamicFilter.RemoveRecipient( m_me );
						}
					}
				}
				else
				{
					m_numWanderCITotal++;

					if(dist < CIRangeMax)
					{
						m_CIWanderList.AddToTail(infected);
						m_numWanderCIInRange++;
						if(MixDynamicDebugCI.GetInt() > 0 && m_me->entindex() == 1)
							NDebugOverlay::Cross3D(infected->GetAbsOrigin(), 24, 0, 255, 0, true, .02);
					
					}
				}
			}
		}
	}

	// add wanderers to list of recipients after crucial attackers
	for( int i = 0; i < m_CIWanderList.Count(); i++)
	{
		Infected *infected = m_CIWanderList[i];

		if(idx <= MixDynamicMaxCIEmitters.GetInt())
		{
			infected->m_mixDynamicFilter.AddRecipient( m_me );
			idx++;
		}
		else
		{
			infected->m_mixDynamicFilter.RemoveRecipient( m_me );
		}
	}

	// force the closest n attacking zombies to vocalize
	for( int i = 0; i <= MixDynamicNumAttackVoxCI.GetInt() && i < m_CIAttackList.Count(); i++)
	{
		Infected *infected = m_CIAttackList[i];
		infected->Vocalize("Zombie.RageAtVictim");
	}

	m_cumAttackCIInRange = ((float)m_numAttackCIInRange) * incrementPerAttackCI;
	m_cumWanderCIInRange = ((float)m_numWanderCIInRange) * incrementPerAttackCI;

}

//---------------------------------------------------
// Update per client playing metrics.
//---------------------------------------------------
void Music::UpdateMeters( void )
{
	// -----------------------------------------------------------------
	// track damage to player
	// -----------------------------------------------------------------
	// delta is inverted because as health goes down, meter goes up
	float curHealth = m_me->GetHealth();
//	float healthFactor = clamp(curHealth / 100.0, 0.0, 1.0);
//	float inverseHealthFactor = 1.0 - healthFactor;
	float duckDT = m_damageMeter.UpdateMeterDelta(curHealth,
				MusicDynamicDamageIncrement.GetFloat(),
				MusicDynamicDamageDecayTime.GetFloat(), false, true);

	// -----------------------------------------------------------------
	// track Gunfire
	// -----------------------------------------------------------------
	// set by player firing	
	float curGunFire = 0.0;
	if( m_firedWeapon )
	{ 
		CWeaponCSBase *pWeapon = m_me->GetActiveCSWeapon();
		if ( pWeapon )
		{
			curGunFire = pWeapon->GetCSWpnData().GetMusicGunfireRate();
		}	
	}
	m_firedWeapon = false;


	m_gunFireMeter.UpdateMeter(curGunFire,
								MusicDynamicGunFireIncrement.GetFloat(),
								MusicDynamicGunFireDecayTime.GetFloat());

	m_gunFireSlowMeter.UpdateMeter(curGunFire,
									MusicDynamicGunFireSlowIncrement.GetFloat(),
									MusicDynamicGunFireSlowDecayTime.GetFloat());

	// -----------------------------------------------------------------
	// do damage
	// -----------------------------------------------------------------
	// set by player firing	
	m_doDamageMeter.UpdateMeter( m_doDamage,
								MusicDynamicDoDamageIncrement.GetFloat(),
								MusicDynamicDoDamageDecayTime.GetFloat() );
	m_doDamage = 0.0;

	// -------------------------------------------------------------------
	// slow decay of how many zombies we can see
	// -------------------------------------------------------------------
	float curSightZombieFactor = ((float)m_mobApproachingNear) / ZombieMobMusicSize.GetFloat();
	m_zombieSightMeter.UpdateMeterMax( curSightZombieFactor, MusicDynamicCISightDecayTime.GetFloat());

	// -------------------------------------------------------------------
	// looking for WITCH
	// -------------------------------------------------------------------
	bool bWitchesAreWandering = IsTimeOfDayBetween( TIME_MORNING, TIME_DUSK );
	bool bWitchWasExisting = m_witchExists;
	bool bWitchWasAttacking = m_witchAttacking;
	bool bWitchWasBurning = m_witchBurning;
	m_witchExists = false;
	m_witchAttacking = false;
	m_witchBurning = false;

	nv_m_witchRage = 0.0;
	float fClosestWitchDist = Square( MAX_COORD_FLOAT );
	int iClosestWitchIndex = 0;
	Infected *pClosestWitch = NULL;
	for( int i = 0; i < m_CITotalList.Count(); i++)
	{
		Infected *infectedNextBot = m_CITotalList[i];

		ZombieClassType zombieClass = ZOMBIE_NORMAL;
		if( infectedNextBot )
			zombieClass = infectedNextBot->GetClass();

		if(zombieClass == ZOMBIE_WITCH)
		{
			// init
			if( !pClosestWitch )
			{
				pClosestWitch = infectedNextBot;
				iClosestWitchIndex = infectedNextBot->entindex();
			}

			ZombieBotBody *body = infectedNextBot->GetBodyInterface();
			if( !body )
				continue;

			// we have a witch
			m_witchExists = true;

			// attacking or burning?
			if (  body->IsArousal( IBody::INTENSE ) )
			{
				// if they're attacking get them out of the personal space list
				m_hWitchesInRange.FindAndRemove(infectedNextBot->GetRefEHandle());

				m_witchAttacking = true;

				if ( infectedNextBot->IsOnFire() )
				{
					m_witchBurning = true;
				}
			}
		
			if( !bWitchesAreWandering )
			{
				// calculate nearest witch
				TerrorNavArea *pWitchArea = infectedNextBot->GetLastKnownArea();
				TerrorNavArea *pMyArea = m_me->GetLastKnownArea();
				if ( pWitchArea && pMyArea )
				{
					float flSqrDistance = pMyArea->GetCenter().DistToSqr( pWitchArea->GetCenter() );
					float flMaxSearchPath = MusicDynamicWitchNearMax.GetFloat();
					if ( flSqrDistance < flMaxSearchPath * flMaxSearchPath )
					{
						ShortestPathCost cost;
						flSqrDistance = NavAreaTravelDistance( pMyArea, pWitchArea, cost, flMaxSearchPath );
						
						if ( flSqrDistance < 0 )
						{
							// If the path length exceeded flMaxSearchPath, then flSqrDistance == -1.
							flSqrDistance = Square( MAX_COORD_FLOAT );
						}
						else
						{
							// Square for sqrt below
							flSqrDistance *= flSqrDistance;
						}
					}
					else
					{
						// Witch too far away by linear distance test
						flSqrDistance = Square( MAX_COORD_FLOAT );
					}
					if( fClosestWitchDist > flSqrDistance )
					{
						fClosestWitchDist = flSqrDistance;
						iClosestWitchIndex = infectedNextBot->entindex();
						pClosestWitch = infectedNextBot;
					}
				}
				/*else
				{
					DevWarning("Witch Music Error: pWitchArea %d : pMyArea %d\n", pWitchArea, pMyArea);
				}*/
			}
		}
	}

	// standard witch play logic
	if( m_witchExists )
	{
		// We dealt with squared values above, so now we sqrt the
		// witch range to normalize it for the unchanged code below.
		fClosestWitchDist = sqrt( fClosestWitchDist );

		nv_m_witchRage = clamp(1.0 - RemapValClamped( fClosestWitchDist, MusicDynamicWitchNearMin.GetFloat(), MusicDynamicWitchNearMax.GetFloat(), .01, 1), 0.0, 1.0);

		if( m_witchBurning )
		{
			// a witch started burning
			if(	!bWitchWasBurning )
			{
				Play("Event.WitchBurning");
			}
		}
		else if ( m_witchAttacking )
		{
			// a witch started attacking
			if(	!bWitchWasAttacking )
			{
				Play( "Event.WitchAttack" );
			}
			else if( bWitchWasBurning )
			{
				Play( "Event.WitchAttack" );
			}
		}
		else if( !bWitchWasExisting && !bWitchesAreWandering )
		{
			if( pClosestWitch )
			{
				gender_t gender = pClosestWitch->GetGender();
				if( gender == GENDER_BRIDE )
				{
					Play("Event.WitchRageBride", iClosestWitchIndex, -1.0, false, true );
				}
				else
				{
					Play("Event.WitchRage", iClosestWitchIndex, -1.0, false, true );
				}
			}
		}
	}
	else if( bWitchWasExisting && !bWitchesAreWandering)
	{
		StopPlaying("Event.WitchRage", 1.0);
		StopPlaying("Event.WitchRageBride", 1.0);

	}
	if( bWitchWasBurning && !m_witchBurning )
	{
		StopPlaying("Event.WitchBurning", 2.0);
	}
	if( bWitchWasAttacking && ( !m_witchAttacking || m_witchBurning ))
	{
		StopPlaying( "Event.WitchAttack", 2.0 );
	}

	// handle wandering type
	if( bWitchesAreWandering && !m_witchBurning && !m_witchAttacking )
	{
		if( m_hWitchesInRange.Count() > 0 )
		{
			float fMinNearbySurvivorRatio = 1.0;
			// I'm in range of a witch's personal space, get the most aggravated
			for( int i = 0; i < m_hWitchesInRange.Count(); i++)
			{
				EHANDLE hWitch = m_hWitchesInRange[i];
				Infected *pWitch = dynamic_cast<Infected *>(hWitch.Get());

				if( pWitch )
				{
					fMinNearbySurvivorRatio = MIN( fMinNearbySurvivorRatio, pWitch->GetWitchNearbySurvivorRatio() );
				}
				else
				{
					m_hWitchesInRange.FastRemove(i);
					i--;
				}
			}

			if( m_wanderWitchMusicTimer.IsElapsed() )
			{
				if( fMinNearbySurvivorRatio < 0.25f )
				{
					Play( "Event.WanderingAngryWitch4" );
				}
				else if( fMinNearbySurvivorRatio < 0.5f )
				{
					Play( "Event.WanderingAngryWitch3" );
				}
				else if( fMinNearbySurvivorRatio < 0.75f )
				{
					Play( "Event.WanderingAngryWitch2" );
				}
				else
				{
					Play( "Event.WanderingAngryWitch" );
				}
				m_wanderWitchMusicTimer.Start( 2.5 );
				m_bPlayingWWitchMusic = true;
			}
		}
		else if ( m_bPlayingWWitchMusic )
		{
			StopPlaying("witchChoir", -1.0, true);
			m_bPlayingWWitchMusic = false;
		}
	}


	// ------------------------------------------------------------------
	// close and very close meters
	// ------------------------------------------------------------------
	m_attackCICloseMeter += (m_cumAttackCIClose - m_attackCICloseMeter) * MusicDynamicAttackCICloseDecay.GetFloat();
	m_attackCIVeryCloseMeter += (m_cumAttackCIVeryClose - m_attackCIVeryCloseMeter) * MusicDynamicAttackCIVeryCloseDecay.GetFloat();

	// ------------------------------------------------------------------
	// PZ in range check
	// ------------------------------------------------------------------
	CUtlVector< float > SIDistList;
	CUtlVector< CTerrorPlayer * > SIList;
	float SIInRangeMax = MusicDynamicSIInRangeMax.GetFloat();

	int numSIInRange = TheDirector->GetTacticalServices()->GetSpecialZombiesInRange( SIInRangeMax,
																					SIDistList,
																					SIList,
																					m_me);
		
	for(int i = 0; i < numSIInRange; i++)
	{
		// DevMsg("ZINRANGE: %i\n",  numSIInRange);
		
		float dist = SIDistList[i];
		CTerrorPlayer *player = SIList[i];
		int entIndex = player->entindex();
		// float range = 0.0;
		if(player->IsA(ZOMBIE_SMOKER))
		{
			OnSmokerAlert(entIndex, dist);
		}
		if(player->IsA(ZOMBIE_BOOMER))
		{
			OnBoomerAlert(entIndex, dist);
		}
		if(player->IsA(ZOMBIE_HUNTER))
		{
			OnHunterAlert(entIndex, dist);
		}
		if(player->IsA(ZOMBIE_CHARGER))
		{
			OnChargerAlert(entIndex, dist);
		}
		if(player->IsA(ZOMBIE_SPITTER))
		{
			OnSpitterAlert(entIndex, dist);
		}
		if(player->IsA(ZOMBIE_JOCKEY))
		{
			OnJockeyAlert(entIndex, dist);
		}
	}

	bool bSIInRange = numSIInRange > 0;

	// ------------------------------------------------------------------
	// damage duck = m_damageMeter FAND m_attackCIVeryClose
	// ------------------------------------------------------------------
	// attackCIVeryClose goes to 1.0 at 30 CI, we're scaling by 1/5 = at 6 CI
	float attackCIVeryCloseForDuck = RemapVal(m_attackCIVeryCloseMeter, 0, 0.2, 0.0, 1.0);
	float cumDamageForDuck = MIN(m_damageMeter.m_meter, attackCIVeryCloseForDuck);

	nv_m_CIDamageDuck = 1.0;
	if(duckDT != 0.0)
	{
		nv_m_CIDamageDuck = GetDuckValue(cumDamageForDuck,
							MusicDynamicCIDuckDamageMin.GetFloat(),
							MusicDynamicCIDuckDamageMax.GetFloat(),
							MusicDynamicCIDuckMin.GetFloat(),
							MusicDynamicCIDuckMax.GetFloat());
	}

	// ------------------------------------------------------------------
	// mob rules music = m_damageMeter AND m_attackCIVeryClose
	// ------------------------------------------------------------------
	// attackCIVeryClose goes to 1.0 at 30 CI, we're scaling by 1/3 = at 10 CI
	float attackCIVeryCloseForMob = RemapVal(m_attackCIVeryCloseMeter, 0, 0.25, 0.0, 1.0);

	// todo: this should scale by health level!!
	float cumDamageForMob = MIN(m_damageMeter.m_meter, attackCIVeryCloseForMob);

	float mapMob = ClampRemap(cumDamageForMob,
						MusicDynamicMobDamageMin.GetFloat(),
						MusicDynamicMobDamageMax.GetFloat(),
						MusicDynamicMobMin.GetFloat(),
						MusicDynamicMobMax.GetFloat());

	mapMob = cumDamageForMob < MusicDynamicMobDamageMin.GetFloat() ? 0.0 : mapMob;

	// give some decay to prevent pumping
	m_mobRulesMeter.UpdateMeterMax(mapMob, MusicDynamicMobDecayTime.GetFloat());

	// as health goes down, volume goes up
//	float curHealthLevel = RemapVal(inverseHealthFactor, 0.0, 1.0, MusicDynamicMobMin.GetFloat(), MusicDynamicMobMax.GetFloat());

	// cutoff bottom end of decay
	nv_m_CIDamageMob = m_mobRulesMeter.m_meter < .1 ? 0.0 : m_mobRulesMeter.m_meter;

	// best way to handle incapacitated logic
	nv_m_CIDamageMob *= m_me->IsIncapacitated() ? 0.0 : 1.0;

	// play and stop mobbed music
	if( nv_m_CIDamageMob != m_CIDamageMobLast )
	{
		if( nv_m_CIDamageMob == 0.0   )
		{
			StopPlaying("Event.Mobbed");
		}
		else if(m_CIDamageMobLast == 0.0 &&
			!m_me->IsIncapacitated())
		{
			m_bStopZombatMusic = true;
			Play("Event.Mobbed");
		}
	}
	// save for comparison
	m_CIDamageMobLast = nv_m_CIDamageMob;

	// -----------------------------------------------------------------
	// danger, threat + action meters
	// -----------------------------------------------------------------
	float fAction = (TheDirector->IsFinale() || m_ridden || m_pummeled || m_pounced || m_tongued || m_puked || TheDirector->IsTankInPlay() || m_witchAttacking) ? 1.0 : 0.0;
	fAction = MAX(MAX(fAction, RemapVal(m_cumAttackCIInRange, 0.0, 0.2, 0.0, 1.0)), m_gunFireMeter.m_meter);
	m_actionMeter.UpdateMeterMax(fAction, MusicDynamicActionDecay.GetFloat());

	// TODO: tank and witch not hooked up
	float fThreat = (bSIInRange || m_tankExists || m_witchExists) ? 1.0 : 0.0;
	fThreat = MAX(MAX(fThreat, m_cumWanderCIInRange), RemapVal(m_cumAttackCIInRange, 0.0, 0.5, 0.0, 1.0));
	m_threatMeter.UpdateMeterMax(fThreat, MusicDynamicThreatDecay.GetFloat(), false, true);

//	float fCalm = MAX((1.0 - fThreat), (1.0 - fAction));
	float fCalm = (1.0 - fAction);
	m_calmMeter.UpdateMeterMax(fCalm, MusicDynamicCalmDecay.GetFloat(), false, true);

	//float ambientVal = MIN(m_threatMeter.m_meter, m_calmMeter.m_meter);
	float ambientVal = m_calmMeter.m_meter;
	float ambientLevel = RemapVal(ambientVal, 0.3, 1.0, 0.0, 1.0);
	m_ambientMeter.UpdateMeterMax(ambientLevel, MusicDynamicAmbientDecay.GetFloat());
	float ambientVolume = clamp(RemapValClamped(m_ambientMeter.m_meter,
							MusicDynamicAmbientInMin.GetFloat(),
							MusicDynamicAmbientInMax.GetFloat(),
							MusicDynamicAmbientOutMin.GetFloat(),
							MusicDynamicAmbientOutMax.GetFloat()), 0.0, 1.0);

	// no ambient music if witch alert is playing
	ambientVolume *= clamp((1.0 - nv_m_witchRage), 0.0, 1.0);
	nv_m_ambientVolume = ambientVolume;

	// ------------------------------------------------------------------
	// mob choir
	// ------------------------------------------------------------------
	if(m_ambientMeter.m_meter > 0.2)
	{
		if(m_mobChoirTimer.IsElapsed() && m_numWanderCIInRange > 0 && m_zombieChoirEntIndex == 0)
		{
			m_mobChoirTimer.Start(MusicDynamicMobChoirIntervalBeats.GetFloat() * ((float)RandomInt(1,MusicDynamicMobChoirIntervalRandMultMax.GetInt())) * (60.0 / MusicDynamicMobChoirBPM.GetFloat()));
			int zombieSinger = RandomInt(0, m_numWanderCIInRange - 1);
			m_zombieChoirEntIndex = m_CIWanderList[zombieSinger]->entindex();
			m_zombieChoirEntTimer.Start(0.1);
		}
		else if( m_zombieChoirEntIndex > 0 && m_zombieChoirEntTimer.IsElapsed())
		{
			if( IsL4D1() )
			{
				Play("Event.ZombieChoir_L4D1", m_zombieChoirEntIndex, -1.0, false, true);
			}
			else
			{
				Play("Event.ZombieChoir", m_zombieChoirEntIndex, -1.0, false, true);
			}
			m_zombieChoirEntIndex = 0;
		}
	}

	// -----------------------------------------------------------------
	// solo success
	// -----------------------------------------------------------------
	// set by player firing	
	float notDamageSoloSuccess = RemapValClamped(1.0 - m_damageMeter.m_meter, MusicDynamicSoloSuccessDamageMin.GetFloat(), 1.0, 0.0, 1.0);
	float soloSuccess = MIN(m_doDamageMeter.m_meter, notDamageSoloSuccess);
	//float soloSuccess = MIN(m_attackCIVeryCloseMeter, notDamageSoloSuccess);

	m_soloSuccessMeter.UpdateMeterDelta(soloSuccess,
						MusicDynamicSoloSuccessIncrement.GetFloat(),
						MusicDynamicSoloSuccessDecayTime.GetFloat());

	nv_m_zombatMusic2 = RemapValClamped(m_doDamageMeter.m_meter, 0.0, 0.5, 0.0, 1.0);

	// ------------------------------------------------------------------
	// play combat music
	// ------------------------------------------------------------------
	if(MusicDynamicOn.GetInt() > 0 )
	{
		if ( m_me->GetTeamNumber() == TEAM_SURVIVOR )
		{
			// ZOMBAT music is for successful battle of spawned mobs
			// this is messy
			if(	m_mobApproachingNear > 0 &&
				!CTerrorGameRules::IsScavengeMode() &&
				(m_playingZombatMusic == 0.0 &&
				!m_me->IsIncapacitated() &&
				!TheDirector->IsTankInPlay() &&
				!m_witchAttacking ))
			{
				m_bStopZombatMusic = false;
				m_playingZombatMusic = 1.0;

				// start clean
				m_doDamageMeter.Reset();
	
				char str[CUSTOM_SUFFIX_SIZE];
		//		if( ! ( Q_strlen( m_szCustomZombatString ) > 0 ) )
		//		{


				if ( IsL4D1() )
				{
					Play( "Event.ZombatIntro_L4D1");
				}
				else
				{
					int iZombatBase = RandomInt(1, 11);
					Q_snprintf( str, CUSTOM_SUFFIX_SIZE, "Event.Zombat_Intro_%i", iZombatBase );
					Play(str);

				}

				CWorld *pWorld = GetWorldEntity();
				const char *postFixStr = pWorld->GetMusicPostFixString();
				if( !V_stricmp( postFixStr, "ThePassing") )
				{
					Play( "Event.Zombat_ThePassing");
				}


				if ( IsL4D1() )
				{
					Play("Event.Zombat2_L4D1");
					Play("Event.Zombat3_L4D1");
				}
				else
				{
					AppendZombatMissionStr("Event.Zombat2_Intro", str );
					Play(str);
					AppendZombatMissionStr("Event.Zombat3_Intro", str );
					Play(str);
				}

			}

			// stopping the music 
			if( m_playingZombatMusic > 0.0 )
			{
				if(	MAX(m_zombieSightMeter.m_meter, m_gunFireSlowMeter.m_meter) < 0.01 ||
					m_bStopZombatMusic || m_me->IsIncapacitated() ||
					TheDirector->IsTankInPlay() || m_witchAttacking ||
					(m_numAttackCITotal <= TheDirector->GetMusicDynamicMobStopSize() &&
					m_numAttackCIWithTarget <= TheDirector->GetMusicDynamicMobScanStopSize() ) )
				{
					m_mobApproachingNear = 0;
					m_bStopZombatMusic = true;
					m_playingZombatMusic = 0.0;

					CWorld *pWorld = GetWorldEntity();
					const char *postFixStr = pWorld->GetMusicPostFixString();
					if( !V_stricmp( postFixStr, "ThePassing") )
					{
						StopPlaying( "zombat_tp", 2.0, true);
					}

					StopPlaying("zombat", 2.0, true);
					StopPlaying("zombat2", 2.0, true);
					StopPlaying("zombat2c", 2.0, true);
					StopPlaying("zombat3", 2.0, true);
				}
			}
		}
		else if ( m_playingZombatMusic > 0.0 )		// stop this music for non-survivors
		{
			m_mobApproachingNear = 0;
			m_bStopZombatMusic = true;
			m_playingZombatMusic = 0.0;

			StopPlaying("zombat", 2.0, true);
			StopPlaying("zombat2", 2.0, true);
			StopPlaying("zombat2c", 2.0, true);
			StopPlaying("zombat3", 2.0, true);

			CWorld *pWorld = GetWorldEntity();
			const char *postFixStr = pWorld->GetMusicPostFixString();
			if( !V_stricmp( postFixStr, "ThePassing") )
			{
				StopPlaying( "zombat_tp", 2.0, true);
			}


		}
		// -----------------------------------------------------------------
		// Mob rules music during combat
		// -----------------------------------------------------------------
		float val = RemapVal(m_cumAttackCIClose, MusicDynamicMobActionCloseMin.GetFloat(), MusicDynamicMobActionCloseMax.GetFloat(), MusicDynamicMobActionMin.GetFloat(), MusicDynamicMobActionMax.GetFloat()); 
		nv_m_zombatMusic3 = clamp( val, 0.0f, 1.0f );	// clamp to 1.0f for networking
	}


	// ------------------------------------------------------------------
	// DISPLAY
	// ------------------------------------------------------------------
	if(MusicDynamicDataDebug.GetInt() && m_me->entindex() == 1)
	{
#if 0
		int numDisp = 13;
		// testing debug
		char text[128];
		float aV = m_zombieSightMeter.m_meter;
		Q_snprintf( text, 128, "m_zombieSightMeter: %f ", aV);
		DEBUG_DrawScalarMeter( aV, text, 0 , numDisp);
#endif

	}
}

//--------------------------------------------------------------------------------------------------------
void Music::Update( void )
{
	// switch
	if(!MusicManagerOn.GetInt())
		return;

	// lighten the load
	if(!m_updateIntervalTimer.IsElapsed())
		return;

	m_updateIntervalTimer.Start(MusicDynamicUpdateInterval.GetFloat());


	// bandaid for random tank music problems
	if(TheDirector->IsTankInPlay())
	{
		m_tankExists = true;
		if ( !m_tankAttacking )
		{
			OnBossApproaching();
		}
	}
	else if ( m_tankExists )
	{
		m_tankExists = false;
		OnBossDefeated(ZOMBIE_TANK);
	}

	// handle survivors
	if ( m_me->GetTeamNumber() == TEAM_SURVIVOR || CTerrorGameRules::HasPlayerControlledZombies())
	{
		// do a global collection of common infected (and witch)
		// do this while in spawn area because it effects wandering zombie sounds
		CollectZombieData();

		// a mob was spawned we need to re-stagger the update times
		if( m_mobSpawned )
		{
			m_mobSpawned = false;
			// spread the update out over all the different players
			if( CTerrorGameRules::HasPlayerControlledZombies() )
			{
				m_updateIntervalTimer.Start((MusicDynamicUpdateInterval.GetFloat() / 8.0) * (float) m_me->entindex());
			}
			else
			{
				m_updateIntervalTimer.Start((MusicDynamicUpdateInterval.GetFloat() / 4.0) * (float) m_me->entindex());
			}
		}

		// handle all situation dependent music
		UpdateMeters();

		// for now don't start non-event music cues until we leave the checkpoint
		if ( !m_me->HasDoneOnLeavingCheckpoint() )
		{
			return;
		}


		// handle ambient states
		if( (m_threatMeter.m_meter == 0.0 || TheDirector->GetTempoState() == CDirector::RELAX) && m_safeMusicTimer.IsElapsed())
		{
			m_isSafeMusicPending = true;
		}
		else
		{
			m_isSafeMusicPending = false;
		}

		if( nv_m_ambientVolume > 0.0 && 
			m_ambientMusicTimer.IsElapsed() && 
			!CTerrorGameRules::IsSurvivalMode() &&
			!CTerrorGameRules::IsScavengeMode())
		{
			m_isAmbientMusicPending = true;
		}
		else
		{
			m_isAmbientMusicPending = false;
		}

		// if ambient music's been played but now we're at 0.0 volume stop it
		if( m_ambientMusicPlayed && nv_m_ambientVolume == 0.0 )
		{
			m_ambientMusicPlayed = false;

			char str[CUSTOM_SUFFIX_SIZE];
			AppendMissionStr("Event.DangerAtmosphere", str );
			StopPlaying(str, 0.0);
		}	

		// play some disturbing ambient music every now and then
		if ( m_isSafeMusicPending )
		{
			if(m_calmTimer.IsElapsed())
			{
				char str[CUSTOM_SUFFIX_SIZE];
				AppendMissionStr("Event.SafeAtmosphere", str );
				Play(str);

				m_safeMusicTimer.Start( MusicCalmMinInterval.GetFloat() + 10.0 );
				m_isSafeMusicPending = false;
				m_calmTimer.Start(3.0);
			}
		}
		else if ( m_isAmbientMusicPending )
		{
			if(m_calmTimer.IsElapsed())
			{

				char str[CUSTOM_SUFFIX_SIZE];
			//	AppendMissionStr("Event.SafeAtmosphere", str );
			//	StopPlaying(str, 2.0);

				AppendMissionStr("Event.DangerAtmosphere", str );
				Play(str);

				m_ambientMusicPlayed = true;
				m_ambientMusicTimer.Start( MusicCalmMinInterval.GetFloat() );
				m_isAmbientMusicPending = false;
				m_calmTimer.Start(3.0);
			}
		}
		else
		{
			// reset unless it's calm
			m_calmTimer.Start(3.0);
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void Music::ClearDeathDSP( void )
{
	// Clear any death dsp remaining from restart
	if ( m_me->IsNetClient() )
	{
		CSingleUserRecipientFilter user( m_me );
		enginesound->SetPlayerDSP( user, 0, false );
	}
}

//--------------------------------------------------------------------------------------------------------
void Music::PlayMomentOfSilence( void )
{
	Play( TheDirector->GetMusicBanks()->GetMomentOfSilence() );
}

// --------------------------------------------------------------------
// set the networked checkpoint variable
// --------------------------------------------------------------------
int Music::GetInCheckPoint( void )
{
	return nv_m_inCheckpoint.Get();
}
void Music::SetCheckPoint(int checkPointStatus)
{
	if(!MusicManagerOn.GetInt())
		return;

	nv_m_inCheckpoint = checkPointStatus;
}


bool Music::IsL4D1( void )
{
	if( CTerrorGameRules::FastGetSurvivorSet() == L4D1_SURVIVORS )
	{
		return true;
	}
	return false;

}
void Music::AppendMissionStr(char *src, char *dst )
{
	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		Q_snprintf(dst, CUSTOM_SUFFIX_SIZE , "%s_%s", src, "Survival");
	}
	else
	{
		CWorld *pWorld = GetWorldEntity();
		const char *postFixStr = pWorld->GetMusicPostFixString();
		Q_snprintf(dst, CUSTOM_SUFFIX_SIZE , "%s_%s", src, postFixStr);
	}
}

void Music::AppendZombatMissionStr(char *src, char *dst )
{
	if( ! ( Q_strlen( m_szCustomZombatString ) > 0 ) )
	{
		AppendMissionStr( src, dst );
	}
	else
	{
		Q_snprintf(dst, CUSTOM_SUFFIX_SIZE , "%s_%s", src, m_szCustomZombatString );
	}
}



//-------------------------------------------------------------------------------------------------------------
/**
 * we are preparing to start our journey
 */
void Music::OnMissionStart( void )
{
	MusicMsg( "%s Music::OnMissionStart\n", m_me->GetPlayerName() );

	Reset();

	SetCheckPoint(START_CHECKPOINT);

}

//-------------------------------------------------------------------------------------------------------------
void Music::OnLeaveMissionStartArea( void )
{

	MusicMsg( "%s Music::OnLeaveMissionStartArea\n", m_me->GetPlayerName() );

	SetCheckPoint(NOT_IN_CHECKPOINT);

	StopPlaying( "checkpoint_0", 3.0);

	char str[CUSTOM_SUFFIX_SIZE];
	AppendMissionStr("Event.LeavingSafety", str );
	Play(str);
	AppendMissionStr("Event.StartAtmosphere", str );
	Play(str);

	m_safeMusicTimer.Start( MusicCalmMinInterval.GetFloat() + 10 );
	m_ambientMusicTimer.Start( MusicCalmMinInterval.GetFloat() );

}

void Music::OnEnterSurvival( void )
{
	MusicMsg( "%s Music::OnEnterSurvival\n", m_me->GetPlayerName() );

	Reset();

	SetCheckPoint(SURVIVAL);


	m_safeMusicTimer.Start( MusicCalmMinInterval.GetFloat() + 10 );
	m_ambientMusicTimer.Start( MusicCalmMinInterval.GetFloat() );

}

void Music::OnSurvivalStart( void )
{
	MusicMsg( "%s Music::OnSurvivalStart\n", m_me->GetPlayerName() );
	StopPlaying( "all", 1.0 );
	Play( "Event.SurvivalStart" );
}

//-------------------------------------------------------------------------------------------------------------
/**
 * we are in a checkpoint, safe for the moment, but preparing to move on
 */
void Music::OnCheckpointReached( void )
{
	MusicMsg( "%s Music::OnCheckpointReached\n", m_me->GetPlayerName() );

	Reset();

	SetCheckPoint(MID_CHECKPOINT);
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we are in the checkpoint before the finale, safe for the moment, but preparing to move on
 */
void Music::OnFinaleCheckpointReached( void )
{
	MusicMsg( "%s Music::OnFinaleCheckpointReached\n", m_me->GetPlayerName() );

	Reset();

	SetCheckPoint(FINALE_CHECKPOINT);
}


//-------------------------------------------------------------------------------------------------------------
void Music::OnLeaveCheckpoint( void )
{
	MusicMsg( "%s Music::OnLeaveCheckpoint\n", m_me->GetPlayerName() );

	SetCheckPoint(NOT_IN_CHECKPOINT);	

	StopPlaying( "checkpoint_2", 3.0);

	// scavenge mode this is round start
	if( CTerrorGameRules::IsScavengeMode() )
	{
		return;
	}


	char str[CUSTOM_SUFFIX_SIZE];
	AppendMissionStr("Event.LeavingSafety", str );
	Play(str);

	AppendMissionStr("Event.StartAtmosphere", str );
	Play(str);

	m_safeMusicTimer.Start( MusicCalmMinInterval.GetFloat() + 10 );
	m_ambientMusicTimer.Start( MusicCalmMinInterval.GetFloat() );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we have reached and are looking at landmark place in the mission
 */
void Music::OnLandmarkRevealed( string_t eventName )
{
	MusicMsg( "%s Music::OnLandmarkRevealed\n", m_me->GetPlayerName() );

	Play( STRING( eventName ) );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * a "boss" enemy encounter is imminent
 */
void Music::OnBossApproaching( void )
{
	MusicMsg( "%s Music::OnBossApproaching\n", m_me->GetPlayerName() );

	m_bStopZombatMusic = true;

	m_tankAttacking = true;

	if ( TheDirector->ShouldPlayBossMusic() )
	{
		Play( "Event.Tank" );
	}
}

//-------------------------------------------------------------------------------------------------------------
/**
 * The "boss" has been defeated - end the music
 */
void Music::OnBossDefeated( ZombieClassType bossType )
{
	if(bossType == ZOMBIE_TANK)
	{
		if ( !TheDirector->IsTankInPlay() )
		{
			MusicMsg( "%s Music::OnBossDefeated : TANK\n", m_me->GetPlayerName() );
			m_tankAttacking = false;
			m_tankExists = false;

			// kill all tank tracks
			StopPlaying( "tank", 2.0, true);
			StopPlaying( "tank2", 2.0, true);
		}
	}
	else if(bossType == ZOMBIE_BOOMER)
	{
		MusicMsg( "%s Music::OnBossDefeated : BOOMER\n", m_me->GetPlayerName() );
		StopPlaying( "Event.BoomerAlert", 0.0, true );
	}
	else if(bossType == ZOMBIE_HUNTER)
	{
		MusicMsg( "%s Music::OnBossDefeated : HUNTER\n", m_me->GetPlayerName() );
		StopPlaying( "Event.HunterAlert", 0.0, true );

	}
	else if(bossType == ZOMBIE_SMOKER)
	{
		MusicMsg( "%s Music::OnBossDefeated : SMOKER\n", m_me->GetPlayerName() );
		StopPlaying( "Event.SmokerAlert", 0.0, true );
	}
	else if(bossType == ZOMBIE_JOCKEY)
	{
		MusicMsg( "%s Music::OnBossDefeated : JOCKEY\n", m_me->GetPlayerName() );
		StopPlaying( "Event.JockeyAlert", 0.0, true );
	}
	else if(bossType == ZOMBIE_SPITTER)
	{
		MusicMsg( "%s Music::OnBossDefeated : SPITTER\n", m_me->GetPlayerName() );
		StopPlaying( "Event.SpitterAlert", 0.0, true );
	}

	else if(bossType == ZOMBIE_CHARGER)
	{
		MusicMsg( "%s Music::OnBossDefeated : CHARGER\n", m_me->GetPlayerName() );
		StopPlaying( "Event.ChargerAlert", 0.0, true );
		OnStruckEnd();
		OnPummeledEnd();
	}
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we are incapacitated and about to bleed out and die
 */
void Music::OnDown( void )
{
	MusicMsg( "%s Music::OnDown\n", m_me->GetPlayerName() );

	m_bStopZombatMusic = true;

	if( IsL4D1() )
	{
		Play("Event.DownHit_L4D1", m_me->entindex(), -1.0, true); 
		Play( "Event.Down_L4D1" );
		return;
	}
	Play("Event.DownHit", m_me->entindex(), -1.0, true); 
	Play( "Event.Down" );

}
void Music::OnDownEnded( void )
{
	MusicMsg( "%s Music::OnDownEnded\n", m_me->GetPlayerName() );

	if( IsL4D1() )
	{
		StopPlaying( "Event.Down_L4D1", 2.0);
		return;
	}
	StopPlaying( "Event.Down", 2.0);

}
//-------------------------------------------------------------------------------------------------------------
/**
 * we are incapacitated, taking a beating
 */
void Music::OnDownAndBeaten( void )
{
	MusicMsg( "%s Music::OnDownAndBeaten\n", m_me->GetPlayerName() );

	//Play( "Event.DownAndBeaten", MEDIUM );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we are no longer incapacitated, or our beating ended
 */
void Music::OnDownAndBeatenEnded( void )
{
	MusicMsg( "%s Music::OnDownAndBeatenEnded\n", m_me->GetPlayerName() );

	//StopPlaying( "Event.DownAndBeaten", FADE_OUT );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we are incapacitated and about to bleed out and die
 */
void Music::OnBleedingOut( void )
{
	MusicMsg( "%s Music::OnBleedingOut\n", m_me->GetPlayerName() );

	m_bStopZombatMusic = true;

	if( IsL4D1() )
	{
		StopPlaying("Event.OnDown_L4D1", -1.0);
		Play("Event.BleedingOutHit_L4D1", m_me->entindex(), -1.0, true);
		Play( "Event.BleedingOut_L4D1" );
		return;
	}
	StopPlaying("Event.OnDown", -1.0);
	Play("Event.BleedingOutHit", m_me->entindex(), -1.0, true);
	Play( "Event.BleedingOut" );

}


//-------------------------------------------------------------------------------------------------------------
/**
 * we were bleeding out, but we are no longer incapacitated
 */
void Music::OnBleedingOutEnded( void )
{
	MusicMsg( "%s Music::OnBleedingOutEnded\n", m_me->GetPlayerName() );

	if( IsL4D1() )
	{
		StopPlaying( "Event.BleedingOut_L4D1", 1.0);
		return;
	}
	StopPlaying( "Event.BleedingOut", 1.0);
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we are hanging with both hands
 */
void Music::OnLedgeHangTwoHands( void )
{
	MusicMsg( "%s Music::OnLedgeHangTwoHands\n", m_me->GetPlayerName() );

	m_bStopZombatMusic = true;

	Play("Event.LedgeHangTwoHandsHit", m_me->entindex(), -1.0, true);
	Play( "Event.LedgeHangTwoHands" );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we are hanging with only one hand
 */
void Music::OnLedgeHangOneHand( void )
{
	MusicMsg( "%s Music::OnLedgeHangOneHand\n", m_me->GetPlayerName() );

	Play("Event.LedgeHangOneHandHit", m_me->entindex(), -1.0, true);
	Play( "Event.LedgeHangOneHand" );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we are hanging by our fingertips
 */
void Music::OnLedgeHangFingers( void )
{
	MusicMsg( "%s Music::OnLedgeHangFingers\n", m_me->GetPlayerName() );

	Play("Event.LedgeHangFingersHit", m_me->entindex(), -1.0, true);
	Play( "Event.LedgeHangFingers" );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we are hanging and about to bleed out and fall
 */
void Music::OnLedgeHangBleedingOut( void )
{
	MusicMsg( "%s Music::OnLedgeHangBleedingOut\n", m_me->GetPlayerName() );

	Play("Event.LedgeHangAboutToFallHit", m_me->entindex(), -1.0, true);
	Play( "Event.LedgeHangAboutToFall" );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we were hanging, and fell to our death
 */
void Music::OnFellToDeathFromLedgeHang( void )
{
	MusicMsg( "%s Music::OnFellToDeathFromLedgeHang\n", m_me->GetPlayerName() );

	Play( "Event.LedgeHangFalling" );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we were hanging, but were saved
 */
void Music::OnSavedFromLedgeHang( void )
{
	MusicMsg( "%s Music::OnSavedFromLedgeHang\n", m_me->GetPlayerName() );

	StopPlaying( "Event.LedgeHangTwoHands", 2.0 );
	StopPlaying( "Event.LedgeHangOneHand", 2.0 );
	StopPlaying( "Event.LedgeHangFingers", 2.0 );
	StopPlaying( "Event.LedgeHangAboutToFall", 2.0 );
	StopPlaying( "Event.LedgeHangFalling", 2.0 );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we were hanging, and voluntarily let go
 */
void Music::OnDroppedFromLedgeHang( void )
{
	MusicMsg( "%s Music::OnDroppedFromLedgeHang\n", m_me->GetPlayerName() );

	StopPlaying( "Event.LedgeHangTwoHands", -1.0 );
	StopPlaying( "Event.LedgeHangOneHand", -1.0 );
	StopPlaying( "Event.LedgeHangFingers", -1.0 );
	StopPlaying( "Event.LedgeHangAboutToFall", -1.0 );
	StopPlaying( "Event.LedgeHangFalling", -1.0 );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we have died
 */
void Music::OnKilled( bool wasBleedingOut)
{
	MusicMsg( "%s Music::OnKilled\n", m_me->GetPlayerName() );

	LivePlayerCounter counter( TEAM_SURVIVOR );
	ForEachPlayer( counter );

	// don't play death music if you are on a split screen system and one player dies
	bool bSplitScreen = m_me->IsSplitScreenPlayer() || (m_me->GetSplitScreenPlayers().Count() > 0);
	// Don't start the SurvivorDeath music if it's going to be followed by Event.ScenarioLose
	if ( counter.GetCount() > 1 && !bSplitScreen )
	{
		StopPlaying( "all", 2.0 );

		if(wasBleedingOut)
		{
			if( IsL4D1() )
			{
				Play( "Event.BleedingOutEnd_L4D1" );
			}
			else
			{
				Play( "Event.BleedingOutEnd" );
			}
		}
		

		if( IsL4D1() )
		{
			Play("Event.SurvivorDeathHit_L4D1", m_me->entindex(), -1.0, true);
			Play( "Event.SurvivorDeath_L4D1" );
		}
		else
		{
			Play("Event.SurvivorDeathHit", m_me->entindex(), -1.0, true);
			Play( "Event.SurvivorDeath" );
		}

	/*	if ( m_me->IsNetClient() )
		{
			// deafen the player - 140 is after the CS grenade DSPs that have the high-pitched whine.  It's a low pass filter that should last as long as Event.SurvivorDeath.
			// 141 is a much shorter one for when the player doesn't have music.
			CSingleUserRecipientFilter user( m_me );
			const char *volume = engine->GetClientConVarValue( m_me->entindex(), "snd_musicvolume" );
			if ( volume && atof( volume ) > 0.0f )
			{
				enginesound->SetPlayerDSP( user, 140, false );
			}
			else
			{
				enginesound->SetPlayerDSP( user, 141, false );
			}
		}*/
	}
}

//-------------------------------------------------------------------------------------------------------------
void Music::OnRevivedFromDeath( void )
{
	if( IsL4D1() )
	{
		StopPlaying( "Event.SurvivorDeath_L4D1", 1.0 );
		return;
	}
	StopPlaying( "Event.SurvivorDeath", 1.0 );
}

//-------------------------------------------------------------------------------------------------------------
void Music::OnFinaleFinalBattle( void )
{
	MusicMsg( "%s Music::OnFinaleFinalBattle\n", m_me->GetPlayerName() );

	if( IsL4D1() )
	{
		Play( "Event.FinalBattle_L4D1" );
		return;
	}
	Play( "Event.FinalBattle" );
}

//-------------------------------------------------------------------------------------------------------------
/**
 * we have won the mission
 */
void Music::OnMissionWon( void )
{
	MusicMsg( "%s Music::OnMissionWon\n", m_me->GetPlayerName() );

	StopPlaying( "all", -1.0 );
	SendCommand( "GameOver", NULL, NULL, -1 );

	if( IsL4D1() )
	{
		Play( "Event.ScenarioWin_L4D1" );
		return;
	}
	Play( "Event.ScenarioWin" );
}

void Music::OnMissionWonDone( void )
{
    MusicMsg( "%s Music::OnMissionWonDone\n", m_me->GetPlayerName() );

	if( IsL4D1() )
	{
		StopPlaying( "Event.ScenarioWin_L4D1" , 2.0 );
		return;
	}
    StopPlaying( "Event.ScenarioWin" , 2.0 );
}

void Music::OnEnterCheckpoint( void )
{
	MusicMsg( "%s Music::OnEnterCheckpoint\n", m_me->GetPlayerName() );

	StopPlaying( "all", 1.0 );
	SendCommand( "GameOver", NULL, NULL, -1 );
	if( IsL4D1() )
	{
		Play( "Event.SafeRoom_L4D1");
		return;
	}
	Play( "Event.SafeRoom");
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we have lost the mission (ie: everyone died)
 */
void Music::OnMissionLost( void )
{
	MusicMsg( "%s Music::OnMissionLost\n", m_me->GetPlayerName() );

	// hackery for 2 x spawn
	SetCheckPoint(NOT_IN_CHECKPOINT);

	StopPlaying( "all", -1.0 );
	SendCommand( "GameOver", NULL, NULL, -1 );

	if( IsL4D1() )
	{
		Play( "Event.ScenarioLose_L4D1" );
		return;
	}
	Play( "Event.ScenarioLose" );
}


//-------------------------------------------------------------------------------------------------------------
// Scavenge Mode
//-------------------------------------------------------------------------------------------------------------
void Music::OnApproachingScavengeRoundWin( void )
{
	MusicMsg( "%s Music::OnApproachingScavengeRoundWin\n", m_me->GetPlayerName() );

	StopPlaying( "all", 1.0 );
	Play( "Event.ApproachingScavengeRoundWin" );
}

void Music::OnScavengeRoundStart( void )
{
	MusicMsg( "%s Music::OnScavengeRoundStart\n", m_me->GetPlayerName() );

	StopPlaying( "all", 1.0 );
	Play( "Event.ScavengeRoundStart" );
}

void Music::OnScavengeRoundHalftime( void )
{
	MusicMsg( "%s Music::OnScavengeRoundHalftime\n", m_me->GetPlayerName() );

	StopPlaying( "all", 1.0 );
	Play( "Event.ScavengeRoundHalftime" );
}

void Music::OnScavengeRoundEnd( void )
{
	MusicMsg( "%s Music::OnScavengeRoundEnd\n", m_me->GetPlayerName() );

	StopPlaying( "all", 1.0 );
	Play( "Event.ScavengeRoundEnd" );
}

void Music::OnScavengeOvertimeStart( void )
{
	MusicMsg( "%s Music::OnScavengeOvertimeStart\n", m_me->GetPlayerName() );

	StopPlaying( "all", 1.0 );
	Play( "Event.ScavengeOvertimeStart" );
}
void Music::OnScavengeOvertimeTimeAdded( void )
{
	MusicMsg( "%s Music::OnScavengeOvertimeTimeAdded\n", m_me->GetPlayerName() );

	StopPlaying( "all", 1.0 );
	Play( "Event.ScavengeOvertimeTimeAdded" );
}


#define NUM_SCAVENGE_LEVELS 10
static char *scavengeLevels[ NUM_SCAVENGE_LEVELS ] =
{
 	"Event.ScavengeLevel_01",
 	"Event.ScavengeLevel_02",
 	"Event.ScavengeLevel_03",
 	"Event.ScavengeLevel_04",
 	"Event.ScavengeLevel_05",
 	"Event.ScavengeLevel_06",
 	"Event.ScavengeLevel_07",
 	"Event.ScavengeLevel_08",
 	"Event.ScavengeLevel_09",
 	"Event.ScavengeLevel_10"
};

void Music::OnScavengeLevelChange( int iScavengeLevel )
{
	MusicMsg( "%s Music::OnScavengeLevelChange  : %i\n", m_me->GetPlayerName(), iScavengeLevel );

	if( !MusicDynamicUseScavengeBeat.GetInt() )
		return;

	if( iScavengeLevel < 1 )
	{
		StopPlaying( "all", 1.0 );
	}
	iScavengeLevel = MIN( NUM_SCAVENGE_LEVELS, iScavengeLevel );

	MusicMsg( "Music::OnScavengeLevelChange  : %s\n", scavengeLevels[ iScavengeLevel - 1 ] );

	Play( scavengeLevels[ iScavengeLevel - 1 ] );

}

//-------------------------------------------------------------------------------------------------------------
// PZS!!
//-------------------------------------------------------------------------------------------------------------

void Music::OnPZInRange( void )
{
	MusicMsg( "%s Music::OnPZInRange\n", m_me->GetPlayerName() );


//	Play( "Event.PZInRange" );
}

float Music::OnPZAlert( int iEntIndex, float dist, const char *pszPZName, float fIntervalTime )
{
	// Don't play audio alerts on competitive game modes
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
		return -1.f;

	int randMultMax = MusicDynamicPZIntervalRandMultMax.GetInt();
	int randMultMin = 1;
	if(fIntervalTime < 0.1 &&
		nv_m_ambientVolume > 0.1)
	{
		if(dist <= MusicDynamicSICloseMax.GetFloat())
		{
			randMultMin = randMultMax;
			randMultMax *= 1.4;
			randMultMax = MAX(randMultMax, 1);
			MusicMsg( "%s Music::On%sAlertCLOSE\n", m_me->GetPlayerName(), pszPZName );
			char str[CUSTOM_SUFFIX_SIZE];
			Q_snprintf( str, CUSTOM_SUFFIX_SIZE, "Event.%sAlertClose", pszPZName );
			Play(str, iEntIndex, -1.0, false, true);
		}
		else if(dist > MusicDynamicSIFarMin.GetFloat())
		{
			randMultMin = randMultMax * 2;
			randMultMax *= 2.5;

			randMultMax = MAX(randMultMax, 3);
			MusicMsg( "%s Music::On%sAlertFAR\n", m_me->GetPlayerName(), pszPZName );
			char str[CUSTOM_SUFFIX_SIZE];
			Q_snprintf( str, CUSTOM_SUFFIX_SIZE, "Event.%sAlertFar", pszPZName );
			Play(str, iEntIndex, -1.0, false, true);
		}
		else
		{
			randMultMin = randMultMax;
			randMultMax *= 2;

			randMultMax = MAX(randMultMax, 2);
			MusicMsg( "%s Music::On%sAlertNEAR\n", m_me->GetPlayerName(), pszPZName );
			char str[CUSTOM_SUFFIX_SIZE];
			Q_snprintf( str, CUSTOM_SUFFIX_SIZE, "Event.%sAlert", pszPZName );
			Play(str, iEntIndex, -1.0, false, true);
		}
		return (MusicDynamicPZIntervalBeats.GetFloat() * ((float)RandomInt(randMultMin, randMultMax)) * (60.0 / MusicDynamicPZBPM.GetFloat()));
	}
	return -1.0;
}

//-------------------------------------------------------------------------------------------------------------
// Boomer
//-------------------------------------------------------------------------------------------------------------

void Music::OnBoomerSpawn( void )
{
//	MusicMsg( "%s Music::OnBoomerSpawn\n", m_me->GetPlayerName() );

	if(m_boomerAlertMinIntervalTimer.GetRemainingTime() < 0.5)
		m_boomerAlertMinIntervalTimer.Start(RandomFloat( 0.5 ));
	if(m_smokerAlertMinIntervalTimer.GetRemainingTime() < 1.5)
		m_smokerAlertMinIntervalTimer.Start(1.5);
	if(m_hunterAlertMinIntervalTimer.GetRemainingTime() < 1.6)
		m_hunterAlertMinIntervalTimer.Start(1.6);
	if(m_jockeyAlertMinIntervalTimer.GetRemainingTime() < 1.7)
		m_jockeyAlertMinIntervalTimer.Start(1.7);
	if(m_spitterAlertMinIntervalTimer.GetRemainingTime() < 1.8)
		m_spitterAlertMinIntervalTimer.Start(1.8);
	if(m_chargerAlertMinIntervalTimer.GetRemainingTime() < 1.9)
		m_chargerAlertMinIntervalTimer.Start(1.9);
}

void Music::OnBoomerAlert( int iEntIndex, float dist )
{
	float fInterval = OnPZAlert( iEntIndex, dist, "Boomer", m_boomerAlertMinIntervalTimer.GetRemainingTime() );
	if( fInterval >= 0.0 )
	{
		m_boomerAlertMinIntervalTimer.Start(fInterval);
		OnBoomerSpawn();
	}
}
void Music::OnVomitedUpon( void )
{
	MusicMsg( "%s Music::OnVomitedUpon\n", m_me->GetPlayerName() );

	m_puked = true;
	m_bStopZombatMusic = true;
	Play("Event.BoomerHit", m_me->entindex(), -1.0, true);
	Play( "Event.VomitInTheFace" );
}


void Music::OnITExpired( void )
{
	MusicMsg( "%s Music::OnITExpired\n", m_me->GetPlayerName() );

	m_puked = false;
	StopPlaying( "Event.VomitInTheFace", -1.0 );
}
// ---------------------------------------------------------
// Smoker
// ---------------------------------------------------------
void Music::OnSmokerSpawn( void)
{
//	MusicMsg( "%s Music::OnSmokerSpawn\n", m_me->GetPlayerName() );
	if(m_smokerAlertMinIntervalTimer.GetRemainingTime() < 0.5)
		m_smokerAlertMinIntervalTimer.Start( RandomFloat( 0.5 ) );
	if(m_hunterAlertMinIntervalTimer.GetRemainingTime() < 1.5)
		m_hunterAlertMinIntervalTimer.Start(1.5);
	if(m_jockeyAlertMinIntervalTimer.GetRemainingTime() < 1.6)
		m_jockeyAlertMinIntervalTimer.Start(1.6);
	if(m_spitterAlertMinIntervalTimer.GetRemainingTime() < 1.7)
		m_spitterAlertMinIntervalTimer.Start(1.7);
	if(m_chargerAlertMinIntervalTimer.GetRemainingTime() < 1.8)
		m_chargerAlertMinIntervalTimer.Start(1.8);
	if(m_boomerAlertMinIntervalTimer.GetRemainingTime() < 1.9)
		m_boomerAlertMinIntervalTimer.Start(1.9);
}
void Music::OnSmokerAlert( int iEntIndex, float dist )
{
	float fInterval = OnPZAlert( iEntIndex, dist, "Smoker", m_smokerAlertMinIntervalTimer.GetRemainingTime() );
	if( fInterval >= 0.0 )
	{
		m_smokerAlertMinIntervalTimer.Start(fInterval);
		OnSmokerSpawn();
	}
}

//--------------------------------------------------------------
void Music::OnPulledByTongue( void )
{
	MusicMsg( "%s Music::OnPulledByTongue\n", m_me->GetPlayerName() );
	Play( "Event.SmokerDrag" );
	Play("Event.SmokerDragHit", m_me->entindex(), -1.0, true);
	m_bStopZombatMusic = true;
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we were just choked by a Smoker
 */
void Music::OnChoked( void )
{
	MusicMsg( "%s Music::OnChoked\n", m_me->GetPlayerName() );

	m_tongued = true;

	m_bStopZombatMusic = true;
	Play("Event.SmokerChokeHit", m_me->entindex(), -1.0, true);
	Play( "Event.SmokerChoke" );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we were just choked by a Smoker, and now we aren't
 */
void Music::OnReleasedByTongue( void )
{
	MusicMsg( "%s Music::OnReleasedByTongue\n", m_me->GetPlayerName() );

	m_tongued = false;

	StopPlaying( "Event.SmokerChoke", -1.0 );
	StopPlaying( "Event.SmokerDrag", -1.0 );
}

// ----------------------------------------------------------------
// Hunter
// --------------------------------------------------------
void Music::OnHunterSpawn( void )
{
//	MusicMsg( "%s Music::OnHunterSpawn\n", m_me->GetPlayerName() );
	if(m_hunterAlertMinIntervalTimer.GetRemainingTime() < 0.5)
		m_hunterAlertMinIntervalTimer.Start( RandomFloat( 0.5 ) );
	if(m_jockeyAlertMinIntervalTimer.GetRemainingTime() < 1.5)
		m_jockeyAlertMinIntervalTimer.Start(1.5);
	if(m_spitterAlertMinIntervalTimer.GetRemainingTime() < 1.6)
		m_spitterAlertMinIntervalTimer.Start(1.6);
	if(m_chargerAlertMinIntervalTimer.GetRemainingTime() < 1.7)
		m_chargerAlertMinIntervalTimer.Start(1.7);
	if(m_boomerAlertMinIntervalTimer.GetRemainingTime() < 1.8)
		m_boomerAlertMinIntervalTimer.Start(1.8);
	if(m_smokerAlertMinIntervalTimer.GetRemainingTime() < 1.9)
		m_smokerAlertMinIntervalTimer.Start(1.9);
}

void Music::OnHunterAlert( int iEntIndex, float dist )
{
	float fInterval = OnPZAlert( iEntIndex, dist, "Hunter", m_hunterAlertMinIntervalTimer.GetRemainingTime() );
	if( fInterval >= 0.0 )
	{
		m_hunterAlertMinIntervalTimer.Start(fInterval);
		OnHunterSpawn();
	}
}

//-------------------------------------------------------------------------------------------------------------
/**
 * we were just lunged by a Hunter
 */
void Music::OnLunged( void )
{
	MusicMsg( "%s Music::OnLunged\n", m_me->GetPlayerName() );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we were just pounced by a Hunter
 */
void Music::OnPounced( void )
{
	MusicMsg( "%s Music::OnPounced\n", m_me->GetPlayerName() );

	m_bStopZombatMusic = true;

	m_pounced = true;
	// music tag
	Play( "Event.HunterHit", m_me->entindex(), -1.0, true);
	Play( "Event.HunterPounce" );
}


//-------------------------------------------------------------------------------------------------------------
/**
 * we were just pounced by a Hunter, and now we aren't
 */
void Music::OnPounceEnded( void )
{
	MusicMsg( "%s Music::OnPounceEnded\n", m_me->GetPlayerName() );

	m_pounced = false;
	StopPlaying( "Event.HunterPounce", -1.0 );
}


// ----------------------------------------------------------------
// Jockey
// --------------------------------------------------------
void Music::OnJockeySpawn( void )
{
	//	MusicMsg( "%s Music::OnHunterSpawn\n", m_me->GetPlayerName() );
	if(m_jockeyAlertMinIntervalTimer.GetRemainingTime() < 0.5)
		m_jockeyAlertMinIntervalTimer.Start( RandomFloat( 0.5 ) );
	if(m_spitterAlertMinIntervalTimer.GetRemainingTime() < 1.5)
		m_spitterAlertMinIntervalTimer.Start(1.5);
	if(m_chargerAlertMinIntervalTimer.GetRemainingTime() < 1.6)
		m_chargerAlertMinIntervalTimer.Start(1.6);
	if(m_boomerAlertMinIntervalTimer.GetRemainingTime() < 1.7)
		m_boomerAlertMinIntervalTimer.Start(1.7);
	if(m_smokerAlertMinIntervalTimer.GetRemainingTime() < 1.8)
		m_smokerAlertMinIntervalTimer.Start(1.8);
	if(m_hunterAlertMinIntervalTimer.GetRemainingTime() < 1.9)
		m_hunterAlertMinIntervalTimer.Start(1.9);

}
void Music::OnJockeyAlert( int iEntIndex, float dist )
{
	float fInterval = OnPZAlert( iEntIndex, dist, "Jockey", m_jockeyAlertMinIntervalTimer.GetRemainingTime() );
	if( fInterval >= 0.0 )
	{
		m_jockeyAlertMinIntervalTimer.Start(fInterval);
		OnJockeySpawn();
	}
}

//-------------------------------------------------------------------------------------------------------------
/**
* we just started being ridden by the jockey
*/
void Music::OnJockeyRide( void )
{
	MusicMsg( "%s Music::OnJockeyRide\n", m_me->GetPlayerName() );

	m_bStopZombatMusic = true;

	m_ridden = true;
	// music tag
	Play( "Event.JockeyHit", m_me->entindex(), -1.0, true);
	Play( "Event.JockeyRide" );
}


//-------------------------------------------------------------------------------------------------------------
/**
* we were just ridden by a jockey, and now we aren't
*/
void Music::OnJockeyRideEnded( void )
{
	MusicMsg( "%s Music::OnJockeyRideEnded\n", m_me->GetPlayerName() );

	m_ridden = false;
	StopPlaying( "Event.JockeyRide", -1.0 );
}

// ----------------------------------------------------------------
// Charger
// --------------------------------------------------------
void Music::OnChargerSpawn( void )
{
//	MusicMsg( "%s Music::OnChargerSpawn\n", m_me->GetPlayerName() );
	if(m_chargerAlertMinIntervalTimer.GetRemainingTime() < 0.5)
		m_chargerAlertMinIntervalTimer.Start( RandomFloat( 0.5 ));
	if(m_boomerAlertMinIntervalTimer.GetRemainingTime() < 1.5)
		m_boomerAlertMinIntervalTimer.Start(1.5);
	if(m_smokerAlertMinIntervalTimer.GetRemainingTime() < 1.6)
		m_smokerAlertMinIntervalTimer.Start(1.6);
	if(m_hunterAlertMinIntervalTimer.GetRemainingTime() < 1.7)
		m_hunterAlertMinIntervalTimer.Start(1.7);
	if(m_jockeyAlertMinIntervalTimer.GetRemainingTime() < 1.8)
		m_jockeyAlertMinIntervalTimer.Start(1.8);
	if(m_spitterAlertMinIntervalTimer.GetRemainingTime() < 1.9)
		m_spitterAlertMinIntervalTimer.Start(1.9);
}

void Music::OnChargerAlert( int iEntIndex, float dist )
{
	float fInterval = OnPZAlert( iEntIndex, dist, "Charger", m_chargerAlertMinIntervalTimer.GetRemainingTime() );
	if( fInterval >= 0.0 )
	{
		m_chargerAlertMinIntervalTimer.Start(fInterval);
		OnChargerSpawn();
	}
}

//-------------------------------------------------------------------------------------------------------------
/**
 * we were just hit by a charger
 */
void Music::OnStruck( void )
{
	MusicMsg( "%s Music::OnStruck\n", m_me->GetPlayerName() );

	// music tag
	Play( "Event.ChargerHit", m_me->entindex(), -1.0, true);
	Play( "Event.ChargerSmash" );
}
void Music::OnStruckEnd( void )
{
	MusicMsg( "%s Music::OnStruck\n", m_me->GetPlayerName() );

	// music tag
	StopPlaying( "Event.ChargerSmash", 1.0);

}
//-------------------------------------------------------------------------------------------------------------
/**
* we were just slammed by a charger
*/
void Music::OnPummeled( void )
{
	MusicMsg( "%s Music::OnPummeled\n", m_me->GetPlayerName() );

	m_bStopZombatMusic = true;

	m_pummeled = true;
	// music tag
	Play( "Event.ChargerSlamHit", m_me->entindex(), -1.0, true);
	Play( "Event.ChargerSlam" );
}
//-------------------------------------------------------------------------------------------------------------
/**
* we were just slammed by a charger, and now we aren't
*/
void Music::OnPummeledEnd( void )
{
	MusicMsg( "%s Music::OnPummeledEnd\n", m_me->GetPlayerName() );

	m_pummeled = false;
	StopPlaying( "Event.ChargerSlam", -1.0 );
}
// ----------------------------------------------------------------
// Spitter
// --------------------------------------------------------
void Music::OnSpitterSpawn( void )
{
	//	MusicMsg( "%s Music::OnHunterSpawn\n", m_me->GetPlayerName() );
	if(m_spitterAlertMinIntervalTimer.GetRemainingTime() < 0.5)
		m_spitterAlertMinIntervalTimer.Start(RandomFloat( 0.5 ));
	if(m_chargerAlertMinIntervalTimer.GetRemainingTime() < 1.5)
		m_chargerAlertMinIntervalTimer.Start(1.5);
	if(m_boomerAlertMinIntervalTimer.GetRemainingTime() < 1.6)
		m_boomerAlertMinIntervalTimer.Start(1.6);
	if(m_smokerAlertMinIntervalTimer.GetRemainingTime() < 1.7)
		m_smokerAlertMinIntervalTimer.Start(1.7);
	if(m_hunterAlertMinIntervalTimer.GetRemainingTime() < 1.8)
		m_hunterAlertMinIntervalTimer.Start(1.8);
	if(m_jockeyAlertMinIntervalTimer.GetRemainingTime() < 1.9)
		m_jockeyAlertMinIntervalTimer.Start(1.9);
}

void Music::OnSpitterAlert( int iEntIndex, float dist )
{
	float fInterval = OnPZAlert( iEntIndex, dist, "Spitter", m_spitterAlertMinIntervalTimer.GetRemainingTime() );
	if( fInterval >= 0.0 )
	{
		m_spitterAlertMinIntervalTimer.Start(fInterval);
		OnSpitterSpawn();
	}
}

//-------------------------------------------------------------------------------------------------------------
/**
* spitter spit
*/
void Music::OnSpitterSpit( int iSpitEntIndex )
{
	MusicMsg( "%s Music::OnSpitterSpit\n", m_me->GetPlayerName() );
	
	Play( "Event.SpitterSpit", iSpitEntIndex, -1.0, false, true);

	/*	m_bStopZombatMusic = true;

	m_ridden = true;
	// music tag

	Play( "Event.JockeyRide" );
*/

}


//-------------------------------------------------------------------------------------------------------------
/**
* spitter spit over
*/
void Music::OnSpitterSpitEnded( void )
{
	MusicMsg( "%s Music::OnSpitterSpitEnded\n", m_me->GetPlayerName() );
	StopPlaying( "Event.SpitterSpit", 1.0 );
}

//-------------------------------------------------------------------------------------------------------------
/**
* spitter spit attack
*/
void Music::OnSpitterSpitAttack( void )
{
	MusicMsg( "%s Music::OnSpitterSpitAttack\n", m_me->GetPlayerName() );

	Play( "Event.SpitterBurn" );

/*	m_bStopZombatMusic = true;

	m_ridden = true;
	// music tag
	Play( "Event.JockeyRide" );
*/

}


//-------------------------------------------------------------------------------------------------------------
/**
* spitter spit over
*/
void Music::OnSpitterSpitAttackEnded( void )
{
	MusicMsg( "%s Music::OnSpitterSpitAttackEnded\n", m_me->GetPlayerName() );

	StopPlaying( "Event.SpitterBurn", 1.0 );
}



//-------------------------------------------------------------------------------------------------------------
void Music::OnMobSpawn( int mobSpawnSize, int pendingMobLocation )
{

	m_updateIntervalTimer.Reset();
	m_mobSpawned = true;

	char str[64];
	if(pendingMobLocation == ZombieManager::ANYWHERE)
	{
		Q_strcpy(str, "ANYWHERE");
	}
	else if(pendingMobLocation == ZombieManager::BEHIND_SURVIVORS)
	{
		Q_strcpy(str, "BEHIND");
	}
	else
	{
		Q_strcpy(str, "OTHER");
	}

	MusicMsg( "%s Music::OnMobSpawn %s : %i\n", m_me->GetPlayerName(), str, mobSpawnSize);

	mobSpawnSize += TheDirector->GetTacticalServices()->GetCommonInfectedCount(CICT_ONLY_ATTACKERS);

	
	if ( TheDirector->IsFinale() )
		return;

	if(pendingMobLocation == ZombieManager::BEHIND_SURVIVORS)
	{
		char str[CUSTOM_SUFFIX_SIZE];
		AppendMissionStr("Event.MobSignal2", str );
		Play(str);
	}
	else
	{
		char str[CUSTOM_SUFFIX_SIZE];
		AppendMissionStr("Event.MobSignal1", str );
		Play(str);
	}
}

//-------------------------------------------------------------------------------------------------------------
void Music::OnAmbientMobSpawn()
{
	Play( "Event.AmbientMob");
}

//-------------------------------------------------------------------------------------------------------------
//
// This gets called if there is an attacking mob greater than x and we can see them
//
// If zombat music is playing it is then periodically updated with the number of
// attacking zombies we can see up to a specified number.
//
// Weird and cludgey from trock days
//
//-------------------------------------------------------------------------------------------------------------
void Music::OnMobApproachingNear( int mobSize )
{

	m_mobApproachingNear = mobSize;
	MusicMsg( "%s Music::OnMobApproachingNear : %i\n", m_me->GetPlayerName(), mobSize );
}

//--------------------------------------------------------------------------------------------------------
/**
 * We just walked into a new, large, space
 */
void Music::OnLargeAreaRevealed( void )
{
	MusicMsg( "%s Music::OnLargeAreaRevealed\n", m_me->GetPlayerName() );

	if ( m_largeRevealTimer.IsElapsed() )
	{
		if( IsL4D1() )
		{
			Play( "Event.LargeAreaRevealed_L4D1" );
		}
		else
		{
			Play( "Event.LargeAreaRevealed" );
		}
		m_largeRevealTimer.Start( MusicLargeAreaRevealRepeatInterval.GetFloat() );
	}
}
void Music::OnSmallAreaRevealed( void )
{
	MusicMsg( "%s Music::OnSmallAreaRevealed\n", m_me->GetPlayerName() );

/*	if ( m_smallRevealTimer.IsElapsed() )
	{
		Play( "Event.SmallAreaRevealed" );
		m_smallRevealTimer.Start( MusicLargeAreaRevealRepeatInterval.GetFloat() );
	}*/
}

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
void Music::SetCustomZombatSuffix( const char *pszCustomSuffix )
{
	Q_strncpy( m_szCustomZombatString, pszCustomSuffix, CUSTOM_SUFFIX_SIZE );

}
void SndTestCustomZombat( const CCommand &args )
{
	CTerrorPlayer *player = ToTerrorPlayer( UTIL_GetCommandClient() ); 
	if ( !player )
		return;

	if ( !player->IsAlive() )
		return;

	if ( player->GetTeamNumber() != TEAM_SURVIVOR )
		return;

	player->GetMusic()->SetCustomZombatSuffix( args[1] );
}
static ConCommand snd_set_custom_zombat_suffix( "snd_set_custom_zombat_suffix", SndTestCustomZombat, "Overrides the per campaign zombat music suffix", FCVAR_CHEAT);


//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------


void Music::OnAdrenalineStart( void )
{
	m_fNVAdrenaline = 1;
	if ( m_me->IsNetClient() )
	{
		CSingleUserRecipientFilter user( m_me );
		enginesound->SetPlayerDSP( user, 143, false );
	}

}

void Music::OnAdrenalineStop( void )
{
	if ( m_me->IsNetClient() )
	{
		CSingleUserRecipientFilter user( m_me );
		enginesound->SetPlayerDSP( user, 0, false );
	}
	m_fNVAdrenaline = 0;

}

void TestAdrenaline( const CCommand &args )
{
	CTerrorPlayer *player = ToTerrorPlayer( UTIL_GetCommandClient() ); 
	if ( !player )
		return;

	if ( !player->IsAlive() )
		return;

	if ( player->GetTeamNumber() != TEAM_SURVIVOR )
		return;

	if(args.ArgC() > 1)
		player->GetMusic()->OnAdrenalineStart();
	else
		player->GetMusic()->OnAdrenalineStop();

}
static ConCommand l4d2_snd_adrenaline( "l4d2_snd_adrenaline", TestAdrenaline, "", FCVAR_CHEAT);

//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
void SndPlayInOut( const CCommand &args )
{
	CTerrorPlayer *player = ToTerrorPlayer( UTIL_GetCommandClient() ); 
	if ( !player )
		return;

	if ( !player->IsAlive() )
		return;

	if ( player->GetTeamNumber() != TEAM_SURVIVOR )
		return;

	player->GetMusic()->PlayInOut(args[1], args[2], atoi(args[3]));
}
void Music::PlayInOut(const char *pInsideEntry, const char *pOutSideEntry, int iEntityIndex)
{
	SendCommand("playInOut", pInsideEntry, pOutSideEntry, iEntityIndex);
}
static ConCommand snd_play_in_out( "snd_play_in_out", SndPlayInOut, "Plays one of two sounds from entity depending on players in/out location", FCVAR_CHEAT);

//--------------------------------------------------------------------------------------------------------
// Player state is being restored from an old player (used when taking over bots)
// Make sure important music is playing
//--------------------------------------------------------------------------------------------------------
void Music::OnPlayerRestored( CTerrorPlayer *pOldPlayer )
{
	if ( !pOldPlayer )
	{
		Reset();
		return;
	}

	Init();
	SendCommand( "PlayerRestored", UTIL_VarArgs( "%d", pOldPlayer->entindex() ), "", -10 );

	if ( m_me->GetTeamNumber() == TEAM_SURVIVOR )
	{
		TerrorNavArea *area = (TerrorNavArea *) TheNavMesh->GetNearestNavArea( m_me, GETNAVAREA_CHECK_GROUND | GETNAVAREA_CHECK_LOS, 50.0f );
		if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) && !TheDirector->HasAnySurvivorLeftSafeArea() )
		{
			bool isMissionStartCheckpoint = false;
			const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( area->GetCenter() );
			if ( checkpoint )
			{
				if ( !checkpoint->IsOutwardFacing() )
				{
					if ( TheDirector->GetMapNumber() == 0 )
					{
						isMissionStartCheckpoint = true;
					}
				}
			}

			// bug: this shouldn't start the music if the survivors have left the checkpoint
			if ( isMissionStartCheckpoint )
			{
				SetCheckPoint(START_CHECKPOINT);
			}
			else
			{
				// start checkpoint music
				if ( !TheTerrorNavMesh()->GetLastCheckpoint() )
				{
					SetCheckPoint(FINALE_CHECKPOINT);
				}
				else
				{
					SetCheckPoint(MID_CHECKPOINT);
				}
			}
		}
	}
}
//--------------------------------------------------------------------------------------------------------



