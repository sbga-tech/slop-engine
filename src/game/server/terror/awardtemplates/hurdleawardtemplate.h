// HurdleAwardTemplate.h
// An award given for shooting a witch who wakes up and gets someone
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HURDLE_AWARD_TEMPLATE_H_
#define _HURDLE_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHurdleAwardTemplate : public CAwardTemplate
{
public:
	CHurdleAwardTemplate( int userid );
	virtual ~CHurdleAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	CountdownTimer m_suppressTimer;
};

#endif