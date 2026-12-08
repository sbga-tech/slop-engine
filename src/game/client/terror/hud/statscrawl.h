// StatsCrawl.h
// Scroll player stats like movie credits when a mission is over
// Copyright (c) 2009 Turtle Rock Studios, Inc.

#ifndef STATS_CRAWL_H
#define STATS_CRAWL_H

#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/editablepanel.h"
#include "hudelement.h"
#include "statcollection.h"

class VoteBarPanel;

struct statLine_t
{
	statLine_t()
	{
		wszStatName[0] = 0;
		wszStatValue[0] = 0;
		iStatValueStringWidth = 0;
		iStatNameStringWidth = 0;
		flYPos = 0.f;
		bPresetYPos = false;
		bActive = false;
	}	

	wchar_t wszStatName[256];
	wchar_t wszStatValue[256];
	int iStatNameStringWidth;
	int iStatValueStringWidth;
	Color color;
	float flYPos;
	bool bPresetYPos;
	bool bActive;
};

struct statBlockStyle_t
{
	vgui::HFont hFont;
	char szFontName[32];
};

struct statBlock_t
{
	statBlock_t() : cPlayers( 0 ), iStyle( -1 ) {}
	statLine_t mainStat;
	statLine_t players[4];
	int iStyle;
	int cPlayers;
};

enum eStatAlignment
{
	STAT_ALIGN_LEFT,
	STAT_ALIGN_CENTER,
	STAT_ALIGN_RIGHT,
	STAT_ALIGN_SPLIT,
};

enum eRollType
{
	ROLL_NONE = -1,
	ROLL_STATS = 0,
	ROLL_CREDITS,
	ROLL_LATE_JOIN_LOGO, 
};

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
class CStatsCrawl : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CStatsCrawl, vgui::EditablePanel );

public:
	CStatsCrawl( const char *pElementName );
	virtual ~CStatsCrawl( void );

	virtual void Init( void );
	virtual void LevelInit( void );
	virtual void LevelShutdown( void );

	bool IsRollingCredits( void );

	void MsgFunc_CreditsMsg( bf_read &msg );
	void MsgFunc_StatsCrawlMsg( bf_read &msg );
	void MsgFunc_StatsSkipState( bf_read &msg );
	void MsgFunc_JoinLateMsg( bf_read &msg );

	virtual bool ShouldDraw( void ) 
	{ 
		return IsActive(); 
	}

	virtual int	KeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );

protected:
	virtual void Paint();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

private:

	void Clear();

	void ReadParams( KeyValues *pKeyValue );
	void ReadCredits( KeyValues *pKeyValue );
	void ReadStatsTemplate( KeyValues *pKeyValue );
	bool ReadStatBlock( statBlock_t *pStatBlock, KeyValues *pKeyValues );
	bool ReadStatLine( statBlock_t *pStatBlock, KeyValues *pKeyValues );

	void PrepareContent( void );
	void PrepareMemorial( void );
	void PrepareCast( void );
	void PrepareTitle( void );

	void DrawTitle( void );
	void DrawStatBlock( statBlock_t *pStatBlock, bool bLastCredit );
	void DrawStatLine( statLine_t *pStatLine, eStatAlignment align, int offset = 0 );
	void DrawStarringLabel( playerEntry_t &player );
	void DrawSkipLabels( void );

	int GetStringPixelWidth ( wchar_t *pString, vgui::HFont hFont );

	int FindOrCreateStyle( const char *pszFontName );
	vgui::HFont GetFontForStyle( int iStyle );
	CUtlVector< statBlockStyle_t > m_FontStyles;
	void InitStatBlockYPositions( bool bRecalc );

	CUtlVector< statBlock_t > m_StatsList;
	CStatCollection m_statCollection;

	int m_screenWide;
	int m_screenTall;
	char m_szImageName[64];

	int m_iImageID;

	float m_flTotalHeightInScreenHeights;

	Color m_textColor;
	Color m_localTextColor;

	float m_flScrollDelay;
	float m_flScrollStartTime;
	float m_flScrollTime;
	float m_flSeparation;
	float m_flFadeTime;
	float m_flBackgroundFadeTime;
	bool  m_bLastOneInPlace;
	bool  m_bScrolling;
	int   m_titleAlpha;
	int	  m_textAlpha;
	int	  m_BackgroundAlpha;

	float m_flTitleFadeStartTime;
	float m_flTitleFadeinTime;
	float m_flTitleVisibleTime;
	float m_flTitleFadeoutTime;
	float m_flMaxTitleAlpha;
	float m_flBackgroundFadeinTime;

	int	  m_iLogoState;
	int   m_iRollType;

	statEntry_t m_memorialStat;

	float m_flLogoDesiredLength;

	VoteBarPanel *m_pVoteBar;

	CPanelAnimationVar( vgui::HFont, m_hSkipLabelFont, "SkipLabelFont", "DefaultLarge" );
	CPanelAnimationVar( vgui::HFont, m_hButtonFont, "ButtonFont", "GameUIButtons" );

	CPanelAnimationVar( vgui::HFont, m_hStatsCrawlFont, "StatsCrawlFont", "OuttroStatsCrawl" );
	CPanelAnimationVar( vgui::HFont, m_hStatsCrawlUnderlineFont, "StatsCrawlUnderlineFont", "OuttroStatsCrawlUnderline" );

	CPanelAnimationVar( vgui::HFont, m_hCreditsCrawlFont, "CreditsCrawlFont", "Credits" );

	CPanelAnimationVarAliasType( int, m_iVoteBoxInsetX, "vote_bot_inset_x", "100", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iVoteBoxInsetY, "vote_bot_inset_y", "100", "proportional_int" );

	CPanelAnimationVarAliasType( int, m_iSkipLegendInsetX, "skip_legend_inset_x", "10", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iSkipLegendInsetY, "skip_legend_inset_y", "10", "proportional_int" );

	bool m_bSkippedStats;
	float m_flSkippableTime;
};

extern CStatsCrawl *g_pStatsCrawlPanel;

#endif // STATS_CRAWL_H
