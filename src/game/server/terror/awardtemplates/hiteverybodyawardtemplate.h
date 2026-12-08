// HitEverybodyAwardTemplate.cpp
// An award given for hitting every living survivor once in the same life
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HIT_EVERYBODY_AWARD_TEMPLATE_H_
#define _HIT_EVERYBODY_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHitEverybodyAwardTemplate : public CAwardTemplate
{
public:
	CHitEverybodyAwardTemplate( int userid );
	virtual ~CHitEverybodyAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	bool m_playersHit[ MAX_PLAYERS ];	// Mask of who we have hit this life
	int m_hitCount;						// Quick count of number hit
};

#endif