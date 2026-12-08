// ItSurvivorAwardTemplate.h
// An award given for being killing a bunch of zombies while it, and not getting hit
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _IT_SURVIVOR_AWARD_TEMPLATE_H_
#define _IT_SURVIVOR_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CItSurvivorAwardTemplate : public CAwardTemplate
{
public:
	CItSurvivorAwardTemplate( int userid );
	virtual ~CItSurvivorAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	bool m_isOwnerIt;
	int m_enemiesKilled;
	bool m_ownerHurtWhileIt;
};

#endif