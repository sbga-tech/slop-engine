// HulkPhysicsAwardTemplate.h
// An award given for hitting a survivor with a thrown physics object as a hulk
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _HULK_PHYSICS_AWARD_TEMPLATE_H_
#define _HULK_PHYSICS_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CHulkPhysicsAwardTemplate : public CAwardTemplate
{
public:
	CHulkPhysicsAwardTemplate( int userid );
	virtual ~CHulkPhysicsAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
};

#endif