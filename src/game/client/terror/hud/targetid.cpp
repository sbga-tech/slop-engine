//--------------------------------------------------------------------------------------------------------
// TargetID.cpp
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "clientterrorplayer.h"
#include "c_playerresource.h"
#include "vgui_entitypanel.h"
#include "iclientmode.h"
#include "vgui/ilocalize.h"
#include "view.h"
#include "transitioningplayer.h"
#include "abilities/tongue.h"
#include "debugoverlay_shared.h"
#include <vgui_controls/animationcontroller.h>
#include "vgui_int.h"
#include "voice_status.h"
#include "playercollector.h"
#include "terrorclient.h"
#include "survivorbot/survivorbotclient.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static ConVar hud_showtargetid( "hud_showtargetid", "1" );
static ConVar hud_targetid_rangefinder( "hud_targetid_rangefinder", "", FCVAR_CHEAT, "shows range for different masks" );
static ConVar hud_targetid_player_view_cone( "hud_targetid_player_view_cone", "0.92", FCVAR_NONE, "View cone for survivors seeing names of other survivors" );
static ConVar hud_targetid_pz_ss_view_cone( "hud_targetid_pz_ss_view_cone", "0.98", FCVAR_NONE, "View cone for seeing player names as a PZ in splitscreen" );
static ConVar hud_targetid_health( "hud_targetid_health", "0" );
static ConVar hud_targetid_skill( "hud_targetid_skill", "0" );
static ConVar hud_targetid_upgrades( "hud_targetid_upgrades", "0" );
ConVar hud_targetid_name_height( "hud_targetid_name_height", "12", FCVAR_NONE, "Player names are this many inches over player eye positions" );

ConVar hud_targetid_name_height_boomer( "hud_targetid_name_height_boomer", "12", FCVAR_NONE, "Player names are this many inches over player eye positions" );
ConVar hud_targetid_name_height_tank( "hud_targetid_name_height_tank", "12", FCVAR_NONE, "Player names are this many inches over player eye positions" );
ConVar hud_targetid_name_height_smoker( "hud_targetid_name_height_smoker", "25", FCVAR_NONE, "Player names are this many inches over player eye positions" );
ConVar hud_targetid_name_height_hunter( "hud_targetid_name_height_hunter", "10", FCVAR_NONE, "Player names are this many inches over player eye positions" );

extern ConVar gameui_ingame_menu_active;
extern ConVar sv_disable_glow_survivors;
extern ConVar cl_glow_it_timer_ratio_reduction;

Color GetColorForPlayer( int index );

using namespace vgui;

//--------------------------------------------------------------------------------------------------------
class CTargetID : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CTargetID, vgui::EditablePanel );

public:
	CTargetID( const char *pElementName );

	void Init( void );
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual bool ShouldDraw( void );
	virtual void Paint( void );
	void VidInit( void );

private:
	CPanelAnimationVar( Color, m_normalFgColor, "normal_fgcolor", "Gray" );
	CPanelAnimationVar( Color, m_normalBgColor, "normal_bgcolor", "Gray" );
	CPanelAnimationVar( Color, m_downgradeFgColor, "downgrade_fgcolor", "Gray" );
	CPanelAnimationVar( Color, m_downgradeBgColor, "downgrade_bgcolor", "Gray" );

	vgui::HFont		m_hFont;
	int				m_iLastEntIndex;
	float			m_flLastChangeTime;

	Color			m_cCTColor;
	Color			m_cTerroristColor;
	Color			m_cDefaultColor;
	Color			m_cDowngradeColor;
	Color			m_cUpgradeColor;

	vgui::HFont		m_hButtonFont;

	void ShowChildren( bool show );
	bool m_childrenVisible;
	bool m_inRevivingPos;
};

DECLARE_HUDELEMENT( CTargetID );

//--------------------------------------------------------------------------------------------------------
CTargetID::CTargetID( const char *pElementName ) :
	CHudElement( pElementName ), BaseClass( NULL, "TargetID" )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	m_hFont = g_hFontTrebuchet24;
	m_flLastChangeTime = 0;
	m_iLastEntIndex = 0;
	m_hButtonFont = 0;

	SetHiddenBits( HIDEHUD_MISCSTATUS );
	LoadControlSettings( "Resource/UI/HUD/TargetID.res" );
	m_childrenVisible = true;
	m_inRevivingPos = false;
	GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "TargetIDNormal" );
}


//--------------------------------------------------------------------------------------------------------
void CTargetID::Init( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CTargetID::ApplySchemeSettings( vgui::IScheme *scheme )
{
	LoadControlSettings( "Resource/UI/HUD/TargetID.res" );
	m_childrenVisible = true;
	m_inRevivingPos = false;
	GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "TargetIDNormal" );

	BaseClass::ApplySchemeSettings( scheme );

	m_cTerroristColor = scheme->GetColor( "T_Red", Color( 255, 64, 64, 255 ) );
	m_cCTColor = scheme->GetColor( "CT_Blue", Color( 255, 64, 64, 255 ) );
	m_cDefaultColor = scheme->GetColor( "Hostage_yellow", Color( 255, 160, 0, 255 ) );
	m_cUpgradeColor = scheme->GetColor( "UseUpgrade", m_cCTColor );
	m_cDowngradeColor = scheme->GetColor( "UseDowngrade", Color( 192, 192, 192, 255 ) );
	m_hFont = scheme->GetFont( "TargetID", true );

	if( IsX360() )
	{
		IScheme* buttonSceheme = g_pVGuiSchemeManager->GetIScheme(g_pVGuiSchemeManager->GetScheme("Tracker"));
		if(buttonSceheme)
		{
			m_hButtonFont = buttonSceheme->GetFont("GameUIButtons");
		}
	}

	vgui::Label *label = dynamic_cast< vgui::Label * >(FindChildByName( "TargetIDLabel" ) );
	if ( label )
	{
		vgui::HFont font = label->GetFont();

		// Precache critical font characters, dampens severity of these runtime hitches
		vgui::surface()->PrecacheFontCharacters( font, NULL );
	}

	SetPaintBackgroundEnabled( false );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Clear out string etc between levels
 */
void CTargetID::VidInit( void )
{
	CHudElement::VidInit();

	m_flLastChangeTime = 0;
	m_iLastEntIndex = 0;
}


//--------------------------------------------------------------------------------------------------------
void CTargetID::ShowChildren( bool show )
{
	if ( show == m_childrenVisible )
		return;

	if ( !show )
	{
		SetAlpha( 0 );
		if ( m_inRevivingPos )
		{
			GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "TargetIDNormal" );
			m_inRevivingPos = false;
		}
	}
	else
	{
		SetAlpha( 255 );
	}

	m_childrenVisible = show;
}

//--------------------------------------------------------------------------------------------------------
bool CTargetID::ShouldDraw( void )
{
	// TargetID isn't used except as a rangefinder (debugging)
	const char *rangefinderString = hud_targetid_rangefinder.GetString();
	if ( !(rangefinderString && *rangefinderString) )
	{
		ShowChildren( false );
		return false;
	}

	return CHudElement::ShouldDraw();
}

//--------------------------------------------------------------------------------------------------------
void CTargetID::Paint( void )
{
#define MAX_ID_STRING 256
	wchar_t sIDString[ MAX_ID_STRING ];
	sIDString[0] = 0;

	C_BaseEntity::UseType useType = C_BaseEntity::USE_NORMAL;

	Color c = m_cDefaultColor;

	C_TerrorPlayer *pLocalPlayer = (C_TerrorPlayer *)C_TerrorPlayer::GetLocalPlayer();

	if ( !pLocalPlayer )
	{
		ShowChildren( false );
		return;
	}

	const char *rangefinderString = hud_targetid_rangefinder.GetString();

	if ( rangefinderString && *rangefinderString )
	{
		int wide, tall;
		int ypos = YRES(260);
		int xpos = XRES(10);

		int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();

		trace_t tr;
		Vector vecStart, vecEnd;
		VectorMA( MainViewOrigin(nSlot), 25000, MainViewForward(nSlot), vecEnd );
		VectorMA( MainViewOrigin(nSlot), 0,     MainViewForward(nSlot), vecStart );
		unsigned int mask = MASK_L4D_VISION;
		if ( FStrEq( rangefinderString, "MASK_SURVIVORSOLID" ) )
		{
			mask = MASK_SURVIVORSOLID;
		}
		else if ( FStrEq( rangefinderString, "TONGUE_TARGETING_MASK" ) )
		{
			mask = TONGUE_TARGETING_MASK;
		}
		else if ( FStrEq( rangefinderString, "TONGUE_MAINTAINING_MASK" ) )
		{
			mask = TONGUE_MAINTAINING_MASK;
		}
		else if ( FStrEq( rangefinderString, "TONGUE_TRAVELING_MASK" ) )
		{
			mask = TONGUE_TRAVELING_MASK;
		}
		else if ( FStrEq( rangefinderString, "MASK_NPCSOLID" ) )
		{
			mask = MASK_NPCSOLID;
		}
		else if ( FStrEq( rangefinderString, "OPAQUE" ) )
		{
			mask = MASK_OPAQUE | CONTENTS_IGNORE_NODRAW_OPAQUE | CONTENTS_MONSTER;
		}
		UTIL_TraceLine( vecStart, vecEnd, mask, GetLocalOrInEyeCSPlayer(), COLLISION_GROUP_NONE, &tr );
		const float range = ( tr.fraction > 0.0f ) ? (tr.endpos-tr.startpos).Length() : 0.0f;

		char rangeStr[64];
		V_snprintf( rangeStr, sizeof( rangeStr ), " %0.0f ", range );
		g_pVGuiLocalize->ConvertANSIToUnicode( rangeStr, sIDString, sizeof( sIDString ) );

		vgui::surface()->GetTextSize( m_hFont, sIDString, wide, tall );
		xpos = (ScreenWidth() - wide) / 2;

		vgui::surface()->DrawSetTextFont( m_hFont );
		vgui::surface()->DrawSetTextPos( xpos, ypos );
		vgui::surface()->DrawSetTextColor( Color( 192, 192, 192, 255 ) );
		vgui::surface()->DrawPrintText( sIDString, wcslen(sIDString) );
		Label *pLabel = dynamic_cast< Label * >(FindChildByName( "TargetIDLabel" ));
		if ( pLabel )
		{
			pLabel->SetText( sIDString );
			pLabel->SizeToContents();
			ShowChildren( true );
		}
		return;
	}

	// Get our target's ent index
	int iEntIndex = pLocalPlayer->GetIDTarget();

	int iUseEntIndex = pLocalPlayer->GetUseTarget();
	if ( iUseEntIndex )
	{
		iEntIndex = iUseEntIndex;
	}

	// Didn't find one?
	if ( !iEntIndex )
	{
		// Check to see if we should clear our ID
		if ( m_flLastChangeTime && (gpGlobals->curtime > (m_flLastChangeTime + 0.5)) )
		{
			m_flLastChangeTime = 0;
			sIDString[0] = 0;
			m_iLastEntIndex = 0;
		}
		else
		{
			// Keep re-using the old one
			iEntIndex = m_iLastEntIndex;
		}
	}
	else
	{
		m_flLastChangeTime = gpGlobals->curtime;
	}

	if ( !iEntIndex )
	{
		ShowChildren( false );
		return;
	}

	// Some entities we always want to check, cause the text may change
	// even while we're looking at it
	// Is it a player?
	if ( IsPlayerIndex( iEntIndex ) )
	{
		C_TerrorPlayer *pPlayer = static_cast<C_TerrorPlayer*>(cl_entitylist->GetEnt( iEntIndex ));

		if ( !pPlayer )
		{
			// This can happen because the object was destroyed
			sIDString[0] = 0;
			m_iLastEntIndex = 0;
			ShowChildren( false );
			return;
		}

		// If we can't use the player, we're done
		if ( iUseEntIndex != iEntIndex )
		{
			ShowChildren( false );
			return;
		}

		const wchar_t *useString = pPlayer->GetUseString( pLocalPlayer );
		if ( !useString || !*useString )
		{
			ShowChildren( false );
			return;
		}

		if ( pLocalPlayer->GetReviveTarget() == pPlayer )
		{
			if ( !m_inRevivingPos )
			{
				GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "TargetIDReviveProgress" );
				m_inRevivingPos = true;
			}
		}
		else
		{
			if ( m_inRevivingPos )
			{
				GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "TargetIDNormal" );
				m_inRevivingPos = false;
			}
		}

		c = m_cCTColor;
		wcsncpy( sIDString, useString, sizeof( sIDString ) / sizeof( wchar_t ) );
		m_iLastEntIndex = iEntIndex;
	}
	else
	{
		C_BaseEntity *pEnt = cl_entitylist->GetEnt( iEntIndex );

		if ( !pEnt || !pEnt->InSameTeam(pLocalPlayer) )
		{
			// This can happen because the object was destroyed
			sIDString[0] = 0;
			m_iLastEntIndex = 0;
		}
		else if ( iEntIndex == iUseEntIndex ) // TERROR
		{
			if ( pLocalPlayer->GetTeamNumber() != TEAM_SURVIVOR || !pLocalPlayer->IsAlive() )
			{
				ShowChildren( false );
				return;
			}

			// Usable entity
			useType = pEnt->GetUseType( pLocalPlayer );
			switch ( useType )
			{
			case C_BaseEntity::USE_DUPLICATE:
			case C_BaseEntity::USE_DOWNGRADE:
				c = m_cDowngradeColor;
				break;
			case C_BaseEntity::USE_NORMAL:
				c = m_cCTColor;
				break;
			case C_BaseEntity::USE_UPGRADE:
				c = m_cUpgradeColor;
				break;
			}
			wcsncpy( sIDString, pEnt->GetUseString( pLocalPlayer ), sizeof( sIDString ) / sizeof( wchar_t ) );
			m_iLastEntIndex = iEntIndex;
		}
		else
		{
			// Don't check validity if it's sent by the server
			C_TransitioningPlayer *transitioningPlayer = dynamic_cast< C_TransitioningPlayer * >(pEnt);
			if ( transitioningPlayer )
			{
				c = transitioningPlayer->GetColor();
			}
			else
			{
				c = m_cCTColor;
			}

			g_pVGuiLocalize->ConvertANSIToUnicode( pEnt->GetIDString(), sIDString, sizeof(sIDString) );
			m_iLastEntIndex = iEntIndex;
		}
	}

	ShowChildren( sIDString[0] ? true : false );
	if ( sIDString[0] )
	{
		Label *pLabel = dynamic_cast< Label * >(FindChildByName( "TargetIDLabel" ));
		if ( pLabel )
		{
			pLabel->SetText( sIDString );
			pLabel->SizeToContents();

			switch ( useType )
			{
			case C_BaseEntity::USE_NORMAL:
			case C_BaseEntity::USE_UPGRADE:
				pLabel->SetFgColor( m_normalFgColor );
				pLabel->SetBgColor( m_normalBgColor );
				break;
			case C_BaseEntity::USE_DOWNGRADE:
			case C_BaseEntity::USE_DUPLICATE:
				pLabel->SetFgColor( m_downgradeFgColor );
				pLabel->SetBgColor( m_downgradeBgColor );
				break;
			}
		}

		/*
		int wide, tall;
		int ypos = YRES(260);
		int xpos = XRES(10);

		vgui::surface()->GetTextSize( m_hFont, sIDString, wide, tall );
		xpos = (ScreenWidth() - wide) / 2;
		
		vgui::surface()->DrawSetTextFont( m_hFont );
		vgui::surface()->DrawSetTextPos( xpos, ypos );
		vgui::surface()->DrawSetTextColor( c );
		vgui::surface()->DrawPrintText( sIDString, wcslen(sIDString) );
		*/

		if( IsX360() ) //display the Press X Button String.
		{
			if(m_hButtonFont && !IsPlayerIndex(iEntIndex))
			{
				//This code needs to be redone  The string should not be hard coded and the location should be driven from the res files.
				int xpos = 0;
				int ypos = 0;
				int tall = 0;
				pLabel->GetPos( xpos, ypos );
				tall = pLabel->GetTall();

				sIDString[0] = 0;
				Q_wcsncpy( sIDString, L"Press ", sizeof(wchar_t) * MAX_ID_STRING );

				int msgWide, msgTall;
				vgui::surface()->GetTextSize( m_hFont, sIDString, msgWide, msgTall );

				int btnWide, btnTall;
				vgui::surface()->GetTextSize( m_hButtonFont, L"X", btnWide, btnTall );

				xpos = (ScreenWidth() / 2) - ((msgWide + btnWide) / 2);
				ypos += tall + 4;

				vgui::surface()->DrawSetTextPos( xpos, ypos );
				vgui::surface()->DrawPrintText( sIDString, Q_wcslen(sIDString) );
				xpos += msgWide + 4;

				vgui::surface()->DrawSetTextFont( m_hButtonFont );
				vgui::surface()->DrawSetTextPos( xpos, ypos - (btnTall / 4) );
				vgui::surface()->DrawPrintText( L"X", 1 );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
class CPlayerLabel : public vgui::EditablePanel, public CHudElement
{
	DECLARE_CLASS_SIMPLE( CPlayerLabel, vgui::EditablePanel );

public:
	CPlayerLabel( const char *pElementName );

	void Init( void );
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void Paint( void );
	void VidInit( void );

private:
	void			DrawPlayerCaption( C_TerrorPlayer *player, int alpha, bool drawOtherTeam );
	void			InitFormatStrings();

	vgui::HFont		m_hFont;
	int				m_iLastEntIndex;
	float			m_flLastChangeTime;
	CUtlVector< wchar_t	> m_vecLocalizedTargetIdFmtStr[ 2 ];

};

DECLARE_HUDELEMENT( CPlayerLabel );


//--------------------------------------------------------------------------------------------------------
CPlayerLabel::CPlayerLabel( const char *pElementName ) :
	CHudElement( pElementName ), BaseClass( NULL, "PlayerLabel" )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	m_hFont = g_hFontTrebuchet24;
	m_flLastChangeTime = 0;
	m_iLastEntIndex = 0;

	InitFormatStrings();
	
	SetHiddenBits( HIDEHUD_MISCSTATUS );
}

void CPlayerLabel::InitFormatStrings()
{
	char const *pchLabels[ 2 ] =
	{
		"#L4D_TargetID_Player_Health",
		"#L4D_TargetID_Player"
	};

	for ( int i = 0; i < 2 ; ++i )
	{
		m_vecLocalizedTargetIdFmtStr[ i ].RemoveAll();
		const wchar_t *str = g_pVGuiLocalize->Find( pchLabels[ i ] );
		if ( str )
		{
			int len = wcslen( str );
			m_vecLocalizedTargetIdFmtStr[ i ].AddMultipleToTail( len + 1, str );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CPlayerLabel::Init( void )
{
}

//--------------------------------------------------------------------------------------------------------
void CPlayerLabel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	SetBounds( 0, 0, ScreenWidth(), ScreenHeight() );
	BaseClass::ApplySchemeSettings( scheme );
	SetPaintBackgroundEnabled( false );
	m_hFont = scheme->GetFont( "TargetID", true );

	InitFormatStrings();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Clear out string etc between levels
 */
void CPlayerLabel::VidInit( void )
{
	CHudElement::VidInit();

	m_flLastChangeTime = 0;
	m_iLastEntIndex = 0;
}


//--------------------------------------------------------------------------------------------------------
void CPlayerLabel::DrawPlayerCaption( C_TerrorPlayer *pPlayer, int alpha, bool drawOtherTeam )
{
	C_TerrorPlayer *pLocalPlayer = (C_TerrorPlayer *)C_TerrorPlayer::GetLocalPlayer();
	if ( !pLocalPlayer )
	{
		return;
	}

	// fade player names when local player's vision is obscured by boomer vomit
	if ( pLocalPlayer->IsIT() )
	{
		float flDimValue = 1.0f;
		float flItValue = pLocalPlayer->GetITRemainingRatio();
		if ( flItValue < 0.5f )
		{
			flItValue = MAX( 0.0f, flItValue - cl_glow_it_timer_ratio_reduction.GetFloat() );
		}

		if ( flItValue > 0.99f )
		{
			// Fade out the first 1% of the vomit time
			flDimValue = clamp ( ( flItValue - 0.99f ) / 0.01f, 0.0f, 1.0f );
		}
		else
		{
			// Fade back in when the vomit is mostly gone
			flDimValue = 1.0f - flItValue;
			flDimValue = clamp( ( ( flDimValue - 0.7f ) / 0.3f ) * 8.0f, 0.0f, 1.0f );
		}
		if ( flDimValue <= 0 )
			return;

		alpha *= flDimValue;
	}

	Color c = GetColorForPlayer( pPlayer->entindex() );
	c[3] = alpha;

	wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
	g_pVGuiLocalize->ConvertANSIToUnicode( pPlayer->GetPlayerName(), wszPlayerName, sizeof(wszPlayerName) );

	// Localize the bot names...
	if ( pPlayer && pPlayer->IsBot() )
	{
		C_SurvivorBot *pBot = dynamic_cast< C_SurvivorBot *>( pPlayer );

		if ( pBot && !pBot->HasAHumanSpectator() )
		{
			wchar_t *pLocalizedName = g_pVGuiLocalize->Find( SurvivorCharacterLocalizedDisplayName( pPlayer->GetCharacter() ) );

			if ( pLocalizedName )
			{
				wcsncpy( wszPlayerName, pLocalizedName, MAX_PLAYER_NAME_LENGTH );
			}
		}
	}

	wchar_t *pPlayerName = wszPlayerName;

	wchar_t wszPlayerDisplay[100];

	if ( pPlayer->IsBot() && pPlayer->GetTeamNumber() == TEAM_SURVIVOR )
	{
		C_SurvivorBot *pBot = ToSurvivorBot( pPlayer );
		if ( pBot )
		{
			if ( pBot->GetHumanSpectatorUserID() > 0 )
			{
				// representing an idle player, put "IDLE: " in front of the name
#ifdef WIN32
				_snwprintf ( wszPlayerDisplay, sizeof( wszPlayerDisplay ) / sizeof( wchar_t ), L"%s: %s", g_pVGuiLocalize->FindSafe("L4D_Scoreboard_Idle" ), wszPlayerName );
#else
				_snwprintf ( wszPlayerDisplay, sizeof( wszPlayerDisplay ) / sizeof( wchar_t ), L"%S: %S", g_pVGuiLocalize->FindSafe("L4D_Scoreboard_Idle" ), wszPlayerName );
#endif
				pPlayerName = wszPlayerDisplay;
			}
		}
	}

	bool bAllies = pPlayer->InSameTeam( pLocalPlayer );

	if ( drawOtherTeam || bAllies || (pLocalPlayer->GetTeamNumber() != TEAM_SURVIVOR && pLocalPlayer->GetTeamNumber() != TEAM_ZOMBIE) )
	{
		// safe to display TargetID - do nothing
	}
	else
	{
		// Survivor pointing at an incap tank, or a tank pointing at an incap survivor
		return;
	}

	// Draw the player name over the player's head
	float flZOffset = 0;

	Vector centerPos = pPlayer->GetRenderOrigin();
	centerPos.z += pPlayer->GetPlayerNameZOffset();

	if ( pPlayer->GetTeamNumber() == TEAM_ZOMBIE )
	{
		switch( pPlayer->GetClass() )
		{
		case ZOMBIE_BOOMER:
			flZOffset = hud_targetid_name_height_boomer.GetFloat();
			break;
		case ZOMBIE_HUNTER:
		case ZOMBIE_JOCKEY:
			flZOffset = hud_targetid_name_height_boomer.GetFloat();	
			break;
		case ZOMBIE_SMOKER:
		case ZOMBIE_SPITTER:
			flZOffset = hud_targetid_name_height_smoker.GetFloat();	
			break;
		case ZOMBIE_TANK:
		case ZOMBIE_CHARGER:
			flZOffset = hud_targetid_name_height_tank.GetFloat();	
			break;
		default:
			flZOffset = hud_targetid_name_height.GetFloat();
			break;
		}
	}
	else
	{
		flZOffset = hud_targetid_name_height.GetFloat();

		if ( pLocalPlayer->GetTeamNumber() == TEAM_ZOMBIE )
		{
			c[3] *= pPlayer->GetGlowAlpha();
		}
	}

	// apply the offset in the viewer's up direction instead of in pure z
	centerPos = centerPos + flZOffset * CurrentViewUp();

	int screenX, screenY;
	if ( GetVectorInScreenSpace( centerPos, screenX, screenY ) )
	{
#define MAX_ID_STRING 256
		wchar_t sIDString[ MAX_ID_STRING ];
		sIDString[0] = 0;

		if ( hud_targetid_health.GetBool() )
		{
			wchar_t wszHealth[ MAX_PLAYER_NAME_LENGTH ];
			g_pVGuiLocalize->ConvertANSIToUnicode( VarArgs( "%d", pPlayer->GetHealth() ), wszHealth, sizeof(wszHealth) );
			g_pVGuiLocalize->ConstructString( sIDString, sizeof(sIDString), m_vecLocalizedTargetIdFmtStr[ 0 ].Base(), 2, pPlayerName, wszHealth );
		}
		else
		{
			g_pVGuiLocalize->ConstructString( sIDString, sizeof(sIDString), m_vecLocalizedTargetIdFmtStr[ 1 ].Base(), 1, pPlayerName );
		}

		int wide, tall;
		vgui::surface()->GetTextSize( m_hFont, sIDString, wide, tall );
		int xpos = screenX - wide/2;
		int ypos = screenY - tall/2;

		vgui::surface()->DrawSetTextFont( m_hFont );

		vgui::surface()->DrawSetTextPos( xpos+1, ypos+1 );
		vgui::surface()->DrawSetTextColor( Color(0,0,0,c[3]) );	// use the alpha from the draw color
		vgui::surface()->DrawPrintText( sIDString, wcslen(sIDString) );

		vgui::surface()->DrawSetTextPos( xpos, ypos );
		vgui::surface()->DrawSetTextColor( c );
		vgui::surface()->DrawPrintText( sIDString, wcslen(sIDString) );

		float fProgress = 0.f;
		float fProgressBuffer = 0.f;
		bool bDrawProgressBar = false;

		TerrorPlayerUseAction iCurrentAction = pPlayer->GetCurrentUseAction();
		if ( iCurrentAction == USE_ACTION_TIMED_BUTTON || iCurrentAction == USE_ACTION_SCRIPT_OBJECT )
		{
			if( pPlayer->m_flProgressBarDuration > 0 )
			{
				// ProgressBarStartTime is now with respect to m_flSimulationTime rather than local time
				fProgress = (pPlayer->m_flSimulationTime - pPlayer->m_flProgressBarStartTime) / pPlayer->m_flProgressBarDuration;
				fProgress = clamp( fProgress, 0, 1 );
				fProgressBuffer = 0.f;

				vgui::surface()->DrawSetColor( 255, 255, 255, 255 );
				bDrawProgressBar = true;
			}
		}

		if ( !pPlayer->IsIncapacitated() && pPlayer->GetTeamNumber() == TEAM_SURVIVOR )
		{
			C_WeaponCSBase *pWeapon = pLocalPlayer->GetActiveCSWeapon();
			if ( pWeapon && ( pWeapon->GetWeaponID() == WEAPON_FIRST_AID_KIT || pWeapon->GetWeaponID() == WEAPON_PAIN_PILLS || pWeapon->GetWeaponID() == WEAPON_ADRENALINE ) )
			{
				// Draw health bars if the local player is holding a health item
				fProgress = pPlayer->GetHealth() / 100.0f;
				fProgressBuffer = pPlayer->GetHealthBuffer() / 100.0f;

				bool bIncapped = pPlayer->IsIncapacitated();
				bool bGoingToDie = pPlayer->IsGoingToDie();
				vgui::surface()->DrawSetColor( GetHealthColor( GetHealthRange( bIncapped, bGoingToDie, pPlayer->GetHealth(), pPlayer->GetMaxHealth() ) ) );
				bDrawProgressBar = true;
			}
		}

		if ( bDrawProgressBar )
		{
			int iProgressBarHeight = MAX( 6, (tall>>2) );
			int iProgressBarWidth = MAX( 104, iProgressBarHeight * 15 );
			int iSolidWidth = MAX( 2, iProgressBarWidth * fProgress );
			int iBufferWidth = iProgressBarWidth * fProgressBuffer;

			vgui::surface()->DrawOutlinedRect( xpos, ypos + tall, xpos + iProgressBarWidth, ypos + tall + iProgressBarHeight );
			vgui::surface()->DrawFilledRect( xpos + 2, ypos + tall + 2, xpos + iSolidWidth - 2, ypos + tall + iProgressBarHeight - 2 );

			int iDashX = xpos + iSolidWidth;

			while ( iDashX < xpos + iSolidWidth + iBufferWidth )
			{
				vgui::surface()->DrawFilledRect( iDashX, ypos + tall + 2, iDashX + 2, ypos + tall + iProgressBarHeight - 2 );

				iDashX += 4;
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CPlayerLabel::Paint( void )
{
#define MAX_ID_STRING 256
	wchar_t sIDString[ MAX_ID_STRING ];
	sIDString[0] = 0;

	C_TerrorPlayer *pLocalPlayer = (C_TerrorPlayer *)C_TerrorPlayer::GetLocalPlayer();

	if ( !pLocalPlayer )
	{
		return;
	}

	if ( gameui_ingame_menu_active.GetBool() )
	{
		return;
	}

	if ( pLocalPlayer->GetViewEntity() )
	{
		// The player's view is controlled, so they are probably in an intro or outro! Don't show the labels!
		return;
	}

	if ( sv_disable_glow_survivors.GetBool() )
		return;

	bool bZombie = pLocalPlayer->GetTeamNumber() == TEAM_ZOMBIE;

	// Not allowed on impossible because it would reveal people's positions behind walls
	if ( pLocalPlayer->IsAlive() && GetDifficulty() != DIFFICULTY_IMPOSSIBLE )
	{
		// Check cases for drawing player names even when they're not under the crosshair
		int iTeam = pLocalPlayer->GetTeamNumber();
		int iPlayerState = PlayerCollector::ALIVE;
		if ( iTeam == TEAM_ZOMBIE )
		{
			iTeam = TEAM_ANY;
			iPlayerState |= PlayerCollector::GHOST;
		}
		PlayerCollector players( TEAM_ANY, iPlayerState );	// changed to TEAM_ANY so we can enumerate l4d1 survivors
		ForEachTerrorPlayer( players );

		Vector vForward;
		pLocalPlayer->EyeVectors( &vForward );

		bool bPlayerTalking = GetClientVoiceMgr()->IsLocalPlayerSpeaking( pLocalPlayer->GetSplitScreenPlayerSlot() );

		for ( int i = 0; i < players.m_playerVector.Count(); ++i )
		{
			C_TerrorPlayer *pPlayer = players.m_playerVector[i];

			if ( !pPlayer || pPlayer == pLocalPlayer || pPlayer->GetTeamNumber() == TEAM_SPECTATOR )
			{
				// Don't draw a label on the local player or players that are observing someone other than themselves
				continue;
			}

			if ( iTeam == TEAM_SURVIVOR )
			{
				if ( !pPlayer->IsOnASurvivorTeam() )
					continue;
			}

			if ( pPlayer->IsDormant() )
			{
				continue;
			}

			if ( bPlayerTalking )
			{
				// When you're talking, show the names of other players so you know who you are talking to
				DrawPlayerCaption( pPlayer, 255, false );
				continue;
			}

			// Get the vector to the other player
			Vector vToPlayer = ( pPlayer->WorldSpaceCenter() - pLocalPlayer->EyePosition() );
			float fDistance = VectorNormalize( vToPlayer );

			if ( fDistance < 150.0f )
			{
				// They are close enough to always show their name regardless of the dot product
				DrawPlayerCaption( pPlayer, 255, bZombie );
			}
			else if ( fDistance < 1000.0f )
			{
				// Check if they are in our general view cone
				float fDot = vToPlayer.Dot( vForward );

				if ( fDot > ( ( bZombie && engine->IsSplitScreenActive() ) ? hud_targetid_pz_ss_view_cone.GetFloat() : hud_targetid_player_view_cone.GetFloat() ) )
				{
					DrawPlayerCaption( pPlayer, 255, bZombie );
				}
			}
		}
	}

	// Get our target's ent index
	int iEntIndex = pLocalPlayer->GetIDTarget();

	if ( !pLocalPlayer->IsAlive() )
	{
		if ( pLocalPlayer->GetObserverTarget() )
		{
			iEntIndex = pLocalPlayer->GetObserverTarget()->entindex();
		}
	}

	int iUseEntIndex = pLocalPlayer->GetUseTarget();
	if ( iUseEntIndex )
	{
		iEntIndex = iUseEntIndex;
	}

	// Didn't find one?
	if ( !iEntIndex )
	{
		// Check to see if we should clear our ID
		if ( m_flLastChangeTime && (gpGlobals->curtime > (m_flLastChangeTime + 0.5)) )
		{
			m_flLastChangeTime = 0;
			sIDString[0] = 0;
			m_iLastEntIndex = 0;
		}
		else
		{
			// Keep re-using the old one
			iEntIndex = m_iLastEntIndex;
		}
	}
	else
	{
		m_flLastChangeTime = gpGlobals->curtime;
	}

	if ( !iEntIndex )
	{
		return;
	}

	// Some entities we always want to check, cause the text may change
	// even while we're looking at it
	// Is it a player?
	if ( !IsPlayerIndex( iEntIndex ) )
	{
		return;
	}

	C_TerrorPlayer *pPlayer = static_cast<C_TerrorPlayer*>(cl_entitylist->GetEnt( iEntIndex ));

	if ( !pPlayer )
	{
		// This can happen because the object was destroyed
		sIDString[0] = 0;
		m_iLastEntIndex = 0;
		return;
	}

	DrawPlayerCaption( pPlayer, 255, false );
	m_iLastEntIndex = iEntIndex;
}


//--------------------------------------------------------------------------------------------------------
