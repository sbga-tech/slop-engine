//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $Workfile:     $
// $Date:         $
//
//-----------------------------------------------------------------------------
// $Log: $
//
// $NoKeywords: $
//=============================================================================//
#if !defined( IFPSPANEL_H )
#define IFPSPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/vgui.h>

namespace vgui
{
	class Panel;
}

abstract_class IFPSPanel
{
public:
	virtual void		Create( vgui::VPANEL parent ) = 0;
	virtual void		Destroy( void ) = 0;
};

abstract_class IShowBlockingPanel
{
public:
	virtual void		Create( vgui::VPANEL parent ) = 0;
	virtual void		Destroy( void ) = 0;
};


extern IFPSPanel *fps;
extern IShowBlockingPanel *iopanel;

// cl_showperf's own panel; the retail cl_showfps panel and cvar are untouched.
void ShowPerfPanel_Create( vgui::VPANEL parent );
void ShowPerfPanel_Destroy();
void ShowPerfPanel_OnFrameStage( int nStage );

#endif // IFPSPANEL_H