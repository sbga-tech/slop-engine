//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: See header file
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "itempickup.h"
#include "iclientmode.h"
#include "iconpanel.h"
#include <vgui_controls/animationcontroller.h>
#include "cs_weapon_parse.h"
#include "terrorweaponselection.h"
#include "clientterrorplayer.h"
#include "weapons/terrorgun.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

DECLARE_HUDELEMENT( CItemPickupPanel );

//------------------------------------
CItemPickupPanel::CItemPickupPanel( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, pElementName )
{		
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	for ( int i=0;i<ITEM_PICKUP_NUM_SLOTS;i++ )
	{
		m_pImagePanels[i] = new CIconPanel( this, VarArgs( "image%d", i+1 ) );

		if ( m_pImagePanels[i] )
		{
			m_pImagePanels[i]->SetVisible( false );
		}

		m_pBGPanels[i] = new CIconPanel( this, VarArgs( "bg%d", i+1 ) );

		if ( m_pBGPanels[i] )
		{
			m_pBGPanels[i]->SetVisible( false );
		}

		m_flSlotStartTime[i] = 0;
	}

	SetHiddenBits( HIDEHUD_PLAYERDEAD );
	m_pAmmoIcon = NULL;
}

void CItemPickupPanel::Init( void )
{
	CHudElement::Init();

	// register for events as client listener
	ListenForGameEvent( "weapon_pickup" );
	ListenForGameEvent( "ammo_pickup" );
	ListenForGameEvent( "ammo_pack_used" );

	ListenForGameEvent( "round_end" );
	ListenForGameEvent( "round_start" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "game_newmap" );
}

void CItemPickupPanel::Reset( void )
{
	for ( int i=0;i<ITEM_PICKUP_NUM_SLOTS;i++ )
	{
		if ( m_pImagePanels[i] )
			m_pImagePanels[i]->SetVisible( false );

		if ( m_pBGPanels[i] )
			m_pBGPanels[i]->SetVisible( false );

		m_flSlotStartTime[i] = 0;
	}

	m_flNextAmmoPickup = 0;

	GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( this, "CleanupItemPickup" );
}

void CItemPickupPanel::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "Resource/UI/HUD/ItemPickup.res" );

	m_pAmmoIcon = HudIcons().GetIcon( "icon_ammo" );
}

CHudTexture *CItemPickupPanel::GetIconForWeapon( CSWeaponID weaponID )
{
	// If we don't draw an icon for a weapon, we intentionally return NULL

	CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID );
	if ( !pInfo )
		return NULL;

	// No primary slot
	if ( pInfo->iSlot == WEAPON_SLOT_PRIMARY )
	{
		return NULL;
	}

	// only pistol in secondary slot
	if ( pInfo->iSlot == WEAPON_SLOT_SECONDARY && weaponID != WEAPON_PISTOL )
	{
		return NULL;
	}

	// Only show the pistol pickup icon when we pick up the second one
	if ( weaponID == WEAPON_PISTOL )
	{
		C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
		if ( !pLocalPlayer )
			return NULL;

		C_TerrorWeapon *pWeapon = pLocalPlayer->GetTerrorWeapon( weaponID );
		if ( !pWeapon || !pWeapon->IsDualWielding() )
			return NULL;
	}

	return pInfo->iconInactive;
}

void CItemPickupPanel::StartPickupAnimationWithIcon( CHudTexture *pTex )
{
	Assert( pTex != NULL );

	// find a free slot. If none are free, overwrite the one closest to being free
	int iFreeSlot = -1;	
	float flOldestTime = gpGlobals->curtime + 1;
	for ( int i=0;i<ITEM_PICKUP_NUM_SLOTS;i++ )
	{
		if ( ( m_flSlotStartTime[i] + 2.5 ) < gpGlobals->curtime )
		{
			iFreeSlot = i;
			break;
		}
		// find the oldest item
		else if ( m_flSlotStartTime[i] < flOldestTime )
		{
			flOldestTime = m_flSlotStartTime[i];
			iFreeSlot = i;
		}
	}

	Assert( iFreeSlot >= 0 && iFreeSlot < ITEM_PICKUP_NUM_SLOTS );

	CIconPanel *pPanel = m_pImagePanels[iFreeSlot];

	if ( pPanel )
	{
		pPanel->SetVisible( true );
		pPanel->SetIcon( pTex );
	}

	CIconPanel *pBG = m_pBGPanels[iFreeSlot];
	if ( pBG )
	{
		pBG->SetVisible( true );
	}

	GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( this, VarArgs( "StartItemPickup%d", iFreeSlot+1 ) );

	m_flSlotStartTime[iFreeSlot] = gpGlobals->curtime;
}

void CItemPickupPanel::FireGameEvent( IGameEvent *event )
{
	const char *type = event->GetName();

	if ( Q_strcmp( type, "weapon_pickup" ) == 0 )
	{
		if ( event->GetInt( "context" ) == GetSplitScreenPlayerSlot() )
		{
			CSWeaponID weaponID = (CSWeaponID)event->GetInt( "weaponid" );
			int iWeaponSlot = event->GetInt( "weaponslot" );

			CHudTexture *pTex = GetIconForWeapon( weaponID );
			if ( pTex )
			{
				StartPickupAnimationWithIcon( pTex );

				CBaseHudWeaponSelection *pWeaponSelect = GetHudWeaponSelection();
				CHudWeaponSelection *pTerrorWeaponSelection = dynamic_cast<CHudWeaponSelection *>( pWeaponSelect );
				if ( pTerrorWeaponSelection )
				{
					pTerrorWeaponSelection->PulseSlot( iWeaponSlot );
				}
			}
		}
	}
	else if ( Q_strcmp( type, "ammo_pickup" ) == 0 )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );

		C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		if ( pLocalPlayer && pLocalPlayer == UTIL_PlayerByUserId( event->GetInt( "userid" ) ) && gpGlobals->curtime > m_flNextAmmoPickup )
		{
			StartPickupAnimationWithIcon( m_pAmmoIcon );

			CBaseHudWeaponSelection *pWeaponSelect = GetHudWeaponSelection();
			CHudWeaponSelection *pTerrorWeaponSelection = dynamic_cast<CHudWeaponSelection *>( pWeaponSelect );
			if ( pTerrorWeaponSelection )
			{
				pTerrorWeaponSelection->PulseSlot( WEAPON_SLOT_PRIMARY );
			}

			m_flNextAmmoPickup = gpGlobals->curtime + 5;
		}
	}
	else if ( Q_strcmp( type, "ammo_pack_used" ) == 0 )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );

		C_TerrorPlayer *pLocalPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();

		if ( pLocalPlayer && pLocalPlayer == UTIL_PlayerByUserId( event->GetInt( "subject" ) ) && gpGlobals->curtime > m_flNextAmmoPickup )
		{
			StartPickupAnimationWithIcon( m_pAmmoIcon );

			CBaseHudWeaponSelection *pWeaponSelect = GetHudWeaponSelection();
			CHudWeaponSelection *pTerrorWeaponSelection = dynamic_cast<CHudWeaponSelection *>( pWeaponSelect );
			if ( pTerrorWeaponSelection )
			{
				pTerrorWeaponSelection->PulseSlot( WEAPON_SLOT_PRIMARY );
			}

			m_flNextAmmoPickup = gpGlobals->curtime + 5;
		}
	}
	else if ( Q_strcmp( type, "round_end" ) == 0 || 
			  Q_strcmp( type, "round_start" ) == 0 || 
			  Q_strcmp( type, "map_transition" ) == 0 || 
			  Q_strcmp( type, "game_newmap" ) == 0 )
	{
		Reset();
	}
}