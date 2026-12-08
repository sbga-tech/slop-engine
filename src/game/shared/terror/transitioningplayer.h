// TransitioningPlayer.h
// A placeholder entity representing a player who is still transitioning across a changelevel
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef TRANSITIONING_PLAYER_H
#define TRANSITIONING_PLAYER_H

#include "gameeventlistener.h"
#include "utlvector.h"
#include "terrorshared.h"
#include "cs_weapon_parse.h"

//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
class C_TransitioningPlayer : public C_BaseCombatCharacter
#else
class CTransitioningPlayer : public CBaseCombatCharacter, public CGameEventListener
#endif
{
public:
#ifdef CLIENT_DLL
	DECLARE_CLASS( C_TransitioningPlayer, C_BaseFlex );
	C_TransitioningPlayer( void );
	~C_TransitioningPlayer();
#else
	DECLARE_CLASS( CTransitioningPlayer, CBaseFlex );
	DECLARE_DATADESC();
	CTransitioningPlayer( void );
	~CTransitioningPlayer();
#endif

	void TransitionThink( void );

	virtual int GetHealth( void ) const;
	int GetUserID( void ) const;
	int GetHealthBuffer( void ) const;
	bool IsAlive( void ) const;
	bool IsGoingToDie( void ) const;
	bool IsIncapacitated( void ) const;
	bool IsIT( void ) const;
	const char *GetPlayerName( void ) const;
	SurvivorCharacterType GetCharacter( void ) const;
	int GetScore( void ) const;
	int GetDeaths( void ) const;
	bool HasGrenade( void ) const;
	bool HasMolotov( void ) const;
	bool HasFirstAidKit( void ) const;
	bool HasPainPills( void ) const;
	int GetLoadingProgress( void ) const
	{
		return m_loadingProgress;
	}

#ifdef CLIENT_DLL
	DECLARE_CLIENTCLASS();
	Color GetColor( void ) const;
	virtual char *GetIDString( void );
	virtual CStudioHdr *OnNewModel( void );
	virtual void ClientThink( void );
	void RemoveAddonModels( void );
	virtual float OverrideBlinkWeight( float weight ) const;
	static C_TransitioningPlayer *GetPlayerByCharacter( SurvivorCharacterType character );
	virtual void OnSetDormant( bool bDormant );
#else
	DECLARE_SERVERCLASS();
	virtual int ShouldTransmit( const CCheckTransmitInfo *pInfo );
	void Init(
		const char *playerName,
		int score,
		int deaths,
		int userID,
		int teamNumber,
		int health,
		int healthBuffer,
		bool isAlive,
		bool isDying,
		bool isIncapacitated,
		bool isIT,
		SurvivorCharacterType character );
	void InitItems( CSWeaponID primaryWeaponID, CSWeaponID secondaryWeaponID, bool hasMolotov, bool hasGrenade, bool hasKit, bool hasPills );
	virtual void FireGameEvent( IGameEvent *event );
#endif

private:
	CNetworkVar( int, m_userID );
	CNetworkVar( int, m_score );
	CNetworkVar( int, m_deaths );
	CNetworkVar( int, m_healthBuffer );
	CNetworkVar( int, m_loadingProgress );
	CNetworkVar( bool, m_isAlive );
	CNetworkVar( bool, m_isDying );
	CNetworkVar( bool, m_isIncapacitated );
	CNetworkVar( bool, m_isIT );
	CNetworkString( m_playerName, MAX_PLAYER_NAME_LENGTH );
	CNetworkVar( SurvivorCharacterType, m_character );
	CNetworkVar( bool, m_hasMolotov );
	CNetworkVar( bool, m_hasGrenade );
	CNetworkVar( bool, m_hasFirstAidKit );
	CNetworkVar( bool, m_hasPainPills );
	CNetworkVar( CSWeaponID, m_primaryWeaponID );
	CNetworkVar( CSWeaponID, m_secondaryWeaponID );

#ifdef CLIENT_DLL
	LocalFlexController_t m_blinkFlexController;

	void CreateAddonModel( CSWeaponID weaponID );
	CUtlVector< EHANDLE > m_addonModels;
#endif
};

//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
typedef C_TransitioningPlayer CTransitioningPlayer;
#endif

//--------------------------------------------------------------------------------------------------------
inline int CTransitioningPlayer::GetHealth( void ) const
{
	return m_iHealth;
}

inline int CTransitioningPlayer::GetUserID( void ) const
{
	return m_userID;
}

inline int CTransitioningPlayer::GetHealthBuffer( void ) const
{
	return m_healthBuffer;
}

inline bool CTransitioningPlayer::IsAlive( void ) const
{
	return m_isAlive;
}

inline bool CTransitioningPlayer::IsGoingToDie( void ) const
{
	return m_isDying;
}

inline bool CTransitioningPlayer::IsIncapacitated( void ) const
{
	return m_isIncapacitated;
}

inline bool CTransitioningPlayer::IsIT( void ) const
{
	return m_isIT;
}

inline const char *CTransitioningPlayer::GetPlayerName( void ) const
{
	return m_playerName;
}

inline SurvivorCharacterType CTransitioningPlayer::GetCharacter( void ) const
{
	return m_character;
}

inline int CTransitioningPlayer::GetScore( void ) const
{
	return m_score;
}

inline int CTransitioningPlayer::GetDeaths( void ) const
{
	return m_deaths;
}

inline bool CTransitioningPlayer::HasMolotov( void ) const
{
	return m_hasMolotov;
}

inline bool CTransitioningPlayer::HasGrenade( void ) const
{
	return m_hasGrenade;
}

inline bool CTransitioningPlayer::HasFirstAidKit( void ) const
{
	return m_hasFirstAidKit;
}

inline bool CTransitioningPlayer::HasPainPills( void ) const
{
	return m_hasPainPills;
}

//--------------------------------------------------------------------------------------------------------
extern CUtlVector< CTransitioningPlayer * > g_TransitioningPlayers;

//--------------------------------------------------------------------------------------------------------
/**
 * Iterate each transitioning player in the game
 */
template < typename Functor >
inline bool ForEachTransitioningPlayer( Functor &func )
{
	for( int i=0; i<g_TransitioningPlayers.Count(); ++i )
	{
		CTransitioningPlayer *player = g_TransitioningPlayers[i];
		if ( player == NULL )
			continue;

		if ( player->IsDormant() )
			continue;

		if ( func( player ) == false )
		{
			return false;
		}
	}

	return true;
}

#endif // TRANSITIONING_PLAYER_H
