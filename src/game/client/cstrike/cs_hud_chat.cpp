//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#include "cbase.h"
#include "hud_radar.h"
#include "cs_hud_chat.h"
#include "c_cs_player.h"
#include "c_cs_playerresource.h"
#include "hud_macros.h"
#include "text_message.h"
#include "vguicenterprint.h"
#include "vgui/ilocalize.h"
#include "engine/ienginesound.h"
#include "radio_status.h"
#include "cstrike/bot/shared_util.h"
#include "ihudlcd.h"
// TERROR:
#include "terrorshared.h"
#include "iclientmode.h"
#include "clientterrorplayer.h"
#include "vgui/iinput.h"
#include "zombiecolors.h"
#include "terrorclientmode.h"
#include "vgui_controls/animationcontroller.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

DECLARE_HUDELEMENT_FLAGS( CHudChat, HUDELEMENT_SS_FULLSCREEN_ONLY );

DECLARE_HUD_MESSAGE( CHudChat, RadioText );
DECLARE_HUD_MESSAGE( CHudChat, SayText );
DECLARE_HUD_MESSAGE( CHudChat, SayText2 );
DECLARE_HUD_MESSAGE( CHudChat, TextMsg );
DECLARE_HUD_MESSAGE( CHudChat, RawAudio );


//=====================
//CHudChatLine
//=====================

CHudChatLine::CHudChatLine( vgui::Panel *parent, const char *panelName ) : CBaseHudChatLine( parent, panelName )
{
	m_text = NULL;
}

void CHudChatLine::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );
}

//=====================
//CHudChatInputLine
//=====================

void CHudChatInputLine::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	vgui::HFont hFont = pScheme->GetFont( "ChatFont" );

	m_pPrompt->SetFont( hFont );
	m_pInput->SetFont( hFont );

	m_pInput->SetFgColor( pScheme->GetColor( "Chat.TypingText", pScheme->GetColor( "Panel.FgColor", Color( 255, 255, 255, 255 ) ) ) );
}

//=====================
//CHudChat
//=====================

CHudChat::CHudChat( const char *pElementName ) : BaseClass( pElementName )
{
	m_keyStateLabel = new vgui::Label( this, "KeyStateLabel", "" );
}

void CHudChat::CreateChatInputLine( void )
{
	m_pChatInput = new CHudChatInputLine( this, "ChatInputLine" );
	m_pChatInput->SetVisible( false );
}

void CHudChat::CreateChatLines( void )
{
	m_ChatLine = new CHudChatLine( this, "ChatLine1" );
	m_ChatLine->SetVisible( false );		
}

void CHudChat::Init( void )
{
	BaseClass::Init();

	HOOK_HUD_MESSAGE( CHudChat, RadioText );
	HOOK_HUD_MESSAGE( CHudChat, SayText );
	HOOK_HUD_MESSAGE( CHudChat, SayText2 );
	HOOK_HUD_MESSAGE( CHudChat, TextMsg );
	HOOK_HUD_MESSAGE( CHudChat, RawAudio );
}

//-----------------------------------------------------------------------------
// Purpose: Overrides base reset to not cancel chat at round restart
//-----------------------------------------------------------------------------
void CHudChat::Reset( void )
{
	if ( GetClientMode() && GetClientMode()->GetViewportAnimationController() )
	{
		GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "ResetChatPosition" );
	}
}

void CHudChat::OnTick( void )
{
	BaseClass::OnTick();

	if ( IsConsole() )
	{
		// not used
		return;
	}

	if ( !GetMessageMode() )
	{
		m_keyStateLabel->SetVisible( false );
	}
	else
	{
		m_keyStateLabel->SetVisible( true );

		bool isAltPressed = vgui::input()->IsKeyDown( KEY_LALT ) || vgui::input()->IsKeyDown( KEY_RALT );
		bool isControlPressed = vgui::input()->IsKeyDown( KEY_LCONTROL ) || vgui::input()->IsKeyDown( KEY_RCONTROL );

		if ( isAltPressed && isControlPressed )
		{
			m_keyStateLabel->SetText( L"[CTRL+ALT]" );
		}
		else if ( isAltPressed )
		{
			m_keyStateLabel->SetText( L"[ALT]" );
		}
		else if ( isControlPressed )
		{
			m_keyStateLabel->SetText( L"[CTRL]" );
		}
		else
		{
			m_keyStateLabel->SetText( L"" );
		}
	}
}

void CHudChat::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_chatColor = Color( ZOMBIE_COLOR_NORMAL );

	m_keyStateLabel->SetBgColor( Color( 0, 0, 0, 0 ) );

	if ( IsConsole() )
	{
		// not used
		m_keyStateLabel->SetVisible( false );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Saves and restores in-progress chat across transition changelevels
//-----------------------------------------------------------------------------
static int s_savedMessageMode = MM_NONE;
static wchar_t s_savedChatInput[128] = L"";

void CHudChat::SaveChatState( void )
{
	if ( !IsConsole() )
	{
		s_savedMessageMode = GetMessageMode();
		if ( s_savedMessageMode != MM_NONE )
		{
			m_pChatInput->GetMessageText( s_savedChatInput, sizeof( s_savedChatInput ) );
		}
	}

	StopMessageMode( false );
	SetVisible( false );
}

void CHudChat::TransitionRestore( void )
{
	if ( IsConsole() )
	{
		// not used
		return;
	}

	// restore in-progress chat
	if ( s_savedMessageMode != MM_NONE )
	{
		StartMessageMode( s_savedMessageMode );
		m_pChatInput->SetEntry( s_savedChatInput );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Reads in a player's Radio text from the server
//-----------------------------------------------------------------------------
void CHudChat::MsgFunc_RadioText( bf_read &msg )
{
	// TERROR: hack to get ChatFont back
	if ( GetChatHistory() )
	{
		GetChatHistory()->SetFont( vgui::scheme()->GetIScheme( GetScheme() )->GetFont( "ChatFont", false ) );
	}

	int msg_dest = msg.ReadByte();
	msg_dest = msg_dest;
	int client = msg.ReadByte();

	wchar_t szBuf[6][128];
	wchar_t *msg_text = ReadLocalizedString( msg, szBuf[0], sizeof( szBuf[0] ), false );

	// keep reading strings and using C format strings for subsituting the strings into the localised text string
	ReadChatTextString ( msg, szBuf[1], sizeof( szBuf[1] ) );		// player name
	ReadLocalizedString( msg, szBuf[2], sizeof( szBuf[2] ), true );	// location
	ReadLocalizedString( msg, szBuf[3], sizeof( szBuf[3] ), true );	// radio text
	ReadLocalizedString( msg, szBuf[4], sizeof( szBuf[4] ), true );	// unused :(

	g_pVGuiLocalize->ConstructString( szBuf[5], sizeof( szBuf[5] ), msg_text, 4, szBuf[1], szBuf[2], szBuf[3], szBuf[4] );

	char ansiString[512];
	g_pVGuiLocalize->ConvertUnicodeToANSI( ConvertCRtoNL( szBuf[5] ), ansiString, sizeof( ansiString ) );
	ChatPrintf( client, CHAT_FILTER_TEAMCHANGE, "%s", ansiString );

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "HudChat.Message" );
}

//-----------------------------------------------------------------------------
// Purpose: Reads in a player's Chat text from the server
//-----------------------------------------------------------------------------
void CHudChat::MsgFunc_SayText2( bf_read &msg )
{
	// Got message during connection
	if ( !g_PR )
		return;

	int client = msg.ReadByte();
	bool bWantsToChat = msg.ReadByte() ? true : false;

	wchar_t szBuf[6][256];
	char untranslated_msg_text[256];
	wchar_t *msg_text = ReadLocalizedString( msg, szBuf[0], sizeof( szBuf[0] ), false, untranslated_msg_text, sizeof( untranslated_msg_text ) );

	// keep reading strings and using C format strings for subsituting the strings into the localised text string
	ReadChatTextString ( msg, szBuf[1], sizeof( szBuf[1] ) );		// player name
	ReadChatTextString ( msg, szBuf[2], sizeof( szBuf[2] ), true );		// chat text
	ReadLocalizedString( msg, szBuf[3], sizeof( szBuf[3] ), true );	// location
	ReadLocalizedString( msg, szBuf[4], sizeof( szBuf[4] ), true );	// unused :(

	g_pVGuiLocalize->ConstructString( szBuf[5], sizeof( szBuf[5] ), msg_text, 4, szBuf[1], szBuf[2], szBuf[3], szBuf[4] );

	char ansiString[512];
	g_pVGuiLocalize->ConvertUnicodeToANSI( ConvertCRtoNL( szBuf[5] ), ansiString, sizeof( ansiString ) );

#ifndef TERROR
	// flash speaking player dot
	if ( client > 0 )
		Radar_FlashPlayer( client );
#endif

	if ( bWantsToChat )
	{
		int iFilter = CHAT_FILTER_NONE;

		if ( client > 0 && g_PR && (g_PR->GetTeam( client ) != g_PR->GetTeam( GetLocalPlayerIndex() )) )
		{
			iFilter = CHAT_FILTER_PUBLICCHAT;
		}

		// print raw chat text
		ChatPrintf( client, iFilter, "%s", ansiString );

		// TERROR: color console echo
		//Msg( "%s\n", RemoveColorMarkup(ansiString) );

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "HudChat.Message" );
	}
	else
	{
		// print raw chat text
		ChatPrintf( client, GetFilterForString( untranslated_msg_text), "%s", ansiString );
	}
}
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CHudChat::GetChatInputOffset( void )
{
	if ( m_pChatInput->IsVisible() )
	{
		return m_iFontHeight;
	}
	else
	{
		return 0;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Reads in an Audio message from the server (wav file to be played
//          via the player's voice, i.e. for bot chatter)
//-----------------------------------------------------------------------------
void CHudChat::MsgFunc_RawAudio( bf_read &msg )
{
#ifndef TERROR
	// TERROR: hack to get ChatFont back
	if ( GetChatHistory() )
	{
		GetChatHistory()->SetFont( vgui::scheme()->GetIScheme( GetScheme() )->GetFont( "ChatFont", false ) );
	}

	char szString[2048];
	int pitch = msg.ReadByte();
	int playerIndex = msg.ReadByte();
	float feedbackDuration = msg.ReadFloat();
	msg.ReadString( szString, sizeof(szString) );

	EmitSound_t ep;
	ep.m_nChannel = CHAN_VOICE;
	ep.m_pSoundName = szString;
	ep.m_flVolume = 1.0f;
	ep.m_SoundLevel = SNDLVL_NORM;
	ep.m_nPitch = pitch;

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, ep );

	if ( feedbackDuration > 0.0f )
	{
		//Flash them on the radar
		C_CSPlayer *pPlayer = static_cast<C_CSPlayer*>( cl_entitylist->GetEnt(playerIndex) );

		if ( pPlayer )
		{
			// Create the flashy above player's head
			RadioManager()->UpdateVoiceStatus( playerIndex, feedbackDuration );
		}
	}
#endif
}

//-----------------------------------------------------------------------------
extern Color g_ColorSurvivor;
extern Color g_ColorZombie;


//-----------------------------------------------------------------------------
Color GetClientColor( int clientIndex )
{
	if ( clientIndex == 0 ) // console msg
	{
		return g_ColorGreen;
	}
	else if( g_PR )
	{
		switch ( g_PR->GetTeam( clientIndex ) )
		{
			// TERROR: survivors get their own color
		case TEAM_SURVIVOR:
		case TEAM_L4D1_SURVIVOR:
			return g_ColorSurvivor;
		case TEAM_ZOMBIE:
			return g_ColorZombie;
		default:
			return g_ColorGrey;
		}
	}

	return g_ColorYellow;
}


//-----------------------------------------------------------------------------
Color CHudChat::GetClientColor( int clientIndex )
{
	return ::GetClientColor( clientIndex );
}


//-----------------------------------------------------------------------------
// TERROR:
Color GetColorForPlayer( int index )
{
	return GetClientColor( index );
} 


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
Color CHudChat::GetTextColorForClient( TextColor colorNum, int clientIndex )
{
	Color c;
	switch ( colorNum )
	{
	// TERROR:
	case COLOR_SURVIVOR:
		c = m_chatColor;
		break;

	case COLOR_ZOMBIE:
		c = m_chatColor;
		break;

	case COLOR_PLAYERNAME:
		c = GetClientColor( clientIndex );
		break;

	case COLOR_LOCATION:
		c = Color( 216, 146, 12, 255 );
		break;

	case COLOR_ACHIEVEMENT:
		{
			IScheme *pSourceScheme = scheme()->GetIScheme( scheme()->GetScheme( "SourceScheme" ) ); 
			if ( pSourceScheme )
			{
				c = pSourceScheme->GetColor( "SteamLightGreen", GetBgColor() );
			}
			else
			{
				c = m_chatColor;
			}
		}
		break;


	default:
		c = m_chatColor;
	}

	return Color( c[0], c[1], c[2], 255 );
}

int CHudChat::GetFilterForString( const char *pString )
{
	int iFilter = BaseClass::GetFilterForString( pString );

	if ( iFilter == CHAT_FILTER_NONE )
	{
		if ( !Q_stricmp( pString, "#CStrike_Name_Change" ) ) 
		{
			return CHAT_FILTER_NAMECHANGE;
		}
	}

	return iFilter;
}

