// MVPAwardTemplate.cpp
// An award given to one player based on the votes of the others
// Author: Graham Smallwood, February 2007
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "mvpawardtemplate.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------------------------------------
CMVPAwardTemplate::CMVPAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CMVPAwardTemplate::~CMVPAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CMVPAwardTemplate::OnCreate()
{
	ListenForGameEvent( "finale_win" );
	ListenForGameEvent( "mission_lost" );
	ListenForGameEvent( "final_reportscreen" );
}

//-----------------------------------------------------------------------------------------------------------
void CMVPAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	/*
		Each reportpanel will have a button on it.  reportscreen will disable the button of the local player.
		Pressing a button will make RP call a function on RS with player in it.  RS will create a client command 
		for MVP <name>.  Server will handle the command, double check the vote is not for the command issuer,
		and set the MVP target in TerrorPlayer.  Vote target will be transmitted, so local player can see the 
		correct button depressed.  At the start of the transition after game over (final score screen is one 
		last chance to vote), all other human survivors present voting for me gives me the award.

		That's one way, but it gives the problem of not ever actually seeing the MVP for the current game.  Another
		solution would be a pop up before the final score screen came up.  Game Over cam, pop up a screen asking for vote,
		game is hung waiting for votes.  Final vote triggers the awarding of MVP.  Then you can go to award screen.
		But would want some data to base vote on.  I guess you can just open the report screen if you want.
		Would need a timeout to keep retarded people who don't see things on the screen from holding up the game.
		If you don't vote, you can't win.  That makes abstaining never a smart choice instead of maybe helping.

		Client menu up means you can still open reportscreen.  But all numbers are eaten, even if not a current choice.

		Vote target is stored in TP so I can transmit it later when we have buttons.  And we'll also have to save
		it across transitions then too so you can vote early.
	*/

	if( FStrEq(eventName, "finale_win") || FStrEq(eventName, "mission_lost") )
	{
		// Disabling because it goes by too fast and has never been used: engine->ClientCommand( owner->edict(), "show_menu MVP;" );
	}
	else if( FStrEq(eventName, "final_reportscreen") )
	{
		// This award is earned if, right before the final score is shown, we have the most voters votes for MVP, ties don't count.
		CTerrorPlayer *myVote = owner->GetMVPChoice();
		if( myVote == NULL  ||  myVote == owner )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MVP- Failure. Automatically can't win if didn't vote for anyone.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			return;
		}

		int myIndex = -1;
		int highVotes = -1;
		int highPlayer = -1;
		int voteCount[MAX_PLAYERS];
		bool tieForFirst = false;
		for( int voteIndex = 0; voteIndex < MAX_PLAYERS; voteIndex++ )
			voteCount[voteIndex] = 0;

		for( int playerIndex = 0; playerIndex < MAX_PLAYERS; playerIndex++ )
		{
			// Go through everyone to get their votes
			CTerrorPlayer *currentPlayer = ToTerrorPlayer(UTIL_PlayerByIndex( playerIndex ));
			if( currentPlayer && currentPlayer->GetTeamNumber() == TEAM_SURVIVOR )
			{
				if( currentPlayer->GetMVPChoice() )
				{
					// Current guy voted for X
					int voteIndex = currentPlayer->GetMVPChoice()->entindex();
					voteCount[voteIndex] += 1;
					if( voteCount[voteIndex] > highVotes )
					{
						// Hey, X is winning now
						highVotes = voteCount[voteIndex];
						tieForFirst = false;
						highPlayer = voteIndex;
					}
					else if( voteCount[voteIndex] == highVotes )
					{
						// There is a tie for first, so nobody will win now
						tieForFirst = true;
					}
				}

				if( currentPlayer == owner )
				{
					myIndex = playerIndex;
				}
			}
		}

		if( myIndex == -1 )
			return;

		if( myIndex == highPlayer  &&  highVotes >= 2  &&  !tieForFirst )
		{
			// I had the clear high votes, and I had at least 2
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MVP- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			OnConditionsMet( AWARD_MVP );
		}
		else if( !tieForFirst )
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MVP- Failure. Had %d votes, winner had %d.\n", owner->GetPlayerName(), owner->GetUserID(), voteCount[myIndex], highVotes ) );
		}
		else
		{
			AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -MVP- Failure. Had %d votes, but tie for first at %d.\n", owner->GetPlayerName(), owner->GetUserID(), voteCount[myIndex], highVotes ) );
		}
	}
}



