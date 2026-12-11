// Map-owned material files that live outside the search paths (plan §5.5, the cubemap sidecar): the engine serves the
// cubemap VTFs and cubemap material patches of the loaded map's maps/<map>.light, and the material system asks it
// before the filesystem for every VTF and VMT it reads. Append-only once shipped.
#ifndef IMATERIALSYSTEMMAPFILES_H
#define IMATERIALSYSTEMMAPFILES_H
#ifdef _WIN32
#pragma once
#endif

#include "tier1/interface.h"

class CUtlBuffer;

#define MATERIALSYSTEM_MAP_FILES_INTERFACE_VERSION "MaterialSystemMapFiles001"

abstract_class IMaterialMapFileSource
{
public:
	// path is the material system's file name ("materials/maps/<map>/c0_0_0.hdr.vtf"). Appends the file to buffer and
	// returns true when the source owns it; false sends the read to the filesystem. Called from any material loading
	// thread.
	virtual bool ReadMapFile( const char *path, CUtlBuffer &buffer ) = 0;

protected:
	virtual ~IMaterialMapFileSource() = default;
};

abstract_class IMaterialSystemMapFiles
{
public:
	// Main thread, before the first map's materials load. The source outlives the material system.
	virtual void SetMapFileSource( IMaterialMapFileSource *source ) = 0;

protected:
	virtual ~IMaterialSystemMapFiles() = default;
};

#endif
