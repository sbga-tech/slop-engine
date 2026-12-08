//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef ITEMPICKUP_H
#define ITEMPICKUP_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/editablepanel.h>
#include <game/client/iviewport.h>
#include <vgui/ischeme.h>
#include "hud.h"
#include "hudelement.h"

class CIconPanel;

using namespace vgui;

class CItemPickupPanel : public CHudElement, public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CItemPickupPanel, EditablePanel );

public:
	CItemPickupPanel( const char *pElementName );

	virtual void Reset( void );
	virtual void FireGameEvent( IGameEvent *event );
	virtual void Init( void );
 	virtual void ApplySchemeSettings( IScheme *scheme );

	void StartPickupAnimationWithIcon( CHudTexture *pTex );

	CHudTexture *GetIconForWeapon( CSWeaponID weaponID );

private:

	#define ITEM_PICKUP_NUM_SLOTS	3	// if you change this you have to add panels to the .res and animations to hudanimations.txt

	float m_flSlotStartTime[ITEM_PICKUP_NUM_SLOTS];	// the time that this slot is reusable
	CIconPanel *m_pImagePanels[ITEM_PICKUP_NUM_SLOTS];
	CIconPanel *m_pBGPanels[ITEM_PICKUP_NUM_SLOTS];

	float m_flNextAmmoPickup;

	CHudTexture *m_pAmmoIcon;
};


#endif //ITEMPICKUP_H