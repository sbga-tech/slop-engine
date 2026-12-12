// Tongue.cpp
// The Smoker ability to grab and pull with their tongue
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"
#include "namedpoints.h"
static ServerHooks::CNamedPoint s_CTongue_UpdateTongueTarget( "CTongue::UpdateTongueTarget",
	ServerHooks::Type::Entity, ServerHooks::Type::Void );
#include "zoneswitches.h"

#include "abilities/tongue.h"
#include "datacache/imdlcache.h"
#include "takedamageinfo.h"
#include "sharedfunctorutils.h"
#include "terroractivities.h"
#include "in_buttons.h"
#include "weapons/terrorweapon.h"

#include "terrorplayer.h"
#include "functorutils.h"
#include "eventlog.h"
#include "zombiemanager.h"
#include "terrorfunctorutils.h"
#include "basepropdoor.h"
#include "particle_parse.h"
#include "terrorgamerules.h"
#include "rumble_shared.h"

#include "querycache.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
ConVar TongueAllowVoluntaryRelease( "tongue_allow_voluntary_release", "0", FCVAR_CHEAT, "Can a Smoker let go with his tongue by clicking or turning away?" );
ConVar TongueBendPointDeflection( "tongue_bend_point_deflection", "5", FCVAR_CHEAT, "How far off the first obstacle the tongue bends." );
ConVar TongueBreakFromDamageAmount( "tongue_break_from_damage_amount", "50", FCVAR_CHEAT, "How much damage to the smoker makes him let go of his victim." );
ConVar TongueConeStartTolerance( "tongue_cone_start_tolerance", ".1", FCVAR_CHEAT, "How wide the cone is for a tongue hit." );
ConVar TongueVersusConeStartTolerance( "tongue_vs_cone_start_tolerance", "0.015", FCVAR_CHEAT, "How wide the cone is for a tongue hit in versus." );
ConVar TongueDebug( "tongue_debug", "0", FCVAR_CHEAT, "Print debug info for tongue" );
ConVar TonguePlayerDroppingToGroundTime( "tongue_player_dropping_to_ground_time", "1", FCVAR_CHEAT, "How long after the tongue disconnects will a player need to wait." );
ConVar TongueDroppingToGroundTime( "tongue_dropping_to_ground_time", "2", FCVAR_CHEAT, "A miss or a wall hit will wait this long before pulling back." );
ConVar TongueFlySpeed( "tongue_fly_speed", "1000", FCVAR_CHEAT, "How fast a tongue flies through the air." );
ConVar TongueHealth( "tongue_health", "100", FCVAR_CHEAT, "Tongue health" );
ConVar TongueLOSForgivenessTime( "tongue_los_forgiveness_time", "1.0", FCVAR_CHEAT, "A traveling tongue can lose LOS for this amount of time and still hit." );
ConVar TongueNoProgressChokeEarlyDelay( "tongue_no_progress_choke_early_delay", "1.5", FCVAR_CHEAT, "We won't think about ground choking for this long after the hit. So this plus TongueNoProgressChokeTime equals the earliest start of a ground choke." );
ConVar TongueNoProgressChokeEarlyAmbushDelay( "tongue_no_progress_choke_early_ambush_delay", "0.5", FCVAR_CHEAT, "Use a smaller delay if the smoker started choking us from behind. So this plus TongueNoProgressChokeTime equals the earliest start of a ground choke in the event of an ambush." );
ConVar TongueNoProgressChokeTime( "tongue_no_progress_choke_time", ".5", FCVAR_CHEAT, "If our victim doesn't make tongue_no_progress_tolerance progress towards in this time, start to hurt him." );
ConVar TongueNoProgressDamageInterval( "tongue_no_progress_damage_interval", ".5", FCVAR_CHEAT, "How long of the victim making no progress until we start choking him." );
ConVar TongueNoProgressBreakInterval( "tongue_no_progress_break_interval", "10", FCVAR_CHEAT, "How long of the victim making no progress until we break the tongue." );
ConVar TongueNoProgressTolerance( "tongue_no_progress_tolerance", "25", FCVAR_CHEAT, "If our victim doesn't make this much progress in tongue_no_progress_release_time, start to hurt him." );
ConVar TongueRange( "tongue_range", "750", FCVAR_CHEAT, "How far a smoker can shoot his tongue." );
ConVar TongueUnbend( "tongue_unbend", "1", FCVAR_CHEAT, "Can the smoker tongue unbend?" );
ConVar TongueVerticalChokeDot( "tongue_vertical_choke_dot", "0", FCVAR_CHEAT, "DotProduct between tongue and vertical required to start choking." );
ConVar TongueVerticalChokeHeight( "tongue_vertical_choke_height", "40", FCVAR_CHEAT, "Need to have victim this high off ground to choke him." );
ConVar TongueVerticalChokeTimeOffGround( "tongue_vertical_choke_time_off_ground", ".5", FCVAR_CHEAT, "Need to have victim off ground for this long to choke him." );
extern ConVar TongueHitDelay;
extern ConVar TongueMissDelay;

ConVar TongueChokeDamageInterval("tongue_choke_damage_interval", "1", FCVAR_CHEAT, "How often the choke does damage." );
ConVar TongueChokeDamageAmount("tongue_choke_damage_amount", "10", FCVAR_CHEAT, "How much damage the choke does." );
ConVar TongueDragDamageAmount("tongue_drag_damage_amount", "3", FCVAR_CHEAT, "How much damage the tongue drag does." );
ConVar TongueReleaseFatiguePenalty("tongue_release_fatigue_penalty","2500", FCVAR_CHEAT, "How much fatigue the victim gets when released, to slow him down.");

ConVar TongueForceBreak( "tongue_force_break", "0", FCVAR_CHEAT, "Force an existing attached tongue to break, for debugging" );

extern ConVar target_scan_use_query_cache;

//--------------------------------------------------------------------------------------------------------

// Alternate version of CTraceFilterSimpleListNoGhosts::ShouldHitEntity, used in a CTraceFilterSimple
bool CTraceFilterSimpleListNoGhosts_ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
{
	CTerrorPlayer *player = ToTerrorPlayer( EntityFromEntityHandle( pHandleEntity ) );
	if ( player && player->IsGhost() )
		return false;

	return true;
}

// Alternate version of CTraceFilterSimpleListNoInfectedOrGhosts::ShouldHitEntity, used in a CTraceFilterSimple
bool CTraceFilterSimpleListNoInfectedOrGhosts_ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
{
	CBaseEntity *pEnt = EntityFromEntityHandle( pHandleEntity );
	if ( pEnt )
	{
		Infected *pInfected = pEnt->MyInfectedPointer();
		if ( pInfected != NULL )
			return false;
	}

	return CTraceFilterSimpleListNoGhosts_ShouldHitEntity( pHandleEntity, contentsMask );
}


template< class PlayerType >
class TongueTargetScan : public TargetScan< PlayerType >
{
public:
	TongueTargetScan( PlayerType *me, int team, float aimTolerance, float maxRange ) : TargetScan< PlayerType >( me, team, aimTolerance, maxRange )
	{
		m_maxRangeSquared = maxRange * maxRange;
		m_bestDistSqr = FLT_MAX;
		m_bUseOldScan = ( me->IsBot() );
		m_vecMyEyePosition = me->EyePosition();
	}

	virtual ~TongueTargetScan()
	{
	}

	virtual bool operator() ( PlayerType *them )
	{
		VPROF( "TargetScan()" );
		if ( m_bUseOldScan )
		{
			return TargetScan< PlayerType >::operator()( them );
		}

		if ( them != TargetScan<PlayerType>::m_me && 
			them->IsAlive() && 
			IsASurvivorTeam( them->GetTeamNumber() ) &&
			IsPotentialTarget( them ) )
		{
			// simplified range check
			Vector vecDist = m_vecMyEyePosition - them->WorldSpaceCenter();

			if ( vecDist.LengthSqr() > m_maxRangeSquared )
			{
				// too far away
				return true;
			}

			if ( !TargetScan<PlayerType>::m_me->FInViewCone( them->WorldSpaceCenter() ) )
			{
				return true;
			}

			Vector start = m_vecMyEyePosition;
			Vector end = start + this->m_viewForward * this->m_maxRange;

			// find the nearest point on our view line to their WorldSpaceCenter
			Vector vecClosestToCenter;
			CalcClosestPointOnLine( them->WorldSpaceCenter(), start, end, vecClosestToCenter );

			if ( TongueDebug.GetInt() >= 2 )
			{
				NDebugOverlay::Line( start, end, 0, 0, 255, true, 0.1f );
				NDebugOverlay::Line( them->WorldSpaceCenter(), vecClosestToCenter, 0, 255, 0, true, 0.1f );
			}

			// find the closest point on their collision box to that point
			Vector vecClosestPointOnBBox;
			them->CollisionProp()->CalcNearestPoint( vecClosestToCenter, &vecClosestPointOnBBox );

			if ( TongueDebug.GetInt() >= 2 )
			{
				NDebugOverlay::Line( vecClosestToCenter, vecClosestPointOnBBox, 255, 0, 255, true, 0.1f );
			}

			// We have to be able to see their eyes for the tongue to hit
			if ( !IsTargetVisible( them ) )
			{
				return true;
			}

			Vector to = vecClosestPointOnBBox - m_vecMyEyePosition;
			to.NormalizeInPlace();

			float dot;
			dot = this->ViewDot( to );
			if ( dot < this->m_closeDot )
			{
				// outside of the cone
				return true;
			}
	
			if ( TongueDebug.GetInt() >= 1 )
			{
				Msg( "target %s - range: %.1f - dot: %.3f \n", them->GetPlayerName(), to.Length(), dot );
			}

			if ( dot > this->m_bestDot )
			{
				this->m_bestDot = dot;
				TargetScan<PlayerType>::m_target = them;
			}			
		}

		return true;
	}

protected:
	/**
	 * Is the given actor a visible target?
	 */
	virtual bool IsTargetVisible( PlayerType *them ) const
	{
		// Instead of checking IsAbleToSee, we are going to just check LOS, 
		// and only to the neck so we don't target the feet and then get 
		// a blocked shot to the neck.  And furthermore, we are going to add Grates
		// to catch things you can see through but not really get a tongue through.

		MDLCACHE_CRITICAL_SECTION();
		
		if ( target_scan_use_query_cache.GetBool() )
		{
			ShouldHitFunc_t traceFilterFunc = 
				CTerrorGameRules::HasPlayerControlledZombies() ? 
				CTraceFilterSimpleListNoInfectedOrGhosts_ShouldHitEntity : 
				CTraceFilterSimpleListNoGhosts_ShouldHitEntity;
			return IsLineOfSightBetweenTwoEntitiesClear( TargetScan<PlayerType>::m_me, EOFFSET_MODE_EYEPOSITION, them, EOFFSET_MODE_EYEPOSITION, TargetScan<PlayerType>::m_me, COLLISION_GROUP_NONE, TONGUE_TARGETING_MASK, traceFilterFunc, 0.1f, true );
		}

		trace_t trace;
		ITraceFilter *pFilter;
		CTraceFilterSimpleListNoGhosts traceFilter( COLLISION_GROUP_NONE );
		CTraceFilterSimpleListNoInfectedOrGhosts traceFilter_Vs( COLLISION_GROUP_NONE );

		if ( CTerrorGameRules::HasPlayerControlledZombies() )
		{
			traceFilter_Vs.AddEntityToIgnore( TargetScan<PlayerType>::m_me );
			pFilter = &traceFilter_Vs;
		}
		else
		{
			traceFilter.AddEntityToIgnore( TargetScan<PlayerType>::m_me );
			pFilter = &traceFilter;
		}

		UTIL_TraceLine( TargetScan<PlayerType>::m_me->EyePosition(), them->EyePosition(), TONGUE_TARGETING_MASK, pFilter, &trace );
		if ( trace.fraction < 1.0f  &&  trace.m_pEnt != them )
			return false;

		return true;
	}

	/**
	 * Is the given player a possible target at all?
	 */
	virtual bool IsPotentialTarget( PlayerType *them ) const
	{
		if ( them->IsGhost() )
			return false;

		if ( them->IsIncapacitated() )
			return false; // No incaps

		if ( them->IsPounceVictim() )
			return false; // No people wrestling with hunters

		if ( them->IsPummelVictim() )
			return false; // No people being beaten by chargers

		if ( them->IsTongueVictim() )
			return false; // No people already constricted by another smoker.

		if ( them->IsFallingFromLedge() )
			return false; // No catching them as they plummet

		if ( them->GetFlags() & (FL_ONTRAIN|FL_FROZEN) )
			return false; // No people who aren't allowed to move

		return true;
	}

	float m_maxRangeSquared;
	float m_bestDistSqr;
	bool m_bUseOldScan;
	Vector m_vecMyEyePosition;
	float m_flBestScore;
};


//--------------------------------------------------------------------------------------------------------
class CTraceFilterTongue : public CTraceFilterSimple
{
public:
	CTraceFilterTongue( const IHandleEntity *passentity, int collisionGroup )
		: CTraceFilterSimple( passentity, collisionGroup )
	{
	}

	// Ignore all players but Tanks.  Basically CTraceFilterNoNPCsOrPlayer with that extra check
	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		if ( CTraceFilterSimple::ShouldHitEntity( pHandleEntity, contentsMask ) )
		{
			CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
			if ( !pEntity )
				return NULL;

			if( ToTerrorPlayer(pEntity) && ToTerrorPlayer(pEntity)->IsA( ZOMBIE_TANK ) )
				return true; // We only hit tanks

			if( pEntity->MyCombatCharacterPointer() )
				return false; // NextBots aren't NPCs either

			return true;
		}
		return false;
	}
};


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( Tongue, DT_AbilityTongue )


//--------------------------------------------------------------------------------------------------------
BEGIN_NETWORK_TABLE( CTongue, DT_AbilityTongue )
	SendPropInt( SENDINFO(m_tongueGrabStartingHealth) ),
	SendPropFloat( SENDINFO(m_tongueHitRange) ),
	SendPropFloat( SENDINFO(m_tongueHitTimestamp) ),
	SendPropBool( SENDINFO(m_tongueHitWasAmbush) ),
	SendPropFloat( SENDINFO(m_tongueVictimDistance) ),
	SendPropFloat( SENDINFO(m_tongueVictimPositionTime) ),
	SendPropFloat( SENDINFO(m_tongueVictimLastOnGroundTime) ),
	SendPropEHandle( SENDINFO(m_potentialTarget) ),
	SendPropEHandle( SENDINFO(m_currentTipTarget) ),
	SendPropInt( SENDINFO( m_tongueState) ),
	SendPropInt( SENDINFO( m_bendPointCount) ),
	SendPropVector( SENDINFO( m_tipPosition ) ),
	SendPropArray( SendPropVector( SENDINFO_ARRAY(m_bendPositions), -1, SPROP_COORD), m_bendPositions ),
END_NETWORK_TABLE()


//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( ability_tongue, CTongue );

BEGIN_DATADESC( CTongue )
	DEFINE_ARRAY( m_bendPositions, FIELD_VECTOR, MAX_TONGUE_BEND_POINTS ),
END_DATADESC()


//--------------------------------------------------------------------------------------------------------
CTongue::CTongue()
{
}


//--------------------------------------------------------------------------------------------------------
CTongue::~CTongue()
{
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnCreate( CTerrorPlayer *owner )
{
	StartActivationTimer( 0.0f );
	m_tongueGrabStartingHealth = 0;
	m_tongueVictimPositionTime = 0;

	m_potentialTarget.Set( NULL );

	m_tongueHitRange = 0;
	m_tongueHitTimestamp = 0;
	m_tongueHitWasAmbush = false;

	m_tongueState = STATE_TONGUE_IN_MOUTH;

	m_pulledSurvivor = INVALID_SURVIVOR_CHARACTER;
	m_hungSurvivor = INVALID_SURVIVOR_CHARACTER;

	BaseClass::OnCreate( owner );
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnDestroy( void )
{
	State_Transition( STATE_TONGUE_IN_MOUTH );
	UpdateStats();
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnOwnerLeaveActiveState( void )
{
	if ( m_tongueState == STATE_TONGUE_IN_MOUTH )
	{
		UTIL_Remove( this );
	}
	else
	{
		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		SetThink( &CTongue::SUB_Remove );
		SetNextThink( gpGlobals->curtime + 2.0f );
	}
}


//--------------------------------------------------------------------------------------------------------
// Send to everyone
int CTongue::ShouldTransmit( const CCheckTransmitInfo *pInfo )
{
	return FL_EDICT_ALWAYS;
}


//--------------------------------------------------------------------------------------------------------
void CTongue::UpdateStats( void )
{
	if ( m_tongueState == STATE_TONGUE_ATTACHED_TO_TARGET )
	{
		return;
	}

	CTerrorPlayer *owner = GetOwner();
	if ( !owner )
	{
		return;
	}

	if ( m_hungSurvivor != INVALID_SURVIVOR_CHARACTER )
	{
		owner->OnChokedSurvivor( m_hungSurvivor );
		m_hungSurvivor = m_pulledSurvivor = INVALID_SURVIVOR_CHARACTER;
	}
	else if ( m_pulledSurvivor != INVALID_SURVIVOR_CHARACTER )
	{
		owner->OnPulledSurvivor( m_pulledSurvivor );
		m_pulledSurvivor = INVALID_SURVIVOR_CHARACTER;
	}
}


//--------------------------------------------------------------------------------------------------------
int CTongue::GetNumSegments( void ) const
{
	if ( m_tongueState != STATE_TONGUE_ATTACHED_TO_TARGET )
		return 0;

	return m_bendPointCount + 1;
}


//--------------------------------------------------------------------------------------------------------
Vector CTongue::GetSegmentStart( int segment ) const
{
	if ( segment == 0 )
	{
		CTerrorPlayer *owner = GetOwner();
		if ( owner )
		{
			int iAttachment = owner->LookupAttachment( "smoker_mouth" );
			Vector pos;
			QAngle tmpAngles;
			owner->GetAttachment( iAttachment, pos, tmpAngles );
			return pos;
		}

		return vec3_origin;
	}

	return m_bendPositions[segment - 1];
}


//--------------------------------------------------------------------------------------------------------
Vector CTongue::GetSegmentEnd( int segment ) const
{
	if ( segment >= m_bendPointCount )
	{
		CTerrorPlayer *owner = GetOwner();
		if ( owner )
		{
			CTerrorPlayer *victim = owner->GetTongueVictim();
			if ( victim )
			{
				Vector pos;
				QAngle tmpAngles;
				int iAttachment = victim->LookupAttachment( "medkit" );
				victim->GetAttachment( iAttachment, pos, tmpAngles );
				return pos;
			}
		}

		return vec3_origin;
	}

	return m_bendPositions[segment];
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnTouch( CBaseEntity *other )
{
	// If we touch our victim, start a ground choke.
	CTerrorPlayer *owner = GetOwner();
	if( owner == NULL )
		return;

	CTerrorPlayer *victim = owner->GetTongueVictim();
	if( other != victim )
		return;

	if( victim == NULL )
		return;

	if ( !victim->IsHangingFromTongue() )
	{
		// First time we've touched them
		owner->DoAnimationEvent( PLAYERANIMEVENT_SMOKER_TONGUE_MELEE );
	}

	victim->SetReachedTongueOwner( true );
	victim->OnStartHangingFromTongue( GROUND_CHOKE );
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnTongueShot( CTerrorPlayer *shooter, float damage, const Vector &pos, const Vector &bulletDir )
{
	CTerrorPlayer *owner = GetOwner();
	if ( !owner || !owner->GetTongueVictim() )
		return;

	AbilityDebug( owner->GetTongueVictim(), "Tongue took %f damage (was %f/%f).", damage, m_tongueHealth, TongueHealth.GetFloat() );

	{
		CDisablePredictionFiltering sendToShooter;
		QAngle bloodAngles;
		VectorAngles( bulletDir, bloodAngles );
		DispatchParticleEffect( "blood_impact_smoker_01", pos, bloodAngles );
	}

	m_tongueHealth -= damage;
	if ( m_tongueHealth <= 0.0f )
	{
		if( owner->GetTongueVictim()->IsHangingFromTongue() )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "choke_stopped" );
			if ( event )
			{
				if ( shooter )
				{
					event->SetInt("userid", shooter->GetUserID() );
				}
				event->SetInt("victim", owner->GetTongueVictim()->GetUserID() );
				event->SetInt("smoker", owner->GetUserID() );
				event->SetInt("release_type", TOUNGE_RELEASE_TONGUE_HURT );

				gameeventmanager->FireEvent( event );
				//ConColorMsg( Color( 255, 255, 0, 255 ), "%0.1f: choke_stopped (shot tongue)\n", gpGlobals->curtime );
			}
		}
		else
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "tongue_pull_stopped" );
			if( event )
			{
				if( shooter )
				{
					event->SetInt("userid", shooter->GetUserID() );
				}
				event->SetInt("victim", owner->GetTongueVictim()->GetUserID() );
				event->SetInt("smoker", owner->GetUserID() );
				event->SetInt("release_type", TOUNGE_RELEASE_TONGUE_HURT );

				gameeventmanager->FireEvent( event );
				//ConColorMsg( Color( 255, 255, 0, 255 ), "%0.1f: tongue_pull_stopped (shot tongue)\n", gpGlobals->curtime );
			}
		}

		// we broke!
		AbilityDebug( owner->GetTongueVictim(), "Tongue letting go because of damage." );

		float flAbilityDelay = GetAbilityActivationDelay();

		owner->ReleaseTongueVictim();
		StartActivationTimer( flAbilityDelay );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTongue::OnOwnerTakeDamage( const CTakeDamageInfo &info )
{
	CTerrorPlayer *owner = GetOwner();
	if( owner == NULL )
		return;

	// Smoker damage doesn't break the tongue in survival
	if ( CTerrorGameRules::IsSurvivalMode() )
		return;

	bool bFireDamage = ( info.GetDamageType() & DMG_BURN ) ? true : false;
	if( owner->IsAlive()  &&  owner->GetTongueVictim()  &&  !bFireDamage && owner->GetHealth() < (m_tongueGrabStartingHealth - TongueBreakFromDamageAmount.GetInt()) )
	{
		CTerrorPlayer *pShooter = ToTerrorPlayer( info.GetAttacker() );

		if( owner->GetTongueVictim()->IsHangingFromTongue() )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "choke_stopped" );
			if( event )
			{
				if ( pShooter )
				{
					event->SetInt("userid", pShooter->GetUserID() );
				}
				event->SetInt("victim", owner->GetTongueVictim()->GetUserID() );
				event->SetInt("smoker", owner->GetUserID() );
				event->SetInt("release_type", TOUNGE_RELEASE_Z_HURT );

				gameeventmanager->FireEvent( event );
				//ConColorMsg( Color( 255, 255, 0, 255 ), "%0.1f: choke_stopped (shot smoker)\n", gpGlobals->curtime );
			}
		}
		else
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "tongue_pull_stopped" );
			if( event )
			{
				if( pShooter )
				{
					event->SetInt("userid", pShooter->GetUserID() );
				}
				event->SetInt("victim", owner->GetTongueVictim()->GetUserID() );
				event->SetInt("smoker", owner->GetUserID() );
				event->SetInt("release_type", TOUNGE_RELEASE_Z_HURT );

				gameeventmanager->FireEvent( event );
				//ConColorMsg( Color( 255, 255, 0, 255 ), "%0.1f: tongue_pull_stopped (shot smoker)\n", gpGlobals->curtime );
			}
		}

		AbilityDebug( owner->GetTongueVictim(), "Tongue letting go for taking too much damage." );

		float flAbilityDelay = GetAbilityActivationDelay();

		owner->ReleaseTongueVictim();
		StartActivationTimer( flAbilityDelay );

		// If we take enough damage that we need to release, we'll die as well.  And using the same info details so they get credit.
		// doesn't happen in Versus
		if ( !CTerrorGameRules::HasPlayerControlledZombies() )
		{
			CTakeDamageInfo infoCopy = info;
			infoCopy.AddDamage( owner->GetHealth() );
			owner->TakeDamage( infoCopy );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTongue::UpdateTongueTarget( void )
{
	return s_CTongue_UpdateTongueTarget.Invoke( [&]() -> void
	{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return;

	MDLCACHE_CRITICAL_SECTION();

	float flTongueConeStartTolerance = ( CTerrorGameRules::HasPlayerControlledZombies() ) ? TongueVersusConeStartTolerance.GetFloat() : TongueConeStartTolerance.GetFloat();
	TongueTargetScan<CTerrorPlayer> targetFinder( owner, TEAM_SURVIVOR, flTongueConeStartTolerance, TongueRange.GetFloat() );
	ForEachTerrorPlayer( targetFinder );

	CBaseEntity *oldTarget = m_potentialTarget.Get();
	m_potentialTarget = targetFinder.GetTarget();

	if ( TongueDebug.GetInt() >= 2 && m_potentialTarget.Get() )
	{
		NDebugOverlay::EntityBounds( m_potentialTarget.Get(), 255, 0, 0, 50, 0.1 );
	}

	if ( !IsTongueActive()  &&  ( oldTarget != m_potentialTarget.Get() ) )
	{
		if ( m_potentialTarget.Get() )
		{		
			AbilityDebug( targetFinder.GetTarget(), "Tongue targeting new victim." );
		}

		else
			AbilityDebug( "Tongue not targeting anyone." );
	}
	}, this );
}


//--------------------------------------------------------------------------------------------------------
void CTongue::ActivateAbility( void )
{
	return Named::CTongue_ActivateAbility.Invoke( [&]() -> void
	{
	if ( !IsAbilityReadyToFire() )
		return;

	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
	{
		return;
	}

	// Make sure we have a valid target
	owner->EyePositionZOnly( &m_smokerEyePositionZOnly );
	UpdateTongueTarget();

	State_Transition( STATE_TONGUE_EXTENDING );
	BaseClass::ActivateAbility();
	}, this );
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnEnterInMouthState( void )
{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
	{
		UTIL_Remove( this );
		return;
	}

	m_bendPointCount = 0;
	int tongueGroup = owner->FindBodygroupByName( "tongue" );
	if ( tongueGroup >= 0 )
	{
		owner->SetBodygroup( tongueGroup, 0 );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnUpdateInMouthState( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnLeaveInMouthState( TongueState newState )
{
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnEnterMisfireState( void )
{
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnUpdateMisfireState( void )
{
	const float MisfireDelay = 1.0f;
	if ( State_ElapsedTime() > MisfireDelay )
	{
		State_Transition( STATE_TONGUE_IN_MOUTH );
	}

	if ( m_tongueVelocity.IsZero() )
		return;

	// Mis-fired tongue still flies out and breaks glass.
	trace_t trace;
	Vector movementDirection = m_tongueVelocity;
	movementDirection.NormalizeInPlace();
	float distanceToTravel = TongueFlySpeed.GetFloat() * gpGlobals->frametime;
	Vector newPosition = m_tipPosition + ( movementDirection * distanceToTravel );
	CTraceFilterTongue filter( NULL, COLLISION_GROUP_NONE );
	UTIL_TraceLine( m_tipPosition, newPosition, TONGUE_TRAVELING_MASK, &filter, &trace );

	// break any glass in our path and re-trace
	if ( trace.fraction < 1.0f )
	{
		if ( trace.m_pEnt && IsFlimsy( trace.m_pEnt ) )
		{
			CTakeDamageInfo info( this, GetOwner(), 10, DMG_CLUB );
			CalculateMeleeDamageForce( &info, movementDirection, m_tipPosition );
			ClearMultiDamage();
			trace.m_pEnt->DispatchTraceAttack( info, movementDirection, &trace );
			ApplyMultiDamage();

			if ( trace.m_pEnt->m_iHealth <= 0 )
			{
				UTIL_TraceLine( m_tipPosition, newPosition, TONGUE_TRAVELING_MASK, &filter, &trace );
			}
		}
	}

	m_tipPosition = trace.endpos;

	if ( trace.fraction < 1.0f )
	{
		// If we hit something, the tongue sticks to it
		m_tongueVelocity.Init();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnLeaveMisfireState( TongueState newState )
{
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnEnterExtendingState( void )
{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return;

	m_currentTipTarget = GetCurrentTongueTarget();

	int tongueGroup = owner->FindBodygroupByName( "tongue" );
	owner->SetBodygroup( tongueGroup, 1 );
	m_bendPointCount = 0;
	m_tipPosition = m_smokerEyePositionZOnly;

	Vector forward;
	owner->EyeVectors( &forward );
	m_tongueVelocity = forward * TongueFlySpeed.GetFloat();

	StartActivationTimer( TongueMissDelay.GetFloat() );

	m_tipOutOfLOSTimer.Invalidate();

	owner->Vocalize("SmokerZombie.TongueAttack");
	owner->DoAnimationEvent( PLAYERANIMEVENT_SMOKER_TONGUE_SHOOT );
	CBaseCombatWeapon *weapon = owner->GetActiveWeapon();
	if ( weapon )
	{
		weapon->SendWeaponAnim( ACT_VM_TONGUE );
	}

	IGameEvent * event = gameeventmanager->CreateEvent( "ability_use" );
	if ( event )
	{
		event->SetInt( "userid", owner->GetUserID() );
		event->SetString( "ability", GetClassname() );
		event->SetInt( "context", ( m_currentTipTarget.Get() != NULL ) ? ( 1 ) : ( 0 ) );
		gameeventmanager->FireEvent( event );
	}

	if ( m_currentTipTarget.Get() != NULL )
	{
		AbilityDebug( m_currentTipTarget.Get(), "Tongue launching towards victim." );
	}
	else
	{
		AbilityDebug( "Tongue launching as a miss." );
		State_Transition( STATE_TONGUE_MISFIRE );
	}

	SetAbsOrigin( m_tipPosition );
	EmitSound( "SmokerZombie.TongueFly" );
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnUpdateExtendingState( void )
{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return;

	CTerrorPlayer *target = m_currentTipTarget.Get();
	if ( !target )
	{
		AbilityDebug("TONGUE: Lost target\n");
		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		return;
	}

	target->EyePositionZOnly( &m_targetEyePositionZOnly );

	// Check LOS to our victim and bail if he's been out of sight too long
	trace_t trace;

	ITraceFilter *pFilter;
	CTraceFilterSimpleListNoGhosts traceFilter( COLLISION_GROUP_NONE );
	CTraceFilterSimpleListNoInfectedOrGhosts traceFilter_Vs( COLLISION_GROUP_NONE );

	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		CBaseEntity *ignore = g_Zone.TongueIgnoreSelf ? static_cast<CBaseEntity *>( this ) : owner;
		if ( g_Zone.TongueLosPassEntity )
			traceFilter_Vs.SetPassEntity( ignore );
		else
			traceFilter_Vs.AddEntityToIgnore( ignore );
		pFilter = &traceFilter_Vs;
	}
	else
	{
		traceFilter.AddEntityToIgnore( owner );
		pFilter = &traceFilter;
	}

	UTIL_TraceLine( m_smokerEyePositionZOnly, m_targetEyePositionZOnly, TONGUE_TARGETING_MASK, pFilter, &trace );
	if ( trace.fraction < 1.0f && trace.m_pEnt != target )
	{
		if ( !m_tipOutOfLOSTimer.HasStarted() )
		{
			m_tipOutOfLOSTimer.Start();
		}
		else if ( m_tipOutOfLOSTimer.GetElapsedTime() > TongueLOSForgivenessTime.GetFloat() )
		{
			AbilityDebug("TONGUE: Lost line of sight\n");
			State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
			return;
		}
	}
	else
	{
		m_tipOutOfLOSTimer.Invalidate();
	}

	// Move the tongue tip toward the victim
	Vector movementDirection = m_targetEyePositionZOnly - m_tipPosition;
	float distanceToDestination = movementDirection.NormalizeInPlace();
	float distanceToTravel = TongueFlySpeed.GetFloat() * gpGlobals->frametime;
	distanceToTravel = MIN( distanceToTravel, distanceToDestination );
	Vector newPosition = m_tipPosition + ( movementDirection * distanceToTravel );
	CTraceFilterTongue filter( g_Zone.TongueTravelPassSelf ? this : NULL, COLLISION_GROUP_NONE );
	unsigned int travellingMask = TONGUE_TRAVELING_MASK;	// pull into a var for easier debugging of contents bits
	UTIL_TraceLine( m_tipPosition, newPosition, travellingMask, &filter, &trace );

	// break any glass in our path and re-trace
	if ( trace.fraction < 1.0f )
	{
		if ( trace.m_pEnt && IsFlimsy( trace.m_pEnt ) )
		{
			CTakeDamageInfo info( this, GetOwner(), 10, DMG_CLUB );
			CalculateMeleeDamageForce( &info, movementDirection, m_tipPosition );
			ClearMultiDamage();
			trace.m_pEnt->DispatchTraceAttack( info, movementDirection, &trace );
			ApplyMultiDamage();

			if ( trace.m_pEnt->m_iHealth <= 0 )
			{
				UTIL_TraceLine( m_tipPosition, newPosition, travellingMask, &filter, &trace );
			}
		}
	}

	m_tipPosition = trace.endpos;
	SetAbsOrigin( m_tipPosition );

	if ( trace.fraction < 1.0f )
	{
		AbilityDebug("hit geometry");
		// If we hit something, so drop to the ground early.
		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		return;
	}

	if ( (m_tipPosition.Get() - m_targetEyePositionZOnly).IsLengthLessThan( 5.0f ) )
	{
		if ( m_tipOutOfLOSTimer.HasStarted() )
		{
			// Out of LOS when we reached our victim - break
			AbilityDebug( "TONGUE: dropping because failed the last moment LOS check before grabbing." );
			State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
			return;
		}

		// If the victim is in a checkpoint, and we're not, and we're reaching through a closed checkpoint door, don't grab him.
		TerrorNavArea *survivorArea = (TerrorNavArea *)target->GetLastKnownArea();
		TerrorNavArea *smokerArea = (TerrorNavArea *)owner->GetLastKnownArea();
		if ( survivorArea && smokerArea &&
			survivorArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) != smokerArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			const float tolerance = TongueRange.GetFloat() * 2.0f;
			static CGameString doorStr( "prop_door_rotating_checkpoint" );
			CBaseEntity *door = gEntList.FindEntityByClassnameNearestFast( doorStr, owner->WorldSpaceCenter(), tolerance );
			if ( door )
			{
				CBasePropDoor *propDoor = assert_cast< CBasePropDoor * >(door);
				if ( propDoor )
				{
					if ( propDoor->IsCheckpointDoor() && (propDoor->IsDoorClosed() || propDoor->IsDoorClosing()) )
					{
						AbilityDebug( "Tongue dropping because we tried to grab through a closed checkpoint door." );
						State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
						return;
					}
				}
			}
		}

		// We hit!
		State_Transition( STATE_TONGUE_ATTACHED_TO_TARGET );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnLeaveExtendingState( TongueState newState )
{
	StopSound( "SmokerZombie.TongueFly" );
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnEnterAttachedToTargetState( void )
{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return;

	CTerrorPlayer *target = m_currentTipTarget.Get();
	if ( !target || !target->IsAlive() || !target->IsOnASurvivorTeam() )
	{	
		AbilityDebug("TONGUE: not a good target\n");
		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		return;
	}

	owner->GrabVictimWithTongue( target );
	target = owner->GetTongueVictim();
	if ( !target )
	{
		AbilityDebug( "Tongue dropping because GrabVictimWithTongue somehow failed." );
		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		return;
	}

	// Got one!  Write down our health so we can know if we need to let go from damage
	m_tongueGrabStartingHealth = owner->GetHealth();
	m_pulledSurvivor = target->GetCharacter();

	// Record the distance away so we can clock him if we get him all the way here.
	m_tongueHitRange = ( owner->GetAbsOrigin() - target->GetAbsOrigin() ).Length();

	//Store the position the victim so we can calculate the pull achievement.
	m_vVictimOriginalPosition = target->GetAbsOrigin();

	// We want the time we grabbed them so we can tell if we have a really quick break
	m_tongueHitTimestamp = gpGlobals->curtime;

	m_tongueHitWasAmbush = false;

	if( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		// it the player wasn't looking at us then we get to choke them sooner.
		Vector tongueVec = target->GetAbsOrigin() - owner->GetAbsOrigin();
		Vector targetLookVec; 
		target->GetVectors(&targetLookVec, NULL, NULL);
		tongueVec.NormalizeInPlace();
		targetLookVec.NormalizeInPlace();

		// if we are looking the same way then the player had no idea this was comming.
		if( tongueVec.Dot( targetLookVec ) > 0 )
		{
			AbilityDebug( "Tongue from behind, attack was an ambush.\n" );
			m_tongueHitWasAmbush = true;
		}
	}

	// And set our cached position so we can start tracking if he moves
	m_tongueVictimDistance = m_tongueHitRange;
	m_tongueVictimPositionTime = gpGlobals->curtime;
	m_victimStuckTimer.Invalidate();
	StartActivationTimer( TongueHitDelay.GetFloat() );

	// At start, we aren't bent.
	m_bendPointCount = 0;
	target->EyePositionZOnly( &m_targetEyePositionZOnly );
	m_tongueVictimPreviousPosition = m_targetEyePositionZOnly;

	//tongue->OnHitSurvivor();
	//tongue->SetEndPoint( m_currentTipTarget.Get() );
	m_currentTipTarget.Set( NULL );

	m_tongueHealth = TongueHealth.GetFloat();

	owner->DoAnimationEvent( PLAYERANIMEVENT_SMOKER_TONGUE_REELIN );
}


//--------------------------------------------------------------------------------------------------------
void CTongue::UpdateAirChoke( void )
{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return;

	CTerrorPlayer *victim = owner->GetTongueVictim();
	if ( victim == NULL )
		return;

	if ( victim->GetGroundEntity() )
	{
		m_tongueVictimLastOnGroundTime = gpGlobals->curtime;
	}

	Vector usToThem = victim->GetAbsOrigin() - GetTonguePullDestination( false );

	// If we're not close enough to the pull destination, we can't air choke
	if ( usToThem.AsVector2D().IsLengthGreaterThan( 50.0f ) && !victim->GetAbsVelocity().IsZero() )
		return;

	Vector down( 0, 0, -1 );
	usToThem.NormalizeInPlace();
	float downDot = DotProduct( down, usToThem );
	if ( (downDot < TongueVerticalChokeDot.GetFloat()) )
		return; // need to be pulling them up

	bool hangable = false;
	if ( gpGlobals->curtime - m_tongueVictimLastOnGroundTime > TongueVerticalChokeTimeOffGround.GetFloat() )
	{
		hangable = true;// in the air for a while
	}
	else 
	{
		trace_t groundTrace;
		UTIL_TraceHull( victim->GetAbsOrigin(), victim->GetAbsOrigin() - Vector( 0, 0, TongueVerticalChokeHeight.GetFloat() ), 
			VEC_HULL_MIN, VEC_HULL_MAX, MASK_SOLID_BRUSHONLY, victim, COLLISION_GROUP_NONE, &groundTrace );
		if ( groundTrace.fraction >= 1.0f )
			hangable = true;// way in the air
	}

	if ( victim->IsHangingFromLedge() )
		hangable = false;

	if ( hangable )
	{
		// hang him
		victim->OnStartHangingFromTongue( AIR_CHOKE );
		m_hungSurvivor = victim->GetCharacter();
	}
	else 
	{
		// must have swung someplace safe, he's not hanging.
		victim->OnStopHangingFromTongue( AIR_CHOKE );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTongue::UpdateGroundChoke( void )
{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return false; 

	CTerrorPlayer *victim = owner->GetTongueVictim();
	bool stuck = false;

	if ( !victim )
	{
		return false;
	}

	// If the victim has been dragged all the way to the smoker, continue the ground choke
	if ( victim->ReachedTongueOwner() )
	{
		return true;
	}

	if ( !victim->IsHangingFromLedge() )
	{		
		// Only need to check for stuck if this isn't a choke
		Vector startPoint = m_smokerEyePositionZOnly;
		if ( m_bendPointCount > 0 )
			startPoint = GetTonguePullDestination( true );	

		float noProgressTimeout = TongueNoProgressChokeTime.GetFloat();
		Vector victimPos = victim->GetAbsOrigin();
		Vector victimVector = victimPos - owner->GetAbsOrigin();
		float victimDistance = victimVector.Length();
		if ( m_tongueVictimDistance - victimDistance > TongueNoProgressTolerance.GetFloat() )
		{
			// We're moving him fine
			m_tongueVictimDistance = victimDistance;
			m_tongueVictimPositionTime = gpGlobals->curtime;
		}
		else if ( (gpGlobals->curtime - m_tongueVictimPositionTime) > noProgressTimeout )
		{
			// He's stuck.  We are going to ground choke him.
			stuck = true;
		}
	}

	if ( stuck && !victim->IsHangingFromTongue() )
	{
		// Getting stuck on infected needs to not _start_ a choke for game balance.
		// If we've been hurt by a zombie recently, don't choke.
		const float MinDamageTime = 2.0f;
		if ( victim->GetLastDamageTime() > gpGlobals->curtime - MinDamageTime )
		{
			const CTakeDamageInfo &info = victim->GetLastDamageInfo();
			CBaseEntity *attacker = info.GetAttacker();
			if ( attacker && attacker->GetTeamNumber() == TEAM_ZOMBIE && attacker != owner )
			{
				stuck = false;
			}
		}
	}

	// Update the stuck timer
	if ( !stuck )
	{
		// Scrap timer, they aren't stuck
		m_victimStuckTimer.Invalidate();
	}
	else if ( !m_victimStuckTimer.HasStarted() )
	{
		// Start timer, they are freshly stuck
		m_victimStuckTimer.Start();
	}

	if ( victim->GetGroundEntity() == NULL )
	{
		// If they're not on the ground, but are stuck long enough without a choke, break the tongue
		if ( !victim->IsHangingFromTongue() && m_victimStuckTimer.HasStarted() && m_victimStuckTimer.GetElapsedTime() > TongueNoProgressBreakInterval.GetFloat() )
		{
			return false;
		}
	}
	else
	{
		// If they have been stuck long enough, we will hurt them.  And laugh.
		if ( !stuck )
		{
			victim->OnStopHangingFromTongue( GROUND_CHOKE );
		}
		else if ( m_victimStuckTimer.HasStarted() && m_victimStuckTimer.GetElapsedTime() > TongueNoProgressDamageInterval.GetFloat() )
		{
			// Timer has been running long enough, choke them
			victim->OnStartHangingFromTongue( GROUND_CHOKE );
		}
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool CTongue::TestBend( const Vector &end, const Vector &movementDir )
{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return true;

	CTerrorPlayer *victim = owner->GetTongueVictim();
	if ( victim == NULL )
		return true;

	trace_t trace;
	Vector start = (m_bendPointCount > 0) ? m_bendPositions[m_bendPointCount - 1] : m_smokerEyePositionZOnly;
	CTraceFilterNoNPCsOrPlayer filter( NULL, COLLISION_GROUP_NONE );
	UTIL_TraceLine( start, end, TONGUE_MAINTAINING_MASK, &filter, &trace );
	if ( trace.fraction < 1.0f && trace.m_pEnt != victim )
	{
		// filter out survivors and other infected, they would always be messing us up.
		if( trace.m_pEnt && trace.m_pEnt->MyCombatCharacterPointer() != NULL )
		{
			return false;
		}

		// Hit something sweeping the tongue to the current target pos.  Bend.
		if ( m_bendPointCount < MAX_TONGUE_BEND_POINTS )
		{
			Vector collisionPoint = trace.endpos;

			// We constantly keep track of our previous position, so that when we suddenly hit a wall, we can back up 
			// in the direction of the known last good spot.

			// Compute a vector "up" and away from the collision point
			Vector collisionToStart( collisionPoint - start );
			Vector collisionToEnd( collisionPoint - m_tongueVictimPreviousPosition );
			collisionToStart.NormalizeInPlace();
			collisionToEnd.NormalizeInPlace();
			Vector side = collisionToStart.Cross( collisionToEnd );
			side.NormalizeInPlace();
			Vector up = collisionToStart.Cross( side );
			up.NormalizeInPlace();

			Vector bendPoint = collisionPoint + up * TongueBendPointDeflection.GetFloat();

			m_bendPositions.Set( m_bendPointCount, bendPoint );
			m_bendPointCount = m_bendPointCount + 1;

			if ( TongueDebug.GetBool() )
			{
				CTerrorPlayer *victim = owner->GetTongueVictim();
				AbilityDebug( victim, "Tongue bending on %s at %.0f,%.0f,%.0f", trace.m_pEnt ? trace.m_pEnt->GetClassname() : "world", bendPoint.x, bendPoint.y, bendPoint.z );
				NDebugOverlay::Cross3D( bendPoint, 5, 255, 0, 0, true, 30.0f );
			}
		}
		else
		{
			// Hit one too many bends.  Bail.
			return true;
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
bool CTongue::UpdateBend( void )
{
	return Named::CTongue_UpdateBend.Invoke( [&]() -> bool
	{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return true;

	CTerrorPlayer *victim = owner->GetTongueVictim();
	if ( victim == NULL )
		return true;

	MDLCACHE_CRITICAL_SECTION();
	trace_t trace;

	int startBendCount = m_bendPointCount;

	// Sweep toward the target, bending along the way.
	Vector targetMovement( m_targetEyePositionZOnly - m_tongueVictimPreviousPosition );
	float targetMovementLength = targetMovement.NormalizeInPlace();
	const float TraceStepSize = 2.0f;
	for ( float step=0; step<=targetMovementLength; step += TraceStepSize )
	{
		Vector end( m_tongueVictimPreviousPosition + targetMovement * step );

		if ( TestBend( end, targetMovement ) )
		{
			return true;
		}
	}

	// One last visibility check
	if ( TestBend( m_tongueVictimPreviousPosition, targetMovement ) )
	{
		return true;
	}

	if ( startBendCount == m_bendPointCount && startBendCount > 0 )
	{
		// If we didn't bend on anything, try to unbend.
		if ( TongueUnbend.GetBool() )
		{
			CTraceFilterNoNPCsOrPlayer filter( NULL, COLLISION_GROUP_NONE );

			Vector start = (m_bendPointCount > 1) ? m_bendPositions[m_bendPointCount - 2] : m_smokerEyePositionZOnly;
			targetMovement = m_targetEyePositionZOnly - m_bendPositions[m_bendPointCount - 1];
			targetMovementLength = targetMovement.NormalizeInPlace();
			for ( float step=0; step<=targetMovementLength; step += TraceStepSize )
			{
				Vector end( m_bendPositions[m_bendPointCount - 1] + targetMovement * step );
				UTIL_TraceLine( start, end, TONGUE_MAINTAINING_MASK, &filter, &trace );
				if ( trace.fraction < 1.0f && trace.m_pEnt != victim )
				{
					// Hit something trying to unbend.  Can't yet.
					return false;
				}
			}

			// One last check
			Vector end( m_bendPositions[m_bendPointCount - 1] + targetMovement * targetMovementLength );
			UTIL_TraceLine( start, end, TONGUE_MAINTAINING_MASK, &filter, &trace );
			if ( trace.fraction < 1.0f && trace.m_pEnt != victim )
			{
				// Hit something trying to unbend.  Can't yet.
				return false;
			}

			// Didn't hit anything!  Unbend!
			AbilityDebug( "Unbending!" );
			//debugoverlay->AddLineOverlay( start, end, 255, 255, 255, true, 30 );
			m_bendPointCount = m_bendPointCount - 1;
		}
	}

	return false;
	}, this );
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnUpdateAttachedToTargetState( void )
{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return;

	if ( TongueForceBreak.GetBool() )
	{
		TongueForceBreak.SetValue( 0 );
		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		return;
	}

	CTerrorPlayer *target = owner->GetTongueVictim();
	if ( !target || !target->IsAlive() || !target->IsOnASurvivorTeam() )
	{
		AbilityDebug( "Tongue dropping because we no longer have a target." );
		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		return;
	}

	if ( !FBitSet( owner->GetFlags(), FL_ONGROUND ) )
	{
		// We fell.  Let go.
		IGameEvent *event = gameeventmanager->CreateEvent( "tongue_broke_bent" );
		if( event )
		{
			event->SetInt("userid", owner->GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		AbilityDebug( target, "Tongue broke because we left the ground." );
		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		return;
	}

	if ( (target->GetFlags() & FL_ONTRAIN) )
	{
		// Victim isn't allowed to move.  Let go.
		IGameEvent *event = gameeventmanager->CreateEvent( "tongue_broke_bent" );
		if( event )
		{
			event->SetInt("userid", owner->GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		AbilityDebug( target, "Tongue broke because victim is on a moving platform." );
		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		return;
	}

	if ( target->GetPlayerPositionEntity() )
	{
		// If they aren't in control of their movement, we won't be able to move them.
		IGameEvent *event = gameeventmanager->CreateEvent( "tongue_broke_bent" );
		if( event )
		{
			event->SetInt("userid", owner->GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		AbilityDebug( target, "Tongue broke because victim is on the rescue vehicle." );
		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		return;
	}

	// While attached, use the center instead of eyes, because that's where the tongue attaches visually.
	m_targetEyePositionZOnly = target->WorldSpaceCenter();

	UpdateAirChoke(); // Look for choke first, since it will excuse the no-progress check that causes ground choke
	if ( ( ( gpGlobals->curtime - m_tongueHitTimestamp >= TongueNoProgressChokeEarlyAmbushDelay.GetFloat() ) && m_tongueHitWasAmbush ) ||
		 ( gpGlobals->curtime - m_tongueHitTimestamp >= TongueNoProgressChokeEarlyDelay.GetFloat() ) )
	{
		// No ground choking for the first two seconds of a grab.  
		// So if they are already in a wedged spot we don't insta-choke them
		if ( !UpdateGroundChoke() )
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "tongue_broke_bent" );
			if( event )
			{
				event->SetInt("userid", owner->GetUserID() );
				gameeventmanager->FireEvent( event );
			}

			State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
			return;
		}
	}

	// Update if we need to bend the tongue, since that will influence the LOS check below
	if ( UpdateBend() )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "tongue_broke_bent" );
		if( event )
		{
			event->SetInt("userid", owner->GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		AbilityDebug( "Tongue dropping because it bent too many times." );
		for ( int i=0; i<m_bendPointCount; ++i )
		{
			AbilityDebug( "Bend point %d: %f %f %f", i, VectorExpand( m_bendPositions[i] ) );
		}
		if ( target )
		{
			AbilityDebug( "Target is at %f %f %f", target->GetAbsOrigin().x, target->GetAbsOrigin().y, target->GetAbsOrigin().z );
		}

		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		return;
	}

	if ( TongueAllowVoluntaryRelease.GetBool() && !owner->IsBot() && (owner->m_nButtons & IN_ATTACK2) != 0 )
	{
		AbilityDebug( "Tongue dropping because we released it." );
		State_Transition( STATE_TONGUE_DROPPING_TO_GROUND );
		return;
	}

	m_tongueVictimPreviousPosition = m_targetEyePositionZOnly;

	if ( !target->IsHangingFromTongue() )
	{
		// All pulls are prone now, and a pose parameter adjusts the body angle
		target->NotifyTongueIsPulling( true );
	}

	m_tipPosition = m_targetEyePositionZOnly;
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnLeaveAttachedToTargetState( TongueState newState )
{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return;
	
	// Let go, and restart the tongue timer so we can't rapid fire pull people.
	owner->ReleaseTongueVictim( true );	// force the event, in case the target went to NULL


}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnEnterDroppingToGroundState( void )
{
	m_currentTipTarget.Set( NULL );
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnUpdateDroppingToGroundState( void )
{
	if ( State_ElapsedTime() > ( GetOwner()->IsBot() ? TongueDroppingToGroundTime.GetFloat() : TonguePlayerDroppingToGroundTime.GetFloat() ) )
	{
		State_Transition( STATE_TONGUE_IN_MOUTH );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnLeaveDroppingToGroundState( TongueState newState )
{
}


//--------------------------------------------------------------------------------------------------------
void CTongue::AbilityDebug( const char *fmt, ... )
{
	if ( !TongueDebug.GetBool() )
		return;

	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return;

	va_list argptr;
	va_start(argptr, fmt);
	char data[ 4096 ];
	int len;
	len = Q_vsnprintf(data, sizeof( data ), fmt, argptr);
	va_end(argptr);


	char smokerDetails[CEventLog::PLAYER_LOGINFO_SIZE] = "";
	TheLog()->FormatPlayer( owner, smokerDetails, sizeof( smokerDetails ) );

	DevMsg("(TONGUE) %s  Smoker: %s\n", data, owner->GetPlayerName() );
	UTIL_LogPrintf("(TONGUE) %s  Smoker:%s.\n", data, smokerDetails);
}


//--------------------------------------------------------------------------------------------------------
void CTongue::AbilityDebug( CTerrorPlayer *victim, const char *fmt, ... )
{
	//if ( !TongueDebug.GetBool() )
	//	return;

	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return;

	va_list argptr;
	va_start(argptr, fmt);
	char data[ 4096 ];
	int len;
	len = Q_vsnprintf(data, sizeof( data ), fmt, argptr);
	va_end(argptr);


	char smokerDetails[CEventLog::PLAYER_LOGINFO_SIZE] = "";
	TheLog()->FormatPlayer( owner, smokerDetails, sizeof( smokerDetails ) );
	char victimDetails[CEventLog::PLAYER_LOGINFO_SIZE] = "";
	if ( victim )
		TheLog()->FormatPlayer( victim, victimDetails, sizeof( victimDetails ) );

	if ( TongueDebug.GetBool() )
	{
		DevMsg("(TONGUE) %s  Smoker: %s. Victim: %s.\n", data, owner->GetPlayerName(), (victim)?victim->GetPlayerName():"<NONE>" );
	}
	UTIL_LogPrintf("(TONGUE) %s  Smoker:%s. Victim:%s.\n", data, smokerDetails, victimDetails);
}


//--------------------------------------------------------------------------------------------------------
void CTongue::PrintDebugInfo( void )
{
	if ( TongueDebug.GetBool() )
	{
		CTerrorPlayer *owner = GetOwner();
		if ( owner == NULL )
			return;

		int line = 10;

		CTongueStateInfo *state = State_LookupInfo( m_tongueState );
		if ( state )
		{
			engine->Con_NPrintf( line++, "%s", state->m_pStateName );
		}
		else
		{
			engine->Con_NPrintf( line++, "NO STATE" );
		}

		float activationTime = GetActivationTimeRemaining();
		activationTime = MAX( 0, activationTime );
		engine->Con_NPrintf( line++, "%0.1f activation time remaining", activationTime );

		engine->Con_NPrintf( line++, "%d bend points", m_bendPointCount.Get() );

		if ( m_tongueState != STATE_TONGUE_IN_MOUTH )
		{
			Vector start = m_smokerEyePositionZOnly;
			Vector end;
			for ( int i=0; i<m_bendPointCount; ++i )
			{
				end = m_bendPositions.Get( i );

				debugoverlay->AddLineOverlay( start, end, 255, 0, 0, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );

				start = end;
			}

			debugoverlay->AddLineOverlay( start, m_tipPosition.Get(), 0, 255, 0, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );

			const float BoxSize = 2.0f;
			Vector mins( -BoxSize, -BoxSize, -BoxSize );
			Vector maxs( BoxSize, BoxSize, BoxSize );
			debugoverlay->AddBoxOverlay( m_tipPosition.Get(), mins, maxs, vec3_angle, 0, 0, 255, 20, NDEBUG_PERSIST_TILL_NEXT_SERVER );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTongue::UpdateAbility( void )
{
	CTerrorPlayer *owner = GetOwner();
	if ( owner == NULL )
		return;

	// Add for L4D2
	//if ( owner->IsGhost() )
	//	return;

	owner->EyePositionZOnly( &m_smokerEyePositionZOnly );
	UpdateTongueTarget();
	PrintDebugInfo();
	State_PreThink();
	UpdateStats();
}


//--------------------------------------------------------------------------------------------------------
void CTongue::State_Transition( TongueState newState )
{
	if ( m_tongueState == newState )
		return;

	State_Leave( newState );
	State_Enter( newState );
}

TongueState CTongue::State_Get() const
{
	return m_tongueState;
}

//--------------------------------------------------------------------------------------------------------
void CTongue::State_Enter( TongueState newState )
{
	m_tongueState = newState;
	m_pCurStateInfo = State_LookupInfo( newState );
	m_playerStateDuration.Start();

	if ( TongueDebug.GetBool() )
	{
		if ( m_pCurStateInfo )
			Msg( "%f: entering '%s'\n", gpGlobals->curtime, m_pCurStateInfo->m_pStateName );
		else
			Msg( "%f: entering #%d\n", gpGlobals->curtime, newState );
	}

	// Initialize the new state.
	if ( m_pCurStateInfo && m_pCurStateInfo->pfnEnterState )
		(this->*m_pCurStateInfo->pfnEnterState)();
}


//--------------------------------------------------------------------------------------------------------
void CTongue::State_Leave( TongueState newState )
{
	if ( m_pCurStateInfo && m_pCurStateInfo->pfnLeaveState )
	{
		(this->*m_pCurStateInfo->pfnLeaveState)( newState );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTongue::State_PreThink( void )
{
	if ( m_pCurStateInfo && m_pCurStateInfo->pfnPreThink )
	{
		(this->*m_pCurStateInfo->pfnPreThink)();
	}
}


//--------------------------------------------------------------------------------------------------------
CTongue::CTongueStateInfo* CTongue::State_LookupInfo( TongueState state )
{
	// This table MUST match the TongueState array
	static CTongueStateInfo tongueStateInfo[ NUM_TONGUE_STATES ] =
	{
		{ "STATE_TONGUE_IN_MOUTH", &CTongue::OnEnterInMouthState, &CTongue::OnUpdateInMouthState, &CTongue::OnLeaveInMouthState },
		{ "STATE_TONGUE_MISFIRE", &CTongue::OnEnterMisfireState, &CTongue::OnUpdateMisfireState, &CTongue::OnLeaveMisfireState },
		{ "STATE_TONGUE_EXTENDING", &CTongue::OnEnterExtendingState, &CTongue::OnUpdateExtendingState, &CTongue::OnLeaveExtendingState },
		{ "STATE_TONGUE_ATTACHED_TO_TARGET", &CTongue::OnEnterAttachedToTargetState, &CTongue::OnUpdateAttachedToTargetState, &CTongue::OnLeaveAttachedToTargetState },
		{ "STATE_TONGUE_DROPPING_TO_GROUND", &CTongue::OnEnterDroppingToGroundState, &CTongue::OnUpdateDroppingToGroundState, &CTongue::OnLeaveDroppingToGroundState },
	};

	if ( state >= 0 && state < NUM_TONGUE_STATES )
	{
		return &tongueStateInfo[state];
	}

	return NULL;
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnReleasedByTongue( void )
{
	// Zero out our Z velocity so we don't get slammed into the ground or launched into space
	Vector velocity( GetAbsVelocity() );
	velocity.z = 0.0f;
	SetAbsVelocity( velocity );

	CTerrorPlayer *pTongueOwner = GetTongueOwner();
	if ( pTongueOwner && m_tongueVictimTimer.HasStarted() )
	{
		pTongueOwner->CheckForLongestSmokerGrab( (int)m_tongueVictimTimer.GetElapsedTime() );
	}

	m_tongueVictimTimer.Invalidate();
	m_recentPullingPlayer = m_tongueOwner;
	m_pulledTimer.Start( 3.0f );
	SetImpactEnergyScale( 1.0f );

	OnStopHangingFromTongue( ALL_CHOKE );
	m_tongueOwner.Set( NULL );
	m_isProneTongueDrag = false;

	m_flStamina += TongueReleaseFatiguePenalty.GetInt();
	ResetMaxSpeed();

	m_chokeTimer.Invalidate();
	m_tongueDragDamageTimer.Invalidate();

	GetMusic()->OnReleasedByTongue();

	const float TongueInvulnerabilityDuration = 2.0f;
	m_invulnerabilityTimer.Start( TongueInvulnerabilityDuration );

	// Stop our ensnared rumble
	RumbleEffect( RUMBLE_L4D_SMOKER_ENSNARE, 0, RUMBLE_FLAG_STOP );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnReleasingWithTongue( void )
{
#ifdef GAME_DLL
	CTongue *tonguePower = dynamic_cast< CTongue * >(GetCustomAbility());
	if( tonguePower )
		tonguePower->SnapTongueBackToMouth();

	m_hasDonePullSounds = false;
	m_hasDoneStrainSounds = false;

	m_tongueVictim.Set( NULL );
	ResetMaxSpeed();
#endif

	DoAnimationEvent( PLAYERANIMEVENT_SMOKER_TONGUE_RELEASE );
	
	// Stop our ensnared rumble
	RumbleEffect( RUMBLE_L4D_SMOKER_ENSNARE, 0, RUMBLE_FLAG_STOP );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnStartHangingFromTongue( int type )
{
	bool wasChoked = m_isHangingFromTongue;
	m_chokingType |= type;
	m_isHangingFromTongue = true;

	if ( !wasChoked )
	{
		// Two ways to choke, so only do this if we weren't choking at all before.
		if ( GetActiveTerrorWeapon() )
		{
			GetActiveTerrorWeapon()->Holster( NULL );
		}

		m_chokeTimer.Start( TongueChokeDamageInterval.GetFloat() );
		m_chokeDurationTimer.Start();
		m_tongueDragDamageTimer.Invalidate();

		GetMusic()->OnChoked();

		IGameEvent *event = gameeventmanager->CreateEvent( "choke_start" );
		if ( event )
		{
			event->SetInt( "userid", GetTongueOwner()->GetUserID() );
			event->SetInt( "victim", GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		GetTongueOwner()->AbilityDebug( this, "Tongue choke starting." );

		ElectHeroicSurvivorBot();
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnStopHangingFromTongue( int type )
{
	bool wasChoked = m_isHangingFromTongue;

	m_chokingType &= ~(type);
	if ( wasChoked )
	{
		if ( m_chokingType == NO_CHOKE )
		{
			m_isHangingFromTongue = false;
			m_reachedTongueOwner = false;

			// Only switch anims and deploy gun if we're ending being attached to the tongue entirely
			if ( type == ALL_CHOKE )
			{
				if( GetActiveWeapon() && GetActiveWeapon()->IsEffectActive(EF_NODRAW) ) // No logic state for being holstered, just draw-hidden
				{
					// If our gun is away, deploy it
					GetActiveWeapon()->Deploy();
					if ( IsIncapacitated() )
					{
						if( HasSecondaryWeapon() )
							Weapon_Switch( Weapon_GetSlot( WEAPON_SLOT_SECONDARY ) );
					}
					else
					{
						const float ChokeInvulnerabilityDuration = 2.0f;
						m_invulnerabilityTimer.Start( ChokeInvulnerabilityDuration );
					}
				}
			}

			IGameEvent *event = gameeventmanager->CreateEvent( "choke_end" );
			if ( event )
			{
				if ( GetTongueOwner() )
				{
					event->SetInt( "userid", GetTongueOwner()->GetUserID() );
				}
				event->SetInt( "victim", GetUserID() );
				gameeventmanager->FireEvent( event );
			}

			if ( GetTongueOwner() )
			{
				GetTongueOwner()->AbilityDebug( this, "Tongue choke ending." );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::NotifyTongueIsPulling( bool bProne )
{
	m_isProneTongueDrag = bProne;

	// if we've been dragged long enough to be paralyzed, make sure our weapon is holstered
	if ( GetTongueTimer().IsGreaterThen( TongueDragParalyzeTime ) )
	{
		if ( GetActiveTerrorWeapon() )
		{
			GetActiveTerrorWeapon()->Holster( NULL );
		}
	}

	if( !m_hasDonePullSounds )
	{
		SpeakIfAllowed( "PlayerTonguePullStart", SPEECH_PRIORITY_NORMAL );

		if ( m_tongueOwner.Get() )
		{
			m_tongueOwner.Get()->EmitSound( "SmokerZombie.TongueRetract" );
		}

		m_hasDonePullSounds = true;
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::NotifyTongueIsStraining( void )
{
	if( !m_hasDoneStrainSounds )
	{
		if ( m_tongueVictim.Get() )
			m_tongueVictim.Get()->SpeakIfAllowed( "PlayerTongueResist", SPEECH_PRIORITY_NORMAL );

		EmitSound("SmokerZombie.TongueStrain");

		m_hasDoneStrainSounds = true;
	}
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnGrabbedByTongue( CTerrorPlayer *grabber )
{
	m_tongueVictimTimer.Start();
	m_initialTonguePullDir = GetAbsOrigin() - grabber->GetAbsOrigin();

	// Release if being ridden
	if ( IsJockeyVictim() )
	{
		OnRideEnded();
	}

	ClearUseEntity();
	m_tongueOwner = grabber;
	SetImpactEnergyScale( 0.0f );

	m_tongueDragDamageTimer.Start( TongueChokeDamageInterval.GetFloat() );

	EmitSound( "SmokerZombie.TongueHit" );
	ResetMaxSpeed();

	//	GetIntensity()->Increase( Intensity::HIGH );

	GetMusic()->OnPulledByTongue();

	StopRevivingSomeone();
	StopBeingRevived();
	StopUseActions();

	SpeakIfAllowed( "PlayerGrabbedByTongue", SPEECH_PRIORITY_NORMAL );
	m_salivaStart = gpGlobals->curtime;

	// Stopped dead when grabbed, and then the tongue will start pulling.
	SetAbsVelocity( vec3_origin );

	DoAnimationEvent( PLAYERANIMEVENT_SMOKER_TONGUE_ATTACKED );

	// Start our rumble
	RumbleEffect( RUMBLE_L4D_STINGER_MEDIUM, 0, RUMBLE_FLAG_RESTART );	// Initial stinger
	RumbleEffect( RUMBLE_L4D_SMOKER_ENSNARE, 0, RUMBLE_FLAG_LOOP );		// Looping buzz
}


//--------------------------------------------------------------------------------------------------------
void CTerrorPlayer::OnGrabbingWithTongue( CTerrorPlayer *victim )
{
	m_tongueVictim = victim;

	ResetMaxSpeed();

	// Start our rumble
	RumbleEffect( RUMBLE_L4D_SMOKER_ENSNARE, 0, RUMBLE_FLAG_LOOP );
}


//--------------------------------------------------------------------------------------------------------
