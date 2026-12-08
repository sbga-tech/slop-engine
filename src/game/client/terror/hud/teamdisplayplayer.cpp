// TeamDisplayPlayer.cpp
// Copyright (c) 2007 Turtle Rock Studios, Inc.

// cbase must be the first include file in a .cpp file!!!
#include "cbase.h"

#include "teamdisplayplayer.h"
#include "teamdisplay.h"

#include "clientterrorplayerresource.h"
#include "transitioningplayer.h"
#include <vgui_controls/controls.h>
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <vgui/ischeme.h>
#include <vgui/ivgui.h>
#include <vgui_controls/panel.h>
#include <vgui_controls/imagepanel.h>
#include "utlvector.h"
#include "terrorclient.h"
#include "fmtstr.h"
#include "voice_status.h"
#include "survivorbot/survivorbotclient.h"
#include "iconpanel.h"
#include "cdll_client_int.h"
#include "vguimatsurface/imatsystemsurface.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern Color ScaleColor( Color c, float percent );
extern void DrawBar( int x1, int y1, int x2, int y2, Color c, float percent );

#define AWARD_DISPLAY_TIME 5.0f
#define AWARD_INTERRUPT_OKAY 2.0f
#define AWARD_START_FADE 3.0f
#define AWARD_MIN_ALPHA 0
#define AWARD_SPEED_UP 0.5f
#define AWARD_MAX_INTERRUPT 4.0f

ConVar teamwork_event_fade_in_time( "teamwork_event_fade_in_time", "0.25" );
ConVar teamwork_event_fade_out_time( "teamwork_event_fade_out_time", "2.0" );
ConVar teamwork_event_display_time( "teamwork_event_display_time", "8.0" );
ConVar teamwork_event_min_interval( "teamwork_event_min_interval", "3.0" );

extern ConVar ZombieAwardDebug;
extern ConVar gameui_ingame_menu_active;

//--------------------------------------------------------------------------------------------------------
CTeammateVoicePanel::CTeammateVoicePanel( Panel *parent ) : vgui::Panel( parent, "Voice" )
{
	m_pVoiceIcon = NULL;
	m_clrIcon = Color(255,255,255,255);
}


//--------------------------------------------------------------------------------------------------------
void CTeammateVoicePanel::ApplySettings( KeyValues *inResourceData )
{
	m_pVoiceIcon = HudIcons().GetIcon( inResourceData->GetString( "voice_icon", "" ) );
	BaseClass::ApplySettings( inResourceData );
}


//--------------------------------------------------------------------------------------------------------
void CTeammateVoicePanel::Paint( void )
{
	if( !m_pVoiceIcon )
		return;

	int x, y, w, h;
	GetBounds( x, y, w, h );
	m_pVoiceIcon->DrawSelf( 0, 0, w, h, m_clrIcon );
}


//--------------------------------------------------------------------------------------------------------
static vgui::Panel *TeammateFactory( void )
{
	return new TeamDisplayPlayer(NULL, NULL, false );
}

DECLARE_BUILD_FACTORY_CUSTOM_ALIAS( TeamDisplayPlayer, TeammatePanel, TeammateFactory );


//--------------------------------------------------------------------------------------------------------
static vgui::Panel *LocalPlayerFactory( void )
{
	return new TeamDisplayPlayer(NULL, NULL, true );
}

DECLARE_BUILD_FACTORY_CUSTOM_ALIAS( TeamDisplayPlayer, LocalPlayerPanel, LocalPlayerFactory );

int g_iTeamDisplayPlayerTick = 0;
CUtlVector<TeamDisplayPlayer *> g_TeamDisplayPlayerPanels;

void TeamDisplayPlayer::Paint()
{
	BaseClass::Paint();
}

//--------------------------------------------------------------------------------------------------------
TeamDisplayPlayer::TeamDisplayPlayer( vgui::Panel *parent, const char *panelName, bool isLocalPlayer ) : CHudElement( panelName ), vgui::EditablePanel( parent, panelName )
{
	g_TeamDisplayPlayerPanels.AddToTail( this );

	m_isLocalPlayer = isLocalPlayer;

	SetParent( parent );

	m_backgroundPanel = NULL;

	m_voicePanel = NULL;
	m_headPanel = NULL;
	m_incapacitatedPanel = NULL;
	m_deadPanel = NULL;

	m_playerHealthPanel = NULL;
	m_playerNameLabel = NULL;

	m_playerIndex = 0;
	Reset();

	m_iBackground = 0;

	m_pPillsSlotIcon = NULL;
	m_pFirstAidSlotIcon = NULL;
	m_pGrenadeSlotIcon = NULL;
}


//--------------------------------------------------------------------------------------------------------
TeamDisplayPlayer::~TeamDisplayPlayer()
{
	// send the message to the container
	KeyValues *kv = new KeyValues("PlayerPanelDeleted");
	kv->SetPtr( "panel", this );
	PostMessage( GetParent()->GetVPanel(), kv, GetVPanel() );

	g_TeamDisplayPlayerPanels.FindAndRemove( this );
}


//--------------------------------------------------------------------------------------------------------
const char *TeamDisplayPlayer::GetResourceFilename( void ) const
{
	if ( m_isLocalPlayer )
	{
		if ( IsIncapacitated() )
			return "resource/UI/HUD/LocalPlayerPanel_Incap.res";
		else
			return "resource/UI/HUD/LocalPlayerPanel.res";
	}

	if ( IsIncapacitated() )
		return "resource/UI/HUD/TeammatePanel_Incap.res";
	else
		return "resource/UI/HUD/TeammatePanel.res";
}

static const char *g_pszBackgroundImages[4] = 
{
	"hud/healthbar_bg_1",
	"hud/healthbar_bg_2",
	"hud/healthbar_bg_3",
	"hud/healthbar_bg_1"	// rarely shown, ok that it's the same as the first one
};

vgui::Panel *TeamDisplayPlayer::CreateControlByName( const char *controlName )
{
	CEG_PROTECT_VIRTUAL( TeamDisplayPlayer_CreateControlByName );

	if( !Q_stricmp( "TeamDisplayVoicePanel", controlName ) )
	{
		CTeammateVoicePanel *pPanel = new CTeammateVoicePanel( this );
		return pPanel;
	}
	else
	{
		return BaseClass::CreateControlByName( controlName );
	}
}

//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	CEG_PROTECT_VIRTUAL( TeamDisplayPlayer_ApplySchemeSettings );

	CacheKeyValuesForFile( "resource/UI/HUD/LocalPlayerPanel_Incap.res" );
	CacheKeyValuesForFile( "resource/UI/HUD/LocalPlayerPanel.res" );
	CacheKeyValuesForFile( "resource/UI/HUD/TeammatePanel_Incap.res" );
	CacheKeyValuesForFile( "resource/UI/HUD/TeammatePanel.res" );

	// load control settings...
	KeyValues *pCachedKeyValues = CacheKeyValuesForFile( GetResourceFilename() );
	LoadControlSettings( GetResourceFilename(), NULL, pCachedKeyValues );

	BaseClass::ApplySchemeSettings( pScheme );

	m_Cached.m_bDirty = true;

	m_backgroundPanel = dynamic_cast<vgui::ImagePanel *>( FindChildByName( "BackgroundImage" ) );

	SetBackground( m_iBackground );

	m_headPanel = dynamic_cast<vgui::ImagePanel *>( FindChildByName( "Head" ) );
	m_incapacitatedPanel = dynamic_cast<vgui::ImagePanel *>( FindChildByName( "Incapacitated" ) );
	m_deadPanel = dynamic_cast<vgui::ImagePanel *>( FindChildByName( "Dead" ) );

	m_voicePanel = dynamic_cast<CTeammateVoicePanel *>( FindChildByName( "Voice" ) );

	m_playerHealthPanel = dynamic_cast<HealthPanel *>( FindChildByName( "Health" ) );
	if ( m_playerHealthPanel )
	{
		m_playerHealthPanel->GetBounds( m_iHealthOriginalX, m_iHealthOriginalY, m_iHealthOriginalWide, m_iHealthOriginalTall );
	}
	else
	{
		m_iHealthOriginalX = m_iHealthOriginalY = m_iHealthOriginalWide = m_iHealthOriginalTall = 0;
	}

	m_healthPanelIncapBounds = FindChildByName( "HealthBoundsWhenIncapped" );
	m_playerNameLabel = dynamic_cast<vgui::Label *>( FindChildByName( "Name" ) );

	if ( m_playerNameLabel )
	{
		m_playerNameLabel->MakeReadyForUse();	// load fonts, set sizes etc
	}

	m_iOriginalPlayerNameLabelSize = ( m_playerNameLabel ) ? m_playerNameLabel->GetWide() : 0;
	m_hOriginalPlayerNameFont = ( m_playerNameLabel ) ? m_playerNameLabel->GetFont() : 0;

	m_clrPlayerNameAlive = pScheme->GetColor( "FgColor", Color( 255, 0, 0, 255 ) );
	m_clrPlayerNameDead = pScheme->GetColor( "MediumGray", Color( 0, 255, 0, 255 ) );

	m_healthIconPanel = dynamic_cast<vgui::Label *>( FindChildByName( "HealthIcon" ) );
	m_healthNumberLabel = dynamic_cast<vgui::Label *>( FindChildByName( "HealthNumber" ) );

	// Precache critical font characters, dampens severity of these runtime hitches
	if ( m_healthNumberLabel )
	{
		wchar_t *pCommonChars = L"0123456789";
		vgui::surface()->PrecacheFontCharacters( m_healthNumberLabel->GetFont(), pCommonChars );
	}

	if ( m_playerNameLabel )
	{
		vgui::surface()->PrecacheFontCharacters( m_playerNameLabel->GetFont(), NULL );
	}

	vgui::surface()->PrecacheFontCharacters( m_hPlayerNameFontSmall, NULL );

	// Precache images
	vgui::scheme()->GetImage( "s_panel_dead", true );

	vgui::scheme()->GetImage( "s_panel_coach", true );
	vgui::scheme()->GetImage( "s_panel_mechanic", true );
	vgui::scheme()->GetImage( "s_panel_gambler", true );
	vgui::scheme()->GetImage( "s_panel_producer", true );

	vgui::scheme()->GetImage( "s_panel_gambler_incap", true );
	vgui::scheme()->GetImage( "s_panel_coach_incap", true );
	vgui::scheme()->GetImage( "s_panel_mechanic_incap", true );
	vgui::scheme()->GetImage( "s_panel_producer_incap", true );

	vgui::scheme()->GetImage( "s_panel_namvet_incap", true );
	vgui::scheme()->GetImage( "s_panel_biker_incap", true );
	vgui::scheme()->GetImage( "s_panel_manager_incap", true );
	vgui::scheme()->GetImage( "s_panel_teenangst_incap", true );

	vgui::scheme()->GetImage( "s_panel_namvet", true );
	vgui::scheme()->GetImage( "s_panel_biker", true );
	vgui::scheme()->GetImage( "s_panel_manager", true );
	vgui::scheme()->GetImage( "s_panel_teenangst", true );

	m_pPillsSlotIcon = dynamic_cast< CIconPanel * > ( FindChildByName( "IconForSlot_Pills" ) );
	m_pFirstAidSlotIcon = dynamic_cast< CIconPanel * > ( FindChildByName( "IconForSlot_First_Aid" ) );
	m_pGrenadeSlotIcon = dynamic_cast< CIconPanel * > ( FindChildByName( "IconForSlot_Grenade" ) );
}

//--------------------------------------------------------------------------------------------------------
char *GetPlayerName( CBaseEntity *pPlayer, char *szName, int iNameSize )
{	
	szName[0] = 0;
	if ( pPlayer )
	{
		// get the player name
		C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
		const char *szBaseName = playerResource->GetPlayerName( pPlayer->entindex() );
		// remove bad chars
		UTIL_MakeSafeName( szBaseName, szName, iNameSize );
		// uppercase
		V_strupr( szName );
	}
	else
	{
		Q_strncpy( szName, "FRIEND", iNameSize );
	}
	return szName;
}


//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::SetPlayerData( int iTeam, int iPlayerIndex )
{
	if ( m_playerIndex != iPlayerIndex || m_team != iTeam )
		Reset();

	m_team = iTeam;
	m_playerIndex = iPlayerIndex;
}

//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::OnAwardEarned( AwardType type, CBaseEntity *subject )
{
	switch ( type )
	{
	case AWARD_HELPING_HAND:
	case AWARD_SAVIOR:
	case AWARD_REVIVE_FRIEND:
	case AWARD_SHARING:
	case AWARD_SHARING_ADRENALINE:
	case AWARD_PROTECTOR:
	case AWARD_RESCUER:
	case AWARD_MEDIC:
		OnTeamworkEvent();
		break;
	}
}


//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::OnTeamworkEvent()
{
	// don't do anything if we're already displaying something
	if ( m_teamworkEventDisplayTimer.HasStarted() &&
		m_teamworkEventDisplayTimer.GetElapsedTime() < teamwork_event_min_interval.GetFloat() )
		return;

	// start timer 
	m_teamworkEventDisplayTimer.Start( teamwork_event_display_time.GetFloat() );

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( localPlayer )
	{
		// play happy sound.  (Different happy sound depending on if it the local player or a teammate who got the reward.)
		localPlayer->EmitSound( m_isLocalPlayer ? "Hint.BigReward" : "Hint.LittleReward" );
	}
}


//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::UpdateAlpha( void )
{
	/*
	if ( !engine->IsSplitScreenActive() )
	{
		C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !localPlayer->IsAlive() || localPlayer->IsGhost() )
		{
			if ( 0 && m_playerIndex == C_BasePlayer::GetLocalPlayer()->entindex() )
			{
				m_alpha = 0;
				return;
			}
		}
	}
	*/		

	m_alpha = 255;
}

//--------------------------------------------------------------------------------------------------------
const char *TeamDisplayPlayer::GetIncapacitatedImage( void ) const
{
	switch( m_character )
	{
#if defined(L4D2_SURVIVORS)
	case SURVIVOR_GAMBLER:
		return "../vgui/s_panel_gambler_incap";
	case SURVIVOR_COACH:
		return "../vgui/s_panel_coach_incap";
	case SURVIVOR_MECHANIC:
		return "../vgui/s_panel_mechanic_incap";
	case SURVIVOR_PRODUCER:
		return "../vgui/s_panel_producer_incap";
#else
	case SURVIVOR_NAMVET:
		return "../vgui/s_panel_namvet_incap";
	case SURVIVOR_BIKER:
		return "../vgui/s_panel_biker_incap";
	case SURVIVOR_MANAGER:
		return "../vgui/s_panel_manager_incap";
	case SURVIVOR_TEENGIRL:
		return "../vgui/s_panel_teenangst_incap";
#endif//L4D2_SURVIVORS
	}

	Assert( 0 );

	return "";

}


//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::UpdateHealth( int health, int healthBuffer )
{
	if ( m_health != health )
	{
		m_unhurtTimer.Start();
	}

	if ( health <= 1 && (healthBuffer + 1 < m_healthBuffer || healthBuffer > m_healthBuffer) )
	{
		m_unhurtTimer.Start();
	}

	m_health = health;
	m_healthBuffer = healthBuffer;
}


//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::Reset( void )
{
	m_iLastItemMask = 0;
	m_teamworkEventDisplayTimer.Invalidate();

	m_Cached.m_bDirty = true;
}


//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::Update( void )
{
	if ( !IsValid() )
	{
		SetVisible( false );
	}
	else
	{
		if ( !IsVisible() )
			SetVisible( true );

		UpdateData();
	}
}


//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::UpdateData( void )
{
	Assert( m_team == TEAM_SURVIVOR || m_team == TEAM_ZOMBIE );
	Assert( m_playerIndex > 0 );

	if ( gameui_ingame_menu_active.GetBool() )
	{
		SetVisible( false );
		return;
	}

	if ( m_team == TEAM_ZOMBIE )
	{
		SetVisible( false );
		return;
	}

	C_TerrorPlayerResource *playerResource = TerrorPlayerResource();
	if ( !playerResource )
		return;

	m_isWaitingForRescue = false;

	// Check for PlayerResource entry, and maybe non-dormant C_TerrorPlayer
	if ( m_playerIndex <= MAX_PLAYERS && playerResource->IsConnected( m_playerIndex ) )
	{
		if ( playerResource->GetTeam( m_playerIndex ) != m_team )
		{
			// Player is the wrong team
			m_playerIndex = 0;
			SetVisible( false );
			return;
		}

		int health = playerResource->GetHealth( m_playerIndex );
		int healthBuffer = 0;

		C_TerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( m_playerIndex ) );
		if ( player && !player->IsDormant() )
		{
			healthBuffer = (int)player->GetHealthBuffer();
			m_isGoingToDie = player->IsGoingToDie();

			if ( m_team == TEAM_SURVIVOR )
			{
				m_character = player->GetCharacter();
			}
			
			if ( !player->IsAlive() && player->GetSurvivorRescue() )
			{
				m_isWaitingForRescue = true;
			}
		}
		else
		{
			m_isGoingToDie = false;
		}

		const char *oldName = playerResource->GetPlayerName( m_playerIndex );
		int bufsize = strlen(oldName) * 2 + 1;
		char *newName = (char *)stackalloc( bufsize );
		UTIL_MakeSafeName( oldName, newName, bufsize );

		g_pVGuiLocalize->ConvertANSIToUnicode( newName, m_playerName, sizeof( m_playerName ) );

		if ( m_team == TEAM_ZOMBIE )
		{
			m_class = playerResource->GetZombieClass( m_playerIndex );
		}
	
		m_weaponInFirstAidSlot = playerResource->GetFirstAidSlot( m_playerIndex );
		m_weaponInPillsSlot = playerResource->GetPillsSlot( m_playerIndex );
		m_weaponInGrenadeSlot = playerResource->GetGrenade( m_playerIndex );

		UpdateAlpha();

		if ( m_isWaitingForRescue )
		{
			m_isAlive = false;
			m_isIncapacitated = false;
			m_maxHealth = 100;
			m_health = 50;
			m_healthBuffer = 0;
		}
		else
		{
			m_isAlive = playerResource->IsAlive( m_playerIndex ) && !playerResource->IsGhost( m_playerIndex );
			m_isIncapacitated = playerResource->IsIncapacitated( m_playerIndex );
			m_maxHealth = playerResource->GetMaxHealth( m_playerIndex );
			UpdateHealth( health, healthBuffer );
		}

		UpdateDisplay();
		return;
	}

	// Check for transitioning players
	if ( m_team == TEAM_SURVIVOR )
	{
		for ( int i=0; i<g_TransitioningPlayers.Count(); ++i )
		{
			C_TransitioningPlayer *transitioningPlayer = g_TransitioningPlayers[i];
			if ( transitioningPlayer->entindex() == m_playerIndex )
			{
				if ( transitioningPlayer->IsDormant() )
				{
					// Was a valid entity, but it's gone now, and we have a dormant relic.
					m_playerIndex = 0;
					SetVisible( false );
					return;
				}

				char szSafeName[MAX_PLAYER_NAME_LENGTH];
				UTIL_MakeSafeName( transitioningPlayer->GetPlayerName(), szSafeName, sizeof(szSafeName) );

				g_pVGuiLocalize->ConvertANSIToUnicode( szSafeName, m_playerName, sizeof( m_playerName ) );

				SetControlString( "Status", "#L4D_Scoreboard_s_Loading" );

				UpdateHealth( transitioningPlayer->GetHealth(), transitioningPlayer->GetHealthBuffer() );
				m_isIncapacitated = transitioningPlayer->IsIncapacitated();
				m_character = transitioningPlayer->GetCharacter();
				m_isAlive = transitioningPlayer->IsAlive();
				m_maxHealth = 100;
				m_isGoingToDie = transitioningPlayer->IsGoingToDie();
				//m_hasFirstAidKit = transitioningPlayer->HasFirstAidKit();
				//m_hasPainPills = transitioningPlayer->HasPainPills();
				//m_hasPipeBomb = transitioningPlayer->HasGrenade();
				//m_hasMolotov = transitioningPlayer->HasMolotov();
				UpdateAlpha();
				UpdateDisplay();
				return;
			}
		}
	}	
	else if ( m_team == TEAM_ZOMBIE )
	{
		// No PZs
		m_playerIndex = 0;
		SetVisible( false );
		return;
	}	

	// Not a valid player, so invalidate our index
	m_playerIndex = 0;
	SetVisible( false );
}


//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::UpdateImagePanel( vgui::ImagePanel *panel, const char *newImageName, int alpha, bool visible )
{
	if ( !panel )
		return;

	if ( panel->IsVisible() != visible )
		panel->SetVisible( visible );

	if ( !visible )
		return;

	const char *oldImageName = panel->GetImageName();
	if ( newImageName && ( !oldImageName || !FStrEq( oldImageName, newImageName ) ) )
	{
		panel->SetImage( newImageName );
	}

	panel->SetAlpha( alpha );
}


//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::SetBackground( int iBackground )
{
	iBackground = MAX(0,iBackground);
	m_iBackground = iBackground % 4;

	if ( m_backgroundPanel )
	{
		if ( IsIncapacitated() )
		{
			m_backgroundPanel->SetImage( GetCharacterIncapacitatedImage( m_character ) );
		}
		else if ( !m_isLocalPlayer )
		{
			m_backgroundPanel->SetImage( g_pszBackgroundImages[m_iBackground] );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void TeamDisplayPlayer::UpdateDisplay( void )
{
	bool isTalking = ( GetPlayerIndex() <= MAX_PLAYERS && GetClientVoiceMgr()->IsPlayerSpeaking( GetPlayerIndex() ) );

	C_TerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( GetPlayerIndex() ) );

	if ( m_isLocalPlayer )
	{
		if ( engine->IsSplitScreenActive() )
		{
			C_BasePlayer *pPlayer = UTIL_PlayerByIndex( GetPlayerIndex() );
			if ( C_BasePlayer::IsLocalPlayer( pPlayer ) )
			{
				// local player is not going to be dormant, so we can reference the player object
				isTalking = GetClientVoiceMgr()->IsLocalPlayerSpeaking( pPlayer->GetSplitScreenPlayerSlot() );
			}
		}
		else
			isTalking = GetClientVoiceMgr()->IsLocalPlayerSpeaking( 0 );
	}
	else
	{
		if ( pPlayer && pPlayer->IsBot() )
		{
			// if we're an idle player, see if that player is talking
			C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pPlayer );
			if ( pBot )
			{
				if ( pBot->HasAHumanSpectator() )
				{
					int iIndex = pBot->GetHumanSpectatorEntIndex();

					C_BasePlayer *pHuman = UTIL_PlayerByIndex( iIndex );

					if ( C_BasePlayer::IsLocalPlayer( pHuman ) )
					{
						// local player is not going to be dormant, so we can reference the player object
						isTalking = GetClientVoiceMgr()->IsLocalPlayerSpeaking( pHuman->GetSplitScreenPlayerSlot() );
					}
					else
					{
						if ( iIndex > 0 )
						{
							isTalking = GetClientVoiceMgr()->IsPlayerSpeaking( iIndex );
						}
					}
				}
			}
		}
	}	

	if ( m_voicePanel )
	{
		m_voicePanel->SetVisible( isTalking );
	}

	UpdateImagePanel( m_headPanel, GetCharacterImage( m_character ), m_alpha, !IsIncapacitated() );

	if ( m_headPanel )
	{
		m_headPanel->SetDrawColor( IsAlive() ? Color( 255, 255, 255, 255 ) : Color( 255, 0, 0, 200 ) );
	}

	if ( m_deadPanel )
	{
		m_deadPanel->SetVisible( !IsAlive() );
	}
 
	if ( m_playerHealthPanel )
	{
		m_playerHealthPanel->SetVisible( IsAlive() );
		m_playerHealthPanel->SetAlpha( m_alpha );
		m_playerHealthPanel->UpdateHealth( m_health, m_healthBuffer, m_maxHealth, m_isGoingToDie, m_isIncapacitated, m_isLocalPlayer );

		Color healthColor = m_playerHealthPanel->GetCurrentHealthColor();
		if ( m_healthIconPanel )
		{
			m_healthIconPanel->SetFgColor( healthColor );
			m_healthIconPanel->SetVisible( IsAlive() );
		}
		if ( m_healthNumberLabel )
		{
			m_healthNumberLabel->SetFgColor( healthColor );
			m_healthNumberLabel->SetVisible( IsAlive() );
		}
	}

	ControlState_t newState;

	newState.m_bAlive = IsAlive();
	wcsncpy( newState.m_playerName, m_playerName, MAX_PLAYER_NAME_LENGTH );
	newState.m_bShowHealthNumber = IsAlive() && m_alpha > 0 && !IsIncapacitated();
	newState.m_nTotalHealth = m_health + m_healthBuffer;
	newState.m_weaponInFirstAidSlot = m_weaponInFirstAidSlot;
	newState.m_weaponInPillsSlot = m_weaponInPillsSlot;
	newState.m_weaponInGrenadeSlot = m_weaponInGrenadeSlot;
	newState.m_szStatus[0] = '\0';
	newState.m_bDucking = false;
	newState.m_bIncapacitated = IsIncapacitated();

	if ( m_Cached.m_bIncapacitated != IsIncapacitated() )
	{
		// Load a different res file, we have changed incap states
		InvalidateLayout( true, true );
	}

	if ( m_isLocalPlayer && pPlayer )
	{
		newState.m_bDucking = ( pPlayer->IsDucking() || pPlayer->IsDucked() ) && 
								( pPlayer->GetFlags() & FL_ONGROUND ) &&
								( !pPlayer->IsPounceVictim() ) &&
								( pPlayer->m_nButtons & IN_DUCK );
	}

	if ( pPlayer && pPlayer->IsBot() )
	{
		C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pPlayer );

		if ( pBot && pBot->GetHumanSpectatorUserID() > 0 )
		{
			Q_strncpy( newState.m_szStatus, "#L4D_Scoreboard_Idle", sizeof(newState.m_szStatus) );
		}
	}
	
	if ( m_Cached.m_bDirty || newState.m_bAlive != m_Cached.m_bAlive )
	{
		SetControlVisible( "HealthIcon", newState.m_bAlive );
	}

	if ( m_playerNameLabel )
	{
		m_playerNameLabel->SetVisible( m_alpha > 0 );

		if ( m_Cached.m_bDirty || V_wcscmp( newState.m_playerName, m_Cached.m_playerName ) )
		{
			m_playerNameLabel->SetFont( m_hOriginalPlayerNameFont );

			// Localize the bot names... 
			if ( pPlayer && pPlayer->IsBot() )
			{
				wchar_t *pLocalizedName = NULL;
				C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pPlayer );

				if ( pBot && !pBot->HasAHumanSpectator() )
				{
					pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pPlayer->GetCharacter() ) );
				}

				if ( pLocalizedName )
				{
					m_playerNameLabel->SetText( pLocalizedName );	
				}
				else
				{
					m_playerNameLabel->SetText( m_playerName );	
				}
			}
			else
			{
				m_playerNameLabel->SetText( m_playerName );	
			}

			int nContentWide, nContentTall;
			m_playerNameLabel->GetContentSize( nContentWide, nContentTall );

			// If this long name is not going to fit, use a smaller font
			if ( nContentWide > m_playerNameLabel->GetWide() )
			{
				// cut the font size
				m_playerNameLabel->SetFont( m_hPlayerNameFontSmall );
			}
		}

		if ( IsAlive() )
		{
			m_playerNameLabel->SetFgColor( m_clrPlayerNameAlive );
		}
		else
		{
			m_playerNameLabel->SetFgColor( m_clrPlayerNameDead );
		}
	}

	if ( m_Cached.m_bDirty || newState.m_bShowHealthNumber != m_Cached.m_bShowHealthNumber )
	{
		SetControlVisible( "HealthNumber", IsAlive() && m_alpha > 0 );
	}
	if ( m_Cached.m_bDirty || newState.m_nTotalHealth != m_Cached.m_nTotalHealth )
	{
		SetDialogVariable( "HealthNumber", m_health + m_healthBuffer );
	}

	CCSWeaponInfo *pInfo;

	if ( m_pPillsSlotIcon && ( m_Cached.m_bDirty || m_Cached.m_weaponInPillsSlot != m_weaponInPillsSlot ) )
	{
		m_pPillsSlotIcon->SetVisible( m_weaponInPillsSlot != WEAPON_NONE );

		pInfo = GetWeaponInfo( m_weaponInPillsSlot );
		m_pPillsSlotIcon->SetIcon( pInfo ? pInfo->iconSmall : NULL );
	}

	if ( m_pFirstAidSlotIcon && ( m_Cached.m_bDirty || m_Cached.m_weaponInFirstAidSlot != m_weaponInFirstAidSlot ) )
	{
		m_pFirstAidSlotIcon->SetVisible( m_weaponInFirstAidSlot != WEAPON_NONE );

		pInfo = GetWeaponInfo( m_weaponInFirstAidSlot );
		m_pFirstAidSlotIcon->SetIcon( pInfo ? pInfo->iconSmall : NULL );
	}

	if ( m_pGrenadeSlotIcon && ( m_Cached.m_bDirty || m_Cached.m_weaponInGrenadeSlot != m_weaponInGrenadeSlot ) )
	{
		m_pGrenadeSlotIcon->SetVisible( m_weaponInGrenadeSlot != WEAPON_NONE );

		pInfo = GetWeaponInfo( m_weaponInGrenadeSlot );
		m_pGrenadeSlotIcon->SetIcon( pInfo ? pInfo->iconSmall : NULL );
	}

	if ( m_Cached.m_bDirty || Q_strcmp( newState.m_szStatus, m_Cached.m_szStatus ) != 0 )
	{
		SetControlString( "Status", newState.m_szStatus );
	}

	if ( m_Cached.m_bDirty || m_Cached.m_bDucking != newState.m_bDucking )
	{
		SetControlVisible( "DuckingIcon", newState.m_bDucking );
	}

	m_Cached = newState;
	m_Cached.m_bDirty = false;
}

//--------------------------------------------------------------------------------------------------------
