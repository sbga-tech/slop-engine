// HelpingHandAwardTemplate.h
// An award given for helping someone off a ledge
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HELPING_HAND_AWARD_TEMPLATE_H_
#define _HELPING_HAND_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHelpingHandAwardTemplate : public CAwardTemplate
{
public:
	CHelpingHandAwardTemplate( int userid );
	virtual ~CHelpingHandAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif