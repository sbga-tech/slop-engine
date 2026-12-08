//========= Copyright c 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:  interface encapsulating an array of physics2 actors
//
// $NoKeywords: $
//
//=============================================================================//


#ifndef PUBLIC_VPHYSICS2_ACTOR_ARRAY_H
#define PUBLIC_VPHYSICS2_ACTOR_ARRAY_H

#include "tier0/platform.h"

abstract_class IPhysics2Actor;

abstract_class IPhysics2ActorArray
{
public:
	virtual const IPhysics2Actor *GetPhysics2Actor( uint nActor ) const = 0;
	virtual uint GetPhysics2ActorCount() const = 0;
	virtual float GetBoundingRadius() const = 0;
	virtual int GetDebugIndex()const {return 0;}
};

#endif