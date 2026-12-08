// SecurityFailureAwardTemplate.h
// An award given for letting a zombie in to the checkpoint who then gets a hit
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _SECURITY_FAILURE_AWARD_TEMPLATE_H_
#define _SECURITY_FAILURE_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CSecurityFailureAwardTemplate : public CAwardTemplate
{
public:
	CSecurityFailureAwardTemplate( int userid );
	virtual ~CSecurityFailureAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	bool m_doorIsMine;								// Either I opened it, or I was last one through
};

#endif