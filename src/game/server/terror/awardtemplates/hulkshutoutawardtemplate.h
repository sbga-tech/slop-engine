// HulkShutOutAwardTemplate.h
// An award given for the whole team when killing a hulk without getting hit by it
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HULK_SHUT_OUT_AWARD_TEMPLATE_H_
#define _HULK_SHUT_OUT_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHulkShutOutAwardTemplate : public CAwardTemplate
{
public:
	CHulkShutOutAwardTemplate( int userid );
	virtual ~CHulkShutOutAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	bool m_hasHulkHurtAnyone;
	float m_hulkAbortTime;	// The time that we saw a hulk abort, so we know that a spawn at the same time shouldn't reset the award
};

#endif