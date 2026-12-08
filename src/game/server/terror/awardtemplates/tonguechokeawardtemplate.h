// TongueChokeAwardTemplate.h
// An award given for choking a survivor with your tongue
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _TONGUE_CHOKE_AWARD_TEMPLATE_H_
#define _TONGUE_CHOKE_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CTongueChokeAwardTemplate : public CAwardTemplate
{
public:
	CTongueChokeAwardTemplate( int userid );
	virtual ~CTongueChokeAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

protected:
	virtual void OnConditionsMet( AwardType type, CBaseEntity *subject = NULL );// Override since tiered, and needs to remove previous version

private:
	bool m_hasDoneChokeDamage;
	int m_chokeCount;			// how many unique chokes we have gotten this life
};

#endif