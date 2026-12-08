// LedgeGrab.cpp
// Copyright (c) 2008 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "ledgegrab.h"
#include "terrorgamemovement.h"
#include "debugoverlay_shared.h"
#include "terrorfunctorutils.h"
#include "movevars_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define DEBUG_LEDGE_GRAB 0

//--------------------------------------------------------------------------------------------------------
ConVar ZombieDebugLedges( "z_debug_ledges", "0", FCVAR_CHEAT );
ConVar ZombieDebugFallingDamage( "z_debug_falling_damage", "0", FCVAR_CHEAT );
ConVar ZombieGrabLedgesSolo( "z_grab_ledges_solo", "0", FCVAR_CHEAT, "For testing - grab ledges even if you're the last survivor" );
ConVar ZombieGrabForce( "z_grab_force", "0", FCVAR_CHEAT, "For testing - always grab ledges regardless of estimated falling damage" );
extern ConVar SurvivorIncapacitatedMaxFallDamage;


//--------------------------------------------------------------------------------------------------------
// returns estimated damage that the player will take from falling
float CTerrorGameMovement::EstimateFallingDamage( void )
{
	if ( !m_terrorPlayer )
		return 0.0f;

	return m_terrorPlayer->EstimateFallingDamage();
}


//--------------------------------------------------------------------------------------------------------
float CTerrorPlayer::EstimateFallingDamage( void )
{
	if ( !IsAlive() )
		return 0.0f;

	// we're on the ground or we grabbed a ladder or we are hanging from a tongue, so give up on grabbing a ledge.
	if ( GetGroundEntity() != NULL || GetMoveType() == MOVETYPE_LADDER )
		return 0.0f;

	if ( ZombieGrabForce.GetBool() )
	{
		return 9999999.0f;
	}

	const float TraceInterval = 0.1f;

	const Vector hullMins = GetPlayerMins();
	const Vector hullMaxs = GetPlayerMaxs();

	Vector start = GetAbsOrigin();
	// Only extrapolate using half our velocity -- this better approximates the fall
	Vector velocity = GetAbsVelocity() * 0.50f;
	trace_t result;

	float gravity = sv_gravity.GetFloat() * TraceInterval;
	if ( GetGravity() )
		gravity *= GetGravity();

	float dangerousFallDamage = SurvivorIncapacitatedMaxFallDamage.GetInt() + 50;	// outright killing damage + fudge factor

	CTraceFilterNoNPCsOrPlayer traceFilter( this, COLLISION_GROUP_PLAYER_MOVEMENT );
	const int mask = IsASurvivorTeam( GetTeamNumber() ) ? (MASK_SURVIVORSOLID | CONTENTS_SURVIVOR) : (MASK_ZOMBIESOLID | CONTENTS_ZOMBIE);

	const int MaxIterations = 30;  // safety to prevent infinite loops
	int iterations = 0;

	float fallingDamage = 0.0f;
	while ( fallingDamage < dangerousFallDamage && iterations < MaxIterations )
	{
		++iterations;

		Vector end = start + velocity * TraceInterval;

		UTIL_TraceHull( start, end, hullMins, hullMaxs, mask, &traceFilter, &result );
		if ( result.allsolid || result.startsolid )
			return 0.0f;

		if ( result.fraction < 1.0f )
		{
			// we hit ground!  Bleed off excess speed.
			if ( result.plane.normal.z > 0.7f )
			{
				velocity.z += gravity * ( 1.0f - result.fraction ) * 0.5f;
			}
		}

		fallingDamage = FallingDamageForSpeed( (-velocity.z) - PLAYER_MAX_SAFE_FALL_SPEED );
		fallingDamage = MAX( 0.0f, fallingDamage );	// going upward means negative damage.  avoid this silliness.

		if ( ZombieDebugFallingDamage.GetBool() )
		{
			const float DebugDuration = 30.0f;
			float fallColorPercent = clamp( fallingDamage, 0, 100 ) * 0.01f;
			debugoverlay->AddLineOverlay( result.startpos, result.endpos, 255 * fallColorPercent, 255 * ( 1 - fallColorPercent ), 0, true, DebugDuration );
		}

		if ( result.fraction < 1.0f )
		{
			// we hit something!
			if ( result.plane.normal.z > 0.7f )
			{
				if ( ZombieDebugFallingDamage.GetBool() )
				{
					DevMsg( "Flat ground, %f damage, %d iterations\n", fallingDamage, iterations );
				}

				return fallingDamage;
			}
			else
			{
				// bounce off of steep slopes

				if ( velocity.AsVector2D().IsZero() )
				{
					Vector planeRight = result.plane.normal.Cross( Vector( 0, 0, 1 ) );
					Vector planeDown = planeRight.Cross( result.plane.normal );
					float speed = velocity.NormalizeInPlace();
					velocity = -planeDown * speed;
				}
				else
				{
					// NOTE: A backoff of 1.5f is a damped reflection
					Vector reflection;
					PhysicsClipVelocity( velocity, result.plane.normal, reflection, 1.5f );

					if ( velocity.AsVector2D().Dot( reflection.AsVector2D() ) <= 0.0f )
					{
						if ( reflection.z <= velocity.z )
						{
							velocity = Vector( 0, 0, reflection.z );
						}
						else
						{
							velocity = Vector( 0, 0, velocity.z );
						}
					}
					else
					{
						velocity = reflection;
					}
				}
				start = result.endpos;
			}
		}
		else
		{
			start = result.endpos;
			velocity.z -= gravity;
		}
	}

	if ( ZombieDebugFallingDamage.GetBool() )
	{
		DevMsg( "Too many traces, %f damage, %d iterations\n", fallingDamage, iterations );
	}

	return fallingDamage;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameMovement::CheckForLedges( void )
{
	if ( !m_terrorPlayer )
		return;

	if ( !player->IsAlive() )
		return;

	// we're on the ground or we grabbed a ladder or we are hanging from a tongue, so give up on grabbing a ledge.
	if ( player->GetGroundEntity() != NULL || player->GetMoveType() == MOVETYPE_LADDER )
	{
		m_terrorPlayer->ClearGrabTarget();
		return;
	}

	// Allow smoker victims to grab ledges, but other kinds of badness (pounce etc) prevent ledge grabs
	if ( !m_terrorPlayer->IsAbleToMove() && !m_terrorPlayer->IsTongueVictim() )
	{
		m_terrorPlayer->ClearGrabTarget();
		return;
	}

	if ( player->GetMoveType() == MOVETYPE_NOCLIP )
	{
		m_terrorPlayer->ClearGrabTarget();
		return;
	}

	m_grabType = m_terrorPlayer->IsOnASurvivorTeam() ? GRAB_ALL : GRAB_LADDERS;

	/*
	float dangerousFallingDamage = ((int)((m_terrorPlayer->GetHealth() + m_terrorPlayer->GetHealthBuffer()))) * 0.95f;
	dangerousFallingDamage = max( 1.0f, dangerousFallingDamage ); // don't let 1 health players grab when they wouldn't take *any* damage
	*/
	const float dangerousFallingDamage = 95.0f; // for simplicity, only grab if it would incap a healthy survivor

	float potentialFallingDamage = EstimateFallingDamage();
	if ( potentialFallingDamage < dangerousFallingDamage )
	{
		m_terrorPlayer->ClearGrabTarget();
		m_grabType = GRAB_LADDERS;
	}

	if ( potentialFallingDamage < 1 )
	{
		m_terrorPlayer->ClearGrabTarget();
		return;
	}

	// If we just left a ladder, don't grab to give us time to get our feet on the ground
	if ( m_terrorPlayer->GetTimeSinceLastOnLadder() < 1.0f )
	{
		m_terrorPlayer->ClearGrabTarget();
		return;
	}

	if ( m_grabType != GRAB_LADDERS && player->GetTeamNumber() == TEAM_SURVIVOR )
	{
		// don't grab ledges if we're the last one alive.  Nobody would come to rescue us.
		LiveSurvivorCounter survivors( LiveSurvivorCounter::SKIP_INCAPACITATED );
		ForEachPlayer( survivors );
		if ( survivors.GetCount() <= 1 && !ZombieGrabLedgesSolo.GetBool() )
		{
			m_terrorPlayer->ClearGrabTarget();
			m_grabType = GRAB_LADDERS;
		}
	}

	// We've already determined we're going to take enough damage to warrant grabbing on, so if we see a ladder/ledge, grab it immediately

	m_terrorPlayer->ClearGrabTarget();

	if ( !m_terrorPlayer->IsOnASurvivorTeam() && !m_terrorPlayer->IsA( ZOMBIE_BOOMER ) )
		return;	// Infected don't even grab ladders

	CUtlVector< Vector > testDirections;

	Vector dir;
	QAngle angles( vec3_angle );

	// Check cardinal directions
	testDirections.AddToTail( Vector( 1, 0, 0 ) );
	testDirections.AddToTail( Vector( -1, 0, 0 ) );
	testDirections.AddToTail( Vector( 0, 1, 0 ) );
	testDirections.AddToTail( Vector( 0, -1, 0 ) );

	// Check front/back/sides also
	angles[YAW] = AngleNormalizePositive( mv->m_vecAngles[YAW] );
	AngleVectors( angles, &dir );
	testDirections.AddToTail( dir );

	angles[YAW] = AngleNormalizePositive( mv->m_vecAngles[YAW] + 90 );
	AngleVectors( angles, &dir );
	testDirections.AddToTail( dir );

	angles[YAW] = AngleNormalizePositive( mv->m_vecAngles[YAW] + 180 );
	AngleVectors( angles, &dir );
	testDirections.AddToTail( dir );

	angles[YAW] = AngleNormalizePositive( mv->m_vecAngles[YAW] + 270 );
	AngleVectors( angles, &dir );
	testDirections.AddToTail( dir );

	Vector mins( GetPlayerMins() );
	Vector maxs( GetPlayerMaxs() );
	int solidMask = PlayerSolidMask();
	int ladderMask = LadderMask();
	CTraceFilterNoNPCsOrPlayer traceFilter( player, COLLISION_GROUP_PLAYER_MOVEMENT );
	trace_t result;

	const float GrabDistance = 64.0f;

	// Test for ladders first
	Vector start( mv->GetAbsOrigin() );
	if ( (mv->m_nButtons & IN_JUMP) == 0 )
	{
		if ( ZombieDebugLedges.GetInt() < 0 )
		{
			ZombieDebugLedges.SetValue( ZombieDebugLedges.GetInt() + 1 );
		}

		for ( int i=0; i<testDirections.Count(); ++i )
		{
			Vector end( start + testDirections[i] * GrabDistance );
			GameMovementTraceHull( start, end, mins, maxs, solidMask, &traceFilter, &result );

			bool foundLadder = OnLadder( result );
			if ( !foundLadder )
			{
				end = result.endpos + testDirections[i] * 2; // only step a few inches into the clipbrush
				if ( FStrEq( result.surface.name, "TOOLS/TOOLSCLIP" ) || FStrEq( result.surface.name, "TOOLS/TOOLSPLAYERCLIP" ) )
				{
					// We hit a non-ladder.  If it's a clipbrush, try again to see if we'd hit a ladder.
					GameMovementTraceHull( start, end, mins, maxs, ladderMask, &traceFilter, &result );
					foundLadder = OnLadder( result );
				}
			}

			if ( foundLadder )
			{
				player->SetMoveType( MOVETYPE_LADDER );
				player->SetMoveCollide( MOVECOLLIDE_DEFAULT );

				player->SetLadderNormal( result.plane.normal );
				player->m_ladderSurfaceProps = result.surface.surfaceProps;
				mv->m_vecVelocity.Init();
				mv->SetAbsOrigin( result.endpos );
				return;
			}
		}


		// Test for ledges only if we didn't find a ladder
		if ( m_grabType != GRAB_LADDERS )
		{
			for ( int i=0; i<testDirections.Count(); ++i )
			{
				const float InitialDrop = 40.0f;
				Vector dir( testDirections[i] );
				dir.z = mv->m_vecVelocity.z;
				LedgeGrabType grabType = CheckForLedge( dir, InitialDrop, GrabDistance );

				if ( grabType == LEDGE_FOUND )
				{
					/* Uncomment this to re-try successful grabs, and do debug drawing.  Good for diagnosing grabs that shouldn't have happened.
					ZombieDebugLedges.SetValue( 1 );
					CheckForLedge( dir, InitialDrop, GrabDistance );
					ZombieDebugLedges.SetValue( 0 );
					*/
					m_terrorPlayer->OnLedgeGrabbed( mv->GetAbsOrigin() );
					return;
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
static bool IsAbleToGrabEntity( CBaseEntity *entity )
{
	if ( !entity )
		return true;

	// Don't grab a character!
	if ( entity->MyCombatCharacterPointer() )
		return false;

	// Make sure we don't grab onto something that could move/break
	if ( entity->ClassMatches( "func_door*" ) )
		return false;

	if ( entity->ClassMatches( "prop_door*" ) )
		return false;

	if ( entity->ClassMatches( "prop_dynamic*" ) )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
CTerrorGameMovement::LedgeGrabType CTerrorGameMovement::CheckForLedge( const Vector& ledgeDir, float dropDistance, float grabHorizontalReach )
{
	int i;
	if ( !m_terrorPlayer->IsOnASurvivorTeam() && !m_terrorPlayer->IsA( ZOMBIE_BOOMER ) )
		return LEDGE_NOT_FOUND;	// Infected don't even grab ladders

	const float FallSpeedCutoff = -400.0f;
	if ( ledgeDir.z < FallSpeedCutoff )
		return LEDGE_NOT_FOUND;

	// If we're not moving in 2D, don't bother to reach back (don't know where to reach)
	Vector vel2D = ledgeDir;
	vel2D.z = 0.0f;
	if ( vel2D.IsZero() )
		return LEDGE_NOT_FOUND;

	vel2D.NormalizeInPlace();

	const float debugDuration = 1000.0f;
	if ( ZombieDebugLedges.GetBool() )
	{
		NDebugOverlay::HorzArrow( mv->GetAbsOrigin(), mv->GetAbsOrigin() + vel2D * 100, 1, 0, 0, 255, 255, true, debugDuration );
	}
	const Vector &mins = VEC_DUCK_HULL_MIN;
	const Vector &maxs = VEC_DUCK_HULL_MAX;

	trace_t trace;
	Vector start, end;
	CTraceFilterNoNPCsOrPlayer traceFilter( player, COLLISION_GROUP_PLAYER_MOVEMENT );

	// See if there is open space in the grab direction.  don't try to grab if so.
	start = mv->GetAbsOrigin();
	end = start - vel2D * grabHorizontalReach;
	// standing bbox
	GameMovementTraceHull( start, end, VEC_HULL_MIN, VEC_HULL_MAX, PlayerSolidMask(), &traceFilter, &trace );
	if ( trace.startsolid || trace.fraction == 1.0f )
	{
		// Open space directly in front, so don't grab yet
		if ( ZombieDebugLedges.GetBool() )
		{
			NDebugOverlay::HorzArrow( start, end, 2, 255, 0, 0, 20, true, debugDuration );
		}
		return LEDGE_NOT_FOUND;
	}

	// Trace down a bit
	start = mv->GetAbsOrigin();
	end = mv->GetAbsOrigin() - Vector( 0, 0, dropDistance );
	// standing bbox
	GameMovementTraceHull( start, end, VEC_HULL_MIN, VEC_HULL_MAX, PlayerSolidMask(), &traceFilter, &trace );
	if ( trace.startsolid || trace.fraction < 1.0f )
	{
		// can't trace down, so there's no dropoff we need to grab a ledge to save ourselves from.
#if DEBUG_LEDGE_GRAB
		NDebugOverlay::SweptBox( trace.startpos, trace.endpos, GetPlayerMins(), GetPlayerMaxs(), vec3_angle, 255, 0, 0, 100, debugDuration );
#endif
		return LEDGE_NOT_FOUND;
	}

	Vector landingPos = trace.endpos;

	// Trace back along our 2d vel
	const int ReachBackTries = 3;
	for ( i=0; i<ReachBackTries; ++i )
	{
		start = mv->GetAbsOrigin();
		end = start - vel2D * grabHorizontalReach;
		end.z -= dropDistance * i;
		// standing bbox
		GameMovementTraceHull( start, end, VEC_HULL_MIN, VEC_HULL_MAX, PlayerSolidMask(), &traceFilter, &trace );
		if ( !trace.startsolid && trace.fraction < 1.0f )
		{
			break;
		}
		if ( ZombieDebugLedges.GetBool() )
		{
			NDebugOverlay::SweptBox( trace.startpos, trace.endpos, VEC_HULL_MIN, VEC_HULL_MAX, vec3_angle, 255, 0, 128, 100, debugDuration );
		}
	}
	if ( trace.startsolid || trace.fraction == 1.0f )
	{
		// can't trace back, or we didn't find anything to grab
#if DEBUG_LEDGE_GRAB
		NDebugOverlay::SweptBox( trace.startpos, trace.endpos, GetPlayerMins(), GetPlayerMaxs(), vec3_angle, 255, 0, 128, 100, debugDuration );
#endif
		return LEDGE_NOT_FOUND;
	}

//	NDebugOverlay::Cross3D( trace.endpos, 1, 255, 255, 255, true, debugDuration );

	if ( !IsAbleToGrabEntity( trace.m_pEnt ) )
	{
		return LEDGE_NOT_FOUND;
	}

	// save off the hang position and surface normal we're grabbing onto
	Vector surfaceNormal = trace.plane.normal;
	Vector hangPos = trace.endpos;
	CBaseEntity *grabbedEntity = trace.m_pEnt;
	if ( !grabbedEntity )
	{
		return LEDGE_NOT_FOUND;
	}

	if ( ZombieDebugLedges.GetBool() )
	{
		NDebugOverlay::Cross3D( m_terrorPlayer->m_lastStandingPos, 10, 0, 255, 0, true, debugDuration );
		NDebugOverlay::Cross3D( trace.endpos, 16, 255, 0, 0, true, debugDuration );
	}

	// Also make sure there's space to pull ourselves up.
	const float PullUpHorizDistance = 32.0f;
	const float PullUpMaxHeight = 64.0f;
	Vector standPos;
	start = end = hangPos;
	end.z += PullUpMaxHeight;
	// crouching bbox
	GameMovementTraceHull( start, end, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX, PlayerSolidMask(), &traceFilter, &trace );
	if ( ZombieDebugLedges.GetBool() )
		NDebugOverlay::SweptBox( trace.startpos, trace.endpos, mins, maxs, vec3_angle, 255, 0, 0, 100, debugDuration );
	if ( trace.fraction != 1.0f )
	{
		start.x = end.x = mv->GetAbsOrigin().x;
		start.y = end.y = mv->GetAbsOrigin().y;
		// crouching bbox
		GameMovementTraceHull( start, end, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX, PlayerSolidMask(), &traceFilter, &trace );
		if ( trace.startsolid || trace.fraction != 1.0f )
		{
			if ( ZombieDebugLedges.GetBool() )
				NDebugOverlay::SweptBox( trace.startpos, trace.endpos, mins, maxs, vec3_angle, 255, 0, 0, 100, debugDuration );
			return LEDGE_NOT_FOUND;
		}
	}
	start = trace.endpos;
	end = start - vel2D * PullUpHorizDistance;
	// crouching bbox
	GameMovementTraceHull( start, end, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX, PlayerSolidMask(), &traceFilter, &trace );
	if ( ZombieDebugLedges.GetBool() )
	{
		NDebugOverlay::SweptBox( trace.startpos, trace.endpos, mins, maxs, vec3_angle, 0, 255, 128, 100, debugDuration );
		NDebugOverlay::SweptBox( start, end, mins, maxs, vec3_angle, 255, 127, 0, 0, 100 );
	}
	if ( trace.startsolid || trace.fraction < 0.1f )
		return LEDGE_NOT_FOUND;
	start = end = trace.endpos;
	end.z -= (PullUpMaxHeight + 1);
	// crouching bbox
	GameMovementTraceHull( start, end, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX, PlayerSolidMask(), &traceFilter, &trace );
#if DEBUG_LEDGE_GRAB
	NDebugOverlay::SweptBox( trace.startpos, trace.endpos, mins, maxs, vec3_angle, 0, 0, 255, 100, debugDuration );
#endif
	if ( trace.startsolid || trace.fraction == 1.0f )
		return LEDGE_NOT_FOUND;
	if ( trace.plane.normal.z < 0.7f )
		return LEDGE_NOT_FOUND; // too steep to stand on

	if ( !IsAbleToGrabEntity( trace.m_pEnt ) )
	{
		return LEDGE_NOT_FOUND;
	}

	standPos = trace.endpos;
	hangPos.z = standPos.z - VEC_HULL_MAX.z;

	// Even though we're going to be periodically checking for ground underneath us, if there's ground
	// VERY near us, bail on the ledge-grab entirely because it looks dumb to grap onto something like
	// a fence on flat ground, even for a few seconds.
	const float MinHeightAboveGround = 60.0f;
	start = hangPos;
	start.z = standPos.z;
	end = start - Vector( 0, 0, MinHeightAboveGround );
	Vector hangMins( -8, -8, 0 );
	Vector hangMaxs( 8, 8, 1.0f );
	GameMovementTraceHull( start, end, hangMins, hangMaxs, PlayerSolidMask(), &traceFilter, &trace );
	if ( trace.startsolid )
	{
		if ( ZombieDebugLedges.GetBool() )
		{
			NDebugOverlay::Box( start, hangMins, hangMaxs, 255, 0, 0, 10, debugDuration );
		}
		return LEDGE_NOT_FOUND;
	}

	if ( trace.fraction < 1.0f && trace.plane.normal.z >= 0.7f )
	{
		if ( ZombieDebugLedges.GetBool() )
		{
			NDebugOverlay::SweptBox( start, end, hangMins, hangMaxs, vec3_angle, 255, 0, 0, 10, debugDuration );
		}
		return LEDGE_NOT_FOUND;
	}
	if ( ZombieDebugLedges.GetBool() )
	{
		NDebugOverlay::SweptBox( start, end, hangMins, hangMaxs, vec3_angle, 0, 255, 0, 10, debugDuration );
	}

	const float MaxDistanceToValidPosition = 120.0f;
	TerrorNavArea *area = static_cast< TerrorNavArea * >(TheNavMesh->GetNearestNavArea( hangPos, true, MaxDistanceToValidPosition, false, false ));
	if ( !area || area->GetFlowDistance( TerrorNavArea::INCREASING_AWAY_FROM_START ) < 0 )
	{
		if ( ZombieDebugLedges.GetBool() )
		{
			NDebugOverlay::Sphere( hangPos, 120, 255, 0, 0, true, debugDuration );
			NDebugOverlay::Cross( hangPos, 120, 255, 0, 128, true, debugDuration );
		}

		return LEDGE_NOT_FOUND; // grab position isn't anywhere near a valid nav area (or the ground where we were if we were off the mesh)
	}

	if ( ZombieDebugLedges.GetBool() )
	{
		NDebugOverlay::HorzArrow( hangPos, area->GetCenter(), 5, 255, 0, 0, 255, true, 30.0f );
		DevMsg( "nearby area is %d\n", area->GetID() );
	}

	// based on angle of surface normal we need to move us closer to the wall for hanging on
	// diagonal surfaces because it's hitting the corner of the bounding box
	Vector fallPos = hangPos;
	QAngle angles;
	VectorAngles( surfaceNormal, angles );
	while ( angles[YAW] > 90.0f )
	{
		angles[YAW] -= 90.0f;
	}

	float radians = DEG2RAD( angles[YAW] );
	float scale1 = cos( radians );
	float scale2 = sin( radians );
	float scale = 1.0f - (MAX( scale1, scale2 ));

	Vector2D dir( standPos.AsVector2D() - hangPos.AsVector2D() );
	dir *= scale;
	hangPos.x += dir.x;
	hangPos.y += dir.y;

#if DEBUG_LEDGE_GRAB
	Vector airPos = mv->GetAbsOrigin();

	NDebugOverlay::Box( standPos, mins, maxs, 0, 255, 0, 100, debugDuration );
	NDebugOverlay::Box( hangPos, mins, maxs, 0, 0, 255, 100, debugDuration );
	NDebugOverlay::HorzArrow( hangPos, hangPos + surfaceNormal * 100.0f, 5.0f, 255, 255, 255, 255, true, debugDuration );
	NDebugOverlay::Box( airPos, mins, maxs, 255, 0, 0, 100, debugDuration );
#endif

	// Because of the differing scale of models, adjust each character's hang box so they line up properly with the surface
	switch ( m_terrorPlayer->GetCharacter() )
	{
		case SURVIVOR_GAMBLER:		hangPos.z += 0.0f; break;
		case SURVIVOR_PRODUCER:		hangPos.z += 8.0f; break;
		case SURVIVOR_COACH:		hangPos.z += 0.0f; break;
		case SURVIVOR_MECHANIC:		hangPos.z += 3.0f; break;
	}

	m_terrorPlayer->SetGrabTarget( hangPos, standPos, fallPos, surfaceNormal, landingPos, grabbedEntity, area );

	return LEDGE_FOUND;
}

