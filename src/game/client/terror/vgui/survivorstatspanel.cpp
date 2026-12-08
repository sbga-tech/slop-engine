// SurvivorStatsPanel.cpp
// Copyright (c) 2008 Turtle Rock Studios, Inc.

// cbase must be the first include file in a .cpp file!!!
#include "cbase.h"

#include "survivorstatspanel.h"
#include "hud/healthpanel.h"
#include <vgui_controls/label.h>
#include <vgui/ilocalize.h>
#include "iconpanel.h"
#include "clientterrorplayer.h"
#include "clientterrorplayerresource.h"
#include "fmtstr.h"
#include "terrorclient.h"
#include <filesystem.h>
#include "survivorbot/survivorbotclient.h"
#include "iconpanel.h"
#include "voice_status.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

struct sStatInfo
{
	StatType type;
	const char *pTitle;
	const char *pIcon;
};

sStatInfo g_SurvivorStatList[] = 
{
	{ STAT_MOST_TANK_DAMAGE, "#L4D_Highlight_MostDamageToTank", "Stat_Most_Tank_Dmg" },
	{ STAT_MOST_MELEE_KILLS, "#L4D_Highlight_MostMeleeKills", "Stat_Most_Melee_Kills" },
	{ STAT_MOST_WITCH_DAMAGE, "#L4D_Highlight_MostDamageToWitch", "Stat_Most_Witch_Dmg" },
	{ STAT_MOST_INFECTED_KILLED, "#L4D_Highlight_MostInfectedKilled", "Stat_Most_Infected_Kills" },
	{ STAT_MOST_SPECIAL_INFECTED_KILLED, "#L4D_Highlight_MostSpecialsKilled" , "Stat_Most_Special_Kills"},
	{ STAT_MOST_HEADSHOTS, "#L4D_Highlight_MostHeadshots", "Stat_Most_Headshots" },
};

sStatInfo g_InfectedStatList[] = 
{
	{ STAT_MOST_DAMAGE, "#L4D_Highlight_MostDamage", "Stat_vs_Most_Damage_Done" },
	{ STAT_MOST_TANKDAMAGE, "#L4D_Highlight_MostTankDamage", "Stat_vs_Most_Damage_As_Tank" },
	{ STAT_BEST_HUNTER_POUNCE, "#L4D_Highlight_Best_Hunter_Pounce", "Stat_vs_Most_Hunter_Pounces" },
	{ STAT_BEST_SMOKER_PULL, "#L4D_Highlight_Best_Smoker_Pull", "Stat_vs_Most_Smoker_Pulls" },
	{ STAT_MOST_BOOMER_VICTIMS, "#L4D_Highlight_Most_Boomer_Victims", "Stat_vs_Most_Vomit_Hit" },
	{ STAT_BEST_JOCKEY_RIDE, "#L4D_Highlight_Most_Jockey_Rides", "Stat_vs_Most_Jockey_Rides" },
	{ STAT_MOST_SPITTERDAMAGE, "#L4D_Highlight_MostSpitterDamage", "Stat_vs_Most_Spit_Dmg" },
	{ STAT_MOST_CHARGER_VICTIMS, "#L4D_Highlight_Most_Charges", "Stat_vs_Most_Damage_As_Charger" },
};

sStatInfo *GetStat( int type )
{
	int count = ARRAYSIZE( g_SurvivorStatList );
	for ( int i = 0; i < count; ++i )
	{
		if ( g_SurvivorStatList[i].type == type )
		{
			return &g_SurvivorStatList[i];
		}
	}

	count = ARRAYSIZE( g_InfectedStatList );
	for ( int i = 0; i < count; ++i )
	{
		if ( g_InfectedStatList[i].type == type )
		{
			return &g_InfectedStatList[i];
		}
	}

	return NULL;
}

// Linear search, only called once per stat, per level transition
const char *GetStatTitle( int type )
{
	sStatInfo *pStat = GetStat( type );
	if ( pStat )
	{
		return pStat->pTitle;
	}

	return NULL;
}

const char *GetStatIcon( int type )
{
	sStatInfo *pStat = GetStat( type );
	if ( pStat )
	{
		return pStat->pIcon;
	}

	return NULL;
}

//--------------------------------------------------------------------------------------------------------
CSurvivorHighlightStatsPanel::CSurvivorHighlightStatsPanel( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	MEM_ALLOC_CREDIT();
	m_resourceFilename = "resource/UI/TransitionStatsSurvivorHighlight.res";

	m_pResourceKV = new KeyValues( m_resourceFilename );
	if ( m_pResourceKV )
	{
		m_pResourceKV->LoadFromFile( g_pFullFileSystem, m_resourceFilename );
	}

	m_iHighlightCount = 0;

	for ( int i=0;i<MAX_DISPLAYED_STAT_PLAYERS;i++ )
	{
#if !defined( _X360 )
		m_pAvatarImage[i] = new CAvatarImagePanel( this, CFmtStr( "Survivor%dSteamAvatar", i+1 ) );
#endif

		m_pPlayerNames[i] = new Label( this, CFmtStr( "Survivor%dName", i+1 ), "" );
		m_pPlayerNames_NoAvatar[i] = new Label( this, CFmtStr( "Survivor%dName_NoAvatar", i+1 ), "" );
	}
}


//--------------------------------------------------------------------------------------------------------
CSurvivorHighlightStatsPanel::~CSurvivorHighlightStatsPanel()
{
	if ( m_pResourceKV )
	{
		m_pResourceKV->deleteThis();
		m_pResourceKV = NULL;
	}
}

//--------------------------------------------------------------------------------------------------------
void CSurvivorHighlightStatsPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( m_resourceFilename, 0, m_pResourceKV );

	vgui::scheme()->GetImage( "s_panel_coach", true );
	vgui::scheme()->GetImage( "s_panel_mechanic", true );
	vgui::scheme()->GetImage( "s_panel_gambler", true );
	vgui::scheme()->GetImage( "s_panel_producer", true );

	vgui::scheme()->GetImage( "s_panel_namvet", true );
	vgui::scheme()->GetImage( "s_panel_biker", true );
	vgui::scheme()->GetImage( "s_panel_manager", true );
	vgui::scheme()->GetImage( "s_panel_teenangst", true );
}

//--------------------------------------------------------------------------------------------------------
void CSurvivorHighlightStatsPanel::InitHighlights()
{
	int team = TEAM_SURVIVOR;
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		team = TEAM_ANY;
	}
	
	m_statCollection.Init( STAT_RANGE_CHECKPOINT, team );
	m_iHighlightCount = 0;

	ShuffleAndResetHighlights();
}

//--------------------------------------------------------------------------------------------------------
int HighlightSort( const CSurvivorHighlightStatsPanel::sHighlight *hl1, const CSurvivorHighlightStatsPanel::sHighlight *hl2 )
{
	return (hl2->score - hl1->score);
}

ConVar stats_show_empty( "stats_show_empty", "0", FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------------
// build highlight list in random order
//--------------------------------------------------------------------------------------------------------
void CSurvivorHighlightStatsPanel::ShuffleAndResetHighlights( bool bDontShowStatIfAllZero /* =true */ )
{
	m_vecHighlight.RemoveAll();

	if ( stats_show_empty.GetBool() )
	{
		bDontShowStatIfAllZero = false;
	}

	bool bPlayerZombies = CTerrorGameRules::HasPlayerControlledZombies();

	// Add all the survivor stats
	int count = ARRAYSIZE( g_SurvivorStatList );
	for ( int i = 0; i < count; ++i )
	{
		StatType iStat = g_SurvivorStatList[i].type;

		// We'll manually add the most killed stat after shuffling
		if ( iStat == STAT_MOST_INFECTED_KILLED )
			continue;

		if ( !stats_show_empty.GetBool() && UTIL_IsLowViolence() && iStat == STAT_MOST_HEADSHOTS )
			continue;

		// if we're not supposed to show any stats with zero values for all players, and this stat is all zero, skip it
		if ( bDontShowStatIfAllZero && m_statCollection.StatIsAllZeros( (StatType)iStat ) )
			continue;

		sHighlight hl;
		hl.type = iStat;
		hl.score = m_statCollection.GetStatScore( iStat );

		m_vecHighlight.AddToTail( hl );
	}

	if ( bPlayerZombies )
	{
		// Add all the PZ stats
		int count = ARRAYSIZE( g_InfectedStatList );
		for ( int i = 0; i < count; ++i )
		{
			StatType iStat = g_InfectedStatList[i].type;

			// if we're not supposed to show any stats with zero values for all players, and this stat is all zero, skip it
			if ( bDontShowStatIfAllZero && m_statCollection.StatIsAllZeros( (StatType)iStat ) )
				continue;

			sHighlight hl;
			hl.type = iStat;
			hl.score = m_statCollection.GetStatScore( iStat );

			m_vecHighlight.AddToTail( hl );
		}
	}

	m_vecHighlight.Sort( HighlightSort );

	// Add the most killed stat to the front so we always see it
	sHighlight hl;
	hl.type = STAT_MOST_INFECTED_KILLED;
	m_vecHighlight.AddToHead( hl );

	// did we not get any highlights on our shuffled list?
	if ( m_vecHighlight.Count() == 0 )
	{
		Assert( bDontShowStatIfAllZero );		// should only happen if we were skipping all-zero stats, and all highlights were all-zero
		// shuffle again, this time show zero stats
		ShuffleAndResetHighlights( false );	
	}
}

//--------------------------------------------------------------------------------------------------------
void CSurvivorHighlightStatsPanel::ShowNextHighlight()
{
	// if we're out of highlights, make a new list
	if ( m_vecHighlight.Count() == 0 )
	{
		ShuffleAndResetHighlights();
		Assert( m_vecHighlight.Count() > 0 );
	}

	// take the first highlight from the list
	StatType type = m_vecHighlight[0].type;
	m_vecHighlight.Remove( 0 );

	// get the stats for this highlight
	statEntry_t stat;
	m_statCollection.GetTeamStat( stat, type );

	// set highlight text
	const char *pStatTitle = GetStatTitle( type );
	if ( !pStatTitle )
	{
		AssertMsg( false, "Invalid stat type in ShowNextHighlight" );
		return;
	}

	SetControlString( "SurvivorStatsTitle", pStatTitle );
	SetControlString( "SurvivorStatsSubTitle", CFmtStr( "%s_Desc", pStatTitle ) );

	CIconPanel *pPanel = dynamic_cast< CIconPanel* >( FindChildByName( "SurvivorStatsCategoryImage" ) );
	if ( pPanel )
	{
		const char *pIcon = GetStatIcon( type );

		if ( pIcon )
			pPanel->SetIcon( pIcon );
	}

	// set highlight values for each player
	for ( int i = 0; i < MAX_DISPLAYED_STAT_PLAYERS; i++ )
	{
		// Resource files append a number to various controls, and the range is 1-4.
		const int resourceIndex = i + 1;
		int statValue = stat.players[i].nStatValue;

		// if we don't have a score for this player then blank these out.
		if( statValue < 0 || i >= stat.cPlayers )
		{
			SetControlString( CFmtStr( "Survivor%dScore", resourceIndex ), "" );
			SetControlVisible( CFmtStr( "Survivor%dBackground", resourceIndex ), false );
			SetControlVisible( CFmtStr( "Survivor%dAvatar", resourceIndex ), false );

#if !defined( _X360 )
			m_pAvatarImage[i]->SetVisible( false );
#endif
			m_pPlayerNames[i]->SetVisible( false );
			m_pPlayerNames_NoAvatar[i]->SetVisible( false );
			continue;
		}

		// Highlight the local player(s)
		bool bHighlight = (stat.players[i].bIsLocalPlayer && statValue >= 0);
		SetControlVisible( CFmtStr( "Survivor%dBackground", resourceIndex ), bHighlight );

		// skip this player if the stat is invalid for them.
		if( statValue >= 0 )
		{
			if ( type == STAT_BEST_SMOKER_PULL || type == STAT_BEST_JOCKEY_RIDE )
			{	
				int mins = statValue / 60;
				int seconds = statValue % 60;

				SetControlString( CFmtStr( "Survivor%dScore", resourceIndex ), CFmtStr( "%d:%02d", mins, seconds ) );
			}
			else
				SetControlString( CFmtStr( "Survivor%dScore", resourceIndex ), CFmtStr( "%d", statValue ) );

			// show Steam avatars or character icons
			bool bShowSteamAvatar, bShowCharacterAvatar;

			if ( IsX360() )
			{
				// on 360, Show characters in 4-player game modes, otherwise show just names, and indent the player name label
				bShowSteamAvatar = false;
				bShowCharacterAvatar = !CTerrorGameRules::HasPlayerControlledZombies();
			}
			else
			{
				// show steam avatars for real players, characters for bots, all game modes
				bShowSteamAvatar = ( stat.players[i].friendsID > 0 && !stat.players[i].bIsBot );
				bShowCharacterAvatar = !bShowSteamAvatar;
			}

			ImagePanel *pCharacterImage = dynamic_cast< ImagePanel* >( FindChildByName( CFmtStr( "Survivor%dAvatar", resourceIndex ) ) );
			if ( pCharacterImage )
			{
				pCharacterImage->SetVisible( bShowCharacterAvatar );
				if ( bShowCharacterAvatar )
				{
					pCharacterImage->SetImage( GetCharacterImage( stat.players[i].character ) );
				}
			}


#if !defined( _X360 )
			m_pAvatarImage[i]->SetVisible( bShowSteamAvatar );
			if ( bShowSteamAvatar )
			{
				m_pAvatarImage[i]->SetPlayerByFriendsID( stat.players[i].friendsID );
			}
#endif

			m_pPlayerNames[i]->SetVisible( bShowSteamAvatar || bShowCharacterAvatar );
			m_pPlayerNames_NoAvatar[i]->SetVisible( !bShowSteamAvatar && !bShowCharacterAvatar );

			vgui::Label *pNameLabel = NULL;

			if ( !IsX360() || bShowSteamAvatar || bShowCharacterAvatar )
			{
				// use indented name
				pNameLabel = m_pPlayerNames[i];
			}
			else
			{
				// use _NoAvatar
				pNameLabel = m_pPlayerNames_NoAvatar[i];
			}

			if ( pNameLabel )
			{
				pNameLabel->SetVisible( true );

				// Localize the bot names... 
				if ( stat.players[i].bIsBot && !stat.players[i].bIsPlaceholder )
				{
					wchar_t *pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( stat.players[i].character ) );
					if ( pLocalizedName )
					{
						pNameLabel->SetText( pLocalizedName );
					}
					else
					{
						pNameLabel->SetText( stat.players[i].szName );
					}
				}
				else
				{
					pNameLabel->SetText( stat.players[i].szName );
				}
			}
		}
		else
		{
			m_pPlayerNames[i]->SetVisible( false );
			m_pPlayerNames_NoAvatar[i]->SetVisible( false );
			SetControlString( CFmtStr( "Survivor%dScore", resourceIndex ), "" );
		}
	}	

	m_iHighlightCount++;
}

// Defined in SurvivalTimer.cpp
void SplitTime( float flTime, int &nMinutes, int &nSeconds, int &nFraction );

//--------------------------------------------------------------------------------------------------------
SurvivorStatsPanel::SurvivorStatsPanel( vgui::Panel *parent, const char *name, const char *resourceFilename ) : BaseClass( parent, name )
{
	m_avatarPanel = new CAvatarImagePanel( this, "SurvivorStatsAvatar" );
	m_pHeadPanel = new vgui::ImagePanel( this, "SurvivorStatsHead" );
	m_pName = new vgui::Label( this, "SurvivorStatsName", "" );
	m_pNoAvatarName = new vgui::Label( this, "SurvivorStatsNoAvatarName", "" );
	m_pStatus = new vgui::Label( this, "SurvivorStatsStatus", "" );
	m_pNoAvatarStatus = new vgui::Label( this, "SurvivorStatsNoAvatarStatus", "" );
	m_pPing = new vgui::Label( this, "PingImage", "" );
#if !defined( _X360 )
	m_pPingLabel = new vgui::Label( this, "PingLabel", "" );
#endif
	m_pHealthPanel = new HealthPanel( this, "SurvivorStatsHealth" );
	m_pVoiceIcon = new CIconPanel( this, "Voice" );
	m_pSurvivalRecordTime = new vgui::Label( this, "SurvivorSurvivalRecord", "" );
	m_pSurvivalRecordIcon = new CIconPanel( this, "SurvivorSurvivalRecordImage" );

	m_pPillsSlotIcon = NULL;
	m_pFirstAidSlotIcon = NULL;
	m_pGrenadeSlotIcon = NULL;

	m_resourceFilename = resourceFilename;
	LoadControlSettings( m_resourceFilename );
	
	m_iPlayerIndex = 0;
}

//--------------------------------------------------------------------------------------------------------
SurvivorStatsPanel::~SurvivorStatsPanel()
{
}


//--------------------------------------------------------------------------------------------------------
void SurvivorStatsPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	CEG_PROTECT_VIRTUAL( SurvivorStatsPanel_ApplySchemeSettings );

	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( m_resourceFilename );

	m_pPillsSlotIcon = dynamic_cast< CIconPanel * > ( FindChildByName( "IconForSlot_Pills" ) );
	m_pFirstAidSlotIcon = dynamic_cast< CIconPanel * > ( FindChildByName( "IconForSlot_FirstAid" ) );
	m_pGrenadeSlotIcon = dynamic_cast< CIconPanel * > ( FindChildByName( "IconForSlot_Grenade" ) );
}

//--------------------------------------------------------------------------------------------------------
void SurvivorStatsPanel::Update( KeyValues *survivor )
{
	bool isIncapacitated = survivor->GetInt( "isIncapacitated" ) == 1;
	bool isAlive = survivor->GetInt( "isAlive" ) != 0;
	bool bIsScoreboard = survivor->GetInt( "isScoreboard" ) != 0;
	Color fgColor = (isAlive) ? Color( 255, 255, 255, 255 ) : Color( 128, 128, 128, 255 );

	m_iPlayerIndex= survivor->GetInt( "playerindex" );
	C_TerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( m_iPlayerIndex ) );

	bool hasAvatar = player != NULL && !player->IsBot();

	int iAvatarIndex = m_iPlayerIndex;

#if defined ( _X360 )
	hasAvatar = false;
#else
	player_info_t pi;
	if ( engine && engine->GetPlayerInfo(m_iPlayerIndex, &pi) )
	{
		hasAvatar = !pi.fakeplayer;
	}

	if ( player && player->IsBot() )
	{
		C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( player );

		if ( pBot && pBot->GetHumanSpectatorEntIndex() > 0 )
		{
			hasAvatar = true;
			iAvatarIndex = pBot->GetHumanSpectatorEntIndex();
		}
	}	
#endif

	if ( m_avatarPanel )
	{
		m_avatarPanel->SetPlayerByIndex( iAvatarIndex );
		m_avatarPanel->SetVisible( hasAvatar );
		m_avatarPanel->SetDrawColor( fgColor );
	}

	if ( m_pName )
	{
		m_pName->SetFgColor( fgColor );
		m_pName->SetText( survivor->GetString( "name" ) );
		m_pName->SetVisible( hasAvatar );
	}
	if ( m_pNoAvatarName )
	{
		m_pNoAvatarName->SetFgColor( fgColor );
		m_pNoAvatarName->SetText( survivor->GetString( "name" ) );
		m_pNoAvatarName->SetVisible( !hasAvatar );
	}

	if ( m_pHeadPanel )
	{
		m_pHeadPanel->SetDrawColor( fgColor );
		m_pHeadPanel->SetImage( GetCharacterImage( (SurvivorCharacterType)survivor->GetInt( "character" ) ) );
	}

	if ( m_pPing )
	{
		int ping = survivor->GetInt( "ping" );
		m_pPing->SetVisible( ping > 0 );

		if ( ping <= PING_GOOD )
		{
			m_pPing->SetText( "O" );
		}
		else if ( ping <= PING_MEDIUM )
		{
			m_pPing->SetText( "N" );
		}
		else
		{
			m_pPing->SetText( "M" );
		}
	}

#if !defined( _X360 )
	if ( m_pPingLabel )
	{
		int ping = survivor->GetInt( "ping" );
		m_pPingLabel->SetVisible( ping > 0 );

		char szPing[8];
		V_snprintf( szPing, sizeof(szPing), "%d", ping );

		m_pPingLabel->SetText( szPing );
	}
#endif

	bool bIsBotRepresentingIdlePlayer = false;
	int iRepresentedPlayerIndex = 0;
	if ( player && player->IsBot() )
	{
		C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( player );

		if ( pBot && pBot->GetHumanSpectatorUserID() > 0 )
		{
			bIsBotRepresentingIdlePlayer = true;
			iRepresentedPlayerIndex = pBot->GetHumanSpectatorEntIndex();
		}
	}

	const char *pStatusString = "";

	if ( survivor->GetString( "customstatus", NULL ) != NULL )
	{
		pStatusString = survivor->GetString( "customstatus" );
	}
	else if ( bIsBotRepresentingIdlePlayer )
	{
		pStatusString = "#L4D_Scoreboard_Idle";
	}
	else if ( !isAlive )
	{
		pStatusString = "#L4D_Scoreboard_Dead";
	}
	else if ( isIncapacitated )
	{
		pStatusString = "#L4D_Scoreboard_Incapacitated";
	}

	if ( m_pStatus )
	{
		m_pStatus->SetFgColor( fgColor );
		m_pStatus->SetVisible( hasAvatar );
		m_pStatus->SetText( pStatusString );
	}

	if ( m_pNoAvatarStatus )
	{
		m_pNoAvatarStatus->SetFgColor( fgColor );
		m_pNoAvatarStatus->SetVisible( !hasAvatar );
		m_pNoAvatarStatus->SetText( pStatusString );
	}
	
	if ( m_pHealthPanel )
	{
		int health = survivor->GetInt( "health" );
		int healthBuffer = survivor->GetInt( "healthBuffer" );
		int maxHealth = survivor->GetInt( "maxHealth" );
		bool isGoingToDie = survivor->GetInt( "isGoingToDie" ) != 0;
		bool isIncapacitated = survivor->GetInt( "isIncapacitated" ) != 0;
		if ( !isAlive )
		{
			health = healthBuffer = 0;
			isGoingToDie = isIncapacitated = false;
		}

		m_pHealthPanel->UpdateHealth( health, healthBuffer, maxHealth, isGoingToDie, isIncapacitated, false );
	}

	bool bDrawItems = isAlive;

	CCSWeaponInfo *pInfo;
	CSWeaponID weaponID;

	if ( m_pPillsSlotIcon )
	{
		weaponID = (CSWeaponID)survivor->GetInt( "pillsSlot", WEAPON_NONE );
		m_pPillsSlotIcon->SetVisible( bDrawItems && weaponID != WEAPON_NONE );

		pInfo = GetWeaponInfo( weaponID );
		m_pPillsSlotIcon->SetIcon( pInfo ? pInfo->iconSmall : NULL );
	}

	if ( m_pFirstAidSlotIcon )
	{
		weaponID = (CSWeaponID)survivor->GetInt( "firstAidSlot", WEAPON_NONE );
		m_pFirstAidSlotIcon->SetVisible( bDrawItems && weaponID != WEAPON_NONE );

		pInfo = GetWeaponInfo( weaponID );
		m_pFirstAidSlotIcon->SetIcon( pInfo ? pInfo->iconSmall : NULL );
	}

	if ( m_pGrenadeSlotIcon )
	{
		weaponID = (CSWeaponID)survivor->GetInt( "grenadeSlot", WEAPON_NONE );
		m_pGrenadeSlotIcon->SetVisible( bDrawItems && weaponID != WEAPON_NONE );

		pInfo = GetWeaponInfo( weaponID );
		m_pGrenadeSlotIcon->SetIcon( pInfo ? pInfo->iconSmall : NULL );
	}


	if ( m_pVoiceIcon && player )
	{	
		bool bTalking = false;
		int iTalkingPlayerIndex = bIsBotRepresentingIdlePlayer ? iRepresentedPlayerIndex : player->entindex();

		C_BasePlayer *pPossibleLocalPlayer = UTIL_PlayerByIndex( iTalkingPlayerIndex );
		if ( C_BasePlayer::IsLocalPlayer( pPossibleLocalPlayer ) )
		{
			bTalking = GetClientVoiceMgr()->IsLocalPlayerSpeaking( pPossibleLocalPlayer->GetSplitScreenPlayerSlot() );
		}
		else
		{
			if ( iTalkingPlayerIndex > 0 )
			{
				bTalking = GetClientVoiceMgr()->IsPlayerSpeaking( iTalkingPlayerIndex );
			}
		}

		m_pVoiceIcon->SetVisible( bTalking );
	}

	if ( CTerrorGameRules::IsSurvivalMode() && bIsScoreboard && TerrorPlayerResource() && ( !player->IsBot() || bIsBotRepresentingIdlePlayer ) )
	{
		int iPlayerIndex = bIsBotRepresentingIdlePlayer ? iRepresentedPlayerIndex : m_iPlayerIndex;
		if ( m_pSurvivalRecordTime )
		{
			float flRecordTime = TerrorPlayerResource()->GetSurvivalRecordTime( iPlayerIndex );
			flRecordTime = MAX( flRecordTime, 0.f );

			char szTime[32];
			int nMinutes, nSeconds, nFraction;
			SplitTime( flRecordTime, nMinutes, nSeconds, nFraction );
			Q_snprintf( szTime, sizeof( szTime ), "%02d:%02d.%02d", nMinutes, nSeconds, nFraction );

			m_pSurvivalRecordTime->SetText( szTime );
			m_pSurvivalRecordTime->SetVisible( true );
		}

		if ( m_pSurvivalRecordIcon )
		{
			const char *pIconName = TerrorPlayerResource()->GetSurvivalTopMedalIcon( iPlayerIndex );
			m_pSurvivalRecordIcon->SetIcon( pIconName );
			m_pSurvivalRecordIcon->SetVisible( true );
		}
	}
	else
	{
		if ( m_pSurvivalRecordTime )
		{
			m_pSurvivalRecordTime->SetVisible( false );
		}
		if ( m_pSurvivalRecordIcon )
		{
			m_pSurvivalRecordIcon->SetVisible( false );
		}
	}
}


void SurvivorStatsPanel::SetSelected( bool bSelected )
{
	vgui::Panel *pBG = FindChildByName( "PlayerBackground" );
	if ( pBG )
	{
		pBG->SetVisible( !bSelected );
	}

	vgui::Panel *pSelected = FindChildByName( "PlayerBackground_Selected" );
	if ( pSelected )
	{
		pSelected->SetVisible( bSelected );
	}

	SetZPos( bSelected ? 2 : 1 );
}

//--------------------------------------------------------------------------------------------------------
