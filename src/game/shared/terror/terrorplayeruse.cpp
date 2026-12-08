// TerrorPlayerUse.cpp
// +use shared code for L4D
// Copyright (c) 2008 Valve Corporation.

#include "cbase.h"

#ifdef CLIENT_DLL
	#include "clientterrorplayer.h"
	#include "debugoverlay_shared.h"
	#include "clientfunctorutils.h"
#else
	#include "terrorplayer.h"
	#include "terrorfunctorutils.h"
#endif

#include "sharedfunctorutils.h"
#include "collisionutils.h"
#include "weapons/firstaidkit.h"
#include "fmtstr.h"

#include "tier0/vprof.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
extern ConVar ZombieUseTolerance;
extern ConVar sv_debug_player_use;
extern float IntervalDistance( float x, float x0, float x1 );

#ifdef CLIENT_DLL
extern ConVar cl_debug_player_use;
#endif

//--------------------------------------------------------------------------------------------------------
UsePriorityType CTerrorPlayer::GetUsePriority( CBaseEntity *pActivator )
{
	if ( IsAlive() && IsIncapacitatedRevivable() )
	{
		return USE_PRIORITY_HIGH;
	}

	if ( IsAlive() && IsOnASurvivorTeam() )
	{
		return USE_PRIORITY_LOW;
	}

	return USE_PRIORITY_NORMAL;
}


//--------------------------------------------------------------------------------------------------------
// can +use incapacitated survivors
int	CTerrorPlayer::ObjectCaps( void )
{
	if ( IsPlayingDeathAnim() )
	{
		return BaseClass::ObjectCaps();
	}

	if ( IsAlive() && IsOnASurvivorTeam() )
	{
		if ( IsIncapacitatedRevivable() )
		{
			return BaseClass::ObjectCaps() | FCAP_CONTINUOUS_USE;
		}
		else
		{
			return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE;
		}
	}

	return BaseClass::ObjectCaps();
}


//--------------------------------------------------------------------------------------------------------
class CUseTraceFilter : public CTraceFilterSimpleListNoGhosts
{
	CTerrorPlayer *m_owner;
	CTerrorWeapon *m_activeWeapon;
public:
	// It does have a base, but we'll never network anything below here..
	DECLARE_CLASS_NOBASE( CTraceFilterSimpleListNoGhosts );

	CUseTraceFilter( CTerrorPlayer *owner, int collisionGroup ) : CTraceFilterSimpleListNoGhosts( collisionGroup )
	{
		m_owner = owner;
		m_activeWeapon = (owner) ? owner->GetActiveTerrorWeapon() : NULL;
	}

	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		if ( CTraceFilterSimpleListNoGhosts::ShouldHitEntity( pHandleEntity, contentsMask ) )
		{
			CTerrorPlayer *player = ToTerrorPlayer( EntityFromEntityHandle( pHandleEntity ) );
			if ( player )
			{
				if ( player->IsGhost() || !player->IsAlive() )
					return false;

				if ( m_owner && m_owner->IsOnASurvivorTeam() && player->IsOnASurvivorTeam() )
				{
					if ( player->IsIncapacitatedRevivable() )
					{
						return !player->IsBeingRevived() || player->GetRevivingPlayer() == m_owner;
					}

					if ( m_activeWeapon && 
						(m_activeWeapon->GetWeaponID() == WEAPON_PAIN_PILLS || 
						 m_activeWeapon->GetWeaponID() == WEAPON_FIRST_AID_KIT || 
						 m_activeWeapon->GetWeaponID() == WEAPON_ADRENALINE ))
					{
						return true;
					}
				}

				return false;
			}

			return true;
		}

		return false;
	}
};


//--------------------------------------------------------------------------------------------------------
typedef CBaseEntity * EntityPointer;
static int EntityEntindexCompare( const EntityPointer *a, const EntityPointer *b )
{
	return (*a)->entindex() < (*b)->entindex();
}


//--------------------------------------------------------------------------------------------------------
typedef IHandleEntity * IHandleEntityPointer;
static int IHandleEntityEntindexCompare( const IHandleEntityPointer *a, const IHandleEntityPointer *b )
{
	const CBaseEntity *pA = EntityFromEntityHandle( *a );
	const CBaseEntity *pB = EntityFromEntityHandle( *b );
	return pA->entindex() < pB->entindex();
}


//--------------------------------------------------------------------------------------------------------
bool g_DebugFindUseEntity = true;	// allow us to specifically enable/disable debugging to only debug a troublesome call (defaults on always)


//--------------------------------------------------------------------------------------------------------
CBaseEntity *CTerrorPlayer::FindUseEntity( float flUseRange, float flPreferredUseRange, float flTolerance, bool *pInPreferredRange, bool bPreferPlayerInteractions )
{
	if ( ( flPreferredUseRange <= 0.0f ) || ( flPreferredUseRange > flUseRange ) )
	{
		flPreferredUseRange = flUseRange;
	}

	if ( flTolerance <= 0.f )
	{	
		CTerrorWeapon *weapon = GetActiveTerrorWeapon();
		if ( weapon && weapon->IsDroppedWhenHolstered() )
		{
			flTolerance = 0.98f;	// Tighten the use cone if they're holding something they'll drop
		}
		else
		{
			flTolerance = ZombieUseTolerance.GetFloat();
		}
	}

	if ( pInPreferredRange )
	{
		*pInPreferredRange = false;
	}

	// Don't use things if we're healing ourself
	if ( IsPerformingAction() )
	{
		return NULL;
	}
	
	// Don't allow pick up gascans, etc. while on the ladder.
	if ( GetMoveType() == MOVETYPE_LADDER )
		return NULL;

	// Don't use things if we're under attack by specials
	if ( IsDominatedBySpecialInfected() )
		return NULL;

	if ( IsGettingUp() )
		return NULL;

	if ( GetPlayerAnimState()->IsPounded() )
		return NULL;

	// Don't use things if we're involved in a revive
	if ( IsRevivingSomeone() || IsBeingRevived() )
	{
		if ( pInPreferredRange )
		{
			*pInPreferredRange = GetReviveTarget() != NULL;
		}
		return GetReviveTarget();
	}

	if ( IsDraggingSomeone() )
	{
		if ( pInPreferredRange )
		{
			*pInPreferredRange = m_dragTarget.Get() != NULL;
		}
		return m_dragTarget.Get();
	}

	// Non-incap players can only be used (healed) at close range
	const float flPlayerUseRangeSqr = 96 * 96;

	CBaseEntity *entity = NULL;
	Vector forward, up, useForward, usePreferredForward;
	EyeVectors( &forward, NULL, &up );
	VectorMultiply( forward, flPreferredUseRange, usePreferredForward );
	VectorMultiply( forward, flUseRange, useForward );

	trace_t tr;
	// Search for objects in a sphere (tests for entities that are not solid, yet still useable)
	Vector searchTraceCenter = EyePosition();	// view comes from EyePosition when tracing, calculating dot products etc
	Vector searchCenter;	// view centers on origin when doing range checks so looking around doesn't make ents pop into/out of range
	EyePositionZOnly( &searchCenter );

	int useableContents = MASK_SOLID_BRUSHONLY | MASK_OPAQUE_AND_NPCS | CONTENTS_IGNORE_NODRAW_OPAQUE;

	CUseTraceFilter occlusionFilter( this, COLLISION_GROUP_INTERACTIVE );
	occlusionFilter.AddEntityToIgnore( this );
	UTIL_TraceLine( searchTraceCenter, searchTraceCenter + useForward, useableContents, &occlusionFilter, &tr );

	CBaseEntity *pNearest = NULL;
	float nearestDot = CONE_90_DEGREES;
	bool bNearestInPreferredRange = false;
	UsePriorityType nearestPriority = USE_PRIORITY_LOW;

#ifdef CLIENT_DLL
	bool isDebugging = g_DebugFindUseEntity && cl_debug_player_use.GetInt() == entindex();
#else
	bool isDebugging = g_DebugFindUseEntity && sv_debug_player_use.GetInt() == entindex();
#endif
	const float debugDuration = 0.5f;

#ifdef CLIENT_DLL
	if ( isDebugging )
	{
		NDebugOverlay::Sphere( searchCenter, vec3_angle, flUseRange, 255, 255, 0, 32, false, debugDuration );
	}
#endif

	if( isDebugging )
	{
		Msg("\n");
	}

	// try the hit entity if there is one, or the ground entity if there isn't.
	CBaseEntity *pObject = tr.m_pEnt;
	float flUseRangeSqr = flUseRange * flUseRange;
	float flPreferredUseRangeSqr = flPreferredUseRange * flPreferredUseRange;
	if ( pObject && IsUseableEntity( pObject, 0 ) )
	{
		Vector delta = tr.endpos - tr.startpos;
		float centerZ = CollisionProp()->WorldSpaceCenter().z;
		delta.z = IntervalDistance( tr.endpos.z, centerZ + CollisionProp()->OBBMins().z, centerZ + CollisionProp()->OBBMaxs().z );

		// Range check; the EntitySphereQuery only returns things that are 
		// roughly within the sphere and we want +use code to respond accurately.
		// NOTE: This is a more expensive distance check, but we need to make it
		// consistent with the one used in the range check below
		float flDistSqr = pObject->CollisionProp()->CalcSqrDistanceFromPoint( searchCenter );
		if ( flDistSqr < flUseRangeSqr )
		{
			bool inRange = true;
			float flObjectPreferredUseRangeSqr = flPreferredUseRangeSqr;
			CTerrorPlayer *pPlayer = ToTerrorPlayer(pObject);
			if ( pPlayer && !pPlayer->IsIncapacitatedRevivable() )
			{
				if ( flUseRange == PLAYER_USE_RADIUS && flDistSqr > flPlayerUseRangeSqr )
				{
					inRange = false;
				}
				flObjectPreferredUseRangeSqr = flPlayerUseRangeSqr;
			}

			if ( inRange )
			{
#ifdef GAME_DLL
				if ( isDebugging )
				{
					NDebugOverlay::Line( searchCenter, tr.endpos, 0, 255, 0, true, debugDuration );
					NDebugOverlay::Cross3D( tr.endpos, 16, 0, 255, 0, true, debugDuration );

					Msg( "Trace using: %s\n", pObject ? pObject->GetDebugName() : "no usable entity found" );
				}
#endif

				pNearest = pObject;
				nearestDot = 1.0f;
				nearestPriority = (pPlayer && bPreferPlayerInteractions) ? USE_PRIORITY_HIGH : pObject->GetUsePriority( this );
				bNearestInPreferredRange = ( flPreferredUseRange == flUseRange ) || ( flDistSqr <= flObjectPreferredUseRangeSqr );
			}
		}
	}

	CBaseEntity *pFoundByTrace = pObject;

	// Make a list of potential usable entities, so we can ignore them when 
	// computing visibility to higher-priority usable items that are hidden 
	// behind them.  This helps us pick up weapons and ammo when a teammate 
	// is standing on them.
	CUtlVectorFixedGrowable< CBaseEntity *, 256 > useableEntities;
	CUtlVectorFixedGrowable< IHandleEntity *, 256 > lowPriorityEntities;

#ifdef GAME_DLL
	for ( CEntitySphereQuery sphere( searchCenter, flUseRange + 32.0f ); ( pObject = sphere.GetCurrentEntity() ) != NULL; sphere.NextEntity() )
	{
		if ( !pObject || pObject == this || pNearest == pObject )
			continue;

		if ( !IsUseableEntity( pObject, 0 ) )
			continue;

		useableEntities.AddToTail( pObject );

		// don't look through incaps etc
		if ( pObject->GetUsePriority( this ) == USE_PRIORITY_HIGH )
			continue;

		lowPriorityEntities.AddToTail( pObject );
	}
#else
	float flPotentialUseRangeSqr = Square( flUseRange + 32.0f );
	for ( int i = 0; i < gm_UsableObjects.Count(); i++ )
	{
		pObject = gm_UsableObjects[i];
		if ( !pObject || pObject == this || pNearest == pObject )
			continue;

		if ( isDebugging )
		{
			Vector mins, maxs;
			pObject->CollisionProp()->WorldSpaceAABB( &mins, &maxs );
			NDebugOverlay::Box( vec3_origin, mins, maxs, 0, 0, 255, 20, NDEBUG_PERSIST_TILL_NEXT_SERVER );
		}

		// We need to get the object's closest point to do this well - large objects can have
		// an origin well outside our use range but still be usable.
		float distanceToObjectSqr = pObject->CollisionProp()->CalcSqrDistanceFromPoint( searchCenter );
		if ( distanceToObjectSqr > flPotentialUseRangeSqr )
			continue;

		if ( !IsUseableEntity( pObject, 0 ) )
			continue;

		useableEntities.AddToTail( pObject );

		// don't look through incaps etc
		if ( pObject->GetUsePriority( this ) == USE_PRIORITY_HIGH )
			continue;

		lowPriorityEntities.AddToTail( pObject );
	}
#endif

	useableEntities.Sort( EntityEntindexCompare );
	lowPriorityEntities.Sort( IHandleEntityEntindexCompare );

	int nCount = lowPriorityEntities.Count();
	if ( nCount > 0 )
	{
		occlusionFilter.AddEntitiesToIgnore( nCount, lowPriorityEntities.Base() );
	}

	nCount = useableEntities.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		pObject = useableEntities[i];
		if ( isDebugging )
		{
			Msg( "entity %d(%s) at %f %f %f\n", pObject->entindex(), pObject->GetDebugName(), pObject->GetAbsOrigin().x, pObject->GetAbsOrigin().y, pObject->GetAbsOrigin().z );
		}

		// skip lower-priority objects
		UsePriorityType objectPriority = (pObject->IsPlayer() && bPreferPlayerInteractions) ? USE_PRIORITY_HIGH : pObject->GetUsePriority( this );
		if ( objectPriority < nearestPriority )
			continue;

		// Range check; the EntitySphereQuery only returns things that are 
		// roughly within the sphere and we want +use code to respond accurately.
		float flDistSqr = pObject->CollisionProp()->CalcSqrDistanceFromPoint( searchCenter );

		if ( isDebugging )
		{
			Vector localClosestPt;
			pObject->CollisionProp()->CalcNearestPoint( searchCenter, &localClosestPt );
			{
				CFmtStr str( "%d: %f", pObject->entindex(), sqrt( flDistSqr ) );
				NDebugOverlay::Text( localClosestPt, str.Access(), true, debugDuration );
			}
		}

		if ( flDistSqr > flUseRangeSqr )
			continue;

		// Pick stuff in preferred range first
		bool bInPreferredRange = ( flPreferredUseRange == flUseRange ) || ( flDistSqr <= flPreferredUseRangeSqr );
		if ( bNearestInPreferredRange && !bInPreferredRange )
			continue;

		if ( pObject->IsPlayer() )
		{
			if ( flUseRange == PLAYER_USE_RADIUS && flDistSqr > flPlayerUseRangeSqr )
				continue;
		}

		// estimate trigger bloat
		Vector objMins, objMaxs;
		pObject->CollisionProp()->WorldSpaceAABB( &objMins, &objMaxs );

		Vector triggerMins, triggerMaxs;
		pObject->CollisionProp()->WorldSpaceTriggerBounds( &triggerMins, &triggerMaxs );
		float triggerBloat = triggerMaxs.x - objMaxs.x;

		// see if it's more roughly in front of the player than previous guess
		Vector point;
		Vector testPos;
		trace_t trAABBPoint;
		const Vector &vecForwardTest = bInPreferredRange ? usePreferredForward : useForward;
		bool isTestPosValid = false;
		if ( pObject->GetSolid() == SOLID_OBB )
		{
			const matrix3x4_t &matOBBToWorld = pObject->CollisionProp()->CollisionToWorldTransform();
			const Vector &obbMins = pObject->CollisionProp()->OBBMins();
			const Vector &obbMaxs = pObject->CollisionProp()->OBBMaxs();
			if ( IntersectRayWithOBB( searchTraceCenter, vecForwardTest, matOBBToWorld, obbMins, obbMaxs, 0.0f, &trAABBPoint ) )
			{
				VectorTransform( trAABBPoint.endpos, matOBBToWorld, testPos );
				isTestPosValid = true;
			}
			else
			{
				// OBB gets funky if you're not looking right at it
				continue;
			}
		}
		else
		{
			if ( IntersectRayWithBox( searchTraceCenter, vecForwardTest, objMins, objMaxs, 1.0f, &trAABBPoint ) )
			{
				testPos = trAABBPoint.endpos;
				isTestPosValid = true;
			}
		}

		if ( !isTestPosValid )
		{
			Vector end;
			VectorMA( searchTraceCenter, 0.5f, vecForwardTest, end );
			CalcClosestPointOnLineSegment( pObject->WorldSpaceCenter(), searchTraceCenter, end, testPos );
		}

		if ( triggerBloat > 0.0f )
		{
			// bloat testPos
			Vector bloatDir = searchTraceCenter - testPos;
			float distToEye = bloatDir.NormalizeInPlace();

			triggerBloat = MIN( triggerBloat, distToEye - 1 );
			if ( triggerBloat > 0.0f )
			{
				bloatDir.z = MAX( bloatDir.z, 0 ); // don't bloat through floors
				testPos += triggerBloat * bloatDir;
			}
		}

		pObject->CollisionProp()->CalcNearestPoint( testPos, &point );	// TERROR: mucking with the near point

		if ( triggerBloat > 0.0f )
		{
			// bloat point
			Vector bloatDir = searchTraceCenter - point;
			float distToEye = bloatDir.NormalizeInPlace();

			triggerBloat = MIN( triggerBloat, distToEye - 1 );
			if ( triggerBloat > 0.0f )
			{
				bloatDir.z = MAX( bloatDir.z, 0 ); // don't bloat through floors
				point += triggerBloat * bloatDir;
			}
		}

		if ( isDebugging )
		{
#ifdef GAME_DLL
			NDebugOverlay::Cross3D( testPos, 5, 0, 255, 0, true, debugDuration );
			NDebugOverlay::Cross3D( point, 5, 0, 0, 255, true, debugDuration );
#else
			NDebugOverlay::Cross3D( testPos, 5, 255, 255, 0, true, debugDuration );
			NDebugOverlay::Cross3D( point, 5, 255, 0, 255, true, debugDuration );
#endif
		}

		Vector dir;
		VectorSubtract( point, searchTraceCenter, dir );
		VectorNormalize(dir);
		float dot = DotProduct( dir, forward );

		// Need to be looking at the object more or less
		if ( dot < flTolerance )
			continue;

		// Take it if it's the same priority + higher dot, OR a higher-priority object
		// Skip this check if it's in the perferred range, but the nearest isn't.
		if ( bNearestInPreferredRange || !bInPreferredRange )
		{
			if ( dot <= nearestDot && objectPriority <= nearestPriority )
				continue;
		}

		// Since this has purely been a radius search to this point, we now
		// make sure the object isn't behind glass or a grate.
		trace_t trCheckOccluded;
		UTIL_TraceLine( searchTraceCenter, point, useableContents, &occlusionFilter, &trCheckOccluded );

		if ( trCheckOccluded.fraction == 1.0 || trCheckOccluded.m_pEnt == pObject )
		{
			pNearest = pObject;
			nearestDot = dot;
			nearestPriority = objectPriority;
			bNearestInPreferredRange = bInPreferredRange;
		}
		else	// TERROR: point may be underground now, so look at the center of the object too
		{
			UTIL_TraceLine( searchTraceCenter, pObject->WorldSpaceCenter(), useableContents, &occlusionFilter, &trCheckOccluded );
			if ( trCheckOccluded.fraction == 1.0 || trCheckOccluded.m_pEnt == pObject )
			{
				pNearest = pObject;
				nearestDot = dot;
				nearestPriority = objectPriority;
				bNearestInPreferredRange = bInPreferredRange;
			}
		}
	}

	if ( isDebugging )
	{
		if ( !pNearest )
		{
			NDebugOverlay::Line( searchCenter, tr.endpos, 255, 0, 0, true, debugDuration );
			NDebugOverlay::Cross3D( tr.endpos, 16, 255, 0, 0, true, debugDuration );
		}
		else if ( pNearest == pFoundByTrace )
		{
			NDebugOverlay::Line( searchCenter, tr.endpos, 0, 255, 0, true, debugDuration );
			NDebugOverlay::Cross3D( tr.endpos, 16, 0, 255, 0, true, debugDuration );
		}
		else
		{
			NDebugOverlay::Box( pNearest->WorldSpaceCenter(), Vector(-8, -8, -8), Vector(8, 8, 8), 0, 255, 0, true, debugDuration );
		}
	}

	if ( isDebugging )
	{
		if ( pNearest )
		{
			Msg( "Radial using: %d(%s) at %f %f %f\n", pNearest->entindex(), pNearest->GetDebugName(), pNearest->GetAbsOrigin().x, pNearest->GetAbsOrigin().y, pNearest->GetAbsOrigin().z );
		}
		else
		{
			Msg( "Radial using: no usable entity found\n" );
		}
	}

	entity = pNearest;

	if ( !entity )
	{
		float bestDot = 0.85f;
		if ( IsX360() 
#ifdef GAME_DLL
			|| engine->IsDedicatedServerForXbox() 
#endif
			)
		{
			// Provide the 360 with a wider forward use cone to make it 
			// easier to pick up items.(sjb)
			bestDot = 0.70f;
		}

		for ( int i=1; i<=gpGlobals->maxClients; ++i )
		{
			CTerrorPlayer *incap = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
			if ( !incap || incap == this || !incap->IsIncapacitatedRevivable() || !incap->IsOnASurvivorTeam() )
				continue;

			Vector incapPos = incap->GetAbsOrigin();
			if ( incap->IsHangingFromLedge() && GetAbsOrigin().z > incapPos.z )
			{
				incapPos.z += VEC_VIEW.z;
			}
			Vector vecLOS = incapPos - EyePosition();

			const float incapUseDistance = PLAYER_INCAP_USE_RADIUS;
			if ( vecLOS.LengthSqr() >= (incapUseDistance * incapUseDistance) )
			{
				//NDebugOverlay::Cross3D( incapPos, 5, 255, 0, 0, true, 100.0f );
				continue;
			}

			vecLOS.NormalizeInPlace();
			float dot = forward.Dot( vecLOS );
			if ( dot <= bestDot )
			{
				//NDebugOverlay::Cross3D( incapPos, 5, 0, 0, 255, true, 100.0f );
				continue;
			}

			trace_t result;
			CTraceFilterNoNPCsOrPlayer traceFilter( NULL, COLLISION_GROUP_NONE );
			UTIL_TraceLine( incapPos, EyePosition(), useableContents, &traceFilter, &result );
			if ( result.fraction == 1.0f )
			{
				bestDot = dot;
				entity = incap;
				bNearestInPreferredRange = true;
			}
			else
			{
				//NDebugOverlay::Cross3D( incapPos, 5, 0, 255, 0, true, 100.0f );
			}
		}
	}

	if ( pInPreferredRange )
	{
		*pInPreferredRange = bNearestInPreferredRange;
	}

	return entity;
}


//--------------------------------------------------------------------------------------------------------
