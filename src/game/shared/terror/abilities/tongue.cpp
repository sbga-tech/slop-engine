// Tongue.cpp
// The Smoker ability to grab and pull with their tongue
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "tongue.h"
#include "datacache/imdlcache.h"
#include "takedamageinfo.h"
#include "sharedfunctorutils.h"
#include "terroractivities.h"
#include "in_buttons.h"
#include "terrorgamerules.h"

#ifdef CLIENT_DLL 
	#include "clientterrorplayer.h"
	#include "clientfunctorutils.h"
#else
	#include "terrorplayer.h"
	#include "functorutils.h"
	#include "eventlog.h"
	#include "zombiemanager.h"
	#include "terrorfunctorutils.h"
	#include "basepropdoor.h"
	#include "particle_parse.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar TongueHitDelay( "tongue_hit_delay", "20", FCVAR_CHEAT | FCVAR_REPLICATED, "How long a smoker must wait to shoot his tongue after a hit, from the time he lets go." );
ConVar TongueMissDelay( "tongue_miss_delay", "15", FCVAR_CHEAT | FCVAR_REPLICATED, "How long a smoker must wait to shoot his tongue after a miss." );
ConVar TongueStartPullDelay("tongue_start_pull_delay", "0.1", FCVAR_CHEAT | FCVAR_REPLICATED, "How long from tongue contact to tongue pulling.");
ConVar TongueVictimAccuracyPenalty("tongue_victim_accuracy_penalty","0.133", FCVAR_CHEAT | FCVAR_REPLICATED, "How much someone's accuracy suffers while being dragged by a tongue.");
ConVar TongueVictimAcceleration("tongue_victim_acceleration", "30", FCVAR_CHEAT | FCVAR_REPLICATED, "Acceleration while tongued." );
ConVar TongueVictimMaxSpeed("tongue_victim_max_speed", "175", FCVAR_CHEAT | FCVAR_REPLICATED, "The fastest the tongue can get you going." );
ConVar TongueBendPointNeedsLOS("tongue_bend_point_needs_LOS", "0", FCVAR_CHEAT | FCVAR_REPLICATED, "Does a bent tongue still need LOS from the bend point?" );


//--------------------------------------------------------------------------------------------------------
bool CTongue::IsTongueActive( void ) const
{
	return m_tongueState != STATE_TONGUE_IN_MOUTH;
}


//--------------------------------------------------------------------------------------------------------
bool CTongue::IsTongueThirdPerson( void ) const
{
	return m_tongueState != STATE_TONGUE_IN_MOUTH && m_tongueState != STATE_TONGUE_MISFIRE;
}


//--------------------------------------------------------------------------------------------------------
bool CTongue::IsAbilityReadyToFire( void ) const
{
	CTerrorPlayer *owner = GetOwner();
	if( owner == NULL  ||  m_tongueState != STATE_TONGUE_IN_MOUTH )
	{
		return false;// Can't shoot it until it is back in our mouth
	}

	if ( owner->IsGhost() )
		return false;

	if( !FBitSet( owner->GetFlags(), FL_ONGROUND ) )
	{
		return false;// Can't shoot while jumping or falling
	}

	if( owner->GetRunTopSpeed() < 10 )
	{
		// We're being held in place for a vomit, cough, etc.  Don't tongue at the same time.
		return false;
	}

	if( owner->GetWaterLevel() >= WL_Eyes )
	{
		// Can't shoot from completely underwater.
		return false;
	}

	if ( owner->GetStaggerDir() )
		return false;

	return BaseClass::IsAbilityReadyToFire();
}

//--------------------------------------------------------------------------------------------------------
void CTongue::ResetTongueTimer( void )
{
	// This is called from an outside breaking force.  If we want to let go internally, we'll set the timer again based on our personal rules.
	float flAbilityDelay = GetAbilityActivationDelay();
	StartActivationTimer( flAbilityDelay );
}

//--------------------------------------------------------------------------------------------------------
float CTongue::GetAbilityActivationDelay( void )
{
	CTerrorPlayer *owner = GetOwner();

	if ( owner && owner->GetTongueVictim() && CTerrorGameRules::HasPlayerControlledZombies() )
	{
		// if the victim is not disabled, this is a semi-failed tongue drag, use the shorter time
		if ( owner->GetTongueVictim()->IsDraggingFromTongueParalyzed() == false && owner->GetTongueVictim()->IsHangingFromTongue() == false && !owner->GetTongueVictim()->IsHangingFromLedge() )
		{
			return TongueMissDelay.GetFloat();
		}
	}

	return TongueHitDelay.GetFloat();
}


//--------------------------------------------------------------------------------------------------------
Vector CTongue::GetTonguePullDestination( bool bActual ) const
{
	CTerrorPlayer *owner = GetOwner();
	if( owner == NULL )
		return vec3_origin;

    if ( m_bendPointCount )
	{
		Vector bendPoint( m_bendPositions[m_bendPointCount - 1] );

		// Adjust down by eye height.  This is used for "Where should my feet go", so we don't want people trying to levitate
		// straight up to a bend point.
		return ( bActual ? bendPoint : bendPoint - VEC_VIEW );
	}

	return owner->GetAbsOrigin();
}


//--------------------------------------------------------------------------------------------------------
const Vector &CTongue::GetTonguePullDestinationGround( void )
{
	CTerrorPlayer *owner = GetOwner();
	if( owner == NULL )
		return vec3_origin;

	const Vector &destination = (m_bendPointCount) ? m_bendPositions[m_bendPointCount - 1] : owner->GetAbsOrigin();

	if ( destination == m_cachedDestination )
		return m_destinationGroundPos;

	m_cachedDestination = destination;

	trace_t trace;
	CTraceFilterNoNPCsOrPlayer filter;
	m_destinationGroundPos = destination;
	m_destinationGroundPos.z -= 1000.0f;
	UTIL_TraceLine( destination, m_destinationGroundPos, MASK_SURVIVORSOLID, &filter, &trace );
	m_destinationGroundPos = trace.endpos;

	return m_destinationGroundPos;
}


//--------------------------------------------------------------------------------------------------------
void CTongue::SnapTongueBackToMouth()
{
}

//--------------------------------------------------------------------------------------------------------
bool CTongue::HasAbilityTarget() const
{
	return GetCurrentTongueTarget() != NULL;
}


//--------------------------------------------------------------------------------------------------------
int CTongue::GetButton( void ) const
{
	return IN_ATTACK;
}


//--------------------------------------------------------------------------------------------------------
void CTongue::OnButtonPressed( void )
{
	BaseClass::OnButtonPressed();
}

//--------------------------------------------------------------------------------------------------------
CTerrorPlayer *CTongue::GetCurrentTongueTarget( void ) const
{
	return ToTerrorPlayer( m_potentialTarget.Get() );
}

//--------------------------------------------------------------------------------------------------------
CTerrorPlayer *CTongue::GetCurrentTongueTipTarget( void ) const
{
	return ToTerrorPlayer( m_currentTipTarget.Get() );
}


