// AwardTemplate.h
// The baseclass for the factories for making Awards for players
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _AWARD_TEMPLATE_H_
#define _AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "award.h"
#include "gameeventlistener.h"
class CTerrorPlayer;

//-----------------------------------------------------------------------------------------------------------
class CAwardTemplate : public CGameEventListener
{
public:
	CAwardTemplate( int userid );
	virtual void OnCreate() = 0;
	int GetOwnerUserID( void ) const { return m_userid; }

protected:
	CTerrorPlayer *GetOwner( void ) const;
	virtual void OnConditionsMet( AwardType type, CBaseEntity *subject = NULL ); // Called from the instanced classes, we now want to make the Award.

private:
	int m_userid; // The userid of the player we create for

};

#endif