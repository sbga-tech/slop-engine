// Music.h
// Encapsulation of the musical soundtrack controller
// Author: Michael Booth, Copyright 2006 Turtle Rock Studios, Inc.

#ifndef _MUSIC_H_
#define _MUSIC_H_

#include "sharedmusic.h"

class CTerrorPlayer;

#define CUSTOM_SUFFIX_SIZE 128


class ScalarDeltaMeter
{
public:
	float m_meter;
	float m_oldValue;

	CountdownTimer m_decayTimer;
	
	ScalarDeltaMeter(void)
	{
		Reset();
	}
	
	void Reset(void)
	{
		m_meter = 0.0;
		m_oldValue = 0.0;
		m_decayTimer.Invalidate();
	}

	// takes delta as arg
	float UpdateMeter(float deltaValue, float incrementFactor, float decayTime, bool slowIn = false, bool reverse = false);
	// calculates delta
	float UpdateMeterDelta(float curValue, float incrementFactor, float decayTime, bool slowIn = false, bool invertDelta = false, bool reverse = false);
	// instant upwards motion decaying downward
	float UpdateMeterMax(float value, float decayTime, bool slowIn = false, bool reverse = false);
};


void PlayMusicToSurvivors(const char *szGameSound);						// plays the spec'd music to survivors
void PlayCustomFinaleMusic(const char *szGameSound);					// plays custom finale music to players


/**
 * The Music controller responsible for the musical soundtrack
 * each player hears.
 */
class Music
{
public:
	Music( CTerrorPlayer *me );
	virtual ~Music();

	DECLARE_CLASS_NOBASE( Music );
	DECLARE_EMBEDDED_NETWORKVAR();

	static void PrecacheMusic( void );

	void CollectZombieData(void);
	void UpdateMeters( void );

	void Update( void );
	void Reset( void );
	void Init( void );

	int GetInCheckPoint( void );

	virtual void ClearDeathDSP(void);
	virtual bool IsL4D1( void );
	virtual void AppendMissionStr(char *src, char *dst );
	virtual void AppendZombatMissionStr(char *src, char *dst );


	virtual void OnMissionStart( void );				// we are preparing to start our journey
	virtual void OnEnterCheckpoint( void );
	virtual void OnEnterSurvival( void );
	virtual void OnSurvivalStart( void );
	virtual void OnLeaveMissionStartArea( void );
	virtual void OnCheckpointReached( void );			// we are in a checkpoint, safe for the moment, but preparing to move on
	virtual void OnFinaleCheckpointReached( void );		// we are in the checkpoint before the finale, safe for the moment, but preparing to move on
	virtual void OnLeaveCheckpoint( void );
	virtual void OnLandmarkRevealed( string_t eventName );	// we have reached and are looking at landmark place in the mission
	virtual void OnBossApproaching( void );				// a "boss" enemy encounter is imminent
	virtual void OnBossDefeated( ZombieClassType bossType  );				// the "boss" has been defeated - end the music
	virtual void OnFinaleFinalBattle( void );
	virtual void OnMissionWon( void );					// we have won the mission
	virtual void OnMissionWonDone( void );
	virtual void OnMissionLost( void );					// we have lost the mission (ie: everyone died)
	virtual void OnKilled( bool wasBleedingOut );						// we have died
	virtual void OnRevivedFromDeath( void );						// was dead, not anymore

	virtual void OnApproachingScavengeRoundWin( void );
	virtual void OnScavengeRoundStart( void );
	virtual void OnScavengeRoundHalftime( void );
	virtual void OnScavengeRoundEnd( void );
	virtual void OnScavengeOvertimeStart( void );
	virtual void OnScavengeOvertimeTimeAdded( void );

	// Terror specific - probably needs a derived class
	virtual void OnPZInRange( void );
	virtual float OnPZAlert( int iEntIndex, float dist, const char *pszPZName, float fIntervalTime ); // play pzalerts
	virtual void OnBoomerSpawn( void );
	virtual void OnBoomerAlert( int iEntIndex, float dist );
	virtual void OnVomitedUpon( void );					// we have just been hit by vomit, and are IT
	virtual void OnITExpired( void );					// IT wore off
	virtual void OnSmokerSpawn( void );
	virtual void OnSmokerAlert( int iEntIndex, float dist );
	virtual void OnPulledByTongue( void );
	virtual void OnChoked( void );						// we were just choked by a Smoker
	virtual void OnReleasedByTongue( void );			// we were being choked, and now we aren't
	virtual void OnHunterSpawn( void );
	virtual void OnHunterAlert( int iEntIndex, float dist );
	virtual void OnLunged( void );						// we were just lunged by a Hunter
	virtual void OnPounced( void );						// we were just pounced by a Hunter
	virtual void OnPounceEnded( void );					// we were pounced, but we were just saved, or we went incapacitated
	virtual void OnJockeySpawn( void );
	virtual void OnJockeyAlert( int iEntIndex, float dist ); // a Jockey's been spawned so vocalize an alert
	virtual void OnJockeyRide( void );
	virtual void OnJockeyRideEnded( void );
	virtual void OnSpitterSpawn( void );
	virtual void OnSpitterAlert( int iEntIndex, float dist );
	virtual  void OnSpitterSpit( int iSpitEntIndex );      // spitter has spit
	virtual  void OnSpitterSpitEnded( void );      // spitter spit has ended
	virtual  void OnSpitterSpitAttack( void );      // We are being hurt by spitter spit
	virtual  void OnSpitterSpitAttackEnded( void );      // We are no longer being hurt by spitter spit

	virtual void OnChargerSpawn( void );
	virtual void OnChargerAlert( int iEntIndex, float dist ); // a Charger's been spawned so vocalize an alert
	virtual void OnStruck( void );						// we were struck by a charger so we'll play some music
	virtual void OnStruckEnd( void );						// charger has died so stop playing struck music 
	virtual void OnPummeled( void );						// we are being slammed by a charger so we'll play some music
	virtual void OnPummeledEnd( void );						// charger has died so stop playing slammed music 

	virtual void OnAdrenalineStart( void );				// survivor has taken adrenaline
	virtual void OnAdrenalineStop( void );              // adrenaline has worn off

	virtual void OnAmbientMobSpawn();
	virtual void OnMobSpawn( int mobSpawnSize, int pendingMobLocation ); // a mob spawned, just set bool
	virtual void OnMobApproachingNear( int mobSize );	// a large mob just appeared close by

	virtual void OnLedgeHangTwoHands( void );			// we are hanging with both hands
	virtual void OnLedgeHangOneHand( void );			// we are hanging with only one hand
	virtual void OnLedgeHangFingers( void );			// we are hanging by our fingertips
	virtual void OnLedgeHangBleedingOut( void );		// we are hanging and about to bleed out and fall
	virtual void OnSavedFromLedgeHang( void );			// we were hanging, but were saved
	virtual void OnFellToDeathFromLedgeHang( void );	// we were hanging, and fell to our death
	virtual void OnDroppedFromLedgeHang( void );		// we were hanging, and voluntarily let go

	virtual void OnDown(void);							// down on the ground
	virtual void OnDownEnded(void);						// revived

	virtual void OnDownAndBeaten( void );				// we are incapacitated, taking a beating
	virtual void OnDownAndBeatenEnded( void );			// we are no longer incapacitated, or our beating ended
	virtual void OnBleedingOut( void );					// we are incapacitated and about to bleed out and die
	virtual void OnBleedingOutEnded( void );			// we were bleeding out, but we are no longer incapacitated


	virtual void OnLargeAreaRevealed( void );			// we just walked into a new, large, space
	virtual void OnSmallAreaRevealed( void );			// we just walked into a new, large, space

	virtual void OnScavengeLevelChange( int iScavengeLevel );				// scavenge gameplay level has changed

	virtual void OnPlayerRestored( CTerrorPlayer *pOldPlayer );				// player state is being restored from an old player (used when taking over bots)

	virtual void PlayInOut(const char *pInsideEntry, const char *pOutSideEntry, int iEntityIndex); // Sends command to client to play one of two sounds based on player in out position.

	void SetCustomZombatSuffix( const char *pszCustomSuffix );

	bool IsPlayingZombatMusic(void)
	{
		return m_playingZombatMusic > 0.0 ? true : false;
	};

	void AddWitchInRange( EHANDLE hWitch )
	{
		if( !m_hWitchesInRange.HasElement( hWitch ) )
		{
			m_hWitchesInRange.AddToTail( hWitch );
		}
	};
	void RemoveWitchInRange( EHANDLE hWitch )
	{
		m_hWitchesInRange.FindAndRemove( hWitch );
	};

	bool IsPlayingWWitchMusic( void ) { return m_bPlayingWWitchMusic; }  // is the music object playing angry witch music?

	bool m_missionStarted;

	bool m_firedWeapon;
	float m_doDamage;

	ScalarDeltaMeter m_gunFireMeter;
	ScalarDeltaMeter m_gunFireSlowMeter;
	ScalarDeltaMeter m_damageMeter;
	ScalarDeltaMeter m_doDamageMeter;
	ScalarDeltaMeter m_doDamageSlowMeter;

	ScalarDeltaMeter m_soloSuccessMeter;
	ScalarDeltaMeter m_mobRulesMeter;
	ScalarDeltaMeter m_zombieSightMeter;

	ScalarDeltaMeter m_threatMeter;
	ScalarDeltaMeter m_actionMeter;
	ScalarDeltaMeter m_calmMeter;
	ScalarDeltaMeter m_ambientMeter;

	float m_attackCICloseMeter;
	float m_attackCIVeryCloseMeter;

	bool m_bStopZombatMusic;
	float m_playingZombatMusic;

	CountdownTimer m_smokerAlertMinIntervalTimer;
	CountdownTimer m_boomerAlertMinIntervalTimer;
	CountdownTimer m_hunterAlertMinIntervalTimer;
	CountdownTimer m_jockeyAlertMinIntervalTimer;
	CountdownTimer m_chargerAlertMinIntervalTimer;
	CountdownTimer m_spitterAlertMinIntervalTimer;

	CountdownTimer m_witchIsDeadTimer;

	void PlayMusic( const char *music, int iEntIndex = 0, float fadeTime = -1.0, bool bBroadcastToOthers = false, bool position = false);
	void StopMusic( const char *music, float fadeTime = -1.0, bool track = false);

protected:
	enum FadeType
	{
		DONT_FADE_OUT = 0,
		FADE_OUT = 1
	};

	void Play( const char *musicName, int entIndex = 0, float fadeTime = -1.0, bool bBroadcastToOthers = false, bool position = false);
	void StopPlaying( const char *sound, float fadeTime = -1.0, bool track = false);
	void SendCommand( const char *cmd, const char *pInsideEntry, const char *pOutSideEntry, int iEntityIndex );

	static void PrecacheMusicEvent( const char *musicName );

	void PlayMomentOfSilence( void );

	void SetCheckPoint(int status);

	CNetworkVar( float, nv_m_CIDamageDuck );
	CNetworkVar( float, nv_m_CIDamageMob );
	CNetworkVar( float, nv_m_zombatMusic );
	CNetworkVar( float, nv_m_zombatMusic2 );
	CNetworkVar( float, nv_m_zombatMusic3);


	CNetworkVar( float, m_fNVAdrenaline );

	float m_CIDamageMobLast;
	
	CNetworkVar( int, nv_m_inCheckpoint );

	bool m_pounced;
	bool m_pummeled;
	bool m_ridden;
	bool m_tongued;
	bool m_puked;

	bool m_witchExists;
	bool m_witchAttacking;
	bool m_witchBurning;
	CNetworkVar(float, nv_m_witchRage);

	CountdownTimer m_wanderWitchMusicTimer;
	bool m_bPlayingWWitchMusic;

	CUtlVector < EHANDLE > m_hWitchesInRange;

	bool m_tankAttacking;

	CNetworkVar( float, nv_m_ambientVolume );
	bool m_ambientMusicPlayed;

	
	CountdownTimer m_updateIntervalTimer;

	int m_zombieChoirEntIndex;
	CountdownTimer m_zombieChoirEntTimer;

	int m_mobApproachingFar;
	int m_mobApproachingNear;

	bool m_mobSpawned;

	CountdownTimer m_calmTimer;
	CountdownTimer m_ambientMusicTimer;
	bool m_isAmbientMusicPending;

	CountdownTimer m_safeMusicTimer;
	bool m_isSafeMusicPending;

	CountdownTimer m_mobChoirTimer;
	CountdownTimer m_largeRevealTimer;


	// Zombie data
	int m_numCITotal;
	CUtlVector< Infected * > m_CITotalList;
	CUtlVector< float > m_CITotalDistList;

	int m_numAllCIInRange;
	CUtlVector< Infected * > m_CIAllList;
	CUtlVector< float > m_CIAllDistList;

	float m_cumAttackCIInRange;
	int m_numAttackCITotal;
	int m_numAttackCIInRange;
	CUtlVector< Infected * > m_CIAttackList;
	CUtlVector< float > m_CIAttackDistList;

	float m_cumWanderCIInRange;
	int m_numWanderCITotal;
	int m_numWanderCIInRange;
	CUtlVector< Infected * > m_CIWanderList;

	// "near" zombies
	float m_cumAttackCINear;
	int m_numAttackCINear;

	// very close zombies
	float m_cumAttackCIClose;
	int m_numAttackCIClose;

	// very close zombies
	float m_cumAttackCIVeryClose;
	int m_numAttackCIVeryClose;

	// targeting attackers
	float m_cumAttackCIWithTarget;
	int m_numAttackCIWithTarget;

	bool m_tankExists;

	char m_szCustomZombatString[CUSTOM_SUFFIX_SIZE];					// this overrides current zombat suffix

	CTerrorPlayer *m_me;								// the listener of this music	

	int	m_nPlayerIndexEncodeBits;
};

EXTERN_SEND_TABLE(DT_Music);

#endif // _MUSIC_H_
