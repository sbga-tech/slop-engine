//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: battle stations legs for l4d1 survivors
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _L4D1_SURVIVOR_LEGS_BATTLE_STATIONS_H_
#define _L4D1_SURVIVOR_LEGS_BATTLE_STATIONS_H_

#include "survivorbot/survivorbot.h"
#include "nextbotchasepath.h"

//----------------------------------------------------------------------------------------------
/**
* Stay near each other and assume defensive positions
*/
class L4D1SurvivorLegsBattleStations : public SurvivorAction
{
public:
	virtual ~L4D1SurvivorLegsBattleStations() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const	{ return &m_path; }

	virtual const char *GetName( void ) const	{ return "L4D1SurvivorLegsBattleStations"; }

private:
	PathFollower m_path;
	TerrorNavArea *m_battlestationArea;
	CountdownTimer m_retryTimer;
	CountdownTimer m_repathTimer;
	CountdownTimer m_findBattlestationTimer;

	TerrorNavArea *FindBattleStation( SurvivorBot *me, TerrorNavArea *currentBattlestation );
	bool IsOccupied( SurvivorBot *me, TerrorNavArea *area );
};

#endif // _L4D1_SURVIVOR_LEGS_BATTLE_STATIONS_H_
