// NoSurvivorsAwardTemplate.h
// An award given to all PZs for the survivors losing the game
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _NO_SURVIVORS_AWARD_TEMPLATE_H_
#define _NO_SURVIVORS_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CNoSurvivorsAwardTemplate : public CAwardTemplate
{
public:
	CNoSurvivorsAwardTemplate( int userid );
	virtual ~CNoSurvivorsAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif