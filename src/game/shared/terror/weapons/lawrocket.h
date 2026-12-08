// LawRocket.h
// Definition of the Law Rocket missile
// Author: Michael Booth, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _LAW_ROCKET_
#define _LAW_ROCKET_

#include "basecsgrenade_projectile.h"


//------------------------------------------------------------------------------------------
/**
 * The actual rocket launched by the LAW launcher
 */
class CLawRocket : public CBaseCSGrenadeProjectile
{
public:
	DECLARE_CLASS( CLawRocket, CBaseCSGrenadeProjectile );
	DECLARE_DATADESC();

public:
	virtual void Spawn();
	virtual void Precache();

	void RocketTouch( CBaseEntity *pOther );

	static CLawRocket *Create( const Vector &origin, const QAngle &angles, CTerrorPlayer *owner );
};

#endif // _LAW_ROCKET_
