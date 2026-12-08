// ParryAwardTemplate.h
// An award given for meleeing a hunter out of a lunge or pounce
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _PARRY_AWARD_TEMPLATE_H_
#define _PARRY_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CParryAwardTemplate : public CAwardTemplate
{
public:
	CParryAwardTemplate( int userid );
	virtual ~CParryAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	CountdownTimer m_awardSupressedTimer;
};

#endif