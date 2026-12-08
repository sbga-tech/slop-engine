// ClientMusicMaster.h
// Encapsulation of the musical soundtrack master controller
// Author: Mike Morasky, Copyright 2007 Valve, Inc.


#ifndef CLIENT_MUSICMASTER_H
#define CLIENT_MUSICMASTER_H


#include "soundenvelope.h"
#include "sharedmusic.h"
#include "utlstringmap.h"
#include "utlvector.h"
#include "con_nprint.h"
#include "interval.h"

class C_TerrorPlayer;


enum MusicClipState
{
	PLAYING,
	STOPPED,
	PAUSED
};
enum MusicTrackType
{
	TRACK_NONE = 0,
	TRACK_QUEUED,
	TRACK_MULTI,
};

// --------------------------------------------------------------------

class MusicChannels
{
public:
	MusicChannels(int minChannel, int maxChannels);
	virtual ~MusicChannels();

	DECLARE_CLASS_NOBASE( MusicChannels );
	DECLARE_EMBEDDED_NETWORKVAR();
	
	int getFreeChannel(void);
	

protected:

	int m_freeChannel;
	int m_baseChannel;
	int m_maxChannel;
	

};

EXTERN_RECV_TABLE(DT_MusicChannels);

class MusicMasterMultiTrack;

class MusicMasterClip
{
public:
	MusicMasterClip(const char *musicName,
					int freeChannel,
					MusicMasterMultiTrack *masterMultiTrack,
					float fFadeInTime = -1.0,
					int iEmitIndex = 0,
					Vector *pPlayPos = NULL);

	virtual ~MusicMasterClip(void);

	DECLARE_CLASS_NOBASE( MusicMasterClip );
	DECLARE_EMBEDDED_NETWORKVAR();


	void Print(void);
	int Debug(bool localPlayer, int index);

	void Reset(void);

	void SetPatch(void);
	void DeletePatch(void);
	void SetData(const char *musicName);
	void SetStartAndEndTimes(void);

	void Play(void);
	bool Stop(float fFadeTime = -1.0, bool bForceStop = false);

	// void DeleteDeleteQueue(void);
	void SetDynVolume(float fVolume);

	bool Loops(void);
	bool EngineIsEngaged(void);
	float GetElapsed(void);
	float GetElapsedGlobal(void);
	float GetRemaining(void);
	bool HasElapsed(void);

	float GetNextTargetTime(float offset, int tagDelay, int tagIndex = -1);
	bool IsAtTargetTime(float targetTime);

	bool IsFinished(void);

	void SetTagListFromDenom(float denom);
	void GetTagsFromParams( CSoundParameters *params );
	void GetDataFromFile( const char *sound );
	
	float CalculateVolume(void);
	void UpdateVolume(void);

	bool IsNullWave(void);
	
	float GetNearestTag(float offset, int tagDelay);
	float GetCurrentTimeInClip(void);
	float GetClipStartTimeInTrack(void);
	float GetClipStartTimeInGlobal(void);
	void PrintTags(void);


	char m_name[128];
	char m_sndFile[128];

//	C_TerrorPlayer *m_me;
	
	int m_channel;
	int m_emitIndex;
	float m_fadeInTime;
	
	float m_tempoBPM;

	bool m_engageEngine;
	bool m_dontDisengage;
	bool m_dontEngage;

	bool m_engageSplit;
	bool m_playSplit;

	CSoundPatch *m_patch;	
	CSoundPatch *m_sibling;	
	float m_duration;
	bool m_loops;

	bool m_hasStarted;
	float m_startTime;
	float m_targetTime;
	float m_endTime;

	bool m_playToEnd;
	float m_fadeOut;
	int m_priority;
	
	char m_autoQueue[128];
	char m_duckTrackList[256];
	char m_stopTrackList[256];
	char m_blockTrackList[256];

	char m_tagTrack[128];
	bool m_waitForTag;
	bool m_targetTimeSet;

	float m_volume;
	float m_duckVolume;
	float m_dynVolume;
	

	interval_t m_delayInterval;
	bool m_delayed;
	CountdownTimer m_delayTimer;

	interval_t m_tagDelayInterval;
	int m_tagDelayMult;
	int m_tagIndex;

	bool m_playFromPos;
	Vector m_playPos;

	float m_sliceDenom;
//	bool m_broadcastOthers;
	

 //!!!!!!!!! SHOULDN'T NEED ANY DELETE QUE HERE!!

	// CUtlVector< CSoundPatch * > m_deleteQue;
	

	MusicClipState m_state;

	const char* m_pszDebugTankMusic;

	
protected:

	MusicMasterMultiTrack *m_masterMultiTrack;

	CUtlVector<float>	m_tags;

};

EXTERN_RECV_TABLE(DT_MusicMasterClip);	


class MusicMasterTrack
{
public:
	MusicMasterTrack(int baseChannel, int numChannels, MusicMasterMultiTrack *masterMultiTrack);
	virtual ~MusicMasterTrack();

	DECLARE_CLASS_NOBASE( MusicMasterTrack );
	DECLARE_EMBEDDED_NETWORKVAR();
	
	void Print(void);
	int Debug(bool localPlayer, int index);

	void ResetActiveClip(void);
	void ResetQueued(void);

	void DeleteFinished(void);
	void DeleteDeleteQueue(void);
	

	void Update(void);
	void SetEngagement(bool engageEngine);
	void SetSplitEngagement(bool engageSplit);
		
	void StopActiveClip(float fFadeTime = -1.0, bool bForceStop = false);
	void StopTrack(float fFadeTime = -1.0, bool bForceStop = false);
	bool MasterActive(void);
	bool ActiveClipFinished(void);
	void QueueClip( const char *musicName, float fFadeInTime = -1.0, int emitIndex = 0, Vector *pPlayPos = NULL);
	bool QueueClip( MusicMasterClip *clip);
	int  NumClipsQueued(void);
	int GetClipQueIndex(const char *clipName);
	void RemoveClipFromQueue(const char *clipName);

	bool ClipsQueued(void);
	bool IsClipQueued(const char *clipName);
	bool IsClipPlaying(const char *clipName);

	bool HasClip(const char *clipName);
	void SetDynVolume(float fVolume);

	float GetElapsedGlobal(void);
	float GetNextTargetTime(float offset, int tagDelay, int tagIndex = -1);
	bool IsAtTargetTime(float targetTime);
	void PlayQueuedIfAtTag(void);
	void PlayQueuedAsMaster(void);
	bool GetDuckListStatus( const char *trackName );
	bool GetStopListStatus( const char *trackName );
	bool GetBlockListStatus( const char *trackName );

	char m_name[128];
	
	bool m_engageEngine;	
	bool m_engageSplit;

	int m_trackType;
	float m_dynVolume;

	CUtlVector< MusicMasterClip * > m_deleteQue;

	MusicMasterClip *m_activeClip;
	CUtlVector<	MusicMasterClip *> m_activeClips;

	CUtlVector< MusicMasterClip * > m_vQue;

	MusicChannels *m_musicChannels;

protected:
	MusicMasterMultiTrack *m_masterMultiTrack;

	
};

EXTERN_RECV_TABLE(DT_MusicMasterTrack);

class MusicMasterMultiTrack
{
public:
	MusicMasterMultiTrack(int minChannel);
	virtual ~MusicMasterMultiTrack();

	DECLARE_CLASS_NOBASE( MusicMasterMultiTrack );
	DECLARE_EMBEDDED_NETWORKVAR();
	

	void Print(void);
	void Debug(C_TerrorPlayer *player, bool curPlayer, int index);


	void ResetAllActiveClips(void);
	void ResetAllQueued(void);
	void SetAllEngagement(bool engageEngine);
	void SetAllSplitEngagement(bool engageSplit);

	void UpdateAll(void);

	bool GetDuckListStatus( const char *trackName );
	void UpdateDuckListStatus( void );
	bool GetBlockListStatus( const char *trackName);
	void DoStopTrackList( const char *pszStopTrackList );

	MusicMasterTrack* AddTrack(const char *name, int numChannels);
	MusicMasterTrack* GetTrack(const char *trackName);
	MusicMasterTrack* FindTrack(const char *trackName);

	float GetElapsedGlobal(const char *trackName);
	float GetNextTargetTime(const char *trackName, float offset, int tagDelay, int tagIndex = -1);
	bool IsAtTargetTime(const char *trackName, float targetTime);

	float GetCurrentClipTime(const char *trackName);

	bool QueueClip(const char *trackName, const char *soundName, float fFadeInTime = -1.0, int emitIndex = 0, Vector *pPlayPos = NULL);
	bool QueueClip(const char *soundName, float fFadeInTime = -1.0, int emitIndex = 0, Vector *pPlayPos = NULL);

	bool IsClipPlaying(const char *soundName);
	bool IsClipPlayingOnTrack( const char *clipName, char const *pchTrackName );
	static bool GetSoundTrackName(const char *soundName, char *resultString, size_t resultStringSize, int &trackType );

	void StopAll(float fFadeTime = -1.0, bool bForceStop = false);
	bool Stop(const char *trackName, const char *soundName, float fFadeTime = -1.0, bool bForceStop = false);
	bool StopClipTrack(const char *soundName, float fFadeTime = -1.0, bool bForceStop = false);
	bool StopTrack(const char *trackName, float fFadeTime = -1.0, bool bForceStop = false);

	void SetClipTrackDynVolume(const char *soundName, float fVolume);
	void SetTrackDynVolume(const char *trackName, float fVolume);

	bool m_engageEngine;
	bool m_engageSplit;
	
	int m_minChannel, m_maxChannel;

	CUtlDict< MusicMasterTrack*, int > m_masterTrackDict;
	

protected:

	

};

EXTERN_RECV_TABLE(DT_MusicMasterMultiTrack);


#endif // CLIENT_MUSICMASTER_H
