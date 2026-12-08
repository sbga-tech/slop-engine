//========= Copyright � 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "vfoundgroupgames.h"
#include "engineinterface.h"

#include "fmtstr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace L4D360UI;

//=============================================================================
static void HandleJoinServerSession( FoundGameListItem::Info const &fi )
{
	if ( fi.mInfoType != FoundGameListItem::FGT_SERVER )
		return;

	IMatchServer *pIMatchServer = g_pMatchFramework->GetMatchSystem()->GetUserGroupsServerManager()
		->GetServerByOnlineId( fi.mFriendXUID );
	if ( !pIMatchServer )
		return;

	pIMatchServer->Join();
}

//=============================================================================
FoundGroupGames::FoundGroupGames( Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
, m_pJoinHandler( HandleJoinServerSession )
, m_groupGamesFilter( kGroupGamesFilter_None )
{
}

//=============================================================================
void FoundGroupGames::SetJoinHandler( void (*joinHandler)( FoundGameListItem::Info const& fi ) )
{
	m_pJoinHandler = joinHandler;
}

//=============================================================================
void FoundGroupGames::PaintBackground()
{
	char const *szGameMode = m_pDataSettings->GetString( "Game/mode" );

	wchar_t szDest[128];
	const wchar_t *pFormat = NULL;
	const char *pFormatNoMode = NULL;
	if ( szGameMode[0] )
	{
		pFormat = FormatGameModeString( szDest, sizeof( szDest ), "#L4D360UI_FoundGroupGames_Title_%s", szGameMode );
	}
	else
	{
		pFormatNoMode = "#L4D360UI_FoundGroupGames_Title";
	}

	BaseClass::DrawDialogBackground( pFormatNoMode, pFormat, "#L4D360UI_FoundGroupGames_Subtitle", NULL, NULL );
}

extern ConVar ui_foundgames_spinner_time;

void FoundGroupGames::OnEvent( KeyValues *pEvent )
{
	char const *szName = pEvent->GetName();

	if ( !Q_stricmp( "OnMatchServerMgrUpdate", szName ) )
	{
		char const *szUpdate = pEvent->GetString( "update", "" );
		if ( !Q_stricmp( "searchstarted", szUpdate ) )
		{
			m_flSearchStartedTime = Plat_FloatTime();
			m_flSearchEndTime = m_flSearchStartedTime + ui_foundgames_spinner_time.GetFloat();
			OnThink();
		}
		else if ( !Q_stricmp( "searchfinished", szUpdate ) )
		{
			m_flSearchStartedTime = 0.0f;
			UpdateGameDetails();
		}
		else if ( !Q_stricmp( "server", szUpdate ) )
		{
			// Friend's game details have been updated
			// Don't update every individual server, calls a full sort, etc
			// just wait for the searchfinished
			//UpdateGameDetails();
		}
	}
}

//=============================================================================
void FoundGroupGames::StartSearching( void )
{
	 g_pMatchFramework->GetMatchSystem()->GetUserGroupsServerManager()->EnableServersUpdate( true );
}

//=============================================================================
void FoundGroupGames::AddServersToList( void )
{
	IServerManager *mgr = g_pMatchFramework->GetMatchSystem()->GetUserGroupsServerManager();

	int numItems = mgr->GetNumServers();
	for( int i = 0; i < numItems; ++i )
	{
		IMatchServer *item = mgr->GetServerByIndex( i );
		KeyValues *pGameDetails = item->GetGameDetails();

		if ( !ShouldAddServerToList( pGameDetails ) )
			continue;

		FoundGameListItem::Info fi;

		fi.mInfoType = FoundGameListItem::FGT_SERVER;
		Q_strncpy( fi.Name, pGameDetails->GetString( "Server/name", "#L4D_Default_Hostname" ), sizeof( fi.Name ) );

		fi.mIsJoinable = item->IsJoinable();
		fi.mbInGame = true;

		fi.miPing = pGameDetails->GetInt( "Server/ping", 0 );
		fi.mPing = fi.GP_HIGH;
		if ( !Q_stricmp( "lan", pGameDetails->GetString( "System/network", "" ) ) )
			fi.mPing = fi.GP_SYSTEMLINK;

		fi.mpGameDetails = pGameDetails;

		fi.mFriendXUID = item->GetOnlineId();

		// Check if this is actually a non-joinable game
		if ( fi.IsDownloadable() )
		{
			fi.mIsJoinable = false;
		}
		else if ( fi.mbInGame )
		{
			char const *szHint = fi.GetNonJoinableShortHint();
			if ( !*szHint )
			{
				fi.mIsJoinable = true;
				fi.mpfnJoinGame = m_pJoinHandler;
			}
			else
			{
				fi.mIsJoinable = false;
			}
		}

		AddGameFromDetails( fi );
	}
}

bool FoundGroupGames::ShouldAddServerToList( KeyValues *pGameSettings )
{
	if ( m_groupGamesFilter == kGroupGamesFilter_Empty )
	{
		int numPlayers = pGameSettings->GetInt( "Members/numPlayers", 0 );
		if ( numPlayers != 0 )
		{
			return false;
		}
	}

	char const *szGameMode = m_pDataSettings->GetString( "Game/mode", "" );
	if ( !szGameMode || !*szGameMode )
		return true;

	char const *szServerGameMode = pGameSettings->GetString( "Game/mode", "" );
	return !Q_stricmp( szServerGameMode, szGameMode );
}

void FoundGroupGames::SortListItems()
{
	FoundGames::SortListItems();
}

//=============================================================================
bool FoundGroupGames::IsADuplicateServer( FoundGameListItem *item, FoundGameListItem::Info const &fi )
{
	// Only check server address
	FoundGameListItem::Info const &ii = item->GetFullInfo();
	if ( ii.mFriendXUID == fi.mFriendXUID &&
#if defined( _X360 )
		1
#else
		ii.mpGameDetails->GetUint64( "Player/xuidOnline" ) == fi.mpGameDetails->GetUint64( "Player/xuidOnline" ) // MERGETODO: l4d1rel CL#747810 has this check removed on PC, needs investigation
#endif
		 )
	{
		return true;
	}

	return false;
}
