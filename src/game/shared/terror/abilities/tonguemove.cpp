//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
// TongueMove.cpp
// Player movement while being pulled by a smoker tongue

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "tongue.h"
#include "terrorgamemovement.h"

#ifdef CLIENT_DLL 
	#include "clientterrorplayer.h"
#else
	#include "terrorplayer.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar TongueGravityForce("tongue_gravity_force", "4000", FCVAR_CHEAT | FCVAR_REPLICATED, "The speed that gravity tries to pull us downwards while being tongued.");
extern ConVar TongueStartPullDelay;
extern ConVar TongueVictimAcceleration;
extern ConVar TongueVictimMaxSpeed;

//--------------------------------------------------------------------------------------------------------
extern void TracePlayerBBoxForGround( ITraceListData *pTraceListData, const Vector& start, const Vector& end, const Vector& minsSrc, const Vector& maxsSrc, unsigned int fMask, ITraceFilter *filter, trace_t& pm, float minGroundNormalZ, bool overwriteEndpos, int *pCounter );


//--------------------------------------------------------------------------------------------------------
bool CTerrorGameMovement::TongueMove( void )
{
	if ( m_terrorPlayer == NULL )
		return false;

	CTerrorPlayer *puller = m_terrorPlayer->GetTongueOwner();
	if ( puller == NULL )
		return false;

	// Find desired point from us to them, based on the speed that the compute based on our time traveling
	CTongue *tongue = dynamic_cast< CTongue * >(puller->GetCustomAbility());
	if ( !tongue )
		return false;

	Vector currentPosition = mv->GetAbsOrigin();
	Vector tonguePullDestination = m_terrorPlayer->GetTongueDestination( false );
	Vector destinationGround = tongue->GetTonguePullDestinationGround();
	if ( tonguePullDestination.IsZero() )
		tonguePullDestination = puller->GetAbsOrigin();
	Vector usToThem = tonguePullDestination - currentPosition;
	bool isOnGround = m_terrorPlayer->GetGroundEntity() != NULL;
	if ( !isOnGround )
	{
		isOnGround = !!isOnGround;
	}

	// If we're not on the ground and not close to the tongue origin, allow us to fall
	float distance2D = usToThem.AsVector2D().Length();
	bool bFarAway = distance2D > 50.0f;
	bool bAllowDropToGround = bFarAway ? true : false;

	if ( !isOnGround && usToThem.z < 0 )
	{
		// Do our normal AirMove to fall down - we don't want the tongue to yank us downward and kill us
		return false;
	}

	// Don't pull upward if we're not close to the tongue origin
	if ( isOnGround && bFarAway && usToThem.z > 0.0f )
	{
		usToThem.z = 0.0f;
	}

	// Don't pull upward if they're already too high
	float dropSpeed = 0.0f;
	if ( usToThem.z > 0.0f )
	{
		if ( !isOnGround && GetMinGroundNormalZ() != -1.0f )
		{
			usToThem.z = 0.0f;
		}

		const float PullUpRange = 48.0f;  // we need to be close to the destination in 2D before pulling up, or it'll look silly.
		if ( usToThem.AsVector2D().IsLengthLessThan( PullUpRange ) )
		{
			float currentHeightAboveGround = currentPosition.z - destinationGround.z;
			if ( GetMinGroundNormalZ() == -1 )
			{
				// we have ground underneath somewhere near
				dropSpeed = 300.0f; // pull up off the ground
				SetGroundEntity( NULL );
			}
			else
			{
				const float MaxSettleHeight = 200;
				const float MinSettleHeight = 30;	// we stabilize at 24, so we have to stop above that to prevent jitter
				float destinationHeightAboveGround = tonguePullDestination.z - destinationGround.z;
				if ( destinationHeightAboveGround < MaxSettleHeight )
				{
					if ( currentHeightAboveGround > MinSettleHeight )
					{
						const float SettleSpeed = -10.0f;
						dropSpeed = -SettleSpeed; // sink down to the nearby ground
					}
				}
			}
		}
	}

	usToThem.NormalizeInPlace();

	float timeTongued = m_terrorPlayer->GetTongueTimer().GetElapsedTime();
	float speed = mv->m_vecVelocity.Length() + TongueVictimAcceleration.GetFloat() * TongueVictimMaxSpeed.GetFloat() * gpGlobals->frametime;
	speed = MIN( speed, TongueVictimMaxSpeed.GetFloat() );
	if ( timeTongued < TongueStartPullDelay.GetFloat() )
		speed = 0.0f; // speed is zero for this timer, just gravity will run here.
	float distance = MIN( distance2D, speed * gpGlobals->frametime );
	Vector destination = usToThem * distance + currentPosition;

	// Tongue victims can move up steep slopes until there's nothing to stand on.
	const float MaxHeightAboveGround = 24.0f;
	const float DefaultGroundZ = 0.7f;

	trace_t trace;
	Vector start = mv->GetAbsOrigin();
	Vector end = start;
	end.z -= MaxHeightAboveGround * 2;
	ITraceFilter *pFilter = LockTraceFilter( COLLISION_GROUP_PLAYER_MOVEMENT );
	TracePlayerBBoxForGround( m_pTraceListData, start, end, GetPlayerMins(), GetPlayerMaxs(), 
		PlayerSolidMask(), pFilter, trace, DefaultGroundZ, false, &m_nTraceCount );
	UnlockTraceFilter( pFilter );
	float heightAboveGround = start.z - trace.endpos.z;
	float idealHeight = tonguePullDestination.z;
	if ( trace.plane.normal[2] >= DefaultGroundZ )
	{
		if ( heightAboveGround > MaxHeightAboveGround )
		{
			// Try to not get yanked above MaxHeightAboveGround - we'll bounce vertically
			end = start;
			end.z = bAllowDropToGround ? trace.endpos.z : end.z - (heightAboveGround - MaxHeightAboveGround);
			TracePlayerBBox( start, end, PlayerSolidMask(), COLLISION_GROUP_PLAYER_MOVEMENT, trace );
			if ( trace.fraction > 0.0f )
			{
				idealHeight = trace.endpos.z;
			}
		}
	}

	// Modify that point by integrating (Verlet) in gravity and swing force to get the ideal destination point
	Vector gravity( 0, 0, -TongueGravityForce.GetFloat() );// A force pulling us earthward to handle going off a ledge

	Vector totalForce = gravity;
	Vector idealDestination = destination + totalForce * gpGlobals->frametime * gpGlobals->frametime;
	if ( dropSpeed > 0 )
	{
		idealDestination.z += dropSpeed * gpGlobals->frametime;
	}

	if ( m_terrorPlayer->IsHangingFromTongue() && GetMinGroundNormalZ() != -1.0f )
	{
		idealDestination.z = MIN( currentPosition.z, idealDestination.z );// regardless of gravity, we stop pulling up when hanging.  Gravity could make us drop, that's okay.
	}

	Vector2D dirFromDestToSurvivor = tonguePullDestination.AsVector2D() - mv->GetAbsOrigin().AsVector2D();
	Vector2D dirFromDestToIdealDest = tonguePullDestination.AsVector2D() - idealDestination.AsVector2D();

	dirFromDestToSurvivor.NormalizeInPlace();
	dirFromDestToIdealDest.NormalizeInPlace();
	if ( dirFromDestToIdealDest.Dot( dirFromDestToSurvivor ) <= 0 )
	{
		// we're moving past the tongue point in 2D - just stop there
		idealDestination.x = tonguePullDestination.x;
		idealDestination.y = tonguePullDestination.y;
	}

	// Make sure we don't pull up off the ground too far
	if ( idealDestination.z > idealHeight )
	{
		idealDestination.z = idealHeight;
	}

	Vector moveDir( idealDestination - mv->GetAbsOrigin() );
	float horizDistance = moveDir.AsVector2D().Length();
	float vertDistance = moveDir.z;
	moveDir.z = 0;
	if ( !moveDir.IsZero() )
	{
		moveDir.NormalizeInPlace();
	}

	float maxDistance = TongueVictimMaxSpeed.GetFloat() * gpGlobals->frametime;
	horizDistance = MIN( horizDistance, maxDistance );
	if ( m_terrorPlayer->IsHangingFromTongue() && GetMinGroundNormalZ() != -1.0f )
	{
		vertDistance = dropSpeed * gpGlobals->frametime; // allow us to sink towards the ground if we're hanging
	}
	else if ( vertDistance >= 0 )
	{
		vertDistance = MIN( vertDistance, maxDistance );
	}
	else
	{
		// downward pull - gravity is accumulated in during FullWalkMove, so don't add more
		vertDistance = mv->m_vecVelocity.z * gpGlobals->frametime;
	}

	Vector moveVec( moveDir.x * horizDistance, moveDir.y * horizDistance, vertDistance );
	idealDestination = mv->GetAbsOrigin() + moveVec;

	// Now try to move there, while trying to slide off things in your way.  
	UpdatePosition( idealDestination, GetMinGroundNormalZ() );

	//DevMsg( "%f elapsed, speed %f/%f, %f\n", timeTongued, speed, mv->m_vecVelocity.Length(), mv->m_vecVelocity.z );

	if ( mv->m_vecVelocity.z > 0 )
	{
		// Tamp down the velocity in z direction so we don't fling people upwards from a short vertical pull, or a long ramp pull.
		mv->m_vecVelocity.z /= 10;
	}

#ifdef GAME_DLL
	// And check to see if you are being pulled out a window.  The tongue can pull us down at an apparent high
	// velocity even though it's not really high, so look for ledge grabs as if we weren't being pulled downward.
	Vector savedVel = m_terrorPlayer->GetAbsVelocity();
	Vector testVel( savedVel.x, savedVel.y, savedVel.z );
	m_terrorPlayer->SetAbsVelocity( testVel );
	CheckForLedges();
	m_terrorPlayer->SetAbsVelocity( savedVel );
#endif

	return true;
}
