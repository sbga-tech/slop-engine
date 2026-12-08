//--------------------------------------------------------------------------------------------------------
// PropHealthCabinet.h
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef PROP_HEALTH_CABINET_H
#define PROP_HEALTH_CABINET_H

#ifdef CLIENT_DLL
#include "c_props.h"
#else // !CLIENT_DLL
#include "props.h"
#include "itemweaponspawn.h"
#include "physobj.h"
#include "gameeventlistener.h"
#endif // !CLIENT_DLL

#ifdef CLIENT_DLL

#define CPropHealthCabinet C_PropHealthCabinet

//----------------------------------------------------------------------------------------------------
class C_PropHealthCabinet : public C_DynamicProp
{
	bool m_isUsed;

public:
	DECLARE_CLASS( C_PropHealthCabinet, C_DynamicProp );
	DECLARE_CLIENTCLASS();

	virtual bool InSameTeam( C_BaseEntity *other ) { return true; }

	virtual UsePriorityType GetUsePriority( CBaseEntity *pActivator );
	virtual int	ObjectCaps( void )
	{
		if ( m_isUsed )
			return BaseClass::ObjectCaps();

		return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE | FCAP_USE_IN_RADIUS;
	}
};

#else // !CLIENT_DLL

//--------------------------------------------------------------------------------------------------------
class CPropHealthCabinet : public CDynamicProp, public CGameEventListener
{
public:
	DECLARE_CLASS( CPropHealthCabinet, CDynamicProp );
	DECLARE_SERVERCLASS();

	CPropHealthCabinet();

	virtual void Precache( void );
	virtual void Spawn( void );
	virtual void FireGameEvent( IGameEvent *gameEvent );

	virtual UsePriorityType GetUsePriority( CBaseEntity *pActivator );
	virtual int	ObjectCaps( void )
	{
		if ( m_isUsed )
			return BaseClass::ObjectCaps();
		
		return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE | FCAP_USE_IN_RADIUS;
	}

	virtual void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	void SpawnItems( void );

	DECLARE_DATADESC();

private:
	CNetworkVar( bool, m_isUsed );
	int m_pillCount;
	bool m_hasCreatedContents;
};

#endif // !CLIENT_DLL

#endif // PROP_HEALTH_CABINET_H

//--------------------------------------------------------------------------------------------------------
