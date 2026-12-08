//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
//=====================================================================================//

#include "cbase.h"
#include "vgui/isurface.h"
#include "vgui_controls/label.h"
#include "vgui_avatarimage.h"
#include "iconpanel.h"
#include "scoreboardentry.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
CScoreboardEntry::CScoreboardEntry( vgui::Panel *pParent, const char *pPanelName ) : BaseClass( pParent, pPanelName )
{
	m_bHasFocus = false;
}

//--------------------------------------------------------------------------------------------------------
void CScoreboardEntry::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "Resource/UI/SurvivalModeScoreboardEntry.res" );

	BaseClass::ApplySchemeSettings( pScheme );
}

//--------------------------------------------------------------------------------------------------------
void CScoreboardEntry::PaintBackground( void )
{
	BaseClass::PaintBackground();

	if ( m_bHasFocus )
	{
		int x, y;
		x = y = 0;
		int wide, tall;
		GetSize( wide, tall );

		int textWide = m_nTextWide;

		// draw backing rectangle
		vgui::surface()->DrawSetColor( Color( 0, 0, 0, 255 ) );
		vgui::surface()->DrawFilledRectFade( x, y, x+wide, y+tall, 0, 255, true );

		// draw blotch
		vgui::surface()->DrawSetColor( Color( 120, 20, 20, 255 ) );
		int blotchWide = textWide + vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 60 );
		int blotchX = x;
		vgui::surface()->DrawFilledRectFade( blotchX, y, blotchX + 0.25f * blotchWide, y+tall, 0, 150, true );
		vgui::surface()->DrawFilledRectFade( blotchX + 0.25f * blotchWide, y, blotchX + blotchWide, y+tall, 150, 0, true );

		// draw border lines
		vgui::surface()->DrawSetColor( Color( 240, 0, 0, 255 ) );
		vgui::surface()->DrawFilledRectFade( x, y, x + 0.5f * wide, y+2, 0, 255, true );
		vgui::surface()->DrawFilledRectFade( x + 0.5f * wide, y, x + wide, y+2, 255, 0, true );
		vgui::surface()->DrawFilledRectFade( x, y+tall-2, x + 0.5f * wide, y+tall, 0, 255, true );
		vgui::surface()->DrawFilledRectFade( x + 0.5f * wide, y+tall-2, x + wide, y+tall, 255, 0, true );
	}
}

//--------------------------------------------------------------------------------------------------------
void CScoreboardEntry::SetHasFocus( bool bFocus )
{
	m_bHasFocus = bFocus;
}

//--------------------------------------------------------------------------------------------------------
void CScoreboardEntry::SetPlayerName( const char *pName, bool bPresentAtRoundStart )
{
	vgui::Label *pPlayerName = dynamic_cast< vgui::Label* >( FindChildByName( "SurvivorName" ) );
	if ( pPlayerName && pName )
	{
		pPlayerName->SetText( pName );
		pPlayerName->SetAlpha( bPresentAtRoundStart ? 255 : 32 );

		int textTall;
		wchar_t szUnicode[512];
		pPlayerName->GetText( szUnicode, sizeof( szUnicode ) );
		m_hTextFont = pPlayerName->GetFont();
		vgui::surface()->GetTextSize( m_hTextFont, szUnicode, m_nTextWide, textTall );
	}
}

//--------------------------------------------------------------------------------------------------------
void CScoreboardEntry::SetPlayerIndex( int index )
{
	m_iPlayerIndex = index;
	CAvatarImagePanel *pAvatar = dynamic_cast< CAvatarImagePanel* >( FindChildByName( "SurvivorAvatar" ) );
	if ( pAvatar )
	{
		pAvatar->SetVisible( index > 0 );
		pAvatar->SetPlayerByIndex( index );
	}
}

//--------------------------------------------------------------------------------------------------------
void CScoreboardEntry::SetPlayerTime( const char *pTime )
{
	if ( pTime )
	{
		SetControlString( "SurvivorTime", pTime );
	}
}

//--------------------------------------------------------------------------------------------------------
void CScoreboardEntry::SetMedalIcon( const char *pIcon )
{
	CIconPanel *pIconPanel = dynamic_cast< CIconPanel* >( FindChildByName( "SurvivorMedal" ) );
	if ( pIconPanel && pIcon )
	{
		pIconPanel->SetIcon( pIcon );
	}
}
