// VomitStopAwardTemplate.h
// An award given for using melee to interrupt a boomer vomit
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef VOMIT_STOP_AWARD_TEMPLATE_H
#define VOMIT_STOP_AWARD_TEMPLATE_H

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CVomitStopAwardTemplate : public CAwardTemplate
{
public:
	CVomitStopAwardTemplate( int userid );
	virtual ~CVomitStopAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif // VOMIT_STOP_AWARD_TEMPLATE_H