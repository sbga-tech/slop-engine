//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: Call a survivor over and give them an item
//
// $NoKeywords: $
//=====================================================================================//

#ifndef _SURVIVOR_GIVE_ITEM_H_
#define _SURVIVOR_GIVE_ITEM_H_

#include "survivorbot/survivorbot.h"

//----------------------------------------------------------------------------------------------
/**
* Shout at the players until they come over and look at us
*/
class SurvivorAttractForItemGive : public SurvivorAction
{
public:
	SurvivorAttractForItemGive();
	virtual ~SurvivorAttractForItemGive() {}

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual const char *GetName( void ) const	{ return "SurvivorAttractForItemGive"; }

private:
	CountdownTimer m_giveUpTimer;
	CountdownTimer m_shoutTimer;

	CTerrorPlayerHandle m_hPossibleRecipient;
};

//----------------------------------------------------------------------------------------------
/**
* We have a player we want to throw an item to, say something and throw an item
*/
class SurvivorGiveItem : public SurvivorAction
{
public:
	SurvivorGiveItem( CTerrorPlayer *pRecipient );
	virtual ~SurvivorGiveItem() {}

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	void ThrowItem( SurvivorBot *me );

	virtual const char *GetName( void ) const	{ return "SurvivorGiveItem"; }

	CSWeaponID SelectItemTypeToGive( void );

private:
	CTerrorPlayerHandle m_hRecipient;
	CHandle< CTerrorWeapon > m_hItem;

	CountdownTimer m_throwItemTimer;

	CSWeaponID m_weaponID;	// what type of item are we dispensing?

};

//----------------------------------------------------------------------------------------------
/**
* Move to the given object, look at it, and +use it.
* This is a basic behavior that other behaviors derive from.
*/
class SurvivorAttractAndGiveItem : public SurvivorAction
{
public:
	SurvivorAttractAndGiveItem();
	virtual ~SurvivorAttractAndGiveItem() { }

	virtual SurvivorAction *InitialContainedAction( SurvivorBot *me );

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual void OnEnd( SurvivorBot *me, SurvivorAction *nextAction );

	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual const char *GetName( void ) const	{ return "SurvivorAttractAndGiveItem"; }	
};

#endif // _SURVIVOR_GIVE_ITEM_H_
