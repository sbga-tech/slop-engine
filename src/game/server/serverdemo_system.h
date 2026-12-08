//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef SERVERDEMO_SYSTEM_H_
#define SERVERDEMO_SYSTEM_H_
#ifdef _WIN32
#pragma once
#endif

//------------------------------------------------------------------------------------------------------------------------

class KeyValues;

//------------------------------------------------------------------------------------------------------------------------

//
// It's possible that this class should derive from something like CAutoGameSystem or
// something similar.  At the moment I'm just worried about ordering.
//
class IServerDemoSystem
{
public:
	virtual ~IServerDemoSystem() {}

	virtual void Think() = 0;
	
	virtual void PostRecordingMessage( KeyValues* pMsg ) = 0;

	virtual void WriteDemoToDiskForClient( int iClient, char const* pFilename ) = 0;

	virtual void OnInitLevel( char const* pMapName ) = 0;
	virtual void OnShutdownLevel() = 0;
};

//------------------------------------------------------------------------------------------------------------------------

extern IServerDemoSystem* g_pServerDemoSystem;

//------------------------------------------------------------------------------------------------------------------------

bool ServerDemoSystem_Init();
void ServerDemoSystem_Shutdown();

//------------------------------------------------------------------------------------------------------------------------

#endif // SERVERDEMO_SYSTEM_H_
