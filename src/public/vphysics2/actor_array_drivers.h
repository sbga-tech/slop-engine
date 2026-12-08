//========= Copyright c 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:  interface encapsulating an array of physics2 actors
//
// $NoKeywords: $
//
//=============================================================================//


#ifndef PUBLIC_VPHYSICS2_ACTOR_ARRAY_DRIVERS_H
#define PUBLIC_VPHYSICS2_ACTOR_ARRAY_DRIVERS_H

#include "actor_array.h"
#include "actor_interface.h"

class CPhysics2ActorArraySingleActor: public IPhysics2ActorArray
{
public:
	IPhysics2Actor *m_pActor;
public:
	CPhysics2ActorArraySingleActor( IPhysics2Actor *pActor ):m_pActor( pActor ){}
	virtual const IPhysics2Actor *GetPhysics2Actor( uint nActor ) const { return nActor == 0 ? m_pActor : NULL; }
	virtual uint GetPhysics2ActorCount() const { return m_pActor ? 1 : 0; }
	virtual float GetBoundingRadius() const {return m_pActor->GetBoundingRadius();}
};


#endif