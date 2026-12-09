//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Client's C_BaseCombatCharacter entity
//
// $Workfile:     $
// $Date:         $
//
//-----------------------------------------------------------------------------
// $Log: $
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "c_basecombatcharacter.h"
#ifdef TERROR
#include "weapons/terrorweapon.h"
#endif
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#if defined( CBaseCombatCharacter )
#undef CBaseCombatCharacter	
#endif

bool IsCharacterInPrecipitation( C_BaseCombatCharacter *pCharacter );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
C_BaseCombatCharacter::C_BaseCombatCharacter()
{
	for ( int i=0; i < m_iAmmo.Count(); i++ )
	{
		m_iAmmo.Set( i, 0 );
	}

	m_flWaterNextTraceTime = -1000.0f;
	m_nWaterWakeMode = WATER_WAKE_NONE;
	m_leftFootAttachment = 0;
	m_rightFootAttachment = 0;
#ifdef TERROR
	m_bWeaponsDirty = false;
	V_memset( m_weaponIDToIndex, 0, sizeof(m_weaponIDToIndex) );
#endif
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
C_BaseCombatCharacter::~C_BaseCombatCharacter()
{
}

/*
//-----------------------------------------------------------------------------
// Purpose: Returns the amount of ammunition of the specified type the character's carrying
//-----------------------------------------------------------------------------
int	C_BaseCombatCharacter::GetAmmoCount( char *szName ) const
{
	return GetAmmoCount( g_pGameRules->GetAmmoDef()->Index(szName) );
}
*/


//--------------------------------------------------------------------------------------------------------
CStudioHdr *C_BaseCombatCharacter::OnNewModel( void )
{
	CStudioHdr *pHdr = BaseClass::OnNewModel();
	if ( pHdr )
	{
		m_leftFootAttachment = LookupAttachment( "lfoot" );
		m_rightFootAttachment = LookupAttachment( "rfoot" );
	}

	return pHdr;
}


//--------------------------------------------------------------------------------------------------------
bool C_BaseCombatCharacter::Simulate( void )
{
	UpdateParticles();

	BaseClass::Simulate();
	return true;
}


//--------------------------------------------------------------------------------------------------------
#define RUNNING_WAKE_PARTICLE_EFFECT_NAME "water_trail_directional"
#define WALKING_WAKE_PARTICLE_EFFECT_NAME "water_trail_directional_walk"
#define IDLE_WAKE_PARTICLE_EFFECT_NAME "water_trail_idle"

static int s_nRunningWakeParticleEffect;
static int s_nWalkingWakeParticleEffect;
static int s_nIdleWakeParticleEffect;

PRECACHE_REGISTER_BEGIN( GLOBAL, PrecacheWaterWake )
	PRECACHE_INDEX( PARTICLE_SYSTEM, RUNNING_WAKE_PARTICLE_EFFECT_NAME, s_nRunningWakeParticleEffect );
	PRECACHE_INDEX( PARTICLE_SYSTEM, WALKING_WAKE_PARTICLE_EFFECT_NAME, s_nWalkingWakeParticleEffect );
	PRECACHE_INDEX( PARTICLE_SYSTEM, IDLE_WAKE_PARTICLE_EFFECT_NAME, s_nIdleWakeParticleEffect );
PRECACHE_REGISTER_END()


//--------------------------------------------------------------------------------------------------------
void C_BaseCombatCharacter::OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect )
{
	if ( FStrEq( pszParticleName, RUNNING_WAKE_PARTICLE_EFFECT_NAME ) )
	{
		m_waterWakeRunningParticleEffect = pNewParticleEffect;
	}
	else if ( FStrEq( pszParticleName, WALKING_WAKE_PARTICLE_EFFECT_NAME ) )
	{
		m_waterWakeWalkingParticleEffect = pNewParticleEffect;
	}
	else if ( FStrEq( pszParticleName, IDLE_WAKE_PARTICLE_EFFECT_NAME ) )
	{
		m_waterIdleParticleEffect = pNewParticleEffect;
	}
	else
	{
		BaseClass::OnNewParticleEffect( pszParticleName, pNewParticleEffect );
	}
}


//--------------------------------------------------------------------------------------------------------
void C_BaseCombatCharacter::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	// not sure if this is even needed now that these effects are cutlreferences, but kept for safety
	if ( m_waterWakeRunningParticleEffect() == pParticleEffect )
	{
		m_waterWakeRunningParticleEffect = NULL;
	}
	else if ( m_waterWakeWalkingParticleEffect() == pParticleEffect )
	{
		m_waterWakeWalkingParticleEffect = NULL;
	}
	else if ( m_waterIdleParticleEffect() == pParticleEffect )
	{
		m_waterIdleParticleEffect = NULL;
	}
}




//--------------------------------------------------------------------------------------------------------
void C_BaseCombatCharacter::SetWaterWakeMode( WaterWakeMode_t mode, int nSplitscreenSlot )
{
	if ( mode == m_nWaterWakeMode )
		return;

	m_nWaterWakeMode = mode;

	// Must stop effects before starting them; could cause certain effects
	// to leak and never shut down
	if ( mode != WATER_WAKE_RUNNING )
	{
		if ( m_waterWakeRunningParticleEffect.IsValid() )
		{
			m_waterWakeRunningParticleEffect->StopEmission();
			m_waterWakeRunningParticleEffect = NULL;
		}
	}

	if ( mode != WATER_WAKE_WALKING )
	{
		if ( m_waterWakeWalkingParticleEffect.IsValid() )
		{
			m_waterWakeWalkingParticleEffect->StopEmission();
			m_waterWakeWalkingParticleEffect = NULL;
		}
	}

	if ( mode != WATER_WAKE_IDLE )
	{
		if ( m_waterIdleParticleEffect.IsValid() )
		{
			m_waterIdleParticleEffect->StopEmission();
			m_waterIdleParticleEffect = NULL;
		}
	}

	Vector vecPosition( 0.0f, 0.0f, m_flWaterWorldZ );
	switch( mode )
	{
	case WATER_WAKE_RUNNING:
		if ( !m_waterWakeRunningParticleEffect.IsValid() )
		{
			DispatchParticleEffect( s_nRunningWakeParticleEffect, vecPosition, vec3_angle, PATTACH_WATERWAKE, this, nSplitscreenSlot );
		}
		break;

	case WATER_WAKE_WALKING:
		if ( !m_waterWakeWalkingParticleEffect.IsValid() )
		{
			DispatchParticleEffect( s_nWalkingWakeParticleEffect, vecPosition, vec3_angle, PATTACH_WATERWAKE, this, nSplitscreenSlot );
		}
		break;

	case WATER_WAKE_IDLE:
		// and start the idle wake if needed
		if ( !m_waterIdleParticleEffect.IsValid() )
		{
			Vector origin = GetAbsOrigin();
			origin.z = m_flWaterWorldZ;
			DispatchParticleEffect( s_nIdleWakeParticleEffect, origin, vec3_angle, PATTACH_CUSTOMORIGIN, NULL, nSplitscreenSlot );
		}
		break;
	}
}


void C_BaseCombatCharacter::UpdateWaterWake( void )
{

	// Makes this only draw for the other splitscreen player
	int nSplitscreenSlot = -1;
	if ( IsPlayer() )
	{
		C_BasePlayer *pPlayer = assert_cast< C_BasePlayer* >( this );
		bool bIsLocalPlayer = C_BasePlayer::IsLocalPlayer( pPlayer );
		if ( bIsLocalPlayer )
		{
			// Never put splashes on the local player
			if ( !engine->IsSplitScreenActive() )
				return;
			nSplitscreenSlot = ( MAX_SPLITSCREEN_PLAYERS - 1 ) - pPlayer->GetSplitScreenPlayerSlot();
		}
	}

	if ( !IsAlive() || IsGhost() || GetWaterLevel() == WL_NotInWater )
	{
		SetWaterWakeMode( WATER_WAKE_NONE, nSplitscreenSlot );
		return;
	}

	if ( m_flWaterNextTraceTime > gpGlobals->curtime )
		return;

	const float WALK_SPEED_THRESHOLD = 110.0f;
	Vector vel;
	EstimateAbsVelocity( vel );

	WaterWakeMode_t mode;
	if ( vel.IsLengthGreaterThan( WALK_SPEED_THRESHOLD ) )
	{
		mode = WATER_WAKE_RUNNING;
	}
#ifdef TERROR
	// Infected will never go idle: When they are 'idle'
	// they are still moving around. When they are attacking the player
	// but are bumped up next to the player, their AI causes them to
	// strobe between being idle and walking when they are mobbing around a
	// player, which is the only time they are really idle
	else if ( !vel.IsZero( 1 ) || !IsPlayer() )
#else
	else if ( !vel.IsZero( 1 ) )
#endif
	{
		mode = WATER_WAKE_WALKING;
	}
	else
	{
		mode = WATER_WAKE_IDLE;
	}
 
	const Vector &origin = GetAbsOrigin();
	if ( m_nWaterWakeMode == WATER_WAKE_NONE )
	{
		// Find a water surface if we're in the water, and we weren't previously in water
		Vector up( 0, 0, 128 ); //VEC_HULL_MAX.z ); // Use 128 to catch places where we're in over our head
		trace_t trace;
		CTraceFilterWorldOnly traceFilter;
		UTIL_TraceLine( origin, origin + up, MASK_WATER, &traceFilter, &trace );
		if ( !trace.fractionleftsolid )
		{
			// This can happen since the GetWaterLevel() state isn't updated every frame,
			// so it happens as characters leave the water. It can also happen if we
			// started out of the water and next frame we're 128 under the water.
			// That second case shouldn't happen (and is trapped by the assertion);
			// it will cause more traces in the future until we can find the water level.
			Assert( ( trace.contents & CONTENTS_WATER ) == 0 );
			SetWaterWakeMode( WATER_WAKE_NONE, nSplitscreenSlot );
			m_flWaterNextTraceTime = gpGlobals->curtime + 0.1f;
			return;
		}
		m_flWaterWorldZ = trace.startpos.z;
	}

	if ( m_flWaterWorldZ > ( origin.z + WorldAlignMaxs().z ) )
	{
		// Don't emit particles if water is overhead
		mode = WATER_WAKE_WATER_OVERHEAD;
	}

	SetWaterWakeMode( mode, nSplitscreenSlot );
}


//--------------------------------------------------------------------------------------------------------
void C_BaseCombatCharacter::UpdateParticles( void )
{
	UpdateWaterWake();
}


//-----------------------------------------------------------------------------
// Purpose: Overload our muzzle flash and send it to any actively held weapon
//-----------------------------------------------------------------------------
void C_BaseCombatCharacter::DoMuzzleFlash()
{
	// Our weapon takes our muzzle flash command
	C_BaseCombatWeapon *pWeapon = GetActiveWeapon();
	if ( pWeapon )
	{
		pWeapon->DoMuzzleFlash();
		//NOTENOTE: We do not chain to the base here
	}
	else
	{
		BaseClass::DoMuzzleFlash();
	}
}

void C_BaseCombatCharacter::SetWeaponsDirty()
{
#ifdef TERROR
	m_bWeaponsDirty = true;
#endif
}

void C_BaseCombatCharacter::PostDataUpdate( DataUpdateType_t updateType )
{
#ifdef TERROR
	if ( m_bWeaponsDirty )
	{
		m_bWeaponsDirty = false;
		V_memset( m_weaponIDToIndex, 0, sizeof(m_weaponIDToIndex) );
		// Add the weapon to my weapon inventory
		for (int i=0;i<MAX_WEAPONS;i++) 
		{
			C_BaseCombatWeapon *pWeapon = m_hMyWeapons[i];
			if ( pWeapon )
			{
				int id = ((CTerrorWeapon *)pWeapon)->GetWeaponID();
				m_weaponIDToIndex[id] = (i+1);
			}
		}
	}
#endif
	BaseClass::PostDataUpdate( updateType );
}

IMPLEMENT_CLIENTCLASS(C_BaseCombatCharacter, DT_BaseCombatCharacter, CBaseCombatCharacter);

// Only send active weapon index to local player
BEGIN_RECV_TABLE_NOBASE( C_BaseCombatCharacter, DT_BCCLocalPlayerExclusive )
	RecvPropTime( RECVINFO( m_flNextAttack ) ),

#if !defined( TF_CLIENT_DLL ) && !defined( TERROR )
	// TF doesn't want to send the myweapons array to just the owner
	RecvPropArray3( RECVINFO_ARRAY(m_hMyWeapons), RecvPropEHandle( RECVINFO( m_hMyWeapons[0] ) ) ),
#endif

END_RECV_TABLE();

void RecvProxy_Weapons( const RecvProp *pProp, void **pOut, void *pData, int objectID )
{
	C_BaseCombatCharacter *pCC = assert_cast< C_BaseCombatCharacter * >( C_BaseEntity::Instance( objectID ) );
	Assert( pCC );
	if ( pCC )
	{
		pCC->SetWeaponsDirty();
	}

	DataTableRecvProxy_StaticDataTable( pProp, pOut, pData, objectID );
}

BEGIN_RECV_TABLE(C_BaseCombatCharacter, DT_BaseCombatCharacter)
	RecvPropDataTable( "bcc_localdata", 0, 0, &REFERENCE_RECV_TABLE(DT_BCCLocalPlayerExclusive) ),
	RecvPropEHandle( RECVINFO( m_hActiveWeapon ) ),

#if defined( TF_CLIENT_DLL ) || defined( TERROR )
	// TF+terror sends all of the myweapons array to all the other players
	RecvPropArray3( RECVINFO_ARRAY(m_hMyWeapons), RecvPropEHandle( RECVINFO( m_hMyWeapons[0] ) ), RecvProxy_Weapons ),
#endif

#ifdef INVASION_CLIENT_DLL
	RecvPropInt( RECVINFO( m_iPowerups ) ),
#endif

END_RECV_TABLE()


BEGIN_PREDICTION_DATA( C_BaseCombatCharacter )

	DEFINE_PRED_ARRAY( m_iAmmo, FIELD_INTEGER,  MAX_AMMO_TYPES, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_flNextAttack, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_hActiveWeapon, FIELD_EHANDLE, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_ARRAY( m_hMyWeapons, FIELD_EHANDLE, MAX_WEAPONS, FTYPEDESC_INSENDTABLE ),

END_PREDICTION_DATA()
