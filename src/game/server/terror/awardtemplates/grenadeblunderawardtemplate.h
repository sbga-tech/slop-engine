// GrenadeBlunderAwardTemplate.h
// An award given for hurting friends with a grenade
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _GRENADE_BLUNDER_AWARD_TEMPLATE_H_
#define _GRENADE_BLUNDER_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CGrenadeBlunderAwardTemplate : public CAwardTemplate
{
public:
	CGrenadeBlunderAwardTemplate( int userid );
	virtual ~CGrenadeBlunderAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif