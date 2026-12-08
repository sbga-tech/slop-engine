//--------------------------------------------------------------------------------------------------------
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "c_baseentity.h"

#include "terrorshared.h"
#include "terrorammodef.h"
#include "weapons/terrorweapon.h"
#include "weapon_csbase.h"

#include "debugoverlay_shared.h"
#include "ieffects.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



//--------------------------------------------------------------------------------------------------------
class C_EnvWeaponFire: public C_BaseEntity
{
public:
	DECLARE_CLASS( C_EnvWeaponFire, C_BaseEntity );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_EnvWeaponFire( void );

	virtual void	ClientThink( void );
	virtual void	OnDataChanged( DataUpdateType_t updateType );


private: 

	void InitWeapon();
	void ProcessShot();

	// we're not supporting all weapon types, just these
	const static int ENV_WEAPONFIRE_ASSAULT_RIFLE	= 1;
	const static int ENV_WEAPONFIRE_HUNTING_RIFLE	= 2;
	const static int ENV_WEAPONFIRE_AUTO_SHOTGUN	= 3;

	int m_iWeaponType;				// ENV_WEAPONFIRE_FOO above
	int m_iShotsTaken;				
	Vector m_vecShotDest;


	int m_iLastShotsTaken;
	CSWeaponID m_eWeaponID;
	int m_iAmmoIndex;
};


//--------------------------------------------------------------------------------------------------------

IMPLEMENT_CLIENTCLASS_DT( C_EnvWeaponFire, DT_EnvWeaponFire, CEnvWeaponFire )
	RecvPropInt(		RECVINFO( m_iWeaponType ) ),
	RecvPropInt(		RECVINFO( m_iShotsTaken ) ),
	RecvPropVector(		RECVINFO( m_vecShotDest ) ),
END_RECV_TABLE()



BEGIN_PREDICTION_DATA( C_EnvWeaponFire )

// Networked
DEFINE_PRED_FIELD( m_iShotsTaken, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
DEFINE_PRED_FIELD( m_vecShotDest, FIELD_VECTOR, FTYPEDESC_INSENDTABLE ),

END_PREDICTION_DATA()


C_EnvWeaponFire::C_EnvWeaponFire( void )
{
	m_iWeaponType = ENV_WEAPONFIRE_ASSAULT_RIFLE;
	m_iShotsTaken = 0;
	m_iLastShotsTaken = 0;

	m_eWeaponID = WEAPON_RIFLE;
	m_iAmmoIndex = GetAmmoDef()->Index( AMMO_TYPE_ASSAULTRIFLE );
}

void C_EnvWeaponFire::ClientThink( void )
{
	if ( m_iShotsTaken > 0 && m_iShotsTaken != m_iLastShotsTaken)
	{
		ProcessShot();
	}

	m_iLastShotsTaken = m_iShotsTaken;

	BaseClass::ClientThink();
}

void C_EnvWeaponFire::OnDataChanged( DataUpdateType_t updateType )
{
	if ( updateType == DATA_UPDATE_CREATED )
	{
		InitWeapon();
	}

	SetNextClientThink( gpGlobals->curtime );

	BaseClass::OnDataChanged( updateType );
}


void C_EnvWeaponFire::InitWeapon()
{
	if ( m_iWeaponType == ENV_WEAPONFIRE_ASSAULT_RIFLE )
	{
		m_eWeaponID = WEAPON_RIFLE;
		m_iAmmoIndex = GetAmmoDef()->Index( AMMO_TYPE_ASSAULTRIFLE );
	}
	else if ( m_iWeaponType == ENV_WEAPONFIRE_HUNTING_RIFLE )
	{
		m_eWeaponID = WEAPON_HUNTING_RIFLE;
		m_iAmmoIndex = GetAmmoDef()->Index( AMMO_TYPE_HUNTINGRIFLE );
	}
	else if ( m_iWeaponType == ENV_WEAPONFIRE_AUTO_SHOTGUN )
	{
		m_eWeaponID = WEAPON_AUTOSHOTGUN;
		m_iAmmoIndex = GetAmmoDef()->Index( AMMO_TYPE_AUTOSHOTGUN );
	}
	else
	{
		Warning( "client env_weaponfire has unknown weapon type %d\n", m_iWeaponType );
		m_iWeaponType = ENV_WEAPONFIRE_ASSAULT_RIFLE;
		m_eWeaponID = WEAPON_RIFLE;
		m_iAmmoIndex = GetAmmoDef()->Index( AMMO_TYPE_ASSAULTRIFLE );
	}
}

void C_EnvWeaponFire::ProcessShot()
{
	const CTerrorWeaponInfo *pInfo = CTerrorWeaponInfo::GetWeaponInfo( m_eWeaponID );
	const char *szShootSound = pInfo->aShootSounds[SINGLE];
	const float flRange = pInfo->m_flRange;
	const QAngle pelletScatter = pInfo->GetPelletScatter();


	const Vector vecPos = GetAbsOrigin();
	const Vector vecDiff = m_vecShotDest - vecPos;
	const float flDist = VectorLength( vecDiff );
	const Vector vecForward = vecDiff / flDist;

	QAngle bulletAngles;
	VectorAngles( vecForward, bulletAngles );

	g_pEffects->MuzzleFlash( vecPos, bulletAngles, 1.0f, MUZZLEFLASH_TYPE_DEFAULT );		
	EmitSound( szShootSound );	


	if ( false )
	{
		NDebugOverlay::Line( vecPos, m_vecShotDest, 0, 0, 255, false, 0.1f );
	}

	const int iMaxBullets = pInfo->m_iBullets;

	// Calculate our pitch scale for pellet scatter
	float pitchScale = 1.0f;
	if ( pelletScatter[YAW] != 0.0f && pelletScatter[PITCH] != 0.0f )
	{
		pitchScale = pelletScatter[PITCH] / pelletScatter[YAW];
	}

	QAngle actualAngles;
	float spreadAmount = 0.0f, spreadDir = 0.0f;
	float sinSpread = 0.0f, cosSpread = 0.0f;
	Vector vecShootDirection;

	bool bFirstBullet = true;
	for ( int i = 0; i < iMaxBullets; i++ )
	{
		actualAngles = bulletAngles;		

		// for shotguns, add in some pellet spread.
		// first pellet in group is accurate
		if ( !bFirstBullet && iMaxBullets > 1 )	
		{
			// Calculate our pellet scatter based on yaw scale
			spreadAmount = RandomFloat( -pelletScatter[YAW], pelletScatter[YAW] );
			spreadDir = RandomFloat( 0.0f, 180.0f ) * 2.0f * M_PI / 180.0f;

			SinCos( spreadDir, &sinSpread, &cosSpread );
			actualAngles[PITCH] += spreadAmount * sinSpread * pitchScale;
			actualAngles[YAW] += spreadAmount * cosSpread;
		}


		AngleVectors( actualAngles, &vecShootDirection );
		

		Vector vecDest = vecPos + vecShootDirection * flRange;


		// Find our endpos
		trace_t trace;
		UTIL_TraceLine( vecPos, vecDest, MASK_SHOT, this, COLLISION_GROUP_NONE, &trace );

		// Do effects
		UTIL_ParticleTracer( "weapon_tracers", vecPos, trace.endpos, 0, TRACER_DONT_USE_ATTACHMENT, true );
		if( trace.DidHit() )
		{
			DoImpactEffect( trace, DMG_BULLET | DMG_DISMEMBER );
		}

		bFirstBullet = false;
	}


}