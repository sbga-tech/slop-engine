// HulkRockAwardTemplate.h
// An award given for hitting a survivor with a hulk-thrown rock
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HULK_ROCK_AWARD_TEMPLATE_H_
#define _HULK_ROCK_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHulkRockAwardTemplate : public CAwardTemplate
{
public:
	CHulkRockAwardTemplate( int userid );
	virtual ~CHulkRockAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif