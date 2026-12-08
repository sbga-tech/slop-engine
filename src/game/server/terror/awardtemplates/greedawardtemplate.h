// GreedAwardTemplate.h
// An award given for taking or using an item that someone else needs more
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _GREED_AWARD_TEMPLATE_H_
#define _GREED_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CGreedAwardTemplate : public CAwardTemplate
{
public:
	CGreedAwardTemplate( int userid );
	virtual ~CGreedAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	enum HealthLevel	// We aren't going to go by exact health so you don't have to count hud pixels.  The only thing to look at is how they walk.
	{
		MAJOR_LIMP,
		LIMP,
		HEALTHY,

		LEVEL_COUNT
	};

	HealthLevel GetHealthLevelForPlayer( CTerrorPlayer *player );

	bool m_isGreedyHeal;
};

#endif