//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//===========================================================================//

#ifndef FILESYSTEM_ENGINE_H
#define FILESYSTEM_ENGINE_H
#include "tier0/platform.h"
#ifdef _WIN32
#pragma once
#endif


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class IFileSystem;
class CSysModule;


//-----------------------------------------------------------------------------
// Filesystem interface
//-----------------------------------------------------------------------------
extern IFileSystem *g_pFileSystem;


//-----------------------------------------------------------------------------
// Loads DLLs through the file system (used by steam)
//-----------------------------------------------------------------------------
CSysModule *FileSystem_LoadModule(const char *path);
void FileSystem_UnloadModule(CSysModule *pModule);

void FileSystem_SetWhitelistSpewFlags();
void FileSystem_InitAddons();
void FileSystem_ShutdownAddons();
void FileSystem_ManageAddonsForActiveSession( bool vanilla, const char *mission, const char *mode );
// Disconnect to the main menu: re-expose inactive missions or apply a deferred Workshop mount change.
void FileSystem_ShowMainMenuAddons();
bool FileSystem_ResolveAddonPath( const char *name, char *path, int size );
bool FileSystem_RetailWorkshopCurrent( uint64 id, uint32 updated );

#endif // FILESYSTEM_ENGINE_H
