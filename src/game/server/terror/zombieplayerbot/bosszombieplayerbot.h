// BossZombiePlayerBot.h
// Common functionality of "boss" zombie player-bots (Boomer, Hunter, Smoker, Tank)
// Author: Michael Booth, June 2008

#ifndef _BOSS_ZOMBIE_PLAYER_BOT_H_
#define _BOSS_ZOMBIE_PLAYER_BOT_H_

#include "terrorplayer.h"

#include "nextbotplayer.h"


class BossZombiePlayerBot;


//----------------------------------------------------------------------------------------
/**
 * For use with SearchSurroundingAreas().  Finds area that fewest Survivors can see
 * that is farthest away from them, that we have LOS to.
 */
class EscapeScan
{
public:
	EscapeScan( BossZombiePlayerBot *me );
	bool operator() ( CNavArea *baseArea );

	BossZombiePlayerBot *m_me;
	TerrorNavArea *m_escapeArea;
	int m_visibleEnemyCount;			// how many enemies can see the escapeArea
	float m_rangeSq;					// how far away is the escape area
};

//--------------------------------------------------------------------------------------------------
/**
 * This class contains all of the common functionality of the 
 * more specific boss zombies.
 * Do NOT instantiate a raw BossZombiePlayerBot, only bots dervied from
 * this class.
 */
class BossZombiePlayerBot : public NextBotPlayer< CTerrorPlayer >
{
public:
	typedef CTerrorPlayer PlayerType;		// tricky hack to make DECLARE_CLASS work with templatized base class
	DECLARE_CLASS( BossZombiePlayerBot, NextBotPlayer< CTerrorPlayer > );
	
	BossZombiePlayerBot( void );
	virtual ~BossZombiePlayerBot();


	bool IsBehind( CTerrorPlayer *them ) const;								// return true if we are behind 'them' along the escape route
	CTerrorPlayer *ChooseVictim( CTerrorPlayer *currentVictim, int nChooseVictimFlags = CHOOSE_VICTIM_DEFAULT, CBaseCombatCharacter *pIgnore = NULL );// select which Survivor to attack
	virtual bool ShouldAdvanceOnSurvivors( void ) const;
	virtual bool ShouldRetreatToCover( void ) const;

	// NextBotPlayer housekeeping -------------------------------------------------------------------------------------------
	virtual void Spawn( void );
	virtual void PhysicsSimulate( void );
	virtual void OnTeamChanged( int oldTeam );
	virtual void OnLeaveActiveState( void );
	virtual void OnPreThinkObserverMode( void );

	bool SetHumanSpectator( CTerrorPlayer *player );						// A human wishes to spectate me with the intent to take over
	void ResetHumanSpectator( void );
	int GetHumanSpectatorUserID( void ) const;								// returns the user ID of the human spectator

	// REQUIRED: allocate a BossZombiePlayerBot and bind it to the edict
	static CBasePlayer *AllocatePlayerEntity( edict_t *edict, const char *playerName )
	{
		// do NOT instantiate raw BossZombiePlayerBots, only bots derived from this class
		return NULL;
	}

public:
	// begin INextBot ------------------------------------------------------------------------------------------------------------------
	virtual void Update( void );												// (EXTEND) update internal state

	virtual BossZombiePlayerBot *	GetEntity( void ) const					{ return const_cast< BossZombiePlayerBot * >( this ); }

	virtual const char *GetDebugIdentifier( void ) const;	// return the name of this bot for debugging purposes
	virtual bool IsDebugFilterMatch( const char *name ) const;	// return true if we match the given debug symbol

	/**
	* Should we ever care about noticing physical contact with this entity?
	*/
	virtual bool ShouldTouch( const CBaseEntity *object ) const;

protected:
	CNetworkVar( int, m_humanSpectatorUserID );		// User ID of the human who wants to take over this bot
	CountdownTimer m_reconsiderAttackTargetTimer;
};


inline int BossZombiePlayerBot::GetHumanSpectatorUserID( void ) const
{
	return m_humanSpectatorUserID.Get();
}


#endif // _BOSS_ZOMBIE_PLAYER_BOT_H_
