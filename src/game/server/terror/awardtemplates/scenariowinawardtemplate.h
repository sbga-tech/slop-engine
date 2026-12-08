// ScenarioWinAwardTemplate.h
// An award given for winning the game that tracks which one and how hard
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _SCENARIO_WIN_AWARD_TEMPLATE_H_
#define _SCENARIO_WIN_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CScenarioWinAwardTemplate : public CAwardTemplate
{
public:
	CScenarioWinAwardTemplate( int userid );
	virtual ~CScenarioWinAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif