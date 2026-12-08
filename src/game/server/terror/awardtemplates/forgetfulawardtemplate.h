// ForgetfulAwardTemplate.h
// An award given for being low on health, having time to heal but not doing so, and then getting knocked out.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _FORGETFUL_AWARD_TEMPLATE_H_
#define _FORGETFUL_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CForgetfulAwardTemplate : public CAwardTemplate
{
public:
	CForgetfulAwardTemplate( int userid );
	virtual ~CForgetfulAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	void CheckAndResetTimer();			// Check time against cutoff, and then start the timer again.
	bool DoesOwnerHaveHealthItem();		

	IntervalTimer m_downTimeWithKit;	// Down time is measured since the last time we fired or were hurt and had a kit.
	bool m_hadTimeToHeal;
};

#endif