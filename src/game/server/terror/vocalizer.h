// Vocalizer.h
// Mechanism for emitting vocalizations
// Author: Michael Booth, August 2005, Copyright 2005 Turtle Rock Studios, Inc.

#ifndef _VOCALIZER_H_
#define _VOCALIZER_H_

class CTerrorPlayer;
class TerrorNavArea;

//-----------------------------------------------------------------------------------------------
/**
 * Emit vocalizations
 */
class Vocalizer
{
public:
	Vocalizer( CTerrorPlayer *me );
	
	void Update( void );
	
	void OnInjured( const CTakeDamageInfo &info );	///< invoked when we are injured by something
	void OnTouch( CBaseEntity *other );				///< invoked when we are touching something
	bool OnUse( void );								///< return true if we "consumed" this use keypress
	void OnSpawn( void );
	void OnNavAreaChanged( CNavArea *enteredArea, CNavArea *leftArea );	///< invoked (by UpdateLastKnownArea) when we enter a new nav area (or it is reset to NULL)

	int GetLastSpottedSpawnID( ZombieClassType zombieClass ) const;	///< returns the spawn ID of the special we spotted last
	float GetTimeSinceLastSpotted( ZombieClassType zombieClass ) const;	///< returns the deltaT since we last spotted a special

	bool HasSaidScenarioJoin( void ) const { return m_hasSaidScenarioJoin; }
	void SetHasSaidScenarioJoin( bool hasSaid ) { m_hasSaidScenarioJoin = hasSaid; }

private:
	CTerrorPlayer *m_me;
	
	Vector m_priorForward;					///< last update's forward view vector
	IntervalTimer m_viewStableTimer;

	CountdownTimer m_updateTimer;			///< for throttling updates

	CountdownTimer m_helpTimer;
	CountdownTimer m_friendlyFireTimer;

	IntervalTimer m_specialSpottedTimer[ NUM_ZOMBIE_CLASSES ];
	int m_specialSpottedSpawnID[ NUM_ZOMBIE_CLASSES ];
	
	CountdownTimer m_warnTimer;
	CountdownTimer m_zombieTimer;
	CountdownTimer m_mobTimer;
	CountdownTimer m_zombieWarningSoundListenTimer;

	CountdownTimer m_sickTimer;

	CountdownTimer m_escapeTimer;

	bool Say( const char *sound, SpeechPriorityType priority = SPEECH_PRIORITY_NORMAL, const char *modifiers = NULL );

	EHANDLE m_lastSpecialZombieHeard;
	EHANDLE m_friendWeAreTouching;
	EHANDLE m_otherWeAreTouching;
	IntervalTimer m_touchFriendTimer;
	IntervalTimer m_touchOtherTimer;
	CountdownTimer m_moveTimer;
	
	EHANDLE m_threat;						///< pointing at
	CHandle< CTerrorPlayer > m_friend;		///< pointing at

	bool m_hasSaidScenarioJoin;

	bool m_nearEndOfMap;					///< true if the player is near, or has seen, the end checkpoint or finale area
	const char *m_pszQueuedEndOfMapConcept;
	void UpdateEndOfMap( TerrorNavArea *enteredArea );

	bool TryToWarnAboutSpecial( CBaseCombatCharacter *threat );

	static bool s_bAnyoneHasSaidCheckpointLine;
};


//--------------------------------------------------------------------------------------------------------
inline int Vocalizer::GetLastSpottedSpawnID( ZombieClassType zombieClass ) const
{
	return m_specialSpottedSpawnID[ zombieClass ];
}


//--------------------------------------------------------------------------------------------------------
inline float Vocalizer::GetTimeSinceLastSpotted( ZombieClassType zombieClass ) const
{
	return m_specialSpottedTimer[ zombieClass ].GetElapsedTime();
}


#endif // _VOCALIZER_H_
