// ClawHitAwardTemplate.h
// An award given for hitting a survivor with a regular claw
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _CLAW_HIT_AWARD_TEMPLATE_H_
#define _CLAW_HIT_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CClawHitAwardTemplate : public CAwardTemplate
{
public:
	CClawHitAwardTemplate( int userid );
	virtual ~CClawHitAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif