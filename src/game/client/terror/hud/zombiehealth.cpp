// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "hud_numericdisplay.h"
#include "iclientmode.h"
#include "clientterrorplayer.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterialvar.h"
#include "c_playerresource.h"
#include "con_nprint.h"

#include <vgui/ischeme.h>
#include <vgui/isurface.h>
#include <vgui/ilocalize.h>
#include "vgui/ivgui.h"
#include <keyvalues.h>
#include <vgui_controls/animationcontroller.h>
#include <vgui_controls/editablepanel.h>
#include <vgui_controls/label.h>
#include <vgui_controls/imagepanel.h>
#include "healthpanel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
class CHudZombieHealth : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudZombieHealth, vgui::EditablePanel );
	CHudZombieHealth( const char *pElementName );

	virtual bool ShouldDraw( void );
	virtual void OnTick( void );
	virtual void Init( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void LevelInit( void );

private:
	HealthPanel *m_healthPanel;
	ZombieClassType m_class;

	vgui::ImagePanel *m_pDuckingImage;

	int				m_nCachedHealth;
};


//--------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT( CHudZombieHealth )


//--------------------------------------------------------------------------------------------------------
CHudZombieHealth::CHudZombieHealth( const char *pElementName ) : CHudElement(pElementName), BaseClass( NULL, "HudZombieHealth" )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( HIDEHUD_PLAYERDEAD );

	m_class = NUM_ZOMBIE_CLASSES;
	m_healthPanel = NULL;
	m_nCachedHealth = -1;
}


//--------------------------------------------------------------------------------------------------------
void CHudZombieHealth::LevelInit( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CHudZombieHealth::Init( void )
{
	CEG_PROTECT_VIRTUAL( CHudZombieHealth_Init );
	// Make sure we get ticked...
	vgui::ivgui()->AddTickSignal( GetVPanel(), 50 );
}


//--------------------------------------------------------------------------------------------------------
void CHudZombieHealth::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	CEG_PROTECT_VIRTUAL( CHudZombieHealth_ApplySchemeSettings );

	bool bLeftAlign = false;

	static ConVarRef ss_verticalsplit( "ss_verticalsplit" );

	if ( ss_verticalsplit.IsValid() && ss_verticalsplit.GetBool() )
	{
		int iNumSplits = 0;
		FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
		{
			iNumSplits++;
		}

		if ( iNumSplits > 1 && GET_ACTIVE_SPLITSCREEN_SLOT() == 0 )
		{
			bLeftAlign = true;
		}
	}

	if ( bLeftAlign )
	{
		switch ( m_class )
		{
		case ZOMBIE_HUNTER:
		case ZOMBIE_SMOKER:
		case ZOMBIE_TANK:
			LoadControlSettings( "Resource/UI/HUD/ZombieHealthLeft_Large.res" );
			break;
		case ZOMBIE_BOOMER:
			LoadControlSettings( "Resource/UI/HUD/ZombieHealthLeft_Small.res" );
			break;
		}
	}
	else
	{
		switch ( m_class )
		{
		case ZOMBIE_CHARGER:
			LoadControlSettings( "Resource/UI/HUD/ChargerHealth.res" );
			break;
		case ZOMBIE_SPITTER:
			LoadControlSettings( "Resource/UI/HUD/SpitterHealth.res" );
			break;
		case ZOMBIE_JOCKEY:
			LoadControlSettings( "Resource/UI/HUD/JockeyHealth.res" );
			break;
		case ZOMBIE_HUNTER:
			LoadControlSettings( "Resource/UI/HUD/HunterHealth.res" );
			break;
		case ZOMBIE_SMOKER:
			LoadControlSettings( "Resource/UI/HUD/SmokerHealth.res" );
			break;
		case ZOMBIE_BOOMER:
			LoadControlSettings( "Resource/UI/HUD/BoomerHealth.res" );
			break;
		case ZOMBIE_TANK:
			LoadControlSettings( "Resource/UI/HUD/HunterHealth.res" );		// TANK now uses shorter healthbar to make room for ZombieTeamDisplay
			break;
		}
	}	

	m_healthPanel = dynamic_cast<HealthPanel *>( FindChildByName( "Health" ) );
	m_pDuckingImage = dynamic_cast<vgui::ImagePanel *>( FindChildByName("DuckingIcon" ) );

	BaseClass::ApplySchemeSettings( pScheme );

	m_nCachedHealth = -1;
}


//--------------------------------------------------------------------------------------------------------
bool CHudZombieHealth::ShouldDraw( void )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	return player &&
		player->IsAlive() &&
		player->GetTeamNumber() == TEAM_ZOMBIE &&
		!player->IsGhost() &&
		!player->IsInThirdPersonView() &&
		CHudElement::ShouldDraw();
}


//--------------------------------------------------------------------------------------------------------
void CHudZombieHealth::OnTick( void )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD_VGUI( GetSplitScreenPlayerSlot() );

	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !player )
		return;

	ZombieClassType oldClass = m_class;
	m_class = player->GetClass();
	if ( m_class != oldClass )
	{
		InvalidateLayout( true, true );
	}

	if ( m_healthPanel )
	{
		int health = player->GetHealth();
		if ( health != m_nCachedHealth )
		{
			m_nCachedHealth = health;
			SetDialogVariable( "HealthNumber", health );
		}

		m_healthPanel->UpdateHealth( health, 0, player->GetMaxHealth(), false, false, true );
	}

	bool bDucking = ( player->IsDucking() || player->IsDucked() ) &&
		( player->GetFlags() & FL_ONGROUND ) &&
		( player->m_nButtons & IN_DUCK );

	if ( m_pDuckingImage )
	{
		m_pDuckingImage->SetVisible( bDucking );
	}
}