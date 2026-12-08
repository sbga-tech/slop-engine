// SurvivorKillAwardTemplate.h
// An award given for actually killing a survivor
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _SURVIVOR_KILL_AWARD_TEMPLATE_H_
#define _SURVIVOR_KILL_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CSurvivorKillAwardTemplate : public CAwardTemplate
{
public:
	CSurvivorKillAwardTemplate( int userid );
	virtual ~CSurvivorKillAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif