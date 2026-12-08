// FriendlyFireAwardTemplate.h
// An award given for shooting a friend.  Can also be reversed to punish the victim if we decide it was their fault.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _FRIENDLY_FIRE_AWARD_TEMPLATE_H_
#define _FRIENDLY_FIRE_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

#define INCIDENT_LIST_COUNT 4

//-----------------------------------------------------------------------------------------------------------
class CFriendlyFireIncident
{
public:
	CFriendlyFireIncident()
	{
		m_damageAmount = 0;
		m_timestamp = -1.0f;
	}

	int m_damageAmount;
	float m_timestamp;
};

//-----------------------------------------------------------------------------------------------------------
class CFriendlyFireAwardTemplate : public CAwardTemplate
{
public:
	CFriendlyFireAwardTemplate( int userid );
	virtual ~CFriendlyFireAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	typedef CUtlLinkedList<CFriendlyFireIncident> IncidentList;

	void AddIncidentToList( IncidentList *targetList, int damage );
	void PruneOldIncidents( IncidentList *targetList );
	void SumIncidentTotals( IncidentList *targetList, int *shots, int *damage );

	void Reset( void );

	unsigned int m_lastBulletGroup;
	IncidentList m_incidentLists[INCIDENT_LIST_COUNT];
	IntervalTimer m_recklessAssignedTimer;
	IntervalTimer m_friendlyFireAssignedTimer;
};

#endif