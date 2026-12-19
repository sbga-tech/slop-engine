// Resolve the loose editor preview without changing normal sidecar search rules or pak member names.
#ifndef HLIGHT_RUNTIME_PATH_H
#define HLIGHT_RUNTIME_PATH_H
#pragma once

#include "filesystem.h"
#include "hlight_bsp.h"
#include "tier1/convar.h"

namespace hlight
{
// At level load on the main thread. A preview is an absolute loose MOD path so it cannot be shadowed by a VPK.
inline bool RuntimeSidecarPath( IFileSystem *fs, const char *map, bool listenServer, char *out, int bytes,
	bool *preview = nullptr )
{
	if ( preview )
		*preview = false;
	if ( !SidecarPath( map, out, bytes ) )
		return false;
	if ( !listenServer || !fs )
		return true;

	const ConVarRef selector( "r_light_editor_preview_map", true );
	const char *selected = selector.GetString();
	if ( !*selected )
		return true;

	constexpr int kExtensionBytes = sizeof( ".light" ) - 1;
	const char *leaf = V_UnqualifiedFileName( out );
	const int stemBytes = V_strlen( leaf ) - kExtensionBytes;
	if ( stemBytes <= 0 || V_strlen( selected ) != stemBytes || V_strnicmp( selected, leaf, stemBytes ) )
		return true;

	char relative[MAX_PATH];
	const int length = V_snprintf( relative, sizeof( relative ), "%.*s.preview.light",
		V_strlen( out ) - kExtensionBytes, out );
	char full[MAX_FILEPATH];
	if ( length > 0 && length < int( sizeof( relative ) ) &&
		fs->RelativePathToFullPath( relative, "MOD", full, sizeof( full ), FILTER_CULLPACK ) &&
		V_IsAbsolutePath( full ) && V_strlen( full ) < bytes )
	{
		V_strncpy( out, full, bytes );
		if ( preview )
			*preview = true;
	}
	return true;
}
} // namespace hlight
#endif
