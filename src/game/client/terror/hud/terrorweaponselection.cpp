//========= Copyright (c) 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "iclientmode.h"
#include "history_resource.h"
#include "iinput.h"
#include "cs_gamerules.h"

#include "clientterrorplayer.h"
#include "weapons/terrorweapon.h"
#include "weapons/meleeweaponinfo.h"

#include <keyvalues.h>
#include <vgui/ischeme.h>
#include <vgui/isurface.h>
#include <vgui/isystem.h>
#include <vgui_controls/animationcontroller.h>
#include <vgui_controls/panel.h>

#include "vgui/ilocalize.h"

#include <string.h>

#include "terrorshared.h"

#include "terrorweaponselection.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


extern ConVar gameui_ingame_menu_active;


DECLARE_HUDELEMENT( CHudWeaponSelection );

using namespace vgui;

#define LAST_INVENTORY_KEYBINDING "lastinv"

#if defined( _X360 )

	#define WEAPON_SELECTION_360_STYLE	1

#else

	#ifdef _DEBUG

		ConVar weapon_selection_360_style( "weapon_selection_360_style", "0" );
		#define WEAPON_SELECTION_360_STYLE	( weapon_selection_360_style.GetBool() )

	#else

		#define WEAPON_SELECTION_360_STYLE	IsX360()

	#endif

#endif	// _X360

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CHudWeaponSelection::CHudWeaponSelection( const char *pElementName ) : CBaseHudWeaponSelection(pElementName), BaseClass(NULL, "HudWeaponSelection")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( HIDEHUD_WEAPONSELECTION | HIDEHUD_PLAYERDEAD );

	for ( int slot=0; slot<MAX_WEAPONS; ++slot )
	{
		m_flSlotPercent[slot] = 0;
	}
	
	m_iPulseSlot = -1;
	m_flPulseExpireTime = 0;

	m_pIconActiveBg = m_pIconInactiveBg = NULL;

	m_wszBindingCaption[ 0 ] = 0;
	g_pKeyBindingListenerMgr->AddListenerForBinding( this, LAST_INVENTORY_KEYBINDING );
}

CHudWeaponSelection::~CHudWeaponSelection()
{
	g_pKeyBindingListenerMgr->RemoveListener( this );
}

//-----------------------------------------------------------------------------
// Purpose: sets up display for showing weapon pickup
//-----------------------------------------------------------------------------
void CHudWeaponSelection::OnWeaponPickup( C_BaseCombatWeapon *pWeapon )
{
	CEG_PROTECT_VIRTUAL( CHudWeaponSelection_OnWeaponPickup );

	MEM_ALLOC_CREDIT();
	C_TerrorWeapon *pTerrorWeapon = ToTerrorWeapon( pWeapon );

	IGameEvent *event = gameeventmanager->CreateEvent( "weapon_pickup" );
	if ( event && pTerrorWeapon )
	{
		event->SetInt( "context", GetSplitScreenPlayerSlot() );
		event->SetInt( "weaponid", pTerrorWeapon->GetWeaponID() );
		event->SetInt( "weaponslot", pTerrorWeapon->GetSlot() );
		event->SetInt( "dropped_by_infected", pTerrorWeapon->GetDroppedByInfectedGender() );
		gameeventmanager->FireEventClientSide( event );
	}
}

//-----------------------------------------------------------------------------
// Purpose: updates animation status
//-----------------------------------------------------------------------------
void CHudWeaponSelection::OnThink()
{
	int iMessageContext = vgui::ipanel()->GetMessageContextId( GetVPanel() );
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( iMessageContext );

	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return;

	C_BaseCombatWeapon *pSelectedWeapon = GetSelectedWeapon();
	if ( !pSelectedWeapon )
	{
		if ( pPlayer->GetTeamNumber() == TEAM_SURVIVOR && pPlayer->IsAlive() )
		{
			pSelectedWeapon = pPlayer->GetActiveWeapon();
		}
	}

	int iActiveSlot = -1;
	if ( pSelectedWeapon )
	{
		for ( int i = 0; i < WEAPON_MAX; ++i )
		{
			C_TerrorWeapon *weapon = assert_cast< C_TerrorWeapon * >(pPlayer->GetWeapon( i ));
			if ( weapon == pSelectedWeapon )
			{
				iActiveSlot = i;
				break;
			}
		}
	}

	for ( int slot=0; slot<WEAPON_MAX; ++slot )
	{
		bool isActiveSlot = ( slot == iActiveSlot );

		const float increaseSpeed = 10.0f;
		const float decreaseSpeed = 10.0f;
		UTIL_ApproachTarget( (isActiveSlot) ? 1 : 0, increaseSpeed, decreaseSpeed, &m_flSlotPercent[slot] );
	}
}

//-----------------------------------------------------------------------------
// Purpose: returns true if the CHudMenu should take slot1, etc commands
//-----------------------------------------------------------------------------
bool CHudWeaponSelection::IsHudMenuTakingInput()
{
	return CBaseHudWeaponSelection::IsHudMenuTakingInput();
}

//-----------------------------------------------------------------------------
// Purpose: returns true if the weapon selection hud should be hidden because
//          the CHudMenu is open
//-----------------------------------------------------------------------------
bool CHudWeaponSelection::IsHudMenuPreventingWeaponSelection()
{
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: returns true if the panel should draw
//-----------------------------------------------------------------------------
bool CHudWeaponSelection::ShouldDraw()
{
	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !pPlayer )
	{
		if ( IsInSelectionMode() )
		{
			HideSelection();
		}
		return false;
	}

	bool bret = CBaseHudWeaponSelection::ShouldDraw();
	if ( !bret )
		return false;

	if ( pPlayer->IsInThirdPersonView() )
		return false;

	if ( gameui_ingame_menu_active.GetBool() )
		return false;

	if ( pPlayer->GetTeamNumber() == TEAM_SURVIVOR && pPlayer->IsAlive() )
		return true;

	return ( m_bSelectionVisible ) ? true : false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudWeaponSelection::LevelInit()
{
	CHudElement::LevelInit();
	
	m_iMaxSlots = clamp( m_iMaxSlots, 0, MAX_WEAPON_SLOTS );

	m_flPulseExpireTime = 0;

	// We don't care about buttonCode, so we'll just invoke handler directly
	OnKeyBindingChanged( m_nSplitScreenPlayerSlot, (ButtonCode_t)-1, engine->Key_LookupBinding( LAST_INVENTORY_KEYBINDING ), LAST_INVENTORY_KEYBINDING );
}

//-----------------------------------------------------------------------------
// Purpose: Finds the first weapon in a slot, regardless of position
//-----------------------------------------------------------------------------
C_TerrorWeapon *CHudWeaponSelection::GetWeaponInPlayerSlot( C_TerrorPlayer *player, int slot )
{
	for ( int i = 0; i < WEAPON_MAX; ++i )
	{
		C_TerrorWeapon *weapon = player->GetTerrorWeapon( (CSWeaponID)i );

		if ( !weapon || !weapon->CanBeSelected() )
		{
			continue;
		}

		if ( weapon->GetWpnData().iSlot == slot )
		{
			return weapon;
		}
	}

	return NULL;
}


//--------------------------------------------------------------------------------------------------------
struct WeaponData
{
	int index;	// index in player's weapon array
	C_TerrorWeapon *weapon;
};


//--------------------------------------------------------------------------------------------------------
int weaponSortFunc( const WeaponData *weapon1, const WeaponData *weapon2 )
{
	// sort by slot first
	if ( weapon1->weapon->GetSlot() != weapon2->weapon->GetSlot() )
	{
		return weapon1->weapon->GetSlot() < weapon2->weapon->GetSlot();
	}

	// sort by weapon ID next
	if ( weapon1->weapon->GetWeaponID() != weapon2->weapon->GetWeaponID() )
	{
		return weapon1->weapon->GetWeaponID() < weapon2->weapon->GetWeaponID();
	}

	// identical weapons sort by player's carry index
	return weapon1->index < weapon2->index;
}


//--------------------------------------------------------------------------------------------------------
static void BuildLocalPlayerWeaponList( CUtlVector< WeaponData > &weapons, bool onlyDeployable = false )
{
	weapons.RemoveAll();

	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !pPlayer )
		return;

	for ( int i = 0; i < WEAPON_MAX; ++i )
	{
		C_TerrorWeapon *weapon = assert_cast< C_TerrorWeapon * >(pPlayer->GetWeapon( i ));

		if ( !weapon || !weapon->CanBeSelected() )
		{
			continue;
		}

		if ( onlyDeployable && !weapon->CanDeploy() )
		{
			continue;
		}

		WeaponData data = { i, weapon };
		weapons.AddToTail( data );
	}

	weapons.Sort( weaponSortFunc );
}


//--------------------------------------------------------------------------------------------------------
static void BuildLocalPlayerQuickswitchList( CUtlVector< WeaponData > &weapons )
{
	weapons.RemoveAll();

	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !pPlayer )
		return;

	for ( int i = 0; i < WEAPON_MAX; ++i )
	{
		C_TerrorWeapon *weapon = assert_cast< C_TerrorWeapon * >(pPlayer->GetWeapon( i ));

		if ( !weapon || !weapon->CanBeSelected() || !weapon->CanDeploy() )
		{
			continue;
		}

		if ( weapon->GetSlot() != WEAPON_SLOT_PRIMARY && weapon->GetSlot() != WEAPON_SLOT_SECONDARY )
		{
			continue;
		}

		WeaponData data = { i, weapon };
		weapons.AddToTail( data );
	}

	weapons.Sort( weaponSortFunc );
}


//--------------------------------------------------------------------------------------------------------
static void BuildLocalPlayerWeaponListForSlot( CUtlVector< WeaponData > &weapons, int slot )
{
	weapons.RemoveAll();

	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !pPlayer )
		return;

	for ( int i = 0; i < WEAPON_MAX; ++i )
	{
		C_TerrorWeapon *weapon = assert_cast< C_TerrorWeapon * >(pPlayer->GetWeapon( i ));

		if ( !weapon || !weapon->CanBeSelected() )
		{
			continue;
		}

		if ( weapon->GetSlot() != slot )
		{
			continue;
		}

		WeaponData data = { i, weapon };
		weapons.AddToTail( data );
	}

	weapons.Sort( weaponSortFunc );
}

void CHudWeaponSelection::DrawBackgroundBox( int x, int y, int w, int h )
{
	float flExpand = XRES(2);

	Color c(255,255,255,180);
	m_pBlankBackground->DrawSelfScalableCorners( x - flExpand, y - flExpand, w + flExpand * 2, h + flExpand * 2, 16, 16, XRES(4), XRES(4), c );
}

void CHudWeaponSelection::DrawBackgroundBox_Selected( int x, int y, int w, int h )
{
	float flExpand = XRES(4);

	Color c(255,255,255,180);
	m_pBackground->DrawSelfScalableCorners( x - flExpand, y - flExpand, w + flExpand * 2, h + flExpand * 2, 16, 16, XRES(8), XRES(8), c );
}

void CHudWeaponSelection::Paint( void )
{
	if (!ShouldDraw())
		return;

	C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !pPlayer )
		return;

	Color cWhite( 255, 255, 255, 255 );

	int wide, tall;
	int xpos, ypos;
	wchar_t wcAmmo[8];

	int panelWidth = GetWide();
	int panelTall = GetTall();

	xpos = panelWidth - m_iPrimaryWeaponBoxWide - m_flRightSideIndent;
	ypos = m_iPrimaryWeaponsYPos;

	int iActiveSlot = 0;
	CUtlVector< WeaponData > weapons;
	BuildLocalPlayerWeaponList( weapons );

	C_BaseCombatWeapon *pActiveWeapon = pPlayer->GetActiveWeapon();

	for ( int i=0; i<weapons.Count(); ++i )
	{
		WeaponData data = weapons[i];
		C_TerrorWeapon *pWeapon = data.weapon;

		if ( pWeapon && pWeapon == pActiveWeapon )
		{
			iActiveSlot = pWeapon->GetSlot();
			break;
		}
	}

	float flPrimaryBoxTall = m_iPrimaryWeaponBoxTall;

	// Primary Weapon Box
	C_TerrorWeapon *pPrimaryWeapon = ToTerrorWeapon( GetFirstWeaponInSlot( WEAPON_SLOT_PRIMARY ) );
	if ( pPrimaryWeapon )
	{
		// background

		float flPrimaryBoxWide = m_iPrimaryWeaponBoxWide;

		if ( iActiveSlot == WEAPON_SLOT_PRIMARY )
		{
			DrawBackgroundBox_Selected( xpos, ypos, flPrimaryBoxWide, flPrimaryBoxTall );
		}
		else
		{
			DrawBackgroundBox( xpos, ypos, m_iPrimaryWeaponBoxWide, m_iPrimaryWeaponBoxTall );
		}

		// We'll need this for several things below. . .
		int iUpgradedAmmoCount = pPrimaryWeapon->GetUpgradedPrimaryAmmoCount();

		Color slotColor = ( iActiveSlot == WEAPON_SLOT_PRIMARY ) ? m_SelectedItemColor : m_UnselectedItemColor;
		Color reserveAmmoColor = ( iActiveSlot == WEAPON_SLOT_PRIMARY ) ? m_SelectedReserveAmmoColor : m_UnselectedReserveAmmoColor;

		if ( m_iPulseSlot == WEAPON_SLOT_PRIMARY && gpGlobals->curtime < m_flPulseExpireTime )
		{
			slotColor[3] = m_flPulseAlpha;
			reserveAmmoColor[3] = m_flPulseAlpha;
		}

		const CHudTexture *pWeaponTexture = pPrimaryWeapon->GetSpriteInactive();	

		if ( !pPrimaryWeapon->UsesPrimaryAmmo() )
		{
			if ( pWeaponTexture )
			{
				pWeaponTexture->DrawSelf( xpos + m_iMeleeWeaponX, ypos + m_iMeleeWeaponY, m_iMeleeWeaponWide, m_iMeleeWeaponTall, slotColor );
			}
		}
		else
		{
			if ( pWeaponTexture )
			{
				float flWidth = (float)pWeaponTexture->Width() * ( (float)m_iPrimaryWeaponTall / (float)pWeaponTexture->Height() );
				float flHeight =  m_iPrimaryWeaponTall;
				int iWeaponPos = panelWidth - flWidth - m_flRightSideIndent;

				pWeaponTexture->DrawSelf( iWeaponPos, ypos - flHeight/2, (int)flWidth, (int)flHeight, slotColor );
			}

			// Split the ammo count into regular and upgraded bullets.
			int iPrimaryAmmo = pPrimaryWeapon->m_iClip1 - iUpgradedAmmoCount;
			if( iPrimaryAmmo < 0 )
			{
				iPrimaryAmmo = 0;
			}

			if( pPrimaryWeapon->HasUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO ) || pPrimaryWeapon->HasUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO ) )
			{
				iPrimaryAmmo = iUpgradedAmmoCount;
			}

			V_snwprintf( wcAmmo, sizeof(wcAmmo), L"%d", iPrimaryAmmo );
			surface()->DrawSetTextFont( m_hPrimaryAmmoFont );
			surface()->DrawSetTextColor( slotColor );
			surface()->GetTextSize( m_hPrimaryAmmoFont, wcAmmo, wide, tall );

			int iAmmoY = ypos + m_iPrimaryAmmoYPos;		
			int iAmmoX = xpos + m_iPrimaryAmmoXPos - wide;

			// Never has reserve ammo, and has to show 3 digits. Move it down a bit
			if ( pPrimaryWeapon->GetWeaponID() == WEAPON_RIFLE_M60 )
			{
				iAmmoY = ypos + m_iM60AmmoYPos; 
				iAmmoX = xpos + m_iM60AmmoXPos - wide;
			}

			surface()->DrawSetTextPos( iAmmoX, iAmmoY );
			surface()->DrawUnicodeString( wcAmmo );

			int iReserveAmmo = pPlayer->GetAmmoCount( pPrimaryWeapon->GetPrimaryAmmoType() );
			if ( iReserveAmmo > 0 && !pPrimaryWeapon->HasUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO ) && !pPrimaryWeapon->HasUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO ) )
			{
				V_snwprintf( wcAmmo, sizeof(wcAmmo), L"%d", iReserveAmmo );
				surface()->DrawSetTextFont( m_hReserveAmmoFont );
				surface()->DrawSetTextColor( reserveAmmoColor );
				surface()->GetTextSize( m_hReserveAmmoFont, wcAmmo, wide, tall );
				iAmmoY = ypos + m_iReserveAmmoYPos;

				surface()->DrawSetTextPos( xpos + m_iReserveAmmoXPos - wide, iAmmoY );
				surface()->DrawUnicodeString( wcAmmo );
			}

			// Draw the ammo type icon
			if( pPrimaryWeapon->HasUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO ) )
			{
				// fire ammo icon
				if ( m_pFireAmmoTexture )
				{
					int iIconY = ypos + m_iSpecialAmmoYPos;

					m_pFireAmmoTexture->DrawSelf( xpos + m_iSpecialAmmoXPos, iIconY, m_iAmmoIconSize, m_iAmmoIconSize, slotColor );
				}	
			}
			else if ( pPrimaryWeapon->HasUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO ) )
			{
				if ( m_pExplosiveAmmoTexture )
				{
					int iIconY = ypos + m_iSpecialAmmoYPos;

					m_pExplosiveAmmoTexture->DrawSelf( xpos + m_iSpecialAmmoXPos, iIconY, m_iAmmoIconSize, m_iAmmoIconSize, slotColor );
				}
			}
			else
			{
				// normal ammo icon
				const CHudTexture *pAmmoTexture = pPrimaryWeapon->GetSpriteAmmo();
				if ( pAmmoTexture )
				{
					int iIconY = ypos + m_iAmmoIconYPos;

					pAmmoTexture->DrawSelf( xpos + m_iAmmoIconXPos, iIconY, m_iAmmoIconSize, m_iAmmoIconSize, slotColor );
				}								   
			}
		}									   
	}

	ypos += flPrimaryBoxTall + XRES(2);

	// Pistol Box
	C_TerrorWeapon *pSecondaryWeapon = ToTerrorWeapon( GetFirstWeaponInSlot( WEAPON_SLOT_SECONDARY ) );
	if ( pSecondaryWeapon )
	{
		xpos = panelWidth - m_iPistolBoxWide - m_flRightSideIndent;

		float flPistolBoxTall = m_iPistolBoxTall;

		bool bSlotActive = ( iActiveSlot == WEAPON_SLOT_SECONDARY );
		
		if ( bSlotActive )
		{
			DrawBackgroundBox_Selected( xpos, ypos, m_iPistolBoxWide, flPistolBoxTall );
		}
		else
		{
			DrawBackgroundBox( xpos, ypos, m_iPistolBoxWide, m_iPistolBoxTall );
		}

		Color slotColor = ( bSlotActive ) ? m_SelectedItemColor : m_UnselectedItemColor;

		bool bUsesAmmo = pSecondaryWeapon->UsesPrimaryAmmo();
		bool bChainsaw = ( pSecondaryWeapon->GetWeaponID() == WEAPON_CHAINSAW );
	
		const CHudTexture *pWeaponTexture = ( pSecondaryWeapon->IsDualWielding() ) ? pSecondaryWeapon->GetSpriteDualInactive() : pSecondaryWeapon->GetSpriteInactive();
		if ( pWeaponTexture )
		{
			if ( m_iPulseSlot == WEAPON_SLOT_SECONDARY && gpGlobals->curtime < m_flPulseExpireTime )
			{
				slotColor[3] = m_flPulseAlpha;
			}

			if ( bChainsaw )
			{
				pWeaponTexture->DrawSelf( xpos + m_iChainsawX, ypos + m_iChainsawY, m_iChainsawWide, m_iChainsawTall, slotColor );
			}
			else if ( !bUsesAmmo )
			{
				pWeaponTexture->DrawSelf( xpos + m_iMeleeWeaponX, ypos + m_iMeleeWeaponY, m_iMeleeWeaponWide, m_iMeleeWeaponTall, slotColor );
			}
			else
			{
				xpos = panelWidth - m_flRightSideIndent - flPistolBoxTall - XRES(1);
				pWeaponTexture->DrawSelf( xpos, ypos, flPistolBoxTall, flPistolBoxTall, slotColor );
			}
		}

		if ( bChainsaw )
		{
			int x = xpos + m_iChainsawBarX;
			int y = ypos + m_iChainsawBarY;
			surface()->DrawSetColor( slotColor );
			surface()->DrawOutlinedRect( x, y, x + m_iChainsawBarWide, y + m_iChainsawBarTall );

			int iClip = pSecondaryWeapon->Clip1();
			int iMaxClip = pSecondaryWeapon->GetMaxClip1();

			float flPercent = (float)iClip / (float)iMaxClip;

			int barTall = (int)( (float)( m_iChainsawBarTall - 4 ) * flPercent );
			int barGap = ( m_iChainsawBarTall - 4 ) - barTall;

			int barX = x + 2;
			int barY = y + 2;
			int barWide = m_iChainsawBarWide - 4;
			
			surface()->DrawFilledRect(
				barX,
				barY + barGap,
				barX + barWide,
				barY + barGap + barTall );
		}
		else if ( bUsesAmmo )
		{
			int iPistolAmmo = pSecondaryWeapon->Clip1();
			V_snwprintf( wcAmmo, sizeof(wcAmmo), L"%d", iPistolAmmo );
			surface()->DrawSetTextFont( m_hPistolAmmoFont );
			surface()->DrawSetTextColor( slotColor );
			surface()->GetTextSize( m_hPistolAmmoFont, wcAmmo, wide, tall );
			// xpos is left side of pistol icon
			xpos -= XRES(2);
			surface()->DrawSetTextPos( xpos - wide, ypos + ( flPistolBoxTall - tall ) / 2 );
			surface()->DrawUnicodeString( wcAmmo );
		}	

		ypos += flPistolBoxTall + XRES(2);
	}

	if ( WEAPON_SELECTION_360_STYLE )
	{
		// Primary Weapon select Binding
		xpos = panelWidth - m_flRightSideIndent;
		ypos = m_flPrimaryBindingYPos;

		surface()->DrawSetTextFont( m_hBindingsFont );
		surface()->DrawSetTextColor( cWhite );

		int wide, tall;
		surface()->GetTextSize( m_hBindingsFont, m_wszBindingCaption, wide, tall );
		surface()->DrawSetTextPos( xpos - (wide>>1), ypos - (tall>>1) );
		surface()->DrawUnicodeString( m_wszBindingCaption );	

		int iDPadX = panelWidth - m_flRightSideIndent - ( 2 * m_flIconSize );
		int iDPadY = panelTall - ( 2 * m_flIconSize );

		// dpad
		m_pDPadTexture->DrawSelf( iDPadX, iDPadY, m_flIconSize, m_flIconSize, cWhite );

		int iSpacer = YRES(1);

		//up
		DrawBackgroundBox( iDPadX, iDPadY-m_flIconSize-iSpacer, m_flIconSize, m_flIconSize );

		if ( pPlayer->IsEffectActive( EF_DIMLIGHT ) )
		{
			m_pFlashlightActiveTexture->DrawSelf( iDPadX, iDPadY-m_flIconSize-iSpacer, m_flIconSize, m_flIconSize, cWhite );
		}
		else
		{
			m_pFlashlightTexture->DrawSelf( iDPadX, iDPadY-m_flIconSize-iSpacer, m_flIconSize, m_flIconSize, cWhite );
		}	

		// left
		DrawTextureForSlotWithKeyBoundTo( KEY_XBUTTON_LEFT, iDPadX-m_flIconSize-iSpacer, iDPadY, m_flIconSize, m_flIconSize, iActiveSlot );

		// down
		DrawTextureForSlotWithKeyBoundTo( KEY_XBUTTON_DOWN, iDPadX, iDPadY+m_flIconSize+iSpacer, m_flIconSize, m_flIconSize, iActiveSlot );

		// right
		DrawTextureForSlotWithKeyBoundTo( KEY_XBUTTON_RIGHT, iDPadX+m_flIconSize+iSpacer, iDPadY, m_flIconSize, m_flIconSize, iActiveSlot );
	}
	else
	{
		xpos = panelWidth - m_flIconSize - m_flRightSideIndent;

		// grenade
		DrawTextureForSlot( WEAPON_SLOT_GRENADES, xpos, ypos, m_flIconSize, m_flIconSize, iActiveSlot );

		ypos += m_flIconSize + XRES(2);

		// first aid
		DrawTextureForSlot( WEAPON_SLOT_FIRSTAID, xpos, ypos, m_flIconSize, m_flIconSize, iActiveSlot );

		ypos += m_flIconSize + XRES(2);

		// pills
		DrawTextureForSlot( WEAPON_SLOT_PAINPILLS, xpos, ypos, m_flIconSize, m_flIconSize, iActiveSlot );
	}
}

void CHudWeaponSelection::DrawTextureForSlotWithKeyBoundTo( ButtonCode_t code, int x, int y, int w, int h, int iActiveSlot )
{
	const char *pBinding = engine->Key_BindingForKey( code );
	if ( !pBinding )
		return;

	int iSlot = 0;

	// get the slot from the binding
	if ( 1 != sscanf( pBinding, "slot%d", &iSlot ) )
	{
		return;
	}

	// Binding is 1 based, slot is 0 based
	iSlot--;

	DrawTextureForSlot( iSlot, x, y, w, h, iActiveSlot );
}

void CHudWeaponSelection::DrawTextureForSlot( int iSlot, int x, int y, int w, int h, int iActiveSlot )
{
	const CHudTexture *pTex = NULL;
	bool bHasWeapon = false;

	C_TerrorWeapon *pWeapon = ToTerrorWeapon( GetFirstWeaponInSlot( iSlot ) );
	if ( pWeapon )
	{
		pTex = pWeapon->GetSpriteInactive();
		bHasWeapon = true;
	}
	else
	{
		// we don't have a weapon in this slot, put the default image there, it will be greyed out
		switch( iSlot )
		{
		case WEAPON_SLOT_GRENADES:
			pTex = m_pMolotovTexture;
			break;
		case WEAPON_SLOT_FIRSTAID:
			pTex = m_pMedKitTexture;
			break;
		case WEAPON_SLOT_PAINPILLS:
			pTex = m_pPainPillsTexture;
			break;
		default:
			break;
		}
	}

	bool bSlotActive = ( iSlot == iActiveSlot );

	if ( bSlotActive )
	{
		DrawBackgroundBox_Selected( x, y, w, h );
	}
	else
	{
		DrawBackgroundBox( x, y, w, h );
	}	

	Color slotColor = bSlotActive ? m_SelectedItemColor : m_UnselectedItemColor;

	if ( !bHasWeapon )
	{
		slotColor = m_InactiveItemSlotColor;
	}
	else if ( iSlot == m_iPulseSlot && gpGlobals->curtime < m_flPulseExpireTime )
	{
		slotColor[3] = m_flPulseAlpha;
	}

	if ( pTex )
	{
		pTex->DrawSelf( x, y, w, h, slotColor );
	}
}

//-----------------------------------------------------------------------------
// Purpose: draws a selection box
//-----------------------------------------------------------------------------
void CHudWeaponSelection::DrawSlotBackground( int xpos, int ypos, int boxWide, int boxTall, int slot )
{
	float percent = m_flSlotPercent[slot];

	if ( m_pIconActiveBg )
	{
		m_pIconActiveBg->DrawSelf( xpos, ypos, boxWide, boxTall, Color( 255, 255, 255, 255 * percent ) );
	}

	if ( m_pIconInactiveBg )
	{
		m_pIconInactiveBg->DrawSelf( xpos, ypos, boxWide, boxTall, Color( 255, 255, 255, 255 * ( 1 - percent ) ) );
	}
}

//-----------------------------------------------------------------------------
// Purpose: hud scheme settings
//-----------------------------------------------------------------------------
void CHudWeaponSelection::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetPaintBackgroundEnabled(false);

	// Precache critical font characters, dampens severity of these runtime hitches
	wchar_t *pCommonNumericChars = L"0123456789";
	vgui::surface()->PrecacheFontCharacters( m_hAmmo1Font, pCommonNumericChars );
	vgui::surface()->PrecacheFontCharacters( m_hAmmo2Font, pCommonNumericChars );

	m_pIconActiveBg = HudIcons().GetIcon( "WeaponBackgroundActive" );
	m_pIconInactiveBg = HudIcons().GetIcon( "WeaponBackgroundInactive" );

	wchar_t *pCommonBindingChars = L"0123456789";
	vgui::surface()->PrecacheFontCharacters( m_hPrimaryAmmoFont, pCommonBindingChars );

	//if ( WEAPON_SELECTION_360_STYLE )
	{
		pCommonBindingChars = L"ABXY";
		vgui::surface()->PrecacheFontCharacters( m_hBindingsFont, pCommonBindingChars );

		m_pDPadTexture = HudIcons().GetIcon( "icon_dpad" );
	}

	m_pFlashlightTexture = HudIcons().GetIcon( "icon_equip_flashlight" );
	m_pFlashlightActiveTexture = HudIcons().GetIcon( "icon_equip_flashlight_active" );
	m_pMedKitTexture = HudIcons().GetIcon( "icon_equip_medkit" );
	m_pMolotovTexture = HudIcons().GetIcon( "icon_equip_molotov" );
	m_pPainPillsTexture = HudIcons().GetIcon( "icon_equip_pills" );

	m_pFireAmmoTexture = HudIcons().GetIcon( "icon_incendiary_ammo" );
	m_pExplosiveAmmoTexture = HudIcons().GetIcon( "icon_explosive_ammo" );

	m_pBackground = HudIcons().GetIcon( "rounded_background_glow_green" );
	m_pBlankBackground = HudIcons().GetIcon( "rounded_background_noborder_green" );
}

//-----------------------------------------------------------------------------
// Purpose: Opens weapon selection control
//-----------------------------------------------------------------------------
void CHudWeaponSelection::OpenSelection( void )
{
	Assert(!IsInSelectionMode());

	CBaseHudWeaponSelection::OpenSelection();
	GetClientMode()->GetViewportAnimationController()->StartAnimationSequence("OpenWeaponSelectionMenu");
}

//-----------------------------------------------------------------------------
// Purpose: Closes weapon selection control
//-----------------------------------------------------------------------------
void CHudWeaponSelection::HideSelection( void )
{
	CBaseHudWeaponSelection::HideSelection();
	GetClientMode()->GetViewportAnimationController()->StartAnimationSequence("CloseWeaponSelectionMenu");
}

//-----------------------------------------------------------------------------
// Purpose: Returns the next available weapon item in the weapon selection
//-----------------------------------------------------------------------------
C_BaseCombatWeapon *CHudWeaponSelection::FindNextWeaponInWeaponSelection(int iCurrentSlot, int iCurrentPosition, C_TerrorWeapon *startWeapon)
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return NULL;

	CUtlVector< WeaponData > weapons;
	BuildLocalPlayerWeaponList( weapons, true );
	if ( !weapons.Count() )
		return NULL;

	if ( !startWeapon )
	{
		return weapons[0].weapon;
	}

	int index = 1;
	for ( int i=0; i<weapons.Count(); ++i )
	{
		if ( weapons[i].weapon == startWeapon )
		{
			index = i;
			break;
		}
	}

	--index;
	if ( index < 0 )
	{
		index = weapons.Count() - 1;
	}

	return weapons[index].weapon;
}

//-----------------------------------------------------------------------------
// Purpose: Returns the prior available weapon item in the weapon selection
//-----------------------------------------------------------------------------
C_BaseCombatWeapon *CHudWeaponSelection::FindPrevWeaponInWeaponSelection(int iCurrentSlot, int iCurrentPosition, C_TerrorWeapon *startWeapon)
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return NULL;

	CUtlVector< WeaponData > weapons;
	BuildLocalPlayerWeaponList( weapons, true );
	if ( !weapons.Count() )
		return NULL;

	if ( !startWeapon )
	{
		return weapons[0].weapon;
	}

	int index = -1;
	for ( int i=0; i<weapons.Count(); ++i )
	{
		if ( weapons[i].weapon == startWeapon )
		{
			index = i;
			break;
		}
	}

	++index;
	if ( index >= weapons.Count() )
	{
		index = 0;
	}

	return weapons[index].weapon;
}

//-----------------------------------------------------------------------------
// Purpose: Moves the selection to the next item in the menu
//-----------------------------------------------------------------------------
void CHudWeaponSelection::CycleToNextWeapon( void )
{
	// Get the local player.
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return;

	C_BaseCombatWeapon *pNextWeapon = NULL;
	if ( IsInSelectionMode() )
	{
		// find the next selection spot
		C_BaseCombatWeapon *pWeapon = GetSelectedWeapon();
		if ( !pWeapon )
			return;

		pNextWeapon = FindNextWeaponInWeaponSelection( pWeapon->GetSlot(), pWeapon->GetPosition(), assert_cast< C_TerrorWeapon * >( pWeapon ) );
	}
	else
	{
		// open selection at the current place
		pNextWeapon = pPlayer->GetActiveWeapon();
		if ( pNextWeapon )
		{
			pNextWeapon = FindNextWeaponInWeaponSelection( pNextWeapon->GetSlot(), pNextWeapon->GetPosition(), assert_cast< C_TerrorWeapon * >( pNextWeapon ) );
		}
	}

	if ( !pNextWeapon )
	{
		// wrap around back to start
		pNextWeapon = FindNextWeaponInWeaponSelection(-1, -1, NULL);
	}

	if ( pNextWeapon )
	{
		SetSelectedWeapon( pNextWeapon );

		if( hud_fastswitch.GetInt() > 0 )
		{
			SelectWeapon();
		}
		else if ( !IsInSelectionMode() )
		{
			OpenSelection();
		}

		// Play the "cycle to next weapon" sound
		if( m_bPlaySelectionSounds )
			pPlayer->EmitSound( "Player.WeaponSelectionMoveSlot" );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Moves the selection to the previous item in the menu
//-----------------------------------------------------------------------------
void CHudWeaponSelection::CycleToPrevWeapon( void )
{
	// Get the local player.
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return;

	if ( pPlayer->IsPlayerDead() )
		return;

	C_BaseCombatWeapon *pNextWeapon = NULL;
	if ( IsInSelectionMode() )
	{
		// find the next selection spot
		C_BaseCombatWeapon *pWeapon = GetSelectedWeapon();
		if ( !pWeapon )
			return;

		pNextWeapon = FindPrevWeaponInWeaponSelection( pWeapon->GetSlot(), pWeapon->GetPosition(), assert_cast< C_TerrorWeapon * >( pWeapon ) );
	}
	else
	{
		// open selection at the current place
		pNextWeapon = pPlayer->GetActiveWeapon();
		if ( pNextWeapon )
		{
			pNextWeapon = FindPrevWeaponInWeaponSelection( pNextWeapon->GetSlot(), pNextWeapon->GetPosition(), assert_cast< C_TerrorWeapon * >( pNextWeapon ) );
		}
	}

	if ( !pNextWeapon )
	{
		// wrap around back to end of weapon list
		pNextWeapon = FindPrevWeaponInWeaponSelection(MAX_WEAPON_SLOTS, MAX_WEAPON_POSITIONS, NULL);
	}

	if ( pNextWeapon )
	{
		SetSelectedWeapon( pNextWeapon );

		if( hud_fastswitch.GetInt() > 0 )
		{
			SelectWeapon();
		}
		else if ( !IsInSelectionMode() )
		{
			OpenSelection();
		}

		// Play the "cycle to next weapon" sound
		if( m_bPlaySelectionSounds )
			pPlayer->EmitSound( "Player.WeaponSelectionMoveSlot" );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Switches the last weapon the player was using
//-----------------------------------------------------------------------------
void CHudWeaponSelection::SwitchToLastWeapon( void )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !player )
		return;

	if ( player->IsPlayerDead() )
		return;

	CUtlVector< WeaponData > weapons;
	BuildLocalPlayerQuickswitchList( weapons );
	if ( !weapons.Count() )
		return;

	C_BaseCombatWeapon *startWeapon = player->GetActiveWeapon();
	C_BaseCombatWeapon *newWeapon = startWeapon;

	if ( !startWeapon )
	{
		newWeapon = weapons[weapons.Count()-1].weapon;
	}
	else
	{
		int index = 0;
		for ( int i=0; i<weapons.Count(); ++i )
		{
			if ( weapons[i].weapon == startWeapon )
			{
				index = i;
				break;
			}
		}

		--index;
		if ( index < 0 )
		{
			index = weapons.Count() - 1;
		}

		newWeapon = weapons[index].weapon;
	}

	::input->MakeWeaponSelection( newWeapon );
}

//-----------------------------------------------------------------------------
// Purpose: returns the weapon in the specified slot
//-----------------------------------------------------------------------------
C_BaseCombatWeapon *CHudWeaponSelection::GetWeaponInSlot( int iSlot, int iSlotPos )
{
	C_BasePlayer *player = C_BasePlayer::GetLocalPlayer();
	if ( !player )
		return NULL;

	if ( player->IsPlayerDead() )
		return NULL;

	for ( int i = 0; i < MAX_WEAPONS; i++ )
	{
		C_BaseCombatWeapon *pWeapon = player->GetWeapon(i);
		
		if ( pWeapon == NULL )
			continue;

		if ( pWeapon->GetSlot() == iSlot && pWeapon->GetPosition() == iSlotPos )
			return pWeapon;
	}

	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: returns the weapon in the specified slot with the lowest position
//-----------------------------------------------------------------------------
C_BaseCombatWeapon *CHudWeaponSelection::GetFirstWeaponInSlot( int iSlot )
{
	C_BasePlayer *player = C_BasePlayer::GetLocalPlayer();
	if ( !player )
		return NULL;

	if ( player->IsPlayerDead() )
		return NULL;

	C_BaseCombatWeapon *pLowestSlotPositionWeapon = NULL;
	int iLowestSlotPosition = 999;

	for ( int i = 0; i < MAX_WEAPONS; i++ )
	{
		C_BaseCombatWeapon *pWeapon = player->GetWeapon(i);

		if ( pWeapon == NULL )
			continue;

		if ( pWeapon->GetSlot() == iSlot )
		{
			if ( pWeapon->GetPosition() < iLowestSlotPosition )
			{
				iLowestSlotPosition = pWeapon->GetPosition();
				pLowestSlotPositionWeapon = pWeapon;
			}
		}
	}

	return pLowestSlotPositionWeapon;
}


//-----------------------------------------------------------------------------
// Purpose: Player has chosen to draw the currently selected weapon
//-----------------------------------------------------------------------------
void CHudWeaponSelection::SelectWeapon( void )
{
	if ( !GetSelectedWeapon() )
	{
		engine->ClientCmd_Unrestricted( "cancelselect\n" );
		return;
	}

	C_BasePlayer *player = C_BasePlayer::GetLocalPlayer();
	if ( !player )
		return;

	C_BaseCombatWeapon *activeWeapon = player->GetActiveWeapon();

	// Don't allow selections of weapons that can't be selected (out of ammo, etc)
	if ( !GetSelectedWeapon()->CanBeSelected() )
	{
		player->EmitSound( "Player.DenyWeaponSelection" );
	}
	else
	{
		// Only play the "weapon selected" sound if they are selecting
		// a weapon different than the one that is already active.
		if (GetSelectedWeapon() != activeWeapon)
		{
			// Play the "weapon selected" sound
			player->EmitSound( "Player.WeaponSelected" );
		}

		SetWeaponSelected();
	
		m_hSelectedWeapon = NULL;
	
		engine->ClientCmd_Unrestricted( "cancelselect\n" );

	}
}

//-----------------------------------------------------------------------------
// Purpose: Abort selecting a weapon
//-----------------------------------------------------------------------------
void CHudWeaponSelection::CancelWeaponSelection()
{
	C_BasePlayer *player = C_BasePlayer::GetLocalPlayer();
	if ( !player )
		return;

	// Fastswitches happen in a single frame, so the Weapon Selection HUD Element isn't visible
	// yet, but it's going to be next frame. We need to ask it if it thinks it's going to draw,
	// instead of checking it's IsActive flag.
	if ( ShouldDraw() )
	{
		HideSelection();

		m_hSelectedWeapon = NULL;
	}
	else
	{
		engine->ClientCmd_Unrestricted("escape");
	}
}


//-----------------------------------------------------------------------------
// Purpose: Moves selection to the specified slot
//-----------------------------------------------------------------------------
void CHudWeaponSelection::SelectWeaponSlot( int iSlot )
{
	// iSlot is one higher than it should be, since it's the number key, not the 0-based index into the weapons
	--iSlot;

	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !player )
		return;

	if ( player->IsPlayerDead() )
		return;

	CUtlVector< WeaponData > weapons;
	BuildLocalPlayerWeaponListForSlot( weapons, iSlot );
	if ( !weapons.Count() )
		return;

	C_BaseCombatWeapon *startWeapon = player->GetActiveWeapon();
	C_BaseCombatWeapon *newWeapon = startWeapon;

	if ( !startWeapon )
	{
		if ( weapons.Count() )
		{
			newWeapon = weapons[weapons.Count()-1].weapon;
		}
		else
		{
			return;
		}
	}
	else
	{
		int index = 0;
		for ( int i=0; i<weapons.Count(); ++i )
		{
			if ( weapons[i].weapon == startWeapon )
			{
				index = i;
				break;
			}
		}

		--index;
		if ( index < 0 )
		{
			index = weapons.Count() - 1;
		}

		newWeapon = weapons[index].weapon;

#if defined( _X360 )
		if( newWeapon == startWeapon && hud_backswap.GetBool() )
		{
			// This is the same weapon we started with. If it's not already a rifle or pistol, whip out the rifle.
			if( startWeapon->GetSlot() != WEAPON_SLOT_SECONDARY && startWeapon->GetSlot() != WEAPON_SLOT_PRIMARY )
			{
				// Add one to the slot we really want to access, since this weapon selection code is designed
				// around the use of number keys to select weapons (pressing 1 on the keyboard really means you
				// want the weapon in slot 0, etc.). So we add one knowing the code is going to subtract it again
				// If the player has nothing in the rifle slot, try the pistol slot. If the player has no pistol
				// (impossible) nothing at all will happen. (sjb)
				C_BaseCombatWeapon *pRifle = player->Weapon_GetSlot( WEAPON_SLOT_PRIMARY );
				if( pRifle )
				{
					SelectWeaponSlot( WEAPON_SLOT_PRIMARY + 1 );
				}
				else
				{
					SelectWeaponSlot( WEAPON_SLOT_SECONDARY + 1 );
				}

				return;
			}
		}
#endif
	}

	::input->MakeWeaponSelection( newWeapon );
}

void CHudWeaponSelection::PulseSlot( int iSlot )
{
	m_iPulseSlot = iSlot;
	m_flPulseExpireTime = gpGlobals->curtime + 5.0;		// incase we get our animation interrupted and the alpha ends up in a bad state
	GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "PulsePickedUpWeaponSlot" );
}

// IKeyBindingListener
void CHudWeaponSelection::OnKeyBindingChanged( int nSplitScreenSlot, ButtonCode_t buttonCode, char const *pchKeyName, char const *pchNewBinding )
{
	// Only care about the player this HUD is associated with
	if ( nSplitScreenSlot != m_nSplitScreenPlayerSlot )
		return;

	if ( !Q_stricmp( pchNewBinding, LAST_INVENTORY_KEYBINDING ) )
	{
		// Msg( "[%d %d] Handling %s bound to %s\n", GET_ACTIVE_SPLITSCREEN_SLOT(), m_nSplitScreenPlayerSlot, pchKeyName, pchNewBinding );

		char szBinding[ 256 ];

		// Turn localized string into icon character
		Q_snprintf( szBinding, sizeof( szBinding ), "#GameUI_Icons_%s", pchKeyName );
		g_pVGuiLocalize->ConstructString( m_wszBindingCaption, sizeof( m_wszBindingCaption ), g_pVGuiLocalize->Find( szBinding ), 0 );
	}
}
