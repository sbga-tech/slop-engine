// WitchSlayerAwardTemplate.h
// An award given for pretty much single handedly killing a witch
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _WITCH_SLAYER_AWARD_TEMPLATE_H_
#define _WITCH_SLAYER_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CWitchSlayerAwardTemplate : public CAwardTemplate
{
public:
	CWitchSlayerAwardTemplate( int userid );
	virtual ~CWitchSlayerAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	int m_damageDoneToWitch; // A single int, since there can't be more than one witch.  A witch spawning will reset this.
	float m_timeFirstDamageDone; // Because killing in one shot is the special version of the award, but could happen in multiple pellet hits.

	bool m_witchAlive; // Since we know there can only be one witch, if we see a spawn without a kill, or the game ends with one alive, then we can't get WitchHunter
	bool m_witchHunterValid;
	bool m_gotSlayer; // So if the Hunter award is valid because no witches escaped, and we got Slayer on one, then we get Hunter on game win.  And feel badass.

	bool m_playedWholeMission;
	bool m_everDied;
};

#endif