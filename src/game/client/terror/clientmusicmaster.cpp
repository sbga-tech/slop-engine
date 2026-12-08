// ClientMusicMaster.cpp
// Encapsulation of the musical soundtrack master controller
// Author: Mike Morasky, Copyright 2007 Valve, Inc.

#include "cbase.h"

#include "soundenvelope.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "soundchars.h"
#include "tier1/keyvalues.h"
#include "gamestringpool.h"
#include "clientmusicmaster.h"

#include "clientterrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ISoundEmitterSystemBase *soundemitterbase;
extern ConVar MusicDebug;
extern ConVar MusicIntensityThreshold;

ConVar MusicMasterTagThreshold( "music_master_tag_threshold", "0.0", FCVAR_CHEAT );
ConVar verbose_tank_music( "verbose_tank_music", "0", FCVAR_NONE );
ConVar MusicMasterSpewElapsed( "music_master_spew", "0", FCVAR_NONE );
ConVar MusicMasterLatencyReport( "music_master_latency_report", "0", FCVAR_NONE );

// int numPatches = 0;

// STATIC METHOD
bool MusicMasterMultiTrack::GetSoundTrackName( const char *soundName, char *resultString, size_t resultStringSize, int &trackType )
{
	CSoundParameters params;
	if ( !CBaseEntity::GetParametersForSound( soundName, params, NULL ) )
	{
		MusicMsg("GetSoundTrackName: Unable to find sound %s\n", soundName);
		return false;
	}

	if ( params.gameData )
	{
	
		const char *trackString = params.gameData->GetString( "MusicTrack", "default" );
		if ( trackString && *trackString )
		{
			Q_strncpy(resultString, trackString, resultStringSize);
		}

		const char *trackTypeString = params.gameData->GetString( "MusicTrackType", "QUEUED" );
		if ( V_stristr( trackTypeString, "MULTI" ) )
		{
			trackType = TRACK_MULTI;
		}
		else
		{
			trackType = TRACK_QUEUED;
		}
	}
	return true;
	
	
}

// --------------------------------------------------------------------
// MusicChannels
// A generic class for doling out audio channels
//

// --------------------------------------------------------------------
// Creator
MusicChannels::MusicChannels(int minChannel, int maxChannel)
{
	m_freeChannel = minChannel;
	m_baseChannel = minChannel;
	m_maxChannel = maxChannel;

}
MusicChannels::~MusicChannels(void)
{
}

int MusicChannels::getFreeChannel(void)
{
	int newChannel = m_freeChannel;
	m_freeChannel++;
	if(m_freeChannel > m_maxChannel)
		m_freeChannel = m_baseChannel;

	return newChannel;
}

// --------------------------------------------------------------------
// Creator
MusicMasterClip::MusicMasterClip(const char *musicName, int freeChannel,MusicMasterMultiTrack *masterMultiTrack, float fadeInTime, int emitIndex, Vector *pPlayPos)
{
	Reset();

	m_playFromPos = false;
	m_playPos.Init();
	if(pPlayPos)
	{
		m_emitIndex = 0;
		m_playFromPos = true;
		m_playPos.x = pPlayPos->x;
		m_playPos.y = pPlayPos->y;
		m_playPos.z = pPlayPos->z;
	}
	else
		m_emitIndex = emitIndex;


	// m_me is not actually used anymore
	m_fadeInTime = fadeInTime;

	m_channel = freeChannel;
	m_masterMultiTrack = masterMultiTrack;
	

	// set the name for comparisons
	Q_strcpy(m_name, musicName);	
	
	// based on m_name
	SetPatch();

	SetData(musicName);
	
	// DONT, once we set a patch keep it until we're done with it
	// delete patch immdediatelly if we aren't using it.
	// if(!m_engageEngine)
	// {
		// CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
		// controller.SoundDestroy(m_patch);
		// m_patch = NULL;
	// }
	
	
}

//--------------------------------------------------------------------------------------------------------
// Destructor
// --------------------------------------------------------------------
MusicMasterClip::~MusicMasterClip(void)
{
	DeletePatch();
}

// --------------------------------------------------------------------
// Reset
// --------------------------------------------------------------------
void MusicMasterClip::Reset(void)
{
	Q_strcpy(m_name, "");
	Q_strcpy(m_autoQueue, "");
	Q_strcpy(m_duckTrackList, "");
	Q_strcpy(m_tagTrack, "");

	m_startTime = 0.0;
	m_duration = 0.0;
	m_loops = false;
	m_sliceDenom = 1.0;
	m_endTime = -1.0;
	m_hasStarted = false;

	m_volume = 1.0;
	m_duckVolume = 1.0;
	m_dynVolume = 1.0;
	
	m_targetTime = 0.0;
	m_targetTimeSet = false;

	m_state = STOPPED;

	m_patch = NULL;
	
	m_engageEngine = true;
	m_dontDisengage = false;
	m_dontEngage = false;
	
	m_engageSplit = false;
	m_playSplit = false;

	m_playToEnd = false;
	m_waitForTag = false;

	m_priority = LOW;
	
	m_fadeOut = 0.0;
	m_fadeInTime = -1.0;
	m_emitIndex = 0;
	m_delayed = false;
	m_delayInterval = ReadInterval("0.0");

	m_tagDelayInterval = ReadInterval("0.0");
	m_tagDelayMult = 1;

	//	m_broadcastOthers = false;
	m_pszDebugTankMusic = NULL;

}
// --------------------------------------------------------------------
// Print to Console
// --------------------------------------------------------------------
void MusicMasterClip::Print(void)
{
	MusicMsg("\tMusicMasterClip: %s\n", m_name);

	MusicMsg("\t\tm_sndFile: %s\n", m_sndFile);
	MusicMsg("\t\tm_engageEngine: %s\n", m_engageEngine ? "true" : "false");
	MusicMsg("\t\tm_dontDisengage: %s\n", m_dontDisengage ? "true" : "false");
	MusicMsg("\t\tm_dontEngage: %s\n", m_dontEngage ? "true" : "false");
	MusicMsg("\t\tm_patch: %s\n", m_patch ? "true" : "false");	
	MusicMsg("\t\tm_duration: %f\n", m_duration);
	MusicMsg("\t\tm_targetTime: %f\n", m_targetTime);
	MusicMsg("\t\tm_loops: %s\n", m_loops ? "true" : "false");
	MusicMsg("\t\tm_playToEnd: %s\n", m_playToEnd ? "true" : "false");
	MusicMsg("\t\tm_waitForTag: %s\n", m_waitForTag ? "true" : "false");
	MusicMsg("\t\tm_fadeOut: %f\n", m_fadeOut);
	MusicMsg("\t\tm_priority: %i\n", m_priority);
	MusicMsg("\t\tm_autoQueue: %s\n", m_autoQueue);
	MusicMsg("\t\tm_duckTrackList: %s\n", m_duckTrackList);
	MusicMsg("\t\tm_volume: %f\n", m_volume);
	MusicMsg("\t\tm_duckVolume: %f\n", m_duckVolume);
	MusicMsg("\t\tm_sliceDenom: %f\n", m_sliceDenom);
	MusicMsg("\t\tm_startTime: %f\n", m_startTime);
	MusicMsg("\t\tm_endTime: %f\n", m_endTime);
	MusicMsg("\t\telapsed: %f\n", GetElapsedGlobal());


	// // delete all patches queued for deletion
	// MusicMsg("\tDeleteQue:\n");
	// for(int i = 0; i < m_deleteQue.Count(); i++)
	// {
		// if(m_deleteQue[i])
		// {
			// MusicMsg("\t\t%i)  ", i);
			// // m_deleteQue[i]->Print();
		// }
	// }
}

// --------------------------------------------------------------------
// Debug data to screen
// --------------------------------------------------------------------
int MusicMasterClip::Debug(bool localPlayer, int index)
{

	con_nprint_t np;
	np.time_to_live = 2.0f;
	np.fixed_width_font = true;	
	
	np.index = index;
	
	if(m_engageEngine)
	{
		np.color[0] = 1.0;
		np.color[1] = 0.1;
		np.color[2] = 0.1;
	}
	else if ( localPlayer )
	{
		np.color[0] = 1.0;
		np.color[1] = 0.8;
		np.color[2] = 0.1;
	}
	else
	{
		np.color[0] = 0.1;
		np.color[1] = 0.9;
		np.color[2] = 1.0;
	}
		
	
	
	engine->Con_NXPrintf(&np, "MusicMasterClip: %s", m_name);
	// np.index++;
	// engine->Con_NXPrintf(&np, "m_sndFile: %s", m_sndFile);
	return ++np.index;
}

// --------------------------------------------------------------------
// create the patch
// --------------------------------------------------------------------
void MusicMasterClip::SetPatch(void)
{
	// patch is already set
	if(m_patch)
		return;

	CBroadcastRecipientFilter filter;
 	filter.MakeReliable();
	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();

	if(m_emitIndex >= 0 && !m_playFromPos)
	{ 
		m_patch = controller.SoundCreate( filter, m_emitIndex, CHAN_STATIC, m_name, ATTN_NORM );
	}
	else
	{
		if(m_emitIndex < 0)
			MusicMsg("Warning: ent index %i, unused\n", m_emitIndex);
		m_patch = controller.SoundCreate( filter, 0, CHAN_STATIC, m_name, ATTN_NORM, &m_playPos );
	}
	
}
// --------------------------------------------------------------------
// delet the patch
// --------------------------------------------------------------------
void MusicMasterClip::DeletePatch(void)
{
	if(!m_patch)
		return;

	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
	controller.SoundDestroy(m_patch);
	m_patch = NULL;
	m_pszDebugTankMusic = NULL;
}


// --------------------------------------------------------------------
// Locally store duration and loop info
// --------------------------------------------------------------------
void MusicMasterClip::SetData(const char *musicName)
{
	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
	const char *resolvedName = PSkipSoundChars( controller.SoundGetName( m_patch ) );

	// store this sound file's path
	Q_strcpy(m_sndFile, resolvedName);
	m_duration = enginesound->GetSoundDuration( m_sndFile );
	m_loops = enginesound->IsLoopingSound( m_sndFile );
	m_sibling = NULL;
	GetDataFromFile(musicName);

	MusicMsg( "set data: %s,  %f, loop %i\n", musicName, m_duration, (int) m_loops);
//	PrintTags();

}

// --------------------------------------------------------------------
// Get the script data
// --------------------------------------------------------------------
void MusicMasterClip::GetDataFromFile( const char *sound )
{
	

	CSoundParameters params;
	if ( !CBaseEntity::GetParametersForSound( sound, params, NULL ) )
	{
		MusicMsg("MusicMasterClip: Unable to find sound %s\n", sound);
		return;
	}

	GetTagsFromParams(&params);	

	if ( params.gameData )
	{
		// Look up priority from sound script
		const char *priorityString = params.gameData->GetString( "MusicPriority", "LOW" );
		if ( priorityString && *priorityString )
		{
			
			if ( !V_strcmp( priorityString, "LOW" ) )
			{
				m_priority = LOW;
			}
			else if ( !V_strcmp( priorityString, "MEDIUM" ) )
			{
				m_priority = MEDIUM;
			}
			else if ( !V_strcmp( priorityString, "HIGH" ) )
			{
				m_priority = HIGH;
			}
			else if ( !V_strcmp( priorityString, "CRITICAL" ) )
			{
				m_priority = CRITICAL;
			}
		}
		

           // Look up parameters from sound script
		const char *parametersString = params.gameData->GetString( "MusicMaster", "" );
		if ( parametersString && *parametersString )
		{
	
			if ( V_stristr( parametersString, "PLAY_TO_END" ) )
			{
				m_playToEnd = true;
			}
			if ( V_stristr( parametersString, "PLAY_SPLIT" ) )
			{
				m_playSplit = true;
			}
			if ( V_stristr( parametersString, "DONT_DISENGAGE" ) )
			{
				m_dontDisengage = true;
			}
			if ( V_stristr( parametersString, "DONT_ENGAGE" ) )
			{
				m_dontEngage = true;
			}
	//		if ( V_stristr( parametersString, "BROADCAST_OTHERS" ) )
	//		{
	//			m_broadcastOthers = true;
	//		}
		}
		const char *fadeoutString = params.gameData->GetString( "MusicFadeOut", "" );
		if ( fadeoutString && *fadeoutString )
		{
			m_fadeOut = Q_atof(fadeoutString);
		}
		const char *delayTimeString = params.gameData->GetString( "MusicDelayTime", "0.0" );
		if ( delayTimeString && *delayTimeString )
		{
			m_delayInterval = ReadInterval(delayTimeString);
		}
		const char *tempoString = params.gameData->GetString( "MusicTempoBPM", "100.0" );
		if ( tempoString && *tempoString )
		{
			m_tempoBPM = Q_atoi(tempoString);
		}
		const char *tagDelayString = params.gameData->GetString( "MusicTagDelay", "0.0" );
		if ( tagDelayString && *tagDelayString )
		{
			m_tagDelayInterval = ReadInterval(tagDelayString);
		}
		const char *tagIndexString = params.gameData->GetString( "MusicTagIndex", "-1" );
		if ( tagIndexString && *tagIndexString )
		{
			m_tagIndex = Q_atoi(tagIndexString);
		}

		const char *tagDelayMultString = params.gameData->GetString( "MusicTagDelayMult", "1.0" );
		if ( tagDelayMultString && *tagDelayMultString )
		{
			m_tagDelayMult = Q_atoi(tagDelayMultString);
		}

		const char *tagTrackString = params.gameData->GetString( "MusicTagTrack", "" );
		if ( tagTrackString && *tagTrackString )
		{
			m_waitForTag = true;
			Q_strcpy(m_tagTrack, tagTrackString);
		}

		const char *autoQueueString = params.gameData->GetString( "MusicAutoQueue", "" );
		Q_strcpy(m_autoQueue, autoQueueString);

		const char *duckListString = params.gameData->GetString( "MusicDuckTrackList", "" );
		Q_strcpy(m_duckTrackList, duckListString);

		const char *stopListString = params.gameData->GetString( "MusicStopTrackList", "" );
		Q_strcpy(m_stopTrackList, stopListString);

		const char *blockListString = params.gameData->GetString( "MusicBlockTrackList", "" );
		Q_strcpy(m_blockTrackList, blockListString);


		// // Look up value from sound script
		// // value = params.gameData->GetFloat( "MusicIntensityLimit", value );
	}
	m_volume = params.volume;
	
}

// --------------------------------------------------------------------
// Parse tags
// --------------------------------------------------------------------
void MusicMasterClip::GetTagsFromParams(CSoundParameters *params)
{
	if ( !params )
		return;

	if ( params->gameData )
	{
		// // Look up priority from sound script
		// priority = params.gameData->GetFloat( "MusicPriority", priority );

		// Look up parameters from sound script
		KeyValues *tagKeys = params->gameData->FindKey("MusicMasterTags");
		if(tagKeys)
		{
			KeyValues *value = tagKeys->GetFirstValue();
			while ( value )
			{
				// const char *tagName = value->GetName();
				float tagValue = value->GetFloat();
				
				// MusicMsg( "File tag: %s, %f\n", tagName, tagValue );
				m_tags.AddToTail(tagValue);			
				
				value = value->GetNextValue();
			}
		}
		// is there a division based tag parameter?
		KeyValues *divKey = params->gameData->FindKey("MusicMasterDivTags");
		if(divKey)
		{
			float tagDiv = divKey->GetFloat();
			SetTagListFromDenom(tagDiv);

			// MusicMsg( "DivTag: %f\n", tagDiv );
		}
/*		else
		{
			// we need a end of 
			m_tags.AddToTail(m_duration);
		}*/
	}	
}

// --------------------------------------------------------------------
// Implicite tags
// --------------------------------------------------------------------
void MusicMasterClip::SetTagListFromDenom(float denom)
{
	if(denom <= 0.0)
		return;

	float sliceSize = m_duration / denom;
	
	for(int i = 1; i < denom + 1; i++)
	{
		m_tags.AddToTail((float)i * sliceSize);
	}
	
}

// --------------------------------------------------------------------
// Print tags to console
// --------------------------------------------------------------------
void MusicMasterClip::PrintTags(void)
{	
	for(int i = 0; i < m_tags.Count(); i++)
	{
		MusicMsg( "TAG: %f\n", m_tags[i]);
	}
}

// --------------------------------------------------------------------
// Set the dynamic volume control
// --------------------------------------------------------------------
void MusicMasterClip::SetDynVolume(float fVolume)
{
	m_dynVolume = fVolume;
}

// --------------------------------------------------------------------
// Calculate current volume
// --------------------------------------------------------------------
float MusicMasterClip::CalculateVolume(void)
{
	static ConVarRef snd_musicvolume( "snd_musicvolume" );

	return m_volume * m_duckVolume * m_dynVolume * snd_musicvolume.GetFloat();;
}

// --------------------------------------------------------------------
// Update volume
// --------------------------------------------------------------------
void MusicMasterClip::UpdateVolume(void)
{
	float newVolume = CalculateVolume();
	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();

	if(!m_patch)
		return;

	if(EngineIsEngaged())
	{
		if ( m_pszDebugTankMusic != NULL && verbose_tank_music.GetBool() )
		{
			float flLeftVolume, flRightVolume;
			if ( enginesound->GetSoundChannelVolume( m_pszDebugTankMusic, flLeftVolume, flRightVolume ) )
			{
				if ( flLeftVolume < 0.5f || flRightVolume < 0.5f )
				{
					Msg ("%f: Warning, playing tank music quietly! L=%f R=%f\n", gpGlobals->curtime, flLeftVolume, flRightVolume );
				}
				else
				{
					Msg ("%f: Playing tank music ok L=%f R=%f\n", gpGlobals->curtime, flLeftVolume, flRightVolume );
				}
			}
			else
			{
				Msg ("%f: Error, not playing tank music after starting the sound!\n", gpGlobals->curtime );
			}
		}

		if ( newVolume != controller.SoundGetVolume( m_patch ) )
		{
			controller.SoundChangeVolume( m_patch, newVolume, 0.0 );
		}
	}
}

// --------------------------------------------------------------------
// Test for Null wave file
// --------------------------------------------------------------------
bool MusicMasterClip::IsNullWave(void)
{	
	return !Q_strcmp(m_sndFile, "common/null.wav");
}

// --------------------------------------------------------------------
// Test if the engine is engaged for this clip
// --------------------------------------------------------------------
bool MusicMasterClip::EngineIsEngaged(void)
{
	return (m_engageEngine || (m_engageSplit && m_playSplit));
}

// --------------------------------------------------------------------
// Check to see if we are near enough (and before) a slice boundary.
// --------------------------------------------------------------------
bool MusicMasterClip::IsAtTargetTime(float targetTime)
{
	float startDeltaMax = MusicMasterTagThreshold.GetFloat();

	// get rid of the startDeltaMax!!!
	if(GetElapsedGlobal() >= ( targetTime - startDeltaMax ))
	{	
		return true;
	}
	return false;
}

// --------------------------------------------------------------------
// Elapsed time
// --------------------------------------------------------------------
float MusicMasterClip::GetElapsed(void)
{
	if( EngineIsEngaged() )
	{
		// get the actual file playback elapsed time
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
		return controller.SoundGetElapsedTime(m_patch);
	}
	else
	{
		return gpGlobals->realtime - m_startTime;
	}
}

// --------------------------------------------------------------------
// Current global time based on clip playback
// --------------------------------------------------------------------
float MusicMasterClip::GetElapsedGlobal(void)
{
	return m_startTime + GetElapsed();
}

// --------------------------------------------------------------------
// Time remaining in clip
// --------------------------------------------------------------------
float MusicMasterClip::GetRemaining(void)
{
	return m_duration - GetElapsed();
}

// --------------------------------------------------------------------
// Clip has played full length?
// --------------------------------------------------------------------
bool MusicMasterClip::HasElapsed(void)
{
	return GetElapsed() > m_duration ? true : false;
}

// --------------------------------------------------------------------
// does it loop?
// --------------------------------------------------------------------
bool MusicMasterClip::Loops(void)
{
	return m_loops;
}

// --------------------------------------------------------------------
// Set start and end times if needed
// --------------------------------------------------------------------
void MusicMasterClip::SetStartAndEndTimes(void)
{
	// if it's already been set, skip it
	if(m_hasStarted)
		return;

	// if engine isn't engaged we act as if it is virtually playing
	if( EngineIsEngaged())
	{
		// get the actual file playback elapsed time
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
		float fileElapsed = controller.SoundGetElapsedTime(m_patch);
		
		// wait until it's actually started playing back
		// otw bail because starttime and endtime are also used as status tests
		if(fileElapsed > 0.0)
		{
			m_startTime = gpGlobals->realtime - fileElapsed;
		}
		else
		{
			return;
		}
	}
	else
	{
		m_startTime = gpGlobals->realtime;
	}

	// if we've made it here, setup endTime 
	if(!m_loops)
		m_endTime = m_startTime + m_duration;
	else
		m_endTime = -1.0;

	m_hasStarted = true;
}

// --------------------------------------------------------------------
// Play this
// --------------------------------------------------------------------
void MusicMasterClip::Play(void)
{

	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();	

	if( !m_patch )
		return;

	// set variables
	m_state = PLAYING;
	
	SetStartAndEndTimes();

	// stop any tracks on our stopTrackList
	m_masterMultiTrack->DoStopTrackList( m_stopTrackList );


	// play it
	if(EngineIsEngaged())
	{
		// SetPatch();
		controller.Play(m_patch, CalculateVolume(), 100);

		if ( Q_stristr( STRING( controller.SoundGetName( m_patch ) ), "Tank.wav" ) || 
			 Q_stristr( STRING( controller.SoundGetName( m_patch ) ), "Taank.wav" ) )
		{
			m_pszDebugTankMusic = STRING( controller.SoundGetName( m_patch ) );
		}
		else
		{
			m_pszDebugTankMusic = NULL;
		}
	}
}


// --------------------------------------------------------------------
// Stop this clip
// -------------------------------------------------------------------- 
bool MusicMasterClip::Stop(float fFadeOutTime, bool bForceStop)
{
	MusicMsg("Stop: %s : %f : %f\n", m_name, fFadeOutTime, m_duration);
	m_pszDebugTankMusic = NULL;
	
	m_state = STOPPED;

	// If fFadeoutTime == - 1.0 we use the default fadetime from script file
	// OTW, use the fade time passed.
	float now = GetElapsedGlobal();
	float fadeOut = m_fadeOut;
	if(fFadeOutTime >= 0.0)
		fadeOut = fFadeOutTime;

	// if we can let play to end. 
	// Return pointer for deletion
	if(m_playToEnd && !bForceStop && !m_loops && fFadeOutTime < 0.0 )
	{
		// adds to deletion queue
		return true;
	}
	

	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();

	// if we are fading out and not forcing stopping, fade out.
	// return pointer for deletion
	if(( fadeOut > 0.0 && !bForceStop))
	{
		if(!m_loops)
		{
			float remaining = GetRemaining();
			if(remaining < fadeOut)
				fadeOut = remaining;
		}

		if(EngineIsEngaged())
		{
			// SetPatch();
			controller.SoundFadeOut( m_patch, fadeOut, false ); // deletes m_patch upon fade out
		}
		
		m_endTime = now + fadeOut;
		
		//???
		// m_patch = NULL;
		
		// adds to deletion queue
		return true;
	}
	// if we are not fading out, or forcing it, kill it
	// return NULL as the patche's already been deleted
	else
	{
 		m_endTime = now;
		// deletes upon return
		return false;
	}

}

// --------------------------------------------------------------------
// Current time in this clips current iteration (for loops)
// --------------------------------------------------------------------
float MusicMasterClip::GetCurrentTimeInClip(void)
{
	float elapsed = GetElapsed();
	if(elapsed <= m_duration)
		return elapsed;

	return fmod(elapsed, m_duration);
	

}

// --------------------------------------------------------------------
// This clips start time in track time
// --------------------------------------------------------------------
float MusicMasterClip::GetClipStartTimeInTrack(void)
{
	float elapsed = GetElapsed();
	if(elapsed <= m_duration)
		return 0.0;

	int numLoops = elapsed / m_duration;
	return m_duration * (float) numLoops;
	
}
// --------------------------------------------------------------------
// This clips start time in global time
// --------------------------------------------------------------------
float MusicMasterClip::GetClipStartTimeInGlobal(void)
{
	float trackClipStartTime = GetClipStartTimeInTrack();
	// MusicMsg( "trackClipStartTime: %f\n", trackClipStartTime);

	return m_startTime + trackClipStartTime;
}


// --------------------------------------------------------------------
// Identify the next upcoming tag
// --------------------------------------------------------------------
float MusicMasterClip::GetNearestTag(float offset, int tagDelay)
{
	if(m_tags.Count() < 1)
		return m_duration * ((float)(tagDelay + 1));
	
	float clipTime = GetCurrentTimeInClip();

	clipTime += offset;

	// MusicMsg( "clipTime: %f\n", clipTime);

	int i;
	// if no tag is after realtime then the first tag is it
	int closest = 0;
	float closestDelta = -1.0;
	
	// iterate tags
	for( i = 0; i < m_tags.Count(); i++ )
	{	
		float tag = m_tags[i];
		// we want the next upcoming tag not NOW??? (the one within our current window)
//		if( clipTime < (tag - MusicMasterTagThreshold.GetFloat()) )
		if( clipTime < (tag) )
		{
			float delta = tag - clipTime;
			// init?
			if ( closestDelta < 0 )
			{
				closestDelta = delta;
				closest = i;
			}
			else if ( delta < closestDelta )
			{
				closestDelta = delta;
				closest = i;
			}
		}
	}

	float tag = m_tags[closest];
	if( tagDelay > 0 )
	{
		//tagDelay = tagDelay > 0 ? tagDelay -1 : 0;
		int totalIndex = closest + tagDelay;
		if (  totalIndex >= m_tags.Count() )
		{
			int mult = totalIndex / m_tags.Count();
			int mod = totalIndex % m_tags.Count();
	//		mod = mod == 0 ? : mod - 1;
 			tag = m_tags[mod] + (((float)mult) * m_duration);
		}
		else
		{
			tag = m_tags[totalIndex];
		}
		

		float tag2;
		// debug
		for(int i = closest; i <= closest+tagDelay; i++)
		{
			if (  i >= m_tags.Count() )
			{
				int mult = i / m_tags.Count();
				int mod = i % m_tags.Count();
				tag2 = m_tags[mod] + (((float)mult) * m_duration);

				MusicMsg("TAG in queue: %f\n", tag2);
			}
			else
			{
				tag2 = m_tags[i];
				MusicMsg("TAG in queue: %f\n", tag2);
			}
		}
	}

	return tag;
	
}

// --------------------------------------------------------------------
// Return the next tag or target start time associated with this clip
// --------------------------------------------------------------------
float MusicMasterClip::GetNextTargetTime(float offset, int tagDelay, int tagIndex /* = -1 */)
{
	// return error if it's not actually started yet
	// it will retry next frame
	if( !m_hasStarted )
		return -1.0;

	float nextTag;
	if(tagIndex >= 0)
	{
		tagIndex = tagIndex < m_tags.Count() ? tagIndex : m_tags.Count() -1;
		nextTag = m_tags[tagIndex];
	}
	else
	{
		// the next tag in clip space
		nextTag = GetNearestTag(offset, tagDelay);
	}

	// "now" in clip space
	float currentTimeInClip = GetCurrentTimeInClip();
	
	// the start time of this clip iteration
	float globalClipStartTime = GetClipStartTimeInGlobal();

	// if our tag is before "now" locally,
	// we need the next clip iteration
	if(nextTag < currentTimeInClip)
		globalClipStartTime += m_duration;
	

	// MusicMsg( "nextTag: %f, globalClipStart: %f\n", nextTag, globalClipStartTime);

	float targetTime = globalClipStartTime + nextTag;
		
	return targetTime;

	// MusicMsg( "changing clip:\n				\
	// sliceSize: %f \n							\
		// elapsed: %f \n						\
		// curSlice: %i \n						\
		// currentSliceMod: %f \n",
	// currentSliceSize,
	// currentElapsed,
	// currentCurSlice,
	// currentSliceMod);	
}

bool MusicMasterClip::IsFinished(void)
{
	// If it's -1.0 it's a loop
	// or it hasn't even started
	if(m_endTime < 0.0 || !m_hasStarted)
		return false;

	// if it's finished playing in the engine then, it's finished
	CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
	if(EngineIsEngaged() && !controller.SoundIsStillPlaying(m_patch))
		return true;


	// Have we passed the "endTime"?
	if(m_endTime <= GetElapsedGlobal())
	{
		if(MusicMasterLatencyReport.GetInt())
		{
			float localElapsed = gpGlobals->realtime - m_startTime;
			float fileElapsed = controller.SoundGetElapsedTime(m_patch);
			if(localElapsed != fileElapsed && fileElapsed > 0.0)
			{
				float diffElapsed = localElapsed - fileElapsed;
				if(fabs(diffElapsed) > .1)
					MusicMsg("END LATENCY: %s : %f\n", m_sndFile, diffElapsed);
			}
		}
		return true;
	}
	return false;
}

//--------------------------------------------------------------------
//
// MusicMasterTrack
//
// A "track" that can only play one clip at a time and can have one clip
// waiting in a queue. The queued clip waits for the next specified "tag"
// before playing.
//
// --------------------------------------------------------------------

// --------------------------------------------------------------------
// Creator
// --------------------------------------------------------------------
MusicMasterTrack::MusicMasterTrack(int minChannel, int maxChannel, MusicMasterMultiTrack *masterMultiTrack)
{
	m_activeClip = NULL;
	m_engageEngine = true;
	m_engageSplit = false;
	m_trackType = TRACK_NONE;
	m_masterMultiTrack = masterMultiTrack;
	m_dynVolume = 1.0;

	ResetQueued();

	// do we even need channels!!!
	m_musicChannels = new MusicChannels(minChannel, maxChannel);
	
}

// --------------------------------------------------------------------
// Destructor
// --------------------------------------------------------------------
MusicMasterTrack::~MusicMasterTrack(void)
{

	ResetActiveClip();
	ResetQueued();

	DeleteDeleteQueue();

	
	if(m_musicChannels)
		delete m_musicChannels;
}

// --------------------------------------------------------------------
// Print to Console
// --------------------------------------------------------------------
void MusicMasterTrack::Print(void)
{
	MusicMsg("MusicMasterTrack:\n");
	
	if(m_activeClip)
	{
		MusicMsg("ActiveClip:\n");
		m_activeClip->Print();
	}
	// delete all patches queued for deletion
	MusicMsg("DeleteQue:\n");
	for(int i = 0; i < m_deleteQue.Count(); i++)
	{
		if(m_deleteQue[i])
		{
			MusicMsg("%i)  ", i);
			m_deleteQue[i]->Print();
		}
	}
}

// --------------------------------------------------------------------
// Print to screen
// --------------------------------------------------------------------
int MusicMasterTrack::Debug(bool localPlayer, int index)
{

	con_nprint_t np;
	np.time_to_live = 2.0f;
	np.fixed_width_font = true;
	
	np.index = index;

	if(m_engageEngine)
	{
		np.color[0] = 1.0;
		np.color[1] = 0.1;
		np.color[2] = 0.1;
	}
	else if ( localPlayer )
	{
		np.color[0] = 1.0;
		np.color[1] = 0.8;
		np.color[2] = 0.1;
	}
	else
	{
		np.color[0] = 0.1;
		np.color[1] = 0.9;
		np.color[2] = 1.0;
	}
		
	// engine->Con_NXPrintf ( &np, "MasterTrack: ");
	// np.index++;
	if(m_activeClip)
	{
		// engine->Con_NXPrintf ( &np, "ActiveClip: %s", m_activeClip->m_name);
		// np.index++;
		np.index = m_activeClip->Debug(localPlayer, np.index);
		// engine->Con_NXPrintf ( &np, "%02i m_sndFile: %s", total+ index, m_sndFile);
		// total++;
	}

	// delete all patches queued for deletion
	// MusicMsg("DeleteQue:\n");
	// engine->Con_NXPrintf ( &np, "DeleteQue:");
	// np.index++;
	
	// for(int i = 0; i < m_deleteQue.Count(); i++)
	// {
		// if(m_deleteQue[i])
		// {
			// // np.index++;
			// // engine->Con_NXPrintf(&np, "%02i %i)  ", total + index, i);
			// np.index = m_deleteQue[i]->Debug(localPlayer, np.index);
		// }
	// }
	return np.index;
	
}

// --------------------------------------------------------------------
// Clear active clip
// --------------------------------------------------------------------
void MusicMasterTrack::ResetActiveClip(void)
{
	if( m_activeClip )
		delete m_activeClip;
	
	m_activeClip = NULL;
}


// --------------------------------------------------------------------
// Clear queued clip
// --------------------------------------------------------------------
void MusicMasterTrack::ResetQueued(void)
{

	for ( int i=0; i<m_vQue.Count(); ++i )
	{
		MusicMasterClip *mmClip = m_vQue[i];

		// put an assert here?
		if(mmClip)
		{
			delete mmClip;
		}
	}
	
	m_vQue.RemoveAll();
}
// --------------------------------------------------------------------
// Delete clips in deletequue
// --------------------------------------------------------------------
void MusicMasterTrack::DeleteDeleteQueue(void)
{
	// delete all patches queued for deletion
	for(int i = 0; i < m_deleteQue.Count(); i++)
	{
		if(m_deleteQue[i])
		{
			delete m_deleteQue[i];
		}
	}
	m_deleteQue.RemoveAll();
	
}

// --------------------------------------------------------------------
// If a clip is "finished", delete it
// --------------------------------------------------------------------
void MusicMasterTrack::DeleteFinished(void)
{
	// handle master
	if(ActiveClipFinished())
		ResetActiveClip();

	// delete all patches queued for deletion
	for(int i = m_deleteQue.Count() - 1; i >= 0; i--)
	{
		if(m_deleteQue.IsValidIndex(i))
		{
			
			if(m_deleteQue[i])
			{
				if(m_deleteQue[i]->IsFinished())
				{
				delete m_deleteQue[i];
					m_deleteQue.Remove(i);
				}
			}
		}
	}
}

// --------------------------------------------------------------------
// This sets clips to either "engage" the sound engine or not.
// --------------------------------------------------------------------
void MusicMasterTrack::SetEngagement(bool engageEngine)
{
	// engage and disengage
	if(m_engageEngine != engageEngine)
	{
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
		if(engageEngine)
		{
			MusicMsg("Engaging Track: : %s\n", m_name);
			if(m_activeClip)
			{
				// get elapsed time before setting engine engagement
				float engageTime = m_activeClip->GetCurrentTimeInClip() * -1.0;

				if(m_activeClip->m_patch && !m_activeClip->m_engageEngine)
				{
					m_activeClip->m_engageEngine = true;
					// needs to set true engine base start times
					m_activeClip->m_hasStarted = false;

					MusicMsg("Engaging Clip: %s : %f\n", m_activeClip->m_name, engageTime);
					controller.Play(m_activeClip->m_patch, m_activeClip->CalculateVolume(), 100, engageTime);
				}
			}
		}
		else
		{
			MusicMsg("DisEngaging Track:  : %s\n", m_name);
			if(m_activeClip)
			{
				if(m_activeClip->m_patch && m_activeClip->m_engageEngine)
				{
					MusicMsg("DisEngaging Clip: %s\n", m_activeClip->m_name);
					if(!m_activeClip->m_dontDisengage)
					{
						// !!!! WHY NO FADE?
						// controller.SoundFadeOut( m_activeClip->m_patch, 3.0, false); // this shouldn't "destroy" the patch				

						// doesn't delete patch just shuts down the sound
						controller.Shutdown(m_activeClip->m_patch);
					}
				}
				m_activeClip->m_engageEngine = false;
			}
		}
		// we could have queued but not playing clips
		for(int i = 0; i < m_vQue.Count(); i++)
		{
			m_vQue[i]->m_engageEngine = engageEngine;
		}
	}

	m_engageEngine = engageEngine;

}

// --------------------------------------------------------------------
// This sets clips to either "engage" the sound engine or not.
// --------------------------------------------------------------------
void MusicMasterTrack::SetSplitEngagement(bool engageSplit)
{
	// engage and disengage splitscreen specific sounds
	if(m_engageSplit != engageSplit)
	{
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
		if(engageSplit)
		{
			MusicMsg("Engaging Split Track: : %s\n", m_name);
			if(m_activeClip)
			{
				// get current time before setting variables
				float engageTime = m_activeClip->GetCurrentTimeInClip() * -1.0;

				if(m_activeClip->m_patch && !m_activeClip->m_engageSplit)
				{
					m_activeClip->m_engageSplit = true;
					if( m_activeClip->m_playSplit )
					{
						// needs to set true engine base start times
						m_activeClip->m_hasStarted = false;
						MusicMsg("Engaging Split Clip: %s : %f\n", m_activeClip->m_name, engageTime);
						controller.Play(m_activeClip->m_patch, m_activeClip->CalculateVolume(), 100, engageTime);
					}
				}
			}
		}
		else
		{
			MusicMsg("DisEngaging Split Track:  : %s\n", m_name);
			if(m_activeClip)
			{
				if(m_activeClip->m_patch && m_activeClip->m_engageSplit)
				{
					MusicMsg("DisEngaging Clip: %s\n", m_activeClip->m_name);
					if(!m_activeClip->m_dontDisengage && m_activeClip->m_playSplit)
					{
						// !!!! WHY NO FADE?
						// controller.SoundFadeOut( m_activeClip->m_patch, 3.0, false); // this shouldn't "destroy" the patch
						// doesn't delete patch just shuts down the sound
						controller.Shutdown(m_activeClip->m_patch);
					}
				}
				m_activeClip->m_engageSplit = false;
			}
		}

		// we could have queued but not playing clips
		for(int i = 0; i < m_vQue.Count(); i++)
		{
			m_vQue[i]->m_engageSplit = engageSplit;
		}
	}

	m_engageSplit = engageSplit;

}


// --------------------------------------------------------------------
// Stop the "active" clip.
// --------------------------------------------------------------------
void MusicMasterTrack::StopActiveClip(float fFadeOutTime, bool bForceStop)
{
	if(m_activeClip)
	{
		m_activeClip->m_engageEngine = m_engageEngine;
		m_activeClip->m_engageSplit = m_engageSplit;

		if(m_activeClip->m_state != STOPPED && !bForceStop)
		{
			if(!m_activeClip->Stop(fFadeOutTime, bForceStop))
			{
				ResetActiveClip();
			}
			else
			{
				// it must still be playing, delete later
				m_deleteQue.AddToTail(m_activeClip);
				m_activeClip = NULL;
			}
		}
	}
}

// --------------------------------------------------------------------
// Stop a whole track
// --------------------------------------------------------------------
void MusicMasterTrack::StopTrack(float fFadeOutTime, bool bForceStop)
{
	StopActiveClip(fFadeOutTime, bForceStop);
	ResetQueued();
}	

// --------------------------------------------------------------------
// Is the active clip finished?
// --------------------------------------------------------------------
bool MusicMasterTrack::ActiveClipFinished(void)
{
	if(!m_activeClip)
		return true;

	return m_activeClip->IsFinished();
}

// --------------------------------------------------------------------
// check for queued clips
// --------------------------------------------------------------------
int MusicMasterTrack::NumClipsQueued(void)
{
	return m_vQue.Count();
}

// --------------------------------------------------------------------
// check for queued clips
bool MusicMasterTrack::ClipsQueued(void)
{
	return m_vQue.Count() > 0;
}

// --------------------------------------------------------------------
// check for queued clips
// --------------------------------------------------------------------
bool MusicMasterTrack::IsClipQueued(const char *clipName)
{

	for ( int i=0; i<m_vQue.Count(); ++i )
	{
		MusicMasterClip *mmClip = m_vQue[i];

		if(!Q_strcmp(mmClip->m_name, clipName))
		   return true;
	}
	return false;
}

// --------------------------------------------------------------------
// IsClip Playing?
// --------------------------------------------------------------------
bool MusicMasterTrack::IsClipPlaying(const char *clipName)
{
	if(!m_activeClip)
		return false;

	if(!Q_strcmp(m_activeClip->m_name, clipName))
	   return true;

	return false;
}

// --------------------------------------------------------------------
// Does this track have the named clip in queue or playing?
// --------------------------------------------------------------------
bool MusicMasterTrack::HasClip(const char *clipName)
{
	if(IsClipQueued(clipName))
	   return true;
	if(IsClipPlaying(clipName))
	   return true;
	return false;
}
// --------------------------------------------------------------------
// Set the dynamic volume control
// --------------------------------------------------------------------
void MusicMasterTrack::SetDynVolume(float fVolume)
{
	m_dynVolume = fVolume;

	if(m_activeClip)
		m_activeClip->SetDynVolume(fVolume);
}

// --------------------------------------------------------------------
// Is there a master?
// --------------------------------------------------------------------
// UNUSED and OBSOLETE!!!
bool MusicMasterTrack::MasterActive(void)
{
	// need to test for a killing clip!!

	if( m_activeClip )
		return true;
	return false;
}

// --------------------------------------------------------------------
// Get the global elapsed time for this track
// --------------------------------------------------------------------
float MusicMasterTrack::GetElapsedGlobal(void)
{
	// return error if it's not actually started yet
	// it will retry next frame
	if(m_activeClip)
		return m_activeClip->GetElapsedGlobal();
	else
		return -1.0;
}

// --------------------------------------------------------------------
// Get the next tag time present on this track
// --------------------------------------------------------------------
float MusicMasterTrack::GetNextTargetTime(float offset, int tagDelay, int tagIndex)
{
	// return error if it's not actually started yet
	// it will retry next frame
	if(m_activeClip)
		return m_activeClip->GetNextTargetTime(offset, tagDelay, tagIndex);
	else
		return -1.0;
}

// --------------------------------------------------------------------
// Check if the active clip is at the specified target time
// --------------------------------------------------------------------
bool MusicMasterTrack::IsAtTargetTime(float targetTime)
{
	if(m_activeClip)
		return m_activeClip->IsAtTargetTime(targetTime);
	else
		return true;
}

// --------------------------------------------------------------------
// Que up a new clip
// 
// NOTE: must add insertion, overwriting, etc.
//
// --------------------------------------------------------------------
bool MusicMasterTrack::QueueClip( MusicMasterClip *newClip)
{
	// check for NULL
	if(newClip->IsNullWave())
		return false;

	newClip->m_engageEngine = m_engageEngine;
	newClip->m_engageSplit = m_engageSplit;
	
	// if this doesn't have priority and it won't wait, it fails
	if ( m_activeClip )
	{
		if(m_activeClip->m_priority > newClip->m_priority && !newClip->m_waitForTag)
			return false;
	}
	
	// queue clip
	m_vQue.AddToTail(newClip);

	// Update should take care of instant or delayed queuing
	Update();	

	return true;
}

// --------------------------------------------------------------------
// Que up a new clip
// --------------------------------------------------------------------
void MusicMasterTrack::QueueClip( const char *musicName, float fFadeInTime, int emitIndex, Vector *pPlayPos)
{
	MEM_ALLOC_CREDIT();
	// setup new clip
	MusicMasterClip *newClip = new MusicMasterClip(musicName, m_musicChannels->getFreeChannel(), m_masterMultiTrack, fFadeInTime, emitIndex, pPlayPos);
	if(!newClip)
		return;
	
	bool success = QueueClip( newClip );

	// have to manage destruction
	if(!success)
		delete newClip;
	
}
// --------------------------------------------------------------------
// Index of clip in queue
// --------------------------------------------------------------------
int MusicMasterTrack::GetClipQueIndex(const char *clipName)
{
	for ( int i=0; i<m_vQue.Count(); ++i )
	{
		MusicMasterClip *mmClip = m_vQue[i];
		if(!Q_strcmp(mmClip->m_name, clipName))
		   return i;
	}
	return -1;
}
// --------------------------------------------------------------------
// Delete clip from queue
// --------------------------------------------------------------------
void MusicMasterTrack::RemoveClipFromQueue(const char *clipName)
{
	int index = GetClipQueIndex(clipName);
	if(index < 0)
		return;

	delete m_vQue[index];
	m_vQue.Remove(index);
}

// --------------------------------------------------------------------
// play a queued clip
// --------------------------------------------------------------------
void MusicMasterTrack::PlayQueuedAsMaster(void)
{

	// sanity check
	if( !ClipsQueued() )
		return;

	// delete old master
	int oldEmitIndex = 0;
	Vector oldPos;
	oldPos.Init();

	if ( m_activeClip )
	{
		oldEmitIndex = m_activeClip->m_emitIndex;
		oldPos.x = m_activeClip->m_playPos.x;
		oldPos.y = m_activeClip->m_playPos.y;
		oldPos.z = m_activeClip->m_playPos.z;
		m_activeClip->m_engageEngine = m_engageEngine;
		m_activeClip->m_engageSplit = m_engageSplit;
		StopActiveClip();
	}

	// Next in que
	m_activeClip = m_vQue[0];
	m_vQue.Remove(0);

	m_activeClip->m_engageEngine = m_engageEngine;
	m_activeClip->m_engageSplit = m_engageSplit;
	m_activeClip->m_dynVolume = m_dynVolume;

	m_activeClip->Play();

	// queue autoqueue after playing
	if(Q_strlen(m_activeClip->m_autoQueue))
	{
		if(oldEmitIndex > 0)
			m_masterMultiTrack->QueueClip(m_activeClip->m_autoQueue, -1.0, oldEmitIndex, NULL);
		else
			m_masterMultiTrack->QueueClip(m_activeClip->m_autoQueue, -1.0, oldEmitIndex, &oldPos);

		MusicMsg("MusicMasterClip: Queued m_autoQueue %s\n", m_activeClip->m_autoQueue);			
	}

}

// --------------------------------------------------------------------
// play a queued clip if it's master is at slice boundary
// --------------------------------------------------------------------
void MusicMasterTrack::PlayQueuedIfAtTag(void)
{
 	if(!ClipsQueued())
		return;

	MusicMasterClip *qClip = m_vQue[0];

	// time delay
	float delayTime = RandomInterval(qClip->m_delayInterval);
	if (qClip->m_delayed && !qClip->m_delayTimer.IsElapsed())
	{
		return;
	}
	else if (delayTime > 0.0 && !qClip->m_delayed)
	{
		MusicMsg("DelayTime: %f\n", delayTime);
		qClip->m_delayTimer.Start(delayTime);
		qClip->m_delayed = true;
		return;
	}


	// Some clips need to wait for a target tag time on a specified track.
	// If this is one, handle it
	if(Q_strlen(qClip->m_tagTrack) > 0)
	{
		// If we haven't successfully set our target time, try to.
		if(!qClip->m_targetTimeSet)
		{
			// tag delay
			//  RandomInterval will return a 0 if m_tagDelayInterval is not set
			int tagDelay = (int)RandomInterval(qClip->m_tagDelayInterval) * qClip->m_tagDelayMult;

			// get the next target time for the specified track
			float targetTime = m_masterMultiTrack->GetNextTargetTime(qClip->m_tagTrack, 0.0, tagDelay, qClip->m_tagIndex);

			// if an actual sound file hasn't started or the track doesn't exist -1.0 is returned
			if( targetTime < 0.0 )
				return;

			qClip->m_targetTime = targetTime;
			qClip->m_targetTimeSet = true;
			MusicMsg("TargetTime: %f\n", qClip->m_targetTime);
		}

		// check if target track is at target time
		if(!m_masterMultiTrack->IsAtTargetTime(qClip->m_tagTrack, qClip->m_targetTime))
			return;

		MusicMsg( "Target Time Met: %f : %f\n", qClip->m_targetTime, m_masterMultiTrack->GetCurrentClipTime(qClip->m_tagTrack) );

	}
	PlayQueuedAsMaster();
}

// --------------------------------------------------------------------
// Manage the track
// --------------------------------------------------------------------
void MusicMasterTrack::Update(void)
{

	if( MusicMasterSpewElapsed.GetInt() && m_activeClip)
	{
		CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
		float fileElapsed = controller.SoundGetElapsedTime(m_activeClip->m_patch);
		if(fileElapsed > 0.0)
			MusicMsg( "UPDATE: %f : %f : %f : %f : %s\n", m_activeClip->GetElapsed() - fileElapsed, fileElapsed, m_activeClip->GetElapsed(), m_activeClip->m_duration, m_activeClip->m_sndFile);

	}


	// if our active clip has finished, delete it
	DeleteFinished();

	// need to update the volume
	if(m_activeClip)
	{
		// if we are tracing sound files we need to update every frame
		m_activeClip->SetStartAndEndTimes();

		//
		m_activeClip->UpdateVolume();
	}

	// if we have a queued clip, handle it
	if( ClipsQueued() )
	{
		PlayQueuedIfAtTag();
	}	
}
// --------------------------------------------------------------------
// Blocklist
// --------------------------------------------------------------------
bool MusicMasterTrack::GetBlockListStatus( const char *trackName )
{
	if(	m_activeClip )
	{
		if( !Q_strcmp( m_activeClip->m_blockTrackList, "all" ) )
		{		
			return true;
		}
		if( Q_stristr( m_activeClip->m_blockTrackList, trackName ) )
		{
			return true;
		}
	}
	return false;
}
// --------------------------------------------------------------------
// Stoplist
// --------------------------------------------------------------------
bool MusicMasterTrack::GetStopListStatus( const char *pszStopTrackList )
{
	if(	m_activeClip )
	{
		if( Q_stristr( pszStopTrackList, m_name ) )
		{
			return true;
		}
	}
	return false;
}
// --------------------------------------------------------------------
// Duck List
// --------------------------------------------------------------------
bool MusicMasterTrack::GetDuckListStatus( const char *trackName )
{
	if(	m_activeClip )
	{
		if( !Q_strcmp( m_activeClip->m_duckTrackList, "all" ) )
		{		
			return true;
		}
		if( Q_stristr( m_activeClip->m_duckTrackList, trackName ) )
		{
			return true;
		}
	}
	return false;
}

//--------------------------------------------------------------------
//
// MusicMasterMultiTrack
//
// A dictionary of MusicMasterTracks
//
// --------------------------------------------------------------------

// --------------------------------------------------------------------
// Constructor
// --------------------------------------------------------------------
MusicMasterMultiTrack::MusicMasterMultiTrack(int minChannel)
{
	m_minChannel = minChannel;
	m_maxChannel = minChannel;
	m_engageEngine = true;
	m_engageSplit = false;
		
}

// --------------------------------------------------------------------
// Destructor
// --------------------------------------------------------------------
MusicMasterMultiTrack::~MusicMasterMultiTrack(void)
{
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		MusicMasterTrack *mTrack = m_masterTrackDict[i];
		if(mTrack)
			delete mTrack;
	}
}

// --------------------------------------------------------------------
// Print to console
// --------------------------------------------------------------------
void MusicMasterMultiTrack::Print(void)
{
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		MusicMsg("TRACK: %s\n", m_masterTrackDict.GetElementName(i));
		m_masterTrackDict[i]->Print();
	}

}
// --------------------------------------------------------------------
// Print to screen
// --------------------------------------------------------------------
void MusicMasterMultiTrack::Debug(CTerrorPlayer *player, bool localPlayer, int entIndex)
{
	con_nprint_t np;
	np.time_to_live = 2.0f;
	np.fixed_width_font = true;
	
	int entSize = 10;

	// bool localPlayer = player->IsLocalPlayer();	
	if(entIndex > 0)
		entIndex--;

	np.index = entSize * entIndex;
	if(m_engageEngine)
	{
		np.color[0] = 1.0;
		np.color[1] = 0.1;
		np.color[2] = 0.1;
	}	
	else if ( localPlayer )
	{
		np.color[0] = 1.0;
		np.color[1] = 0.8;
		np.color[2] = 0.1;
	}
	else
	{
		np.color[0] = 0.1;
		np.color[1] = 0.9;
		np.color[2] = 1.0;
	}
	
	engine->Con_NXPrintf ( &np, "Player: %s",  player->GetPlayerName());

	np.index++;
	
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		engine->Con_NXPrintf ( &np, "MasterMultiTrack:: %s",  m_masterTrackDict.GetElementName(i));
			
		np.index++;
		np.index = m_masterTrackDict[i]->Debug(localPlayer, np.index);
	}
	
}

// --------------------------------------------------------------------
// Add a new track
// --------------------------------------------------------------------
MusicMasterTrack *MusicMasterMultiTrack::AddTrack(const char *name, int numChannels)
{

	MusicMasterTrack *newMasterTrack = new MusicMasterTrack(m_maxChannel, m_maxChannel + numChannels, this);
	m_maxChannel = m_maxChannel + numChannels;

	newMasterTrack->m_engageEngine = m_engageEngine;
	newMasterTrack->m_engageSplit = m_engageSplit;

	Q_strcpy(newMasterTrack->m_name, name);

	m_masterTrackDict.Insert(name, newMasterTrack);
	
	MusicMsg("ADDED TRACK: %s\n", name);
		
	return newMasterTrack;
}

// --------------------------------------------------------------------
// Get the specified track or create if it doesn't exist
// --------------------------------------------------------------------
MusicMasterTrack *MusicMasterMultiTrack::GetTrack(const char *trackName)
{
	int i = m_masterTrackDict.Find(trackName);
	if(m_masterTrackDict.IsValidIndex(i))
		return m_masterTrackDict[i];

	return AddTrack(trackName, 6);
}

// --------------------------------------------------------------------
// Find the specified track
// --------------------------------------------------------------------
MusicMasterTrack *MusicMasterMultiTrack::FindTrack(const char *trackName)
{
	int i = m_masterTrackDict.Find(trackName);
	if(m_masterTrackDict.IsValidIndex(i))
		return m_masterTrackDict[i];

	return NULL;
}

// --------------------------------------------------------------------
// Check if the clip on the specificed track is at the target time
// --------------------------------------------------------------------
bool MusicMasterMultiTrack::IsAtTargetTime(const char *trackName, float targetTime)
{
	MusicMasterTrack *mTrack = FindTrack(trackName);
	if(mTrack)
		return mTrack->IsAtTargetTime(targetTime);
	else
		return true;
}

// --------------------------------------------------------------------
// Get the next tag time present on the specified track
// --------------------------------------------------------------------
float MusicMasterMultiTrack::GetNextTargetTime(const char *trackName, float offset, int tagDelay, int tagIndex)
{
	MusicMasterTrack *mTrack = FindTrack(trackName);
	if(mTrack)
		return mTrack->GetNextTargetTime(offset, tagDelay, tagIndex);
	else
		return -1.0;
}

// --------------------------------------------------------------------
// Get the global elapsed time for the track's current clip
// --------------------------------------------------------------------
float MusicMasterMultiTrack::GetElapsedGlobal(const char *trackName)
{
	MusicMasterTrack *mTrack = FindTrack(trackName);
	if(mTrack)
		return mTrack->GetElapsedGlobal();
	else
		return -1.0;
}

// --------------------------------------------------------------------
// Get the current time in clip space
// --------------------------------------------------------------------
float MusicMasterMultiTrack::GetCurrentClipTime(const char *trackName)
{
	MusicMasterTrack *mTrack = FindTrack(trackName);
	if(mTrack)
	{
		if(mTrack->m_activeClip)
			return mTrack->m_activeClip->GetCurrentTimeInClip();
	}

	return 0.0;

}


// --------------------------------------------------------------------
// Reset all active clips
// --------------------------------------------------------------------
void MusicMasterMultiTrack::ResetAllActiveClips(void)
{
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		m_masterTrackDict[i]->ResetActiveClip();
	}
	
}

// --------------------------------------------------------------------
// Reset all queued clips
// --------------------------------------------------------------------
void MusicMasterMultiTrack::ResetAllQueued(void)
{
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		m_masterTrackDict[i]->ResetQueued();
	}
}

// --------------------------------------------------------------------
// DuckList status
// --------------------------------------------------------------------
bool MusicMasterMultiTrack::GetDuckListStatus(const char *trackName)
{
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		MusicMasterTrack * mTrack = m_masterTrackDict[i];
		if( mTrack->GetDuckListStatus( trackName ) )
		{
			return true;
		}
	}
	return false;
}

// --------------------------------------------------------------------
// Stop status
// --------------------------------------------------------------------
void MusicMasterMultiTrack::DoStopTrackList(const char *pszStopTrackList )
{
	if( !Q_strlen( pszStopTrackList ) )
	{
		return;
	}

	bool bDoAll  = ( !Q_strcmp( pszStopTrackList, "all" ) );

	for( unsigned int i = 0; i < m_masterTrackDict.Count(); i++ )
	{
		MusicMasterTrack * mTrack = m_masterTrackDict[i];
		if( bDoAll )
		{
			mTrack->StopTrack();
		}
		else if( mTrack->GetStopListStatus( pszStopTrackList ) )
		{
			mTrack->StopTrack();
		}
	}
}
// --------------------------------------------------------------------
// Block status
// --------------------------------------------------------------------
bool MusicMasterMultiTrack::GetBlockListStatus(const char *trackName)
{
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		MusicMasterTrack * mTrack = m_masterTrackDict[i];
		if( mTrack->GetBlockListStatus( trackName ) )
		{
			return true;
		}
	}
	return false;
}
// --------------------------------------------------------------------
// Update ducking
// --------------------------------------------------------------------
void MusicMasterMultiTrack::UpdateDuckListStatus(void)
{
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		MusicMasterTrack * mTrack = m_masterTrackDict[i];
		const char *trackName = m_masterTrackDict.GetElementName(i);
		if( mTrack->m_activeClip )
		{
			// is THIS track ducking everyone else?
			if( Q_strcmp( mTrack->m_activeClip->m_duckTrackList, "all" ) )
			{
				// only ducking to .05 because otw sample buffers halt
				if( GetDuckListStatus( trackName ) )
					mTrack->m_activeClip->m_duckVolume = 0.05;
				else
					mTrack->m_activeClip->m_duckVolume = 1.0;
			}
		}
	}
}


// --------------------------------------------------------------------
// Set engine engagement for all tracks
// --------------------------------------------------------------------
void MusicMasterMultiTrack::SetAllEngagement(bool engageEngine)
{
	m_engageEngine = engageEngine;
	
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		m_masterTrackDict[i]->SetEngagement(engageEngine);
	}
}

// --------------------------------------------------------------------
// Set engine split engagement for all tracks
// --------------------------------------------------------------------
void MusicMasterMultiTrack::SetAllSplitEngagement(bool engageSplit)
{
	m_engageSplit = engageSplit;
	
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		m_masterTrackDict[i]->SetSplitEngagement(engageSplit);
	}
}

// --------------------------------------------------------------------
// Update all tracks
// --------------------------------------------------------------------
void MusicMasterMultiTrack::UpdateAll(void)
{
	UpdateDuckListStatus();
	
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		m_masterTrackDict[i]->Update();
	}
	
}

// --------------------------------------------------------------------
// Stop all tracks
// --------------------------------------------------------------------
void MusicMasterMultiTrack::StopAll(float fFadeOutTime, bool bForceStop)
{
	for(unsigned int i = 0; i < m_masterTrackDict.Count(); i++)
	{
		m_masterTrackDict[i]->StopTrack(fFadeOutTime, bForceStop);
	}	
}

// --------------------------------------------------------------------
// Stop specific track / sound
// --------------------------------------------------------------------
bool MusicMasterMultiTrack::Stop(const char *trackName, const char *soundName, float fFadeOutTime, bool bForceStop)
{
	// int i = m_masterTrackDict.Find(trackName);
	// if(!m_masterTrackDict.IsValidIndex(i))
		// return false;

	MusicMasterTrack *mTrack = FindTrack(trackName);
	if(!mTrack)
		return false;
	
	// only stop if it exists
	if(mTrack->IsClipPlaying(soundName))
	{
		mTrack->StopActiveClip(fFadeOutTime, bForceStop);
		return true;
	}
	else if(mTrack->IsClipQueued(soundName))
	{
		mTrack->RemoveClipFromQueue(soundName);
		return true;
	}
	return false;
	
}

// --------------------------------------------------------------------
// Stop a specified track
// --------------------------------------------------------------------
bool MusicMasterMultiTrack::StopTrack(const char *trackName, float fFadeOutTime, bool bForceStop)
{
	MusicMasterTrack *mTrack = FindTrack(trackName);
	if(!mTrack)
		return false;
	
	// only stop if it exists
	mTrack->StopTrack(fFadeOutTime, bForceStop);	
	return true;
}

// --------------------------------------------------------------------
// Stop a whole track that has a clip in it
// --------------------------------------------------------------------
bool MusicMasterMultiTrack::StopClipTrack(const char *soundName, float fFadeOutTime, bool bForceStop)
{
	// int i = m_masterTrackDict.Find(trackName);
	// if(!m_masterTrackDict.IsValidIndex(i))
		// return false;

	char trackStr[128] = "";
	int trackType;
	if(!GetSoundTrackName(soundName, trackStr, sizeof( trackStr ), trackType))
		return false;

	if(!StopTrack(trackStr, fFadeOutTime, bForceStop))
		return false;

	return true;	
}

// --------------------------------------------------------------------
// Stop a specified track
// --------------------------------------------------------------------
void MusicMasterMultiTrack::SetTrackDynVolume(const char *trackName, float fVolume)
{
	MusicMasterTrack *mTrack = FindTrack(trackName);
	if(!mTrack)
		return;
	
	// only stop if it exists
	mTrack->SetDynVolume(fVolume);	
}
// --------------------------------------------------------------------
// Set the dynamic volume of a whole track that has a clip in it
// --------------------------------------------------------------------
void MusicMasterMultiTrack::SetClipTrackDynVolume(const char *soundName, float fVolume)
{
	char trackStr[128] = "";
	int trackType;
	if(!GetSoundTrackName(soundName, trackStr, sizeof( trackStr ), trackType))
		return;

	SetTrackDynVolume(trackStr, fVolume);
}

// --------------------------------------------------------------------
// Is the specified clip playing on some track?
// --------------------------------------------------------------------
bool MusicMasterMultiTrack::IsClipPlaying(const char *soundName)
{
	// int i = m_masterTrackDict.Find(trackName);
	// if(!m_masterTrackDict.IsValidIndex(i))
		// return false;

	char trackStr[128] = "";
	int trackType;
	if(!GetSoundTrackName(soundName, trackStr, sizeof( trackStr ), trackType))
		return false;

	MusicMasterTrack *track = FindTrack(trackStr);
	if(track)
		return track->IsClipPlaying(soundName);

	return false;	
}

bool MusicMasterMultiTrack::IsClipPlayingOnTrack( const char *clipName, char const *pchTrackName )
{
	MusicMasterTrack *track = FindTrack(pchTrackName);
	if(track)
		return track->IsClipPlaying(clipName);

	return false;	
}

// --------------------------------------------------------------------
// Queue a clip on a specific track
// --------------------------------------------------------------------
bool MusicMasterMultiTrack::QueueClip(const char *trackName, const char *soundName, float fFadeInTime, int emitIndex, Vector *pPlayPos)
{
	// int i = m_masterTrackDict.Find(trackName);
	// if(!m_masterTrackDict.IsValidIndex(i))
		// return false;

	// MusicMasterTrack *mTrack = m_masterTrackDict[i];

	MusicMasterTrack *mTrack = GetTrack(trackName);
	if( !mTrack )
	{
		return false;
	}


	// if stopped we abort
	if( GetBlockListStatus( trackName ) )
	{
		MusicMsg( "BLOCKED: %s\n", trackName );
		return false;
	}

	// only play if it isn't already
	if(!mTrack->HasClip(soundName))
	{
		mTrack->QueueClip(soundName, fFadeInTime, emitIndex, pPlayPos);
		// mTrack->Update();
		return true;
	}

	return false;
	
}

// --------------------------------------------------------------------
// Queue a clip on the track specified in entry or default
// --------------------------------------------------------------------
bool MusicMasterMultiTrack::QueueClip(const char *soundName, float fFadeInTime, int emitIndex, Vector *pPlayPos)
{

	char trackStr[128] = "";
	int trackType;
	if( !GetSoundTrackName( soundName, trackStr, sizeof( trackStr ), trackType ) )
		return false;

	MusicMasterTrack *mTrack = GetTrack( trackStr );
	if( !mTrack )
	{
		return false;
	}

	// if stopped we abort
	if( GetBlockListStatus( trackStr ) )
	{
		MusicMsg( "BLOCKED: %s\n", trackStr );
		return false;
	}

	if( !mTrack->m_trackType )
		mTrack->m_trackType = trackType;

	// only play if it isn't already
	if( !mTrack->HasClip( soundName ) )
	{
		mTrack->QueueClip( soundName, fFadeInTime, emitIndex, pPlayPos );
		// mTrack->Update();
		return true;
	}
	return false;
	
}

