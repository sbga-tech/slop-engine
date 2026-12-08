//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: HUD class for scripted mutations
//
//=============================================================================//

#ifndef SCRIPTHUD_H
#define SCRIPTHUD_H

#include "director.h"

class CScriptHud
{
public:
	CScriptHud();
	void  Reset( void );
	void  TermScripts( void );
	void SetScriptLevel( CDirector::ScriptLevels_t level );

	void  HUDFrameUpdate( void );
	void  HUDManageTimers( int iTimerId, int iOp, float fNewBase );
	float HUDReadTimer( int iTimerId);

	bool  HUDSetLayout( HSCRIPT hHUDTable );
	void  HUDRefresh( void );

	void  HUDSetPosition( int slot, float x, float y, float w, float h );

private:
	// HUD support and data structures
	// returns what slot it used/found, or -1 for fail
	int  HUDParseElementData( HSCRIPT hElement, bool bForceUpdate = false );

	//
	void HUDDoUpdate( bool bForce = false );  // or some other way - plus move all the sets

	HSCRIPT m_hHUDTable;
	HSCRIPT m_hHUDUpdateFunc;
	CountdownTimer m_HUDUpdateTimer;

// 	void DumpEntityInfoToSq( const char *pszHeader, CUtlVector<CTerrorPlayer*> &pPlayers, bool bAddClose = true );  // helper for journaling
// 	void Journal( void );

	bool m_bHUDLoaded;

	CDirector::ScriptLevels_t m_scriptLevel;
};

#endif // SCRIPTHUD_H
