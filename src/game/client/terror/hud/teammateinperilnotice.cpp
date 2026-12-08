#include "cbase.h"
#include "teammateinperilnotice.h"
#include "iclientmode.h"
#include "iinput.h"
#include "clientterrorplayer.h"
#include "clientterrorplayerresource.h"
#include <vgui_controls/label.h>
#include <vgui/ilocalize.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

DECLARE_HUDELEMENT( CHudTeamMateInPerilNotice );

using namespace vgui;

#define PERIL_MESSAGE_SPACING 4

ConVar peril_notice_timer( "peril_notice_timer", "5.0", FCVAR_NONE );

//-----------------------------------------------------------------------------
CHudTeamMateInPerilNotice::CHudTeamMateInPerilNotice( const char *pElementName ): 
CHudElement( pElementName ), 
BaseClass( NULL, pElementName ),
m_lastPerilTime( 0.0f )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( HIDEHUD_PLAYERDEAD );

	m_lblPerilMessage = new Label( this, "lblPerilMessage", "#L4D_teammate_is_in_peril" );

	if ( IsX360() )
	{
		m_lbl360Use_Header = new Label( this, "lbl360Use_Header", "");
		m_lbl360Use_Button = new Label( this, "lbl360Use_Button", "X");
		m_lbl360Use_Footer = new Label( this, "lbl360Use_Footer", "");

		m_lblPerilUse = NULL;
	}
	else
	{
		m_lblPerilUse = new Label( this, "lblPerilButton", "" );
	}
}

//-----------------------------------------------------------------------------
CHudTeamMateInPerilNotice::~CHudTeamMateInPerilNotice()
{
	delete m_lblPerilMessage;

	if ( m_lblPerilUse != NULL ) 
		delete m_lblPerilUse;

	if ( m_lbl360Use_Header != NULL ) 
		delete m_lbl360Use_Header;

	if ( m_lbl360Use_Button != NULL ) 
		delete m_lbl360Use_Button;

	if ( m_lbl360Use_Footer != NULL ) 
		delete m_lbl360Use_Footer;
}

//-----------------------------------------------------------------------------
void CHudTeamMateInPerilNotice::Init( void )
{
	ListenForGameEvent( "tongue_grab" ); // victim
	ListenForGameEvent( "lunge_pounce" ); // victim
	ListenForGameEvent( "player_now_it" ); // userid
	ListenForGameEvent( "player_ledge_grab" ); // userid
	ListenForGameEvent( "player_incapacitated" ); // userid
}

//-----------------------------------------------------------------------------
bool CHudTeamMateInPerilNotice::ShouldDraw( void )
{
	if ( !CHudElement::ShouldDraw() )
		return false;

	static ConVarRef TeammateInFocusEnabled( "survivor_teammatefocus_enabled" );
	if ( !TeammateInFocusEnabled.GetBool() )
		return false;

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

	if ( !localPlayer || localPlayer->GetTeamNumber() != TEAM_SURVIVOR )
		return false;

	if ( Plat_FloatTime() < ( m_lastPerilTime + peril_notice_timer.GetFloat() ) )
		return true;

	return false;
}

//-----------------------------------------------------------------------------
void CHudTeamMateInPerilNotice::Paint( void )
{
	BaseClass::Paint();

	float noticeTimerHalf = peril_notice_timer.GetFloat() * 0.5f;
	float timeSinceNotice = Plat_FloatTime() - m_lastPerilTime;
	
	// make the images opaue for the first half of the timer, then fade linearly
	float alpha = 1.0f;
	if(timeSinceNotice > noticeTimerHalf)
		alpha -= (timeSinceNotice - noticeTimerHalf) / noticeTimerHalf;

	m_lblPerilMessage->SetAlpha(static_cast<int>(alpha * 255.0f));

	if ( IsX360() )
	{
		m_lbl360Use_Header->SetAlpha(static_cast<int>(alpha * 255.0f));
		m_lbl360Use_Button->SetAlpha(static_cast<int>(alpha * 255.0f));
		m_lbl360Use_Footer->SetAlpha(static_cast<int>(alpha * 255.0f));
	}
	else
	{
		m_lblPerilUse->SetAlpha(static_cast<int>(alpha * 255.0f));
	}
}

//-----------------------------------------------------------------------------
void CHudTeamMateInPerilNotice::FireGameEvent( IGameEvent *event )
{
	int victim = event->GetInt( "victim", -1 );
	int userid = event->GetInt( "userid", -1 );

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

	if ( localPlayer && localPlayer->GetTeamNumber() == TEAM_SURVIVOR )
	{
		int localPlayerId = localPlayer->GetUserID();

		// make sure this event is not ourself
		if ( victim != -1 )
		{
			// NOTE: this must be a nested if, otherwise it would fall through
			// to the userid test and generate a false positive
			if ( victim != localPlayerId )
			{
				m_lastPerilTime = Plat_FloatTime();
			}
		}
		else if ( userid != -1 && userid != localPlayerId )
		{
			m_lastPerilTime = Plat_FloatTime();
		}
	}
}

//-----------------------------------------------------------------------------
void CHudTeamMateInPerilNotice::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetPaintBackgroundEnabled( false );

	int screenWide, screenTall;
	GetHudSize( screenWide, screenTall );

	int msgWide, msgTall;
	m_lblPerilMessage->GetContentSize( msgWide, msgTall );

	wchar_t* useString = g_pVGuiLocalize->Find( "#L4D_teammate_is_in_peril_use" );

	wchar_t* useWord = g_pVGuiLocalize->Find( "#L4D_teammate_is_in_peril_use_word" );
	int useWordLen = useWord ? Q_wcslen( useWord ) : 0;

	wchar_t fullUseString[128];
	g_pVGuiLocalize->ConstructString( fullUseString, sizeof( fullUseString ), useString, 1, useWord );
	int fullUseStringLen = Q_wcslen( fullUseString );

	int maxWide = msgWide, maxTall = msgTall + PERIL_MESSAGE_SPACING;

	// Replace the 'USE' word in the localized string with a GameUIButtons label on the 360
	// we do this by looking for the 'word' in the message string that indicates which button
	// to press, we then create 3 labels from the previous 1 label. One label for the header,
	// one for the GameUIButtons 'X' and one label for the footer. This is required since each
	// letter of a string can not have its own font.
	if ( IsX360() )
	{
		IScheme* buttonSceheme = g_pVGuiSchemeManager->GetIScheme( g_pVGuiSchemeManager->GetScheme( "Tracker" ) );
		if ( buttonSceheme )
		{
			m_lbl360Use_Button->SetFont( buttonSceheme->GetFont( "GameUIButtons" ) );
		}

		int foundUseWord = 0;
		for ( ; foundUseWord < fullUseStringLen; ++foundUseWord )
		{
			if ( Q_memcmp( &fullUseString[foundUseWord], useWord, useWordLen ) == 0 )
			{
				break;
			}
		}

		if ( ( foundUseWord + useWordLen ) < fullUseStringLen )
		{
			wchar_t modifiedString[128];
			Q_wcsncpy( modifiedString, fullUseString, sizeof( modifiedString ) );

			modifiedString[foundUseWord] = L'\0';

			int useMsgWide = 0, useMsgTall = 0, wide = 0, tall = 0, x = 0, y = 0;

			m_lbl360Use_Header->SetText( modifiedString );
			m_lbl360Use_Header->GetContentSize( wide, tall );
			m_lbl360Use_Header->SetBounds( 0, 0, wide, tall );
			useMsgWide += wide;
			useMsgTall = tall;

			m_lbl360Use_Button->GetContentSize( wide, tall );
			m_lbl360Use_Button->SetBounds( 0, 0, wide, tall );
			useMsgWide += wide;
			useMsgTall = MAX( useMsgTall, tall );

			m_lbl360Use_Footer->SetText( &modifiedString[foundUseWord + useWordLen] );
			m_lbl360Use_Footer->GetContentSize( wide, tall );
			m_lbl360Use_Footer->SetBounds( 0, 0, wide, tall );
			useMsgWide += wide;
			useMsgTall = MAX( useMsgTall, tall );

			maxTall += useMsgTall;

			maxWide = MAX( maxWide, useMsgWide );

			x = ( maxWide / 2 ) - ( useMsgWide / 2 );
			y = msgTall + ( useMsgTall / 2 );
			m_lbl360Use_Header->SetPos( x, y - ( m_lbl360Use_Header->GetTall() / 2 ) );
			x += m_lbl360Use_Header->GetWide();

			m_lbl360Use_Button->SetPos( x, y - ( m_lbl360Use_Button->GetTall() / 2 ) );
			x += m_lbl360Use_Button->GetWide();

			m_lbl360Use_Footer->SetPos( x, y - ( m_lbl360Use_Footer->GetTall() / 2 ) );
		}
	}
	else // on the PC just use the localized string
	{
		int useMsgWide = 0, useMsgTall = 0, x = 0, y = 0;

		m_lblPerilUse->SetText( fullUseString );
		m_lblPerilUse->GetContentSize( useMsgWide, useMsgTall );

		maxTall += useMsgTall;

		maxWide = MAX( maxWide, useMsgWide );

		x = ( maxWide / 2 ) - ( useMsgWide / 2 );
		y = msgTall + ( useMsgTall / 2 );
		m_lblPerilUse->SetBounds( x, y, useMsgWide, useMsgTall );
	}

	m_lblPerilMessage->SetBounds( ( maxWide / 2 ) - ( msgWide / 2 ), 0, msgWide, msgTall );

	// use the yPos from the hudlayout.res
	int xPos, yPos;
	GetPos( xPos, yPos );
	xPos = ( screenWide / 2 ) - ( maxWide / 2 );
	SetBounds( xPos, yPos, maxWide, msgTall + maxTall );	
}