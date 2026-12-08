// WhiplashAwardTemplate.h
// An award given for breaking a tongue attached to yourself with gun or melee
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _WHIPLASH_AWARD_TEMPLATE_H_
#define _WHIPLASH_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CWhiplashAwardTemplate : public CAwardTemplate
{
public:
	CWhiplashAwardTemplate( int userid );
	virtual ~CWhiplashAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif