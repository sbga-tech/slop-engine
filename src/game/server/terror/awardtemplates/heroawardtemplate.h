// HeroAwardTemplate.h
// An award given for being the only one standing, and then getting everyone to the checkpoint alive
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HERO_AWARD_TEMPLATE_H_
#define _HERO_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHeroAwardTemplate : public CAwardTemplate
{
public:
	CHeroAwardTemplate( int userid );
	virtual ~CHeroAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	bool m_isAwardPossible;
};

#endif