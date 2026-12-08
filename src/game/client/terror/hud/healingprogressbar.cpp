//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "hudelement.h"
#include <vgui_controls/panel.h>
#include <vgui_controls/imagepanel.h>
#include <vgui/isurface.h>
#include "iconpanel.h"
#include "clientmode_csnormal.h"
#include "clientterrorplayer.h"
#include <vgui/ilocalize.h>
#include "survivorbot/survivorbotclient.h"
#include "clientsurvivordeathmodel.h"
#include "c_basetoggle.h" // for C_ButtonTimed
#include "c_pointscriptusetarget.h"
#include "progressbarpanel.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


ConVar cl_drawprogressbar( "cl_drawprogressbar", "1", 0, "Draw progress bar when healing" );

//--------------------------------------------------------------------------------------------------------
ProgressBarPanel::ProgressBarPanel( vgui::Panel *parent, const char *panelName ) : vgui::Panel( parent, panelName )
{
	m_flProgressPercent = 0.0f;

	m_iBarMaterial = 0;
}

void ProgressBarPanel::SetProgress( float progressPercent )
{
	m_flProgressPercent = progressPercent;
}

void ProgressBarPanel::ApplySettings( KeyValues *inResourceData )
{
	CEG_PROTECT_VIRTUAL( ProgressBarPanel_ApplySettings );

	const char *pszBarTexture = inResourceData->GetString( "image", NULL );
	if ( pszBarTexture )
	{
		if ( m_iBarMaterial <= 0 )
		{
			m_iBarMaterial = vgui::surface()->CreateNewTextureID();
		}

		vgui::surface()->DrawSetTextureFile( m_iBarMaterial, pszBarTexture, false, false );
	}

	BaseClass::ApplySettings( inResourceData );
}

void ProgressBarPanel::PaintBackground()
{
	if ( !m_iBarMaterial )
		return;

	surface()->DrawSetColor( Color(255,255,255,255) );
	surface()->DrawSetTexture( m_iBarMaterial );

	int wide, tall;
	GetSize( wide, tall );

	int barWide = (int)( wide * m_flProgressPercent );		

	surface()->DrawTexturedSubRect( 0, 0, barWide, tall, 0.0f, 0.0f, m_flProgressPercent, 1.0f );	
}

//--------------------------------------------------------------------------------------------------------
class CHudProgressBar : public vgui::EditablePanel, public CHudElement
{
public:
	DECLARE_CLASS_SIMPLE( CHudProgressBar, vgui::EditablePanel );

	CHudProgressBar( const char *name );

	// vgui overrides
	virtual bool ShouldDraw( void );
	virtual void OnThink( void );
	virtual void Paint( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void SetIcon( const char *pName );

private:
	ProgressBarPanel *m_bar;
	CIconPanel *m_pIcon;
	C_TerrorPlayer *GetProgressPlayer( void );
};


DECLARE_HUDELEMENT( CHudProgressBar );


//--------------------------------------------------------------------------------------------------------
CHudProgressBar::CHudProgressBar( const char *name ) : BaseClass( NULL, "HudProgressBar" ), CHudElement( name )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( HIDEHUD_PLAYERDEAD | HIDEHUD_WEAPONSELECTION );

	m_bar = new ProgressBarPanel( this, "Bar" );
	m_pIcon = NULL;
}


//--------------------------------------------------------------------------------------------------------
C_TerrorPlayer *CHudProgressBar::GetProgressPlayer( void )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();

	/*
	if ( player && player->GetObserverMode() == OBS_MODE_IN_EYE )
	{
		C_BaseEntity *pTarget = player->GetObserverTarget();

		if ( pTarget && pTarget->IsPlayer() )
		{
			player = ToTerrorPlayer( pTarget );

			if ( !player->IsAlive() )
			{
				return NULL;
			}
		}
		else
		{
			return NULL;
		}
	}
	*/

	return player;
}


//--------------------------------------------------------------------------------------------------------
void CHudProgressBar::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	// load control settings...
	LoadControlSettings( "Resource/UI/HUD/ProgressBar.res" );
	BaseClass::ApplySchemeSettings( pScheme );

	m_pIcon = dynamic_cast< CIconPanel* >( FindChildByName( "AwardIcon" ) );

	CEG_PROTECT_VIRTUAL( CHudProgressBar_ApplySchemeSettings );
}


//--------------------------------------------------------------------------------------------------------
bool CHudProgressBar::ShouldDraw( void )
{
	C_TerrorPlayer *player = GetProgressPlayer();

	if( !player || !player->IsProgressBarActive() || player->m_lifeState == LIFE_DEAD )
	{
		return false;
	}

	return cl_drawprogressbar.GetBool();
}


//--------------------------------------------------------------------------------------------------------
void CHudProgressBar::SetIcon( const char *pName )
{
	if ( m_pIcon )
	{
		m_pIcon->SetIcon( pName );
	}
}


//--------------------------------------------------------------------------------------------------------
void CHudProgressBar::OnThink( void )
{
	C_TerrorPlayer *player = GetProgressPlayer();
	if ( !player )
		return;

	TerrorPlayerUseAction iCurrentAction = player->GetCurrentUseAction();

	if ( player->IsRevivingSomeone() )
	{
		C_TerrorPlayer *reviveTarget = player->GetReviveTarget();
		if ( reviveTarget && reviveTarget->IsHangingFromLedge() )
		{
			SetControlString( "BarLabel", "#L4D_progress_helping_friend_up" );
		}
		else
		{
			SetControlString( "BarLabel", "#L4D_progress_reviving_friend" );
		}
		SetControlString( "Subtext", "" );
		SetIcon( "icon_reviving" );
	}
	else if ( player->IsBeingRevived() )
	{
		if ( player->IsHangingFromLedge() )
		{
			SetControlString( "BarLabel", "#L4D_progress_being_helped_up" );
		}
		else
		{
			SetControlString( "BarLabel", "#L4D_progress_being_revived" );
		}
		C_TerrorPlayer *revivingPlayer = player->GetRevivingPlayer();
		if ( revivingPlayer && !revivingPlayer->IsDormant() )
		{
			wchar_t tempName[MAX_PLAYER_NAME_LENGTH];
			wchar_t *pLocalizedName = NULL;

			C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( revivingPlayer );
			if ( pBot && !pBot->HasAHumanSpectator() )
			{
				pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( revivingPlayer->GetCharacter() ) );
			}

			if ( !pLocalizedName )
			{
				g_pVGuiLocalize->ConvertANSIToUnicode( revivingPlayer->GetPlayerName(), tempName, sizeof( tempName ) );
				pLocalizedName = tempName;
			}

			wchar_t fullText[128];
			g_pVGuiLocalize->ConstructString( fullText, sizeof( fullText ), g_pVGuiLocalize->Find( "#L4D_progress_reviving_player" ), 1, pLocalizedName );

			SetControlString( "Subtext", fullText );
		}
		else
		{
			SetControlString( "Subtext", "" );
		}
		SetIcon( "icon_reviving" );
	}
	else if ( iCurrentAction == USE_ACTION_HEALING )
	{
		if ( player->IsActionBeingPerformedOnMe() )
		{
			C_TerrorPlayer *pHealer = player->GetPlayerPerformingActionOnMe();
			if ( pHealer && !pHealer->IsDormant() )
			{
				wchar_t tempName[MAX_PLAYER_NAME_LENGTH];
				wchar_t *pLocalizedName = NULL;

				C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pHealer );
				if ( pBot && !pBot->HasAHumanSpectator() )
				{
					pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pBot->GetCharacter() ) );
				}

				if ( !pLocalizedName )
				{
					g_pVGuiLocalize->ConvertANSIToUnicode( pHealer->GetPlayerName(), tempName, sizeof( tempName ) );
					pLocalizedName = tempName;
				}

				wchar_t fullText[128];
				g_pVGuiLocalize->ConstructString( fullText, sizeof( fullText ), g_pVGuiLocalize->Find( "#L4D_progress_healing_player" ), 1, pLocalizedName );

				SetControlString( "Subtext", fullText );
			}

			SetControlString( "BarLabel", "#L4D_progress_being_healed" );
		}
		else if ( player->IsPerformingActionOnSomeoneElse() )
		{
			C_BaseEntity *pTarget = player->GetEntityIAmPerformingActionOn();
			if ( pTarget && !pTarget->IsDormant() && pTarget->IsPlayer() )
			{
				wchar_t tempName[MAX_PLAYER_NAME_LENGTH];
				wchar_t *pLocalizedName = NULL;

				C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pTarget );
				if ( pBot && !pBot->HasAHumanSpectator() )
				{
					pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pBot->GetCharacter() ) );
				}

				if ( !pLocalizedName )
				{
					C_TerrorPlayer *pTargetPlayer = ToTerrorPlayer( pTarget );
					g_pVGuiLocalize->ConvertANSIToUnicode( pTargetPlayer->GetPlayerName(), tempName, sizeof( tempName ) );
					pLocalizedName = tempName;
				}

				wchar_t fullText[128];
				g_pVGuiLocalize->ConstructString( fullText, sizeof( fullText ), g_pVGuiLocalize->Find( "#L4D_progress_healing_target" ), 1, pLocalizedName );

				SetControlString( "Subtext", fullText );
			}
			else
			{
				SetControlString( "Subtext", "" );
			}
			SetControlString( "BarLabel", "#L4D_progress_heal_friend" );
		}
		else	// healing self
		{
			SetControlString( "BarLabel", "#L4D_progress_heal" );
			SetControlString( "Subtext", "" );
		}
		SetIcon( "icon_healing" );
	}
	else if ( iCurrentAction == USE_ACTION_GIVE_AMMO )
	{
		if ( player->IsActionBeingPerformedOnMe() )
		{
			SetControlString( "BarLabel", "#L4D_progress_being_given_ammo" );
			SetControlString( "Subtext", "" );
		}
		else if ( player->IsPerformingActionOnSomeoneElse() )
		{
			C_BaseEntity *pTarget = player->GetEntityIAmPerformingActionOn();
			if ( pTarget && !pTarget->IsDormant() && pTarget->IsPlayer() )
			{
				wchar_t tempName[MAX_PLAYER_NAME_LENGTH];
				wchar_t *pLocalizedName = NULL;

				C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pTarget );
				if ( pBot && !pBot->HasAHumanSpectator() )
				{
					pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pBot->GetCharacter() ) );
				}

				if ( !pLocalizedName )
				{
					C_TerrorPlayer *pTargetPlayer = ToTerrorPlayer( pTarget );
					g_pVGuiLocalize->ConvertANSIToUnicode( pTargetPlayer->GetPlayerName(), tempName, sizeof( tempName ) );
					pLocalizedName = tempName;
				}

				wchar_t fullText[128];
				g_pVGuiLocalize->ConstructString( fullText, sizeof( fullText ), g_pVGuiLocalize->Find( "#L4D_progress_giving_ammo_target" ), 1, pLocalizedName );

				SetControlString( "Subtext", fullText );
			}
			else
			{
				SetControlString( "Subtext", "" );
			}
			SetControlString( "BarLabel", "#L4D_progress_giving_ammo" );
		}
		else	// healing self
		{
			SetControlString( "BarLabel", "#L4D_progress_giving_ammo_to_self" );
			SetControlString( "Subtext", "" );
		}
		SetIcon( "icon_ammo" );
	}
	else if ( iCurrentAction == USE_ACTION_GAS_CAN )
	{
		SetControlString( "BarLabel", "#L4D_progress_using_gas_can" );
		SetControlString( "Subtext", "" );
		SetIcon( "icon_gas_can" );
	}
	else if ( iCurrentAction == USE_ACTION_COLA_BOTTLES )
	{
		SetControlString( "BarLabel", "#L4D_progress_using_cola_bottles_alt1" );
		SetControlString( "Subtext", "" );
		SetIcon( "icon_cola_bottles" );
	}
	else if ( iCurrentAction == USE_ACTION_DEFIBRILLATOR )
	{
		if ( player->IsPerformingActionOnSomeoneElse() )
		{
			C_BaseEntity *pTarget = player->GetEntityIAmPerformingActionOn();
			if ( pTarget )
			{
				C_SurvivorDeathModel *pDeathModel = dynamic_cast< C_SurvivorDeathModel * > ( pTarget );
				if ( pDeathModel )
				{
					C_TerrorPlayer *pTargetPlayer = pDeathModel->GetPlayer();
					if ( !pTargetPlayer )
						return;

					wchar_t tempName[MAX_PLAYER_NAME_LENGTH];
					wchar_t *pLocalizedName = NULL;

					if ( pTargetPlayer->IsBot() )
					{
						C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pTargetPlayer );
						if ( pBot && !pBot->HasAHumanSpectator() )
						{
							pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pBot->GetCharacter() ) );
						}
					}					

					if ( !pLocalizedName )
					{
						g_pVGuiLocalize->ConvertANSIToUnicode( pTargetPlayer->GetPlayerName(), tempName, sizeof( tempName ) );
						pLocalizedName = tempName;
					}

					wchar_t fullText[128];
					g_pVGuiLocalize->ConstructString( fullText, sizeof( fullText ), g_pVGuiLocalize->Find( "#L4D_progress_defibrillator_target" ), 1, pLocalizedName );

					SetControlString( "Subtext", fullText );
				}
			}

			SetControlString( "BarLabel", "#L4D_progress_defibrillator" );
			SetIcon( "icon_defibrillator" );
		}
	}
	else if ( iCurrentAction == USE_ACTION_OPEN_UPGRADEPACK_INCENDIARY )
	{
		SetControlString( "BarLabel", "#L4D_progress_open_upgrade_pack_incendiary" );
		SetControlString( "Subtext", "" );
	
		SetIcon( "icon_incendiary_ammo" );
	}
	else if ( iCurrentAction == USE_ACTION_OPEN_UPGRADEPACK_EXPLOSIVE )
	{
		SetControlString( "BarLabel", "#L4D_progress_open_upgrade_pack_explosive" );
		SetControlString( "Subtext", "" );

		SetIcon( "icon_explosive_ammo" );
	}
	else if ( iCurrentAction == USE_ACTION_TIMED_BUTTON )
	{
		const char * szBarLabel = "";
		const char * szSubText = "";

		if ( C_BaseEntity *pTarget = player->GetEntityIAmPerformingActionOn() )
		{
			if ( C_ButtonTimed *pButton = dynamic_cast<C_ButtonTimed*>(pTarget) )
			{
				szBarLabel = pButton->GetUseString();
				szSubText = pButton->GetUseSubString();
			}
		}

		SetControlString( "BarLabel", szBarLabel );
		SetControlString( "Subtext", szSubText );

		SetIcon( "icon_button" );
	}
	else if ( iCurrentAction == USE_ACTION_SCRIPT_OBJECT )
	{
		const char * szBarLabel = "";
		const char * szSubText = "";

		if ( C_BaseEntity *pTarget = player->GetEntityIAmPerformingActionOn() )
		{
			Assert( pTarget->m_hScriptUseTarget );
			if ( pTarget->m_hScriptUseTarget )
			{
				szBarLabel = pTarget->m_hScriptUseTarget->GetUseString();
				szSubText =  pTarget->m_hScriptUseTarget->GetUseSubString();
			}
		}

		SetControlString( "BarLabel", szBarLabel );
		SetControlString( "Subtext", szSubText );

		SetIcon( "icon_button" );
	}

}

//--------------------------------------------------------------------------------------------------------
void CHudProgressBar::Paint( void )
{
	BaseClass::Paint();

	C_TerrorPlayer *player = GetProgressPlayer();
	if ( !player )
		return;

	if( player->m_flProgressBarDuration > 0 )
	{
		// ProgressBarStartTime is now with respect to m_flSimulationTime rather than local time
		float percent = (player->m_flSimulationTime - player->m_flProgressBarStartTime) / player->m_flProgressBarDuration;
		percent = clamp( percent, 0, 1 );
		m_bar->SetProgress( percent );
	}
}