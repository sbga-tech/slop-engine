// ToughGuyAwardTemplate.h
// An award given for winning the game without using a health item
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _TOUGH_GUY_AWARD_TEMPLATE_H_
#define _TOUGH_GUY_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CToughGuyAwardTemplate : public CAwardTemplate
{
public:
	CToughGuyAwardTemplate( int userid );
	virtual ~CToughGuyAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	bool m_usedHealthItem;

	bool m_everDied;
	bool m_playedWholeMission;
};

#endif