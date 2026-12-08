//--------------------------------------------------------------------------------------------------------
// TerrorViewScene.cpp
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "iviewrender.h"
#include "view_shared.h"
#include "clientterrorplayer.h"
#include "terrorviewscene.h"
#include <vgui/isurface.h>
#include <vgui_controls/controls.h>
#include "model_types.h"
#include "voice_status.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static CTerrorViewRender g_ViewRender;

CTerrorViewRender *g_pTerrorViewRender = &g_ViewRender;

IViewRender *GetViewRenderInstance()
{
	return &g_ViewRender;
}

//--------------------------------------------------------------------------------------------------------
CTerrorViewRender::CTerrorViewRender()
{
}


//--------------------------------------------------------------------------------------------------------
void CTerrorViewRender::RenderPlayerSprites( void )
{
	// No overhead voice icons
	GetClientVoiceMgr()->SetHeadLabelsDisabled( true );

	// Still call into here to allow icons to be forced on/off for testing
	GetClientVoiceMgr()->DrawHeadLabels();
}


//--------------------------------------------------------------------------------------------------------