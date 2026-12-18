// Cache validation for the actual open file, including overrides in mounted archives.
#pragma once

#include "filesystem.h"

#define FILE_IDENTITY_INTERFACE_VERSION "FileIdentity001"

struct FileIdentity_t
{
	uint64 source;
	uint64 revision;
	uint32 volume;
	uint32 size;
};

abstract_class IFileIdentity
{
public:
	virtual bool GetIdentity( FileHandle_t file, FileIdentity_t &identity ) = 0;
};
