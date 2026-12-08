// SurvivorLegsBattleStations.h
// Stay near each other and assume defensive positions
// Author: Michael Booth, July 2008

#ifndef _SURVIVOR_LEGS_BATTLE_STATIONS_H_
#define _SURVIVOR_LEGS_BATTLE_STATIONS_H_

#include "survivorbot/survivorbot.h"
#include "nextbotchasepath.h"

//----------------------------------------------------------------------------------------------
/**
 * Stay near each other and assume defensive positions
 */
class SurvivorLegsBattleStations : public SurvivorAction
{
public:
	virtual ~SurvivorLegsBattleStations() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const	{ return &m_path; }

	virtual const char *GetName( void ) const	{ return "SurvivorLegsBattleStations"; }

private:
	PathFollower m_path;
	TerrorNavArea *m_battlestationArea;
	CountdownTimer m_retryTimer;
	CountdownTimer m_repathTimer;
	CountdownTimer m_findBattlestationTimer;

	TerrorNavArea *FindBattleStation( SurvivorBot *me, TerrorNavArea *currentBattlestation );
	bool IsOccupied( SurvivorBot *me, TerrorNavArea *area );
};

#endif // _SURVIVOR_LEGS_BATTLE_STATIONS_H_
