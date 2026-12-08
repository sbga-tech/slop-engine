// KnockdownAwardTemplate.h
// An award given for incapacitating a friend
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _KNOCKDOWN_AWARD_TEMPLATE_H_
#define _KNOCKDOWN_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CKnockdownAwardTemplate : public CAwardTemplate
{
public:
	CKnockdownAwardTemplate( int userid );
	virtual ~CKnockdownAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	IntervalTimer m_timeSinceHurting[MAX_PLAYERS];
};

#endif