// MVPAwardTemplate.h
// An award given to one player based on the votes of the others
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _MVP_AWARD_TEMPLATE_H_
#define _MVP_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CMVPAwardTemplate : public CAwardTemplate
{
public:
	CMVPAwardTemplate( int userid );
	virtual ~CMVPAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif