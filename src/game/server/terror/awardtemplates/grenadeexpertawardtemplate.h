// GrenadeExpertAwardTemplate.h
// An award given for successfully and safely using many grenades of one type
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _GRENADE_EXPERT_AWARD_TEMPLATE_H_
#define _GRENADE_EXPERT_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CGrenadeExpertAwardTemplate : public CAwardTemplate
{
public:
	CGrenadeExpertAwardTemplate( int userid );
	virtual ~CGrenadeExpertAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	int m_pipeBombsThrown;				// Counts number of throws
	bool m_donePipeBombFriendlyFire;	// If we damage a friend, we lose
	bool m_sawPipeBombDamageThisThrow;	// Latch to track damage after throw.  New throw or end of game without this set, and we must have whiffed one
	bool m_sawMissedPipeBombThrow;		// To remember if a throw before the last one failed

	int m_molotovsThrown;				
	bool m_doneMolotovFriendlyFire;	
	bool m_sawMolotovDamageThisThrow;	
	bool m_sawMissedMolotovThrow;		

	bool m_everDied;
	bool m_playedWholeMission;
};

#endif