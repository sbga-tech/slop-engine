// TerrorBullet.cpp
// Bullet firing temp ent code for L4D
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "cbase.h"
#include "weapons/bullet.h"
#include "c_basetempentity.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"



//--------------------------------------------------------------------------------------------------------
class C_TEBullets : public C_BaseTempEntity
{
public:
	DECLARE_CLASS( C_TEBullets, C_BaseTempEntity );
	DECLARE_CLIENTCLASS();

	virtual void	PostDataUpdate( DataUpdateType_t updateType );

public:
	int			m_iPlayer;
	Vector		m_vecOrigin;
	QAngle		m_vecAngles;
	CSWeaponID	m_iWeaponID;
	int			m_iMode;
	int			m_iSeed;
	float		m_flSoundTime;
};


//--------------------------------------------------------------------------------------------------------
void C_TEBullets::PostDataUpdate( DataUpdateType_t updateType )
{
	// Create the effect.
	
	m_vecAngles.z = 0;

	CUserCmd cmd;
	cmd.random_seed = m_iSeed;
	CBaseEntity::SetPredictionRandomSeed( &cmd );

	FireTerrorBullets( 
		m_iPlayer+1,
		m_vecOrigin,
		m_vecAngles,
		m_iWeaponID,
		m_iMode,
		m_iSeed,
		m_flSoundTime );
}


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_EVENT( C_TEBullets, DT_TEBullets, CTEBullets );


BEGIN_RECV_TABLE_NOBASE( C_TEBullets, DT_TEBullets )
	RecvPropVector( RECVINFO( m_vecOrigin ) ),
	RecvPropFloat( RECVINFO( m_vecAngles[0] ) ),
	RecvPropFloat( RECVINFO( m_vecAngles[1] ) ),
	RecvPropInt( RECVINFO( m_iWeaponID ) ),
	RecvPropInt( RECVINFO( m_iMode ) ), 
	RecvPropInt( RECVINFO( m_iSeed ) ),
	RecvPropInt( RECVINFO( m_iPlayer ) ),
	RecvPropFloat( RECVINFO( m_flSoundTime ) ),
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
