// Left4DeadAwardTemplate.h
// An award given to all survivors for the survivors losing the game
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _LEFT_4_DEAD_AWARD_TEMPLATE_H_
#define _LEFT_4_DEAD_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CLeft4DeadAwardTemplate : public CAwardTemplate
{
public:
	CLeft4DeadAwardTemplate( int userid );
	virtual ~CLeft4DeadAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif