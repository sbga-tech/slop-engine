// PerfectTeamAwardTemplate.h
// An award given for nobody on the team getting a fault
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _PERFECT_TEAM_AWARD_TEMPLATE_H_
#define _PERFECT_TEAM_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CPerfectTeamAwardTemplate : public CAwardTemplate
{
public:
	CPerfectTeamAwardTemplate( int userid );
	virtual ~CPerfectTeamAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	bool m_gotFault;
};

#endif