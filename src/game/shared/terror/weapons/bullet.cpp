// Bullet.cpp
// Bullet firing code for L4D
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef GAME_DLL
#include "zoneswitches.h"
#endif

#include "fx_cs_shared.h"
#include "weapon_csbase.h"

#ifdef CLIENT_DLL
#include "fx_impact.h"
#include "clientterrorplayer.h"
#else
#include "ilagcompensationmanager.h"
#include "terrorplayer.h"
#endif

#include "decals.h"
#include "cs_gamerules.h"
#include "weapon_c4.h"
#include "in_buttons.h"
#include "datacache/imdlcache.h"
#include "terrorammodef.h"
#include "weapons/terrorweapon.h"
#include "terrorgamerules.h"

#ifdef CLIENT_DLL
	#include "c_cs_player.h"
	#include "c_basedoor.h"
	#include "clientfunctorutils.h"
	#include "prediction.h"
	#include "rumble_shared.h"
	#include "c_rumble.h"
#else
	#include "cs_player.h"
	#include "soundent.h"
	#include "keyvalues.h"
	#include "triggers.h"
	#include "waterbullet.h"
	#include "te_effect_dispatch.h"
	#include "functorutils.h"
	#include "terrorfunctorutils.h"
	#include "abilities/tongue.h"
	#include "playerreport.h"
#endif

#include "debugoverlay_shared.h"
#include "terrorplayeranimstate.h"
#include "basecombatweapon_shared.h"
#include "util_shared.h"
#include "takedamageinfo.h"
#include "effect_dispatch_data.h"
#include "engine/ivdebugoverlay.h"
#include "obstacle_pushaway.h"
#include "props_shared.h"
#include "tier0/vprof.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
extern void GetMaterialParameters( int iMaterial, float &flPenetrationModifier, float &flDamageModifier );
extern void SetMaxImpactEffects( int count );
extern ConVar sv_showimpacts;
extern ConVar sv_showplayerhitboxes;
extern ConVar sv_showdamage;
extern ConVar sv_showdebugtracers;

#ifdef CLIENT_DLL
ConVar cl_impacteffects( "cl_impacteffects", "1" );
ConVar cl_tracers( "cl_tracers", "1" );
ConVar cl_ricochet_percent( "cl_ricochet_percent", "3", FCVAR_NONE, "Percent chance a bullet will create a ricochet tracer (0..10)" );
ConVar cl_ricochet_percent_shotgun( "cl_ricochet_percent_shotgun", "0", FCVAR_NONE, "Percent chance a shotgun pellet will create a ricochet tracer (0..10)" );
#else
ConVar TongueBulletRadius( "tongue_bullet_radius", "6" );
ConVar survivor_ff_tolerance( "survivor_ff_tolerance", "26", FCVAR_CHEAT );
#endif
ConVar BulletFFThroughWalls( "bullet_ff_through_walls", "0", FCVAR_REPLICATED );

#ifdef GAME_DLL
void TE_FireBullets( 
	int	iPlayerIndex,
	const Vector &vOrigin,
	const QAngle &vAngles,
	int	iWeaponID,
	int	iMode,
	int iSeed,
	float soundTime );
#endif

#define	TERROR_MASK_SHOOT ((MASK_SOLID|CONTENTS_DEBRIS)&~CONTENTS_GRATE)

#define TERROR_MAX_SHOT_PENETRATION 24

PRECACHE_REGISTER_BEGIN( GLOBAL, BulletEffects )
PRECACHE( PARTICLE_SYSTEM, "impact_ricochet" )
PRECACHE_REGISTER_END()

//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
void TerrorWeaponSound( C_TerrorPlayer *owner,
					   int ownerIndex,
					   WeaponSound_t soundtype,
					   const Vector &origin,
					   CCSWeaponInfo *weaponInfo,
					   float soundTime )
{
	if ( !weaponInfo )
		return;

	// If we have some sounds from the weapon classname.txt file, play a random one of them
	const char *shootSound = weaponInfo->aShootSounds[ soundtype ]; 
	if ( !shootSound || !shootSound[0] )
		return;

	CBroadcastRecipientFilter filter; // this is client side only
	if ( !te->CanPredict() )
		return;

	if ( weaponInfo->m_WeaponType != WEAPONTYPE_SHOTGUN )
		return;

	if ( owner->IsZoomed() )
		return;

	if ( C_BasePlayer::IsLocalPlayer( owner ) )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( owner );
		if ( owner->IsSurpressingFiringSounds() )
		{
			return;
		}
	}

	CBaseEntity::EmitSound( filter, ownerIndex, shootSound, &origin, soundTime ); 

	if ( C_BasePlayer::IsLocalPlayer( owner ) )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( owner );
		owner->SurpressFiringSounds( 0.1f );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Surpresses impact sounds that are too close to other impact sounds already played from this attack
 */
class ImpactSoundSurpresser
{
public:
	ImpactSoundSurpresser()
	{
		Assert( m_groupedSounds.Count() == 0 );
		SetImpactSoundRoute( &ImpactSoundSurpresser::EmitGroupedSound );

		m_groupedSounds.Purge();
	}

	~ImpactSoundSurpresser()
	{
		m_groupedSounds.Purge();
		SetImpactSoundRoute( NULL );
	}

	// Called by the ImpactSound function.
	static void EmitGroupedSound( const char *pSoundName, const Vector &vEndPos )
	{
		if ( !cl_impacteffects.GetBool() )
			return;

		int i;
		// Don't play the sound if it's too close to another impact sound.
		for ( i=0; i < m_groupedSounds.Count(); i++ )
		{
			CGroupedSound *pSound = &m_groupedSounds[i];

			if ( vEndPos.DistToSqr( pSound->m_vPos ) < 300*300 )
			{
				if ( Q_stricmp( pSound->m_SoundName, pSoundName ) == 0 )
					return;
			}
		}

		// Ok, play the sound and add it to the list.
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, NULL, pSoundName, &vEndPos );

		i = m_groupedSounds.AddToTail();
		m_groupedSounds[i].m_SoundName = pSoundName;
		m_groupedSounds[i].m_vPos = vEndPos;
	}

private:
	class CGroupedSound
	{
	public:
		string_t m_SoundName;
		Vector m_vPos;
	};

	static CUtlVector< CGroupedSound > m_groupedSounds;
};

CUtlVector< ImpactSoundSurpresser::CGroupedSound > ImpactSoundSurpresser::m_groupedSounds;


#endif // CLIENT_DLL


//--------------------------------------------------------------------------------------------------------
/**
 * Entry point for firing bullet(s).
 * This runs on both the client and the server.
 * On the server, it only does the damage calculations.
 * On the client, it does all the effects.
 */
void FireTerrorBullets( 
	int	iPlayerIndex,
	const Vector &vOrigin,
	const QAngle &vAngles,
	CSWeaponID weaponID,
	int	iMode,
	int iSeed,
	float soundTime
	)
{
#ifdef CLIENT_DLL
	C_TerrorPlayer *pPlayer = ToTerrorPlayer( ClientEntityList().GetBaseEntity( iPlayerIndex ) );
#else
	CTerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( iPlayerIndex) );
#endif

	if ( !pPlayer )
		return;

	const char *weaponAlias = WeaponIDToAlias( weaponID );

	if ( !weaponAlias )
	{
		DevMsg("FireTerrorBullets: weapon alias for ID %d not found\n", weaponID );
		return;
	}

	char wpnName[128];
	Q_snprintf( wpnName, sizeof( wpnName ), "weapon_%s", weaponAlias );
	WEAPON_FILE_INFO_HANDLE	hWpnInfo = LookupWeaponInfoSlot( wpnName );

	if ( hWpnInfo == GetInvalidWeaponInfoHandle() )
	{
		DevMsg("FireTerrorBullets: LookupWeaponInfoSlot failed for weapon %s\n", wpnName );
		return;
	}

#ifdef CLIENT_DLL
	CCSWeaponInfo *pWeaponInfo = static_cast< CCSWeaponInfo* >( GetFileWeaponInfoFromHandle( hWpnInfo ) );
#endif

	// Do the firing animation event.
	if ( !pPlayer->IsDormant() )
	{
#ifdef CLIENT_DLL
		if ( iMode == Primary_Mode )
			pPlayer->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_PRIMARY );
		else
			pPlayer->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_SECONDARY );
#else
		if ( iMode == Primary_Mode )
			pPlayer->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_PRIMARY );
		else
			pPlayer->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_SECONDARY );
#endif
	}

#ifndef CLIENT_DLL
	// if this is server code, send the effect over to client as temp entity
	// Dispatch one message for all the bullet impacts and sounds.
	TE_FireBullets( 
		iPlayerIndex,
		vOrigin, 
		vAngles, 
		weaponID,
		iMode,
		iSeed,
		soundTime
		);


	// Let the player remember the usercmd he fired a weapon on. Assists in making decisions about lag compensation.
	pPlayer->OnWeaponFired();
#endif

#ifdef CLIENT_DLL
	if ( !C_BasePlayer::IsLocalPlayer( pPlayer ) )
	{
		WeaponSound_t soundType = SINGLE;

		TerrorWeaponSound( pPlayer, iPlayerIndex, soundType, vOrigin, pWeaponInfo, soundTime );
	}
#endif

	// Fire bullets, calculate impacts & effects
	
#ifdef CLIENT_DLL
	ImpactSoundSurpresser soundSurpresser;
#endif

#ifdef GAME_DLL
	pPlayer->StartNewBulletGroup();
#endif

#if !defined (CLIENT_DLL)
	// Move other players back to history positions based on local player's lag
	lagcompensation->StartLagCompensation( pPlayer, LAG_COMPENSATE_HITBOXES_ALONG_RAY );
#endif

#ifdef CLIENT_DLL
	const int MaxImpactEffects = 3;
	SetMaxImpactEffects( MaxImpactEffects );
#endif

	// FireBullet takes care of firing multiple pellets for weapons
	pPlayer->FireBullet( vOrigin, vAngles, weaponID, 0 );

#ifdef CLIENT_DLL
	SetMaxImpactEffects( -1 );
#endif

#if !defined (CLIENT_DLL)
	lagcompensation->FinishLagCompensation( pPlayer );
#endif
}


//--------------------------------------------------------------------------------------------------------
static bool TraceToExit(const Vector &start, const Vector &dir, Vector &end, float flStepSize, float flMaxDistance )
{
	float flDistance = 0;
	end = start;
	Vector vecDelta = dir * flStepSize;
	while ( flDistance <= flMaxDistance )
	{
		flDistance += flStepSize;
		end += vecDelta; 

		// found first free point
		if ( ( enginetrace->GetPointContents_WorldOnly( end ) & MASK_SOLID ) == 0 )
			return true;
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL

ConVar cl_impacteffects_limit_general( "cl_impacteffects_limit_general", "10", 0, "Limits the number of impact effects per frame" );
ConVar cl_impacteffects_limit_exit( "cl_impacteffects_limit_exit", "3", 0, "Limits the number of exit impact effects per frame" );
ConVar cl_impacteffects_limit_water( "cl_impacteffects_limit_water", "2", 0, "Limits the number of water impact effects per frame" );

enum ImpactEffect_t
{
	IMPACT_GENERAL,
	IMPACT_EXIT,
	IMPACT_WATER,
	IMPACT_TOTAL
};

static int s_numEffectsThisFrame[ IMPACT_TOTAL ] = { 0 };
static float s_flEffectsFrameTime[ IMPACT_TOTAL ] = { 0 };
static ConVar* s_cvEffectsLimit[ IMPACT_TOTAL ] = { &cl_impacteffects_limit_general, &cl_impacteffects_limit_exit, &cl_impacteffects_limit_water };

static bool IsEffectAllowed( ImpactEffect_t eEffect )
{
	if ( fabs( gpGlobals->curtime - s_flEffectsFrameTime[ eEffect ] ) > 0.07 )
	{
		s_flEffectsFrameTime[ eEffect ] = gpGlobals->curtime;
		s_numEffectsThisFrame[ eEffect ] = 0;
	}
	return ( ++ s_numEffectsThisFrame[ eEffect ] <= s_cvEffectsLimit[ eEffect ]->GetInt() );
}

//--------------------------------------------------------------------------------------------------------
void CreateRicochet( const trace_t &trace, const Vector &vecDir, int damageType, int material )
{
	if ( !cl_impacteffects.GetBool() || !cl_tracers.GetBool() )
		return;

	if ( (damageType & DMG_BULLET) && (trace.surface.flags & (SURF_SKY|SURF_NODRAW|SURF_HINT|SURF_SKIP)) == 0 )
	{
		// Don't make ricochets out of these materials:
		switch ( material )
		{
		case CHAR_TEX_ANTLION:
		case CHAR_TEX_ALIENFLESH:
		case CHAR_TEX_WARPSHIELD:
		case CHAR_TEX_FAKE:
		case CHAR_TEX_CLIP:
		case CHAR_TEX_GRATE:
		case CHAR_TEX_SLOSH:
		case CHAR_TEX_BLOODYFLESH:
		case CHAR_TEX_FLESH:
			return;
		}

		int chance = ((damageType & DMG_BUCKSHOT) != 0) ? cl_ricochet_percent_shotgun.GetFloat() : cl_ricochet_percent.GetFloat();
		if ( random->RandomInt( 1,10 ) <= chance )
		{
			Vector vecOrigin = trace.endpos;
			QAngle vecAngles;
			VectorAngles( trace.plane.normal, vecAngles );
			DispatchParticleEffect( "impact_ricochet", vecOrigin, vecAngles, NULL, true );
		}
	}
}


#endif // CLIENT_DLL


#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------------

//--------------------------------------------------------------------------------------------------------
class CFindActiveTongues
{
public:
	// Results
	bool m_bHasActiveTongue;

	CFindActiveTongues() : m_bHasActiveTongue( false ) {}
	bool operator()( CTerrorPlayer *player );

private:
};

//--------------------------------------------------------------------------------------------------------
bool CFindActiveTongues::operator()( CTerrorPlayer *smoker )
{
	if ( !smoker->IsAlive() || !smoker->IsA( ZOMBIE_SMOKER ) )
		return true;

	CTongue *tongueAbility = dynamic_cast<CTongue *>(smoker->GetCustomAbility());
	if( tongueAbility == NULL )
		return true;

	CTerrorPlayer *victim = smoker->GetTongueVictim();
	if ( !victim )
		return true;

	m_bHasActiveTongue = true;
	return false;
}

//--------------------------------------------------------------------------------------------------------
ClipTraceToTongue::ClipTraceToTongue( const Vector& vecAbsStart, const Vector& vecAbsEnd )
{
	m_start = vecAbsStart;
	m_end = vecAbsEnd;
	m_tongue = NULL;
	m_tonguePos.Init();
	m_flTongueDist = FLT_MAX;
}


//--------------------------------------------------------------------------------------------------------
void ClipTraceToTongue::ClipTongueSegment( CTongue *tongueAbility, const Vector &start, const Vector &end )
{
	float bulletFraction, tongueFraction;
	Vector bulletPos, tonguePos;
	if ( !CalcLineToLineIntersectionSegment( m_start, m_end, start, end, &bulletPos, &tonguePos, &bulletFraction, &tongueFraction ) )
		return;

	if ( bulletFraction >= 0 && bulletFraction <= 1 && tongueFraction >= 0 && tongueFraction <= 1 )
	{
		float flDistance = bulletPos.DistTo( tonguePos );

		// already had a closer hit on another segment
		if ( m_flTongueDist < flDistance )
			return; 

		m_tongue = tongueAbility;
		m_flTongueDist = flDistance;
		m_tonguePos = tonguePos;
	}
}


//--------------------------------------------------------------------------------------------------------
bool ClipTraceToTongue::operator()( CTerrorPlayer *smoker )
{
	if ( !smoker->IsAlive() || !smoker->IsA( ZOMBIE_SMOKER ) )
		return true;

	CTongue *tongueAbility = dynamic_cast<CTongue *>(smoker->GetCustomAbility());
	if( tongueAbility == NULL )
		return true;

	CTerrorPlayer *victim = smoker->GetTongueVictim();
	if ( !victim )
		return true;

	int tongueSegments = tongueAbility->GetNumSegments();
	for ( int i=0; i<tongueSegments; ++i )
	{
		Vector start = tongueAbility->GetSegmentStart( i );
		Vector end = tongueAbility->GetSegmentEnd( i );

		ClipTongueSegment( tongueAbility, start, end );
	}

	return true;
}
#endif


//--------------------------------------------------------------------------------------------------------

class CTraceBulletEntityEnumerator : public IPartitionEnumerator
{
public:
	CTraceBulletEntityEnumerator() : m_traces( DefLessFunc( float ) ) {}
	virtual IterationRetval_t EnumElement( IHandleEntity *pHandleEntity )
	{
		if ( m_ents.Count() < MAX_SIZE )
		{
			m_ents.AddToTail( pHandleEntity );
			return ITERATION_CONTINUE;
		}
		else
		{
			return ITERATION_STOP;
		}
	}

	bool ClipTraceToTrace( trace_t &clipTrace, trace_t *pFinalTrace );
	int  PerformMultiTrace( Ray_t &ray, Vector const &vecDir, unsigned int mask, ITraceFilter *pFilter );
	void Reset()
	{
		m_ents.RemoveAll();
		m_traces.RemoveAll();
	}

public:
	enum { MAX_SIZE = 128 };

	struct BulletTrace_t : public trace_t
	{
		BulletTrace_t() : pCollideable( NULL ) { }
		BulletTrace_t( BulletTrace_t const &x ) { *this = x; pCollideable = x.pCollideable; }
		EHANDLE m_hEnt;
		ICollideable *pCollideable;
	};

	BulletTrace_t m_traceFinal;
	CUtlVectorFixed< IHandleEntity*, MAX_SIZE > m_ents;
	CUtlMap< float, BulletTrace_t > m_traces;
};

int CTraceBulletEntityEnumerator::PerformMultiTrace( Ray_t &ray, Vector const &vecDir, unsigned int mask, ITraceFilter *pFilter )
{
	BulletTrace_t tr;

	//
	// Restrict ray to world
	//
	CTraceFilterWorldOnly trfWorld;
	enginetrace->TraceRay( ray, MASK_SOLID & ~CONTENTS_GRATE, &trfWorld, &tr );

	if ( tr.startsolid )
		return 0;

	tr.m_hEnt = tr.m_pEnt;
	m_traceFinal = tr;
	ray.Init( m_traceFinal.startpos, m_traceFinal.endpos );

	//
	// Enumerate entities
	//
	SpatialPartitionListMask_t uiPartitionMask =
#ifdef CLIENT_DLL
		PARTITION_CLIENT_SOLID_EDICTS | PARTITION_CLIENT_RESPONSIVE_EDICTS
#else
		PARTITION_ENGINE_SOLID_EDICTS
#endif
		;
	partition->EnumerateElementsAlongRay( uiPartitionMask, ray, false, this );

	//
	// Clip entities to ray
	//
	for ( int k = 0; k < m_ents.Count(); ++ k )
	{
		IHandleEntity *ph = m_ents[ k ];
		
		if ( !ph )
			continue;
		if ( !staticpropmgr->IsStaticProp( ph ) &&
			 !pFilter->ShouldHitEntity( ph, mask ) )
			continue;

		tr.pCollideable = enginetrace->GetCollideable( ph );
		if ( !tr.pCollideable )
			continue;

		enginetrace->ClipRayToCollideable( ray, mask, tr.pCollideable, &tr );
		if ( tr.allsolid )
			return 0;	// hit something all solid, consider nothing hit
		if ( tr.fraction >= 1.f )
			continue;

		tr.m_hEnt = tr.m_pEnt;

		// remember the trace
		m_traces.Insert( tr.fraction, tr );
	}

	if ( m_traceFinal.DidHit() )
	{
		m_traces.Insert( 1.0f, m_traceFinal );
	}

// 	trace_t tr2;
// 	UTIL_TraceLine( m_traceFinal.startpos, m_traceFinal.endpos, mask, pFilter, &tr2 );
// 	debugoverlay->AddBoxOverlay( tr2.endpos, Vector(-1,-1,-1), Vector(1,1,1), QAngle( 0, 0, 0), 0,0,255,127, 4 );

	//
	// Sorted them according to their fraction
	//
	return m_traces.Count();
}

bool CTraceBulletEntityEnumerator::ClipTraceToTrace( trace_t &clipTrace, trace_t *pFinalTrace )
{
	if (clipTrace.allsolid || clipTrace.startsolid || (clipTrace.fraction < pFinalTrace->fraction))
	{
		if (pFinalTrace->startsolid)
		{
			float flFractionLeftSolid = pFinalTrace->fractionleftsolid;
			Vector vecStartPos = pFinalTrace->startpos;

			*pFinalTrace = clipTrace;
			pFinalTrace->startsolid = true;

			if ( flFractionLeftSolid > clipTrace.fractionleftsolid )
			{
				pFinalTrace->fractionleftsolid = flFractionLeftSolid;
				pFinalTrace->startpos = vecStartPos;
			}
		}
		else
		{
			*pFinalTrace = clipTrace;
		}
		return true;
	}

	if (clipTrace.startsolid)
	{
		pFinalTrace->startsolid = true;

		if ( clipTrace.fractionleftsolid > pFinalTrace->fractionleftsolid )
		{
			pFinalTrace->fractionleftsolid = clipTrace.fractionleftsolid;
			pFinalTrace->startpos = clipTrace.startpos;
		}
	}
	return false;
}

struct BulletGroupTraceInfo_t
{
	CTerrorPlayer *m_pShooter;
	const CTerrorWeaponInfo *m_pWeaponInfo;
	Vector m_vecShootPosition;
	Vector m_vecPredictedShootPosition;
	int m_nCollisionMask;
	int m_nDamageType;
	float m_flPenetrationPowerSq;
	float m_flMaxPenetrationDistanceSq;
	float m_flMaxCharacterPenetrationDistanceSq;	// hitting a combat character out to this distance doesn't count against max penetration count
	bool m_bDoTongueCheck;
	bool m_bStartedUnderwater;
	bool m_bLevelHasWater;
	bool m_bSecondaryImpacts;
};

struct BulletTraceInfo_t
{
	CTraceBulletEntityEnumerator::BulletTrace_t m_Trace;
	Vector m_vecShootDirection;
	Vector m_vecEndPosition;
	float m_flDistTravelled;
	cplane_t m_WaterPlane;
	Vector m_vecWaterImpact;
	bool m_bHitWaterPlane;
	bool m_bFirstImpact;
	bool m_bDoTongueCheck;
	bool m_bTraceIsUnderwater;
	bool m_bHasHitAnyCombatCharacter; // (sjb July2010)
};


#ifdef GAME_DLL
static inline float ComputeDamage( CTerrorPlayer *pShooter, const CTerrorWeaponInfo *pWeaponInfo, float flDistance, int nMaterialType = CHAR_TEX_CONCRETE )
{
	float flDamage = pWeaponInfo->m_iDamage;
	if ( flDistance != 0.0f )
	{
		float falloff = pow( pWeaponInfo->m_flRangeModifier, (flDistance / 500.0f) );

		const float MinGainRange = pWeaponInfo->GetGainRange();
		const float MaxGainRange = pWeaponInfo->m_flRange;
		if ( MinGainRange > 0 && flDistance > MinGainRange )
		{
			if ( flDistance > MaxGainRange )
			{
				falloff = 0.0f;
			}
			else
			{
				// The goal here is for the assault rifle is to keep a high damage out to the MinGainRange,
				// then fall off to 0 fairly rapidly.

				// From mathlib.h:
				// With biasAmt = 0.8, the curve looks like this:
				//
				// 1
				// |  		    *****
				// |  		 ***
				// |  		*
				// | 		*
				// | 		*
				// |   	 ***
				// |*****
				// |___________________
				// 0                   1
				float gainPercent = 1.0f - (flDistance - MinGainRange) / (MaxGainRange - MinGainRange);
				float gainFalloff = Gain( gainPercent, 0.8f );
				falloff *= gainFalloff;
			}
		}
		flDamage *= falloff;
	}

	return flDamage;
}
#endif // GAME_DLL

#ifdef CLIENT_DLL

void CreateImpactEffects( const BulletGroupTraceInfo_t &groupInfo, BulletTraceInfo_t &info )
{
	if ( !cl_impacteffects.GetBool() )
		return;

	if ( !groupInfo.m_bSecondaryImpacts && !info.m_bFirstImpact )
		return;

	if ( !IsEffectAllowed( IMPACT_GENERAL ) )
		return;

	// Don't do effects on these surfaces
	bool bDoImpactEffects = !( info.m_Trace.surface.flags & (SURF_SKY|SURF_HINT|SURF_SKIP) );

	// NODRAW doesn't get impact effects unless it's CONTENTS_WINDOW - 
	// This is used by various blockbullets brushes which are collision proxies
	if ( (info.m_Trace.surface.flags & SURF_NODRAW) && !(info.m_Trace.contents & CONTENTS_WINDOW) )
	{
		bDoImpactEffects = false;
	}
	if ( !bDoImpactEffects )
		return;

	if ( info.m_bHitWaterPlane )
	{
		if ( info.m_bTraceIsUnderwater == groupInfo.m_bStartedUnderwater )
		{
			// FIXME: Haven't debugged this for the case where we start shooting
			// underwater + bullet exits water. But this case doesn't occur in l4d
			bool bCrossedPlane = ( DotProduct( info.m_Trace.endpos, info.m_WaterPlane.normal ) - info.m_WaterPlane.dist ) < 0.0f;
			if ( bCrossedPlane )
			{
				info.m_bTraceIsUnderwater = !info.m_bTraceIsUnderwater;
			}
		}
	}

	if ( info.m_bTraceIsUnderwater )
	{
		// We may not impact, but we DO need to affect ragdolls on the client
		CEffectData data;
		data.m_vStart = info.m_Trace.startpos;
		data.m_vOrigin = info.m_Trace.endpos;
		data.m_nDamageType = groupInfo.m_nDamageType;

		DispatchEffect( "RagdollImpact", data );
		return;
	}

	CBaseEntity *entity = info.m_Trace.m_pEnt;

	if ( !( !friendlyfire.GetBool() && entity && entity->GetTeamNumber() == groupInfo.m_pShooter->GetTeamNumber() ) )
	{
		UTIL_ImpactTrace( &info.m_Trace, groupInfo.m_nDamageType );
	}					  
}

#endif

ConVar upgrade_explosive_slug_force( "upgrade_explosive_slug_force", "4", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar upgrade_explosive_bullet_force( "upgrade_explosive_bullet_force", "2", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar upgrade_show_explosive_ammo_radius( "upgrade_show_explosive_ammo_radius", "0", FCVAR_CHEAT | FCVAR_REPLICATED );

// Return true if an impact occurred
static bool TraceBulletSegment( const BulletGroupTraceInfo_t &groupInfo, BulletTraceInfo_t& info, bool bLastSegment, Vector *pNextStart )
{
	// Validate the trace entity
	if ( info.m_Trace.m_pEnt && info.m_Trace.m_pEnt != info.m_Trace.m_hEnt.Get() )
	{
		DevWarning( "Multi-trace error: encountered a recycled entity %p (%s)!\n", 
			info.m_Trace.m_pEnt, info.m_Trace.m_pEnt->GetClassname() );
		return false;
	}

	// This bullet hitting survivor has already passed through a wall,
	// if friendly fire through walls is off then we are done.
	// Do not count this impact as a real impact and stop tracing.
	// (Has to happen after the tongue test, however; tongues between
	// this impact and the previous one must get hurt)
	if ( info.m_Trace.m_pEnt && info.m_Trace.m_pEnt->IsPlayer() && IsASurvivorTeam( info.m_Trace.m_pEnt->GetTeamNumber() ) )
	{
		// This bullet hitting survivor has already passed through a wall,
		// if friendly fire through walls is off then we are done.
		// Do not count this impact as a real impact and stop tracing.
		// (Has to happen after the tongue test, however; tongues between
		// this impact and the previous one must get hurt)
		if( !info.m_bFirstImpact && !BulletFFThroughWalls.GetBool() )
		{
			info.m_flDistTravelled = FLT_MAX;
			return true;
		}

		// A bullet which has already struck some combatcharacter has now hit a survivor. Ignore this
		// impact and stop the bullet. This stops survivor characters complaining about friendly fire
		// (and getting wound decals) when a bullet strikes a zombie, passes through and goes on to hit them.
		if( info.m_bHasHitAnyCombatCharacter )
		{
			info.m_flDistTravelled = FLT_MAX;
			return true;
		}
	}

	// Determine damage + penetration information
	surfacedata_t *surfaceData = physprops->GetSurfaceData( info.m_Trace.surface.surfaceProps );
	int enterMaterial = surfaceData->game.material;

	// only glass windows and grates allow penetration
	bool bHitWindow = ( ( info.m_Trace.contents & CONTENTS_WINDOW ) && ( enterMaterial == CHAR_TEX_GLASS ) );

	float damageModifier, penetrationModifier;
	if ( !bHitWindow )
	{
		damageModifier = 0.5f;		// default modification of bullets power after they go through a wall.
		penetrationModifier = 1.0f;
		GetMaterialParameters( enterMaterial, penetrationModifier, damageModifier );
	}
	else
	{
		// since some railings in de_inferno are CONTENTS_GRATE but CHAR_TEX_CONCRETE, 
		// we'll trust the CONTENTS_GRATE and use a high damage modifier.
		damageModifier = 0.99f;
		penetrationModifier = 1.0f;
	}

#ifdef CLIENT_DLL
	if ( sv_showimpacts.GetInt() == 1 || sv_showimpacts.GetInt() == 2 )
	{
		// draw red client impact markers
		debugoverlay->AddBoxOverlay( info.m_Trace.endpos, Vector(-2,-2,-2), Vector(2,2,2), QAngle( 0, 0, 0), 255,0,0,127, 4 );

		if ( info.m_Trace.m_pEnt && info.m_Trace.m_pEnt->IsPlayer() )
		{
			C_BasePlayer *player = ToBasePlayer( info.m_Trace.m_pEnt );
			player->DrawClientHitboxes( 4, true );
		}
	}
#else
	if ( sv_showimpacts.GetInt() == 1 || sv_showimpacts.GetInt() == 3 )
	{
		// draw blue server impact markers
		NDebugOverlay::Box( info.m_Trace.endpos, Vector(-2,-2,-2), Vector(2,2,2), 0,0,255,127, 4 );

		if ( info.m_Trace.m_pEnt && info.m_Trace.m_pEnt->IsPlayer() )
		{
			CBasePlayer *player = ToBasePlayer( info.m_Trace.m_pEnt );
			player->DrawServerHitboxes( 4, true );
		}
	}

#endif

	bool bHitCombatCharacter = info.m_Trace.m_pEnt && ( info.m_Trace.m_pEnt->MyCombatCharacterPointer() != NULL );

#ifdef CLIENT_DLL
	if ( ( groupInfo.m_pWeaponInfo->iSlot == WEAPON_SLOT_PRIMARY ) && !( info.m_Trace.surface.flags & SURF_SKY ) )
	{
		CTerrorWeapon *pWeapon = groupInfo.m_pShooter->GetActiveTerrorWeapon();

		QAngle angles;
		VectorAngles( info.m_Trace.plane.normal, angles );

		if( pWeapon && pWeapon->HasUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO ) )
		{
			DispatchParticleEffect( "impact_incendiary_generic", info.m_Trace.endpos, angles, NULL, true );
		}
		// make an explosion if we are explosive ammo
		else if ( groupInfo.m_nDamageType & DMG_EXPLODE_ON_IMPACT )
		{
			if ( !bHitCombatCharacter )
			{
				DispatchParticleEffect( "impact_explosive_ammo_world", info.m_Trace.endpos, angles, NULL, true );
			}
			else if ( groupInfo.m_nDamageType & DMG_BUCKSHOT )
			{
				DispatchParticleEffect( "impact_explosive_ammo_large", info.m_Trace.endpos, angles, NULL, true );
			}
			else
			{
				DispatchParticleEffect( "impact_explosive_ammo_small", info.m_Trace.endpos, angles, NULL, true );
			}
		}
	}
	
	CreateImpactEffects( groupInfo, info );
#endif // CLIENT_DLL

	// This bullet hitting a combat character within a short range of the shooter gets a "free" penetration
	bool bHitCharacterForFree = false;

	// calculate the damage based on the distance the bullet traveled.
	float flTotalDistanceSq = info.m_Trace.endpos.DistToSqr( groupInfo.m_vecShootPosition );

	if( bHitCombatCharacter )
	{
		info.m_bHasHitAnyCombatCharacter = true;

		if ( groupInfo.m_flMaxCharacterPenetrationDistanceSq && flTotalDistanceSq <= groupInfo.m_flMaxCharacterPenetrationDistanceSq )
		{
			bHitCharacterForFree = true;
		}
	}

#ifdef GAME_DLL
	// Propagate a bullet impact event
	IGameEvent *pEvent = gameeventmanager->CreateEvent( "bullet_impact" );
	if ( pEvent )
	{
		pEvent->SetInt( "userid", groupInfo.m_pShooter->GetUserID() );
		pEvent->SetFloat( "x", info.m_Trace.endpos.x );
		pEvent->SetFloat( "y", info.m_Trace.endpos.y );
		pEvent->SetFloat( "z", info.m_Trace.endpos.z );
		gameeventmanager->FireEvent( pEvent );
	}

	if ( info.m_Trace.m_pEnt )
	{
		ClearMultiDamage();

		float totalDistance = sqrt( flTotalDistanceSq );
		float damage = ComputeDamage( groupInfo.m_pShooter, groupInfo.m_pWeaponInfo, totalDistance, enterMaterial );

#if 0 // SEE ME - (Steve Bond)
		// Try to prevent friendly fire in the cases where the shooter is interpenetrating another survivor. This 
		// happens often when survivors are desperately trying to back into the same corner, and it is deadly
		// on the higher skill levels.
		if( groupInfo.m_pShooter != NULL )
		{
			CBaseEntity *pShooter = groupInfo.m_pShooter;
			CBaseEntity *pVictim = info.m_Trace.m_pEnt;

			if( pVictim->GetTeamNumber() == pShooter->GetTeamNumber() && pVictim->GetTeamNumber() == TEAM_SURVIVOR )
			{
				if( totalDistance < survivor_ff_tolerance.GetFloat() )
				{
					// Do not damage this survivor, let the bullet pass as though it didn't hit anything.
					return false;
				}
			}
		}
#endif
						 
		if( groupInfo.m_pShooter != NULL )
		{
			CBaseEntity *pVictim = info.m_Trace.m_pEnt;

			if( pVictim != NULL && IsASurvivorTeam( pVictim->GetTeamNumber() ) && IsASurvivorTeam( groupInfo.m_pShooter->GetTeamNumber() ) )
			{
				CTerrorPlayer *pShooterTerrorPlayer = ToTerrorPlayer( groupInfo.m_pShooter );
				if( pShooterTerrorPlayer && pShooterTerrorPlayer->IsIncapacitated() )
				{
					// Don't let an incapped shooter hit friends.
					return false;
				}	
			}
		}

		CTakeDamageInfo damageInfo( groupInfo.m_pShooter, groupInfo.m_pShooter, damage, groupInfo.m_nDamageType );

		// Since we're firing bullets, it's ok to assume that the active weapon inflicted this damage
		if ( groupInfo.m_pShooter )
		{
			damageInfo.SetWeapon( groupInfo.m_pShooter->GetActiveWeapon() );
		}

		if ( groupInfo.m_nDamageType & DMG_EXPLODE_ON_IMPACT )
		{
			CalculateBulletDamageForce( &damageInfo, groupInfo.m_pWeaponInfo->iAmmoType, info.m_vecShootDirection, info.m_Trace.endpos, 
				( groupInfo.m_nDamageType & DMG_BUCKSHOT ) ? upgrade_explosive_slug_force.GetFloat() : upgrade_explosive_bullet_force.GetFloat() );
		}
		else
		{
			CalculateBulletDamageForce( &damageInfo, groupInfo.m_pWeaponInfo->iAmmoType, info.m_vecShootDirection, info.m_Trace.endpos, 0.4f );
		}

		damageInfo.SetAmmoType( groupInfo.m_pWeaponInfo->iAmmoType );

		// Now that we hit our target look for additional impact effects.
		if ( !info.m_bFirstImpact )
		{
			damageInfo.SetDamageCustom( TERROR_DMG_CUSTOM_SECONDARY_IMPACT );
		}

		const float MaxShovedMass = 400;
		if ( info.m_Trace.m_pEnt->VPhysicsGetNonShadowMass() > MaxShovedMass || ( !TerrorGameRules()->IsCurrentRoundActive() && TerrorGameRules()->IsSurvivalMode() ) )
		{
			damageInfo.ScaleDamageForce( 0.0f );
			damageInfo.AddDamageType( DMG_PREVENT_PHYSICS_FORCE );
		}

		if( sv_showdamage.GetInt() == 2 || (sv_showdamage.GetInt() == 1 && info.m_Trace.m_pEnt->IsPlayer()) )
		{
			Vector displayPos = info.m_Trace.endpos + Vector(0,0,-3);
			char damageText[20];
			V_snprintf( damageText, sizeof( damageText), "%f", damageInfo.GetDamage() );
			NDebugOverlay::Text(displayPos, damageText, false, 4.0f);
		}

		if( groupInfo.m_nDamageType & DMG_EXPLODE_ON_IMPACT )
		{
			// damage is split - half for the impact and half for the radius damage.
			// this means a direct hit results in full damage.
			float damageScale = 1.0f;
			
			// we only have one shot with the shotgun - make it do the damage of all of the pellets.
			if( groupInfo.m_nDamageType & DMG_BUCKSHOT )
			{
				damageScale *= groupInfo.m_pWeaponInfo->m_iBullets;
			}

			damageInfo.SetDamage( damageScale * damageInfo.GetDamage() );
			
			// set this elsewhere?
			float ExplosiveImpactRadius = 32.f + 0.5f*damageInfo.GetDamage();
			CBaseEntity *pVictim = info.m_Trace.m_pEnt;

			// grow our radius if we hit terrain. Radius damage wants to hit the body target so if we are
			// shooting at the targets feet it would be impossible to hit them without a little more 
			if ( pVictim && pVictim->IsWorld() )
			{
				ExplosiveImpactRadius += 32.f;
			}

			RadiusDamage( damageInfo, info.m_Trace.endpos, ExplosiveImpactRadius, CLASS_NONE, pVictim );
			if( upgrade_show_explosive_ammo_radius.GetBool() )
			{
				NDebugOverlay::Sphere( info.m_Trace.endpos, vec3_angle, ExplosiveImpactRadius, 255, 0, 0, 0, false, 1.0f );
			}
		}
		
		info.m_Trace.m_pEnt->DispatchTraceAttack( damageInfo, info.m_vecShootDirection, &info.m_Trace );

		ApplyMultiDamage();
		
		if ( info.m_bFirstImpact && info.m_Trace.m_pEnt->MyCombatCharacterPointer() && info.m_Trace.m_pEnt->GetTeamNumber() != TEAM_L4D1_SURVIVOR ) // TERROR: hack to trigger on nextbots too
		{
			groupInfo.m_pShooter->QueueScreenBloodSplatter( 1, totalDistance );
		}
	}
#endif // GAME_DLL

	// If we exploded then we've penetrated as far as we can.
	if ( groupInfo.m_nDamageType & DMG_EXPLODE_ON_IMPACT )
	{
		info.m_flDistTravelled = FLT_MAX;
		return true;
	}

	// Don't bother doing the penetration work if we can't penetrate anything
	// (we still have to do the work to check if we hit a grate, however)
	if ( bLastSegment && !bHitWindow && !bHitCharacterForFree )
	{
		info.m_flDistTravelled = FLT_MAX;
		return true;
	}

	// Tanks are big bullet sponges.  Nothing gets through.
	if ( bHitCombatCharacter &&	info.m_Trace.m_pEnt->MyCombatCharacterPointer()->GetClass() == ZOMBIE_TANK )
	{
		info.m_flDistTravelled = FLT_MAX;
		return true;
	}

	// If the impact point happens at a place where it's too far to allow penetration
	// then stop the bullet right now
	if ( groupInfo.m_flMaxPenetrationDistanceSq > 0.0f )
	{
		if ( flTotalDistanceSq > groupInfo.m_flMaxPenetrationDistanceSq )
		{
			info.m_flDistTravelled = FLT_MAX;
			return true;
		}
	}

	// try to penetrate object, maximum penetration is TERROR_MAX_SHOT_PENETRATION inch
	trace_t trExit;
	Ray_t rayExit;
	if ( info.m_Trace.pCollideable )
	{
		// Trace backward from the ray end position to the point where we
		// entered the collideable to find an exit impact effect position
		rayExit.Init( info.m_vecEndPosition, info.m_Trace.endpos );
		enginetrace->ClipRayToCollideable( rayExit, groupInfo.m_nCollisionMask, info.m_Trace.pCollideable, &trExit );
		if ( !bHitWindow && !bHitCombatCharacter )
		{
			if ( trExit.startsolid || ( trExit.endpos.DistToSqr( info.m_Trace.endpos ) >= TERROR_MAX_SHOT_PENETRATION * TERROR_MAX_SHOT_PENETRATION ) )
			{
				info.m_flDistTravelled = FLT_MAX;
				return true;
			}
		}
	}
	else
	{
		// We hit the world. Step until we find empty space
		if ( !TraceToExit( info.m_Trace.endpos, info.m_vecShootDirection, trExit.startpos, 12, TERROR_MAX_SHOT_PENETRATION ) )
		{
			info.m_flDistTravelled = FLT_MAX;
			return true;
		}

		CTraceFilterWorldOnly trfWorld;
		rayExit.Init( trExit.startpos, info.m_Trace.endpos );
		enginetrace->TraceRay( rayExit, MASK_SOLID, &trfWorld, &trExit );
		if ( trExit.startsolid )
		{
			info.m_flDistTravelled = FLT_MAX;
			return true;
		}
	}

	// Reduce range remaining, compute next starting position
	// Must happen before we exit from the grate check.
	info.m_flDistTravelled = trExit.endpos.DistTo( groupInfo.m_vecShootPosition );
	*pNextStart = trExit.endpos;

	// If we hit a combat character and it was free, continue on!
	if ( bHitCharacterForFree )
		return false;

	// get material at exit point
	surfaceData = physprops->GetSurfaceData( trExit.surface.surfaceProps );
	int exitMaterial = surfaceData->game.material;

	// If we hit a grate, then don't count this as a real collision
	bool bExitWindow = ( ( trExit.contents & CONTENTS_WINDOW ) && ( exitMaterial == CHAR_TEX_GLASS ) );
	if ( bHitWindow && bExitWindow )
		return false;

	// Don't bother doing anything more if we're on our last segment
	if ( bLastSegment )
	{
		info.m_flDistTravelled = FLT_MAX;
		return true;
	}

	// if enter & exit point is wood or metal we assume this is 
	// a hollow crate or barrel and give a penetration bonus
	if ( enterMaterial == exitMaterial )
	{
		if ( exitMaterial == CHAR_TEX_WOOD || exitMaterial == CHAR_TEX_METAL )
		{
			penetrationModifier *= 2;
		}
	}

	// check if bullet has enough power to penetrate this distance for this material
	float flDistInsideSq = trExit.endpos.DistToSqr( info.m_Trace.endpos );
	if ( flDistInsideSq > ( groupInfo.m_flPenetrationPowerSq * penetrationModifier * penetrationModifier ) )
	{
		info.m_flDistTravelled = FLT_MAX;
		return true; // bullet hasn't enough power to penetrate this distance
	}

	// penetration was successful

#ifdef CLIENT_DLL
	// bullet did penetrate object, so make an exit Decal
	if ( IsEffectAllowed( IMPACT_EXIT ) )
	{
		trExit.startpos = trExit.endpos; // avoid applying damage impulse in opposite direction
		UTIL_ImpactTrace( &trExit, groupInfo.m_nDamageType );
	}
#endif // CLIENT_DLL

	return true;
}

static void CreateBulletTracer( const BulletGroupTraceInfo_t &groupInfo, BulletTraceInfo_t &info, const trace_t &firstImpact, const trace_t &lastImpact, bool bNoImpact )
{
	if ( sv_showdebugtracers.GetBool() )
	{
#if defined CLIENT_DLL
		Color bulletColor(0, 0, 255, 255);
		NDebugOverlay::HorzArrow( groupInfo.m_vecPredictedShootPosition, firstImpact.endpos, 0.2f, 
			bulletColor.r(), bulletColor.g(), bulletColor.b(), bulletColor.a(), true, 5.0f );
#else
		Color bulletColor(255, 0, 0, 255);
		NDebugOverlay::VertArrow( groupInfo.m_vecPredictedShootPosition, firstImpact.endpos, 0.2f, 
			bulletColor.r(), bulletColor.g(), bulletColor.b(), bulletColor.a(), true, 5.0f );
#endif 
	}

#ifndef TERROR	// In TERROR water level is never above eyes
	if ( groupInfo.m_bStartedUnderwater && ( groupInfo.m_pShooter->GetWaterLevel() >= WL_Eyes ) )
	{
#ifdef GAME_DLL
		if ( info.m_vecShootDirection.z <= 0 )
		{
			CWaterBullet *pWaterBullet = ( CWaterBullet * )CreateEntityByName( "waterbullet" );
			if ( pWaterBullet )
			{
				pWaterBullet->Spawn( groupInfo.m_vecShootPosition, info.m_vecShootDirection );

				CEffectData tracerData;
				tracerData.m_vStart = groupInfo.m_vecShootPosition;
				tracerData.m_vOrigin = groupInfo.m_vecShootPosition + info.m_vecShootDirection * 400.0f;
				tracerData.m_fFlags = TRACER_TYPE_WATERBULLET;
				DispatchEffect( "TracerSound", tracerData );
			}
		}
#endif
	}
	else
#endif // !TERROR
	{
#ifdef CLIENT_DLL
		if ( cl_tracers.GetBool() )
		{
			groupInfo.m_pShooter->MakeTracer( groupInfo.m_vecPredictedShootPosition, firstImpact, GetAmmoDef()->TracerType( groupInfo.m_pWeaponInfo->iAmmoType ) );
		}
#endif
	}

#ifdef CLIENT_DLL
	if ( !bNoImpact && !info.m_bTraceIsUnderwater )
	{
		surfacedata_t *surfaceData = physprops->GetSurfaceData( lastImpact.surface.surfaceProps );
		int material = surfaceData->game.material;
		CreateRicochet( lastImpact, info.m_vecShootDirection, groupInfo.m_nDamageType, material );
	}

	if ( info.m_bHitWaterPlane )
	{
		QAngle vecAngles;
		VectorAngles( Vector( 0, 0, 1 ), vecAngles );
		DispatchParticleEffect( g_ImpactWaterParticleIndex, info.m_vecWaterImpact, info.m_vecWaterImpact, vecAngles, NULL, true );

		//Play a sound
		CLocalPlayerFilter filter;

		EmitSound_t ep;
		ep.m_nChannel = CHAN_VOICE;
		ep.m_pSoundName =  "Physics.WaterSplash";
		ep.m_flVolume = 1.0f;
		ep.m_SoundLevel = SNDLVL_NORM;
		ep.m_pOrigin = &info.m_vecWaterImpact;

		C_BaseEntity::EmitSound( filter, SOUND_FROM_WORLD, ep, g_WaterSplashHandle );
	}
#endif
}

#ifdef GAME_DLL
void ComputeInterveningImpacts( const BulletGroupTraceInfo_t &groupInfo, const BulletTraceInfo_t &info, const trace_t &lastImpact )
{
	// Now, try to hit all zombie tongues between the shoot point and the final impact
	if ( info.m_bDoTongueCheck )
	{
		ClipTraceToTongue tongueTest( groupInfo.m_vecShootPosition, lastImpact.endpos );
		ForEachTerrorPlayer( tongueTest );
		if ( ( tongueTest.m_tongue ) && ( tongueTest.m_flTongueDist < TongueBulletRadius.GetFloat() ) )
		{
			float flTotalDistance = tongueTest.m_tonguePos.DistTo( groupInfo.m_vecShootPosition );
			float damage = ComputeDamage( groupInfo.m_pShooter, groupInfo.m_pWeaponInfo, flTotalDistance, CHAR_TEX_FLESH );
			tongueTest.m_tongue->OnTongueShot( groupInfo.m_pShooter, damage, tongueTest.m_tonguePos, info.m_vecShootDirection );
		}
	}

	// Try to hit all triggers between the shoot point and the final impact
	// NOTE: This doesn't take damage distance falloff into account; too bad
	ClearMultiDamage();
	float damage = ComputeDamage( groupInfo.m_pShooter, groupInfo.m_pWeaponInfo, 0.0f );
	CTakeDamageInfo damageInfo( groupInfo.m_pShooter, groupInfo.m_pShooter, damage, groupInfo.m_nDamageType );
	CalculateBulletDamageForce( &damageInfo, groupInfo.m_pWeaponInfo->iAmmoType, info.m_vecShootDirection, lastImpact.endpos );
	damageInfo.SetAmmoType( groupInfo.m_pWeaponInfo->iAmmoType );
	groupInfo.m_pShooter->TraceAttackToTriggers( damageInfo, groupInfo.m_vecShootPosition, lastImpact.endpos, info.m_vecShootDirection );
	ApplyMultiDamage();
}
#endif


static void TraceBullet( const BulletGroupTraceInfo_t &groupInfo, const Vector &vecShootDirection, CTraceFilterSimpleList &filter )
{
	CTraceFilterSimpleList filterLstVictims( COLLISION_GROUP_NONE );
	CTraceFilterChain filterChain( &filter, &filterLstVictims );

	float flMaxDistance = groupInfo.m_pWeaponInfo->m_flRange;
	Vector start = groupInfo.m_vecShootPosition;
	Vector end = groupInfo.m_vecShootPosition + vecShootDirection * flMaxDistance;

	BulletTraceInfo_t info;
	info.m_flDistTravelled			= 0.0f;
	info.m_bTraceIsUnderwater		= groupInfo.m_bStartedUnderwater;

	if ( groupInfo.m_bLevelHasWater )
	{
		trace_t waterTrace;
		CTraceFilterWorldOnly worldFilter;
		UTIL_TraceLine( start, end, ( CONTENTS_WATER|CONTENTS_SLIME ), &worldFilter, &waterTrace );
		info.m_bHitWaterPlane = ( waterTrace.fraction != 1.0f );
		info.m_WaterPlane = waterTrace.plane;
		info.m_vecWaterImpact = waterTrace.endpos;
	}
	else
	{
		info.m_bHitWaterPlane = false;
	}

	info.m_vecShootDirection			= vecShootDirection;
	info.m_vecEndPosition				= end;
	info.m_bDoTongueCheck				= groupInfo.m_bDoTongueCheck;
	info.m_bFirstImpact					= true;
	info.m_bHasHitAnyCombatCharacter	= false;

	trace_t firstImpact, lastImpact;
	firstImpact.startpos = start;
	firstImpact.endpos = end;
	firstImpact.fraction = 1.0f;
	firstImpact.startsolid = firstImpact.allsolid = false;
	firstImpact.m_pEnt = NULL;
	firstImpact.fractionleftsolid = 0.0f;
	lastImpact = firstImpact;

	CBaseCombatCharacter *pLastVictim = NULL;
	CTraceBulletEntityEnumerator hitEnts;
	int nImpactsRemaining = groupInfo.m_pWeaponInfo->GetPenetrationNumLayers();
	if ( groupInfo.m_nDamageType & DMG_EXPLODE_ON_IMPACT )
	{
		nImpactsRemaining = 1;
	}
	#ifdef CLIENT_DLL
	ClientEntityList().QueueDeletes( true );
	#endif
			 
	int nMaxIterations = 16;
	while ( nImpactsRemaining > 0 )
	{
		// Safety catch to prevent hangs owing to infinite loops
		if ( --nMaxIterations <= 0 )
			break;

		Ray_t bullet_ray;
		bullet_ray.Init( start, end );
		hitEnts.Reset();
		hitEnts.PerformMultiTrace( bullet_ray, vecShootDirection, groupInfo.m_nCollisionMask, &filterChain );

		if ( hitEnts.m_traceFinal.startsolid )
			break;

		// Insert an impact into the traces where we hit the world
		int nHitCount = hitEnts.m_traces.Count();
		if ( nHitCount <= 0 )
			break;

		// Decompose the multi-trace
		for ( int iHit = hitEnts.m_traces.FirstInorder(); iHit != hitEnts.m_traces.InvalidIndex(); iHit = hitEnts.m_traces.NextInorder( iHit ) )
		{
			// Safety catch to prevent hangs owing to infinite loops
			// Catching against the tree being in a bogus state
			--nHitCount;
			Assert( nHitCount >= 0 );
			if ( nHitCount < 0 )
				break;

			// Current trace
			info.m_Trace = hitEnts.m_traces.Element( iHit );

			// Save off the last player/NextBot so we don't hit twice.  
			// Don't do this for all ents so we can hit multiple parts of hollow/concave props.
			Assert( !pLastVictim || !info.m_Trace.m_pEnt || ( pLastVictim != info.m_Trace.m_pEnt->MyCombatCharacterPointer() ) );
			pLastVictim = ( info.m_Trace.m_pEnt ) ? info.m_Trace.m_pEnt->MyCombatCharacterPointer() : NULL;
			if ( pLastVictim )
			{
				filterLstVictims.AddEntityToIgnore( pLastVictim );
			}

			// Trace the segment against this hit entity
			bool bImpactOccurred = TraceBulletSegment( groupInfo, info, ( nImpactsRemaining == 1 ), &start );
			if ( bImpactOccurred )
			{
				if ( info.m_bFirstImpact )
				{
					firstImpact = info.m_Trace;
					info.m_bFirstImpact = false;
				}
				lastImpact = info.m_Trace;

				if ( --nImpactsRemaining <= 0 )
					break;
			}

			if ( info.m_flDistTravelled >= groupInfo.m_pWeaponInfo->m_flRange )
			{
				nImpactsRemaining = 0;
				break;
			}
		}
	}
	#ifdef CLIENT_DLL
	ClientEntityList().QueueDeletes( false );
	#endif

#ifdef GAME_DLL
	ComputeInterveningImpacts( groupInfo, info, lastImpact ); 
#endif // GAME_DLL

	CreateBulletTracer( groupInfo, info, firstImpact, lastImpact, info.m_bFirstImpact );
}


//--------------------------------------------------------------------------------------------------------

//--------------------------------------------------------------------------------------------------------

ConVar perf_fire_bullet_single( "perf_fire_bullet_single", "0", FCVAR_REPLICATED );
static ConVar perf_fire_bullet_firstpredictedonly( "perf_fire_bullet_firstpredictedonly", "1", FCVAR_REPLICATED, "Only do effects tracing, etc., first time a CUserCmd is predicted." );

//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::FireBullet( const Vector origin,
							    const QAngle &angles,
							    CSWeaponID weaponID,
							    int additionalSeed )
{
#if defined( CLIENT_DLL )
	// This will save all of the 'tracelines' done in here during a reprediction since this code is all about effects (ammo is removed in the higher level calling code)
	if ( perf_fire_bullet_firstpredictedonly.GetBool() && 
		prediction->InPrediction() && 
		!prediction->IsFirstTimePredicted() )
	{
		return;
	}
#endif

	BulletGroupTraceInfo_t info;
	info.m_pWeaponInfo = CTerrorWeaponInfo::GetWeaponInfo( weaponID );
	if ( !info.m_pWeaponInfo )
		return;

	if( sv_showplayerhitboxes.GetInt() > 0 )
	{
		CBasePlayer *lagPlayer = UTIL_PlayerByIndex( sv_showplayerhitboxes.GetInt() );
		if( lagPlayer )
		{
#ifdef CLIENT_DLL
			lagPlayer->DrawClientHitboxes(4, true);
#else
			lagPlayer->DrawServerHitboxes(4, true);
#endif
		}
	}

	// Compute a new fire angle, based on vecSpread, which is an angle.
	QAngle actualAngles = angles;
	float spreadAmount = 0.0f, spreadDir = 0.0f;
	float sinSpread, cosSpread;
	const QAngle &pelletScatter = info.m_pWeaponInfo->GetPelletScatter();

	CBaseEntity *pUseEntity = GetUseEntity();

#ifdef GAME_DLL
	info.m_nCollisionMask = TERROR_MASK_SHOOT;
	if ( !pUseEntity )
	{
		info.m_nCollisionMask |= CONTENTS_HITBOX;
	}
#else
	info.m_nCollisionMask = TERROR_MASK_SHOOT | CONTENTS_HITBOX;
#endif

	CTraceFilterSimpleList filter( COLLISION_GROUP_NONE );
	filter.AddEntityToIgnore( this );
	if ( CTerrorPlayer *pRevivingPlayer = GetRevivingPlayer() )
	{
		filter.AddEntityToIgnore( pRevivingPlayer );
	}
	if ( pUseEntity )
	{
		filter.AddEntityToIgnore( pUseEntity );
	}

	IgnoreGhosts ignoreGhosts( &filter );
	ForEachTerrorPlayer( ignoreGhosts );

	bool bDoTongueCheck = false;

#ifdef GAME_DLL
	CFindActiveTongues activeTongues;
	ForEachTerrorPlayer( activeTongues );
	bDoTongueCheck = activeTongues.m_bHasActiveTongue;
#endif // GAME_DLL

	// NOTE: The ray origin may be different from the shoot position owing to prediction
	// Use shoot position for muzzle flashes + tracers. Use ray origin for impacts
	info.m_vecShootPosition = origin;
	info.m_bDoTongueCheck = bDoTongueCheck && !IsTongueVictim();
	info.m_vecPredictedShootPosition = Weapon_ShootPosition();
	info.m_pShooter = this;
	info.m_nDamageType = GetAmmoDef()->DamageType( info.m_pWeaponInfo->iAmmoType );
	info.m_flPenetrationPowerSq			= info.m_pWeaponInfo->GetPenetrationPower();		// thickness of a wall that this bullet can penetrate
	info.m_flPenetrationPowerSq			*= info.m_flPenetrationPowerSq;
	info.m_flMaxPenetrationDistanceSq	= info.m_pWeaponInfo->GetPenetrationMaxDistance();	// Distance from shooter beyond which no penetration can occur
	info.m_flMaxPenetrationDistanceSq	*= info.m_flMaxPenetrationDistanceSq;
	info.m_flMaxCharacterPenetrationDistanceSq = Sqr( info.m_pWeaponInfo->GetCharacterPenetrationMaxDistance() );

	if ( info.m_pWeaponInfo->iSlot == WEAPON_SLOT_PRIMARY )
	{
		CTerrorWeapon *pWeapon = GetActiveTerrorWeapon();
		if ( pWeapon )
		{
			if( pWeapon->HasUpgrade( UPGRADE_WEAPON_INCENDIARY_AMMO ) )
			{
				// Incendiary rounds do not penetrate.
				info.m_flPenetrationPowerSq = 0.0f;

				// They do burn, though!
				info.m_nDamageType |= DMG_BURN;
			}

			if( pWeapon->HasUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO ) )
			{
				// Explosive rounds do not penetrate.
				info.m_flPenetrationPowerSq = 0.0f;
				// They push zombies that take any damage and allways cause lots of gore!
				info.m_nDamageType |= ( DMG_DISMEMBER | DMG_BLAST | DMG_EXPLODE_ON_IMPACT );
			}
		}
	}	

	// Knowing about underwaterness is only necessary for client-side effects
	// Therefore use shoot position instead of ray origin
#ifdef CLIENT_DLL
	info.m_bLevelHasWater = engine->DoesLevelContainWater();
	if ( info.m_bLevelHasWater )
	{
		info.m_bStartedUnderwater = ( enginetrace->GetPointContents( info.m_vecPredictedShootPosition, MASK_WATER ) & ( CONTENTS_WATER | CONTENTS_SLIME ) ) ? true : false;
	}
	else
	{
		info.m_bStartedUnderwater = false;
	}
#else
	info.m_bLevelHasWater = false;
	info.m_bStartedUnderwater = false;
#endif

	MDLCACHE_CRITICAL_SECTION();

	int iTotalBullets = info.m_pWeaponInfo->m_iBullets, iBullets = iTotalBullets;
	int iFactor = perf_fire_bullet_single.GetInt();
	if ( iFactor == 1 )
	{
		iBullets = 1;
	}
	else if ( iFactor > 1 )
	{
		iBullets *= iFactor;
	}

	CTerrorWeapon *pWeapon = GetActiveTerrorWeapon();
	if ( pWeapon && pWeapon->HasUpgrade( UPGRADE_WEAPON_EXPLOSIVE_AMMO ) )
	{
		iBullets = iTotalBullets = 1;
	}

	info.m_bSecondaryImpacts = ( iTotalBullets == 1 );

	// Calculate our pitch scale for pellet scatter
	float pitchScale = 1.0f;
	if ( pelletScatter[YAW] != 0.0f && pelletScatter[PITCH] != 0.0f )
	{
		pitchScale = pelletScatter[PITCH] / pelletScatter[YAW];
	}

	Vector vecShootDirection;
	bool bFirstBullet = true;
	for ( ; iBullets -- > 0; )
	{
		++ additionalSeed;

		Assert( pUseEntity == NULL ); // miniguns do their own traces & effects

#ifdef GAME_DLL
		if ( g_Zone.StaticPellets && pelletScatter[YAW] != 0.0f )
		{
			const CShotPattern pattern = g_Zone.ReadShotPattern();
			const int index = iTotalBullets - iBullets - 1 - int( pattern.center );
			if ( index >= 0 )
			{
				const int outer = index - pattern.innerCount;
				const int count = iTotalBullets - int( pattern.center ) - pattern.innerCount;
				spreadAmount = outer < 0 ? pattern.innerRadius : 5.0f;
				spreadDir = DEG2RAD( outer < 0 ? index * pattern.innerDegrees : outer * 360.0f / count );
				SinCos( spreadDir, &sinSpread, &cosSpread );
				actualAngles = angles;
				actualAngles[PITCH] += spreadAmount * sinSpread * pitchScale;
				actualAngles[YAW] += spreadAmount * cosSpread;
			}
		}
		else
#endif
		if ( pelletScatter[YAW] != 0.0f && !bFirstBullet )
		{
			// Calculate our pellet scatter based on yaw scale
			spreadAmount = SharedRandomFloat( "CTerrorPlayer::FireBullet Spread", -pelletScatter[YAW], pelletScatter[YAW], additionalSeed );
			spreadDir = SharedRandomFloat( "CTerrorPlayer::FireBullet SpreadDir", 0.0f, 180.0f, additionalSeed ) * 2.0f * M_PI / 180.0f;

			SinCos( spreadDir, &sinSpread, &cosSpread );
			actualAngles = angles;
			actualAngles[PITCH] += spreadAmount * sinSpread * pitchScale;
			actualAngles[YAW] += spreadAmount * cosSpread;
		}

		AngleVectors( actualAngles, &vecShootDirection );
		TraceBullet( info, vecShootDirection, filter );

		bFirstBullet = false;
	}

#ifdef GAME_DLL
	//All bullets for this shot have now been fired. Update the player reporter to reflect whether we've hit anything and track any headshot.
	if ( ThePlayerReporter )
	{
		ThePlayerReporter->ApplyShotResult( this );
	}
#endif
}

//--------------------------------------------------------------------------------------------------------
