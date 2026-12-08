// SaviorAwardTemplate.h
// An award given for freeing someone from choke or pounce
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _SAVIOR_AWARD_TEMPLATE_H_
#define _SAVIOR_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CSaviorAwardTemplate : public CAwardTemplate
{
public:
	CSaviorAwardTemplate( int userid );
	virtual ~CSaviorAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif