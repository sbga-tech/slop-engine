//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
//=====================================================================================//

#ifndef SCOREBOARD_ENTRY_H
#define SCOREBOARD_ENTRY_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/editablepanel.h"

//--------------------------------------------------------------------------------------------------------
// Selectable player entry in the scoreboard 
class CScoreboardEntry : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CScoreboardEntry, vgui::EditablePanel );

public:
	CScoreboardEntry( vgui::Panel *pParent, const char *pPanelName );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PaintBackground( void );

	void SetHasFocus( bool bFocus );
	void SetPlayerName( const char *pName, bool bPresentAtRoundStart );
	void SetPlayerTime( const char *pTime );
	void SetMedalIcon( const char *pIcon );
	void SetPlayerIndex( int index );
	int  GetPlayerIndex( void ) { return m_iPlayerIndex; }

private:
	void MoveSelection( bool bMoveDown );

	int m_iSplitscreenInputPlayer;
	bool m_bHasFocus;
	int m_nTextWide;
	int m_iPlayerIndex;
	vgui::HFont m_hTextFont;
};

#endif // SCOREBOARD_ENTRY_H
