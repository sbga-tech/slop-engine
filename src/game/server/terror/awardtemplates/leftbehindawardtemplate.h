// LeftBehindAwardTemplate.h
// An award given for running so far past an active rescue spot that it gives up
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _LEFT_BEHIND_AWARD_TEMPLATE_H_
#define _LEFT_BEHIND_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CLeftBehindAwardTemplate : public CAwardTemplate
{
public:
	CLeftBehindAwardTemplate( int userid );
	virtual ~CLeftBehindAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif