// EarlyMourningAwardTemplate.h
// An award given for hanging around an incap'd friend who dies and there are no baddies around
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _EARLY_MOURNING_AWARD_TEMPLATE_H_
#define _EARLY_MOURNING_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CEarlyMourningAwardTemplate : public CAwardTemplate
{
public:
	CEarlyMourningAwardTemplate( int userid );
	virtual ~CEarlyMourningAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	float m_lastEnemyKilledTime;
};

#endif