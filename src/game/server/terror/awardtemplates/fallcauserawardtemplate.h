// FallCauserAwardTemplate.h
// An award given for tonguing or pushing a survivor and causing him to fall
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _FALL_CAUSER_AWARD_TEMPLATE_H_
#define _FALL_CAUSER_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CFallCauserAwardTemplate : public CAwardTemplate
{
public:
	CFallCauserAwardTemplate( int userid );
	virtual ~CFallCauserAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif