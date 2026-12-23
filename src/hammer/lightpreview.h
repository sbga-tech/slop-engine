//===== Copyright (c) Valve Corporation. All Rights Reserved. ======
//
// Purpose: The lit 3D view: the map's light entities as runtime lights of the DX12 forward renderer, with the direct
//			lighting the in-game light editor shows.
//
//==================================================================
#ifndef LIGHTPREVIEW_H
#define LIGHTPREVIEW_H
#ifdef _WIN32
#pragma once
#endif

class CCamera;
class CMapWorld;

namespace LightPreview
{
	// Brackets the lit draws of one view. Everything drawn between a successful Begin and End receives the lights.
	// After an edit, shadows that do not follow the camera catch up over the next views, or at once if asked to.
	bool Begin( CMapWorld *pWorld, CCamera *pCamera, bool bCompleteShadows );
	void End();
	// The last Begin drew the map's sky, so sky faces need not be drawn.
	bool HasSky();
	// Shadows are still catching up: draw the view again.
	bool NeedsRedraw();
	// A light or a shadow caster may have changed: gather the map again before the next view.
	void Invalidate();
	// Before the material system goes away.
	void Shutdown();
}

#endif // LIGHTPREVIEW_H
