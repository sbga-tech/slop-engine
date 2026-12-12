// Translate entity callbacks on the simulation thread without retaining borrowed arguments.
#pragma once
#include "serverhooks.h"

namespace ServerHooks
{
using CEntityPoint = CPoint<int, CEntityEvent>;

template <typename F>
inline void EntityCall( const CEntityPoint &point, CEntityEvent event, F original )
{
	point.Invoke( [&]() { original(); return 0; }, event );
}

template <typename F>
inline void DamageCall( const CEntityPoint &point, CBaseEntity *pEntity, const CTakeDamageInfo &info, F original,
	int hitbox = 0, int hitgroup = 0 )
{
	if ( !point.m_Listener )
	{
		original( info );
		return;
	}
	Vector force = info.GetDamageForce(), pos = info.GetDamagePosition();
	CEntityEvent e{ pEntity, info.GetAttacker(), info.GetInflictor(), hitbox, hitgroup, info.GetDamage(),
		info.GetDamageType(), &point == &g_ServerGamePoints.m_Entities.m_TraceAttack ? info.GetAmmoType() : info.GetDamageCustom(),
		&force, &pos, info.GetWeapon() };
	point.Invoke( [&]() {
		CTakeDamageInfo copy = info;
		copy.SetDamage( e.m_Amount );
		copy.SetDamageType( e.m_DamageType );
		copy.SetAttacker( e.m_Other );
		copy.SetInflictor( e.m_Caller );
		copy.SetWeapon( e.m_Weapon );
		if ( &point == &g_ServerGamePoints.m_Entities.m_TraceAttack )
			copy.SetAmmoType( e.m_Custom );
		copy.SetDamageForce( force );
		copy.SetDamagePosition( pos );
		original( copy );
		return 0;
	}, e );
}
}
