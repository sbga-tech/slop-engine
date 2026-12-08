// SharingAwardTemplate.h
// An award given for giving items to a teammate
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _SHARING_AWARD_TEMPLATE_H_
#define _SHARING_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CSharingAwardTemplate : public CAwardTemplate
{
public:
	CSharingAwardTemplate( int userid );
	virtual ~CSharingAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif