// MurderAwardTemplate.h
// An award given for killing a friend.  Dood.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _MURDER_AWARD_TEMPLATE_H_
#define _MURDER_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CMurderAwardTemplate : public CAwardTemplate
{
public:
	CMurderAwardTemplate( int userid );
	virtual ~CMurderAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	IntervalTimer m_timeSinceHurting[MAX_PLAYERS];
};

#endif