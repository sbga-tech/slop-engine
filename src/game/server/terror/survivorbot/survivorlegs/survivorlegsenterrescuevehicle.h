// SurvivorLegsEnterRescueVehicle.h
// Get to the chopper!
// Author: Michael Booth, July 2008

#ifndef _SURVIVOR_LEGS_ENTER_RESCUE_VEHICLE_H_
#define _SURVIVOR_LEGS_ENTER_RESCUE_VEHICLE_H_

#include "survivorbot/survivorbot.h"
#include "nextbotpathfollow.h"


//----------------------------------------------------------------------------------------------
/**
 * Get to where the chopper will be
 */
class SurvivorLegsMeetRescueVehicleArrival : public SurvivorAction
{
public:
	virtual ~SurvivorLegsMeetRescueVehicleArrival() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const	{ return &m_path; }

	virtual const char *GetName( void ) const	{ return "SurvivorLegsMeetRescueVehicleArrival"; }

private:
	PathFollower m_path;
	TerrorNavArea *m_loadingArea;
};


//----------------------------------------------------------------------------------------------
/**
 * Get to the chopper!
 */
class SurvivorLegsEnterRescueVehicle : public SurvivorAction
{
public:
	virtual ~SurvivorLegsEnterRescueVehicle() { }

	virtual SurvivorActionResult OnStart( SurvivorBot *me, SurvivorAction *priorAction );
	virtual SurvivorActionResult Update( SurvivorBot *me, float interval );

	virtual SurvivorActionResult OnResume( SurvivorBot *me, SurvivorAction *interruptingAction );

	virtual SurvivorEventDesiredResult OnStuck( SurvivorBot *me );

	virtual const Path *QueryCurrentPath( const INextBot *me ) const	{ return &m_path; }

	virtual const char *GetName( void ) const	{ return "SurvivorLegsEnterRescueVehicle"; }

private:
	PathFollower m_path;
};

#endif // _SURVIVOR_LEGS_ENTER_RESCUE_VEHICLE_H_
