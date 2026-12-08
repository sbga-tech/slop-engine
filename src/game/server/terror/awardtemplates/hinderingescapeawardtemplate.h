// HinderingEscapeAwardTemplate.h
// An award given for someone getting hurt after yelling at you to move
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HINDERING_ESCAPE_AWARD_TEMPLATE_H_
#define _HINDERING_ESCAPE_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHinderingEscapeAwardTemplate : public CAwardTemplate
{
public:
	CHinderingEscapeAwardTemplate( int userid );
	virtual ~CHinderingEscapeAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	IntervalTimer m_timeSinceBlocking[MAX_PLAYERS];
};

#endif