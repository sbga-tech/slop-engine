//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "upgrademenu.h"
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
CUpgradeMenu::CUpgradeMenu( IViewPort *pViewPort ) : BaseClass( pViewPort, PANEL_UPGRADE )
{
}


//--------------------------------------------------------------------------------------------------------
CUpgradeMenu::~CUpgradeMenu()
{
}


//--------------------------------------------------------------------------------------------------------
void CUpgradeMenu::OnCommand( const char *command )
{
	Close();
}


//--------------------------------------------------------------------------------------------------------
void CUpgradeMenu::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings("Resource/UI/UpgradeMenu.res");
	BaseClass::ApplySchemeSettings( pScheme );
	OnUpgradeChanged();
}


//--------------------------------------------------------------------------------------------------------
void CUpgradeMenu::SetData( KeyValues *data )
{
	m_upgrade = (SurvivorUpgradeType)data->GetInt( "upgrade" );
	OnUpgradeChanged();
}


//--------------------------------------------------------------------------------------------------------
void CUpgradeMenu::OnUpgradeChanged( void )
{
	const UpgradeInfo *info = GetUpgradeInfo( m_upgrade );
	if ( info )
	{
		SetControlString( "UpgradeName", info->m_fancyName );
		SetControlString( "UpgradeDescription", info->m_description );

		switch ( info->m_duration )
		{
		case UPGRADE_PERMANENT:
			SetControlString( "UpgradeDuration", "#L4D_Upgrade_Permanent" );
			break;
		case UPGRADE_EXPIRE_NEXT_CHECKPOINT:
			SetControlString( "UpgradeDuration", "#L4D_Upgrade_ExpireNextCheckpoint" );
			break;
		case UPGRADE_EXPIRE_WHEN_USED:
			SetControlString( "UpgradeDuration", "#L4D_Upgrade_ExpireWhenUsed" );
			break;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
