// ClientMusic.cpp
// Encapsulation of the musical soundtrack controller
// Author: Michael Booth, Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "soundenvelope.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "soundchars.h"
#include "tier1/keyvalues.h"
#include "gamestringpool.h"
#include "engine/ienginesound.h"
#include "../../../engine/audio/public/sound.h"
#include "cdll_int.h"
#include "engine/ivdebugoverlay.h"
#include "hud_macros.h"
#include "clientterrorplayerresource.h"
#include "terrorgamerules.h"
#include "c_world.h"

#include "clientmusic.h"
#include "clientterrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ISoundEmitterSystemBase *soundemitterbase;
extern ConVar MusicDebug;
extern ConVar MusicManagerOn;
extern ConVar verbose_tank_music;
ConVar MusicMasterDebug( "music_master_debug", "0", FCVAR_CHEAT );


#define SURVIVOR_DEATH_SOUND  "Event.SurvivorDeath"

void DEBUG_DrawScalarMeter( float fvalue, const char *title, int entryIndex , int totalEntries)
{
	float flXpos, flYpos;
	float duration = .01;
	int r,g,b,a;
	int ab;
	flXpos = .001;
	flYpos = 0;
	float inset = .8;
	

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
void RecvProxy_MusicName( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	RecvProxy_StringToString( pData, pStruct, pOut );
};


//--------------------------------------------------------------------------------------------------------
BEGIN_RECV_TABLE_NOBASE( Music, DT_Music )

	RecvPropFloat( RECVINFO( nv_m_CIDamageDuck ) ),
	RecvPropFloat( RECVINFO( nv_m_CIDamageMob ) ),
	RecvPropFloat( RECVINFO( nv_m_zombatMusic ) ),
	RecvPropFloat( RECVINFO( nv_m_zombatMusic2 ) ),
	RecvPropFloat( RECVINFO( nv_m_zombatMusic3 ) ),
	RecvPropInt( RECVINFO( nv_m_inCheckpoint ) ),
	RecvPropFloat( RECVINFO( nv_m_ambientVolume) ),
	RecvPropFloat( RECVINFO( nv_m_witchRage) ),
	RecvPropFloat( RECVINFO( m_fNVAdrenaline) ),
	
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
enum MusicChannelType
{
	CHAN_MUSIC_MIN = CHAN_USER_BASE,
};


// --------------------------------------------------------------------
//
// For networked commands
// 
// --------------------------------------------------------------------

class CMusicCmd
{
public:
	bool init;
	CMusicCmd();
	void Init(void);
	void MsgFunc_MusicCmd( bf_read &msg );	

	int	m_nPlayerIndexEncodeBits;
};

CMusicCmd musicCmd;

// DECLARE_MESSAGE( musicCmd, MusicCmd );
void __MsgFunc_MusicCmd(bf_read &msg)
{
	musicCmd.MsgFunc_MusicCmd( msg );						\
}
CMusicCmd::CMusicCmd(void)
{
	m_nPlayerIndexEncodeBits = Q_log2( MAX_PLAYERS ) + 1;
	init = false;
}

void CMusicCmd::Init(void)
{
	if(init)
		return;
	init = true;
	for ( int i = 0 ; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( i );
		// FIXME: we really need a separate music system for each local user!!!
		// Morasky: This is designed per player, I just need to enable the "extra" players below.
		// "setengagement" is where this will revolve around

		HOOK_MESSAGE( MusicCmd );
	}
	// usermessages->HookMessage("MusicCmd", __MsgFunc_MusicCmd );
}

void MusicInit( void )
{
	musicCmd.Init();
}

void ReadSong( bf_read &msg, char *buf, size_t bufsize )
{
	if ( msg.ReadOneBit() )
	{
		unsigned int hash = msg.ReadUBitLong( 32 );
		buf[ 0 ] = 0;
		char const *pchSoundName = soundemitterbase->GetSoundNameForHash( hash );
		if ( pchSoundName )
		{
			Q_strncpy( buf, pchSoundName, bufsize );
		}
		else
		{
			AssertOnce( !"Server sound scripts have a hash that client doesn't have!!!" );
		}
	}
	else
	{
		msg.ReadString( buf, bufsize );
	}
}

// --------------------------------------------------------------------
//
// Handle incoming network commands
//
void CMusicCmd::MsgFunc_MusicCmd( bf_read &msg )
{
	char command = msg.ReadUBitLong( MUSIC_CMD_ENCODE_BITS );
	char entIndex = msg.ReadUBitLong( m_nPlayerIndexEncodeBits );
	char sound[MAX_PATH], cmd[128], argOne[128], argTwo[128];
	int argThree = 0;
	int emitIndex = 0;
	Vector playPos;
	playPos.Init();
	sound[0] = 0;

	ClientEntityHandle_t hEmitEntity;

	float fadeTime = -1.0;
	if(command == MUSIC_PLAY)
	{
		ReadSong( msg, sound, sizeof( sound ) );
		fadeTime = msg.ReadFloat();
		emitIndex = static_cast<int>( msg.ReadUBitLong( MUSIC_ENTITY_INDEX_BITS ) ) - 1;
	}
	else if(command == MUSIC_PLAYPOS)
	{
		ReadSong( msg, sound, sizeof( sound ) );
		fadeTime = msg.ReadFloat();
		emitIndex = static_cast<int>( msg.ReadUBitLong( MUSIC_ENTITY_INDEX_BITS ) ) - 1;
		for ( int i = 0; i < 3; ++i )
		{
			playPos[ i ] = msg.ReadBitCoordMP( kCW_Integral );
		}
	}
	else if(command == MUSIC_STOP || command == MUSIC_STOPTRACK)
	{
		ReadSong( msg, sound, sizeof( sound ) );
		fadeTime = msg.ReadFloat();
	}
	else if(command == MUSIC_CMD)
	{
		msg.ReadString(cmd, 128);
		msg.ReadString(argOne, 128);
		msg.ReadString(argTwo, 128);
		argThree = static_cast<int>( msg.ReadUBitLong( MUSIC_ENTITY_INDEX_BITS ) ) - 1;
	}

	// MusicMsg("MusicTransport: %i : %i: %s\n", command, entIndex, sound);

	// get the player the message is sent too
	C_BaseEntity *pEnt = ClientEntityList().GetBaseEntity( entIndex );
	CTerrorPlayer *pPlayer = ToTerrorPlayer( pEnt );

	if( !pPlayer )
	{
		MusicMsg("ERROR: NO ENTITY: %s\n", cmd);	
		return;
	}

	MusicMsg("MusicTransport: %s : %i : %i : %s : (%f, %f, %f)\n", pPlayer->GetPlayerName(), command, entIndex, sound, playPos.x, playPos.y, playPos.z);

	Music *pMusic = pPlayer->GetMusic();

	if( !pMusic )
		return;

	// 0 = play  (should be enumerated in SharedMusic.h
	if(command == MUSIC_PLAY)
	{
		pMusic->PlayCommand(sound, fadeTime, emitIndex);
	}
	else if(command == MUSIC_PLAYPOS)
	{
		pMusic->PlayCommand(sound, fadeTime, emitIndex, &playPos);
	}
	// 1 = stop  (should be enumerated in SharedMusic.h
	else if(command == MUSIC_STOP)
	{
		pMusic->StopCommand(sound, fadeTime, false);
	}
	else if(command == MUSIC_STOPTRACK)
	{
		pMusic->StopCommand(sound, fadeTime, true);
	}

	// 1 = stop  (should be enumerated in SharedMusic.h
	else if(command == MUSIC_CMD)
	{
		pMusic->GeneralCommand(cmd, argOne, argTwo, (int)argThree);
	}

}


// --------------------------------------------------------------------
// ConCommand for debug
// --------------------------------------------------------------------
static void S_MusicPrint( const CCommand &args )
{
	C_TerrorPlayer *curPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();	
	if(curPlayer)
		curPlayer->GetMusic()->m_masterMultiTrack->Print();
	
}

static ConCommand music_print("music_print", S_MusicPrint, "client");



//--------------------------------------------------------------------------------------------------------
// Create
// --------------------------------------------------------------------
Music::Music( C_TerrorPlayer *me )
{
	m_me = me;

	musicCmd.Init();

	Init();

	// Create out master track
	m_masterMultiTrack = new MusicMasterMultiTrack(CHAN_MUSIC_MIN);
	if(!C_BasePlayer::IsLocalPlayer( m_me ) || m_me->GetTeamNumber() == TEAM_SPECTATOR )
	{
		m_masterMultiTrack->SetAllEngagement(false);
		m_masterMultiTrack->SetAllSplitEngagement(false);
	}
	char trackStr[ 128 ];
	int dummy = 0;
	if ( MusicMasterMultiTrack::GetSoundTrackName( SURVIVOR_DEATH_SOUND, trackStr, sizeof( trackStr ), dummy ) )
	{
		m_sSurvivorDeathTrackName = trackStr;
	}
	else
	{
		Assert( !"Unable to find track name for survivor death sound!!!" );
	}
}
void Music::Init( void )
{

/*
	float nv_m_CIDamageDuck;
	float nv_m_CIDamageMob;
	float nv_m_CIDamageMobLast;
	float nv_m_zombatMusic2;
	float nv_m_zombatMusic3;
	bool nv_m_witchAttacking;
	float nv_m_ambientVolume; 
	int nv_m_inCheckpoint;

	*/

	nv_m_witchRage = 0.0;
	m_ambientVolumeLast = 0.0;
	m_beenInCheckpoint = false;
	m_gameOver = false;
	m_oneUpdate = false;

}

void Music::Reset( void )
{
	MusicMsg("RESET: %s\n",  m_me->GetPlayerName());

	StopCommand("all", 1.0, false);
	if ( m_masterMultiTrack )
	{
		delete m_masterMultiTrack;
	}
	// Recreate our master track
	m_masterMultiTrack = new MusicMasterMultiTrack(CHAN_MUSIC_MIN);
	if(!C_BasePlayer::IsLocalPlayer( m_me ) || m_me->GetTeamNumber() == TEAM_SPECTATOR )
	{
		m_masterMultiTrack->SetAllEngagement(false);
		m_masterMultiTrack->SetAllSplitEngagement(false);
	}
	Init();

	//Update();
}


//--------------------------------------------------------------------------------------------------------
// Destroy
// --------------------------------------------------------------------
Music::~Music()
{
	delete m_masterMultiTrack;
}

int BoundCheckPointMusicIndex(int index)
{
	if(index > 1 ||
	   index < 0)
		index = 0;
	return index;
}

void AppendMissionStr(char *src, char *dst)
{

	C_World *pWorld = GetClientWorldEntity();
	const char *postFixStr = pWorld->GetMusicPostFixString();

	Q_snprintf(dst, 64, "%s_%s", src, postFixStr);
}

// --------------------------------------------------------------------
// Handle check point cue stuff
// --------------------------------------------------------------------
bool Music::SetCurrentCheckPointCue(const char *sound)
{
/*	C_World *pWorld = GetClientWorldEntity();
	Q_snprintf(currentCheckPointCue, sizeof(pWorld->GetMusicPostFixString()), "%s", pWorld->GetMusicPostFixString());

	return true;*/

	C_World *pWorld = GetClientWorldEntity();
	int startMusicType = pWorld->GetStartMusicType();
	if(startMusicType == 0)
	{
		AppendMissionStr("Event.MissionStart", currentCheckPointCue);
	}
	else
	{
		AppendMissionStr("Event.CheckPointIntro", currentCheckPointCue);
	}
	return true;
}

// --------------------------------------------------------------------
// For determining which master tracks will actually be played
// --------------------------------------------------------------------
void Music::SetEngagement(bool engageEngine)
{
//	MusicMsg("Player: %s : %s\n", m_me->GetPlayerName(), engageEngine ? "true" : "false");
	m_masterMultiTrack->SetAllEngagement(engageEngine);
}
void Music::SetSplitEngagement(bool engageSplit)
{
//	MusicMsg("Player: %s : %s\n", m_me->GetPlayerName(), engageEngine ? "true" : "false");
	m_masterMultiTrack->SetAllSplitEngagement(engageSplit);
}



// --------------------------------------------------------------------
// Gemeral Commands
// --------------------------------------------------------------------
void Music::GeneralCommand(const char *command, const char *pArgOne, const char *pArgTwo, int iArgThree)
{
	MusicMsg("**GeneralCommand\n");


	if(Q_stristr(command, "Reset"))
	{
		Reset();
		return;		
	}
	// game over
	if(Q_stristr(command, "GameOver"))
	{
		m_gameOver = true;
		return;
		
	}
	if(Q_stristr(command, "PlayInOut"))
	{
		MusicMsg("PlayInOut\n");

		if(m_me == C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer())
		{
			//Vector pos = m_me->GetAbsOrigin();
			bool sky = engine->DSPGetCurrentDASRoomSkyAbove();
			const char *pSound;
			if(sky)
			{
				pSound = pArgTwo;
			}
			else
			{
				pSound = pArgOne;
			}
			C_BaseEntity *pEnt = ClientEntityList().GetBaseEntity( iArgThree );

			pEnt->EmitSound(pSound);
			MusicMsg("Played: %s\n", pSound);

		}
		return;		
	}
	if( Q_stristr(command, "PlayerRestored") && pArgOne && pArgOne[0] )
	{
		OnPlayerRestored( atoi( pArgOne ) );
	}
}

// --------------------------------------------------------------------
// Stop
// --------------------------------------------------------------------
void Music::StopCommand( const char *sound, float fadeTime, bool track )
{
	MusicMsg("Music::STOP : %s : %s\n", m_me->GetPlayerName(), sound);

	if ( verbose_tank_music.GetBool() && ( !Q_strcmp( sound, "Event.Tank" ) || !Q_strcmp( sound, "Event.TankMidpoint" ) || !Q_strcmp( sound, "Event.TankBrothers" ) ) )
	{
		Msg("%f: %s: Client stopping tank music: %s\n", gpGlobals->curtime, m_me ? m_me->GetPlayerName() : "Unknown", sound );
	}

	// handling track stops
	if(track)
	{
		MusicMsg("Music::STOPTRACK : %s : %s\n", m_me->GetPlayerName(), sound);
		if( !m_masterMultiTrack->StopTrack( sound, fadeTime ) )
		{
			MusicMsg("StopTrackCommand: %s : %s unable to find track.\n",  m_me->GetPlayerName(), sound);
		}
		return;
	}

	// if we're doing "all" just be done with it
	if( !Q_strcmp(sound, "all") )
	{	
		m_masterMultiTrack->StopAll(fadeTime);
		return;
	}
	else if( Q_stristr(sound, "Checkpoint") )
	{
		m_masterMultiTrack->StopClipTrack(currentCheckPointCue, 5.0);
		return;
	}
	
	// sanity check for sound existence and get data
	CSoundParameters params;
	if ( !CBaseEntity::GetParametersForSound( sound, params, NULL ) )
	{
		MusicMsg("StopCommand: %s : Unable to find sound %s\n",  m_me->GetPlayerName(), sound);
		return;
	}

	const char *mTrack = "main";
	if ( params.gameData )
	{
		const char *trackString = params.gameData->GetString( "MusicTrack", "" );
		if ( trackString && *trackString )
		{
			mTrack = trackString;
		}
	}
	
	if( !m_masterMultiTrack->Stop( mTrack, sound, fadeTime ) )
	{
		MusicMsg("StopCommand: %s : %s not playing or queued.\n",  m_me->GetPlayerName(), sound);
	}
}

void StopPlayingEntry( const CCommand &args )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	localPlayer->GetMusic()->StopCommand(args[1], -1.0, false);
}
static ConCommand music_dynamic_stopplaying("music_dynamic_stop_playing", StopPlayingEntry);



// --------------------------------------------------------------------
// Play
// --------------------------------------------------------------------
void Music::PlayCommand(const char *sound, float fadeTime, int emitIndex, Vector *pPlayPos)
{

	// handle checkpoints
	if(Q_stristr(sound, "Checkpoint"))
	{
		// only play the opening check point cue once (hack)
		if(!SetCurrentCheckPointCue(sound))
			return;
		
		sound = currentCheckPointCue;
	}

	if(pPlayPos)
		MusicMsg("Music::PLAYPOS : %s : %s : %i : %i : (%f, %f, %f)\n",  m_me->GetPlayerName(), sound, m_me->entindex(), emitIndex, pPlayPos->x, pPlayPos->y, pPlayPos->z);
	else
		MusicMsg("Music::PLAY : %s : %s : %i : %i\n",  m_me->GetPlayerName(), sound, m_me->entindex(), emitIndex);

	if ( verbose_tank_music.GetBool() && ( !Q_strcmp( sound, "Event.Tank" ) || !Q_strcmp( sound, "Event.TankMidpoint" ) || !Q_strcmp( sound, "Event.TankBrothers" ) ) )
	{
		Msg("%f: %s: Client starting tank music: %s\n", gpGlobals->curtime, m_me ? m_me->GetPlayerName() : "Unknown", sound );
	}

	// Get needed parameters
	CSoundParameters params;
	if ( !CBaseEntity::GetParametersForSound( sound, params, NULL ) )
	{
		MusicMsg("PlayCommand: %s : Unable to find sound %s\n",  m_me->GetPlayerName(), sound);
		return;
	}

	int parameters = 0;
	const char *mTrack = "main";
	if ( params.gameData )
	{

		// Look up parameters from sound script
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
		
		const char *trackString = params.gameData->GetString( "MusicTrack", "" );
		if ( trackString && *trackString )
		{
			mTrack = trackString;
		}
	}

	// only play death music if player is dead
	if ( !m_me->IsAlive() && !(parameters & AFTER_DEATH) )
		return;
	
	// probably will need this
	if ( m_gameOver && !(parameters & AFTER_MISSION_END) )
	{
		MusicMsg("GAME OVER: %s\n", m_me->GetPlayerName());
		return;
	}
	
	//
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if(!localPlayer)
		MusicMsg("PlayCommand: Unable to get local player!\n");
	
	// queue clip if it's not already queued
	// NOTE: this could be problematic as it checks for Entry name and not wave file!! But it's probably fine
	if(!m_masterMultiTrack->QueueClip(mTrack, sound, fadeTime, emitIndex, pPlayPos))
		MusicMsg("PlayCommand: %s : %s already queued.\n",  m_me->GetPlayerName(), sound);
	
}
void TestPlay( const CCommand &args )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	localPlayer->GetMusic()->PlayCommand(args[1]);
}
static ConCommand music_dynamic_play("music_dynamic_play", TestPlay);


// --------------------------------------------------------------------
// Check environment for cues
//
// --------------------------------------------------------------------
void Music::ScanEnvForCues(void)
{	
	// check lighting
	Vector pos = m_me->GetAbsOrigin();
	//pos[2] += 36;
	Vector dynamicLight = engine->GetLightForPointFast( pos, true );
/*	Vector ambientLight;
	engine->GetAmbientLightColor(ambientLight);
//	Vector totalLight;
//	engine->ComputeLightingCube( curPlayer->GetAbsOrigin(), true, totalLight );
*/
	//float total_light = (dynamicLight[0] + dynamicLight[1] + dynamicLight[2] ) * 10;

	// check room size
	bool newRoom = engine->DSPGetCurrentDASRoomNew();
	bool changedRoom = engine->DSPGetCurrentDASRoomChanged();
	bool sky = engine->DSPGetCurrentDASRoomSkyAbove();
	float skypct = engine->DSPGetCurrentDASRoomSkyPercent();

	if(newRoom)
	{
		MusicMsg("NEW ROOM: %s, %f\n", sky ? "OUT" : "IN", skypct);	
	}
	if(changedRoom)
	{
		MusicMsg("ROOM CHANGED: %s, %f\n", sky ? "OUT" : "IN", skypct);
	}	
}

void Music::ProcessDynamicMix(void)
{

	// 1) in init get index to groupmixes and tracks and use that to access instead of strings
	// 2) since we are in code here (as opposed to convar) we should use MACROS to define params


	// optimize by putting these index grabs in constructor
	int m_mobBeatingLayerIndex = engine->GetMixLayerIndex("mobBeatingLayer");
	engine->SetMixLayerLevel(m_mobBeatingLayerIndex, (1.0 - nv_m_CIDamageDuck));

	int m_mobRulesLayerIndex = engine->GetMixLayerIndex("mobRulesLayer");
	engine->SetMixLayerLevel(m_mobRulesLayerIndex, 1.0 - nv_m_CIDamageMob);


	//int m_witchAlertLayerIndex = engine->GetMixLayerIndex("witchAlertLayer");
	//engine->SetMixLayerLevel(m_witchAlertLayerIndex, 1.0 - nv_m_witchRage);
	int m_witchRageLayerIndex = engine->GetMixLayerIndex("witchRageLayer");
	engine->SetMixLayerLevel(m_witchRageLayerIndex, 1.0 - nv_m_witchRage);

	int m_zombatMusicLayerIndex = engine->GetMixLayerIndex("zombatMusicLayer");
	engine->SetMixLayerLevel(m_zombatMusicLayerIndex, 1.0 - nv_m_zombatMusic);

	int m_zombatMusic2LayerIndex = engine->GetMixLayerIndex("zombatMusic2Layer");
	engine->SetMixLayerLevel(m_zombatMusic2LayerIndex, 1.0 - nv_m_zombatMusic2);

	int m_zombatMusic3LayerIndex = engine->GetMixLayerIndex("zombatMusic3Layer");
	engine->SetMixLayerLevel(m_zombatMusic3LayerIndex, 1.0 - nv_m_zombatMusic3);


	int m_adrenalineLayerIndex = engine->GetMixLayerIndex("adrenalineLayer");
	engine->SetMixLayerLevel(m_adrenalineLayerIndex, m_fNVAdrenaline);


	if(nv_m_ambientVolume != m_ambientVolumeLast)
	{
		m_masterMultiTrack->SetTrackDynVolume(MUSIC_AMBIENT_TRACK, nv_m_ambientVolume);
	}
	m_ambientVolumeLast = nv_m_ambientVolume;

}


//--------------------------------------------------------------------------------------------------------
/**
 * Per frame maintenance
 */
void Music::Update( void )
{
	if ( !m_oneUpdate )
	{
		m_oneUpdate = true;
		return;
	}
	
	// sanity check
	if ( !m_me )
		return;


	HACK_GETLOCALPLAYER_GUARD( "Music::Update" );
	C_TerrorPlayer *curPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer();

	// handle dynamic mixing for local player only
	if(m_me == curPlayer)
	{
		ProcessDynamicMix();
	}

	// debug print to screen
	if(MusicMasterDebug.GetInt())
		m_masterMultiTrack->Debug(m_me, (m_me == curPlayer), m_me->entindex());
	
	// bunch of hackery for 2 x spawning problem
	if(m_gameOver)
		m_beenInCheckpoint = false;
	
	// checkpoint hackiness because checkpoints happen before player exists
	// stop will be handled in normal fashion
	if(!m_beenInCheckpoint && nv_m_inCheckpoint > 0)
	{
		m_gameOver = false;
		
		if(nv_m_inCheckpoint == START_CHECKPOINT)
			PlayCommand("Checkpoint_0");
		else if(nv_m_inCheckpoint == MID_CHECKPOINT)
			PlayCommand("Checkpoint_1");
		else if(nv_m_inCheckpoint == FINALE_CHECKPOINT)
			PlayCommand("Checkpoint_1");
		else if(nv_m_inCheckpoint == SURVIVAL)
		{
			PlayCommand("Event.MissionStart_Survival");
			PlayCommand("Event.LeavingSafety_Survival");

		}
		m_beenInCheckpoint = true;
	}
	
	m_masterMultiTrack->UpdateAll();
	
}

bool Music::IsPlayingDeathMusic() const
{
	return m_masterMultiTrack->IsClipPlayingOnTrack( SURVIVOR_DEATH_SOUND, m_sSurvivorDeathTrackName.String() );
}

void UpdateMusic()
{
	int nCount = 0;
	C_TerrorPlayer **ppPlayers = ( C_TerrorPlayer ** )stackalloc( gpGlobals->maxClients * sizeof( C_TerrorPlayer* ) );
	for ( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		C_TerrorPlayer *player = static_cast<C_TerrorPlayer *>( UTIL_PlayerByIndex( i ) );

		if ( player == NULL )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if( !g_PR->IsConnected( i ) )
			continue;

		ppPlayers[nCount++] = player;
	}

	// decide which player should be the main source of music
	int iMainPlayer = 0;
	C_TerrorPlayer *pFirstPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( 0 );
	C_TerrorPlayer *pSecondPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( 1 );
	if ( pFirstPlayer && pSecondPlayer )
	{
		// prefer the survivor
		if ( pFirstPlayer->GetTeamNumber() != TEAM_SURVIVOR && pSecondPlayer->GetTeamNumber() == TEAM_SURVIVOR )
		{
			iMainPlayer = 1;
		}
	}

	// Compute engagement globally here
	C_TerrorPlayer *pCurPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( iMainPlayer );
	bool bIsLocalPlayerDying = pCurPlayer && !pCurPlayer->IsAlive() && 
		pCurPlayer->GetMusic()->IsPlayingDeathMusic();
	if ( !bIsLocalPlayerDying )
	{
		pCurPlayer = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer( iMainPlayer );
	}

	C_TerrorPlayer* pCurPlayer2 = C_TerrorPlayer::GetLocalTerrorPlayer( 1 - iMainPlayer );
	bool bIsLocalPlayer2Dying = pCurPlayer2 && !pCurPlayer2->IsAlive() && 
		pCurPlayer2->GetMusic()->IsPlayingDeathMusic();
	if ( !bIsLocalPlayer2Dying )
	{
		pCurPlayer2 = C_TerrorPlayer::GetLocalOrSpectatedTerrorPlayer( 1 - iMainPlayer );
	}

	bool pEngagement[32];
	bool pSplitEngagement[32];
	for ( int i = 0; i < nCount; ++i )
	{
		C_TerrorPlayer *player = ppPlayers[i];

		pEngagement[i] = ( pCurPlayer == player );
		pSplitEngagement[i] = ( pCurPlayer2 == player );
	}

	// Disengage first
	for ( int i = 0; i < nCount; ++i )
	{
		Music *pMusic = ppPlayers[i]->GetMusic();
		if ( !pEngagement[i] )
		{
			pMusic->SetEngagement( false );
		}
		if ( !pSplitEngagement[i] )
		{
			pMusic->SetSplitEngagement( false );
		}
	}

	// Other music updates here
	for ( int i = 0; i < nCount; ++i )
	{
		Music *pMusic = ppPlayers[i]->GetMusic();
		if ( pEngagement[i] )
		{
			pMusic->SetEngagement( true );
		}
		if ( pSplitEngagement[i] )
		{
			pMusic->SetSplitEngagement( true );
		}
		pMusic->Update();
	}
}

void Music::OnPlayerRestored( int iOldPlayerEntIndex )
{
	Reset();

	// NOTE: Restarting of the music below should be done on the server, as the client could have incorrect pounce/choke/incap state
	/*
	CTerrorPlayer *pOldPlayer = ToTerrorPlayer( ClientEntityList().GetBaseEntity( iOldPlayerEntIndex ) );
	if ( !pOldPlayer || !pOldPlayer->GetMusic() )
		return;

	if ( pOldPlayer->GetTeamNumber() != TEAM_SURVIVOR )
		return;

	if ( pOldPlayer->IsPounceVictim() )
	{
		PlayCommand( "Event.HunterHit" );
		PlayCommand( "Event.HunterPounce" );
		return;
	}

	if ( pOldPlayer->IsTongueVictim() )
	{
		PlayCommand( "Event.SmokerChoke" );
		PlayCommand("Event.SmokerChokeHit", m_me->entindex() );
		return;
	}

	if ( pOldPlayer->IsIncapacitated() )
	{
		PlayCommand("Event.DownHit", m_me->entindex() ); 
		PlayCommand( "Event.Down" );
		return;
	}
	*/
}