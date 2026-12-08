// CheckpointCompleteAwardTemplate.h
// An award given each checkpoint for how well we did.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _CHECKPOINT_COMPLETE_AWARD_TEMPLATE_H_
#define _CHECKPOINT_COMPLETE_AWARD_TEMPLATE_H_

#ifdef _WIN32
#pragma once
#endif

#include "awardtemplate.h"

//-----------------------------------------------------------------------------------------------------------
class CCheckpointCompleteAwardTemplate : public CAwardTemplate
{
public:
	CCheckpointCompleteAwardTemplate( int userid );
	virtual ~CCheckpointCompleteAwardTemplate();
	virtual void OnCreate();

	// from CGameEventListener
	virtual void FireGameEvent( IGameEvent *event );

private:
	void CheckAndAwardCheckpointAwards( void );
		
	// This is just a more complicated version of Sharpshooter.  There are three ranks instead of two.
	// Not getting hurt by enemy, not getting incapped, and not getting killed.  Then there is also a team version.
	// And finally, there is a whole mission version for ourself if we win and play the whole game.

	bool m_selfDamagedByEnemy;
	bool m_selfIncapacitated;
	bool m_selfDied;

	bool m_teammateDamagedByEnemy;
	bool m_teammateIncapacitated;
	bool m_teammateDied;

	bool m_seenCheckpointWithoutGreatAward;
	bool m_seenCheckpointWithoutGoodAward;
	bool m_seenCheckpointWithoutAward;

	bool m_seenCheckpointWithoutTeamGreatAward;
	bool m_seenCheckpointWithoutTeamGoodAward;
	bool m_seenCheckpointWithoutTeamAward;

	bool m_playedWholeMission;
};

#endif