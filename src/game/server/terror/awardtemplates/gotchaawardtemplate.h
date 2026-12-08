// GotchaAwardTemplate.h
// An award given for hitting a survivor through a checkpoint window
// An award given for being that survivor
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _GOTCHA_AWARD_TEMPLATE_H_
#define _GOTCHA_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CGotchaAwardTemplate : public CAwardTemplate
{
public:
	CGotchaAwardTemplate( int userid );
	virtual ~CGotchaAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif