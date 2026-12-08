#include "cbase.h"
#include "zombieteamdisplayplayer.h"
#include "teamdisplayplayer.h"
#include "voice_status.h"
#include <vgui_controls/label.h>
#include <vgui_controls/imagepanel.h>
#include <vgui_controls/circularprogressbar.h>
#include "clientterrorplayer.h"
#include "healthpanel.h"
#include "abilities/baseability.h"
#include "vguimatsurface/imatsystemsurface.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar hud_zombieteam( "hud_zombieteam", "1", FCVAR_RELEASE, "Show infected team status on the HUD" );

//--------------------------------------------------------------------------------------------------------
CHudZombieTeamDisplayPlayer::CHudZombieTeamDisplayPlayer( vgui::Panel *parent, const char *pElementName ) : BaseClass( parent, pElementName )
{
	m_iPlayerIndex = 0;
	m_szLastPlayerName[0] = 0;
	m_SkullIconColor = Color( 255, 255, 255, 255 );

	m_pNameLabel = new vgui::Label( this, "NameLabel", "" );
	m_pNameLabel->SetContentAlignment( vgui::Label::a_east );
	m_pSpawnTimeLabel = new vgui::Label( this, "SpawnTimeLabel", "" );
	m_pSpawnTimeLabel->SetContentAlignment( vgui::Label::a_east );
	m_pSkullIconPlacement = new vgui::Panel( this, "SkullIconPlacement" );
	m_playerHealthPanel = new HealthPanel( this, "HealthPanel" );
	m_pPlayerImage = new vgui::ImagePanel( this, "PlayerImage" );
	m_voicePanel = new CTeammateVoicePanel( this );
	m_pSkullIcon = NULL;
	m_bAlive = false;
	m_iLastRespawnTime = -1;
	m_deadPanel = NULL;
	m_progressBar = NULL;
}

CHudZombieTeamDisplayPlayer::~CHudZombieTeamDisplayPlayer()
{

}

//--------------------------------------------------------------------------------------------------------
void CHudZombieTeamDisplayPlayer::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_szLastPlayerName[0] = 0;
	m_iLastRespawnTime = -1;

	LoadControlSettings( "resource/UI/HUD/ZombieTeamDisplayPlayer.res" );

	m_pSkullIcon = HudIcons().GetIcon( "icon_skull" );
	m_pPlayerImage->SetShouldScaleImage( true );
	m_pPlayerImage->SetImage( "hud/ZombieTeamImage_Hunter" );
	m_pPlayerImage->SetDrawColor( Color( 255, 255, 255, 255 ) );

	m_deadPanel = dynamic_cast<vgui::ImagePanel *>( FindChildByName( "Dead" ) );

	m_progressBar = dynamic_cast<vgui::CircularProgressBar *> ( FindChildByName( "AbilityProgress" ) );
}

//--------------------------------------------------------------------------------------------------------
void CHudZombieTeamDisplayPlayer::Paint()
{
	BaseClass::Paint();

	if ( !m_pSkullIcon )
		return;

	// paint skull icon if we're dead
	int x, y, w, h;
	if ( !m_bAlive )
	{
		m_pSkullIconPlacement->GetBounds( x, y, w, h );
		m_pSkullIcon->DrawSelf( x, y, w, h, m_SkullIconColor );
	}

	GetBounds( x, y, w, h );
}

//--------------------------------------------------------------------------------------------------------
void CHudZombieTeamDisplayPlayer::Update()
{
	C_TerrorPlayer *player = ToTerrorPlayer( UTIL_PlayerByIndex( m_iPlayerIndex ) );
	if ( !player || !player->IsPlayer() || !g_PR->IsConnected( m_iPlayerIndex ) || player->GetTeamNumber() != TEAM_ZOMBIE )
	{
		SetVisible( false );
		return;
	}

	SetVisible( true );

	// update name
	const char *szPlayerName = player->GetPlayerName();
	if ( Q_strcmp( m_szLastPlayerName, szPlayerName ) )
	{
		m_pNameLabel->SetText( szPlayerName );
		Q_strncpy( m_szLastPlayerName, szPlayerName, sizeof( m_szLastPlayerName ) );
	}

	if ( m_deadPanel )
	{
		m_deadPanel->SetVisible( !player->IsAlive() && !player->IsGhost() );
	}
	
	if ( !player->IsAlive() || player->IsIncapacitated() )
	{
		// update spawn timer
		int iRespawnTime = player->GetTimeUntilBecomingGhost();
		if ( iRespawnTime != m_iLastRespawnTime )
		{
			m_iLastRespawnTime = iRespawnTime;
			m_pSpawnTimeLabel->SetText( VarArgs( "%d", iRespawnTime ) );
		}
		m_pSpawnTimeLabel->SetVisible( iRespawnTime > 0 );
		m_playerHealthPanel->SetVisible( false );
		m_bAlive = false;
	}
	else
	{
		// update player image
		m_bAlive = true;
		m_pSpawnTimeLabel->SetVisible( false );
		m_playerHealthPanel->SetVisible( true );

		const char *szPlayerImage;

		if ( player->IsGhost() )
		{
			switch( player->GetClass() )
			{
			case ZOMBIE_BOOMER:
				szPlayerImage = "hud/GhostTeamImage_Boomer";
				break;
			case ZOMBIE_SMOKER:
				szPlayerImage = "hud/GhostTeamImage_Smoker";
				break;
			case ZOMBIE_HUNTER:
				szPlayerImage = "hud/GhostTeamImage_Hunter";
				break;
			case ZOMBIE_SPITTER:
				szPlayerImage = "hud/GhostTeamImage_Spitter";
				break;
			case ZOMBIE_JOCKEY:
				szPlayerImage = "hud/GhostTeamImage_Jockey";
				break;
			case ZOMBIE_CHARGER:
				szPlayerImage = "hud/GhostTeamImage_Charger";
				break;
			case ZOMBIE_TANK:
				szPlayerImage = "hud/GhostTeamImage_Tank";
				break;
			default:
				szPlayerImage = "";
				break;
			}

			m_pPlayerImage->SetDrawColor( Color( 206, 219, 225, 255 ) );
		}
		else
		{
			switch( player->GetClass() )
			{
			case ZOMBIE_BOOMER:
				szPlayerImage = "hud/ZombieTeamImage_Boomer";
				break;
			case ZOMBIE_SMOKER:
				szPlayerImage = "hud/ZombieTeamImage_Smoker";
				break;
			case ZOMBIE_HUNTER:
				szPlayerImage = "hud/ZombieTeamImage_Hunter";
				break;
			case ZOMBIE_SPITTER:
				szPlayerImage = "hud/ZombieTeamImage_Spitter";
				break;
			case ZOMBIE_JOCKEY:
				szPlayerImage = "hud/ZombieTeamImage_Jockey";
				break;
			case ZOMBIE_CHARGER:
				szPlayerImage = "hud/ZombieTeamImage_Charger";
				break;
			case ZOMBIE_TANK:
				szPlayerImage = "hud/ZombieTeamImage_Tank";
				break;
			default:
				szPlayerImage = "";
				break;
			}

			m_pPlayerImage->SetDrawColor( Color( 255, 255, 255, 255 ) );
		}

		m_pPlayerImage->SetImage( szPlayerImage );
	}
	m_pPlayerImage->SetVisible( m_bAlive );
	
	// update health bar
	m_playerHealthPanel->UpdateHealth( player->GetHealth(), 0, player->GetMaxHealth(), false, false, false );

	// update voice status
	bool bIsSpeaking = false;

	// Querying for the local player speaking follows a different path
	if ( C_BasePlayer::IsLocalPlayer( player ) )
	{
		int iSplitScreenSlot = 0;

		if ( engine->IsSplitScreenActive() )
		{
			iSplitScreenSlot = player->GetSplitScreenPlayerSlot();
		}

		bIsSpeaking = GetClientVoiceMgr()->IsLocalPlayerSpeaking( iSplitScreenSlot );
	}
	else
	{
		bIsSpeaking = ( m_iPlayerIndex <= MAX_PLAYERS && GetClientVoiceMgr()->IsPlayerSpeaking( m_iPlayerIndex ) );
	}

	m_voicePanel->SetVisible( bIsSpeaking );

	if ( m_progressBar )
	{
		// doesn't make sense to show for hunters

		bool bVisible = m_bAlive && !player->IsGhost() && ( player->GetClass() != ZOMBIE_HUNTER );

		m_progressBar->SetVisible( bVisible );

		if ( bVisible )
		{
			const C_BaseAbility *ability = player->GetCustomAbility();
			if( ability )
			{
				m_progressBar->SetProgress( ability->GetTimerPercent() );
			}
			else
			{
				m_progressBar->SetProgress( 0.0f );
			}
		}	
	}
}