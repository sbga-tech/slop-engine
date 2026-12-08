//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "usermessages.h"
#include "shake.h"
#include "voice_gamemgr.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


void RegisterUserMessages()
{
	usermessages->Register( "Geiger", 1 );		// geiger info data
	usermessages->Register( "Train", 1 );		// train control data
	usermessages->Register( "HudText", -1 );
	usermessages->Register( "SayText", -1 );
	usermessages->Register( "SayText2", -1 );
	usermessages->Register( "TextMsg", -1 );
	usermessages->Register( "HudMsg", -1 );
	usermessages->Register( "ResetHUD", 1 );	// called every respawn
	usermessages->Register( "GameTitle", 0 );	// show game title
	usermessages->Register( "ItemPickup", -1 );	// for item history on screen
	usermessages->Register( "ShowMenu", -1 );	// show hud menu
	usermessages->Register( "Shake", 13 );		// shake view
	usermessages->Register( "Fade", 10 );	// fade HUD in/out
	usermessages->Register( "VGUIMenu", -1 );	// Show VGUI menu
	usermessages->Register( "Rumble", 3 );	// Send a rumble to a controller
	usermessages->Register( "CloseCaption", -1 ); // Show a caption (by string id number)(duration in 10th of a second)
	usermessages->Register( "CloseCaptionDirect", -1 ); // Show a forced caption (by string id number)(duration in 10th of a second)

	usermessages->Register( "SendAudio", -1 );	// play radio command
	usermessages->Register( "RawAudio", -1 );	// play a .wav as a radio command

	usermessages->Register( "VoiceMask", VOICE_MAX_PLAYERS_DW*4 * 2 + 1 );
	usermessages->Register( "RequestState", 0 );

	usermessages->Register( "BarTime", -1 );	// For the C4 progress bar.
	usermessages->Register( "Damage", -1 );		// for HUD damage indicators
	usermessages->Register( "RadioText", -1 );		// for radio text display
	usermessages->Register( "HintText", -1 );	// Displays hint text display
	usermessages->Register( "KeyHintText", -1 );	// Displays hint text display
	
	usermessages->Register( "ReloadEffect", 4 );			// a player reloading..
	usermessages->Register( "PlayerAnimEvent", -1 );	// jumping, firing, reload, etc.

	usermessages->Register( "AmmoDenied", 2 );
	usermessages->Register( "UpdateRadar", -1 );
	usermessages->Register( "KillCam", -1 );
	usermessages->Register( "MarkAchievement", -1 );

	// TERROR:
	usermessages->Register( "Splatter", 1 );
	usermessages->Register( "MeleeSlashSplatter", 1 );
	usermessages->Register( "MeleeClubSplatter", 1 );
	usermessages->Register( "MudSplatter", 1 );
	usermessages->Register( "SplatterClear", 0 );
	usermessages->Register( "MessageText", -1 );
	usermessages->Register( "TransitionRestore", 0 );
	usermessages->Register( "Spawn", 1 );
	usermessages->Register( "CreditsLine", -1 );
	usermessages->Register( "CreditsMsg", 0 );
	usermessages->Register( "JoinLateMsg", 0 );
	usermessages->Register( "StatsCrawlMsg", 0 );
	usermessages->Register( "StatsSkipState", 2 );
	usermessages->Register( "ShowStats", -1 );
	usermessages->Register( "BlurFade", 0 );
	usermessages->Register( "MusicCmd", -1 );
	usermessages->Register( "WitchBloodSplatter", -1 );
	usermessages->Register( "AchievementEvent", -1 );
	usermessages->Register( "PZDmgMsg", -1 );
	usermessages->Register( "AllPlayersConnectedGameStarting", 0 );
	usermessages->Register( "VoteRegistered", 1 );
	usermessages->Register( "DisconnectToLobby", 0 );
	usermessages->Register( "CallVoteFailed", 1 );
	usermessages->Register( "SteamWeaponStatData", -1 );
	usermessages->Register( "CurrentTimescale", 4 );	// Send one float for the new timescale
	usermessages->Register( "DesiredTimescale", 16 );	// Send timescale and some blending vars
	usermessages->Register( "PZEndGamePanelMsg", 1 );
	usermessages->Register( "PZEndGamePanelVoteRegisteredMsg", 1 );
	usermessages->Register( "PZEndGameVoteStatsMsg", 8 );
	usermessages->Register( "VoteStart", -1 );
	usermessages->Register( "VotePass", -1 );
	usermessages->Register( "VoteFail", 1 );
}

