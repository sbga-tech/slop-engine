// AbusiveBehaviorAwardTemplate.h
// An award given for pushing a friend, who then gets hurt
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _ABUSIVE_BEHAVIOR_AWARD_TEMPLATE_H_
#define _ABUSIVE_BEHAVIOR_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CAbusiveBehaviorAwardTemplate : public CAwardTemplate
{
public:
	CAbusiveBehaviorAwardTemplate( int userid );
	virtual ~CAbusiveBehaviorAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	IntervalTimer m_timeSinceShoving[MAX_PLAYERS];

};

#endif