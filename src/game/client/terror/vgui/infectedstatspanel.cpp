// InfectedStatsPanel.cpp
// Copyright (c) 2008 Turtle Rock Studios, Inc.

// cbase must be the first include file in a .cpp file!!!
#include "cbase.h"

#include "infectedstatspanel.h"
#include "hud/healthpanel.h"
#include <vgui_controls/label.h>
#include "iconpanel.h"
#include "clientterrorplayer.h"
#include "clientterrorplayerresource.h"
#include "fmtstr.h"
#include "terrorclient.h"
#include <vgui/ilocalize.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
InfectedStatsPanel::InfectedStatsPanel( vgui::Panel *parent, const char *name, const char *resourceFilename ) : BaseClass( parent, name )
{
	m_resourceFilename = resourceFilename;
	m_avatarPanel = new CAvatarImagePanel( this, "Avatar" );

	LoadControlSettings( m_resourceFilename );
}


//--------------------------------------------------------------------------------------------------------
void InfectedStatsPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( m_resourceFilename );
}


//--------------------------------------------------------------------------------------------------------
void InfectedStatsPanel::Update( KeyValues *playerData )
{
	//bool isAlive = playerData->GetInt( "showAsAlive" ) != 0;
	bool isBot = playerData->GetInt( "isBot" ) != 0;

	m_iPlayerIndex = playerData->GetInt( "playerindex" );
	bool hasAvatar = !isBot;

	player_info_t pi;
	if ( hasAvatar && engine->GetPlayerInfo(m_iPlayerIndex, &pi) )
	{
		hasAvatar = !pi.fakeplayer;
	}

	m_avatarPanel->SetPlayerByIndex( m_iPlayerIndex );
	m_avatarPanel->SetVisible( hasAvatar );

	vgui::Label *label = dynamic_cast< vgui::Label * >( FindChildByName( "Name" ) );
	if ( label )
	{
		label->SetText( playerData->GetString( "name" ) );
		label->SetVisible( hasAvatar );
	}
	label = dynamic_cast< vgui::Label * >( FindChildByName( "NoAvatarName" ) );
	if ( label )
	{
		label->SetText( playerData->GetString( "name" ) );
		label->SetVisible( !hasAvatar );
	}

	int ping = playerData->GetInt( "ping" );
	if ( ping > 0 )
	{
		SetControlVisible( "PingImage", true );

		if ( ping <= PING_GOOD )
		{
			SetControlString( "PingImage", "O" );
		}
		else if ( ping <= PING_MEDIUM )
		{
			SetControlString( "PingImage", "N" );
		}
		else
		{
			SetControlString( "PingImage", "M" );
		}

#if !defined( _X360 )
		SetControlVisible( "PingLabel", ping > 0 );

		char szPing[8];
		V_snprintf( szPing, sizeof(szPing), "%d", ping );

		SetControlString( "PingLabel", szPing );
#endif
	}
	else
	{
		SetControlVisible( "PingImage", false );

#if !defined( _X360 )
		SetControlVisible( "PingLabel", false );
#endif

	}

	label = dynamic_cast< vgui::Label * >( FindChildByName( "Status" ) );
	if ( label )
	{
		label->SetVisible( hasAvatar );
	}
	label = dynamic_cast< vgui::Label * >( FindChildByName( "NoAvatarStatus" ) );
	if ( label )
	{
		label->SetVisible( !hasAvatar );
	}

	const char *statusString = playerData->GetString( "status" );
	const wchar_t *unicodeStr = g_pVGuiLocalize->Find( statusString );
	if ( unicodeStr )
	{
		SetControlString( "Status", unicodeStr );
	}
	else
	{
		SetControlString( "Status", " " );
	}

	SetControlString( "NoAvatarStatus", statusString );

	HealthPanel *survivorHealthPanel = dynamic_cast< HealthPanel * >(FindChildByName( "Health" ));
	if ( survivorHealthPanel )
	{
		int health = playerData->GetInt( "health" );
		int healthBuffer = playerData->GetInt( "healthBuffer" );
		int maxHealth = playerData->GetInt( "maxHealth" );
		bool isGoingToDie = playerData->GetInt( "isGoingToDie" ) != 0;
		bool isIncapacitated = playerData->GetInt( "isIncapacitated" ) != 0;
		bool isAlive = playerData->GetInt( "isAlive" ) != 0;
		if ( isAlive )
		{
			survivorHealthPanel->UpdateHealth( health, healthBuffer, maxHealth, isGoingToDie, isIncapacitated, false );
		}
		else
		{
			health = healthBuffer = 0;
			isGoingToDie = isIncapacitated = false;
			survivorHealthPanel->UpdateHealth( health, healthBuffer, maxHealth, isGoingToDie, isIncapacitated, false );
		}
	}

	//update score
	SetDialogVariable( "score", g_PR->GetPlayerScore( m_iPlayerIndex ) );
}

//--------------------------------------------------------------------------------------------------------
void InfectedStatsPanel::SetSelected( bool bSelected )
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
