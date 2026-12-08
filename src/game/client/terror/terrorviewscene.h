//--------------------------------------------------------------------------------------------------------
// TerrorViewScene.h
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef TERROR_VIEW_SCENE_H
#define TERROR_VIEW_SCENE_H
#ifdef _WIN32
#pragma once
#endif

#include "cs_view_scene.h"

//--------------------------------------------------------------------------------------------------------
/**
 * Implements the interface to view rendering for the client .dll
 */
class CTerrorViewRender : public CCSViewRender
{
	typedef CCSViewRender BaseClass;

public:
	CTerrorViewRender();

	virtual void RenderPlayerSprites( void );
};

extern CTerrorViewRender *g_pTerrorViewRender;

#endif //TERROR_VIEW_SCENE_H