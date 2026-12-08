// DoomsdayAwardTemplate.h
// An award given to a hulk PZ alive when the PZs win
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _DOOMSDAY_AWARD_TEMPLATE_H_
#define _DOOMSDAY_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CDoomsdayAwardTemplate : public CAwardTemplate
{
public:
	CDoomsdayAwardTemplate( int userid );
	virtual ~CDoomsdayAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif