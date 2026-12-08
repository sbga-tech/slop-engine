// BoomerComboAwardTemplate.h
// An award given for shooting a boomer that takes other enemies with it
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _BOOMER_COMBO_AWARD_TEMPLATE_H_
#define _BOOMER_COMBO_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CBoomerComboAwardTemplate : public CAwardTemplate
{
public:
	CBoomerComboAwardTemplate( int userid );
	virtual ~CBoomerComboAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	float m_boomerKillTimestamp; // When we saw the first boomer kill
	int m_boomerKillCount; // How many deaths have gone by on that timestamp from a boomer
	float m_boomerSuccessTimestamp; // Timestamp mark of a success, so we don't trigger twice from a really big boomer bombo.
};

#endif