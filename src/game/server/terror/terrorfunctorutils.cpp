// TerrorFunctorUtils.cpp
// Useful functors
// Author: Michael Booth, August 2005, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "terrorfunctorutils.h"
#include "zombiebot/infected/infected.h"
#include "zombiemanager.h"
#include "obstacle_pushaway.h"
#include "datacache/imdlcache.h"

#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar IntensityEnemyDeathNearRange;
extern ConVar IntensityEnemyDeathFarRange;


//---------------------------------------------------------------------------------------------------------------------------
bool DispatchResponseToSurvivors::operator() ( CBasePlayer *basePlayer )
{
	CTerrorPlayer *terrorPlayer = ToTerrorPlayer(basePlayer);
	if ( terrorPlayer == NULL || terrorPlayer == m_ignoredPlayer )
		return true;

	if ( !terrorPlayer->IsOnASurvivorTeam() )
		return true;

	terrorPlayer->SpeakIfAllowed( m_concept, SPEECH_PRIORITY_NORMAL, m_modifiers );
	return true;
}


//---------------------------------------------------------------------------------------------------------------------------
bool DispatchResponseToSurvivorsWithVisibility::operator() ( CBasePlayer *basePlayer )
{
	CTerrorPlayer *terrorPlayer = ToTerrorPlayer(basePlayer);
	if ( terrorPlayer == NULL || terrorPlayer == m_ignoredPlayer )
		return true;

	if ( !terrorPlayer->IsOnASurvivorTeam() )
		return true;

	CFmtStr modifiers;
	int distance = 0;
	int visible = 0;

	if ( m_ignoredPlayer != NULL )
	{
		distance = m_ignoredPlayer->GetAbsOrigin().DistTo( terrorPlayer->GetAbsOrigin() );
		visible = terrorPlayer->IsAbleToSee( m_ignoredPlayer, CBaseCombatCharacter::USE_FOV );
	}

	modifiers.sprintf( "distancetoactor:%d,actorvisible:%d,%s", distance, visible, m_modifiers );
	
	terrorPlayer->SpeakIfAllowed( m_concept, SPEECH_PRIORITY_NORMAL, modifiers );
	return true;
}


//---------------------------------------------------------------------------------------------------------------------------
bool ZombieDeath::operator() ( CBasePlayer *basePlayer )
{
	if ( basePlayer->IsAlive() && basePlayer->GetTeamNumber() == TEAM_SURVIVOR )
	{
		CTerrorPlayer *player = (CTerrorPlayer *)basePlayer;

		// the closer the zombie died, the more intense
		Vector toPlayer = player->GetAbsOrigin() - m_zombie->GetAbsOrigin();
		float range = toPlayer.NormalizeInPlace();

		bool isVeryDangerous = ( m_type == ZOMBIE_TANK || m_type == ZOMBIE_WITCH );

		if ( range < IntensityEnemyDeathNearRange.GetFloat() )
		{
			// yikes!
			if ( isVeryDangerous )
			{
				player->GetIntensity()->Increase( Intensity::EXTREME );
			}
			else if ( m_type != ZOMBIE_NORMAL )
			{
				// boss infected (Hunter, Boomer, Smoker)
				player->GetIntensity()->Increase( Intensity::MODERATE );
			}
			else // common horde
			{
				const float dangerSpeed = 150.0f;

				if ( m_zombie->GetAbsVelocity().IsLengthGreaterThan( dangerSpeed ) )
				{
					// it's moving quickly - dangerous
					player->GetIntensity()->Increase( Intensity::MODERATE );
				}
				else
				{
					// it's wandering around, or on the other side of a door - not too scary
					player->GetIntensity()->Increase( Intensity::MILD );
				}
			}
		}
		else if ( range < IntensityEnemyDeathFarRange.GetFloat() )
		{
			if ( isVeryDangerous )
			{
				player->GetIntensity()->Increase( Intensity::HIGH );
			}
			else
			{
				player->GetIntensity()->Increase( Intensity::MILD );
			}
		}
	}

	return true;
}

//---------------------------------------------------------------------------------------------------------------------------
bool FindEnemyLookingAtMe::operator() ( CBasePlayer *basePlayer )
{
	if ( !basePlayer->IsAlive() || basePlayer->IsGhost() )
		return true;

	// We must be enemies to even care about this guy
	if( m_me->GetTeamNumber() == TEAM_ZOMBIE && !IsASurvivorTeam( basePlayer->GetTeamNumber() ) )
		return true;
	if( IsASurvivorTeam( m_me->GetTeamNumber() ) && basePlayer->GetTeamNumber() != TEAM_ZOMBIE )
		return true;

	// If we require a flashlight, theirs must be on
	if( m_isFlashlightRequired && !basePlayer->FlashlightIsOn() )
		return true;

	// They can't be too far away
	Vector posDifference = m_me->GetAbsOrigin() - basePlayer->GetAbsOrigin();
	if( posDifference.LengthSqr() > m_maxDistance * m_maxDistance )
		return true;

	// And they must be looking at us.
	if( basePlayer->IsLookingTowards( m_me, m_cosTolerance) )
	{
		if( !basePlayer->IsLineOfSightClear( m_me, CBaseCombatCharacter::IGNORE_ACTORS ) )
			return true; // Looking towards, but los blocked.  Keep scanning.

		// We can't see because they are too far in the fog
		if( m_me->MyCombatCharacterPointer() && m_me->MyCombatCharacterPointer()->IsHiddenByFog( basePlayer->WorldSpaceCenter() ) )
			return true;

		m_playerLooking = basePlayer;
		return false;// Stop scan, we found someone.
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool ZombieCounter::operator() ( CBaseCombatCharacter *character )
{
	if ( !character->IsAlive() && m_bIncludeDeadPlayers == false )
		return true;

	if ( character->GetTeamNumber() != TEAM_ZOMBIE )
		return true;

	ZombieClassType zombieClass = ZOMBIE_NORMAL;
	CTerrorPlayer *player = ToTerrorPlayer( character );
	if ( player )
	{
		zombieClass = player->GetClass();
	}
	else
	{
		Infected *infected = dynamic_cast< Infected * >( character );
		if ( infected )
		{
			zombieClass = infected->GetClass();
		}
	}

	if ( IsSpecialType( zombieClass ) )
	{
		++m_specialsCounts[SpecialTypeToIndex( zombieClass )];

		if ( player->IsAlive() )
		{
			++m_specialsAliveCounts[SpecialTypeToIndex( zombieClass )];
		}
	}
	else
	{
		switch( zombieClass )
		{
		case ZOMBIE_TANK:		++m_tankCount;		break;
		case ZOMBIE_WITCH:		++m_witchCount;		break;
		case ZOMBIE_NORMAL:		++m_normalCount;	break;
		}
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool RescueAreaCollector::operator() ( CNavArea *baseArea )
{
	TerrorNavArea *area = (TerrorNavArea *)baseArea;

	if ( m_rescueAreas.HasElement( area ) )
	{
		return false;
	}

	m_rescueAreas.AddToTail( area );

	Ray_t ray;
	Extent areaExtent;
	area->GetExtent( &areaExtent );
	areaExtent.hi.z += HumanHeight;

	ray.Init( vec3_origin, vec3_origin, areaExtent.lo, areaExtent.hi );

	Vector minimumDoorSize = VEC_DUCK_HULL_MAX - VEC_DUCK_HULL_MIN;

	CBaseEntity *doors[16];
	CBotDoorEnumerator doorEnum( doors, ARRAYSIZE( doors ) );
	MDLCACHE_CRITICAL_SECTION();
	partition->EnumerateElementsAlongRay( PARTITION_ENGINE_SOLID_EDICTS, ray, false, &doorEnum );
	if ( doorEnum.m_nAlreadyHit > 0 )
	{
		for ( int i=0; i<doorEnum.m_nAlreadyHit; ++i )
		{
			Extent doorExtent;
			doors[i]->CollisionProp()->WorldSpaceSurroundingBounds( &doorExtent.lo, &doorExtent.hi );
			if ( areaExtent.IsOverlapping( doorExtent ) )
			{
				CBasePropDoor *door = dynamic_cast<CBasePropDoor *>(doors[i]);
				if ( door )
				{
					m_rescueDoors.AddToTail( door );
				}

				return false; // don't bleed EMPTY out past doors
			}
		}
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Functor used with NavAreaBuildPath() - path cost for general survivor reachability
 */
float SurvivorPathCost::operator() ( CNavArea *baseArea, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length )
{
	if ( fromArea == NULL )
	{
		// first area in path, no cost
		return 0.0f;
	}
	else
	{
		const TerrorNavArea *area = static_cast< const TerrorNavArea * >( baseArea );

		if ( area->HasAttributes( TerrorNavArea::NAV_MOB_ONLY | TerrorNavArea::NAV_TANK_ONLY | NAV_MESH_CROUCH ) )
		{
			return -1.0f;
		}

		if ( area->IsBlocked( TEAM_SURVIVOR ) )
		{
			return -1.0f;
		}

		// compute distance traveled along path so far
		float range;

		if ( ladder )
		{
			// only traverse ladders that survivors can use
			if ( !ladder->IsUsableByTeam( TEAM_SURVIVOR ) )
				return -1;

			const float ladderCostFactor = 2.0f;
			range = ladderCostFactor * ladder->m_length;
		}
		else
		{
			Assert( length < 0.0 || fabs( (area->GetCenter() - fromArea->GetCenter()).Length() - length ) < .1 );
			range = ( length > 0.0f ) ? length : (area->GetCenter() - fromArea->GetCenter()).Length();

			if ( elevator == NULL )
			{
				float deltaZ = fromArea->GetZDeltaAtEdgeToArea( *area );

				const float MaxPlayerJumpHeight = 57.0f;
				const float SurvivorDeathDropHeight = 200.0f;
				if ( deltaZ > MaxPlayerJumpHeight )
				{
					// too high to jump
					return -1.0f;
				}
				else if ( -deltaZ > SurvivorDeathDropHeight )
				{
					// too far down to drop
					return -1.0f;
				}

				if ( deltaZ > StepHeight )
				{
					// jumping costs time
					range *= 2.0f;
				}
				else if ( deltaZ < -StepHeight )
				{
					const float farFall = 100.0f;
					const float fall = -deltaZ;
					const float farFallCost = 2.0f;

					// potentially far fall
					range *= 1.0f + ( farFallCost - 1.0f ) * ( fall - StepHeight )/( farFall - StepHeight );
				}
			}

			if ( (m_ignore & IGNORE_DARKNESS) == 0 )
			{
				// avoid the dark
				const float maxDarkCost = 3.0f;
				const float darkLevel = 0.4f;

				float darkFactor = 1.0f;
				float light = area->GetAverageLightIntensity();
				if ( light < darkLevel )
				{
					darkFactor = 1.0f + ( maxDarkCost - 1.0f ) * ( darkLevel - light ) / darkLevel;
				}
				range *= darkFactor;
			}

			if ( (m_ignore & IGNORE_DAMAGING) == 0 )
			{
				// avoid areas that can damage us
				float damageFactor = area->IsDamaging() ? 10.0f : 1.0f;
				range *= damageFactor;
			}
		}

		float cost = range + fromArea->GetCostSoFar();

		return cost;
	}
}

