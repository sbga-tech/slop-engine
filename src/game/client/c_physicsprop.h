//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#ifndef C_PHYSICSPROP_H
#define C_PHYSICSPROP_H
#ifdef _WIN32
#pragma once
#endif

#include "c_breakableprop.h"

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class C_PhysicsProp : public C_BreakableProp
{
	typedef C_BreakableProp BaseClass;
public:
	DECLARE_CLIENTCLASS();

	// Inherited from IClientUnknown
public:
	virtual IClientModelRenderable*	GetClientModelRenderable();

	// Inherited from IClientModelRenderable
public:
	virtual bool GetRenderData( void *pData, ModelDataCategory_t nCategory );

	// Other public methods
public:
	C_PhysicsProp();
	virtual ~C_PhysicsProp();

	virtual void OnDataChanged( DataUpdateType_t type );
	virtual bool OnInternalDrawModel( ClientModelRenderInfo_t *pInfo );

	virtual bool IsPotentiallyUsable( void ) { return m_isCarryable; }

	virtual int ObjectCaps( void );
	virtual UsePriorityType GetUsePriority( C_BaseEntity *pActivator )
	{
		if ( m_isCarryable )
			return USE_PRIORITY_NORMAL;

		return USE_PRIORITY_LOW;
	}
	virtual bool IsAbleToGlow( void );
	// True when the shadow-map caster cache may reuse this prop's depth: its draw does not change with the lighting state.
	bool CanReuseRigidShadowDepth() const;

protected:
	// Networked vars.
	bool m_bAwake;
	bool m_bAwakeLastTime;
	bool m_hasTankGlow;
	bool m_isCarryable;
	bool m_bCanUseStaticLighting;
	int	m_spawnflags;
};

#endif // C_PHYSICSPROP_H 
