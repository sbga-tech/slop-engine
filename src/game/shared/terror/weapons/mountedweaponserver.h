//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Base mounted weapon class with common interface 
//
// $NoKeywords: $
//=====================================================================================//

#ifndef MOUNTEDWEAPON_SERVER_H
#define MOUNTEDWEAPON_SERVER_H

#include "props.h"


class CBaseMountedWeapon : public CDynamicProp
{
public:
	DECLARE_CLASS( CBaseMountedWeapon, CDynamicProp );
	DECLARE_SERVERCLASS();

	virtual void GetStandPosition( Vector *position ) const;

protected:

	CNetworkHandle( CBasePlayer, m_owner );
	CNetworkVar( float, m_maxYaw );
	CNetworkVar( float, m_maxPitch );
	CNetworkVar( float, m_minPitch );
	CNetworkVar( bool, m_firing );
	CNetworkVar( bool, m_overheated );
	CNetworkVar( float, m_heat );
	CNetworkQAngle( m_initialAngles );
};


#endif // MOUNTEDWEAPON_SERVER_H
