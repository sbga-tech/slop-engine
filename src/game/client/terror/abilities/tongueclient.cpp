// Tongue.cpp
// The Smoker ability to grab and pull with their tongue
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "abilities/tongue.h"
#include "datacache/imdlcache.h"
#include "takedamageinfo.h"
#include "sharedfunctorutils.h"
#include "terroractivities.h"
#include "in_buttons.h"

#include "clientterrorplayer.h"
#include "clientfunctorutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( Tongue, DT_AbilityTongue )


//--------------------------------------------------------------------------------------------------------
BEGIN_NETWORK_TABLE( CTongue, DT_AbilityTongue )
	RecvPropInt( RECVINFO( m_tongueGrabStartingHealth) ),
	RecvPropFloat( RECVINFO( m_tongueHitRange) ),
	RecvPropFloat( RECVINFO( m_tongueHitTimestamp) ),
	RecvPropBool( RECVINFO( m_tongueHitWasAmbush) ),
	RecvPropFloat( RECVINFO( m_tongueVictimDistance) ),
	RecvPropFloat( RECVINFO( m_tongueVictimPositionTime) ),
	RecvPropFloat( RECVINFO( m_tongueVictimLastOnGroundTime) ),
	RecvPropEHandle( RECVINFO(m_potentialTarget) ),
	RecvPropEHandle( RECVINFO(m_currentTipTarget) ),
	RecvPropInt( RECVINFO( m_tongueState) ),
	RecvPropInt( RECVINFO( m_bendPointCount) ),
	RecvPropVector( RECVINFO( m_tipPosition ) ),
	RecvPropArray( RecvPropVector(RECVINFO(m_bendPositions[0])), m_bendPositions),
END_NETWORK_TABLE()


//--------------------------------------------------------------------------------------------------------
BEGIN_PREDICTION_DATA( C_Tongue )
END_PREDICTION_DATA()


//--------------------------------------------------------------------------------------------------------
C_Tongue::C_Tongue()
{
	m_lastTongueState = STATE_TONGUE_IN_MOUTH;
	AddToEntityList(ENTITY_LIST_SIMULATE);
}


//--------------------------------------------------------------------------------------------------------
C_Tongue::~C_Tongue()
{
	RemoveAllParticles();
}


//--------------------------------------------------------------------------------------------------------
void C_Tongue::OnCreate( C_TerrorPlayer *owner )
{
	CEG_PROTECT_VIRTUAL( C_Tongue_OnCreate );
	BaseClass::OnCreate( owner );
}


//--------------------------------------------------------------------------------------------------------
void C_Tongue::OnSetDormant( bool bDormant )
{
	BaseClass::OnSetDormant( bDormant );
	if ( bDormant )
	{
		RemoveAllParticles();
	}
}


//--------------------------------------------------------------------------------------------------------
void C_Tongue::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	for ( int i=0; i<=MAX_TONGUE_BEND_POINTS; ++i )
	{
		if ( m_tongueParticleEffect[i] == pParticleEffect )
		{
			m_tongueParticleEffect[i] = NULL;
			return;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
Vector C_Tongue::GetSegmentStart( int segment ) const
{
	if ( !segment )
	{
		C_TerrorPlayer *owner = GetOwner();
		if ( owner )
		{
			int iAttachment = owner->LookupAttachment( "smoker_mouth" );
			QAngle tmpAngles;
			owner->GetAttachment( iAttachment, m_savedStart[segment], tmpAngles );
		}

		return m_savedStart[segment];
	}

	m_savedStart[segment] = m_bendPositions[segment - 1];
	return m_savedStart[segment];
}


//--------------------------------------------------------------------------------------------------------
Vector C_Tongue::GetSegmentEnd( int segment ) const
{
	if ( segment >= m_bendPointCount )
	{
		C_TerrorPlayer *owner = GetOwner();
		switch ( m_tongueState )
		{
		case STATE_TONGUE_EXTENDING:
			m_savedEnd[segment] = m_tipPosition;
			return m_savedEnd[segment];

		default:
			if ( owner )
			{
				C_TerrorPlayer *victim = owner->GetTongueVictim();
				if ( victim )
				{
					QAngle tmpAngles;
					int iAttachment = victim->LookupAttachment( "medkit" );
					victim->GetAttachment( iAttachment, m_savedEnd[segment], tmpAngles );
				}

				return m_savedEnd[segment];
			}
		}

		return m_savedEnd[segment];
	}

	m_savedEnd[segment] = m_bendPositions[segment];
	return m_savedEnd[segment];
}


//--------------------------------------------------------------------------------------------------------
// Update particles.  One system per link.
void C_Tongue::UpdateParticles( void )
{
	for ( int i=0; i<=m_bendPointCount; ++i )
	{
		if ( !m_tongueParticleEffect[i].IsValid() )
		{
			m_tongueParticleEffect[i] = CNewParticleEffect::Create( NULL, "smoker_tongue" );
		}

		if ( m_tongueParticleEffect[i].IsValid() )
		{
			Vector startPoint = GetSegmentStart( i );
			Vector endPoint = GetSegmentEnd( i );

			m_tongueParticleEffect[i]->SetControlPoint( 0, startPoint );
			m_tongueParticleEffect[i]->SetControlPoint( 1, endPoint );
		}
	}

	for ( int i=m_bendPointCount+1; i<=MAX_TONGUE_BEND_POINTS; ++i )
	{
		if ( m_tongueParticleEffect[i].IsValid() )
		{
			m_tongueParticleEffect[i]->StopEmission( false, true, true );
			m_tongueParticleEffect[i] = NULL;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void C_Tongue::RemoveAllParticles( void )
{
	for ( int i=0; i<=MAX_TONGUE_BEND_POINTS; ++i )
	{
		if ( m_tongueParticleEffect[i].IsValid() )
		{
			m_tongueParticleEffect[i]->StopEmission( false, true, true );
			m_tongueParticleEffect[i] = NULL;
		}

		m_savedStart[i] = vec3_origin;
		m_savedEnd[i] = vec3_origin;
	}
}


//--------------------------------------------------------------------------------------------------------
void C_Tongue::DropParticlesToGround( void )
{
	for ( int i=0; i<=MAX_TONGUE_BEND_POINTS; ++i )
	{
		if ( m_tongueParticleEffect[i].IsValid() )
		{
			Vector startPoint = m_savedStart[i];
			Vector endPoint = m_savedEnd[i];

			DispatchParticleEffect( "smoker_tongue_fall", startPoint, endPoint, GetAbsAngles(), this );

			m_tongueParticleEffect[i]->StopEmission( false, true, true );
			m_tongueParticleEffect[i] = NULL;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
bool C_Tongue::Simulate( void )
{
	BaseClass::Simulate();

	if ( m_tongueState != m_lastTongueState )
	{
		switch ( m_tongueState )
		{
		case STATE_TONGUE_IN_MOUTH:
		case STATE_TONGUE_MISFIRE:
			RemoveAllParticles();
			break;

		case STATE_TONGUE_EXTENDING:
			UpdateParticles();
			break;

		case STATE_TONGUE_ATTACHED_TO_TARGET:
			UpdateParticles();
			break;

		case STATE_TONGUE_DROPPING_TO_GROUND:
			DropParticlesToGround();
			break;
		}
	}

	// Per-frame updates
	switch ( m_tongueState )
	{
	case STATE_TONGUE_EXTENDING:
	case STATE_TONGUE_ATTACHED_TO_TARGET:
		UpdateParticles();
		break;

	default:
		break;
	}

	m_lastTongueState = m_tongueState;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void C_Tongue::ActivateAbility( void )
{
	// Not predicted at all
}


//--------------------------------------------------------------------------------------------------------
float C_Tongue::GetTimerPercent( void ) const
{
	C_TerrorPlayer *owner = GetOwner();
	if( owner == NULL )
		return 0.0f;
	if( IsTongueThirdPerson() )
		return 0.0f; // Tonguing someone, ignore clock

	return BaseClass::GetTimerPercent();
}


//--------------------------------------------------------------------------------------------------------
const char *C_Tongue::GetTimerBaseTexture( void ) const
{
	return "HUD/PZ_charge_bg";
}


//--------------------------------------------------------------------------------------------------------
const char *C_Tongue::GetTimerProgressTexture( void ) const
{
	return "HUD/PZ_charge_smoker";
}


//--------------------------------------------------------------------------------------------------------
const Vector &C_Tongue::GetForcedLookLocation( void ) const
{
	return m_tipPosition;
}


//--------------------------------------------------------------------------------------------------------
bool C_Tongue::WantsCrosshairsNow( CUtlVector< C_BaseCombatCharacter * > *viableTargets ) const
{
	if ( viableTargets )
		viableTargets->RemoveAll();

	C_TerrorPlayer *target = GetCurrentTongueTarget();
	C_TerrorPlayer *owner = GetOwner();
	// First, a tongue's crosshair is used for the sphere that draws on the target's head if target == viableTarget

	// So, if our tongue is in our mouth, we want crosshairs if we have a shooting target.
	if( owner && target &&  m_tongueState == STATE_TONGUE_IN_MOUTH  &&  IsAbilityReadyToFire() )
	{
		if( viableTargets )
			viableTargets->AddToTail( target );

		return true;
	}

	// If our tongue is in the air, we want to keep drawing the targeting feedback for as long as the target is good.
	target = GetCurrentTongueTipTarget();
	if( owner && target && m_tongueState == STATE_TONGUE_EXTENDING )
	{
		if( viableTargets )
			viableTargets->AddToTail( target );

		return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------


void C_Tongue::UpdateOnRemove()
{
	RemoveAllParticles();

	BaseClass::UpdateOnRemove();
}