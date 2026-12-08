// RedecoratorAwardTemplate.h
// An award given to a hulk PZ that breaks up some terrain
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _REDECORATOR_AWARD_TEMPLATE_H_
#define _REDECORATOR_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CRedecoratorAwardTemplate : public CAwardTemplate
{
public:
	CRedecoratorAwardTemplate( int userid );
	virtual ~CRedecoratorAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif