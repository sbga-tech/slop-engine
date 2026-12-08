//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//



// Client-side CBasePlayer

#ifndef C_PHYSBOX_H
#define C_PHYSBOX_H
#pragma once


#include "c_baseentity.h"

class C_Breakable : public C_BaseEntity
{
public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( C_Breakable, C_BaseEntity );

	virtual unsigned int PhysicsSolidMaskForEntity( void ) const
	{
		return BaseClass::PhysicsSolidMaskForEntity() | CONTENTS_IGNORE_GHOSTS;
	}

	void OnDataChanged( DataUpdateType_t type )
	{
		BaseClass::OnDataChanged( type );

		bool bCreate = (type == DATA_UPDATE_CREATED) ? true : false;
		VPhysicsShadowDataChanged(bCreate, this);
	}
};

class C_PhysBox : public C_Breakable
{
public:
	DECLARE_CLASS( C_PhysBox, C_Breakable );
	DECLARE_CLIENTCLASS();

					C_PhysBox();
	virtual			~C_PhysBox();
	virtual ShadowType_t ShadowCastType();
	
public:
	float			m_mass;	// TEST..
};


#endif



