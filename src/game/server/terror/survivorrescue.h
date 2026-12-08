// SurvivorRescue.h
// Copyright 2005 Turtle Rock Studios, Inc.

#ifndef SURVIVOR_RESCUE_H
#define SURVIVOR_RESCUE_H

#include "gameeventlistener.h"
#include "flex_expresser.h"

class CTerrorPlayer;
class TerrorNavArea;

//---------------------------------------------------------------------------------------------------------------------------
class CSurvivorRescue : public CFlexExpresser, CGameEventListener
{
public:
	DECLARE_CLASS( CSurvivorRescue, CFlexExpresser );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CSurvivorRescue();
	virtual void Spawn( void );
	virtual void Precache( void );

	virtual int UpdateTransmitState( void );

	virtual void ModifyOrAppendCriteria( AI_CriteriaSet& set ) RESTRICT;
	void InputRescue( inputdata_t &inputdata );

	void CallForHelp( CTerrorPlayer *survivor );
	bool IsCallingForHelp( void );
	void YellThink( void );
	void RescueThink( void );
	void AreaScanThink( void );

	float GetFlowDistance( void ) const;

	virtual int DrawDebugTextOverlays( void );

	CTerrorPlayer *GetSurvivor( void ) const;

	// How many survivors have been rescued from this spot this round
	int GetRescueCount( void ) const
	{
		return m_rescueCount;
	}

	int ObjectCaps() 
	{ 
		return (BaseClass::ObjectCaps() & ~FCAP_IMPULSE_USE);
	}

	// Return true if a rescue door blocks view
	bool IsBehindClosedDoor( void );

	// Return true if a survivor is inside the closet already
	bool IsLiveSurvivorInside( void );

	// Closes any open doors in preparation for a pre-finale rescue.  Returns true if any doors are open.
	bool CloseDoors( void );

	virtual Vector EyePosition( void );

	virtual void FireGameEvent( IGameEvent *gameEvent );

	TerrorNavArea *GetRescueNavArea( void );

	float GetDistanceToNearestSurvivor( float maxPathLength );

private:
	void ValidateSurvivor( void );

	CNetworkHandle( CTerrorPlayer, m_survivor );
	CountdownTimer m_nextYell;
	float m_flowDistance;
	int m_rescueCount;
	Vector m_rescueEyePos;

	CUtlVector< EHANDLE > m_doors;
};

inline float CSurvivorRescue::GetFlowDistance( void ) const
{
	return m_flowDistance;
}

#endif // SURVIVOR_RESCUE_H
