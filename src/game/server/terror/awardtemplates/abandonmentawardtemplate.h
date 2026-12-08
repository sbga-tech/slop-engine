// AbandonmentAwardTemplate.h
// An award given for leaving an incap'd friend to die
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _ABANDONMENT_AWARD_TEMPLATE_H_
#define _ABANDONMENT_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

#define REGRET_LIST_COUNT 4

//-----------------------------------------------------------------------------------------------------------
class CAbandonmentAwardTemplate : public CAwardTemplate
{
public:
	CAbandonmentAwardTemplate( int userid );
	virtual ~CAbandonmentAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	struct RegretStruct
	{
		int m_regretUserID;
		float m_timeIncapacitated;
	};

	CUtlLinkedList<RegretStruct> m_incapsWeRegret;
};

#endif