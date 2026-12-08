// TerrorGamerules.cpp
// Stub gamerules for Terror
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "effects/explosion.h"
#include "terrorgamerules.h"
#include "particle_parse.h"
#include "basepropdoor.h"
#include "nextbotinterface.h"
#include "props_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
/**
 * Damages entities within minRange with the maximum damage, and lerps damage to 0 at maxRange.
 */
void CreateExplosion( const CTakeDamageInfo &info, float minRange, float maxRange, ExplosionFxType fxType )
{
	Vector sourcePos = info.GetDamagePosition();
	Vector targetPos;
	trace_t trace;

	// iterate on all entities in the vicinity.
	CBaseEntity *targetEntity = NULL;
	for ( CEntitySphereQuery sphere( sourcePos, maxRange );
		( targetEntity = sphere.GetCurrentEntity() ) != NULL;
		sphere.NextEntity() )
	{
		if ( targetEntity->m_takedamage != DAMAGE_NO )
		{
			if ( targetEntity->ClassMatches( "prop_physics" ) )
			{
				IBreakableWithPropData *pBreakableInterface = dynamic_cast< IBreakableWithPropData * >( targetEntity );
				if ( pBreakableInterface )
				{
					if ( pBreakableInterface->GetExplosiveDamage() > 0.0f || pBreakableInterface->GetExplosionType() != EXPLOSION_DEFAULT )
					{
						// boomer explosions don't break gas cans/propane tanks
						continue;
					}
				}
			}

			targetPos = targetEntity->BodyTarget( sourcePos, false );
			float damagePercent = TerrorGameRules()->GetAmountOfEntityVisible(sourcePos, targetEntity);
			if ( damagePercent <= 0.0f )
				continue;

			float range = targetPos.DistTo( sourcePos );
			if( range > maxRange )
				continue;	// No damage from too far away

			if ( range > minRange )
			{
				// Sloped damage in the middle
				damagePercent *= 1 - (range - minRange) / (maxRange - minRange);
			}

			if ( damagePercent <= 0.0f )
				continue;

			CTakeDamageInfo adjustedInfo = info;
			adjustedInfo.SetDamage( info.GetDamage() * damagePercent );

			Vector dir = targetPos - sourcePos;
			VectorNormalize( dir );

			// Boomers don't hurt things directly below them
			if ( fxType == EXPLOSION_FX_BOOMER )
			{
				if ( !CTerrorGameRules::HasPlayerControlledZombies() )
				{
					if ( dir.z < -0.7 )
						continue;
				}

				CTerrorPlayer *boomer = ToTerrorPlayer( info.GetInflictor() );
				CTerrorPlayer *victim = ToTerrorPlayer( targetEntity );
				if ( boomer && boomer->IsA( ZOMBIE_BOOMER ) && victim && victim->IsOnASurvivorTeam() )
				{
					// don't hit survivors through checkpoint doors
					TerrorNavArea *survivorArea = (TerrorNavArea *)victim->GetLastKnownArea();
					TerrorNavArea *boomerArea = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( sourcePos );	// boomer's last known area is gone by the time he explodes
					if ( survivorArea && boomerArea &&
						survivorArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) != boomerArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
					{
						const float tolerance = maxRange * 2.0f;
						static CGameString doorStr( "prop_door_rotating_checkpoint" );
						CBaseEntity *door = gEntList.FindEntityByClassnameNearestFast( doorStr, boomer->WorldSpaceCenter(), tolerance );
						if ( door )
						{
							CBasePropDoor *propDoor = assert_cast< CBasePropDoor * >(door);
							if ( propDoor )
							{
								if ( propDoor->IsCheckpointDoor() && (propDoor->IsDoorClosed() || propDoor->IsDoorClosing()) )
								{
									continue;
								}
							}
						}
					}
				}
			}

			// If we don't have a damage force, manufacture one
			if ( adjustedInfo.GetDamagePosition() == vec3_origin || adjustedInfo.GetDamageForce() == vec3_origin )
			{
				CalculateExplosiveDamageForce( &adjustedInfo, dir, sourcePos, 1.5	/* explosion scale! */ );
			}
			else
			{
				// Assume the force passed in is the maximum force. Decay it based on falloff.
				adjustedInfo.SetDamageForce( dir * adjustedInfo.GetDamageForce().Length() * damagePercent );
				adjustedInfo.SetDamagePosition( sourcePos );
			}

			if( (adjustedInfo.GetDamageForce().z < 0)  &&  (targetEntity->GetAbsVelocity().IsLengthLessThan( 1.0f ) ) )
			{
				// If we are pushing something in to the ground, have it squib out off the ground instead of going nowhere.
				Vector bounceForce = adjustedInfo.GetDamageForce();
				bounceForce.z *= -0.5f;
				adjustedInfo.SetDamageForce( bounceForce );
			}

			UTIL_TraceLine( sourcePos, targetPos, MASK_SHOT, NULL, COLLISION_GROUP_NONE, &trace );

			if ( targetEntity->MyCombatCharacterPointer() && !targetEntity->MyNPCPointer() && fxType == EXPLOSION_FX_BOOMER )
			{
				CTerrorPlayer *boomer = ToTerrorPlayer( info.GetInflictor() );
				CTerrorPlayer *victim = ToTerrorPlayer( targetEntity );
				if ( boomer && victim )
				{
					if ( victim->IsOnASurvivorTeam() )
					{
						if ( !victim->IsIT() )
						{
							boomer->OnHitSurvivorWithBoomerBomb( victim->GetCharacter() );
						}
						victim->OnVomitedUpon( boomer, true );
						boomer->SetObserverTarget( victim );
					}

					// Survivors and PZs are staggered
					victim->OnStaggered( boomer );
				}
				else if ( boomer )
				{
					// Victim was a witch or common infected - shove them
					INextBot *bot = dynamic_cast< INextBot * >( targetEntity );
					if ( bot )
					{
						// struck a NextBot
						bot->OnShoved( boomer );	// @TODO: witch ignores this
					}
				}
			}
			else if (trace.fraction != 1.0)
			{
				// this has to be done to make breakable glass work.
				ClearMultiDamage( );
				targetEntity->DispatchTraceAttack( adjustedInfo, dir, &trace );
				ApplyMultiDamage();
			}
			else
			{
				targetEntity->TakeDamage( adjustedInfo );
			}

			// Now hit all triggers along the way that respond to damage... 
			targetEntity->TraceAttackToTriggers( adjustedInfo, sourcePos, targetPos, dir );
		}
	}

	/**
	NDebugOverlay::Sphere( sourcePos, minRange, 0, 0, 255, false, 100.0f );
	NDebugOverlay::Sphere( sourcePos, maxRange, 0, 255, 0, false, 100.0f );
	**/

	if ( fxType == EXPLOSION_FX_BOOMER )
	{
		// A boomer explosion is a particle party
		CDisablePredictionFiltering sendToExplodingPlayer;
		DispatchParticleEffect( "boomer_explode", sourcePos, QAngle(0,0,1) );

		// Blood splatters
		const float dist = 100.0f;
		Vector dir( 0, 0, -1 );
		UTIL_TraceLine( sourcePos, sourcePos + dir * dist, MASK_SHOT_HULL, info.GetInflictor(), COLLISION_GROUP_NONE, &trace );
		UTIL_DecalTrace( &trace, "Blood" );

		// A sound effect
		if ( info.GetInflictor() )
		{
			info.GetInflictor()->EmitSound( "BoomerZombie.Detonate" );
		}

		// And a screen shake
		const float amplitude = 50.0f;	 // 25
		const float radius = 750.0f;
		UTIL_ScreenShake( sourcePos, amplitude, 150.0, 1.0, radius, SHAKE_START );
	}

}


//--------------------------------------------------------------------------------------------------------
