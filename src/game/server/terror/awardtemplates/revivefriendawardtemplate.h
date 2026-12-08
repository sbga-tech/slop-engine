// ReviveFriendAwardTemplate.h
// An award given for reviving an incapacitated player
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _REVIVE_FRIEND_AWARD_TEMPLATE_H_
#define _REVIVE_FRIEND_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CReviveFriendAwardTemplate : public CAwardTemplate
{
public:
	CReviveFriendAwardTemplate( int userid );
	virtual ~CReviveFriendAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif