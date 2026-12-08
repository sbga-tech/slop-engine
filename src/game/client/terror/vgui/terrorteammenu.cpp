//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "terrorteammenu.h"
#include "backgroundpanel.h"
#include <convar.h>
#include "hud.h" // for gengfuncs
#include "c_cs_player.h"
#include "cs_gamerules.h"
#include <vgui_controls/imagepanel.h>
#include "hud/healthpanel.h"
#include <vgui_controls/button.h>
#include <vgui/ilocalize.h>
#include "vgui_avatarimage.h"
#include "survivorbot/survivorbotclient.h"
#include "clientterrorplayerresource.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


using namespace vgui;


//--------------------------------------------------------------------------------------------------------
AvailableSurvivorCollector::AvailableSurvivorCollector()
{
	for ( int i=0; i<NUM_SURVIVOR_CHARACTERS; ++i )
	{
		m_empty.AddToTail( (SurvivorCharacterType)i );
	}

	C_TerrorPlayerResource *pr = TerrorPlayerResource();
	if ( pr )
	{
		for ( int i=0; i<=MAX_PLAYERS; ++i )
		{
			if ( pr->IsConnected( i ) && pr->GetTeam( i ) == TEAM_SURVIVOR )
			{
				SurvivorCharacterType character = pr->GetCharacter( i );
				m_empty.FindAndRemove( character );

				if ( pr->IsFakePlayer( i ) )
				{
					m_bots.AddToTail( character );
				}
				else
				{
					m_players.AddToTail( character );
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
AvailableInfectedCollector::AvailableInfectedCollector()
{
	m_empty = 4;

	if ( g_PR )
	{
		for ( int i=0; i<=MAX_PLAYERS; ++i )
		{
			if ( g_PR->IsConnected( i ) && g_PR->GetTeam( i ) == TEAM_ZOMBIE )
			{
				// We can push the PZ team over 4 players including bots - they'll leave the team when they die
				if ( !g_PR->IsFakePlayer( i ) )
				{
					--m_empty;
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
CTerrorTeamMenu::CTerrorTeamMenu( IViewPort *pViewPort ) : BaseClass( pViewPort, PANEL_TEAM )
{
}


//--------------------------------------------------------------------------------------------------------
CTerrorTeamMenu::~CTerrorTeamMenu()
{
}


//--------------------------------------------------------------------------------------------------------
void CTerrorTeamMenu::OnCommand( const char *command )
{
	CEG_PROTECT_VIRTUAL( CTerrorTeamMenu_OnCommand );

	if ( Q_stricmp( command, "survivor" ) == 0 )
	{
		Close();
		engine->ClientCmd( "jointeam Survivor\n" );
		return;
	}

	if ( Q_stricmp( command, "infected" ) == 0 )
	{
		Close();
		engine->ClientCmd( "jointeam Infected\n" );
		return;
	}

	BaseClass::OnCommand(command);
}


//--------------------------------------------------------------------------------------------------------
void CTerrorTeamMenu::OnThink( void )
{
	AvailableSurvivorCollector survivorTeam;
	ForEachTransitioningPlayer( survivorTeam );

	AvailableInfectedCollector infectedTeam;
	ForEachTransitioningPlayer( infectedTeam );

	bool bSurvivorTeamFull = survivorTeam.IsTeamFull();
	bool bInfectedTeamFull = infectedTeam.IsTeamFull();

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( localPlayer )
	{
		int iTeam = localPlayer->GetTeamNumber();

		if ( iTeam == TEAM_SURVIVOR )
			bSurvivorTeamFull = false;
		else if ( iTeam == TEAM_ZOMBIE )
			bInfectedTeamFull = false;
	}

	bool bSwitchAllowed = true;
	if ( TerrorPlayerResource() )
	{
		int rule = TerrorPlayerResource()->GetTeamSwitchRule( localPlayer->entindex() );
		if ( rule == SWITCH_DENIED_EXCEEDS_LIMIT )
		{
			SetControlString( "noswitchlabel", "#L4D_spectator_team_change_limit" );
			bSwitchAllowed = false;
		}
		else if ( rule == SWITCH_DENIED_WAITING_FOR_PLAYERS )
		{
			SetControlString( "noswitchlabel", "#L4D_spectator_waiting_for_players" );
			bSwitchAllowed = false;
		}
		else if ( rule == SWITCH_DENIED_TEAM_ON_TEAM_GAME )
		{
			SetControlString( "noswitchlabel", "#L4D_spectator_team_on_team_game" );
			bSwitchAllowed = false;
		}
	}

	SetControlVisible( "survivorbutton", !bSurvivorTeamFull && bSwitchAllowed );
	SetControlVisible( "survivorbackground", !bSurvivorTeamFull && bSwitchAllowed );
	SetControlVisible( "survivorfulllabel", bSurvivorTeamFull && bSwitchAllowed );
	SetControlVisible( "survivorfullbackground", bSurvivorTeamFull && bSwitchAllowed );

	SetControlVisible( "infectedbutton", !bInfectedTeamFull && bSwitchAllowed );
	SetControlVisible( "infectedbackground", !bInfectedTeamFull && bSwitchAllowed );
	SetControlVisible( "infectedfulllabel", bInfectedTeamFull && bSwitchAllowed );
	SetControlVisible( "infectedfullbackground", bInfectedTeamFull && bSwitchAllowed );

	SetControlVisible( "fulltitle", bSwitchAllowed );
	SetControlVisible( "noswitchlabel", !bSwitchAllowed );
	SetControlVisible( "noswitchtitle", !bSwitchAllowed );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorTeamMenu::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings("Resource/UI/TeamMenu.res");
	BaseClass::ApplySchemeSettings( pScheme );
}


//--------------------------------------------------------------------------------------------------------
class CSurvivorTeamPlayerPanel : public vgui::EditablePanel
{
private:
	DECLARE_CLASS_SIMPLE( CSurvivorTeamPlayerPanel, vgui::EditablePanel );
	SurvivorCharacterType m_character;
	enum
	{
		SLOT_INVALID = -1,
		SLOT_EMPTY,
		SLOT_BOT,
		SLOT_HUMAN,
	} m_survivorType;

public:
	CSurvivorTeamPlayerPanel( vgui::Panel *parent, const char *name );

	virtual void OnKeyCodePressed( vgui::KeyCode code );

	virtual void OnThink( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void SetSurvivor( SurvivorCharacterType character );

};


//--------------------------------------------------------------------------------------------------------
CSurvivorTeamPlayerPanel::CSurvivorTeamPlayerPanel( vgui::Panel *parent, const char *name ) : EditablePanel( parent, name )
{
	m_character = INVALID_SURVIVOR_CHARACTER;
}

void CSurvivorTeamPlayerPanel::OnKeyCodePressed(vgui::KeyCode code)
{
	if( IsX360() )
	{
		vgui::Panel *parent = GetParent();

		switch( code )
		{
		case KEY_XBUTTON_A:
			{
				if( parent )
				{
					parent->OnCommand( SurvivorCharacterName( m_character ) );
				}
			}
			break;
		case KEY_XBUTTON_B:
			{
				if( parent )
				{
					GetParent()->OnCommand( "close" );
				}
			}
			break;
		default:
			BaseClass::OnKeyCodePressed( code );
			break;
		}
	}
	else
	{
		BaseClass::OnKeyCodePressed( code );
	}
}

//--------------------------------------------------------------------------------------------------------
void CSurvivorTeamPlayerPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings(pScheme);

	// No background
	SetPaintBackgroundType( 0 );
	SetPaintBackgroundEnabled( false );

	// Force a reload of the panel data
	m_survivorType = SLOT_INVALID;
}

//--------------------------------------------------------------------------------------------------------
void CSurvivorTeamPlayerPanel::SetSurvivor( SurvivorCharacterType character )
{
	m_character = character;
	m_survivorType = SLOT_INVALID;
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorTeamPlayerPanel::OnThink( void )
{	
	C_TerrorPlayer *player = C_TerrorPlayer::GetPlayerByCharacter( m_character );
	C_TransitioningPlayer *transitioningPlayer = player ? NULL : C_TransitioningPlayer::GetPlayerByCharacter( m_character );
	const char *playerName = "";
	int health = 0;
	int healthBuffer = 0;
	int maxHealth = 100;
	bool isGoingToDie = false;
	bool isIncapacitated = false;
	bool isAlive = false;

	//X360
	Color highlightColor, normalColor, humanHighlightColor, humanNormalColor;

	if( IsX360() )
	{
		vgui::IScheme *scheme = vgui::scheme()->GetIScheme( GetScheme() );
		Assert( scheme );

		humanHighlightColor = highlightColor = scheme->GetColor("DarkRed", Color(128, 0, 0, 255) );
		humanNormalColor = normalColor = scheme->GetColor("DarkGray", Color(128, 0, 0, 255) );
		//lower opacity
		humanHighlightColor[3] = 55;
		humanNormalColor[3] = 55;
	}



	// TODO: allow taking over survivor bots
	C_SurvivorBot *bot = dynamic_cast< C_SurvivorBot * >( player );
	bool isBot = (bot != NULL);
	int botSpectatorUserID = ( bot ) ? bot->GetHumanSpectatorUserID() : 0;

	int survivorType = SLOT_EMPTY;
	if ( player )
	{
		if ( isBot )
		{
			survivorType = SLOT_BOT;
		}
		else
		{
			survivorType = SLOT_HUMAN;
		}
		health = player->GetHealth();
		healthBuffer = player->GetHealthBuffer();
		maxHealth = player->GetMaxHealth();
		isGoingToDie = player->IsGoingToDie();
		isIncapacitated = player->IsIncapacitated();
		playerName = player->GetPlayerName();
		isAlive = player->IsAlive();
	}
	else if ( transitioningPlayer )
	{
		survivorType = SLOT_HUMAN;
		health = transitioningPlayer->GetHealth();
		healthBuffer = transitioningPlayer->GetHealthBuffer();
		maxHealth = transitioningPlayer->GetMaxHealth();
		isGoingToDie = transitioningPlayer->IsGoingToDie();
		isIncapacitated = transitioningPlayer->IsIncapacitated();
		playerName = transitioningPlayer->GetPlayerName();
		isAlive = transitioningPlayer->IsAlive();
	}

	wchar_t unicodePlayerName[128];
	g_pVGuiLocalize->ConvertANSIToUnicode( playerName, unicodePlayerName, sizeof( unicodePlayerName ) );

	if ( survivorType == SLOT_EMPTY )
	{
		if ( m_survivorType != SLOT_EMPTY )
		{
			LoadControlSettings("Resource/UI/SurvivorTeamMenuAvailable.res");
		}

		m_survivorType = SLOT_EMPTY;
	}
	else
	{
		if ( survivorType == SLOT_BOT && m_survivorType != SLOT_BOT )
		{
			LoadControlSettings("Resource/UI/SurvivorTeamMenuBot.res");
		}
		else if ( survivorType == SLOT_HUMAN && m_survivorType != SLOT_HUMAN )
		{
			LoadControlSettings("Resource/UI/SurvivorTeamMenuHuman.res");
		}

		if ( survivorType == SLOT_BOT )
		{
			m_survivorType = SLOT_BOT;

			wchar_t *formatStr = g_pVGuiLocalize->Find( "#L4D_s_team_join_state_bot" );
			if ( formatStr )
			{
				wchar text[128];
				g_pVGuiLocalize->ConstructString( text, sizeof( text ), formatStr, 1, unicodePlayerName );
				SetControlString( "name", text );
			}
		}
		else
		{
			m_survivorType = SLOT_HUMAN;

			if( IsX360() )
			{
				highlightColor = humanHighlightColor;
				normalColor = humanNormalColor;
			}

			CAvatarImagePanel *avatarPanel = dynamic_cast< CAvatarImagePanel * >( FindChildByName( "avatar" ) );
			if ( avatarPanel )
			{
				if ( player )
				{
					avatarPanel->SetPlayer( player );
				}
			}

			if ( player )
			{
				SetControlString( "name", playerName );

				// TODO: get total time this survivor has played L4D
				int hoursPlayed = 0;
				if ( hoursPlayed == 1 )
				{
					SetControlString( "TimePlayed", "#L4D_s_team_join_hour_played" );
				}
				else
				{
					wchar_t *formatStr = g_pVGuiLocalize->Find( "#L4D_s_team_join_hours_played" );
					if ( formatStr )
					{
						wchar_t unicodeHours[16];
						_snwprintf ( unicodeHours, sizeof( unicodeHours ) / sizeof( wchar_t ), L"%d", hoursPlayed );

						wchar text[128];
						g_pVGuiLocalize->ConstructString( text, sizeof( text ), formatStr, 1, unicodeHours );
						SetControlString( "TimePlayed", text );
					}
				}
			}
			else
			{
				wchar_t *formatStr = g_pVGuiLocalize->Find( "#L4D_s_team_join_state_loading" );
				if ( formatStr )
				{
					wchar text[128];
					g_pVGuiLocalize->ConstructString( text, sizeof( text ), formatStr, 1, unicodePlayerName );
					SetControlString( "name", text );
				}
			}
		}
	}

	vgui::ImagePanel *headPanel = dynamic_cast< vgui::ImagePanel * >( FindChildByName( "head" ) );
	if ( headPanel )
	{

		if ( m_survivorType == SLOT_HUMAN )
		{
			headPanel->SetDrawColor( Color( 128, 128, 128, 255 ) );
		}
		else
		{
			headPanel->SetDrawColor( Color( 255, 255, 255, 255 ) );
		}

		headPanel->SetImage( GetCharacterImage( m_character ) );
	}

	HealthPanel *healthPanel = dynamic_cast< HealthPanel * >( FindChildByName( "health" ) );
	if ( healthPanel )
	{
		healthPanel->UpdateHealth( (isAlive) ? health : 0, (isAlive) ? healthBuffer : 0, maxHealth, isGoingToDie, isIncapacitated, false );
	}

	// Disable Select button for bots who are being spectated by others
	bool canSelect = botSpectatorUserID <= 0 && GetParent();
	Button *button = dynamic_cast< Button * >( FindChildByName( "select" ) );
	if ( button )
	{
		if( IsX360() )
		{
			//we do not use the buttons in the x360 version
			button->SetVisible( false );
		}
		else
		{
			button->AddActionSignalTarget( GetVParent() );
			button->SetCommand( SurvivorCharacterName( m_character ) );

			if ( !canSelect )
			{
				if ( button->IsVisible() )
				{
					button->SetVisible( false );
				}
			}
			else if ( !button->IsVisible() )
			{
				button->SetVisible( true );
			}
		}
	}

	if( IsX360() )
	{
		vgui::ImagePanel *panel = dynamic_cast< vgui::ImagePanel* >( FindChildByName( "Background" ) );
		if( panel )
		{
			if( HasFocus() )
			{	
				panel->SetDrawColor( highlightColor );
			}
			else
			{
				panel->SetDrawColor( normalColor );
			}
		}
	}


}

//--------------------------------------------------------------------------------------------------------
CSurvivorTeamMenu::CSurvivorTeamMenu( IViewPort *pViewPort, const char *name ) : CTerrorViewportPanel( pViewPort, name )
{
	for ( int i=0; i<NUM_SURVIVOR_CHARACTERS; ++i )
	{
		m_survivors[i] = new CSurvivorTeamPlayerPanel( this, VarArgs( "SurvivorPanel%d", i+1 ) );
	}
}


//--------------------------------------------------------------------------------------------------------
CSurvivorTeamMenu::~CSurvivorTeamMenu()
{

}


//--------------------------------------------------------------------------------------------------------
void CSurvivorTeamMenu::ApplySchemeSettings(IScheme *pScheme)
{
	LoadControlSettings("Resource/UI/SurvivorTeamMenu.res");

#ifdef _X360
		m_survivors[0]->NavigateTo();
#endif


	BaseClass::ApplySchemeSettings(pScheme);

	// No background
	SetPaintBackgroundType( 0 );
	SetPaintBackgroundEnabled( false );
}

//--------------------------------------------------------------------------------------------------------
void CSurvivorTeamMenu::Update( void )
{
	InvalidateLayout( true, true );

	for ( int i=0; i<NUM_SURVIVOR_CHARACTERS; ++i )
	{
		m_survivors[i]->SetSurvivor( (SurvivorCharacterType)i );
	}
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorTeamMenu::OnCommand( const char *command )
{
	if ( GetCharacterFromName( command ) != INVALID_SURVIVOR_CHARACTER )
	{
		engine->ClientCmd( VarArgs( "jointeam Survivor %s\n", command ) );
		return;
	}

	if ( FStrEq( command, "spectate" ) )
	{
		engine->ClientCmd( "jointeam Spectator\n" );
		Close();
		return;
	}

	BaseClass::OnCommand( command );
}


//--------------------------------------------------------------------------------------------------------
CInfectedTeamMenu::CInfectedTeamMenu( IViewPort *pViewPort, const char *name ) : CTerrorViewportPanel( pViewPort, name )
{
}


//--------------------------------------------------------------------------------------------------------
CInfectedTeamMenu::~CInfectedTeamMenu()
{
}


//--------------------------------------------------------------------------------------------------------
void CInfectedTeamMenu::ApplySchemeSettings(IScheme *pScheme)
{
	LoadControlSettings("Resource/UI/InfectedTeamMenu.res");
	BaseClass::ApplySchemeSettings(pScheme);
}


//--------------------------------------------------------------------------------------------------------
void CInfectedTeamMenu::SetData( KeyValues *data )
{
	int teamNumber = data->GetInt( "teamNumber" );
	if ( teamNumber == TEAM_SURVIVOR )
	{
		SetControlString( "FullTitle", "#L4D_s_team_full_title" );
		SetControlString( "FullLabel", "#L4D_s_team_full_subtitle" );
	}
	else
	{
		SetControlString( "FullTitle", "#L4D_pz_team_full_title" );
		SetControlString( "FullLabel", "#L4D_pz_team_full_subtitle" );
	}
}


//--------------------------------------------------------------------------------------------------------
void CInfectedTeamMenu::OnCommand( const char *command )
{
	if ( FStrEq( command, "infected" ) )
	{
		engine->ClientCmd( "jointeam Infected\n" );
		return;
	}

	if ( FStrEq( command, "spectate" ) )
	{
		engine->ClientCmd( "jointeam Spectator\n" );
		Close();
		return;
	}

	BaseClass::OnCommand( command );
}

//--------------------------------------------------------------------------------------------------------
