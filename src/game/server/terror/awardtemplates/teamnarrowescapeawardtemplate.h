// TeamNarrowEscapeAwardTemplate.h
// An award given for the whole team making a checkpoint alive and with no real health between them.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _TEAM_NARROW_ESCAPE_AWARD_TEMPLATE_H_
#define _TEAM_NARROW_ESCAPE_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CTeamNarrowEscapeAwardTemplate : public CAwardTemplate
{
public:
	CTeamNarrowEscapeAwardTemplate( int userid );
	virtual ~CTeamNarrowEscapeAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif