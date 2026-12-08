//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Includes all the headers/declarations necessary to access the
//			engine interface
//
// $NoKeywords: $
//=============================================================================//

#ifndef ENGINEINTERFACE_H
#define ENGINEINTERFACE_H

#ifdef _WIN32
#pragma once
#endif

// these stupid set of includes are required to use the cdll_int interface
#include "mathlib/vector.h"
//#include "wrect.h"
#define IN_BUTTONS_H

// engine interface
#include "cdll_int.h"
#include "eiface.h"
#include "icvar.h"
#include "tier2/tier2.h"
#include "matchmaking/imatchframework.h"

#include "matchmaking/left4dead/imatchext_l4d.h"

// engine interface singleton accessors
extern IVEngineClient *engine;
extern class IEngineVGui *enginevguifuncs;
extern class IGameUIFuncs *gameuifuncs;
extern class IEngineSound *enginesound;
extern class IXboxSystem  *xboxsystem;
#ifdef _X360
extern class IXOnline  *xonline;
#endif
extern class IAchievementMgr *achievementmgr; 
extern class CSteamAPIContext *steamapicontext;

extern class IMatchExtL4D *g_pIMatchExtL4D;

#endif // ENGINEINTERFACE_H
