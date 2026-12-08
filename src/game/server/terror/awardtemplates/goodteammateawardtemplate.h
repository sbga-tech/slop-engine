// GoodTeammateAwardTemplate.h
// An award given for making it to a checkpoint without going down
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _GOOD_TEAMMATE_AWARD_TEMPLATE_H_
#define _GOOD_TEAMMATE_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CGoodTeammateAwardTemplate : public CAwardTemplate
{
public:
	CGoodTeammateAwardTemplate( int userid );
	virtual ~CGoodTeammateAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	bool m_gotFaultThisCheckpoint;
	bool m_gotFaultAnyCheckpoint;
	bool m_anybodyGotFaultAnyCheckpoint;
};

#endif