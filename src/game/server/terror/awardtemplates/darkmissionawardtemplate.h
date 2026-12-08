// DarkMissionAwardTemplate.h
// An award given for winning the game without using your flashlight
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _DARK_MISSION_AWARD_TEMPLATE_H_
#define _DARK_MISSION_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CDarkMissionAwardTemplate : public CAwardTemplate
{
public:
	CDarkMissionAwardTemplate( int userid );
	virtual ~CDarkMissionAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	bool m_playedWholeMission;
	bool m_everDied;
};

#endif