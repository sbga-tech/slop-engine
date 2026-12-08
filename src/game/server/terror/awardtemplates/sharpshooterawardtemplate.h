// SharpshooterAwardTemplate.h
// An award given for having a very high accuracy for a checkpoint
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _SHARPSHOOTER_AWARD_TEMPLATE_H_
#define _SHARPSHOOTER_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CSharpshooterAwardTemplate : public CAwardTemplate
{
public:
	CSharpshooterAwardTemplate( int userid );
	virtual ~CSharpshooterAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	void CheckAndAwardSharpshooter( void );

	int m_shots;
	int m_hits;
	float m_timeOfLastHit;
	bool m_seenCheckpointWithoutAward;
	bool m_seenCheckpointWithoutExpertAward;
	bool m_playedWholeMission;
	bool m_everDied;
};

#endif