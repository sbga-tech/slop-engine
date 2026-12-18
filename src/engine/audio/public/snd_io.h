//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef SND_IO_H
#define SND_IO_H
#pragma once

#include "tier2/riff.h"

//-----------------------------------------------------------------------------
// Purpose: Implements Audio IO on the engine's COMMON filesystem
//-----------------------------------------------------------------------------
class COM_IOReadBinary : public IFileReadBinary
{
public:
	FileHandle_t open( const char *pFileName );
	int read( void *pOutput, int size, FileHandle_t file );
	void seek( FileHandle_t file, int pos );
	unsigned int tell( FileHandle_t file );
	unsigned int size( FileHandle_t file );
	void close( FileHandle_t file );
};

extern IFileReadBinary *g_pSndIO;

#endif // SND_IO_H
