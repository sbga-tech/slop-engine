// GrenadierAwardTemplate.h
// An award given for killing a bunch of enemies in one big blast
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _GRENADIER_AWARD_TEMPLATE_H_
#define _GRENADIER_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CGrenadierAwardTemplate : public CAwardTemplate
{
public:
	CGrenadierAwardTemplate( int userid );
	virtual ~CGrenadierAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	int m_grenadeKillCount; // How many kills we've seen from our grenade-type weapon.  Reset when we throw another.
};

#endif