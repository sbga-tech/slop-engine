//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef PERF_WIZARD_PANEL_H
#define PERF_WIZARD_PANEL_H
#ifdef _WIN32
#pragma once
#endif

class IPerfWizard
{
public:
	virtual void Start( void ) = 0;
	virtual void Update( void ) = 0;
	virtual void VGui_Shutdown( void ) = 0;
};

IPerfWizard *ThePerfWizard( void );

#endif // PERF_WIZARD_PANEL_H
