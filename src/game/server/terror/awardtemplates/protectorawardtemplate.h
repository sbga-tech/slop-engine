// ProtectorAwardTemplate.h
// An award given for killing an enemy threatening a friend that couldn't do it themself right then
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _PROTECTOR_AWARD_TEMPLATE_H_
#define _PROTECTOR_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CProtectorAwardTemplate : public CAwardTemplate
{
public:
	CProtectorAwardTemplate( int userid );
	virtual ~CProtectorAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	CountdownTimer m_awardSupressedTimer;
};

#endif