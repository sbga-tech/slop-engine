//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Scroll player stats like movie credits when a mission is over
//
//=============================================================================//

#if defined( _WIN32 ) && !defined( _X360 )
#include <windows.h> // for multibytetowidechar
#endif

#include "cbase.h"
#include "statscrawl.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include "keyvalues.h"
#include "filesystem.h"
#include "clientterrorplayerresource.h"
#include "clientterrorplayer.h"
#include "fmtstr.h"
#include "hud_vote.h"
#include "vgui_int.h"
#include "terrorgamerules.h"
#include "c_rumble.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#define STATS_CRAWL_FILE	"scripts/stats_crawl.txt"
#define CREDITS_FILE		"credits.txt"

enum
{
	TITLE_PREFADE = 0,
	TITLE_FADEIN,
	TITLE_FADEHOLD,
	TITLE_FADEOUT,
	TITLE_FADEOFF,
};

#define HALF_GUTTER		8
#define STAT_VALUE_GAP	8

// Build a lookup table to convert from strings in the script to stat types
struct StatDesc_t
{
	StatType type;
	const char *szString;
};

#define BEGIN_STAT_TABLE() StatDesc_t g_statTable[] = {
#define DEFINE_STAT( statName ) { statName, #statName }
#define END_STAT_TABLE() };

BEGIN_STAT_TABLE()
	DEFINE_STAT( STAT_LEAST_FRIENDLY_FIRE ),
	DEFINE_STAT( STAT_MOST_SPECIAL_INFECTED_KILLED ),
	DEFINE_STAT( STAT_MOST_SAVES ),
	DEFINE_STAT( STAT_LEAST_DAMAGE_TAKEN ),
	DEFINE_STAT( STAT_LEAST_INCAPS ),
	DEFINE_STAT( STAT_MOST_TANK_DAMAGE ),
	DEFINE_STAT( STAT_MOST_WITCH_DAMAGE ),
	DEFINE_STAT( STAT_MOST_HEADSHOTS ),
	DEFINE_STAT( STAT_MOST_INFECTED_KILLED ),
	DEFINE_STAT( STAT_MOST_PROTECTS ),
	DEFINE_STAT( STAT_MOST_ACCURATE ),
	DEFINE_STAT( STAT_MOST_DEATHS ),
	DEFINE_STAT( STAT_MOST_MEDKITS_USED ),
	DEFINE_STAT( STAT_MOST_PILLS_USED ),
	DEFINE_STAT( STAT_MOST_MOLOTOVS_USED ),
	DEFINE_STAT( STAT_MOST_PIPEBOMBS_USED ),
	DEFINE_STAT( STAT_MOST_BOOMER_BILES_USED ),
	DEFINE_STAT( STAT_MOST_ADRENALINES_USED ),
	DEFINE_STAT( STAT_MOST_DEFIBRILLATORS_USED ),
	DEFINE_STAT( STAT_MOST_HUNTERS_KILLED ),
	DEFINE_STAT( STAT_MOST_BOOMERS_KILLED ),
	DEFINE_STAT( STAT_MOST_SMOKERS_KILLED ),
	DEFINE_STAT( STAT_MOST_CHARGERS_KILLED ),
	DEFINE_STAT( STAT_MOST_JOCKEYS_KILLED ),
	DEFINE_STAT( STAT_MOST_SPITTERS_KILLED ),
	DEFINE_STAT( STAT_MOST_WITCHES_KILLED ),
	DEFINE_STAT( STAT_MOST_TANKS_KILLED ),
	DEFINE_STAT( STAT_MOST_COMMON_INFECTED_KILLED ),
	DEFINE_STAT( STAT_MOST_WITCH_DISTURBANCES ),
	DEFINE_STAT( STAT_MOST_HEAL_OTHER ),
	DEFINE_STAT( STAT_MOST_PILLS_SHARED ),
	DEFINE_STAT( STAT_MOST_HEADSHOT_PERCENT ),
	DEFINE_STAT( STAT_PLAYER_ZOEY ),
	DEFINE_STAT( STAT_PLAYER_BILL ),
	DEFINE_STAT( STAT_PLAYER_FRANCIS ),
	DEFINE_STAT( STAT_PLAYER_LOUIS ),
	DEFINE_STAT( STAT_DIFFICULTY ),
	DEFINE_STAT( STAT_MISSION_TIME ),
	DEFINE_STAT( STAT_RESTARTS ),
	DEFINE_STAT( STAT_MOST_MELEE_KILLS ),
END_STAT_TABLE()

static StatType GetStatType( const char *pString )
{
	for ( int i = 0; i < ARRAYSIZE( g_statTable ); ++i )
	{
		if ( !V_stricmp( g_statTable[i].szString, pString ) )
			return g_statTable[i].type;
	}
	AssertMsg( false, "Stat type not defined" );
	return STAT_COUNT;
}


// Zero depth will make this element draw on top of all other hud elements
DECLARE_NAMED_HUDELEMENT_DEPTH_FLAGS( CStatsCrawl, CStatsCrawl, 0, HUDELEMENT_SS_FULLSCREEN_ONLY )
DECLARE_HUD_MESSAGE( CStatsCrawl, CreditsMsg );
DECLARE_HUD_MESSAGE( CStatsCrawl, StatsCrawlMsg );
DECLARE_HUD_MESSAGE( CStatsCrawl, StatsSkipState );
DECLARE_HUD_MESSAGE( CStatsCrawl, JoinLateMsg );


CStatsCrawl *g_pStatsCrawlPanel = NULL;

//-----------------------------------------------------------------------------
CStatsCrawl::CStatsCrawl( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "StatsCrawl" )
{
	vgui::Panel *pParent = GetFullscreenClientMode()->GetViewport();
	SetParent( pParent );
	m_iImageID = -1;

	g_pStatsCrawlPanel = this;

	m_pVoteBar = new VoteBarPanel( this, "votes" );
	m_pVoteBar->SetVisible( false );

	SetProportional( true );

	m_flTotalHeightInScreenHeights = 0.0f;
}

//-----------------------------------------------------------------------------
CStatsCrawl::~CStatsCrawl( void )
{
	g_pStatsCrawlPanel = NULL;
}

//-----------------------------------------------------------------------------
void CStatsCrawl::Init()
{
	HOOK_HUD_MESSAGE( CStatsCrawl, CreditsMsg );
	HOOK_HUD_MESSAGE( CStatsCrawl, StatsCrawlMsg );
	HOOK_HUD_MESSAGE( CStatsCrawl, StatsSkipState );
	HOOK_HUD_MESSAGE( CStatsCrawl, JoinLateMsg );

	SetActive( false );
}

//-----------------------------------------------------------------------------
void CStatsCrawl::LevelInit()
{
	CHudElement::LevelInit();
		
	m_iRollType = ROLL_NONE;
}

//-----------------------------------------------------------------------------
void CStatsCrawl::LevelShutdown()
{
	Clear();
	m_iRollType = ROLL_NONE;
}

//-----------------------------------------------------------------------------
void CStatsCrawl::Clear( void )
{
	SetActive( false );
	SetVisible( false );
	m_StatsList.RemoveAll();
	m_bLastOneInPlace = false;
	m_bScrolling = false;
	m_BackgroundAlpha = 0;
	m_textAlpha = 0;
	m_iLogoState = TITLE_FADEOFF;
	m_bSkippedStats = false;
}

//-----------------------------------------------------------------------------
bool CStatsCrawl::IsRollingCredits( void )
{
	return IsActive() && (m_iRollType == ROLL_CREDITS);
}

//-----------------------------------------------------------------------------
void CStatsCrawl::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	// fill the screen
	vgui::surface()->GetScreenSize( m_screenWide, m_screenTall );
	SetBounds( 0, 0, m_screenWide, m_screenTall );

	SetVisible( ShouldDraw() );

	SetBgColor( Color(0, 0, 0, 0) );

	m_pVoteBar->InvalidateLayout( true, true );

	m_pVoteBar->SetBounds( m_screenWide - m_iVoteBoxInsetX, m_screenTall - m_iVoteBoxInsetY, m_iVoteBoxInsetX, m_iVoteBoxInsetY );

	FOR_EACH_VEC( m_FontStyles, i )
	{
		// re-get the hFont
		m_FontStyles[i].hFont = pScheme->GetFont( m_FontStyles[i].szFontName, true );
	}

	FOR_EACH_VEC( m_StatsList, i )
	{
		vgui::HFont hFont = GetFontForStyle( m_StatsList[i].iStyle );

		m_StatsList[i].mainStat.iStatValueStringWidth = GetStringPixelWidth( m_StatsList[i].mainStat.wszStatValue, hFont ); 
		m_StatsList[i].mainStat.iStatNameStringWidth = GetStringPixelWidth( m_StatsList[i].mainStat.wszStatName, hFont );

		for ( int j=0;j<4;j++ )
		{
			m_StatsList[i].players[j].iStatValueStringWidth = GetStringPixelWidth( m_StatsList[i].players[j].wszStatValue, hFont );
			m_StatsList[i].players[j].iStatNameStringWidth = GetStringPixelWidth( m_StatsList[i].players[j].wszStatName, hFont ); 
		}
	}

	InitStatBlockYPositions( true );
}

//-----------------------------------------------------------------------------
int CStatsCrawl::FindOrCreateStyle( const char *pszFontName )
{
	if ( !pszFontName || !*pszFontName )
		return -1;

	FOR_EACH_VEC( m_FontStyles, i )
	{
		if ( FStrEq( m_FontStyles[i].szFontName, pszFontName ) )
		{
			return i;
		}
	}

	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( vgui::scheme()->GetScheme( "ClientScheme" ) );
	if ( !pScheme )
		return -1;

	// not found, create it
	statBlockStyle_t style;
	Q_strncpy( style.szFontName, pszFontName, sizeof(style.szFontName) );

	style.hFont = pScheme->GetFont( pszFontName, true );

	return m_FontStyles.AddToTail( style );
}

//-----------------------------------------------------------------------------
vgui::HFont CStatsCrawl::GetFontForStyle( int iStyle )
{
	if ( iStyle < 0 || iStyle >= m_FontStyles.Count() )
		return (vgui::HFont)0;

	return m_FontStyles[iStyle].hFont;
}

//-----------------------------------------------------------------------------
void CStatsCrawl::PrepareMemorial( void )
{	
	// Get any team stat to access the players' info
	m_statCollection.GetTeamStat( m_memorialStat, STAT_LEAST_FRIENDLY_FIRE );

	// See if there's anyone to memorialize
	int nLeftBehind = 0;
	playerEntry_t *pFirstManOut = NULL;
	for ( int i = 0; i < m_memorialStat.cPlayers; ++i )
	{
		if ( !m_memorialStat.players[i].bIsActive )
		{
			++nLeftBehind;
		}
		else if ( m_memorialStat.players[i].bIsFirstManOut && !pFirstManOut )
		{
			pFirstManOut = &m_memorialStat.players[i];
		}
	}

	// Set base properties
	statBlock_t statBlock;
	statBlock.mainStat.color = m_textColor;
	statBlock.iStyle = FindOrCreateStyle( "InstructorTitle" );	//m_hMemorialTitleFont

#ifndef _DEMO
	if ( pFirstManOut )
	{
		wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
		g_pVGuiLocalize->ConvertANSIToUnicode( pFirstManOut->szName, wszPlayerName, sizeof( wszPlayerName ) );

		wchar_t *pPlayerName = wszPlayerName;
		if ( pFirstManOut->bIsBot && !pFirstManOut->bIsPlaceholder )
		{
			wchar_t *pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pFirstManOut->character ) );
			if ( pLocalizedName )
			{
				pPlayerName = pLocalizedName;
			}
		}
		g_pVGuiLocalize->ConstructString( statBlock.mainStat.wszStatName, sizeof(statBlock.mainStat.wszStatName), g_pVGuiLocalize->Find( "#L4D360UI_FirstSurvivorOut_Fmt" ), 1, pPlayerName );
	}
	else if ( nLeftBehind == 0 )
	{
		g_pVGuiLocalize->ConstructString( statBlock.mainStat.wszStatName, sizeof(statBlock.mainStat.wszStatName), L"%s1", 1, g_pVGuiLocalize->Find( "#L4D_Scenario_Finale_Won" ) );
	}
	else
	{
		g_pVGuiLocalize->ConstructString( statBlock.mainStat.wszStatName, sizeof(statBlock.mainStat.wszStatName), L"%s1:", 1, g_pVGuiLocalize->Find( "#L4D_InMemoryOf" ) );
	}
#else
	g_pVGuiLocalize->ConstructString( statBlock.mainStat.wszStatName, sizeof(statBlock.mainStat.wszStatName), L"%s1", 1, g_pVGuiLocalize->Find( "#L4D_Scenario_Finale_Won" ) );
#endif

	vgui::HFont hFont = GetFontForStyle( statBlock.iStyle );
	statBlock.mainStat.iStatNameStringWidth = GetStringPixelWidth( statBlock.mainStat.wszStatName, hFont );

	// Start the memorial at center screen
	int tall = vgui::surface()->GetFontTall( hFont );
	int blockTall = tall * ( nLeftBehind + 1 );
	int yPos = ( m_screenTall - blockTall ) / 2;

	statBlock.mainStat.flYPos = yPos;
	statBlock.mainStat.bPresetYPos = true;

	m_StatsList.AddToTail( statBlock );

	yPos += tall * 1.5;

#ifdef _DEMO
	return;
#endif
	// Don't show the memorial names in first man out mode
	if ( pFirstManOut )
		return;

	for ( int i = 0; i < m_memorialStat.cPlayers; ++i )
	{
		if ( !m_memorialStat.players[i].bIsActive )
		{
			// Set base properties
			statBlock_t statBlock;
			statBlock.mainStat.color = m_textColor;
			statBlock.iStyle = FindOrCreateStyle( "InstructorTitle" );	//m_hMemorialNamesFont

			if ( m_memorialStat.players[i].bIsBot && !m_memorialStat.players[i].bIsPlaceholder )
			{
				wchar_t *pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( m_memorialStat.players[i].character ) );
				if ( pLocalizedName )
				{
					g_pVGuiLocalize->ConstructString( statBlock.mainStat.wszStatName, sizeof(statBlock.mainStat.wszStatName), L"%s1", 1, pLocalizedName );
				}
				else
				{
					g_pVGuiLocalize->ConstructString( statBlock.mainStat.wszStatName, sizeof(statBlock.mainStat.wszStatName), m_memorialStat.players[i].szName, 0 );
				}
			}
			else
			{
				g_pVGuiLocalize->ConstructString( statBlock.mainStat.wszStatName, sizeof(statBlock.mainStat.wszStatName), m_memorialStat.players[i].szName, 0 );
			}
		
			vgui::HFont hFont = GetFontForStyle( statBlock.iStyle );
			statBlock.mainStat.iStatNameStringWidth = GetStringPixelWidth( statBlock.mainStat.wszStatName, hFont );

			statBlock.mainStat.flYPos = yPos;
			statBlock.mainStat.bPresetYPos = true;
			yPos += tall;

			m_StatsList.AddToTail( statBlock );
		}
	}
}

//-----------------------------------------------------------------------------
// Add the names of the four survivors to the cast list
//-----------------------------------------------------------------------------
void CStatsCrawl::PrepareCast( void )
{	
	// Add the header
	statBlock_t statBlock;
	statBlock.mainStat.color = m_textColor;
	statBlock.iStyle = FindOrCreateStyle( "OuttroStatsCrawlUnderline" );	//m_hStatsCrawlUnderlineFont

	Q_wcsncpy( statBlock.mainStat.wszStatName, g_pVGuiLocalize->FindSafe( "#L4D360UI_Survivors" ), sizeof(statBlock.mainStat.wszStatName) );
	statBlock.mainStat.iStatNameStringWidth = GetStringPixelWidth( statBlock.mainStat.wszStatName, GetFontForStyle( statBlock.iStyle ) );

	m_StatsList.AddToTail( statBlock );

	// Add a blank line
	statBlock_t blank;
	blank.iStyle = FindOrCreateStyle( "OuttroStatsCrawl" );		//m_hStatsCrawlFont
	Q_wcsncpy( blank.mainStat.wszStatName, L" ", sizeof( blank.mainStat.wszStatName ) );
	blank.mainStat.iStatNameStringWidth = 10; // Just need non-zero so this line doesn't get skipped
	m_StatsList.AddToTail( blank );

	// Get any team stat to access the players' info
	statEntry_t stat;
	m_statCollection.GetTeamStat( stat, STAT_LEAST_FRIENDLY_FIRE );

	for ( int i = 0; i < stat.cPlayers; ++i )
	{
		playerEntry_t &player = stat.players[i];

		// Set base properties
		statBlock_t statBlock;
		statBlock.mainStat.color = player.bIsLocalPlayer ? m_localTextColor : m_textColor;
		statBlock.iStyle = FindOrCreateStyle( "OuttroStatsCrawl" );		//m_hStatsCrawlFont

		wchar_t wszPlayerName[64];
		if( player.bIsBot && !player.bIsPlaceholder )
		{
			wchar_t *pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( player.character ) );
			if ( pLocalizedName )
			{
				g_pVGuiLocalize->ConstructString( statBlock.mainStat.wszStatName, sizeof( statBlock.mainStat.wszStatName ), L"%s1", 1, pLocalizedName );
			}
			else
			{
				g_pVGuiLocalize->ConvertANSIToUnicode( SurvivorCharacterDisplayName( player.character ), statBlock.mainStat.wszStatName, sizeof( statBlock.mainStat.wszStatName ) );
			}

			statBlock.mainStat.iStatNameStringWidth = GetStringPixelWidth( statBlock.mainStat.wszStatName, GetFontForStyle( statBlock.iStyle ) );

			if ( player.character == SURVIVOR_PRODUCER )
			{
				Q_wcsncpy( wszPlayerName, g_pVGuiLocalize->FindSafe( "#L4D360UI_Loading_As_Herself" ), sizeof( wszPlayerName ) );
			}
			else
			{
				Q_wcsncpy( wszPlayerName, g_pVGuiLocalize->FindSafe( "#L4D360UI_Loading_As_Himself" ), sizeof( wszPlayerName ) );
			}
		}
		else
		{
			g_pVGuiLocalize->ConvertANSIToUnicode( player.szName, statBlock.mainStat.wszStatName, sizeof( statBlock.mainStat.wszStatName ) );
			statBlock.mainStat.iStatNameStringWidth = GetStringPixelWidth( statBlock.mainStat.wszStatName, GetFontForStyle( statBlock.iStyle ) );

			const char *pSurvivorName = "";
			switch( ConvertToExternalCharacter( player.character ) )
			{
			case SURVIVOR_GAMBLER:
				pSurvivorName = "L4D360UI_Loading_As_Nick";
				break;
			case SURVIVOR_COACH:
				pSurvivorName = "L4D360UI_Loading_As_Coach";
				break;
			case SURVIVOR_MECHANIC:
				pSurvivorName = "L4D360UI_Loading_As_Ellis";
				break;
			case SURVIVOR_PRODUCER:
				pSurvivorName = "L4D360UI_Loading_As_Rochelle";
				break;

			case SURVIVOR_NAMVET:
				pSurvivorName = "L4D360UI_Loading_As_Bill";
				break;
			case SURVIVOR_BIKER:
				pSurvivorName = "L4D360UI_Loading_As_Francis";
				break;
			case SURVIVOR_MANAGER:
				pSurvivorName = "L4D360UI_Loading_As_Louis";
				break;
			case SURVIVOR_TEENGIRL:
				pSurvivorName = "L4D360UI_Loading_As_Zoey";
				break;
			}
				
			Q_wcsncpy( wszPlayerName, g_pVGuiLocalize->FindSafe( pSurvivorName ), sizeof( wszPlayerName ) );
		}
		
		if ( !player.bIsActive )
		{
			g_pVGuiLocalize->ConstructString( statBlock.mainStat.wszStatValue, sizeof( statBlock.mainStat.wszStatValue ), L"%s1 (%s2)", 2, wszPlayerName, g_pVGuiLocalize->Find( "#L4D_Deceased" ) );
		}
		else
		{
			Q_wcsncpy( statBlock.mainStat.wszStatValue, wszPlayerName, sizeof( statBlock.mainStat.wszStatValue ) );
		}

		m_StatsList.AddToTail( statBlock );
	}
}

//-----------------------------------------------------------------------------
// Parse a single statline from the template script
//-----------------------------------------------------------------------------
bool CStatsCrawl::ReadStatLine( statBlock_t *pStatBlock, KeyValues *pKeyValues )
{
	StatType type = GetStatType( pKeyValues->GetString( "type" ) );
	if ( type == STAT_COUNT )
		return false;

	statEntry_t stat;
	if ( !m_statCollection.GetGameStat( stat, type ) )
		return false;

	// Localize the stat value. The stat name was already handled outside this function.
	if ( stat.szValueString[0] == '#' )
	{
		g_pVGuiLocalize->ConstructString( pStatBlock->mainStat.wszStatValue, sizeof(pStatBlock->mainStat.wszStatValue), g_pVGuiLocalize->Find( stat.szValueString ), 0 );
	}
	else
	{
		g_pVGuiLocalize->ConvertANSIToUnicode( stat.szValueString, pStatBlock->mainStat.wszStatValue, sizeof( pStatBlock->mainStat.wszStatValue ) );
	}

	// Special case to mark suvivors as deceased
	switch( type )
	{
	case STAT_PLAYER_ZOEY:
	case STAT_PLAYER_BILL:
	case STAT_PLAYER_FRANCIS:
	case STAT_PLAYER_LOUIS:
		if ( !stat.players[0].bIsActive )
		{
			wchar_t wszPlayerName[64];
			wcsncpy( wszPlayerName, pStatBlock->mainStat.wszStatValue, sizeof( wszPlayerName ) / sizeof( wchar_t ) );
			g_pVGuiLocalize->ConstructString( pStatBlock->mainStat.wszStatValue, sizeof(pStatBlock->mainStat.wszStatValue), L"%s1 (%s2)", 2, wszPlayerName, g_pVGuiLocalize->Find( "#L4D_Deceased" ) );
		}
		if ( stat.players[0].bIsLocalPlayer )
		{
			pStatBlock->mainStat.color = m_localTextColor;
		}
		break;
	}

	pStatBlock->mainStat.iStatValueStringWidth = GetStringPixelWidth( pStatBlock->mainStat.wszStatValue, GetFontForStyle( pStatBlock->iStyle ) ); 

	return true;
}

//-----------------------------------------------------------------------------
// Parse a stat block from the template script - a block is typically used to 
// display a stat name on the left, with a column of player names and scores on the right
//-----------------------------------------------------------------------------
bool CStatsCrawl::ReadStatBlock( statBlock_t *pStatBlock, KeyValues *pKeyValues )
{
	// Make sure this is a recognized stat type
	StatType type = GetStatType( pKeyValues->GetString( "type" ) );
	if ( type == STAT_COUNT )
		return false;
	
	statEntry_t stat;
	if ( !m_statCollection.GetTeamStat( stat, type ) )
		return false;

	// Custom format string for displaying the player scores
	const char *pFormat = pKeyValues->GetString( "format", "%d" );

	pStatBlock->cPlayers = MIN( pKeyValues->GetInt( "numplayers" ), stat.cPlayers );
	for ( int i = 0; i < pStatBlock->cPlayers; ++i )
	{
		statLine_t &player = pStatBlock->players[i];
		player.color = stat.players[i].bIsLocalPlayer ? m_localTextColor : m_textColor;

		if ( stat.players[i].bIsBot && !stat.players[i].bIsPlaceholder )
		{
			wchar_t *pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( stat.players[i].character ) );
			if ( pLocalizedName )
			{
				g_pVGuiLocalize->ConstructString( player.wszStatName, sizeof( player.wszStatName ), L"%s1", 1, pLocalizedName );
			}
			else
			{
				g_pVGuiLocalize->ConvertANSIToUnicode( stat.players[i].szName, player.wszStatName, sizeof( player.wszStatName ) );
			}
		}
		else
		{
			g_pVGuiLocalize->ConvertANSIToUnicode( stat.players[i].szName, player.wszStatName, sizeof( player.wszStatName ) );
		}

		g_pVGuiLocalize->ConvertANSIToUnicode( CFmtStr( pFormat, stat.players[i].nStatValue ), player.wszStatValue, sizeof( player.wszStatValue ) );
		vgui::HFont hFont = GetFontForStyle( pStatBlock->iStyle );
		player.iStatNameStringWidth = GetStringPixelWidth( player.wszStatName, hFont ); 
		player.iStatValueStringWidth = GetStringPixelWidth( player.wszStatValue, hFont ); 
	}
	return true;
}

//-----------------------------------------------------------------------------
// Parse the entire stats crawl file, which contains localization keys and formating info
//-----------------------------------------------------------------------------
void CStatsCrawl::ReadStatsTemplate( KeyValues *pKeyValue )
{
	if ( pKeyValue == NULL )
	{
		Assert( !"CStatsCrawl couldn't be initialized!" );
		return;
	}

	KeyValues *pKVNames = pKeyValue->GetFirstSubKey();
	while ( pKVNames )
	{
		statBlock_t statBlock;
	
		// Localize the stat name
		const char *pTitle = pKVNames->GetString( "title" );
		if ( pTitle[0] == '#' )
		{
			g_pVGuiLocalize->ConstructString( statBlock.mainStat.wszStatName, sizeof(statBlock.mainStat.wszStatName), g_pVGuiLocalize->Find( pTitle ), 0 );
		}
		else
		{
			g_pVGuiLocalize->ConvertANSIToUnicode( pTitle, statBlock.mainStat.wszStatName, sizeof( statBlock.mainStat.wszStatName ) );
		}

		// Set base properties
		statBlock.mainStat.color = m_textColor;
		statBlock.iStyle = FindOrCreateStyle( pKVNames->GetString( "font", "OuttroStatsCrawl" ) );
		vgui::HFont hFont = GetFontForStyle( statBlock.iStyle );
		statBlock.mainStat.iStatNameStringWidth = GetStringPixelWidth( statBlock.mainStat.wszStatName, hFont ); 

		// Special parsing based on the type of stat we're looking at
		bool bSuccess = true;
		const char *pKeyName = pKVNames->GetName();
		if ( !V_stricmp( "statline", pKeyName ) )
		{
			bSuccess = ReadStatLine( &statBlock, pKVNames );
		}
		else if ( !V_stricmp( "statblock", pKeyName ) )
		{
			bSuccess = ReadStatBlock( &statBlock, pKVNames );
		}
		else
		{
			// It's a header or a blank line. Either way, we just use the stat title and center it
			statBlock.mainStat.wszStatValue[0] = 0;
			statBlock.mainStat.iStatValueStringWidth = 0;
			statBlock.cPlayers = 0;
		}

		if ( bSuccess )
		{
			m_StatsList.AddToTail( statBlock );
		}

		pKVNames = pKVNames->GetNextKey();
	}

	// Add the hilarious tag line!
	statEntry_t stat;
	m_statCollection.GetTeamStat( stat, STAT_TOTAL_INFECTED_KILLED );

	// Add up the total infected killed across all players
	unsigned int totalKilled = 0;
	for ( int i = 0; i < stat.cPlayers; ++i )
	{
		totalKilled += stat.players[i].nStatValue;
	}

	// Set base properties
	statBlock_t statBlock;
	statBlock.mainStat.color = m_textColor;
	statBlock.iStyle = FindOrCreateStyle( "OuttroStatsCrawl" );

	// Convert the kills into a formatted string (This will only support up to 999 trillion zombies killed)
	char szKilled[16];
	char szKilledFormat[21];

	V_snprintf( szKilled, sizeof( szKilled ), "%d", totalKilled );

	// Add in some friendly commas
	int destIndex = 0;
	int digits = V_strlen( szKilled );
	for ( int srcIndex = 0; srcIndex < digits; ++srcIndex )
	{
		int diff = digits - srcIndex;
		if ( destIndex > 0 && (diff % 3) == 0 )
		{
			szKilledFormat[destIndex++] = ',';
		}

		szKilledFormat[destIndex++] = szKilled[srcIndex];
	}
	szKilledFormat[destIndex] = 0;

	wchar_t wszKilled[16];
	g_pVGuiLocalize->ConvertANSIToUnicode( szKilledFormat, wszKilled, sizeof( wszKilled ) );
	g_pVGuiLocalize->ConstructString( statBlock.mainStat.wszStatName, sizeof(statBlock.mainStat.wszStatName), g_pVGuiLocalize->Find( "#L4D_Stat_Tagline" ), 1, wszKilled );
	statBlock.mainStat.iStatNameStringWidth = GetStringPixelWidth( statBlock.mainStat.wszStatName, GetFontForStyle( statBlock.iStyle ) ); 

	m_StatsList.AddToTail( statBlock );
}

//-----------------------------------------------------------------------------
// Parse a single credit line, such as an employee name
//-----------------------------------------------------------------------------
void CStatsCrawl::ReadCredits( KeyValues *pKeyValue )
{
	if ( pKeyValue == NULL )
	{
		Assert( !"CStatsCrawl couldn't be initialized!" );
		return;
	}

	KeyValues *pKVNames = pKeyValue->GetFirstSubKey();
	while ( pKVNames )
	{
		// Set base properties
		statBlock_t statBlock;
		statBlock.mainStat.color = m_textColor;

		// Get the credit name and font
		const char *pName = pKVNames->GetName();
		if ( pName )
		{
			statBlock.iStyle = FindOrCreateStyle( pKVNames->GetString() );

			if ( pName[0] != '#' )
			{
				V_UTF8ToUnicode( pName, statBlock.mainStat.wszStatName, sizeof(statBlock.mainStat.wszStatName) );	
			}
			else
			{
				Q_wcsncpy( statBlock.mainStat.wszStatName, g_pVGuiLocalize->FindSafe( pName ), sizeof( statBlock.mainStat.wszStatName ) );
			}

			// Cache the string width
			statBlock.mainStat.iStatNameStringWidth = GetStringPixelWidth( statBlock.mainStat.wszStatName, GetFontForStyle( statBlock.iStyle ) ); 

			m_StatsList.AddToTail( statBlock );
		}
		pKVNames = pKVNames->GetNextKey();
	}
}

//-----------------------------------------------------------------------------
void CStatsCrawl::ReadParams( KeyValues *pKeyValue )
{
	if ( pKeyValue == NULL )
	{
		Assert( !"StatsCrawl couldn't be initialized!" );
		return;
	}

	m_flTitleFadeStartTime = pKeyValue->GetFloat( "titlefadestarttime", 0.f );
	m_flTitleFadeinTime = pKeyValue->GetFloat( "titlefadeintime", 3.f );
	m_flTitleVisibleTime = pKeyValue->GetFloat( "titlevisibletime", 3.f );
	m_flTitleFadeoutTime = pKeyValue->GetFloat( "titlefadeouttime", 8.f );
	m_flMaxTitleAlpha = pKeyValue->GetFloat( "maxtitlealpha", 255.f );
	m_flBackgroundFadeinTime = pKeyValue->GetFloat( "backgroundfadeintime", 3.f );
	m_flSkippableTime = pKeyValue->GetFloat( "skippabletime", 8.f );

	m_flScrollDelay = pKeyValue->GetFloat( "scrolldelay", 0 );
	m_flScrollTime = pKeyValue->GetFloat( "scrolltime", 57 );
	m_flSeparation = pKeyValue->GetFloat( "separation", 5 );
	m_textColor = pKeyValue->GetColor( "textcolor", Color( 255, 0, 0, 255 ) );
	m_localTextColor = pKeyValue->GetColor( "localtextcolor", Color( 255, 0, 0, 255 ) );

	V_strncpy( m_szImageName, pKeyValue->GetString( "image" ), sizeof( m_szImageName ) );
}

//-----------------------------------------------------------------------------
void CStatsCrawl::PrepareTitle( void )
{
	m_titleAlpha = 0;
	m_flLogoDesiredLength = m_flTitleVisibleTime;
	m_flFadeTime = gpGlobals->curtime + m_flTitleFadeStartTime;
	m_iLogoState = TITLE_PREFADE;
	m_flSkippableTime = gpGlobals->curtime + m_flSkippableTime;

	if ( m_iImageID == -1 )
	{
		m_iImageID = vgui::surface()->CreateNewTextureID();
	}

	if ( m_iRollType == ROLL_STATS || m_iRollType == ROLL_LATE_JOIN_LOGO )
	{
		// Find out which mission art to load
		if ( KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo() )
		{
			if ( char const *szOuttroImage = pMissionInfo->GetString( "OuttroImage", NULL ) )
			{
				V_strncpy( m_szImageName, szOuttroImage, sizeof( m_szImageName ) );
			}
		}
	}

	vgui::surface()->DrawSetTextureFile( m_iImageID, m_szImageName, false, false );
}

//-----------------------------------------------------------------------------
void CStatsCrawl::PrepareContent( void )
{
	Clear();

	// fill the screen
	vgui::surface()->GetScreenSize( m_screenWide, m_screenTall );

	const char *pScriptFilename = ( m_iRollType == ROLL_STATS ) ? STATS_CRAWL_FILE : CREDITS_FILE;

	KeyValues *pKV = new KeyValues( "StatsCrawlScript" );
	if ( !pKV->LoadFromFile( filesystem, pScriptFilename, "GAME" ) )
	{
		pKV->deleteThis();

		Assert( !"CStatsCrawl couldn't be initialized!" );
		return;
	}

	// Read the script parameters
	KeyValues *pKVSubkey = pKV->FindKey( "Params" );
	ReadParams( pKVSubkey );

	pKVSubkey = pKV->FindKey( "OuttroTemplate" );
	if ( m_iRollType == ROLL_STATS )
	{
		// This gathers all game stat data for the entire mission, survivor team only
		m_statCollection.Init( STAT_RANGE_MISSION, TEAM_SURVIVOR );
		PrepareMemorial();
#ifndef _DEMO
		PrepareCast();
		ReadStatsTemplate( pKVSubkey );
#endif
		m_textAlpha = 0;
	}
	else if ( m_iRollType == ROLL_CREDITS )
	{
		ReadCredits( pKVSubkey );
		m_BackgroundAlpha = 255;
		m_textAlpha = 255;
	}
	pKV->deleteThis();

	PrepareTitle();
	
	m_flBackgroundFadeTime = gpGlobals->curtime + m_flBackgroundFadeinTime;
	m_flScrollStartTime = gpGlobals->curtime + m_flScrollDelay;

	if ( m_StatsList.Count() == 0 )
		return;

	vgui::surface()->PrecacheFontCharacters( m_hSkipLabelFont, NULL );
	vgui::surface()->PrecacheFontCharacters( m_hButtonFont, L"A" );

	if ( m_iRollType == ROLL_CREDITS )
	{
		// Precache the characters for the fonts we're using in the stats crawl
		vgui::surface()->PrecacheFontCharacters( m_hCreditsCrawlFont, NULL );
	}
	else
	{
		// Precache the characters for the fonts we're using in the stats crawl
		vgui::surface()->PrecacheFontCharacters( m_hStatsCrawlUnderlineFont, NULL );
		vgui::surface()->PrecacheFontCharacters( m_hStatsCrawlFont, NULL );
	}

	SetActive( true );
	SetVisible( true );

	InitStatBlockYPositions( false );
}

void CStatsCrawl::InitStatBlockYPositions( bool bRecalc )
{
	vgui::HFont hPrimaryFont;
	
	if ( m_iRollType == ROLL_CREDITS )
	{
		hPrimaryFont = m_hCreditsCrawlFont;
	}
	else
	{
		hPrimaryFont = m_hStatsCrawlFont;
	}

	int iFontTall = vgui::surface()->GetFontTall( hPrimaryFont );
	int iHeight = m_screenTall;

	if ( bRecalc )
	{
		// had a scheme change called mid-stream. Try to set up the y positions
		// to approximate where they would be from naturally scrolling

		float flTotalHeight = m_flTotalHeightInScreenHeights * m_screenTall;
		float flScrollDistPerSecond = flTotalHeight / m_flScrollTime;
		float flDeltaTime = ( gpGlobals->curtime - m_flScrollStartTime );

		iHeight -= (int)( flScrollDistPerSecond * flDeltaTime );
	}

	// Initialize the y position of each stat entry
	for ( int i = 0; i < m_StatsList.Count(); i++ )
	{
		statLine_t *pStat = &m_StatsList[i].mainStat;

		if ( pStat == NULL || pStat->bPresetYPos )
			continue;

		pStat->flYPos = iHeight;
		pStat->bActive = false;

		if ( !m_StatsList[i].cPlayers )
		{
			iHeight += iFontTall + m_flSeparation;
		}

		for ( int j = 0; j < m_StatsList[i].cPlayers; ++j )
		{
			statLine_t *pSubCredit = &m_StatsList[i].players[j];
			if ( pSubCredit == NULL )
				continue;

			pSubCredit->flYPos = iHeight;
			pSubCredit->bActive = false;

			iHeight += iFontTall + m_flSeparation;
		}
	}

	m_flTotalHeightInScreenHeights = iHeight / m_screenTall;
}

//-----------------------------------------------------------------------------
int CStatsCrawl::GetStringPixelWidth( wchar_t *pString, vgui::HFont hFont )
{
	if ( !pString )
		return 0;
	
	int iWidth, iHeight;
	vgui::surface()->GetTextSize( hFont, pString, iWidth, iHeight );
	return iWidth;
}

//-----------------------------------------------------------------------------
// Draw a single stat line, consisting of a name and a value
//-----------------------------------------------------------------------------
void CStatsCrawl::DrawStatLine( statLine_t *pStatLine, eStatAlignment align, int offset )
{	
	int iStatNameWidth = pStatLine->iStatNameStringWidth; 
	int iStatValueWidth = pStatLine->iStatValueStringWidth;

	int textPos = 0;
	switch( align )
	{
	case STAT_ALIGN_LEFT:
	case STAT_ALIGN_SPLIT:
		textPos = ( m_screenWide / 2 ) - iStatNameWidth - HALF_GUTTER;
		break;

	case STAT_ALIGN_CENTER:
		textPos = ( m_screenWide - iStatNameWidth ) / 2;
		break;

	case STAT_ALIGN_RIGHT:
		textPos = ( m_screenWide / 2 ) + HALF_GUTTER + iStatValueWidth + STAT_VALUE_GAP;
		break;
	}
	textPos += offset;

	pStatLine->color[3] = m_textAlpha;
	vgui::surface()->DrawSetTextColor( pStatLine->color );
	vgui::surface()->DrawSetTextPos( textPos, pStatLine->flYPos );
	vgui::surface()->DrawUnicodeString( pStatLine->wszStatName );

	if ( pStatLine->wszStatValue[0] )
	{
		switch( align )
		{
		case STAT_ALIGN_SPLIT:
		case STAT_ALIGN_RIGHT:
			textPos = ( m_screenWide / 2 ) + HALF_GUTTER;
			break;

		case STAT_ALIGN_LEFT:
		case STAT_ALIGN_CENTER:
			Warning( "Unsupported stat alignment\n" );
			break;
		}
		textPos += offset;

		vgui::surface()->DrawSetTextPos( textPos, pStatLine->flYPos );
		vgui::surface()->DrawUnicodeString( pStatLine->wszStatValue );
	}
}

//-----------------------------------------------------------------------------
void CStatsCrawl::DrawStatBlock( statBlock_t *pStatBlock, bool bLastStatLine )
{
	statLine_t *pStat = &pStatBlock->mainStat;
	vgui::HFont hFont = GetFontForStyle( pStatBlock->iStyle );

	int iFontTall = vgui::surface()->GetFontTall( hFont );

	if ( pStat->flYPos < -iFontTall ||  pStat->flYPos > m_screenTall )
	{
		pStat->bActive = false;
	}
	else
	{
		pStat->bActive = true;
	}

	float flTotalHeight = m_flTotalHeightInScreenHeights * m_screenTall;
	float flScrollDist = flTotalHeight / m_flScrollTime;

	float flDeltaTime = ( gpGlobals->curtime - m_flScrollStartTime );
	if ( flDeltaTime < 2.f )
	{
		flScrollDist = RemapValClamped( flDeltaTime, 0, 2.f, 0, flScrollDist );
	}

	//Last one stays on screen and fades out
	if ( bLastStatLine )
	{
		if ( m_bLastOneInPlace == false )
		{
			if ( m_bScrolling )
			{
				pStat->flYPos -= gpGlobals->frametime * flScrollDist;
			}
	
			if ( (int)pStat->flYPos + ( iFontTall / 2 ) <= m_screenTall / 2 )
			{
				m_bLastOneInPlace = true;
				
				if ( m_iRollType == ROLL_CREDITS )
				{
					// Fade in the title image now
					m_flFadeTime = gpGlobals->curtime;
				}
				else
				{
					// 360 certification requires that we not hold a static image too long.
					m_flFadeTime = gpGlobals->curtime + 5.f;
				}
			}
		}
		else
		{
			if ( m_flFadeTime <= gpGlobals->curtime )
			{
				if ( m_textAlpha > 0 )
				{
					m_textAlpha -= gpGlobals->frametime * ( m_flScrollTime * 2 );
					if ( m_textAlpha < 0 )
					{
						m_textAlpha = 0;
					}
					pStat->color[3] = m_textAlpha;

					if ( m_textAlpha == 0 )
					{
						pStat->bActive = false;
						engine->ClientCmd( "outtro_stats_done" );
						return;
					}
				}
			}
		}
	}
	else
	{
		if ( m_bScrolling )
		{
			float fScrollAmt = gpGlobals->frametime * flScrollDist;
			pStat->flYPos -= fScrollAmt;

			for ( int i = 0; i < pStatBlock->cPlayers; ++i )
			{
				statLine_t *pStatLine = &pStatBlock->players[i];
				pStatLine->flYPos -= fScrollAmt;
			}
		}
	}
	
	if ( pStat->bActive == false && !pStatBlock->cPlayers )
		 return;
		
	vgui::surface()->DrawSetTextFont( hFont );

	// The main stat includes the stat name and possibly a single value or player list.
	eStatAlignment align = STAT_ALIGN_SPLIT;
	if ( !pStatBlock->mainStat.wszStatValue[0] )
	{
		if ( pStatBlock->cPlayers )
		{
			// name to the left, player list will be to the right
			align = STAT_ALIGN_LEFT;
		}
		else
		{
			// no player list or value, just draw centered
			align = STAT_ALIGN_CENTER;
		}
	}

	DrawStatLine( &pStatBlock->mainStat, align );

	// Calculate the widest value so we can right-align them
	int maxWidth = 0;
	for ( int i = 0; i < pStatBlock->cPlayers; ++i )
	{
		maxWidth = MAX( maxWidth, pStatBlock->players[i].iStatValueStringWidth );
	}

	for ( int i = 0; i < pStatBlock->cPlayers; ++i )
	{
		statLine_t *pStatLine = &pStatBlock->players[i];

		// All sub-credits draw to the right
		int offset = maxWidth - pStatLine->iStatValueStringWidth;
		DrawStatLine( pStatLine, STAT_ALIGN_RIGHT, offset );
	}
}

//-----------------------------------------------------------------------------
void CStatsCrawl::Paint( void )
{
	if ( m_BackgroundAlpha < 255 )
	{
		float flDeltaTime = ( m_flBackgroundFadeTime - gpGlobals->curtime );
		m_BackgroundAlpha = MAX( 0, RemapValClamped( flDeltaTime, m_flBackgroundFadeinTime, 0, -128, 255 ) );
		m_textAlpha = MAX( 0, RemapValClamped( flDeltaTime, m_flBackgroundFadeinTime, 0, -128, 255 ) );
	}
	vgui::surface()->DrawSetColor( 0, 0, 0, m_BackgroundAlpha );
	vgui::surface()->DrawFilledRect( 0, 0, m_screenWide, m_screenTall );

	DrawTitle();

	if ( !m_bScrolling && m_flScrollStartTime < gpGlobals->curtime )
	{
		m_bScrolling = true;
	}

	if ( m_StatsList.Count() == 0 )
		 return;

	for ( int i = 0; i < m_StatsList.Count(); i++ )
	{
		statBlock_t *pStatBlock = &m_StatsList[i];

		if ( pStatBlock == NULL )
			 continue;

		bool bLast = (i == m_StatsList.Count()-1);
		DrawStatBlock( pStatBlock, bLast );
	}

	if ( m_iRollType == ROLL_STATS )
	{
		DrawSkipLabels();
	}
}

//-----------------------------------------------------------------------------
void CStatsCrawl::DrawTitle( void )
{
	if( m_iLogoState == TITLE_FADEOFF )
	{
		return;
	}

	switch( m_iLogoState )
	{
		case TITLE_PREFADE:
		{
			if ( m_flFadeTime <= gpGlobals->curtime )
			{
				m_iLogoState = TITLE_FADEIN;
				m_flFadeTime = gpGlobals->curtime + m_flTitleFadeinTime;
			}
			break;
		}
		case TITLE_FADEIN:
		{
			float flDeltaTime = ( m_flFadeTime - gpGlobals->curtime );

			m_titleAlpha = MAX( 0, RemapValClamped( flDeltaTime, m_flTitleFadeinTime, 0, -128, m_flMaxTitleAlpha ) );

			if ( flDeltaTime <= 0.0f )
			{
				m_iLogoState = TITLE_FADEHOLD;
				m_flFadeTime = gpGlobals->curtime + m_flLogoDesiredLength;
			}

			break;
		}

		case TITLE_FADEHOLD:
		{
			if ( m_flFadeTime <= gpGlobals->curtime )
			{
				m_iLogoState = TITLE_FADEOUT;
				m_flFadeTime = gpGlobals->curtime + m_flTitleFadeoutTime;
			}
			break;
		}

		case TITLE_FADEOUT:
		{
			float flDeltaTime = ( m_flFadeTime - gpGlobals->curtime );

			m_titleAlpha = RemapValClamped( flDeltaTime, 0.0f, m_flTitleFadeoutTime, 0, m_flMaxTitleAlpha );

			if ( flDeltaTime <= 0.0f )
			{
				m_iLogoState = TITLE_FADEOFF;
			}

			break;
		}
	}

	if ( m_iRollType == ROLL_LATE_JOIN_LOGO )
		m_titleAlpha = 255;
				
	vgui::surface()->DrawSetColor( 255, 255, 255, m_titleAlpha );
	vgui::surface()->DrawSetTexture( m_iImageID );

	int iImageWide, iImageTall;
	vgui::surface()->DrawGetTextureSize( m_iImageID, iImageWide, iImageTall );

	// Scale down the image if it ends up too big to fit the screen
	if ( iImageWide > m_screenWide * 0.8f )
	{
		float ratio = (m_screenWide * 0.8f) / iImageWide;
		iImageWide *= ratio;
		iImageTall *= ratio;
	}

	int left = ( m_screenWide - iImageWide ) >> 1;
	int top = ( m_screenTall - iImageTall ) >> 1;

	vgui::surface()->DrawTexturedRect( left, top, left + iImageWide, top + iImageTall );
}

//-----------------------------------------------------------------------------
void CStatsCrawl::MsgFunc_StatsCrawlMsg( bf_read &msg )
{
	// check we aren't already rolling the stats
	if ( m_iRollType == ROLL_STATS )
		return;

	m_iRollType = ROLL_STATS;
	PrepareContent();

	m_pVoteBar->SetVisible( false );
	m_pVoteBar->SetVoteDetails( 0, 0, 0 );
}

//-----------------------------------------------------------------------------
void CStatsCrawl::MsgFunc_JoinLateMsg( bf_read &msg )
{
	m_iRollType = ROLL_LATE_JOIN_LOGO;
	m_flBackgroundFadeinTime = 0.0f;

	PrepareContent();

	SetActive( true );
	SetVisible( true );

	m_pVoteBar->SetVisible( false );
	m_pVoteBar->SetVoteDetails( 0, 0, 0 );
}


//-----------------------------------------------------------------------------
void CStatsCrawl::MsgFunc_CreditsMsg( bf_read &msg )
{
	m_iRollType = ROLL_CREDITS;
	PrepareContent();

	m_pVoteBar->SetVisible( false );
	m_pVoteBar->SetVoteDetails( 0, 0, 0 );
}

//-----------------------------------------------------------------------------
void CStatsCrawl::MsgFunc_StatsSkipState( bf_read &msg )
{
	int iSkips = msg.ReadByte();
	int iPlayers = msg.ReadByte();

	m_pVoteBar->SetVisible( iSkips > 0 );
	m_pVoteBar->SetVoteDetails( iSkips, 0, iPlayers );
}

//-----------------------------------------------------------------------------
void CStatsCrawl::DrawSkipLabels( void )
{
	// Pop in after a few seconds
	if ( gpGlobals->curtime < m_flSkippableTime )
		return;

#ifdef _DEMO
	return;
#endif

	int screenWide, screenTall;
	VGui_GetTrueScreenSize( screenWide, screenTall );

	int x = screenWide - m_iSkipLegendInsetX;
	int y = screenTall - m_iSkipLegendInsetY;

	vgui::surface()->DrawSetColor( 255, 255, 255, 255 );
	vgui::surface()->DrawSetTextFont( m_hSkipLabelFont );

	const wchar_t *pSkipText;

	int iRealPlayers = 0;

	for ( int i=1;i<=gpGlobals->maxClients;i++ )
	{
		C_BasePlayer *player = UTIL_PlayerByIndex( i );

		if ( player == NULL )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if( !g_PR->IsConnected( i ) )
			continue;

		if( player->IsBot() )
			continue;

		iRealPlayers++;
	}

	if ( iRealPlayers <= 1 )
	{
		if ( m_bSkippedStats )
			return;

		if ( IsX360() )
		{
			pSkipText = g_pVGuiLocalize->FindSafe( "#L4D360UI_ReturnToLobby" ); // "Return to Lobby"
		}
		else
		{
			pSkipText = g_pVGuiLocalize->FindSafe( "#L4D_vote_skip_outtro_pc_singleplayer" );
		}
	}
	else
	{
		if ( IsX360() )
		{
			pSkipText = g_pVGuiLocalize->FindSafe( "#L4D_vote_skip_outtro" );
		}
		else
		{
			pSkipText = g_pVGuiLocalize->FindSafe( "#L4D_vote_skip_outtro_pc" );
		}
	}

	int wide, tall;
	vgui::surface()->GetTextSize( m_hSkipLabelFont, pSkipText, wide, tall );

	x -= wide;

	vgui::surface()->DrawSetTextPos( x, y );	
	vgui::surface()->DrawUnicodeString( pSkipText );

#if defined( _X360 )

	y += tall / 2;

	vgui::surface()->GetTextSize( m_hButtonFont, L"A", wide, tall );

	x -= wide;
	x -= XRES(5);

	y -= tall / 2;	// center the 'A' button

	vgui::surface()->DrawSetColor( 255, 255, 255, 255 );
	vgui::surface()->DrawSetTextFont( m_hButtonFont );
	vgui::surface()->DrawSetTextPos( x, y );
	vgui::surface()->DrawUnicodeChar( 'A' );

#endif
}

//-----------------------------------------------------------------------------------------------------------------------------
int	CStatsCrawl::KeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	// not taking input yet
	if ( gpGlobals->curtime < m_flSkippableTime )
		return 1;

	switch( keynum )
	{
	case KEY_XBUTTON_A:
	case KEY_SPACE:
		{
#ifdef _DEMO
			return 0;
#endif
			DevMsg( "Player voted to skip outtro stats\n" );
			engine->ClientCmd( "SkipOuttro" );
			m_bSkippedStats = true;
		}
		return 0;

	default:
		break;
	}

	return 1;
}
