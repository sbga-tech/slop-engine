// HeadhunterAwardTemplate.h
// An award given for having a very high percentage of headshot kills
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HEADHUNTER_AWARD_TEMPLATE_H_
#define _HEADHUNTER_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHeadhunterAwardTemplate : public CAwardTemplate
{
public:
	CHeadhunterAwardTemplate( int userid );
	virtual ~CHeadhunterAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	void CheckAndAwardHeadhunter( void );

	int m_kills;
	int m_headshotKills;

	bool m_seenCheckpointWithoutAward;
	bool m_seenCheckpointWithoutExpertAward;
	bool m_playedWholeMission;
	bool m_everDied;
};

#endif