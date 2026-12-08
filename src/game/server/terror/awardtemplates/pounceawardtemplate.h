// PounceAwardTemplate.h
// An award given for hitting a survivor with a pounce
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _POUNCE_AWARD_TEMPLATE_H_
#define _POUNCE_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CPounceAwardTemplate : public CAwardTemplate
{
public:
	CPounceAwardTemplate( int userid );
	virtual ~CPounceAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif