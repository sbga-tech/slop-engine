//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#ifndef MATCHEXT_L4D_H
#define MATCHEXT_L4D_H
#ifdef _WIN32
#pragma once
#endif

#include "../mm_framework.h"
#include "matchmaking/left4dead/imatchext_l4d.h"

class CMatchExtL4D : public IMatchExtL4D
{
	// Methods of IMatchExtL4D
public:
	// Get server map information for the session settings
	virtual KeyValues * GetAllMissions();
	virtual KeyValues * GetAllModes( void );
	virtual KeyValues * GetMapInfo( KeyValues *pSettings, KeyValues **ppMissionInfo = NULL );
	virtual KeyValues * GetMapInfoByBspName( KeyValues *pSettings, char const *szBspMapName, KeyValues **ppMissionInfo = NULL );
	virtual KeyValues * GetGameModeInfo( const char *gameMode );
	virtual KeyValues * GetRandomMission( KeyValues *pSettings, uint64 uiDlcMask );

public:
	void Initialize();
	void DebugPrint();
	
	void ParseMissionFromFile( char const *szFile, bool bBuiltIn, PublishedFileId_t fileID = 0 );
	void MakeGameModeCopy( char const *szGameMode, char const *szCopyName );
	void LoadGameModesFromFile( char const *szFile );
	void LoadCustomGameModes( void );

public:
	CMatchExtL4D();
	~CMatchExtL4D();

private:
	KeyValues *m_pKeyValues;
	CUtlStringMap< KeyValues * > m_mapFilesLoaded;
	CUtlStringMap< KeyValues * > m_mapMissionsLoaded;
};

// Match extension singleton
extern CMatchExtL4D *g_pMatchExtL4D;

//////////////////////////////////////////////////////////////////////////
//
// Helper functions
//

void FindMissionsForDlcMask( uint64 uiDlcMask, KeyValues *pGameSettings, CUtlVector< KeyValues * > &arrMissions );

// Bit mask of the DLC installed on this machine, one bit per DLC license id.
uint64 MatchSession_GetDlcInstalledMask();

void InitializeMemberSettings( KeyValues *pFullGameSettings );
void UpdateAggregateMembersSettings( KeyValues *pFullGameSettings, KeyValues *pUpdate );

#endif // MATCHEXT_L4D_H
