// BoomerBlunderAwardTemplate.h
// An award given for Shooting a boomer that hurts someone
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _BOOMER_BLUNDER_AWARD_TEMPLATE_H_
#define _BOOMER_BLUNDER_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CBoomerBlunderAwardTemplate : public CAwardTemplate
{
public:
	CBoomerBlunderAwardTemplate( int userid );
	virtual ~CBoomerBlunderAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif