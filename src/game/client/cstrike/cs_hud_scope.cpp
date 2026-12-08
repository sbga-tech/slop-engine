//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "hud_macros.h"
#include "hud_numericdisplay.h"
#include "iclientmode.h"
#include "c_cs_player.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterialvar.h"
#include "view_scene.h"

#include <vgui/ischeme.h>
#include <vgui/isurface.h>
#include <keyvalues.h>
#include <vgui_controls/animationcontroller.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//Precache the materials
PRECACHE_REGISTER_BEGIN( GLOBAL, PrecacheHudScope )
PRECACHE( MATERIAL, "vgui/HUD/scope_sniper_ul" )
PRECACHE( MATERIAL, "vgui/HUD/scope_sniper_ur" )
PRECACHE( MATERIAL, "vgui/HUD/scope_sniper_lr" )
PRECACHE( MATERIAL, "vgui/HUD/scope_sniper_ll" )
PRECACHE_REGISTER_END()

//-----------------------------------------------------------------------------
// Purpose: Draws the zoom screen
//-----------------------------------------------------------------------------
class CHudScope : public vgui::Panel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CHudScope, vgui::Panel );

public:
			CHudScope( const char *pElementName );
	
	void	Init( void );
	void	LevelInit( void );

protected:
	virtual void ApplySchemeSettings(vgui::IScheme *scheme);
	virtual void Paint( void );
	virtual bool ShouldDraw( void );

private:
	int m_iScopeTexture[4];
};

DECLARE_HUDELEMENT_DEPTH( CHudScope, 100 );

using namespace vgui;

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CHudScope::CHudScope( const char *pElementName ) : CHudElement(pElementName), BaseClass(NULL, "HudScope")
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	
	SetHiddenBits( HIDEHUD_PLAYERDEAD );
}

//-----------------------------------------------------------------------------
// Purpose: standard hud element init function
//-----------------------------------------------------------------------------
void CHudScope::Init( void )
{
	for( int i = 0; i < 4; i++ )
	{
		m_iScopeTexture[i] = vgui::surface()->CreateNewTextureID();
	}

	vgui::surface()->DrawSetTextureFile(m_iScopeTexture[0], "vgui/HUD/scope_sniper_ul", true, false);
	vgui::surface()->DrawSetTextureFile(m_iScopeTexture[1], "vgui/HUD/scope_sniper_ur", true, false);
	vgui::surface()->DrawSetTextureFile(m_iScopeTexture[2], "vgui/HUD/scope_sniper_lr", true, false);
	vgui::surface()->DrawSetTextureFile(m_iScopeTexture[3], "vgui/HUD/scope_sniper_ll", true, false);
}

//-----------------------------------------------------------------------------
// Purpose: standard hud element init function
//-----------------------------------------------------------------------------
void CHudScope::LevelInit( void )
{
	Init();
}

//-----------------------------------------------------------------------------
// Purpose: sets scheme colors
//-----------------------------------------------------------------------------
void CHudScope::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings(scheme);

	SetPaintBackgroundEnabled(false);
	SetPaintBorderEnabled(false);

	int screenWide, screenTall;
	GetHudSize(screenWide, screenTall);
	SetBounds(0, 0, screenWide, screenTall);
}

bool CHudScope::ShouldDraw( void )
{
	C_CSPlayer *pPlayer = assert_cast<C_CSPlayer *>(C_BasePlayer::GetLocalPlayer());

	if ( !pPlayer )
		return false;

	CWeaponCSBase *pWeapon = pPlayer->GetActiveCSWeapon();

	if( !pWeapon )
		return false;

	if ( pWeapon->GetWeaponID() == WEAPON_RIFLE_SG552 )
		return false;

	// see if we're zoomed with a sniper rifle
	if ( !pWeapon->HasScope() )
		return false;

	if ( pPlayer->GetFOV() == pPlayer->GetDefaultFOV() )
		return false;

	return CHudElement::ShouldDraw();
}

//-----------------------------------------------------------------------------
// Purpose: draws the zoom effect
//-----------------------------------------------------------------------------
void CHudScope::Paint( void )
{
	// We need to update the refraction texture so the scope can refract it
	UpdateRefractTexture( true );

	int screenWide, screenTall;
	GetHudSize(screenWide, screenTall);

	// calculate the bounds in which we should draw the scope
	int xMid = screenWide / 2;
	int yMid = screenTall / 2;

	// width of the drawn scope. in widescreen, we draw the sides with primitives
	int wide = ( screenTall / 3 ) * 4;
	int tall = screenTall;

	if ( wide < screenWide * 0.75 )
	{
		wide = screenWide * 0.75;
		tall = wide;
	}

	int xLeft = xMid - wide/2;
	int xRight = xMid + wide/2;
	int yTop = yMid - tall/2;
	int yBottom = yMid + tall/2;

	float uv1 = 0.5f / 256.0f, uv2 = 1.0f - uv1;

	vgui::Vertex_t vert[4];	
	
	Vector2D uv11( uv1, uv1 );
	Vector2D uv12( uv1, uv2 );
	Vector2D uv21( uv2, uv1 );
	Vector2D uv22( uv2, uv2 );
	
	vgui::surface()->DrawSetColor(0,0,0,255);

	//upper left
	vgui::surface()->DrawSetTexture(m_iScopeTexture[0]);
	vert[0].Init( Vector2D( xLeft, yTop ), uv11 );
	vert[1].Init( Vector2D( xMid,  yTop ), uv21 );
	vert[2].Init( Vector2D( xMid,  yMid ), uv22 );
	vert[3].Init( Vector2D( xLeft, yMid ), uv12 );
	vgui::surface()->DrawTexturedPolygon(4, vert);

	// top right
	vgui::surface()->DrawSetTexture(m_iScopeTexture[1]);
	vert[0].Init( Vector2D( xMid - 1, yTop ), uv11 );
	vert[1].Init( Vector2D( xRight,   yTop ), uv21 );
	vert[2].Init( Vector2D( xRight,   yMid + 1 ), uv22 );
	vert[3].Init( Vector2D( xMid - 1, yMid + 1 ), uv12 );
	vgui::surface()->DrawTexturedPolygon(4, vert);

	// bottom right
	vgui::surface()->DrawSetTexture(m_iScopeTexture[2]);
	vert[0].Init( Vector2D( xMid,   yMid ), uv11 );
	vert[1].Init( Vector2D( xRight, yMid ), uv21 );
	vert[2].Init( Vector2D( xRight, yBottom ), uv22 );
	vert[3].Init( Vector2D( xMid,   yBottom ), uv12 );
	vgui::surface()->DrawTexturedPolygon( 4, vert );

	// bottom left
	vgui::surface()->DrawSetTexture(m_iScopeTexture[3]);
	vert[0].Init( Vector2D( xLeft, yMid ), uv11 );
	vert[1].Init( Vector2D( xMid,  yMid ), uv21 );
	vert[2].Init( Vector2D( xMid,  yBottom ), uv22 );
	vert[3].Init( Vector2D( xLeft, yBottom), uv12 );
	vgui::surface()->DrawTexturedPolygon(4, vert);

	if ( wide < screenWide )
	{
		// Left block
		vgui::surface()->DrawFilledRect( 0, 0, xLeft+5, screenTall );
			
		// Right block
		vgui::surface()->DrawFilledRect( xRight-5, 0, screenWide, screenTall );
	}
}
