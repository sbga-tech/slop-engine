// MostHitsAwardTemplate.h
// An award given to the zombie that inflicted (directly or through assists) the most damage to survivors.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _MOST_HITS_AWARD_TEMPLATE_H_
#define _MOST_HITS_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CMostHitsAwardTemplate : public CAwardTemplate
{
public:
	CMostHitsAwardTemplate( int userid );
	virtual ~CMostHitsAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif