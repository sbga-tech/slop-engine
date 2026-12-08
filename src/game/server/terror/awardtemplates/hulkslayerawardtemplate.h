// HulkSlayerAwardTemplate.h
// An award given for pretty much single handedly killing a hulk
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HULK_SLAYER_AWARD_TEMPLATE_H_
#define _HULK_SLAYER_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHulkSlayerAwardTemplate : public CAwardTemplate
{
public:
	CHulkSlayerAwardTemplate( int userid );
	virtual ~CHulkSlayerAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	int m_damageDoneToHulks[MAX_PLAYERS];// Since there can be multiple hulks, we track as all possible players
};

#endif