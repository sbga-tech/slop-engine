// VomitHitAwardTemplate.h
// An award given for vomitting on a survivor
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _VOMIT_HIT_AWARD_TEMPLATE_H_
#define _VOMIT_HIT_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CVomitHitAwardTemplate : public CAwardTemplate
{
public:
	CVomitHitAwardTemplate( int userid );
	virtual ~CVomitHitAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

protected:
	virtual void OnConditionsMet( AwardType type, CBaseEntity *subject = NULL );// Override since tiered, and needs to remove previous version

private:
	int m_hitCount; // It messages come in edge triggered, so just need to count them, and reset on boomer death
	CountdownTimer m_awardSupressedTimer; // We only count one success per few seconds since we want separate barfs to score.
};

#endif