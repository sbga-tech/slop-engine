//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Base mounted weapon class with common interface 
//
// $NoKeywords: $
//=====================================================================================//

#ifndef MOUNTEDWEAPON_CLIENT_H
#define MOUNTEDWEAPON_CLIENT_H

#include "c_props.h"


class C_BaseMountedWeapon : public C_DynamicProp
{
public:
	friend class C_TerrorPlayer;
	DECLARE_CLASS( C_BaseMountedWeapon, C_DynamicProp );
	DECLARE_CLIENTCLASS();

	virtual void GetStandPosition( Vector *position ) const;


protected:
	CHandle< C_BasePlayer > m_owner;
	float m_maxYaw;
	float m_maxPitch;
	float m_minPitch;
	bool m_firing;
	bool m_overheated;
	float m_heat;
	QAngle m_initialAngles;

};

typedef C_BaseMountedWeapon CBaseMountedWeapon;


#endif // MOUNTEDWEAPON_CLIENT_H
