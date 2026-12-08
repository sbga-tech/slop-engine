//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Entity to control the scavenge finale HUD display
//
//=============================================================================//

#include "cbase.h"
#include "terrorgamerules.h"

#ifdef CLIENT_DLL
#include "hudelement.h"
#include "hud/scavengeprogress.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
class CScavengeProgressDisplay : public CBaseEntity
{
public:
	DECLARE_CLASS( CScavengeProgressDisplay, CBaseEntity );
	DECLARE_DATADESC();
	DECLARE_NETWORKCLASS();

#ifdef GAME_DLL
	virtual void Spawn( void )
	{
		BaseClass::Spawn();

		if ( TerrorGameRules() )
		{
			TerrorGameRules()->SetScavengeItemsGoal( m_nTotalScavengeItems );
		}
		DispatchUpdateTransmitState();
	}

	virtual int UpdateTransmitState()
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}

	void InputTurnOn( inputdata_t &inputdata )
	{
		m_bActive = true;
	}

	void InputTurnOff( inputdata_t &inputdata )
	{
		m_bActive = false;
	}

	void InputSetTotalItems( inputdata_t &inputdata )
	{
		int nItems = inputdata.value.Int();
		if ( TerrorGameRules() && !CTerrorGameRules::IsScavengeMode() )
		{
			TerrorGameRules()->SetScavengeItemsGoal( nItems );
		}
	}
#else
	virtual void OnDataChanged( DataUpdateType_t updateType )
	{
		CHudScavengeProgress *pElement = GET_FULLSCREEN_HUDELEMENT( CHudScavengeProgress );
		if ( pElement )
		{
			pElement->ShowScavengeProgress( m_bActive );
		}
	}
#endif

private:

	int m_nTotalScavengeItems;
	CNetworkVar( bool, m_bActive );
};

#ifdef GAME_DLL
LINK_ENTITY_TO_CLASS( game_scavenge_progress_display, CScavengeProgressDisplay );
#endif

//-----------------------------------------------------------------------------
BEGIN_DATADESC( CScavengeProgressDisplay )
DEFINE_FIELD( m_bActive, FIELD_INTEGER ),
#ifdef GAME_DLL
DEFINE_KEYFIELD( m_nTotalScavengeItems, FIELD_INTEGER, "Max" ),
DEFINE_INPUTFUNC( FIELD_VOID, "TurnOn", InputTurnOn ),
DEFINE_INPUTFUNC( FIELD_VOID, "TurnOff", InputTurnOff ),
DEFINE_INPUTFUNC( FIELD_INTEGER, "SetTotalItems", InputSetTotalItems ),
#endif
END_DATADESC()

//-----------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_DT( CScavengeProgressDisplay, DT_ScavengeProgressDisplay )
#ifdef GAME_DLL
SendPropBool( SENDINFO( m_bActive ) ),
#else
RecvPropBool( RECVINFO( m_bActive ) ),
#endif
END_NETWORK_TABLE()

