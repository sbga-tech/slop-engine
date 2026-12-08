// KickedAwardTemplate.h
// An award given for getting kicked from a server for a real bad reason.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _KICKED_AWARD_TEMPLATE_H_
#define _KICKED_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CKickedAwardTemplate : public CAwardTemplate
{
public:
	CKickedAwardTemplate( int userid );
	virtual ~CKickedAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif