// SniperAwardTemplate.h
// An award given for having a very high percentage of long distance kills
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _SNIPER_AWARD_TEMPLATE_H_
#define _SNIPER_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CSniperAwardTemplate : public CAwardTemplate
{
public:
	CSniperAwardTemplate( int userid );
	virtual ~CSniperAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	void CheckAndAwardSniper( void );

	int m_kills;
	int m_longDistanceKills;

	bool m_seenCheckpointWithoutAward;
	bool m_seenCheckpointWithoutExpertAward;
	bool m_playedWholeMission;
	bool m_everDied;
};

#endif