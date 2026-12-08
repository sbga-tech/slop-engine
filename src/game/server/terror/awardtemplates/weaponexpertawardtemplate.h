// WeaponExpertAwardTemplate.h
// An award given for getting a ton of kills with one weapon
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _WEAPON_EXPERT_AWARD_TEMPLATE_H_
#define _WEAPON_EXPERT_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CWeaponExpertAwardTemplate : public CAwardTemplate
{
public:
	CWeaponExpertAwardTemplate( int userid );
	virtual ~CWeaponExpertAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	int m_pistolKills;
	int m_dualPistolKills;
	int m_smgKills;
	int m_pumpShotgunKills;
	int m_rifleKills;
	int m_huntingRifleKills;
	int m_autoShotgunKills;

	int m_totalKills;
};

#endif