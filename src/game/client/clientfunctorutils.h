// ClientFunctorUtils.h
// Useful functors
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef CLIENT_FUNCTOR_UTILS_H
#define CLIENT_FUNCTOR_UTILS_H

#include "nextbot/c_nextbot.h"
#include "sharedfunctorutils.h"

//--------------------------------------------------------------------------------------------------------
/**
 * NOTE: The functors in this file should ideally be game-independant, 
 * and work for any Source based game
 */
//--------------------------------------------------------------------------------------------------------


//--------------------------------------------------------------------------------------------------------
/**
 * Iterate each "actor" in the game, where an actor is a Player or NextBot
 */
template < typename Functor >
inline bool ForEachActor( Functor &func )
{
	VPROF("ForEachActor");
	IGameResources *gr = GameResources();

	// iterate all players
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CBasePlayer *player = UTIL_PlayerByIndex( i );

		if ( player == NULL )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if ( gr && !gr->IsConnected( i ) )
			continue;

		if ( player->IsDormant() )
			continue;

		if ( func( player ) == false )
		{
			return false;
		}
	}

	// iterate all NextBots
	return TheClientNextBots().ForEachCombatCharacter( func );
}


//--------------------------------------------------------------------------------------------------------
/**
 * The interface for functors for use with ForEachActor() that
 * want notification before iteration starts and after interation
 * is complete (successful or not).
 */
class IActorFunctor
{
public:
	virtual void OnBeginIteration( void )						{ }		// invoked once before iteration begins

	virtual bool operator() ( CBaseCombatCharacter *them ) = 0;

	virtual void OnEndIteration( bool allElementsIterated )		{ }		// invoked once after iteration is complete whether successful or not
};


//--------------------------------------------------------------------------------------------------------
/**
 * Iterate each "actor" in the game, where an actor is a Player or NextBot
 * Template specialization for IActorFunctors.
 */
template <>
inline bool ForEachActor( IActorFunctor &func )
{
	VPROF("ForEachActor");
	func.OnBeginIteration();

	bool isComplete = true;
	IGameResources *gr = GameResources();

	// iterate all players
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CBasePlayer *player = UTIL_PlayerByIndex( i );

		if ( player == NULL )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if ( gr && gr->IsConnected( i ) )
			continue;

		if ( player->IsDormant() )
			continue;

		if ( func( player ) == false )
		{
			isComplete = false;
			break;
		}
	}

	if ( !isComplete )
	{
		// iterate all NextBots
		isComplete = TheClientNextBots().ForEachCombatCharacter( func );
	}

	func.OnEndIteration( isComplete );

	return isComplete;
}


#endif // CLIENT_FUNCTOR_UTILS_H
