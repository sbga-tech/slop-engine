//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Weapon selection handling
//
// $NoKeywords: $
//=============================================================================//

#ifndef HUD_WEAPONSELECTION_H
#define HUD_WEAPONSELECTION_H
#ifdef _WIN32
#pragma once
#endif

#include "hudelement.h"
#include "weapon_selection.h"
#include "keybindinglistener.h"

class C_BaseCombatWeapon;

//-----------------------------------------------------------------------------
// Purpose: cstrike weapon selection hud element
//-----------------------------------------------------------------------------
class CHudWeaponSelection : public CBaseHudWeaponSelection, public vgui::Panel, public IKeyBindingListener
{
	DECLARE_CLASS_SIMPLE( CHudWeaponSelection, vgui::Panel );

public:
	CHudWeaponSelection(const char *pElementName );
	~CHudWeaponSelection();

	// IKeyBindingListener
	virtual void OnKeyBindingChanged( int nSplitScreenSlot, ButtonCode_t buttonCode, char const *pchKeyName, char const *pchNewBinding );

	virtual bool ShouldDraw();
	virtual void OnWeaponPickup( C_BaseCombatWeapon *pWeapon );

	virtual void CycleToNextWeapon( void );
	virtual void CycleToPrevWeapon( void );
	virtual void SwitchToLastWeapon( void );

	virtual C_BaseCombatWeapon *GetWeaponInSlot( int iSlot, int iSlotPos );
	C_BaseCombatWeapon *GetFirstWeaponInSlot( int iSlot );
	virtual void SelectWeaponSlot( int iSlot );
	virtual void SelectWeapon( void );

	virtual C_BaseCombatWeapon	*GetSelectedWeapon( void )
	{ 
		return m_hSelectedWeapon;
	}

	virtual void OpenSelection( void );
	virtual void HideSelection( void );

	virtual void CancelWeaponSelection( void );

	virtual void LevelInit();

	void PulseSlot( int iSlot );

protected:
	virtual void OnThink();
	virtual void Paint();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	void DrawTextureForSlotWithKeyBoundTo( ButtonCode_t code, int x, int y, int w, int h, int iActiveSlot );
	void DrawTextureForSlot( int iSlot, int x, int y, int w, int h, int iActiveSlot );
	void DrawBackgroundBox( int x, int y, int w, int h );
	void DrawBackgroundBox_Selected( int x, int y, int w, int h );

	virtual bool IsWeaponSelectable()
	{ 
		if (IsInSelectionMode())
			return true;

		return false;
	}

	virtual bool IsHudMenuTakingInput();
	virtual bool IsHudMenuPreventingWeaponSelection();


private:
	C_TerrorWeapon *GetWeaponInPlayerSlot( C_TerrorPlayer *player, int slot );

	C_BaseCombatWeapon *FindNextWeaponInWeaponSelection(int iCurrentSlot, int iCurrentPosition, C_TerrorWeapon *startWeapon);
	C_BaseCombatWeapon *FindPrevWeaponInWeaponSelection(int iCurrentSlot, int iCurrentPosition, C_TerrorWeapon *startWeapon);

	virtual	void SetSelectedWeapon( C_BaseCombatWeapon *pWeapon ) 
	{ 
		m_hSelectedWeapon = pWeapon;
	}

	void DrawSlotBackground( int xpos, int ypos, int boxWide, int boxTall, int slot );

	CPanelAnimationVar( vgui::HFont, m_hNumberFont, "NumberFont", "HudSelectionNumbers" );
	CPanelAnimationVar( vgui::HFont, m_hTextFont, "TextFont", "HudSelectionText" );

	CPanelAnimationVarAliasType( float, m_flLargeBoxWide, "LargeBoxWide", "108", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flLargeBoxTall, "LargeBoxTall", "72", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flSmallBoxWide, "SmallBoxWide", "108", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flSmallBoxTall, "SmallBoxTall", "32", "proportional_float" );

	enum LoadoutDirType
	{
		LOADOUT_UP = 0,
		LOADOUT_DOWN,
		LOADOUT_LEFT,
		LOADOUT_RIGHT
	};
	CPanelAnimationVar( int, m_iBoxDirection, "BoxDirection", "0" );
	CPanelAnimationVarAliasType( float, m_flBoxGap, "BoxGap", "12", "proportional_float" );

	CPanelAnimationVarAliasType( float, m_flSelectionNumberXPos, "SelectionNumberXPos", "4", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flSelectionNumberYPos, "SelectionNumberYPos", "4", "proportional_float" );

	CPanelAnimationVarAliasType( float, m_flIconXPos, "IconXPos", "16", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flIconYPos, "IconYPos", "8", "proportional_float" );

	CPanelAnimationVar( vgui::HFont, m_hAmmo1Font, "Ammo1Font", "HudAmmo" );
	CPanelAnimationVar( Color, m_Ammo1Color, "Ammo1Color", "255 255 255 255" );
	CPanelAnimationVarAliasType( float, m_flAmmo1XPos, "Ammo1XPos", "16", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flAmmo1YPos, "Ammo1YPos", "8", "proportional_float" );

	CPanelAnimationVar( vgui::HFont, m_hAmmo2Font, "Ammo2Font", "HudSelectionText" );
	CPanelAnimationVar( Color, m_Ammo2Color, "Ammo2Color", "128 128 128 255" );
	CPanelAnimationVarAliasType( float, m_flAmmo2XPos, "Ammo2XPos", "16", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flAmmo2YPos, "Ammo2YPos", "8", "proportional_float" );

	CPanelAnimationVarAliasType( float, m_flTextYPos, "TextYPos", "54", "proportional_float" );

	CPanelAnimationVar( float, m_flAlphaOverride, "Alpha", "255" );
	CPanelAnimationVar( float, m_flSelectionAlphaOverride, "SelectionAlpha", "255" );


	CPanelAnimationVar( Color, m_TextColor, "TextColor", "SelectionTextFg" );
	CPanelAnimationVar( Color, m_NumberColor, "NumberColor", "SelectionNumberFg" );
	CPanelAnimationVar( Color, m_EmptyBoxColor, "EmptyBoxColor", "SelectionEmptyBoxBg" );
	CPanelAnimationVar( Color, m_BoxColor, "BoxColor", "SelectionBoxBg" );
	CPanelAnimationVar( Color, m_SelectedBoxColor, "SelectedBoxClor", "SelectionSelectedBoxBg" );

	CPanelAnimationVar( float, m_flWeaponPickupGrowTime, "SelectionGrowTime", "0.1" );

	CPanelAnimationVar( float, m_flTextScan, "TextScan", "1.0" );

	CPanelAnimationVar( int, m_iMaxSlots, "MaxSlots", "6" );
	CPanelAnimationVar( bool, m_bPlaySelectionSounds, "PlaySelectSounds", "1" );

	float m_flSlotPercent[WEAPON_MAX];

	int m_iPulseSlot;
	float m_flPulseExpireTime;
	CPanelAnimationVar( float, m_flPulseAlpha, "pulse_alpha", "1.0" );

	CHudTexture *m_pIconActiveBg;
	CHudTexture *m_pIconInactiveBg;

	wchar_t		m_wszBindingCaption[ 64 ];

	// 360 style panel vars
	CPanelAnimationVarAliasType( int, m_iPrimaryWeaponsYPos, "PrimaryWeaponsYPos", "0", "proportional_int" );

	CPanelAnimationVarAliasType( int, m_iPrimaryWeaponBoxWide, "PrimaryWeaponBoxWide", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iPrimaryWeaponBoxTall, "PrimaryWeaponBoxTall", "0", "proportional_int" );


	CPanelAnimationVarAliasType( int, m_iPrimaryWeaponWide, "PrimaryWeaponWide", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iPrimaryWeaponTall, "PrimaryWeaponTall", "0", "proportional_int" );

	CPanelAnimationVarAliasType( int, m_iMeleeWeaponX, "MeleeWeaponX", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iMeleeWeaponY, "MeleeWeaponY", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iMeleeWeaponWide, "MeleeWeaponWide", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iMeleeWeaponTall, "MeleeWeaponTall", "0", "proportional_int" );

	CPanelAnimationVarAliasType( int, m_iChainsawX, "ChainsawX", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iChainsawY, "ChainsawY", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iChainsawWide, "ChainsawWide", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iChainsawTall, "ChainsawTall", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iChainsawBarX, "ChainsawBarX", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iChainsawBarY, "ChainsawBarY", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iChainsawBarWide, "ChainsawBarWide", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iChainsawBarTall, "ChainsawBarTall", "0", "proportional_int" );

	CPanelAnimationVar( vgui::HFont, m_hPrimaryAmmoFont, "PrimaryAmmoFont", "HudAmmo" );
	CPanelAnimationVar( vgui::HFont, m_hReserveAmmoFont, "ReserveAmmoFont", "HudAmmoSmall" );
	CPanelAnimationVar( vgui::HFont, m_hPistolAmmoFont, "PistolAmmoFont", "HudAmmo" );

	CPanelAnimationVarAliasType( int, m_iPrimaryAmmoXPos, "PrimaryAmmoXPos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iPrimaryAmmoYPos, "PrimaryAmmoYPos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iReserveAmmoXPos, "ReserveAmmoXPos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iReserveAmmoYPos, "ReserveAmmoYPos", "0", "proportional_int" );

	CPanelAnimationVarAliasType( int, m_iM60AmmoXPos, "M60AmmoXPos", "26", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iM60AmmoYPos, "M60AmmoYPos", "7", "proportional_int" );

	CPanelAnimationVarAliasType( int, m_iAmmoIconXPos, "AmmoIconXPos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iAmmoIconYPos, "AmmoIconYPos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iAmmoIconSize, "AmmoIconSize", "0", "proportional_int" );

	CPanelAnimationVarAliasType( int, m_iSpecialAmmoXPos, "SpecialAmmoXPos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iSpecialAmmoYPos, "SpecialAmmoYPos", "0", "proportional_int" );

	CPanelAnimationVarAliasType( int, m_iPistolBoxWide, "PistolBoxWide", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iPistolBoxTall, "PistolBoxTall", "0", "proportional_int" );

	CPanelAnimationVarAliasType( int, m_iPistolWide, "PistolWide", "0", "proportional_int" );

	CPanelAnimationVarAliasType( float, m_flPrimaryBindingXPos, "PrimaryBindingXPos", "0", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flPrimaryBindingYPos, "PrimaryBindingYPos", "0", "proportional_float" );

	CPanelAnimationVarAliasType( float, m_flDPadXPos, "DPadXPos", "0", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flDPadYPos, "DPadYPos", "0", "proportional_float" );

	CPanelAnimationVarAliasType( float, m_flRightSideIndent, "RightSideIndent", "10", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flIconSize, "IconSize", "32", "proportional_float" );



	CPanelAnimationVar( vgui::HFont, m_hBindingsFont, "BindingsFont", "GameUIButtons" );

	CPanelAnimationVar( Color, m_SelectedItemColor, "SelectedItemColor", "255 0 0 255" );
	CPanelAnimationVar( Color, m_UnselectedItemColor, "ActiveItemColor", "255 255 255 255" );
	CPanelAnimationVar( Color, m_SelectedReserveAmmoColor, "SelectedReserveAmmoColor", "128 128 128 255" );
	CPanelAnimationVar( Color, m_UnselectedReserveAmmoColor, "UnselectedReserveAmmoColor", "128 128 128 255" );
	CPanelAnimationVar( Color, m_InactiveItemSlotColor, "InactiveItemColor", "100 100 100 255" );

	CHudTexture *m_pBlankBackground;
	CHudTexture *m_pDPadTexture;
	CHudTexture *m_pFlashlightTexture;
	CHudTexture *m_pFlashlightActiveTexture;
	CHudTexture *m_pPainPillsTexture;
	CHudTexture *m_pMedKitTexture;
	CHudTexture *m_pMolotovTexture;

	CHudTexture *m_pFireAmmoTexture;
	CHudTexture *m_pExplosiveAmmoTexture;

	// You should not need to add weapon textures here, they should go in the weapon script file, under the TextureData -> "weapon" section

	CHudTexture *m_pBackground;
};

#endif // HUD_WEAPONSELECTION_H