// HitAndRunAwardTemplate.h
// An award given for hitting and escaping to heal multiple times
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HIT_AND_RUN_AWARD_TEMPLATE_H_
#define _HIT_AND_RUN_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHitAndRunAwardTemplate : public CAwardTemplate
{
public:
	CHitAndRunAwardTemplate( int userid );
	virtual ~CHitAndRunAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

protected:
	virtual void OnConditionsMet( AwardType type, CBaseEntity *subject = NULL );// Override since tiered, and needs to remove previous version

private:
	enum EventWaitingType
	{
		WAITING_FOR_HIT,
		WAITING_FOR_HEAL
	};

	EventWaitingType m_eventWaitingOn;
	int m_fullCycleCount;
};

#endif