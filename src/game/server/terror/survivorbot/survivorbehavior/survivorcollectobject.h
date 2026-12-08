// SurvivorCollectObject.h
// Move to and pick up the given object
// Author: Michael Booth, January 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _SURVIVOR_COLLECT_ITEM_H_
#define _SURVIVOR_COLLECT_ITEM_H_

#include "survivorbot/survivorbehavior/survivoruseobject.h"


//-----------------------------------------------------------------------------------------------------------------
/**
 * Extend basic use behavior to monitor conditions for collecting an object
 */
class SurvivorCollectObject : public SurvivorUseObject
{
public:
	DECLARE_CLASS( SurvivorCollectObject, SurvivorUseObject );

	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	SurvivorCollectObject( CBaseEntity *object );
	virtual ~SurvivorCollectObject() { }

	virtual SurvivorEventDesiredResult OnMoveToFailure( SurvivorBot *me, const Path *path, MoveToFailureType reason );

	virtual const char *GetName( void ) const	{ return "SurvivorCollectObject"; }

	virtual bool ShouldGiveUp( SurvivorBot *me ) const;		// return true if circumstances have changed and we need to give up
};


//-----------------------------------------------------------------------------------------------------------------
/**
 * Extend basic use behavior to rescue a barricaded friend
 */
class SurvivorRescueBarricadedFriend : public SurvivorUseObject
{
public:
	DECLARE_CLASS( SurvivorRescueBarricadedFriend, SurvivorUseObject );

	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	SurvivorRescueBarricadedFriend( CBaseEntity *object );
	virtual ~SurvivorRescueBarricadedFriend() { }

	virtual const char *GetName( void ) const	{ return "SurvivorRescueBarricadedFriend"; }

	virtual float GetUseRange( SurvivorBot *me, CBaseEntity *object ) const;	// return max range where we can use the given object
	virtual bool ShouldGiveUp( SurvivorBot *me ) const;		// return true if circumstances have changed and we need to give up
};


//-----------------------------------------------------------------------------------------------------------------
/**
 * Extend basic use behavior to rescue a Smoker tongue victim
 */
class SurvivorDislodgeVictim : public SurvivorUseObject
{
public:
	DECLARE_CLASS( SurvivorDislodgeVictim, SurvivorUseObject );

	SurvivorDislodgeVictim( CBaseEntity *object, bool bIsBashAllowed );
	virtual ~SurvivorDislodgeVictim() { }

	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );

	virtual SurvivorEventDesiredResult OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual SurvivorEventDesiredResult OnInjured( SurvivorBot *me, const CTakeDamageInfo &info );

	virtual const char *GetName( void ) const	{ return "SurvivorDislodgeVictim"; }

	virtual bool ShouldGiveUp( SurvivorBot *me ) const;		// return true if circumstances have changed and we need to give up
	virtual void OnStartUse( SurvivorBot *me );				// (EXTEND) when we start using the object
	virtual const Vector &GetUsePoint( SurvivorBot *me, CBaseEntity *object ) const;

	virtual QueryResultType ShouldHurry( const INextBot *me ) const;	// are we in a hurry?
	virtual QueryResultType IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;	// should we wait for blocker in our path?
/*
	virtual CBaseCombatCharacter *SelectMoreDangerousThreat( const INextBot *me, 
															 CBaseCombatCharacter *threat1, 
															 CBaseCombatCharacter *threat2 ) const;		// return the more dangerous of the two threats, or NULL if we have no opinion
*/

private:
	bool m_isBashAllowed;
};


//-----------------------------------------------------------------------------------------------------------------
/**
 * Extend basic use behavior to ambush a nearby Boomer
 */
class SurvivorAmbushBoomer : public SurvivorUseObject
{
public:
	DECLARE_CLASS( SurvivorAmbushBoomer, SurvivorUseObject );

	SurvivorAmbushBoomer( CBaseEntity *object );
	virtual ~SurvivorAmbushBoomer() { }

	virtual const char *GetName( void ) const	{ return "SurvivorAmbushBoomer"; }

	virtual bool ShouldGiveUp( SurvivorBot *me ) const;		// return true if circumstances have changed and we need to give up
	virtual void OnStartUse( SurvivorBot *me );				// (EXTEND) when we start using the object

	virtual QueryResultType ShouldHurry( const INextBot *me ) const;		// are we in a hurry?
	virtual QueryResultType IsHindrance( const INextBot *me, CBaseEntity *blocker ) const;	// should we wait for blocker in our path?

private:
	bool m_didAmbush;
};


#endif // _SURVIVOR_COLLECT_ITEM_H_
