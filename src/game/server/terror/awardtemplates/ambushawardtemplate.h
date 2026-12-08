// AmbushAwardTemplate.h
// An award given for killing a zombie with a rear-melee
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _AMBUSH_AWARD_TEMPLATE_H_
#define _AMBUSH_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CAmbushAwardTemplate : public CAwardTemplate
{
public:
	CAmbushAwardTemplate( int userid );
	virtual ~CAmbushAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	void CheckAndAwardMugger( void );
	int m_checkpointCount;
	bool m_seenCheckpointWithoutMugger;
	bool m_playedWholeMission;
	bool m_everDied;
};

#endif