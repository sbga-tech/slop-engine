// HulkPunchAwardTemplate.h
// An award given for hitting a survivor as a hulk
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HULK_PUNCH_AWARD_TEMPLATE_H_
#define _HULK_PUNCH_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHulkPunchAwardTemplate : public CAwardTemplate
{
public:
	CHulkPunchAwardTemplate( int userid );
	virtual ~CHulkPunchAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	bool m_isPlayerIncapacitated[MAX_PLAYERS];	// Need to keep track of this ourselves, since there is no good way to get "was incap" in to damage and death events.
};

#endif