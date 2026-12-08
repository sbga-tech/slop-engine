// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "abilitytimer.h"
#include "clientterrorplayer.h"
#include "abilities/baseability.h"
#include "vgui_controls/circularprogressbar.h"
#include "vgui_controls/imagepanel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
DECLARE_HUDELEMENT( CHudAbilityTimer );


//--------------------------------------------------------------------------------------------------------
CHudAbilityTimer::CHudAbilityTimer( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "CHudAbilityTimer" )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( HIDEHUD_PLAYERDEAD );

	m_bgImagePanel = new ImagePanel( this, "BackgroundImage" );
	m_abilityImagePanel = new ImagePanel( this, "AbilityImage" );

	m_abilityProgress = new CircularProgressBar( this, "Progress" );

	m_isActive = false;
	m_bgImageName = NULL;
	m_abilityImageName = NULL;
}

//--------------------------------------------------------------------------------------------------------
void CHudAbilityTimer::Reset( void )
{
	CEG_PROTECT_VIRTUAL( CHudAbilityTimer_Reset );
	Deactivate();
}

//--------------------------------------------------------------------------------------------------------
void CHudAbilityTimer::Paint( void )
{
	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if( pPlayer == NULL )
		return;
	const C_BaseAbility *ability = pPlayer->GetCustomAbility();
	if( ability == NULL )
		return;

	float progress = ability->GetTimerPercent();
	progress = clamp( progress, 0.0f, 1.0f );

	m_abilityProgress->SetProgress( progress );
	if ( ability->IsBeingSuppressed() )
	{
		m_abilityProgress->SetFgColor( m_abilitySurpressed );
		m_abilityImagePanel->SetDrawColor( m_abilitySurpressed );
	}
	else
	{
		if ( progress < 1.0f )
		{
			m_abilityProgress->SetFgColor( m_abilityCharging );
			m_abilityImagePanel->SetDrawColor( m_abilityCharging );
		}
		else
		{
			m_abilityProgress->SetFgColor( m_abilityReady );
			m_abilityImagePanel->SetDrawColor( m_abilityReady );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CHudAbilityTimer::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/HUD/AbilityTimerHud.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	m_abilityImagePanel->SetDrawColor( m_abilityCharging );

	m_abilityProgress->SetProgressDirection( CircularProgressBar::PROGRESS_CCW );
	m_abilityProgress->SetFgColor( m_abilityCharging );
}


//--------------------------------------------------------------------------------------------------------
bool CHudAbilityTimer::ShouldDraw( void )
{
	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if( pPlayer == NULL )
		return false;
	const C_BaseAbility *ability = pPlayer->GetCustomAbility();
	if( ability == NULL )
		return false;

    bool shouldBeOn = pPlayer->IsAlive();
	if ( shouldBeOn && pPlayer->IsGhost() )
		shouldBeOn = false;

	if ( pPlayer->IsInThirdPersonView() )
	{
		shouldBeOn = false;
	}

	bool isOn = m_isActive;
	if( shouldBeOn && !isOn )
	{
		// First time we find we should draw, so Activate.
		const char *background = ability->GetTimerBaseTexture();
		const char *foreground = ability->GetTimerProgressTexture();
		Activate(background, foreground);
	}
	else if( !shouldBeOn && isOn )
	{
		Deactivate();
	}
	else if ( isOn )
	{
		// check for texture changes
		const char *bgImageName = ability->GetTimerBaseTexture();
		const char *abilityImageName = ability->GetTimerProgressTexture();
		if ( !m_bgImageName || !m_abilityImageName || !FStrEq( bgImageName, m_bgImageName ) || !FStrEq( abilityImageName, m_abilityImageName ) )
		{
			Activate( bgImageName, abilityImageName );
		}
	}

	return m_isActive && CHudElement::ShouldDraw();
}


//--------------------------------------------------------------------------------------------------------
void CHudAbilityTimer::Activate( const char *backgroundImageName, const char *foregroundImageName )
{
	// Takes texture names in case someone wants to use it for some other weapon's readiness
	m_bgImageName = backgroundImageName;
	m_abilityImageName = foregroundImageName;

	m_isActive = true;
	m_bgImagePanel->SetImage( backgroundImageName );
	m_abilityImagePanel->SetImage( foregroundImageName );
}


//--------------------------------------------------------------------------------------------------------
void CHudAbilityTimer::Deactivate()
{
	m_isActive = false;
}


//--------------------------------------------------------------------------------------------------------
