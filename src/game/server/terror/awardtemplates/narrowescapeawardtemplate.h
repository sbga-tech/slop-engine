// NarrowEscapeAwardTemplate.h
// An award given for making a transition on your third strike (black and white mode)
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _NARROW_ESCAPE_AWARD_TEMPLATE_H_
#define _NARROW_ESCAPE_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CNarrowEscapeAwardTemplate : public CAwardTemplate
{
public:
	CNarrowEscapeAwardTemplate( int userid );
	virtual ~CNarrowEscapeAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif