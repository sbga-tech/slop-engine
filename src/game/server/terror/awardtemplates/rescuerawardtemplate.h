// RescuerAwardTemplate.h
// An award given for rescuing someone from a closet
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _RESCUER_AWARD_TEMPLATE_H_
#define _RESCUER_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CRescuerAwardTemplate : public CAwardTemplate
{
public:
	CRescuerAwardTemplate( int userid );
	virtual ~CRescuerAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif