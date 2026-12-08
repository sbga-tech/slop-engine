// TerrorBullet.cpp
// Bullet firing temp ent code for L4D
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "basetempentity.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


#define NUM_BULLET_SEED_BITS 0

//--------------------------------------------------------------------------------------------------------
class CTEBullets : public CBaseTempEntity
{
public:
	DECLARE_CLASS( CTEBullets, CBaseTempEntity );
	DECLARE_SERVERCLASS();

	CTEBullets( const char *name );
	virtual ~CTEBullets( void );

public:
	CNetworkVar( int, m_iPlayer );
	CNetworkVector( m_vecOrigin );
	CNetworkQAngleXYZ( m_vecAngles );
	CNetworkVar( int, m_iWeaponID );
	CNetworkVar( int, m_iMode );
	CNetworkVar( int, m_iSeed );
	CNetworkVar( float, m_flSoundTime );

};


//--------------------------------------------------------------------------------------------------------
CTEBullets::CTEBullets( const char *name ) :
	CBaseTempEntity( name )
{
}

//--------------------------------------------------------------------------------------------------------
CTEBullets::~CTEBullets( void )
{
}


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST_NOBASE( CTEBullets, DT_TEBullets )
	SendPropVector( SENDINFO(m_vecOrigin), -1, SPROP_COORD_MP_LOWPRECISION ),
	SendPropAngle( SENDINFO_VECTORELEM( m_vecAngles, 0 ), 10, 0 ),
	SendPropAngle( SENDINFO_VECTORELEM( m_vecAngles, 1 ), 10, 0 ),
	SendPropInt( SENDINFO( m_iWeaponID ), 6, SPROP_UNSIGNED ), // max 31 weapons
	SendPropInt( SENDINFO( m_iMode ), 1, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_iSeed ), NUM_BULLET_SEED_BITS, SPROP_UNSIGNED ),
	SendPropInt( SENDINFO( m_iPlayer ), 5, SPROP_UNSIGNED ), 	// max 32 players, see MAX_PLAYERS
	SendPropFloat( SENDINFO( m_flSoundTime ) ),
END_SEND_TABLE()


//--------------------------------------------------------------------------------------------------------
static CTEBullets g_TEBullets( "Bullets" );


//--------------------------------------------------------------------------------------------------------
void TE_FireBullets( 
	int	iPlayerIndex,
	const Vector &vOrigin,
	const QAngle &vAngles,
	int	iWeaponID,
	int	iMode,
	int iSeed,
	float soundTime )
{
	CPASFilter filter( vOrigin );
	filter.UsePredictionRules();

	g_TEBullets.m_iPlayer = iPlayerIndex-1;
	g_TEBullets.m_vecOrigin = vOrigin;
	g_TEBullets.m_vecAngles = vAngles;
	g_TEBullets.m_iSeed = iSeed;
	g_TEBullets.m_iMode = iMode;
	g_TEBullets.m_iWeaponID = iWeaponID;
	g_TEBullets.m_flSoundTime = soundTime;

#if NUM_BULLET_SEED_BITS
	Assert( iSeed < (1 << NUM_BULLET_SEED_BITS) );
#endif
	
	g_TEBullets.Create( filter, 0 );
}


//--------------------------------------------------------------------------------------------------------
