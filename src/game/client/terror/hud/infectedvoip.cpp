// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "iclientmode.h"
#include "clientterrorplayer.h"

#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include <vgui_controls/imagelist.h>
#include <vgui_controls/label.h>
#include <vgui_controls/imagepanel.h>
#include "vgui_avatarimage.h"

#include "voice_status.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar hud_zombieteam;

//--------------------------------------------------------------------------------------------------------
class CHudInfectedVOIP : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudInfectedVOIP, vgui::EditablePanel );

public:
	CHudInfectedVOIP( const char *pElementName );
	
	virtual bool ShouldDraw( void );
	virtual void Paint( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	const char *GetSpeakerImage( void ) const;

private:
	Color	m_drawColor;
	int m_speakerEnt;
	wchar_t m_speakerName[MAX_PLAYER_NAME_LENGTH];
	CHudTexture *m_pVoiceIcon;

	vgui::Label *m_pPlayerNameLabel;
	vgui::ImagePanel *m_pHeadPanel;
	CAvatarImagePanel* m_pAvatarImagePanel;

	int m_iOriginalPlayerNameLabelSize;
	vgui::HFont m_hOriginalPlayerNameFont;
	CPanelAnimationVar( vgui::HFont, m_hPlayerNameFontSmall, "player_name_font_small", "MenuSubTitle" ); // Same font switching logic as in the team display widget.
};


//--------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT( CHudInfectedVOIP )


//--------------------------------------------------------------------------------------------------------
CHudInfectedVOIP::CHudInfectedVOIP( const char *pElementName ) : CHudElement(pElementName), BaseClass(NULL, "HudInfectedVOIP")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( HIDEHUD_MISCSTATUS );
	SetProportional( true );

	LoadControlSettings( "Resource/UI/HUD/InfectedVOIP.res" );

	m_drawColor = Color(255,255,255,255);
	m_speakerEnt = -1;
	m_pVoiceIcon = NULL;

	m_pHeadPanel = new vgui::ImagePanel( this, "Head" );
	m_pPlayerNameLabel = new vgui::Label( this, "Name", "" );
	m_pAvatarImagePanel = new CAvatarImagePanel( this, "Avatar" );
} 


//--------------------------------------------------------------------------------------------------------
void CHudInfectedVOIP::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/HUD/InfectedVOIP.res" );
	m_pVoiceIcon = HudIcons().GetIcon( "voice_teammate" );

	if ( m_pPlayerNameLabel )
	{
		vgui::surface()->PrecacheFontCharacters( m_pPlayerNameLabel->GetFont(), NULL );
		vgui::surface()->PrecacheFontCharacters( m_hPlayerNameFontSmall, NULL );
		m_iOriginalPlayerNameLabelSize = ( m_pPlayerNameLabel ) ? m_pPlayerNameLabel->GetWide() : 0;
		m_hOriginalPlayerNameFont = ( m_pPlayerNameLabel ) ? m_pPlayerNameLabel->GetFont() : 0;
	}

	BaseClass::ApplySchemeSettings( pScheme );
}


//--------------------------------------------------------------------------------------------------------
bool CHudInfectedVOIP::ShouldDraw( void )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !player )
		return false;

	if ( player->GetTeamNumber() != TEAM_ZOMBIE )
		return false;

	// infected team display includes voice icons, so we don't need to draw if that's up
	if ( hud_zombieteam.GetBool() )
		return false;

	// Are any team members speaking?
	for ( int i=0; i<MAX_PLAYERS; ++i )
	{
		C_BasePlayer *pOther = UTIL_PlayerByIndex( i );
		if ( !pOther )
			continue;
		if ( C_BasePlayer::IsLocalPlayer( pOther ) )
			continue;
		if ( pOther->GetTeamNumber() != TEAM_ZOMBIE )
			continue;
		if ( GetClientVoiceMgr()->IsPlayerSpeaking( pOther->entindex() ) )
		{
			m_speakerEnt = pOther->entindex();
			g_pVGuiLocalize->ConvertANSIToUnicode( pOther->GetPlayerName(), m_speakerName, sizeof(m_speakerName) );
			return CHudElement::ShouldDraw();
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
void CHudInfectedVOIP::Paint( void )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !player )
		return;

	if ( m_speakerEnt == -1 )
		return;

	if ( !GetClientVoiceMgr()->IsPlayerSpeaking( m_speakerEnt ) )
		return;

	// Steam avatar or creature head.
	player_info_t pi;
	if ( engine->GetPlayerInfo(m_speakerEnt, &pi) )
	{
		if ( pi.friendsID )
		{
			m_pAvatarImagePanel->SetPlayerByIndex( m_speakerEnt );
			m_pAvatarImagePanel->SetDrawColor( m_drawColor );
			m_pAvatarImagePanel->SetVisible( true );
			m_pHeadPanel->SetVisible( false );
		}
		else
		{
			m_pHeadPanel->SetImage( GetSpeakerImage() );
			m_pHeadPanel->SetDrawColor( m_drawColor );
			m_pHeadPanel->SetVisible( true );
			m_pAvatarImagePanel->SetVisible( false );
		}
	}

	// Voice icon.
	if ( !m_pVoiceIcon )
		return;
	int x, y, w, h;
	GetBounds( x, y, w, h );
	m_pVoiceIcon->DrawSelf( vgui::scheme()->GetProportionalScaledValue( 80 ), 0, w, h, m_drawColor );

	// Player's name.
	if ( m_pPlayerNameLabel )
	{
		m_pPlayerNameLabel->SetFgColor( m_drawColor );
		if ( !m_pPlayerNameLabel->IsVisible() )
		{
			m_pPlayerNameLabel->SetVisible( true );
		}
		m_pPlayerNameLabel->SetFont( m_hOriginalPlayerNameFont );
		m_pPlayerNameLabel->SetText( m_speakerName );

		// If the name won't fit, use a smaller font.
		if ( m_pPlayerNameLabel->GetWide() > m_iOriginalPlayerNameLabelSize )
		{
			m_pPlayerNameLabel->SetFont( m_hPlayerNameFontSmall );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
const char *CHudInfectedVOIP::GetSpeakerImage( void ) const
{
	C_BasePlayer *pOther = UTIL_PlayerByIndex( m_speakerEnt );

	if ( !pOther || !pOther->IsAlive() )
	{
		return "../vgui/s_panel_dead";
	}

	switch ( pOther->GetClass() )
	{
		case ZOMBIE_TANK:
			return "../vgui/pz_panel_hulk";
		case ZOMBIE_HUNTER:
			return "../vgui/pz_panel_hunter";
		case ZOMBIE_BOOMER:
			return "../vgui/pz_panel_boomer";
		case ZOMBIE_SMOKER:
			return "../vgui/pz_panel_smoker";
		default:
			return "../vgui/s_panel_dead";
	}
}


//--------------------------------------------------------------------------------------------------------


