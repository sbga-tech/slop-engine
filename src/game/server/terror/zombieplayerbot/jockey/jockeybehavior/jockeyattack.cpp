// JockeyAttack.cpp	
// The Jockey is attacking

#include "cbase.h"

#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "director.h"
#include "abilities/baseability.h"

#include "nextbot/nextbotbodyinterface.h"
#include "nextbot/nextbotvisioninterface.h"
#include "nextbot/nextbotlocomotioninterface.h"

#include "../jockey.h"
#include "jockeyattack.h"
#include "jockeyassault.h"
#include "jockeyleap.h"
#include "nextbot/behavior/behaviormoveto.h"

#include "zombiebot/infected/infected.h"		// for path cost

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar ZombieJockeyLungeDistance;
extern ConVar ZombieAttackFlowRange;

ConVar JockeyLeapRange( "z_jockey_leap_range", "200", FCVAR_CHEAT, "If victim is this close, leap at them" );
ConVar JockeyLeapTime( "z_jockey_leap_time", "1.0", FCVAR_CHEAT, "Time allowed between jockey bot leaps." );
ConVar JockeyLeapLookahead( "z_jockey_lookahead", "400.0", FCVAR_CHEAT );
ConVar JockeyRideScanDistance( "z_jockey_ride_scan_distance", "800.0", FCVAR_CHEAT );
ConVar JockeyRideHazardScanDistance( "z_jockey_ride_hazard_scan_distance", "500.0", FCVAR_CHEAT );
ConVar JockeyRideScanInterval( "z_jockey_ride_scan_interval", "3.0", FCVAR_CHEAT );

ConVar JockeyMinLedgeDistance( "z_jockey_min_ledge_distance", "200.0f", FCVAR_CHEAT, "z-delta required for the jockey to try to run you off a ledge" );

//----------------------------------------------------------------------------------------------
JockeyAttack::JockeyAttack( void ) : m_chasePath( ChasePath::LEAD_SUBJECT )
{
	m_victim = NULL;
	m_pTargetArea = NULL;
}


//----------------------------------------------------------------------------------------------
ActionResult< Jockey > JockeyAttack::OnStart( Jockey *me, Action< Jockey > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	m_iTargetVisibilityFrame = 0;
	m_bCachedTargetVisibility = false;

	return Continue();
}


//--------------------------------------------------------------------------------------------------------------

ConVar z_jockey_area_range_factor( "z_jockey_area_range_factor", "2.0", FCVAR_CHEAT );
ConVar z_jockey_area_current_factor( "z_jockey_area_current_factor", "1.0", FCVAR_CHEAT );
ConVar z_jockey_area_visibility_factor( "z_jockey_area_visibility_factor", "500.0", FCVAR_CHEAT );
ConVar z_jockey_area_hazard_bonus( "z_jockey_area_hazard_bonus", "3000.0", FCVAR_CHEAT );
ConVar z_jockey_debug( "z_jockey_debug", "0", FCVAR_CHEAT );

JockeyScan::JockeyScan( BossZombiePlayerBot *me, CNavArea *currentTargetArea )
{
	m_me = me;
	m_currentTargetArea = currentTargetArea;
	m_targetArea = NULL;
	
	m_fScore = 0.0f;
}

bool JockeyScan::operator() ( CNavArea *baseArea )
{
	TerrorNavArea *area = static_cast< TerrorNavArea * >( baseArea );
	TerrorNavArea *fromArea = static_cast< TerrorNavArea * >( baseArea->GetParent() );

	// don't stay in my current area - we're trying to escape somewhere else
	if ( area == m_me->GetLastKnownArea() )
	{
		return true;
	}

	// if we can't reach this area don't investigate further
	JockeyRidePathCost reachable( m_me, true );
	if ( reachable( area, fromArea, NULL, NULL, 1.0f ) < 0.0f )
	{
		return false;
	}

	// how many enemies can see this area
	int enemyCount = 0;
	for( int i=0; i<NUM_SURVIVOR_CHARACTERS; ++i )
	{
		if ( m_me->GetJockeyVictim() && m_me->GetJockeyVictim()->GetCharacter() == i )
			continue;

		if ( area->IsPotentiallyVisibleToSurvivor( (SurvivorCharacterType)i ) )
		{
			++enemyCount;
		}
	}

	float fScore = 0.0f;

	CTerrorPlayer *pClosestSurvivor = TheDirector->GetTacticalServices()->GetClosestSurvivor( area->GetCenter() );
	float fRange = pClosestSurvivor ? ( pClosestSurvivor->GetAbsOrigin() - area->GetCenter() ).Length() : 0.0f;

	fScore += fRange * z_jockey_area_range_factor.GetFloat();

	if ( m_currentTargetArea )
	{
		fScore -= ( m_currentTargetArea->GetCenter() - area->GetCenter() ).Length() * z_jockey_area_current_factor.GetFloat(); 
	}

	if ( area->IsDamaging() )
	{
		fScore += z_jockey_area_hazard_bonus.GetFloat();
	}

	fScore += ( 4 - enemyCount ) * z_jockey_area_visibility_factor.GetFloat();

	if ( z_jockey_debug.GetBool() )
	{
		CFmtStr msg;
		NDebugOverlay::Text( area->GetCenter() + Vector(0,0,3), msg.sprintf("%2.2f", fScore ), false, 3.0f );
	}

	if ( fScore > m_fScore )
	{
		m_fScore = fScore;
		m_targetArea = area;
	}

	return true;
}

//----------------------------------------------------------------------------------------------
ActionResult< Jockey > JockeyAttack::Update( Jockey *me, float interval )
{
	//IBody *body = me->GetBodyInterface();
	//ILocomotion *mover = me->GetLocomotionInterface();

	// If we're mid-ride, giddyup
	if ( me->IsJockeyAttacker() )
	{
		bool bArrivedAtTarget = false;
		if ( m_pTargetArea )
		{
			if ( me->GetJockeyVictim()->GetAbsOrigin().DistToSqr( m_pTargetArea->GetCenter() ) < ( 40.0f * 40.0f ) )
			{
				bArrivedAtTarget = true;
			}
		}

		if ( !m_rescanRunTimer.HasStarted() || m_rescanRunTimer.IsElapsed() || bArrivedAtTarget || m_pTargetArea == NULL )
		{
			CNavArea *pNewTargetArea = NULL;

			// If that failed, try to find a location far from survivors
			if ( pNewTargetArea == NULL )
			{
				JockeyScan jockeyScan( me, m_pTargetArea );
				SearchSurroundingAreas( me->GetLastKnownArea(), me->GetAbsOrigin(), jockeyScan, JockeyRideScanDistance.GetFloat() );

				if ( jockeyScan.m_targetArea != NULL )
				{
					pNewTargetArea = jockeyScan.m_targetArea;
				}
			}

			// If we've found a new area to head towards, update our target
			if ( pNewTargetArea != NULL )
			{
				JockeyRidePathCost cost( me, true );
				m_followPath.Compute( me, pNewTargetArea->GetCenter(), cost );
				m_pTargetArea = pNewTargetArea;
			}

			m_rescanRunTimer.Start( JockeyRideScanInterval.GetFloat() );
		}

		// If we've found a place to head, head there
		if ( m_pTargetArea )
		{
			if ( z_jockey_debug.GetBool() )
			{
				NDebugOverlay::HorzArrow( me->GetJockeyVictim()->GetAbsOrigin(), m_pTargetArea->GetCenter(), 1.0f, 255, 255, 0, 255, true, 0.2f );
			}

			m_followPath.Update( me );
		}

		if ( !m_rescanRunTimer.HasStarted() )
		{
			m_rescanRunTimer.Start( JockeyRideScanInterval.GetFloat() );
		}

		return Continue();
	}

	if ( me->ShouldRetreatToCover() )
	{
		// TODO: Need some kind of retreat behavior for jockeys
	}

	// select our victim
	CTerrorPlayer *pNewTarget = me->ChooseVictim( m_victim, CHOOSE_VICTIM_IGNORE_INCAP );
	if ( m_victim != pNewTarget )
	{
		ClearTargetVisibleCache();
	}
	m_victim = pNewTarget;

	if ( m_victim.Get() == NULL || !m_victim->IsAlive() )
	{
		return Continue();
	}

	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability == NULL )
	{
		return Done( "No ability!" );
	}

	// if we're on a ladder, just follow our path until we're off of it
	if ( m_chasePath.IsValid() && me->GetLocomotionInterface()->IsUsingLadder() )
	{
		JockeyRidePathCost cost( me, false );
		m_chasePath.Update( me, m_victim, cost );
		return Continue();
	}

	// If we're close enough to the victim, see if we're clear for a direct leap at them
	if ( ability->IsAbilityReadyToFire() && me->IsRangeLessThan( m_victim, JockeyLeapRange.GetFloat() ) )
	{
		if ( IsTargetVisible( me ) )
		{
			//Msg( "%2.2f LEAP VICTIM\n", gpGlobals->curtime );

			me->GetBodyInterface()->AimHeadTowards( m_victim, IBody::IMPORTANT, 1.0f );
			return SuspendFor( new JockeyLeap( m_victim ), "Leaping!" );
		}
		//Msg( "%2.2f LEAP VICTIM FAILED\n", gpGlobals->curtime );
	}


	// If we're not leaping, just move towards the target
	JockeyRidePathCost cost( me, false );
	m_chasePath.Update( me, m_victim, cost );

	// If we don't have a valid path but have LoS, just move towards them.
	if ( !m_chasePath.IsValid() && IsTargetVisible( me ) )
	{
		// no valid path - just move directly towards them
		me->GetBodyInterface()->AimHeadTowards( m_victim, IBody::IMPORTANT, 1.0f );
		me->GetLocomotionInterface()->Approach( m_victim->GetAbsOrigin() );
	}

	if ( !me->GetLocomotionInterface()->IsUsingLadder() )
	{
		// start swinging if we get close 
		const float attackRange = 50.0f;
		if ( me->IsRangeLessThan( m_victim, attackRange ) )
		{
			me->PressMeleeButton();
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Jockey > JockeyAttack::OnInjured( Jockey *me, const CTakeDamageInfo &info )
{
#if 0 
	// if I'm hurt badly or out of range, retreat
	// if ( me->GetHealth() < 0.5f * me->GetMaxHealth() || ( m_victim && me->IsRangeGreaterThan( m_victim, ZombieJockeyLungeDistance.GetFloat() ) ) )

	// ignore fire for retreating purposes
	if ( !( info.GetDamageType() & DMG_BURN ) )
	{
		// if I'm really close, don't retreat, go for it
		if ( !m_victim || me->IsRangeGreaterThan( m_victim, JockeyCommittedAttackRange.GetFloat() ) )
		{
			// get outta there!
			return TrySuspendFor( new JockeyLeapToCover, RESULT_IMPORTANT, "Ouch! Fleeing to cover!" );
		}
	}
#endif

	// take it and attack anyway
	return TryToSustain( RESULT_IMPORTANT );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Jockey > JockeyAttack::OnContact( Jockey *me, CBaseEntity *other, CGameTrace *result )
{
	CTerrorPlayer *player = ToTerrorPlayer( other );
	if ( player && player->GetTeamNumber() == TEAM_SURVIVOR && !player->IsIncapacitated() )
	{
		// don't change targets if our victim is "IT"
		if ( m_victim.Get() == NULL || !m_victim->IsPlayer() || !ToTerrorPlayer( m_victim )->IsIT() )
		{
			// change targets
			m_victim = player;
		}
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Jockey > JockeyAttack::OnShoved( Jockey *me, CBaseEntity *pusher )
{
	const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( pusher );

	if ( attackingPlayer && m_victim.Get() && m_victim.Get()->IsImmobilized() )
	{
		// Send a jockey punched event
		IGameEvent *event = gameeventmanager->CreateEvent( "jockey_punched" );
		if ( event )
		{
			event->SetInt( "userid", attackingPlayer->GetUserID() );
			event->SetInt( "jockeyuserid", me->GetUserID() );
			event->SetBool( "islunging", false );
			gameeventmanager->FireEvent( event );
		}
	}

	// get outta there!
	//return TrySuspendFor( new JockeyLeapToCover, RESULT_IMPORTANT, "Ooof! Fleeing to cover!" );
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
/**
 * Commanded to attack, probably due to Jockey vomit IT
 */
EventDesiredResult< Jockey > JockeyAttack::OnCommandAttack( Jockey *me, CBaseEntity *victim )
{
	if ( victim->IsPlayer() && victim->GetTeamNumber() != TEAM_L4D1_SURVIVOR )
	{
		m_victim = ToTerrorPlayer( victim );

		// don't change targets for a bit
		//m_reconsiderAttackTargetTimer.Start( 3.0f );
	}

	return TryContinue();
}

//----------------------------------------------------------------------------------------------
/**
 * Move in to attack at all cost
 */
EventDesiredResult< Jockey > JockeyAttack::OnCommandAssault( Jockey *me )
{
	return TryChangeTo( new JockeyAssault, RESULT_CRITICAL, "Assault!" );
}


//----------------------------------------------------------------------------------------------
/**
 * For debugging
 */
EventDesiredResult< Jockey > JockeyAttack::OnCommandApproach( Jockey *me, const Vector &pos, float range )
{
	return TrySuspendFor( new BehaviorMoveTo< Jockey, InfectedPathCost >( pos ), RESULT_CRITICAL, "Debug move to" );
}

//----------------------------------------------------------------------------------------------

bool JockeyAttack::IsTargetVisible( Jockey *me )
{
	if ( m_iTargetVisibilityFrame != gpGlobals->framecount )
	{
		trace_t result;
		NextBotTraversableTraceFilter filter( me, ILocomotion::IMMEDIATELY );

		// use a small hull since we cannot simulate collision resolution and avoidance along the way
		const float probeSize = 0.25f * me->GetBodyInterface()->GetHullWidth();
		const float probeZ = me->GetLocomotionInterface()->GetStepHeight();

		Vector hullMin( -probeSize, -probeSize, probeZ );
		Vector hullMax( probeSize, probeSize, me->GetBodyInterface()->GetHullHeight() );
		UTIL_TraceHull( me->WorldSpaceCenter(), m_victim->WorldSpaceCenter(), hullMin, hullMax, me->GetBodyInterface()->GetSolidMask(), &filter, &result );

		m_bCachedTargetVisibility = !result.DidHit();
		m_iTargetVisibilityFrame = gpGlobals->framecount;
	}

	return m_bCachedTargetVisibility;
}