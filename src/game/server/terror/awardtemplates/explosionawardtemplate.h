// ExplosionAwardTemplate.h
// An award given for hitting a survivor when exploding
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _EXPLOSION_AWARD_TEMPLATE_H_
#define _EXPLOSION_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CExplosionAwardTemplate : public CAwardTemplate
{
public:
	CExplosionAwardTemplate( int userid );
	virtual ~CExplosionAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	float m_diedAsBoomerTime;
};

#endif