// SkeetShootAwardTemplate.h
// An award given for killing an airborne hunter that hasn't been hurt in a second or two
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _SKEET_SHOOT_AWARD_TEMPLATE_H_
#define _SKEET_SHOOT_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CSkeetShootAwardTemplate : public CAwardTemplate
{
public:
	CSkeetShootAwardTemplate( int userid );
	virtual ~CSkeetShootAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif