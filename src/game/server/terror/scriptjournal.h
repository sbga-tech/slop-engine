//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Journaling class for scripted mutations
//
//=============================================================================//

#ifndef SCRIPTJOURNAL_H
#define SCRIPTJOURNAL_H

#include "director.h"

class CScriptJournal
{
public:
	CScriptJournal();
	void Reset( void );
	void TermScripts( void );
	void ToggleJournal( void );
	void UpdateJournal( void );
	void SetScriptLevel( CDirector::ScriptLevels_t level );

private:
	void DumpEntityInfoToSq( const char *pszHeader, CUtlVector<CTerrorPlayer*> &pPlayers, bool bAddClose = true );  // helper for journaling
	void Journal( void );

	bool m_bJournal;
	bool m_bJournalTimerInfo;
	CountdownTimer m_journalTimer;
	FileHandle_t m_journalFileHandle;
	HSCRIPT m_hJournalFunc;      // allow modes to write to the journalling stream
	float m_flJournalTickRate;

	CDirector::ScriptLevels_t m_scriptLevel;
};

#endif // SCRIPTJOURNAL_H
