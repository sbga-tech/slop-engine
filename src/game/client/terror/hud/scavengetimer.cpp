//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Display times and scores for scavenge mode
//
//=============================================================================//

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "vgui/ilocalize.h"
#include "terrorgamerules.h"
#include "vgui/isurface.h"
#include "vgui/ivgui.h"
#include "vgui_controls/animationcontroller.h"
#include "vgui_controls/label.h"
#include "game_controls/iconpanel.h"
#include "clientterrorplayerresource.h"
#include "fmtstr.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
class CHudScavengeTimer : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudScavengeTimer, vgui::EditablePanel );

public:
	CHudScavengeTimer( const char *pElementName );
	virtual void Init( void );
	virtual void LevelInit( void );
	virtual bool ShouldDraw( void );
	virtual void FireGameEvent( IGameEvent *event );
	virtual void OnTick( void );
	
protected:
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void PerformLayout();
	
private:
	void	SetCurrentTime( float flTime );
	void	SetCurrentScore( int nScore );
	void	SetScoreToBeat( int nScoreToBeat );
	void	SetScavengeItemsRemaining( int nItemsRemaining );

	void	OnCurrentTimeChanged( void );
	void	OnCurrentScoreChanged( void );
	void	OnScoreToBeatChanged( void );
	void	OnScavengeItemsRemainingChanged( void );

	void	OnTimerStarted( void );
	void	OnTimeAdded( void );
	void	OnOvertimeStarted( void );
	void	OnOvertimeEnded( void );
	void	OnRoundEnd( void );

	void	OnZeroTimeWithinRange( void );
	void	OnZeroTimeReached( void );

	float	m_flCurrentTime;
	int		m_nCurrentScore;
	int		m_nScoreToBeat;

	int		m_nScavengeItemsRemaining;

	bool	m_bIsZeroTimeWithinRange;
	bool	m_bInOvertime;

	// This changes frequently, so cache off the pointer
	vgui::Label *m_pCurrentTimeDigits;
	vgui::Label *m_pScoreToBeatDigits;
	vgui::Label *m_pScoreToBeatLabel;

	CPanelAnimationVar( vgui::HFont, m_hNumberFont, "NumberFont", "HudNumbers" );
	CPanelAnimationVar( int, m_nTimerYPosAlive, "TimerYPosAlive", "30" );
	CPanelAnimationVar( int, m_nTimerYPosDead, "TimerYPosDead", "80" );
};

//Precahce the sound effects
PRECACHE_REGISTER_BEGIN( GLOBAL, PrecacheScavengeSounds )
PRECACHE_REGISTER_END()

DECLARE_HUDELEMENT_FLAGS( CHudScavengeTimer, HUDELEMENT_SS_FULLSCREEN_ONLY );

ConVar hud_scavenge_timer_warning_range( "hud_scavenge_timer_warning_range", "10" );


//--------------------------------------------------------------------------------------------------------
// Helper to split a float time into minutes:seconds:hundredths
//--------------------------------------------------------------------------------------------------------
static void SetLabelWithFormattedTime( vgui::Label *pLabel, float flTime )
{
	if ( pLabel )
	{
		int nWholePart = (int)floorf( flTime );
		int nFraction = (int)floorf( ( flTime - nWholePart + 0.005f ) * 100 );
		if ( nFraction > 99 )
		{
			++nWholePart;
			nFraction = 0;
		}
		int nMinutes = nWholePart / 60;
		int nSeconds = nWholePart % 60;

		pLabel->SetText( CFmtStr( "%02d:%02d.%02d", nMinutes, nSeconds, nFraction ) );
	}
}


//--------------------------------------------------------------------------------------------------------
// HUD element to show round time and score during a scavenge round
//--------------------------------------------------------------------------------------------------------
CHudScavengeTimer::CHudScavengeTimer( const char *pElementName ) : BaseClass( NULL, "HudScavengeTimer" ), CHudElement( pElementName )
{
	vgui::Panel *pParent = GetFullscreenClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( 0 );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	CEG_PROTECT_VIRTUAL( CHudScavengeTimer_ApplySchemeSettings );

	LoadControlSettings( "Resource/UI/HUD/HudScavengeTimer.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	SetFgColor( GetSchemeColor( "FgColor", pScheme ) );
	SetBgColor( GetSchemeColor( "BgColor", pScheme ) );

	// Precache critical font characters, dampens severity of these runtime hitches
	wchar_t *pCommonChars = L"0123456789:";
	vgui::surface()->PrecacheFontCharacters( m_hNumberFont, pCommonChars );

	m_pCurrentTimeDigits = dynamic_cast< vgui::Label* >( FindChildByName( "CurrentScavengeTimeDigits" ) );
	m_pScoreToBeatDigits = dynamic_cast< vgui::Label* >( FindChildByName( "ScoreToBeatDigits" ) );
	m_pScoreToBeatLabel = dynamic_cast< vgui::Label* >( FindChildByName( "ScoreToBeatLabel" ) );

	LevelInit();
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::PerformLayout( void )
{
	BaseClass::PerformLayout();
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::Init( void )
{
	ListenForGameEvent( "round_start" );
	ListenForGameEvent( "round_end" );
	ListenForGameEvent( "scavenge_round_start" );
	ListenForGameEvent( "begin_scavenge_overtime" );
	ListenForGameEvent( "player_connect_full" );
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::LevelInit( void )
{
	int nScoreToBeat = TerrorGameRules() ? TerrorGameRules()->GetScavengeTeamScore( TEAM_ZOMBIE ) : 0;
	SetScoreToBeat( nScoreToBeat );

	CEG_PROTECT_VIRTUAL( CHudScavengeTimer_LevelInit );

	m_flCurrentTime	= -1;
	m_nCurrentScore = -1;
	m_nScoreToBeat = -1;
	m_nScavengeItemsRemaining = 0;
	m_bIsZeroTimeWithinRange = false;

	if ( m_bInOvertime )
	{
		OnOvertimeEnded();
	}
}

//--------------------------------------------------------------------------------------------------------
bool CHudScavengeTimer::ShouldDraw( void )
{
	return CTerrorGameRules::IsScavengeMode() && TerrorGameRules() && !TerrorGameRules()->IsInIntro();
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::FireGameEvent( IGameEvent *event )
{
	const char *eventname = event->GetName();
	if ( !eventname || !eventname[0] )
		return;

	if ( !Q_stricmp( "round_start", eventname ) )
	{
		InvalidateLayout( true, true );
	}
	else if ( !Q_stricmp( "round_end", eventname ) )
	{
		OnRoundEnd();
	}
	else if ( !Q_stricmp( "scavenge_round_start", eventname ) )
	{
		OnTimerStarted();
	}
	else if ( !Q_stricmp( "begin_scavenge_overtime", eventname ) )
	{
		OnOvertimeStarted();
	}
	else if ( !Q_stricmp( "player_connect_full", eventname ) )
	{
		int userid = event->GetInt( "userid" );
		C_BasePlayer *player = UTIL_PlayerByUserId( userid );
		if ( player && player->IsLocalPlayer( player ) )
		{
			InvalidateLayout( true, true );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnTick( void )
{
	if ( !CTerrorGameRules::IsScavengeMode() )
		return;

	float flCurrentTime = 0.f;
	if ( TerrorGameRules() )
	{
		flCurrentTime = TerrorGameRules()->GetRemainingAccumulatedTime();

		if ( m_pScoreToBeatDigits && m_pScoreToBeatLabel )
		{
			bool bEnabled = TerrorGameRules()->InSecondHalfOfRound();
			m_pScoreToBeatLabel->SetEnabled( bEnabled );
			m_pScoreToBeatDigits->SetEnabled( bEnabled );
		}
	}

	if ( !m_bIsZeroTimeWithinRange )
	{
		if ( flCurrentTime && flCurrentTime <= hud_scavenge_timer_warning_range.GetFloat() )
		{
			// The current time is now x seconds away from zero
			OnZeroTimeWithinRange();
		}
	}
	else
	{
		if ( flCurrentTime <= 0.f )
		{
			// We've reached the target time
			OnZeroTimeReached();
		}
	}

	SetCurrentTime( flCurrentTime );

	// Always show the score of the survivor team
	int nCurrentScore = TerrorGameRules() ? TerrorGameRules()->GetScavengeTeamScore( TEAM_SURVIVOR ) : 0;
	SetCurrentScore( nCurrentScore );

	int nScoreToBeat = TerrorGameRules() ? TerrorGameRules()->GetScavengeTeamScore( TEAM_ZOMBIE ) : 0;
	SetScoreToBeat( nScoreToBeat );

	int nScavengeItemsRemaining = TerrorGameRules() ? TerrorGameRules()->GetScavengeItemsRemaining() : 0;
	SetScavengeItemsRemaining( nScavengeItemsRemaining + nCurrentScore );
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::SetCurrentTime( float flNewTime )
{
	if ( flNewTime != m_flCurrentTime )
	{
		if ( flNewTime > m_flCurrentTime && TerrorGameRules() && TerrorGameRules()->IsCurrentRoundActive() )
		{
			// Adding to the timer
			OnTimeAdded();
		}

		m_flCurrentTime = flNewTime;
		OnCurrentTimeChanged();
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::SetCurrentScore( int nNewScore )
{
	if ( nNewScore != m_nCurrentScore )
	{
		m_nCurrentScore = nNewScore;
		OnCurrentScoreChanged();
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::SetScoreToBeat( int nNewScore )
{
	if ( nNewScore != m_nScoreToBeat )
	{
		m_nScoreToBeat = nNewScore;
		OnScoreToBeatChanged();
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::SetScavengeItemsRemaining( int nItemsRemaining )
{
	if ( nItemsRemaining != m_nScavengeItemsRemaining )
	{
		m_nScavengeItemsRemaining = nItemsRemaining;
		OnScavengeItemsRemainingChanged();
	}
}


//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnCurrentTimeChanged( void )
{
	// Update the current time display with the new current time
	SetLabelWithFormattedTime( m_pCurrentTimeDigits, m_flCurrentTime );

	int nSeconds = (int)floorf( m_flCurrentTime ) % 60;

	static int nPreviousSeconds = 0;
	if ( m_bIsZeroTimeWithinRange && nSeconds != nPreviousSeconds )
	{
		// Flash the timer every second when we're within range of the target time
		GetFullscreenClientMode()->GetViewportAnimationController()->StartAnimationSequence( "FlashCurrentScavengeTime" );

		// Play an exciting sound
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Survival.countdown" );

		nPreviousSeconds = nSeconds;
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnCurrentScoreChanged( void )
{
	SetControlString( "CurrentScoreDigits", CFmtStr( "%d", m_nCurrentScore ) );

	if ( m_nCurrentScore != 0 )
	{
		if ( ShouldDraw() )
		{
			// Play an exciting sound
			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Scavenge.point_scored" );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnScoreToBeatChanged( void )
{
	SetControlString( "ScoreToBeatDigits", CFmtStr( "%d", m_nScoreToBeat ) );
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnScavengeItemsRemainingChanged( void )
{
	SetControlString( "ItemsRemainingDigits", CFmtStr( "%d", m_nScavengeItemsRemaining ) );
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnTimerStarted( void )
{
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnTimeAdded( void )
{
	m_bIsZeroTimeWithinRange = false;
	if ( m_bInOvertime )
	{
		OnOvertimeEnded();
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnOvertimeStarted( void )
{
	m_bInOvertime = true;
	GetFullscreenClientMode()->GetViewportAnimationController()->StartAnimationSequence( "StartScavengeOvertime" );
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnOvertimeEnded( void )
{
	m_bInOvertime = false;
	GetFullscreenClientMode()->GetViewportAnimationController()->StartAnimationSequence( "EndScavengeOvertime" );
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnRoundEnd( void )
{
	if ( m_bInOvertime )
	{
		OnOvertimeEnded();
	}
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnZeroTimeWithinRange( void )
{
	m_bIsZeroTimeWithinRange = true;
}

//--------------------------------------------------------------------------------------------------------
void CHudScavengeTimer::OnZeroTimeReached( void )
{
	m_bIsZeroTimeWithinRange = false;

	// Play an exciting sound
	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Scavenge.zero_time" );
}
