// SurvivorBotClient.h
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef SURVIVOR_BOT_CLIENT_H
#define SURVIVOR_BOT_CLIENT_H

#include "clientterrorplayer.h"


//--------------------------------------------------------------------------------------------------------
/**
 * The client-side implementation of the SurvivorBot
 */
class C_SurvivorBot : public C_TerrorPlayer
{
public:
	DECLARE_CLASS( C_SurvivorBot, C_TerrorPlayer );
	DECLARE_NETWORKCLASS();

	C_SurvivorBot();
	virtual ~C_SurvivorBot();

	virtual bool IsBot( void ) const { return true; }
	int GetHumanSpectatorUserID( void ) const;										// returns the user ID of the human spectator;
	int GetHumanSpectatorEntIndex( void ) const;	// returns the entindex of the human spectator
	virtual bool ShouldShowVOIPIcon() const;

	C_BasePlayer *GetHumanSpectator( void );	// returns the idle player that we're representing

	bool HasAHumanSpectator( void ) const { return ( m_humanSpectatorUserID > 0 ); }

private:
	int m_humanSpectatorUserID;
	int m_humanSpectatorEntIndex;
};

inline int C_SurvivorBot::GetHumanSpectatorUserID( void ) const
{
	return m_humanSpectatorUserID;
}

inline int C_SurvivorBot::GetHumanSpectatorEntIndex( void ) const
{
	return m_humanSpectatorEntIndex;
}

inline C_BasePlayer *C_SurvivorBot::GetHumanSpectator( void )
{
	return UTIL_PlayerByUserId( m_humanSpectatorUserID );
}

//--------------------------------------------------------------------------------------------------------
inline C_SurvivorBot *ToSurvivorBot( C_BaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return NULL;

	return assert_cast<C_SurvivorBot *>( pEntity );
}

#endif // SURVIVOR_BOT_CLIENT_H
