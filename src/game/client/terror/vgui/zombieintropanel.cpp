//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "zombieintropanel.h"
#include <keyvalues.h>
#include "clientterrorplayer.h"
#include "clientterrorplayerresource.h"
#include "vgui/isurface.h"
#include "terrorclientmode.h"
#include "vgui_controls/animationcontroller.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//--------------------------------------------------------------------------------------------------------
class SimpleMouseoverButton : public Button
{
	DECLARE_CLASS_SIMPLE( SimpleMouseoverButton, Button );

public:
	SimpleMouseoverButton( Panel *parent, const char *panelName, const char *text ) : Button( parent, panelName, text )
	{
	}

	virtual void OnCursorEntered() 
	{
		BaseClass::OnCursorEntered();

		if ( !IsEnabled() )
			return;

		KeyValues *msg = new KeyValues( "Mouseover", "panelName", GetName() );
		PostActionSignal(msg);
	}

	virtual void Paint( void )
	{
		SetPaintBorderEnabled( false );
		SetPaintBackgroundEnabled( false );
		BaseClass::Paint();
	}
};


//--------------------------------------------------------------------------------------------------------
bool s_isZombieIntroPanelOpen = false;
bool IsZombieIntroPanelOpen( void )
{
	return s_isZombieIntroPanelOpen;
}


//--------------------------------------------------------------------------------------------------------
CZombieIntroPanel::CZombieIntroPanel( IViewPort *pViewPort ) : CTerrorViewportPanel( pViewPort, PANEL_ZOMBIE_INTRO )
{
	new SimpleMouseoverButton( this, "OverviewButton", "Overview" );
	new SimpleMouseoverButton( this, "HunterButton", "Hunter" );
	new SimpleMouseoverButton( this, "SmokerButton", "Smoker" );
	new SimpleMouseoverButton( this, "BoomerButton", "Boomer" );
	new SimpleMouseoverButton( this, "TankButton", "Tank" );
}


//--------------------------------------------------------------------------------------------------------
CZombieIntroPanel::~CZombieIntroPanel()
{
	s_isZombieIntroPanelOpen = false;
	TerrorClientMode *clientmode = GetTerrorClientMode();
	if ( clientmode )
	{
		clientmode->RemoveHudPosition( TerrorClientMode::HUD_POSITION_INTRO );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CZombieIntroPanel::HasInputElements( void )
{
	return true;
}


//--------------------------------------------------------------------------------------------------------
void CZombieIntroPanel::OnMouseover( const char *panelName )
{
	ZombieClassType zombieClass = NUM_ZOMBIE_CLASSES;
	if ( FStrEq( panelName, "OverviewButton" ) )
	{
		SetControlString( "Description", "#L4D_pz_spawn_overview" );
	}
	else if ( FStrEq( panelName, "HunterButton" ) )
	{
		SetControlString( "Description", "#L4D_pz_spawn_hunter" );
		zombieClass = ZOMBIE_HUNTER;
	}
	else if ( FStrEq( panelName, "SmokerButton" ) )
	{
		SetControlString( "Description", "#L4D_pz_spawn_boomer" );
		zombieClass = ZOMBIE_SMOKER;
	}
	else if ( FStrEq( panelName, "BoomerButton" ) )
	{
		SetControlString( "Description", "#L4D_pz_spawn_smoker" );
		zombieClass = ZOMBIE_BOOMER;
	}
	else if ( FStrEq( panelName, "TankButton" ) )
	{
		SetControlString( "Description", "#L4D_pz_spawn_tank" );
		zombieClass = ZOMBIE_TANK;
	}

	SetControlVisible( "OverviewBackgroundActive", (zombieClass == NUM_ZOMBIE_CLASSES) );
	SetControlVisible( "OverviewBackgroundInactive", (zombieClass != NUM_ZOMBIE_CLASSES) );
	SetControlVisible( "HunterBackgroundActive", (zombieClass == ZOMBIE_HUNTER) );
	SetControlVisible( "HunterBackgroundInactive", (zombieClass != ZOMBIE_HUNTER) );
	SetControlVisible( "SmokerBackgroundActive", (zombieClass == ZOMBIE_SMOKER) );
	SetControlVisible( "SmokerBackgroundInactive", (zombieClass != ZOMBIE_SMOKER) );
	SetControlVisible( "BoomerBackgroundActive", (zombieClass == ZOMBIE_BOOMER) );
	SetControlVisible( "BoomerBackgroundInactive", (zombieClass != ZOMBIE_BOOMER) );
	SetControlVisible( "TankBackgroundActive", (zombieClass == ZOMBIE_TANK) );
	SetControlVisible( "TankBackgroundInactive", (zombieClass != ZOMBIE_TANK) );
}


//--------------------------------------------------------------------------------------------------------
void CZombieIntroPanel::Update( void )
{
	SetKeyBoardInputEnabled( false );

	if ( m_hintTimer.IsElapsed() )
	{
		m_hintTimer.Start( 10.0f );

		const char *hints[] = {
			"#L4D_Hint_pz_falling",
			"#L4D_Hint_pz_glows",
			"#L4D_Hint_pz_ledge_hanger",
			"#L4D_Hint_pz_bash",
			"#L4D_Hint_pz_break_doors",

			"#L4D_Hint_hunter_leap",
			"#L4D_Hint_hunter_leap_aim",
			"#L4D_Hint_hunter_push",
			"#L4D_Hint_hunter_wallkick",
			"#L4D_Hint_hunter_pounce",
			"#L4D_Hint_hunter_pounce_committed",
			"#L4D_Hint_hunter_pounce_defense",
			"#L4D_Hint_hunter_pounce_incaps",

			"#L4D_Hint_smoker_choke",
			"#L4D_Hint_smoker_choke_committed",
			"#L4D_Hint_smoker_death_cloud",
			"#L4D_Hint_smoker_poison",

			"#L4D_Hint_boomer_slow",
			"#L4D_Hint_boomer_pop",
			"#L4D_Hint_boomer_bomb",
			"#L4D_Hint_boomer_vomit",
			"#L4D_Hint_boomer_vomit_blind",
			"#L4D_Hint_boomer_it",
			"#L4D_Hint_boomer_recharge",
			"#L4D_Hint_boomer_vomit_no_move",

			"#L4D_Hint_tank_health",
			"#L4D_Hint_tank_self_control",
			"#L4D_Hint_tank_throw",
			"#L4D_Hint_tank_attack_incaps",
			"#L4D_Hint_tank_break_walls",
			"#L4D_Hint_tank_punch_cars",
		};

		int hintIndex = RandomInt( 0, ARRAYSIZE( hints ) - 1 );
		UTIL_SetControlStringWithKeybindings( this, "HintText", hints[hintIndex] );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CZombieIntroPanel::NeedsUpdate( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
	{
		return false;
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CZombieIntroPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings("Resource/UI/ZombieIntroPanel.res");

	BaseClass::ApplySchemeSettings( pScheme );

	OnMouseover( "OverviewButton" );

	m_hintTimer.Start( 0.0f );
}


//--------------------------------------------------------------------------------------------------------
void CZombieIntroPanel::ShowPanel( bool bShow )
{
	if ( BaseClass::IsVisible() == bShow )
		return;

	SetVisible( bShow );
	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	if ( bShow )
	{
		LoadControlSettings("Resource/UI/ZombieIntroPanel.res");
		InvalidateLayout( false, true );
	}

	TerrorClientMode *clientmode = GetTerrorClientMode();
	if ( clientmode )
	{
		if ( bShow )
		{
			clientmode->AddHudPosition( TerrorClientMode::HUD_POSITION_INTRO );
		}
		else
		{
			clientmode->RemoveHudPosition( TerrorClientMode::HUD_POSITION_INTRO );
		}
	}

	s_isZombieIntroPanelOpen = bShow;
}


//--------------------------------------------------------------------------------------------------------
