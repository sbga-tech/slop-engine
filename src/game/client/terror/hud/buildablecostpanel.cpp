//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Hack to show costs in holdout mode. This should all go away and be 
// replaced by a script driven UI panel
//
//=============================================================================//

#include "cbase.h"
#include "hudelement.h"
#include <vgui_controls/panel.h>
#include <vgui_controls/imagepanel.h>
#include <vgui/isurface.h>
#include "iconpanel.h"
#include <vgui/ilocalize.h>
#include <vgui_controls/editablepanel.h>
#include "clientmode_csnormal.h" // for GetViewport
#include "clientterrorplayer.h"
#include "c_basetoggle.h" // for C_ButtonTimed
#include "c_pointscriptusetarget.h"
#include "progressbarpanel.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
class CBuildableCostPanel : public vgui::EditablePanel, public CHudElement
{
public:
	DECLARE_CLASS_SIMPLE( CBuildableCostPanel, vgui::EditablePanel );

	CBuildableCostPanel( const char *name );
	~CBuildableCostPanel();

	// vgui overrides
	virtual bool ShouldDraw( void );
	virtual void OnThink( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void Paint( void );
private:
	C_TerrorPlayer *GetViewingPlayer( void );
	ProgressBarPanel *m_pProgressBar;
};


DECLARE_HUDELEMENT( CBuildableCostPanel );


//--------------------------------------------------------------------------------------------------------
CBuildableCostPanel::CBuildableCostPanel( const char *name ) : BaseClass( NULL, "BuildableCostPanel" ), CHudElement( name )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	m_pProgressBar = new ProgressBarPanel( this, "Bar" );
}


//--------------------------------------------------------------------------------------------------------
CBuildableCostPanel::~CBuildableCostPanel()
{
	delete m_pProgressBar;
}

//--------------------------------------------------------------------------------------------------------
void CBuildableCostPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/HUD/buildablecostpanel.res" );
	BaseClass::ApplySchemeSettings( pScheme );
}


//--------------------------------------------------------------------------------------------------------
bool CBuildableCostPanel::ShouldDraw( void )
{ 
	C_TerrorPlayer *pPlayer = GetViewingPlayer();
	if ( pPlayer && !pPlayer->IsPerformingAction() )
	{
		if ( C_BaseEntity *pTarget = pPlayer->m_hBuildableButtonUseEnt.Get() )
		{
			if ( C_PointScriptUseTarget *pUseTarget = pTarget->m_hScriptUseTarget )
			{
				return pUseTarget->CanShowBuildPanel() && CHudElement::ShouldDraw();
			}
		}
	}
		
	return false;
}


//--------------------------------------------------------------------------------------------------------
void CBuildableCostPanel::OnThink( void )
{
	C_TerrorPlayer *player = GetViewingPlayer();
	if ( !player || !player->m_hBuildableButtonUseEnt.Get() )
		return;

	const char * szBarLabel = "";
	const char * szSubText = "";
	float flProgressPercent = 0.f;

	if ( C_BaseEntity *pTarget = player->m_hBuildableButtonUseEnt.Get() )
	{
		if ( C_PointScriptUseTarget *pUseTarget = pTarget->m_hScriptUseTarget )
		{
			szBarLabel = pUseTarget->GetUseString();
			szSubText =  pUseTarget->GetUseSubString();

			flProgressPercent = pUseTarget->GetPreviousProgressPercent();
		}
	}

	SetControlString( "BarLabel", szBarLabel );
	SetControlString( "Subtext", szSubText );
	if ( m_pProgressBar )
	{
		m_pProgressBar->SetProgress( flProgressPercent );
	}
}

C_TerrorPlayer * CBuildableCostPanel::GetViewingPlayer( void )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	return player;
}

void CBuildableCostPanel::Paint( void )
{
	BaseClass::Paint();
}
