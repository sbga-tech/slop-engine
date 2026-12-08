// Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include <string.h>
#include <stdio.h>
#include "voice_status.h"
#include "radio_status.h"
#include "c_playerresource.h"
#include "cliententitylist.h"
#include "c_baseplayer.h"
#include "materialsystem/imesh.h"
#include "view.h"
#include "materialsystem/imaterial.h"
#include "tier0/dbg.h"
#include "cdll_int.h"
#include "c_cs_player.h"
#include "menu.h" // for chudmenu defs
#include "keyvalues.h"
#include <filesystem.h>
#include "c_team.h"
#include "cs_gamerules.h"
#include "terrorgamerules.h"
#include "c_plantedc4.h"
#include "vgui/isurface.h"
#include "terrorshared.h"
#include "transitioningplayer.h"
#include "fmtstr.h"
#include "clientterrorplayerresource.h"
#include "tier1/convar_serverbounded.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

static char s_showMenuName[128] = "";
char s_showMenuFileName[MAX_PATH] = "";
static KeyValues *s_clientMenuFileKV = NULL;

static char s_activeCommands[10][MAX_MENU_STRING];

ConVar cl_menuduration( "cl_menuduration", "10", FCVAR_ARCHIVE, "Client menus will hide after this many seconds (-1 disables)\n" );

static void show_menu_f( const CCommand &args );

static ConCommand show_menu( "show_menu", show_menu_f, "Opens a menu" );

extern wchar_t g_szMenuString[MAX_MENU_STRING];


//--------------------------------------------------------------------------------------------------------
class ClientMenuOptions : public CHudMenu::CHudMenuOptions
{
public:
	ClientMenuOptions() {}

	virtual void PostProcessLine(int choice, CHudMenu::ProcessedLine *line, int selectedItem, int currentAlpha) 
	{
		if ( line->colorOverrideSet )
		{
			line->colorOverride[3] = currentAlpha;
			return;
		}

		const wchar_t *str = &g_szMenuString[ line->startchar ];
		if ( wcsncmp( L">>", str, 2 ) == 0 )
		{
			line->colorOverrideSet = true;
			line->colorOverride = Color(255,255,255,currentAlpha);
			line->startchar += 2;
			line->length -= 2;
		}
		else if ( wcsncmp( L"//", str, 2 ) == 0 )
		{
			line->colorOverrideSet = true;
			line->colorOverride = Color(127,127,127,currentAlpha);
			line->startchar += 2;
			line->length -= 2;
		}
	}
};


//--------------------------------------------------------------------------------------------------------------
/**
 * Returns a float for scaling coordinates for different resolutions.  Valid for cursor hotspots and text positions.
 */
float GetProportionalScale( void )
{
	int wide, tall;
	surface()->GetScreenSize( wide, tall );

	return wide/640.0f + 10.0f;
}

static const char *GetNthSurvivorName( int n, bool allowTransitioningSurvivors )
{
	int foundSurvivors = 0;
	int i;
	for ( i=1; i<=MAX_PLAYERS; ++i )
	{
		if ( g_PR && g_PR->GetTeam( i ) == TEAM_SURVIVOR && g_PR->IsConnected( i ) )
		{
			foundSurvivors++;
			if( foundSurvivors == n )
				return g_PR->GetPlayerName(i);
		}
	}

	if ( allowTransitioningSurvivors )
	{
		for ( i=0; i<g_TransitioningPlayers.Count(); ++i )
		{
			C_TransitioningPlayer *player = g_TransitioningPlayers[i];
			if ( player->GetTeamNumber() == TEAM_SURVIVOR && !player->IsDormant() )
			{
				++foundSurvivors;
				if ( foundSurvivors == n )
				{
					return player->GetPlayerName();
				}
			}
		}
	}

	static char failString[2] = "";
	return failString;
}


//--------------------------------------------------------------------------------------------------------
const char *PerformConVarSubstitution( const char *source, char *destination, int destLen )
{
	if ( !source || !destination )
		return source;

	Q_strncpy( destination, source, destLen );

	char *cvarStart = Q_strstr( destination, "<cvar " );
	if ( cvarStart )
	{
		char *cvarEnd = Q_strstr( cvarStart, ">" );
		if ( cvarEnd )
		{
			// find the cvar
			char cvarStr[128];
			int endPos = cvarEnd - cvarStart;
			Q_StrSlice( cvarStart, 6, endPos, cvarStr, sizeof( cvarStr ) );

			CSplitString cvarArgs( cvarStr, " ");

			if ( cvarArgs.Count() )
			{
				const ConVar *var = cvar->FindVar( cvarArgs[0] );
				if ( var )
				{
					// make a temp copy of the string
					char *tmp = (char *)stackalloc( destLen + 1 );
					Q_strncpy( tmp, destination, destLen );

					// and substitute the value...
					const char *value = var->GetString();
					if ( cvarArgs.Count() > 2 )
					{
						for ( int i=1; i<cvarArgs.Count()-1; i+=2 )
						{
							if ( FStrEq( value, cvarArgs[i] ) )
							{
								value = cvarArgs[i+1];
								break;
							}
						}
					}
					Q_strncpy( destination, tmp, cvarStart - destination + 1 );
					Q_strncat( destination, value, destLen );
					Q_strncat( destination, cvarEnd+1, destLen );
				}
			}

			// we don't have to purge really; and if we do, we CAN'T delete elements 
		}
	}

	return destination;
}


//--------------------------------------------------------------------------------------------------------
static char *ProcessLabel(const char *input)
{
	static char returnBuffer[MAX_MENU_STRING];
	const char *wildcardToken = "*Survivor";
	char *inputWildcardPos = Q_strstr(input, wildcardToken);
	bool allowTransitioningSurvivors = true;
	if ( !inputWildcardPos )
	{
		wildcardToken = "*ConnectedSurvivor";
		inputWildcardPos = Q_strstr(input, wildcardToken);
		allowTransitioningSurvivors = false;
	}
	if( inputWildcardPos == NULL )
	{
		// Easy case, no wildcards to process
		PerformConVarSubstitution( input, returnBuffer, sizeof( returnBuffer ) );
		return returnBuffer;
	}

	// Need to replace Player wildcards with their name.
	const char *currentInputChar = input;
	char *currentReturnChar = returnBuffer;
	while( *currentInputChar != '\0' )
	{
		if( currentInputChar == inputWildcardPos )
		{
			// We are at the wildcard.  Stick in the player's name instead.
			currentInputChar += Q_strlen(wildcardToken);
			char playerNumberString[2] = "";
			Q_strncat(playerNumberString, currentInputChar, 2, 1);
			int playerNumber = atoi(playerNumberString);
			currentInputChar++;

			*currentReturnChar = '\0';
			Q_strncat(returnBuffer, GetNthSurvivorName(playerNumber, allowTransitioningSurvivors), MAX_MENU_STRING);
			currentReturnChar = returnBuffer + Q_strlen(returnBuffer);
			continue;
		}

		// Just copy the character
		*currentReturnChar = *currentInputChar;
		currentInputChar++;
		currentReturnChar++;
		continue;
	}

	*currentReturnChar = '\0';
	return returnBuffer;
}


//--------------------------------------------------------------------------------------------------------
static bool IsItemValid( KeyValues *item )
{
	KeyValues *ignoreVar = item->FindKey( "ignorevar", false );
	if ( ignoreVar )
	{
		const char *varName = ignoreVar->GetString( "cvar" );
		const ConVar *var = cvar->FindVar( varName );
		if ( var )
		{
			if ( FStrEq( var->GetString(), ignoreVar->GetString( "value" ) ) )
			{
				return false;
			}
		}
	}

	KeyValues *pMissionInfo = NULL;
	KeyValues *pChapterInfo = CTerrorGameRules::GetMissionCurrentMap( &pMissionInfo );
	
	const char *currentMission = pMissionInfo ? pMissionInfo->GetString( "Name", NULL ) : NULL;

	const char *ignoreMission = item->GetString( "ignoremission", NULL );
	if ( ignoreMission && currentMission && FStrEq( currentMission, ignoreMission ) )
	{
		return false;
	}

	if ( item->GetInt( "MissionStartOnly", 0 ) != 0 )
	{
		C_TerrorPlayerResource *pr = TerrorPlayerResource();
		if ( !pr ||
			( pChapterInfo && pChapterInfo->GetInt( "chapter" ) > 1 ) ||
			pr->HasAnySurvivorLeftSafeArea() )
		{
			return false;
		}
	}
	return true;
}


//--------------------------------------------------------------------------------------------------------
static void show_menu_f( const CCommand &args )
{
	if ( args.ArgC() < 2 )
	{
		return;
	}

	// do not show the menu if the player is dead or is an observer
	C_CSPlayer *player = C_CSPlayer::GetLocalCSPlayer();
	if ( !player )
		return;

	CHudMenu *pMenu = (CHudMenu *) GetHud().FindElement( "CHudMenu" );
	if ( !pMenu )
		return;

	if( s_clientMenuFileKV )
	{
		s_clientMenuFileKV->deleteThis();
		s_clientMenuFileKV = NULL;
	}

	KeyValues *menuKV = NULL;

	Q_strncpy( s_showMenuFileName, "scripts/ClientMenu.txt", sizeof( s_showMenuFileName ) );

	// Make sure we have a ClientMenu.txt
	s_clientMenuFileKV = new KeyValues( "ClientMenu" );
	if ( !s_clientMenuFileKV->LoadFromFile( filesystem, s_showMenuFileName ) )
	{
		return;
	}

	// Find our menu, honoring Alive/Dead/Team suffixes
	const char *teamSuffix = player->GetTeam()->Get_Name();
	const char *lifeSuffix = player->IsAlive() ? "Alive" : "Dead";
	const char *menuName = args[1];

	const char *fullMenuName = VarArgs( "%s,%s,%s", menuName, teamSuffix, lifeSuffix );
	menuKV = s_clientMenuFileKV->FindKey( fullMenuName, false );
	if ( !menuKV )
	{
		fullMenuName = VarArgs( "%s,%s", menuName, teamSuffix );
		menuKV = s_clientMenuFileKV->FindKey( fullMenuName, false );
	}
	if ( !menuKV )
	{
		fullMenuName = VarArgs( "%s,%s", menuName, lifeSuffix );
		menuKV = s_clientMenuFileKV->FindKey( fullMenuName, false );
	}
	if ( !menuKV )
	{
		fullMenuName = menuName;
		menuKV = s_clientMenuFileKV->FindKey( fullMenuName, false );
	}

	if ( menuKV )
	{
		//DevMsg( "Found ClientMenu::%s\n", fullMenuName );
		Q_strncpy( s_showMenuName, fullMenuName, sizeof( s_showMenuName ) );
	}
	else
	{
		if( s_clientMenuFileKV )
		{
			s_clientMenuFileKV->deleteThis();
			s_clientMenuFileKV = NULL;
			return;
		}
	}

	char buffer[MAX_MENU_STRING];// This buffer is the whole menu in one long string given to Menu.cpp

	// Buffer the title of the menu
	char substitutionBuffer[MAX_MENU_STRING];
	Q_snprintf( buffer, sizeof( buffer ), ">>%s\n\n", PerformConVarSubstitution( menuKV->GetString( "Title" ), substitutionBuffer, sizeof( substitutionBuffer ) ) );

	int bitmask = 0;
	const char *command = NULL; // points to the first command found, in case there is only one

	// Clear out stored commands
	for ( int i=0; i<10; ++i )
	{
		s_activeCommands[i][0] = '\0';
	}

	for ( int i=1; i<=10; ++i )
	{
		int index = i;
		if ( index > 9 )
			index = 0;

		KeyValues *item = menuKV->FindKey( VarArgs( "%d", index ), false );
		int x, y;
		if ( item )
		{
			bool validItem = IsItemValid( item );

			// Buffer three newlines before choice 0, one otherwise
			if ( !index )
			{
				Q_strncat( buffer, "\n\n", sizeof( buffer ), -1 );
			}
			Q_strncat( buffer, "\n", sizeof( buffer ), -1 );

			x = item->GetInt( "hotspotx", -1 );
			y = item->GetInt( "hotspoty", -1 );
			if ( x != -1 && y != -1 )
			{
				float scale = GetProportionalScale();
				x *= scale;
				y *= -scale;

				// Buffer the coords to draw the choice with [] tokens, if we want them
				Q_strncat( buffer, VarArgs("[%d,%d]", x, y), sizeof( buffer ), -1 );
			}

			if ( !validItem )
			{
				Q_strncat( buffer, "//", sizeof( buffer ) );
			}

			// Buffer the index of the choice, if we want it
			if( menuKV->GetInt("Labels", 1) == 1 )
				Q_strncat( buffer, VarArgs("%d. ", index), sizeof( buffer ), -1 );

			// Buffer the text label for the choice
			const char *labelString = item->GetString( "label" );
			if ( !validItem )
			{
				labelString = item->GetString( "invalidLabel", labelString );
			}
			Q_strncat( buffer, ProcessLabel(labelString), sizeof( buffer ), -1 );
			if ( validItem )
			{
				const char *command = ProcessLabel( item->GetString( "command" ) );
				V_strncpy( s_activeCommands[i-1], command, MAX_MENU_STRING );
			}

			// Buffer a newline if we are the last entry (won't get back to the top of the loop for that newline)
			if ( !index )
			{
				Q_strncat( buffer, "\n", sizeof( buffer ), -1 );
			}

			if ( !command && !bitmask )
			{
				// First command, so save it
				command = item->GetString( "command" );
			}
			else
			{
				command = NULL; // Found a second command - we're going to show the menu
			}

			// Store which numbers have commands on them
			bitmask |= ( 1 << (i-1) );
		}
	}

	if ( command )
	{
		// Only one command, so just send it directly
		engine->ClientCmd_Unrestricted( command );
	}
	else if ( bitmask )
	{
		// Multiple commands, so open the menu
		float duration = menuKV->GetFloat( "Duration", cl_menuduration.GetFloat() );

		const char *durationConvarName = menuKV->GetString("DurationConvar", "");
		if( Q_strcmp(durationConvarName, "") != 0 )
		{
			const ConVar *durationConvar = cvar->FindVar(durationConvarName);
			if(durationConvar)
				duration = durationConvar->GetFloat();
		}

		// Multiple commands, so open the menu
		ClientMenuOptions *options = new ClientMenuOptions;
		options->m_centerBackground = menuKV->GetBool("Center", false);
		pMenu->ShowMenu( buffer, bitmask, duration, options );
	}
}


//--------------------------------------------------------------------------------------------------------------
bool ClientMenuSelect( const CCommand &args )
{
	if ( args.ArgC() < 2 )
		return false;

	if( !s_showMenuName[0] || !s_showMenuFileName[0] )
	{
		return false;
	}

	int whichEntry = atoi( args[1] );

	if ( whichEntry )
	{
		if ( s_clientMenuFileKV == NULL )
		{
			s_showMenuName[0] = '\0';
			return false;
		}

		KeyValues *menuKV = s_clientMenuFileKV->FindKey( s_showMenuName, false );
		if ( !menuKV )
		{
			s_clientMenuFileKV->deleteThis();
			s_clientMenuFileKV = NULL;
			s_showMenuName[0] = '\0';
			return false;
		}

		--whichEntry;
		if ( whichEntry < 0 )
		{
			whichEntry = 9; // Artifact from weapon select keys powering the menu.  0 is choice ten.
		}

		const char *command = s_activeCommands[whichEntry];
		if ( command && *command )
		{
			engine->ClientCmd_Unrestricted( command );
		}
	}

	// reset menu
	s_showMenuName[0] = '\0';

	return true;
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( menuselect, "menuselect", FCVAR_CLIENTCMD_CAN_EXECUTE )
{
	if ( args.ArgC() < 2 )
		return;

	if ( !ClientMenuSelect( args ) )
	{
		// if we didn't have a menu open, maybe a plugin did.  send it on to the server.
		const char *cmd = VarArgs( "menuselect %s", args[ 1 ] );
		engine->ServerCmd( cmd );
	}
}


//--------------------------------------------------------------------------------------------------------
