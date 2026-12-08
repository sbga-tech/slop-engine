// AmmoPanel.cpp
// Ammo HUD panel
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "hud_numericdisplay.h"
#include "iclientmode.h"
#include "ihudlcd.h"
#include "vgui/ilocalize.h"
#include "clientterrorplayer.h"
#include "weapons/terrorweapon.h"

#include <vgui/isurface.h>
#include <vgui_controls/animationcontroller.h>

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"



//--------------------------------------------------------------------------------------------------------
// Displays current ammunition level
class CHudAmmo : public CHudNumericDisplay, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudAmmo, CHudNumericDisplay );

public:
	CHudAmmo( const char *pElementName );
	void Init( void );
	void VidInit( void );

	void SetAmmo(int ammo, bool playAnimation);
	void SetAmmo2(int ammo2, bool playAnimation);
		
protected:
	virtual void OnThink();
	virtual void Paint( void );
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	
private:
	CHandle< C_BaseCombatWeapon > m_hCurrentActiveWeapon;
	int		m_iAmmo;
	int		m_iAmmo2;

	bool	m_bUsesClips;

	int		m_iAdditiveWhiteID;

	CPanelAnimationVarAliasType( float, digit_xpos, "digit_xpos", "50", "proportional_float" );
	CPanelAnimationVarAliasType( float, digit_ypos, "digit_ypos", "2", "proportional_float" );
	CPanelAnimationVarAliasType( float, digit2_xpos, "digit2_xpos", "0", "proportional_float" );
	CPanelAnimationVarAliasType( float, digit2_ypos, "digit2_ypos", "0", "proportional_float" );

	CPanelAnimationVar( Color, m_TextColor, "TextColor", "Ammo.FgColor" );
	CPanelAnimationVar( vgui::HFont, m_hNumberFont, "NumberFont", "HudNumbers" );
	CPanelAnimationVar( vgui::HFont, m_hTextFont, "AmmoFont", "HudAmmo" );
};

DECLARE_HUDELEMENT( CHudAmmo );


//--------------------------------------------------------------------------------------------------------
CHudAmmo::CHudAmmo( const char *pElementName ) : BaseClass(NULL, "HudAmmo"), CHudElement( pElementName )
{
	m_iAdditiveWhiteID = vgui::surface()->CreateNewTextureID();
	vgui::surface()->DrawSetTextureFile( m_iAdditiveWhiteID, "vgui/white_additive" , true, false);

	SetHiddenBits( HIDEHUD_HEALTH | HIDEHUD_PLAYERDEAD | HIDEHUD_WEAPONSELECTION );

	hudlcd->SetGlobalStat( "(ammo_primary)", "0" );
	hudlcd->SetGlobalStat( "(ammo_secondary)", "0" );
	hudlcd->SetGlobalStat( "(weapon_print_name)", "" );
	hudlcd->SetGlobalStat( "(weapon_name)", "" );
}


//--------------------------------------------------------------------------------------------------------
void CHudAmmo::Init( void )
{
	m_iAmmo		= -1;
	m_iAmmo2	= -1;
}


//--------------------------------------------------------------------------------------------------------
void CHudAmmo::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetFgColor(GetSchemeColor("FgColor", pScheme));
	SetBgColor(GetSchemeColor("BgColor", pScheme));

	// Precache critical font characters, dampens severity of these runtime hitches
	wchar_t *pCommonChars = L"0123456789";
	vgui::surface()->PrecacheFontCharacters( m_hNumberFont, pCommonChars );
}


//--------------------------------------------------------------------------------------------------------
void CHudAmmo::VidInit( void )
{
}


//--------------------------------------------------------------------------------------------------------
// called every frame to get ammo info from the weapon
void CHudAmmo::OnThink( void )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	C_TerrorWeapon *weapon = (localPlayer) ? localPlayer->GetActiveTerrorWeapon() : NULL;

	hudlcd->SetGlobalStat( "(weapon_print_name)", weapon ? weapon->GetPrintName() : " " );
	hudlcd->SetGlobalStat( "(weapon_name)", weapon ? weapon->GetName() : " " );

	if ( !weapon || !localPlayer || !weapon->UsesPrimaryAmmo() || weapon->GetMaxClip1() < 2 || !weapon->IsWeaponVisible() )
	{
		hudlcd->SetGlobalStat( "(ammo_primary)", "n/a" );
		hudlcd->SetGlobalStat( "(ammo_secondary)", "n/a" );

		SetPaintEnabled(false);
		SetPaintBackgroundEnabled(false);
		return;
	}
	else
	{
		SetPaintEnabled(true);
		SetPaintBackgroundEnabled(true);
	}

	// get the ammo in our clip
	int ammo1 = weapon->Clip1();
	int ammo2;
	if (ammo1 < 0)
	{
		// we don't use clip ammo, just use the total ammo count
		ammo1 = localPlayer->GetAmmoCount(weapon->GetPrimaryAmmoType());
		ammo2 = 0;
	}
	else
	{
		// we use clip ammo, so the second ammo is the total ammo
		ammo2 = localPlayer->GetAmmoCount(weapon->GetPrimaryAmmoType());
	}

	hudlcd->SetGlobalStat( "(ammo_primary)", VarArgs( "%d", ammo1 ) );
	hudlcd->SetGlobalStat( "(ammo_secondary)", VarArgs( "%d", ammo2 ) );

	if (weapon == m_hCurrentActiveWeapon)
	{
		// same weapon, just update counts
		SetAmmo(ammo1, true);
		SetAmmo2(ammo2, true);
	}
	else
	{
		// diferent weapon, change without triggering
		SetAmmo(ammo1, false);
		SetAmmo2(ammo2, false);

		// update whether or not we show the total ammo display
		if (weapon->UsesClipsForAmmo1() && weapon->ShouldDrawExtraAmmo())
		{
			m_bUsesClips = true;

		}
		else
		{
			m_bUsesClips = false;
		}

		m_hCurrentActiveWeapon = weapon;
	}
}


//--------------------------------------------------------------------------------------------------------
// Updates ammo display
void CHudAmmo::SetAmmo(int ammo, bool playAnimation)
{
	if (ammo != m_iAmmo)
	{
		m_iAmmo = ammo;
	}

	SetDisplayValue(ammo);
}


//--------------------------------------------------------------------------------------------------------
// Updates 2nd ammo display
void CHudAmmo::SetAmmo2(int ammo2, bool playAnimation)
{
	if (ammo2 != m_iAmmo2)
	{
		m_iAmmo2 = ammo2;
	}
}


//--------------------------------------------------------------------------------------------------------
void CHudAmmo::Paint( void )
{
	int targetAlpha = GetAlpha();

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer || localPlayer->IsInThirdPersonView() )
	{
		targetAlpha = 0;
	}
	else
	{
		targetAlpha = 255;
	}

	SetAlpha( targetAlpha );
	if ( !targetAlpha )
		return;

	int x, y;
	x = digit_xpos;
	y = digit_ypos;

	// Assume constant width font
	int charWidth = vgui::surface()->GetCharacterWidth( m_hNumberFont, '0' );

	int digits = clamp( log10((double)m_iAmmo)+1, 1, 3 );

	x += ( 2 - digits ) * charWidth;

	// draw primary ammo
	vgui::surface()->DrawSetTextColor( m_TextColor );
	PaintNumbers( m_hNumberFont, x, y, m_iAmmo );

	//draw reserve ammo
	if( m_bUsesClips )
	{
		digits = clamp( log10((double)m_iAmmo2)+1, 1, 3 );

		// draw secondary ammo
		vgui::surface()->DrawSetTextColor( m_TextColor );
		PaintNumbers( m_hNumberFont, digit2_xpos, digit2_ypos, m_iAmmo2 );
	}
}


//--------------------------------------------------------------------------------------------------------
