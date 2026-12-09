// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hud.h"
#include "clientscoreboardterror.h"
#include "c_team.h"
#include "c_cs_playerresource.h"
#include "clientterrorplayer.h"
#include "backgroundpanel.h"

#include <keyvalues.h>

#include <vgui/ischeme.h>
#include <vgui/ilocalize.h>
#include <vgui/isurface.h>
#include <vgui/ivgui.h>
#include <vgui_controls/sectionedlistpanel.h>
#include "hud/healthpanel.h"
#include <vgui_controls/imagelist.h>
#include "iconpanel.h"

#include "voice_status.h"
#include "terror/terrorshared.h"
#include "clientterrorplayerresource.h"
#include "transitioningplayer.h"
#include "fmtstr.h"
#include "terrorclientmode.h"
#include "survivorbot/survivorbotclient.h"
#include "terrorgamerules.h"
#include "transitionstats.h"
#include "hud_vote.h"
#include "hud/statscrawl.h"

#include "matchmaking/imatchframework.h"
#include "matchmaking/left4dead/imatchext_l4d.h"
#include "matchmaking/mm_helpers.h"

#ifndef	NO_STEAM
#include	"CegClientWrapper.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


using namespace vgui;

Color GetColorForPlayer( int index );
extern void DrawBar( int x1, int y1, int x2, int y2, Color c, float percent );
extern bool IsInCommentaryMode( void );


//--------------------------------------------------------------------------------------------------------
CTerrorClientScoreBoardDialog::CTerrorClientScoreBoardDialog(IViewPort *pViewPort):CClientScoreBoardDialog(pViewPort)
{
	m_hostname[ 0 ] = 0;
	m_pVersusScoreboard = NULL;
	m_pScavengeScoreboard = NULL;

	for ( int i=0; i<NUM_SURVIVOR_CHARACTERS; ++i )
	{
		m_playerPanels[i] = new SurvivorStatsPanel( this, VarArgs( "Survivor%d", i+1 ), "Resource/UI/ScoreBoardSurvivor.res" );
	}

	for ( int i=0; i<MAX_ZOMBIE_PLAYERS; ++i )
	{
		m_playerPanels[FIRST_ZOMBIE_PLAYER_SLOT + i] = new InfectedStatsPanel( this, VarArgs( "Infected%d", i+1 ), "Resource/UI/ScoreBoardInfectedPlayer.res" );
	}

	LoadControlSettings("Resource/UI/ScoreBoard.res");

	ListenForGameEvent( "difficulty_changed" );
	ListenForGameEvent( "hostname_changed" );

	MakePopup();	// Pop-ups draw after normal windows.  Chat is a pop-up.  So, if we want the scoreboard to be above chat, it needs to be a pop-up.
	SetZPos( 100 );

	m_iSelectedItem = -1;
	m_iSplitScreenInputPlayer = -1;
}


//--------------------------------------------------------------------------------------------------------
CTerrorClientScoreBoardDialog::~CTerrorClientScoreBoardDialog()
{
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::Reset( void )
{
	CClientScoreBoardDialog::Reset();

	vgui::Panel *pInfectedBG = FindChildByName( "InfectedBackground" );
	if ( pInfectedBG )
	{
		pInfectedBG->SetVisible( CTerrorGameRules::HasPlayerControlledZombies() );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::Update( void )
{
	UpdateServerInfo();
	UpdateSurvivorList();
	UpdateInfectedList();
	UpdateSpectatorList();
	UpdateMaps();
	UpdateMedals();
	PositionScoreboard();
	MoveToFront();

	// update every second
	m_fNextUpdateTime = gpGlobals->curtime + 1.0f; 

	if ( m_pVersusScoreboard )
	{
		m_pVersusScoreboard->SetVisible( CTerrorGameRules::IsVersusMode() );
	}

	if ( m_pScavengeScoreboard )
	{
		m_pScavengeScoreboard->SetVisible( CTerrorGameRules::IsScavengeMode() );
	}

	CTransitionStatsPanel *stats = TransitionStatsPanel();
	if ( stats && stats->IsVisible() )
	{
		// Turn off score board during transition
		ShowPanel( false );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::ReloadScheme( void )
{
	LoadControlSettings("Resource/UI/ScoreBoard.res");

	m_pVersusScoreboard = dynamic_cast<CVersusModeEmbeddedScoreboard*>( FindChildByName( "VersusModeScoreboard" ) );
	m_pScavengeScoreboard = dynamic_cast< CScavengeModeEmbeddedScoreboard* >( FindChildByName( "ScavengeModeScoreboard" ) );

	for ( int i=0; i<NUM_SCOREBOARD_PLAYER_SLOTS; ++i )
	{
		m_playerPanels[i]->InvalidateLayout();
	}

	// We'll post the message ourselves instead of using SetControlString()
	// so we don't try to translate the hostname.
	Panel *control = FindChildByName( "ServerName" );
	if ( control )
	{
		PostMessage( control, new KeyValues( "SetText", "text", m_hostname ) );
		control->MoveToFront();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::ApplySettings( KeyValues *resourceData )
{
	BaseClass::ApplySettings( resourceData );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	CEG_PROTECT_VIRTUAL( CTerrorClientScoreBoardDialog_ApplySchemeSettings );

	CClientScoreBoardDialog::ApplySchemeSettings( pScheme );

	m_bgColor = GetSchemeColor("SectionedListPanel.BgColor", GetBgColor(), pScheme);
	m_borderColor = pScheme->GetColor( "FgColor", Color( 0, 0, 0, 0 ) );

	SetBgColor( Color(0, 0, 0, 0) );
	SetBorder( pScheme->GetBorder( "BaseBorder" ) );

	// Don't use the base scoreboard's default player list
	m_pPlayerList->SetVisible( false );
	m_pVersusScoreboard = dynamic_cast<CVersusModeEmbeddedScoreboard*>( FindChildByName( "VersusModeScoreboard" ) );
	m_pScavengeScoreboard = dynamic_cast< CScavengeModeEmbeddedScoreboard* >( FindChildByName( "ScavengeModeScoreboard" ) );

	if( m_pVersusScoreboard )
		m_pVersusScoreboard->SetSplitScreenPlayer( m_iSplitScreenInputPlayer );

	Update();
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::ShowPanel( bool bShow )
{
	if ( !g_PR && bShow )
		return;

	CEG_PROTECT_VIRTUAL( CTerrorClientScoreBoardDialog_ShowPanel );

#if !defined(NO_STEAM) && defined(USE_CEG)
	Steamworks_TestSecret(); 
	Steamworks_SelfCheck(); 
#endif
	// Catch the case where we call ShowPanel before ApplySchemeSettings, eg when
	// going from windowed <-> fullscreen
	if ( m_pImageList == NULL )
	{
		InvalidateLayout( true, true );
	}

	// Don't show in commentary mode
	if ( IsInCommentaryMode() )
	{
		bShow = false;
	}

	// Don't show when we're rolling the company credits
	if ( g_pStatsCrawlPanel && g_pStatsCrawlPanel->IsRollingCredits() )
	{
		bShow = false;
	}

	CTransitionStatsPanel *stats = TransitionStatsPanel();
	if ( stats && stats->IsVisible() )
	{
		// Don't open score board during transition
		bShow = false;
	}

	if ( IsX360() )
	{
		Panel *vote = GetClientMode()->GetViewport()->FindChildByName( "CHudVote" );
		if ( vote && vote->IsVisible() )
		{
			bShow = false;
		}
	}

	SetKeyBoardInputEnabled( false );
	SetMouseInputEnabled( false );

	if ( bShow )
	{
		if ( engine->IsSplitScreenActive() )
		{
			m_iSplitScreenInputPlayer = GET_ACTIVE_SPLITSCREEN_SLOT();

			if ( m_pVersusScoreboard )
			{
				m_pVersusScoreboard->SetSplitScreenPlayer( m_iSplitScreenInputPlayer );
			}
		}
		else
		{
			m_iSplitScreenInputPlayer = -1;
		}

		if ( m_pVersusScoreboard && CTerrorGameRules::IsVersusMode() )
		{
			m_pVersusScoreboard->Update();
		}

		if ( m_pScavengeScoreboard && CTerrorGameRules::IsScavengeMode() )
		{
			m_pScavengeScoreboard->Init();
		}

		// make sure our data is up to date
		UpdateSurvivorList();
		UpdateInfectedList();

		// deactivate previous selection
		if ( m_iSelectedItem >= 0 && m_iSelectedItem < NUM_SCOREBOARD_PLAYER_SLOTS )
			m_playerPanels[m_iSelectedItem]->SetSelected( false );

		// player index of the player that invoked the scoreboard
		int iLocalPlayerIndex = 0;

		C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer( m_iSplitScreenInputPlayer );
		if ( pPlayer )
		{
			iLocalPlayerIndex = pPlayer->entindex();
		}

		m_iSelectedItem = 0;	// incase we don't find ourselves in the list

		int i;
		for ( i=0;i<NUM_SCOREBOARD_PLAYER_SLOTS;i++ )
		{
			if ( m_playerPanels[i]->IsVisible() == false )
				continue;

			int iPlayerIndex = m_playerPanels[i]->GetPlayerIndex();

			if ( iPlayerIndex == iLocalPlayerIndex )
			{
				m_playerPanels[i]->SetSelected( true );
				m_iSelectedItem = i;
				break;
			}
			else
			{
				// see if they're representing a human
				C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( UTIL_PlayerByIndex( iPlayerIndex ) );
				if ( pBot && !pBot->IsDormant() && pBot->HasAHumanSpectator() && pBot->GetHumanSpectatorEntIndex() == iLocalPlayerIndex )
				{
					m_playerPanels[i]->SetSelected( true );
					m_iSelectedItem = i;
					break;
				}
			}
		}

#if defined ( _X360 )
		// Enable / Disable controls based on the selection
		UpdateControlLabels();
#endif

	}

	BaseClass::ShowPanel( bShow );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::FireGameEvent( IGameEvent *gameEvent )
{
	if ( FStrEq( gameEvent->GetName(), "difficulty_changed" ) )
	{
		UpdateMaps();
		return;
	}

	// TERROR: support hostname_changed also.
	// We don't add a listener for it in the base CClientScoreBoardDialog, though,
	// since not all mods define it.
	else if ( Q_strcmp(gameEvent->GetName(), "server_spawn") == 0 || Q_strcmp(gameEvent->GetName(), "hostname_changed") == 0 )
	{
		const char *hostname = gameEvent->GetString( "hostname" );
		V_strncpy( m_hostname, hostname, sizeof( m_hostname ) );
		BaseClass::FireGameEvent( gameEvent );
		return;
	}

	BaseClass::FireGameEvent( gameEvent );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::UpdateServerInfo( void )
{
	Panel *control = FindChildByName( "ServerName" );
	if ( control )
	{
		PostMessage( control, new KeyValues( "SetText", "text", m_hostname ) );
		control->MoveToFront();
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorClientScoreBoardDialog::ShouldShowAsSpectator( int iPlayerIndex )
{
	if ( !g_PR )
		return false;

	// see if player is connected
	if ( g_PR->IsConnected( iPlayerIndex ) ) 
	{
		// either spectating or unassigned team should show in spectator list
		int iTeam = g_PR->GetTeam( iPlayerIndex );
		if ( TEAM_SPECTATOR == iTeam || TEAM_UNASSIGNED == iTeam )
			return true;
	}
	return false;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::UpdateSpectatorList( void )
{
	char szSpectatorList[512];
	int nSpectators = 0;

	szSpectatorList[0] = 0;

	for( int playerIndex = 1 ; playerIndex <= gpGlobals->maxClients; playerIndex++ )
	{
		if ( ShouldShowAsSpectator( playerIndex ) )
		{
			if ( nSpectators > 0 )
			{
				Q_strncat( szSpectatorList, ", ", ARRAYSIZE( szSpectatorList ) );
			}

			Q_strncat( szSpectatorList, g_PR->GetPlayerName( playerIndex ), ARRAYSIZE( szSpectatorList ) );
			nSpectators++;
		}
	}

	wchar_t wzSpectators[512];

	wzSpectators[0] = 0;
	if ( nSpectators > 0 )
	{
		if ( nSpectators == 1 )
		{
			wchar_t wzSpectatorList[1024];
			g_pVGuiLocalize->ConvertANSIToUnicode( szSpectatorList, wzSpectatorList, sizeof( wzSpectatorList ) );
			g_pVGuiLocalize->ConstructString( wzSpectators, sizeof(wzSpectators), g_pVGuiLocalize->Find( "#L4D_Scoreboard_Spectator" ), 
				1, wzSpectatorList );
		}
		else
		{
			wchar_t wzSpectatorCount[16];
			wchar_t wzSpectatorList[1024];
			_snwprintf( wzSpectatorCount, ARRAYSIZE( wzSpectatorCount ), L"%i", nSpectators );
			g_pVGuiLocalize->ConvertANSIToUnicode( szSpectatorList, wzSpectatorList, sizeof( wzSpectatorList ) );
			g_pVGuiLocalize->ConstructString( wzSpectators, sizeof(wzSpectators), g_pVGuiLocalize->Find( "#L4D_Scoreboard_Spectators" ), 
				2, wzSpectatorCount, wzSpectatorList );
		}
	}
	SetDialogVariable( "spectators", wzSpectators );
}


//--------------------------------------------------------------------------------------------------------
/**
* fill in KeyValues information for a transitioning player
*/
void CreateTransitioningPlayerScoreInfo( int playerIndex, C_TransitioningPlayer *player, KeyValues *kv )
{
	kv->SetInt( "playerIndex", playerIndex );
	kv->SetInt( "team", player->GetTeamNumber() );

	// Clean up the player name
	const char *oldName = player->GetPlayerName();
	int bufsize = strlen(oldName) * 2 + 1;
	char *newName = (char *)stackalloc( bufsize );
	UTIL_MakeSafeName( oldName, newName, bufsize );

	kv->SetInt("deaths", player->GetDeaths());
	kv->SetInt("score", player->GetScore());
	kv->SetInt( "transitioning", 1 );

	if ( player->GetTeamNumber() == TEAM_SURVIVOR )
	{
		kv->SetString("name", newName);
		kv->SetInt( "ping", 0 );
	}
	else
	{
		kv->SetString( "name", newName );
		kv->SetString( "customstatus", "#L4D_Scoreboard_s_Loading" );

		kv->SetInt( "ping", 0 );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::PaintBorder( void )
{
}


//--------------------------------------------------------------------------------------------------------
static int SurvivorCompare( const CTerrorClientScoreBoardDialog::PlayerData *kv1, const CTerrorClientScoreBoardDialog::PlayerData *kv2 )
{
	// Humans sort over bots
	bool bot1 = (*kv1)->GetInt("ping") <= 0;
	bool bot2 = (*kv2)->GetInt("ping") <= 0;
	if ( bot1 != bot2 )
		return bot1;

	// Transitioning players always sort below non-transitioning ones
	int t1 = (*kv1)->GetInt("transitioning");
	int t2 = (*kv2)->GetInt("transitioning");
	if ( t1 != t2 )
		return ( t1 < t2) ;

	// Ties go to lower playerIndex for deterministic sorting
	int v1 = (*kv1)->GetInt("playerIndex");
	int v2 = (*kv2)->GetInt("playerIndex");

	return v1 < v2;
}


//--------------------------------------------------------------------------------------------------------
static int ZombieCompare( const CTerrorClientScoreBoardDialog::PlayerData *kv1, const CTerrorClientScoreBoardDialog::PlayerData *kv2 )
{
	// Humans sort over bots
	bool bot1 = (*kv1)->GetInt("ping") <= 0;
	bool bot2 = (*kv2)->GetInt("ping") <= 0;
	if ( bot1 != bot2 )
		return bot1;

	// Sort human and bot sections by score
	int v1 = (*kv1)->GetInt("score");
	int v2 = (*kv2)->GetInt("score");
	if (v1 > v2)
		return 1;
	else if (v1 < v2)
		return 0;

	// Transitioning players always sort below non-transitioning ones
	int t1 = (*kv1)->GetInt("transitioning");
	int t2 = (*kv2)->GetInt("transitioning");
	if ( t1 != t2 )
		return ( t1 < t2) ;

	// Ties go to lower playerIndex for deterministic sorting
	v1 = (*kv1)->GetInt("playerIndex");
	v2 = (*kv2)->GetInt("playerIndex");

	return v1 < v2;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::UpdateSurvivorList( void )
{
	int i;
	for ( i=0; i<m_survivors.Count(); ++i )
	{
		m_survivors[i]->deleteThis();
	}
	m_survivors.RemoveAll();

	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( !playerResource )
		return;

	for ( i=0; i<NUM_SURVIVOR_CHARACTERS; i++ )
	{
		CTerrorPlayer *pPlayer = CTerrorPlayer::GetPlayerByCharacter( SurvivorCharacterType(i) );
		if ( !pPlayer )
			continue;

		int playerIndex = pPlayer->entindex();

		if ( !playerResource->IsConnected( playerIndex ) )
			continue;

		KeyValues *pKeyValues = new KeyValues( "data" );
		pKeyValues->SetInt( "playerIndex", playerIndex );
		pKeyValues->SetInt( "health", playerResource->GetHealth( playerIndex ) );
		pKeyValues->SetInt( "healthbuffer", pPlayer->GetHealthBuffer() );
		pKeyValues->SetInt( "maxhealth", playerResource->GetMaxHealth( playerIndex ) );
		pKeyValues->SetInt( "isGoingToDie", pPlayer->IsGoingToDie() );
		pKeyValues->SetInt( "isIncapacitated", pPlayer->IsIncapacitated() );
		pKeyValues->SetInt( "isAlive", pPlayer->IsAlive() );
		pKeyValues->SetInt( "character", SurvivorCharacterType(i) );
		pKeyValues->SetInt( "isIT", pPlayer->IsIT() );
		pKeyValues->SetInt( "firstAidSlot", playerResource->GetFirstAidSlot( playerIndex ) );
		pKeyValues->SetInt( "pillsSlot", playerResource->GetPillsSlot( playerIndex ) );
		pKeyValues->SetInt( "grenadeSlot", playerResource->GetGrenade( playerIndex ) );
		pKeyValues->SetInt( "transitioning", 0 );
		pKeyValues->SetInt( "isScoreboard", 1 );

		const char *pszName = playerResource->GetPlayerName( playerIndex );
		if ( pPlayer->IsBot() )
		{
			C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pPlayer );	

			if ( pBot && !pBot->HasAHumanSpectator() )
			{
				pszName = SurvivorCharacterLocalizedDisplayName( SurvivorCharacterType(i) );
			}
		}
		pKeyValues->SetString( "name", pszName );

		pKeyValues->SetInt( "ping", g_PR->GetPing( playerIndex ) );

		m_survivors.AddToTail( pKeyValues );
	}

	// TERROR: now add some transitioning players...
	for ( i=0; i<g_TransitioningPlayers.Count(); ++i )
	{
		C_TransitioningPlayer *player = g_TransitioningPlayers[i];
		Assert( player );
		if ( !player || player->IsDormant() || player->GetTeamNumber() != TEAM_SURVIVOR )
			continue;

		KeyValues *pKeyValues = new KeyValues( "data" );
		int playerIndex = player->entindex();
		CreateTransitioningPlayerScoreInfo( playerIndex, player, pKeyValues );

		pKeyValues->SetInt( "isScoreboard", 1 );
		pKeyValues->SetInt( "health", player->GetHealth() );
		pKeyValues->SetInt( "healthbuffer", player->GetHealthBuffer() );
		pKeyValues->SetInt( "maxhealth", 100 );
		pKeyValues->SetInt( "isGoingToDie", player->IsGoingToDie() );
		pKeyValues->SetInt( "isIncapacitated", player->IsIncapacitated() );
		pKeyValues->SetInt( "isAlive", player->IsAlive() );
		pKeyValues->SetInt( "character", player->GetCharacter() );
		pKeyValues->SetInt( "isIT", 0 );
		pKeyValues->SetString( "upgrades", "" );

		m_survivors.AddToTail( pKeyValues );
	}

	for ( int i=0; i<NUM_SURVIVOR_CHARACTERS; ++i )
	{
		bool bFound = false;

		for ( int j=0;j<m_survivors.Count(); j++ )
		{
			// The first matching character we find, put that in the correct slot
			if ( i == m_survivors[j]->GetInt( "character" ) )
			{
				m_playerPanels[i]->Update( m_survivors[j] );
				bFound = true;
				break;
			}
		}

		m_playerPanels[i]->SetVisible( bFound );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::UpdateInfectedList( void )
{
	int i;
	for ( i=0; i<m_zombies.Count(); ++i )
	{
		m_zombies[i]->deleteThis();
	}
	m_zombies.RemoveAll();

	// NOTE: Robin is to blame when this crashes! Find him and burn him! (Update: Brian has no faith)
	if ( !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		for ( int i=0; i<MAX_ZOMBIE_PLAYERS; ++i )
		{
			m_playerPanels[FIRST_ZOMBIE_PLAYER_SLOT+i]->SetVisible( false );
		}
		return;
	}

	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( !playerResource )
		return;

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer( m_iSplitScreenInputPlayer );
	bool showFullInfo = !localPlayer || localPlayer->GetTeamNumber() != TEAM_SURVIVOR;

	for ( int playerIndex = 1; playerIndex <= gpGlobals->maxClients; ++playerIndex )
	{
		if ( !g_PR->IsConnected( playerIndex ) )
			continue;

		if ( g_PR->GetTeam( playerIndex ) != TEAM_ZOMBIE )
			continue;

		if ( g_PR->IsFakePlayer( playerIndex ) )
			continue;

		KeyValues *pKeyValues = new KeyValues( "data" );
		pKeyValues->SetInt( "playerIndex", playerIndex );
		pKeyValues->SetString( "name", g_PR->GetPlayerName( playerIndex ) );
		pKeyValues->SetInt( "score", g_PR->GetPlayerScore( playerIndex ) );
		pKeyValues->SetInt( "deaths", g_PR->GetDeaths( playerIndex ) );
		pKeyValues->SetInt( "ping", g_PR->GetPing( playerIndex ) );
		pKeyValues->SetInt( "transitioning", 0 );

		if ( showFullInfo )
		{
			if ( !g_PR->IsAlive( playerIndex ) )
			{
				pKeyValues->SetString( "status", "#L4D_Scoreboard_Dead" );
			}
			else if ( playerResource->IsGhost( playerIndex ) )
			{
				pKeyValues->SetString( "status", "#L4D_Scoreboard_Spawning" );
			}
			else if ( playerResource->GetZombieClass( playerIndex ) != -1 )
			{
				const char *pszClassName = " ";
				switch( playerResource->GetZombieClass( playerIndex ) )
				{
				case ZOMBIE_BOOMER:
					pszClassName = "#L4D_spawn_select_mode_class_BOOMER";
					 break;
				case ZOMBIE_SMOKER:
					pszClassName = "#L4D_spawn_select_mode_class_SMOKER";
					 break;
				case ZOMBIE_HUNTER:
					pszClassName = "#L4D_spawn_select_mode_class_HUNTER";
					break;
				case ZOMBIE_CHARGER:
					pszClassName = "#L4D_spawn_select_mode_class_CHARGER";
					break;
				case ZOMBIE_SPITTER:
					pszClassName = "#L4D_spawn_select_mode_class_SPITTER";
					break;
				case ZOMBIE_JOCKEY:
					pszClassName = "#L4D_spawn_select_mode_class_JOCKEY";
					break;
				case ZOMBIE_TANK:
					pszClassName = "#L4D_Zombie_UI_Tank";
					break;
				default:
					pszClassName = " ";
					break;
				}

				pKeyValues->SetString( "status", pszClassName );
			}
		}

		pKeyValues->SetInt( "showAsAlive", showFullInfo && playerResource->IsAlive( playerIndex ) && !playerResource->IsGhost( playerIndex ) );
		pKeyValues->SetInt( "isBot", playerResource->IsFakePlayer( playerIndex ) );

		m_zombies.AddToTail( pKeyValues );
	}

	// TERROR: now add some transitioning players...
	for ( int i=0; i<g_TransitioningPlayers.Count(); ++i )
	{
		C_TransitioningPlayer *player = g_TransitioningPlayers[i];
		Assert( player );
		if ( !player || player->IsDormant() || player->GetTeamNumber() != TEAM_ZOMBIE )
			continue;

		KeyValues *pKeyValues = new KeyValues( "data" );
		int playerIndex = player->entindex();
		CreateTransitioningPlayerScoreInfo( playerIndex, player, pKeyValues );

		m_zombies.AddToTail( pKeyValues );
	}

	m_zombies.Sort( ZombieCompare );

	for ( int i=0; i<m_zombies.Count() && i<MAX_ZOMBIE_PLAYERS; ++i )
	{
		m_playerPanels[FIRST_ZOMBIE_PLAYER_SLOT+i]->Update( m_zombies[i] );
		m_playerPanels[FIRST_ZOMBIE_PLAYER_SLOT+i]->SetVisible( true );
	}

	for ( int i=m_zombies.Count(); i<MAX_ZOMBIE_PLAYERS; ++i )
	{
		m_playerPanels[FIRST_ZOMBIE_PLAYER_SLOT+i]->SetVisible( false );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::UpdateMaps( void )
{
	C_TerrorPlayerResource *pr = TerrorPlayerResource();
	if ( !pr )
		return;

	bool bVersusMode = CTerrorGameRules::IsVersusMode();
	bool bSurvivalMode = CTerrorGameRules::IsSurvivalMode();
	bool bScavengeMode = CTerrorGameRules::IsScavengeMode();
	bool bRealismMode = CTerrorGameRules::IsRealismMode();

	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

	if ( !pGameSettings )
		return;

	KeyValues *pGameSettingsCopy = pGameSettings->MakeCopy();
	KeyValues::AutoDelete autodelete_pGameSettingsCopy( pGameSettingsCopy );

	KeyValues *pMissionInfo = NULL;
	KeyValues *pChapterInfo = g_pMatchExtL4D->GetMapInfo( pGameSettings, &pMissionInfo );

	const char *pszMissionTitle = pMissionInfo ? pMissionInfo->GetString( "DisplayTitle" ) : "";

	const char *pszDifficulty;

	if ( bVersusMode )
	{
		pszDifficulty = "#L4D_Versus";
	}
	else if ( bSurvivalMode )
	{
		pszDifficulty = "#L4D_Survival";
	}
	else if ( bScavengeMode )
	{
		pszDifficulty = "#L4D_Scavenge";
	}
	else
	{
		pszDifficulty = GetDifficultyDisplayString( GetDifficulty() );
	}

	wchar_t wzMissionBuf[64];
	wchar_t *wcMission = g_pVGuiLocalize->Find( pszMissionTitle );
	if ( !wcMission )
	{
		g_pVGuiLocalize->ConvertANSIToUnicode( pszMissionTitle, wzMissionBuf, sizeof( wzMissionBuf ) );
		wcMission = wzMissionBuf;
	}
	wchar_t *wcDifficulty = g_pVGuiLocalize->Find( pszDifficulty );
	wchar_t *wcRealism = bRealismMode ? g_pVGuiLocalize->Find( "#L4D_Realism" ) : NULL;

	wchar_t buf[100];
	_snwprintf( buf, sizeof( buf )/ sizeof( wchar_t ), 
#ifdef _WIN32
			   L"%s, %s %s",
#else
			   L"%S, %S %S",
#endif
		wcMission ? wcMission : L"",
		wcRealism ? wcRealism : L"",
		wcDifficulty ? wcDifficulty : L"" );

	SetControlString( "MissionTitle", buf );

	// Zoid:  Disable MissionObjective control, we never actually used it
	SetControlVisible( "MissionObjective", false );
	//SetControlString( "MissionObjective", pMissionInfo ? pMissionInfo->GetString( "Description" ) : "" );

	int numMaps = 0;
	if ( bSurvivalMode || bScavengeMode || bVersusMode )
	{
		numMaps = 1;
		SetControlVisible( "MissionObjective", false );
	}
	else
	{
		SetControlVisible( "MissionObjective", !bVersusMode );
		
		if ( pChapterInfo )
		{
			numMaps = pChapterInfo->GetInt( "chapter" );
			for ( ; ; ) {
				pGameSettingsCopy->SetInt( "Game/chapter", numMaps + 1 );
				if ( g_pMatchExtL4D->GetMapInfo( pGameSettingsCopy ) )
					++ numMaps;
				else
					break;
			}
		}
	}

	SetControlVisible( "ImgLevelLargeImage", false );
	SetControlVisible( "ImgLevelLargeImageFrame", false );

	if ( numMaps < 2 )
	{
		SetControlVisible( "CurrentMap", false );
		SetControlVisible( "CurrentMapArrow", false );
		SetControlVisible( "OpponentMap", false );
		SetControlVisible( "RescueMap", false );
		SetControlVisible( "RescueMapArrow", false );
		SetControlVisible( "Map1", false );
		SetControlVisible( "Map2", false );
		SetControlVisible( "Map3", false );
		SetControlVisible( "Map4", false );
		SetControlVisible( "Map5", false );

		// Single map game modes case
		if ( pChapterInfo && !bVersusMode && !bScavengeMode )
		{
			vgui::ImagePanel *mapPanel = dynamic_cast<vgui::ImagePanel *>( FindChildByName( "ImgLevelLargeImage" ) );
			if ( mapPanel )
			{
				mapPanel->SetVisible( true );
				const char *mapImage = VarArgs( "../vgui/%s", pChapterInfo->GetString( "Image" ) );
				mapPanel->SetShouldScaleImage( true );
				mapPanel->SetImage( mapImage );

				Color drawColor = Color( 255, 255, 255, 255 );
				int wide, tall;
				int imageID = vgui::scheme()->GetImageID( mapImage, true );
				surface()->DrawGetTextureSize( imageID, wide, tall );
				if ( wide == 32 && tall == 32 )	// HACK to not show the error texture
				{
					drawColor = Color( 0, 0, 0, 0 );
				}
				else
				{
					SetControlVisible( "ImgLevelLargeImage", true );
					SetControlVisible( "ImgLevelLargeImageFrame", true );
				}

				mapPanel->SetDrawColor( drawColor );
			}
		}

		return;
	}

	int currentMapNum = pChapterInfo ? pChapterInfo->GetInt( "chapter" ) : 1;

	SetControlVisible( "CurrentMap", pChapterInfo && currentMapNum < numMaps );
	SetControlVisible( "CurrentMapArrow", pChapterInfo && currentMapNum < numMaps );

	// If we have more than five maps we may need an offset
	bool bRescueMapVisible = true;
	int mapOffset = 0;
	if ( numMaps > 5 )
	{
		if ( currentMapNum <= numMaps - 5 )
		{
			mapOffset = currentMapNum - 1;
			bRescueMapVisible = false;
		}
		else
		{
			mapOffset = numMaps - 5;
		}
	}

	if ( bVersusMode || bSurvivalMode || bScavengeMode )
	{
		SetControlVisible( "OpponentMap", false );
		SetControlVisible( "RescueMap", false );
	}
	else
	{
		SetControlVisible( "OpponentMap", false );
		SetControlVisible( "RescueMap", numMaps > 1 && bRescueMapVisible );
		SetControlVisible( "RescueMapArrow", numMaps > 1 && bRescueMapVisible );
	}


	for ( int i = 1; i <= 5; ++i )
	{
		vgui::ImagePanel *mapPanel = dynamic_cast<vgui::ImagePanel *>( FindChildByName( VarArgs( "Map%d", i ) ) );
		if ( mapPanel )
		{
			pGameSettingsCopy->SetInt( "Game/chapter", i + mapOffset );
			KeyValues *pIdxChapterInfo = g_pMatchExtL4D->GetMapInfo( pGameSettingsCopy );
			if ( !pIdxChapterInfo )
			{
				mapPanel->SetVisible( false );
				continue;
			}

			mapPanel->SetVisible( true );
			const char *mapImage = VarArgs( "../vgui/%s", pIdxChapterInfo->GetString( "Image" ) );
			mapPanel->SetShouldScaleImage( true );
			mapPanel->SetImage( mapImage );

			int mapX, mapY, mapW, mapH;
			mapPanel->GetBounds( mapX, mapY, mapW, mapH );

			int mapMidX = mapX + mapW * 0.5;

			Color drawColor = Color( 255, 255, 255, 255 );
			if ( i + mapOffset == currentMapNum )
			{
				vgui::Panel *currentMapLabel = FindChildByName( "CurrentMap" );
				if ( currentMapLabel )
				{
					int x, y, w, h;
					currentMapLabel->GetBounds( x, y, w, h );
					currentMapLabel->SetPos( mapMidX - w * 0.5, y );
				}

				currentMapLabel = FindChildByName( "CurrentMapArrow" );
				if ( currentMapLabel )
				{
					int x, y, w, h;
					currentMapLabel->GetBounds( x, y, w, h );
					currentMapLabel->SetPos( mapMidX - w * 0.5, y );
				}
			}
			else
			{
				//drawColor = Color( 128, 128, 128, 255 );
			}

			if ( i + mapOffset == numMaps )
			{
				vgui::Panel *rescueMapLabel = FindChildByName( "RescueMap" );
				if ( rescueMapLabel )
				{
					int x, y, w, h;
					rescueMapLabel->GetBounds( x, y, w, h );
					rescueMapLabel->SetPos( mapMidX - w * 0.5, y );
				}

				rescueMapLabel = FindChildByName( "RescueMapArrow" );
				if ( rescueMapLabel )
				{
					int x, y, w, h;						
					rescueMapLabel->GetBounds( x, y, w, h );
					rescueMapLabel->SetPos( mapMidX - w * 0.5, y );
				}
			}

			int wide, tall;
			int imageID = vgui::scheme()->GetImageID( mapImage, true );
			surface()->DrawGetTextureSize( imageID, wide, tall );
			if ( wide == 32 && tall == 32 )	// HACK to not show the error texture
			{
				drawColor = Color( 0, 0, 0, 0 );
			}

			mapPanel->SetDrawColor( drawColor );
		}
	}
}

//=============================================================================
char *GetTimeString( int iTimeInSeconds )
{
	static char szTime[20];

	int iMinutes = iTimeInSeconds / 60;
	int iSeconds = iTimeInSeconds % 60;

	Q_snprintf( szTime, sizeof(szTime), "%01d:%02d", iMinutes, iSeconds );

	return szTime;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorClientScoreBoardDialog::UpdateMedals( void )
{
	if ( !TerrorGameRules() )
		return;

	bool bSurvivalMode = CTerrorGameRules::IsSurvivalMode();

	SetControlVisible( "ImgGoldMedal", bSurvivalMode );
	SetControlVisible( "ImgSilverMedal", bSurvivalMode );
	SetControlVisible( "ImgBronzeMedal", bSurvivalMode );

	SetControlVisible( "LblBronzeMedalTime", bSurvivalMode );
	SetControlVisible( "LblSilverMedalTime", bSurvivalMode );
	SetControlVisible( "LblGoldMedalTime", bSurvivalMode );

	if ( bSurvivalMode )
	{
		SetControlString( "LblBronzeMedalTime", GetTimeString( SURVIVAL_MEDAL_TIME_BRONZE ) );
		SetControlString( "LblSilverMedalTime", GetTimeString( SURVIVAL_MEDAL_TIME_SILVER ) );
		SetControlString( "LblGoldMedalTime", GetTimeString( SURVIVAL_MEDAL_TIME_GOLD ) );
	}
}

//--------------------------------------------------------------------------------------------------------
#if defined ( _X360 )

void CTerrorClientScoreBoardDialog::MoveSelection( bool bMoveDown )
{
	// unselect the current
	if ( m_iSelectedItem >= 0 && m_iSelectedItem < NUM_SCOREBOARD_PLAYER_SLOTS )
	{
		m_playerPanels[m_iSelectedItem]->SetSelected( false );
	}

	int iNewSelection = m_iSelectedItem;

	do 
	{
		iNewSelection = iNewSelection + ( ( bMoveDown ) ? 1 : -1 );

		if ( iNewSelection < 0 )
		{
			iNewSelection = NUM_SCOREBOARD_PLAYER_SLOTS - 1;
		}
		else if ( iNewSelection >= NUM_SCOREBOARD_PLAYER_SLOTS )
		{
			iNewSelection = 0;
		}

		Assert( iNewSelection >= 0 && iNewSelection < NUM_SCOREBOARD_PLAYER_SLOTS );

	} while ( m_playerPanels[iNewSelection]->IsVisible() == false && iNewSelection != m_iSelectedItem );

	if ( iNewSelection != m_iSelectedItem )
		m_iSelectedItem = iNewSelection;

	// select the new one
	if ( m_iSelectedItem >= 0 && m_iSelectedItem < NUM_SCOREBOARD_PLAYER_SLOTS )
	{
		m_playerPanels[m_iSelectedItem]->SetSelected( true );
	}

	// Enable / Disable controls based on the selection
	UpdateControlLabels();

	vgui::surface()->PlaySound( "UI/buttonrollover.wav" );
}

void CTerrorClientScoreBoardDialog::UpdateControlLabels( void )
{
	if ( XBX_GetPrimaryUserIsGuest() || IsPressDemoMode() )
	{
		SetControlEnabled( "GamerCardLabel", false );
		SetControlEnabled( "VoteKickLabel", false );
	}
	else
	{
		// Enable / Disable controls based on the selection
		int iLocalPlayer = 0;

		C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer( m_iSplitScreenInputPlayer );
		if ( pPlayer )
		{
			iLocalPlayer = pPlayer->entindex();
		}

		int iSelectedPlayer = GetSelectedPlayerIndex();

		bool bIsLiveGame = false;
		if ( IMatchSession *pIMatchSession = g_pMatchFramework->GetMatchSession() )
		{
			if ( KeyValues *pSettings = pIMatchSession->GetSessionSettings() )
			{
				bIsLiveGame = !Q_stricmp( pSettings->GetString( "System/network", "" ), "LIVE" );
			}
		}

		SetControlVisible( "GamerCardButton", bIsLiveGame );
		SetControlVisible( "GamerCardLabel", bIsLiveGame );
		SetControlEnabled( "GamerCardLabel", CanViewGamerCard( iSelectedPlayer, iLocalPlayer ) );
		SetControlEnabled( "VoteKickLabel", CanKickPlayer( iSelectedPlayer, iLocalPlayer ) );
	}
}

bool CTerrorClientScoreBoardDialog::CanViewGamerCard( int iSelectedPlayer, int iLocalPlayer )
{
	if ( IsPressDemoMode() )
		return false;

	if ( iSelectedPlayer <= 0 )
		return false;

	// am I a guest?
	if ( XBX_GetPrimaryUserIsGuest() )
	{
		// guests aren't allowed to view gamercards
		return false;
	}

	C_BasePlayer *pPlayer = UTIL_PlayerByIndex( iSelectedPlayer );

	if ( !pPlayer )
		return false;

	// Is this a bot?
	if ( pPlayer->IsBot() )
	{
		C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pPlayer );

		if ( !pBot )
			return false;

		// we don't represent an idle player
		if ( pBot->GetHumanSpectatorUserID() <= 0 )
			return false;
	}

	return true;
}

bool CTerrorClientScoreBoardDialog::CanKickPlayer( int iSelectedPlayer, int iLocalPlayer )
{
	if ( IsPressDemoMode() )
		return false;

	// Is this me?
	if ( iSelectedPlayer == iLocalPlayer )
		return false;

	C_BasePlayer *pPlayer = UTIL_PlayerByIndex( iSelectedPlayer );

	if ( !pPlayer )
		return false;

	int iRepresentedPlayer = iSelectedPlayer;

	// Is this a bot?
	if ( pPlayer->IsBot() )
	{
		C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pPlayer );
		
		if ( !pBot )
			return false;

		if ( !pBot->HasAHumanSpectator() )
			return false;			// we don't represent an idle player

		iRepresentedPlayer = pBot->GetHumanSpectatorEntIndex();
	}

	// Can't kick ourselves or our splitscreen partner
	C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer( m_iSplitScreenInputPlayer );
	if ( pLocalPlayer )
	{
		if ( iLocalPlayer == iRepresentedPlayer )
			return false;

		C_BasePlayer *pPlayer = UTIL_PlayerByIndex( iRepresentedPlayer );
		if ( pPlayer )
		{
			if ( pLocalPlayer->IsSplitScreenPartner( pPlayer ) )
				return false;
		}
	}

	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( !playerResource )
		return false;

	// Can't kick the listen server host
	if ( playerResource->IsListenServerHost( iRepresentedPlayer ) )
		return false;

	int iSelectedPlayerTeam = g_PR->GetTeam( iRepresentedPlayer );
	int iLocalPlayerTeam = g_PR->GetTeam( iLocalPlayer );

	bool bCanKickVote = true;

	switch ( iLocalPlayerTeam )
	{
	case TEAM_ZOMBIE:
		bCanKickVote = ( iSelectedPlayerTeam == TEAM_ZOMBIE );
		break;

	case TEAM_SPECTATOR:
	case TEAM_SURVIVOR:
		bCanKickVote = ( iSelectedPlayerTeam == TEAM_SURVIVOR || iSelectedPlayerTeam == TEAM_SPECTATOR );
		break;

	default:
		bCanKickVote = false;
		break;
	}

	if ( !bCanKickVote )
		return false;

	// check if we are in the stats crawl]
	if ( g_pStatsCrawlPanel && g_pStatsCrawlPanel->IsVisible() )
	{
		return false;
	}

	return true;
}

void CTerrorClientScoreBoardDialog::VoteKickSelectedPlayer( void )
{
	int iSelectedPlayer = GetSelectedPlayerIndex();

	int iLocalPlayerIndex = 0;

	C_BasePlayer *pLocalPlayer = C_BasePlayer::GetLocalPlayer( m_iSplitScreenInputPlayer );
	if ( pLocalPlayer )
	{
		iLocalPlayerIndex = pLocalPlayer->entindex();
	}

	if ( !CanKickPlayer( iSelectedPlayer, iLocalPlayerIndex ) )
	{
		vgui::surface()->PlaySound( "player/suit_denydevice.wav" );
		return;
	}

	if ( iSelectedPlayer > 0 )
	{
		int iRepresentedPlayer = iSelectedPlayer;

		if ( g_PR->IsFakePlayer( iSelectedPlayer ) )
		{
			// see if they're representing a human
			C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( UTIL_PlayerByIndex( iSelectedPlayer ) );
			if ( pBot && !pBot->IsDormant() )
			{
				if ( pBot->HasAHumanSpectator() )
				{
					iRepresentedPlayer = pBot->GetHumanSpectatorEntIndex();
					Assert( iRepresentedPlayer > 0 );
				}
			}
		}

		if ( iRepresentedPlayer > 0 )
		{
			DevMsg( "call kick vote for player index %d, %s\n", iRepresentedPlayer, g_PR->GetPlayerName( iRepresentedPlayer ) );

			player_info_t playerInfo;
			if( engine->GetPlayerInfo( iRepresentedPlayer, &playerInfo ) )
			{
				ACTIVE_SPLITSCREEN_PLAYER_GUARD( m_iSplitScreenInputPlayer );
				engine->ClientCmd( VarArgs( "callvote kick %d", playerInfo.userID ) );
			}
		}
	}

	ShowPanel( false );
}

int CTerrorClientScoreBoardDialog::GetSelectedPlayerIndex( void )
{
	if ( m_iSelectedItem < 0 || m_iSelectedItem > NUM_SCOREBOARD_PLAYER_SLOTS )
		return 0;

	int iPlayerIndex = m_playerPanels[m_iSelectedItem]->GetPlayerIndex();
	
	return iPlayerIndex;
}

void CTerrorClientScoreBoardDialog::ShowGamerCardForSelectedPlayer( void )
{
	int iLocalPlayerIndex = 0;

	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer( m_iSplitScreenInputPlayer );
	if ( pPlayer )
	{
		iLocalPlayerIndex = pPlayer->entindex();
	}

	int iSelectedPlayer = GetSelectedPlayerIndex();

	if ( !CanViewGamerCard( iSelectedPlayer, iLocalPlayerIndex ) )
	{
		vgui::surface()->PlaySound( "player/suit_denydevice.wav" );
		return;
	}

	if ( iSelectedPlayer > 0 )
	{
		int iRepresentedPlayer = iSelectedPlayer;

		if ( g_PR->IsFakePlayer( iSelectedPlayer ) )
		{
			// see if they're representing a human
			C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( UTIL_PlayerByIndex( iSelectedPlayer ) );
			if ( pBot && !pBot->IsDormant() )
			{
				if ( pBot->HasAHumanSpectator() )
				{
					iRepresentedPlayer = pBot->GetHumanSpectatorEntIndex();
					Assert( iRepresentedPlayer > 0 );
				}
			}
		}

		if ( iRepresentedPlayer > 0 )
		{
			DevMsg( 2, "show gamercard for player index %d\n", iRepresentedPlayer );

			player_info_t pi;
			if ( engine->GetPlayerInfo( iRepresentedPlayer, &pi ) )
			{
				XShowGamerCardUI( XBX_GetActiveUserIdNonGuest(), SessionMembersFindNonGuestXuid( pi.xuid ) );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Event handler
//-----------------------------------------------------------------------------
int	CTerrorClientScoreBoardDialog::HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	if ( !IsVisible() )
		return 1;

	if ( !g_PR )
		return 1;

	// lock to the player that invoked the scoreboard
	if ( engine->IsSplitScreenActive() && m_iSplitScreenInputPlayer != GET_ACTIVE_SPLITSCREEN_SLOT() )
		return 1;

	if ( !down )
	{
		return 1;
	}

	switch( keynum )
	{
	case KEY_XBUTTON_UP:
		{
			bool bMoveDown = false;
			MoveSelection( bMoveDown );			
		}
		return 0;

	case KEY_XBUTTON_DOWN:
		{
			bool bMoveDown = true;
			MoveSelection( bMoveDown );	
		}
		return 0;

	case KEY_XBUTTON_B:
		{
			ShowPanel( false );
		}
		return 0;

	case KEY_XBUTTON_A:	// Show GamerCard for the selected player
		{
			bool bIsLiveGame = false;
			if ( IMatchSession *pIMatchSession = g_pMatchFramework->GetMatchSession() )
			{
				if ( KeyValues *pSettings = pIMatchSession->GetSessionSettings() )
				{
					bIsLiveGame = !Q_stricmp( pSettings->GetString( "System/network", "" ), "LIVE" );
				}
			}

			if ( bIsLiveGame )
			{
				ShowGamerCardForSelectedPlayer();
				return 0;
			}
			break;
		}

	case KEY_XBUTTON_X:
		{
			// Create a vote to kick the currently selected player
			VoteKickSelectedPlayer();
		}
		return 0;

	default:
		break;
	}

	return 1;
}

#endif //_X360
