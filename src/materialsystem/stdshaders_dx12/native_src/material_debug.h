// Dynamic draw state, never part of a snapshot or cached texture bindings.
#ifndef DX12_MATERIAL_DEBUG_H
#define DX12_MATERIAL_DEBUG_H

#define MATERIAL_DEBUG_NORMAL 0
#define MATERIAL_DEBUG_UNLIT 1
#define MATERIAL_DEBUG_LIGHTING 2
#define MATERIAL_DEBUG_DIFFUSE 3

#ifdef __cplusplus
inline float DX12MaterialDebugMode( bool noDebugOverride = false )
{
	if ( g_pConfig->nFullbright == 1 )
		return MATERIAL_DEBUG_UNLIT;
	if ( g_pConfig->nFullbright == 2 )
		return noDebugOverride ? MATERIAL_DEBUG_DIFFUSE : MATERIAL_DEBUG_LIGHTING;
	return g_pConfig->UseSpecular() ? MATERIAL_DEBUG_NORMAL : MATERIAL_DEBUG_DIFFUSE;
}
#else
// TEXTURE_GREY (128 sRGB), applied after the material layers so alpha still cuts the original silhouette.
static const float MATERIAL_DEBUG_GREY = 0.2158605;
#endif

#endif
