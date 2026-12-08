// Music.h
// Encapsulation of the musical soundtrack controller
// Author: Michael Booth, Copyright 2006 Turtle Rock Studios, Inc.

#ifndef CLIENT_MUSIC_H
#define CLIENT_MUSIC_H


#include "soundenvelope.h"
#include "sharedmusic.h"
#include "tier1/utlstringmap.h"
#include "tier1/utlvector.h"
#include "tier1/utlstring.h"

#include "clientmusicmaster.h"

class C_TerrorPlayer;

//typedef CHandle< CTerrorPlayer > CTerrorPlayerHandle;



/**
* The Music controller responsible for the musical soundtrack
* each player hears.
*/
class Music
{
public:
	Music( C_TerrorPlayer *me );
	virtual ~Music();

	DECLARE_CLASS_NOBASE( Music );
	DECLARE_EMBEDDED_NETWORKVAR();

	void Init( void );
	void Reset( void );									///< reset to initial state
	void Update( void );								///< per frame maintenance

	void MsgFunc_MusicCmd( bf_read &msg );
	void PlayCommand(const char *sound, float fadeTime = -1.0, int emitIndex = 0, Vector *pPlayPos = NULL);
	void StopCommand(const char *sound, float fadeTime, bool track);
	void GeneralCommand(const char *command, const char *pArgOne, const char *pArgTwo, int iArgThree);
	void ScanEnvForCues(void);

	void ProcessDynamicMix(void);

	bool IsPlayingDeathMusic() const;

	MusicMasterMultiTrack *m_masterMultiTrack;

	float nv_m_CIDamageDuck;
	float nv_m_CIDamageMob;
	float nv_m_CIDamageMobLast;
	float nv_m_zombatMusic;
	float nv_m_zombatMusic2;
	float nv_m_zombatMusic3;

	bool nv_m_witchAttacking;
	float nv_m_witchRage;
	float nv_m_ambientVolume;
	float m_ambientVolumeLast;
	float m_fNVAdrenaline;


	bool m_beenInCheckpoint;
	int nv_m_inCheckpoint;
	bool m_gameOver;
	

protected:
	friend class C_MusicEvent;

	void SetEngagement(bool engageEngine);
	void SetSplitEngagement(bool engageSplit);
	void OnPlayerRestored( int iOldPlayerEntIndex );
	bool SetCurrentCheckPointCue(const char *sound);
	// void IncrementCheckPointIndex(const char *sound);

	C_TerrorPlayer *m_me;								///< the listener of this music

	char currentCheckPointCue[64];
	bool m_oneUpdate;

	CUtlString m_sSurvivorDeathTrackName;

	friend void UpdateMusic();
};

EXTERN_RECV_TABLE(DT_Music);

void UpdateMusic();

#endif  //CLIENT_MUSIC_H
