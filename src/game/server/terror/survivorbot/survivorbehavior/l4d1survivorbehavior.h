//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: new survivor behavior for l4d1 survivors
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _L4D1_SURVIVOR_BEHAVIOR_H_
#define _L4D1_SURVIVOR_BEHAVIOR_H_

#include "survivorbot/survivorbot.h"


//----------------------------------------------------------------------------------------------
/**
* Bare bones survivor behavior for l4d1 NPC bots
*/
class L4D1SurvivorBehavior : public SurvivorAction
{
public:
	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	// events
	virtual SurvivorEventDesiredResult OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual SurvivorEventDesiredResult OnSight( SurvivorBot *me, CBaseEntity *subject );
	virtual SurvivorEventDesiredResult OnCommandApproach( SurvivorBot *me, const Vector &pos, float range );

	// queries
	virtual QueryResultType IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;			// return true if we should wait for 'blocker' that is across our path somewhere up ahead.
	virtual QueryResultType	ShouldHurry( const INextBot *me ) const;								// are we in a hurry?
	virtual Vector			SelectTargetPoint( const INextBot *me, const CBaseCombatCharacter *subject ) const;		// given a subject, return the world space position we should aim at
	virtual CBaseCombatCharacter *SelectMoreDangerousThreat( const INextBot *me, 
		const CBaseCombatCharacter *subject,
		CBaseCombatCharacter *threat1, 
		CBaseCombatCharacter *threat2 ) const;		// return the more dangerous of the two threats, or NULL if we have no opinion

	virtual const char *GetName( void ) const	{ return "L4D1SurvivorBehavior"; }

private:
	CountdownTimer m_timer;		// master behavior timer

	// attention system
	CBaseCombatCharacter *SelectCloserThreat( const CTerrorPlayer *subject, CBaseCombatCharacter *threat1, CBaseCombatCharacter *threat2 ) const;
};

#endif // _L4D1_SURVIVOR_BEHAVIOR_H_
