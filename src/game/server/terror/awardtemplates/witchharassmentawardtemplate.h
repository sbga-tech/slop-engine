// WitchHarassmentAwardTemplate.h
// An award given for shooting a witch who wakes up and gets someone
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _WITCH_HARASSMENT_AWARD_TEMPLATE_H_
#define _WITCH_HARASSMENT_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CWitchHarassmentAwardTemplate : public CAwardTemplate
{
public:
	CWitchHarassmentAwardTemplate( int userid );
	virtual ~CWitchHarassmentAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif