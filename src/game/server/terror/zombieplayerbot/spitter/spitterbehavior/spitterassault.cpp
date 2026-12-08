//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Code for a spitter to find a location to ambush from
//
// $NoKeywords: $
#include "cbase.h"
#include "director.h"
#include "abilities/baseability.h"
#include "nextbot/nextbotbodyinterface.h"
#include "nextbot/nextbotvisioninterface.h"
#include "nextbot/nextbotlocomotioninterface.h"

#include "../spitter.h"
#include "spitterassault.h"
#include "spitterprepareambush.h"
#include "nextbot/behavior/behaviormoveto.h"
#include "zombiebot/infected/infected.h"		// for path cost
#include "terrornav.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar ZombieAttackFlowRange;

extern ConVar z_spitter_range;

#undef SPITTER_VERBOSE

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
SpitterAssault::SpitterAssault()
{
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
ActionResult< Spitter > SpitterAssault::OnStart( Spitter *me, Action< Spitter > *priorAction )
{
	m_hVictim = NULL;
	m_chasePath.Invalidate();
	m_resumeAssaultTimer.Invalidate();
	m_bIsSpitting = false;
	me->SetSpitTarget( NULL );
#if defined(SPITTER_VERBOSE)
	Msg("SPITTER: Beginning assault\n");
#endif
	return Continue();
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
ActionResult< Spitter > SpitterAssault::Update( Spitter *me, float interval )
{
	assert( me->GetCustomAbility() != NULL );

	IBody *pBody = me->GetBodyInterface();
	ILocomotion *pMover = me->GetLocomotionInterface();
	ZombieBotVision *pVision = me->GetVisionInterface();

	if( m_bIsSpitting && !m_resumeAssaultTimer.HasStarted() )
	{
		// If I'm in the process of spitting, but I haven't spat yet, and my
		// target dies or goes away, I abort the spit and try to find a
		// different target.
		CBaseEntity *pSpitTarget = me->GetSpitTarget();
		if( !pSpitTarget || !pSpitTarget->IsAlive() )
		{
			m_bIsSpitting = false;
			me->SetSpitTarget( NULL );
		}
	}

	if( !m_bIsSpitting )
	{
		// Only choose new victims if I am not spitting right now. I commit to 
		// the person I started out spitting at. This way we don't have the 
		// bugs where the spit flies at an odd angle because the spitter made
		// a last-minute change of target.
		m_hVictim = me->ChooseVictim( m_hVictim );
	}

	if ( !m_hVictim )
	{
		// Hopefully we can find a victim on the next pass
		return Continue();
	}

	// Make my victim my spit target.
	me->SetSpitTarget( m_hVictim );

	// Always track the victim with our head.
	pBody->AimHeadTowards( m_hVictim, IBody::CRITICAL, 0.5f );

	if( m_bIsSpitting )
	{
		// In the process of spitting. Wait until we're facing them, then press the button.
		// Make this a 2D check.
		if( !m_resumeAssaultTimer.HasStarted() )
		{
			Vector vecTargetPosition = me->GetSpitTarget()->GetAbsOrigin();
			vecTargetPosition.z = me->GetAbsOrigin().z;
			if( UTIL_IsFacingWithinTolerance( me, vecTargetPosition, 0.98f ) && me->IsCustomAbilityReadyToFire() )
			{
				me->PressFireButton();

				if( !m_resumeAssaultTimer.HasStarted() )
				{
					m_resumeAssaultTimer.Start( 1.0f );
				}
			}
		}
		else if( m_resumeAssaultTimer.IsElapsed() )
		{
			m_resumeAssaultTimer.Invalidate();
			m_bIsSpitting = false;
		}
	}
	else
	{
		// Out of range.
		InfectedPathCost cost( me );
		m_chasePath.Update( me, m_hVictim, cost );

		if( m_chasePath.IsValid() )
		{
			// Run the path.
			if ( !pMover->IsClimbingOrJumping() && !pMover->IsUsingLadder() && pMover->IsOnGround() )
			{	
				if ( !pBody->IsActivity( ACT_RUN ) )
				{
					pBody->StartActivity( ACT_RUN );
				}
			}		
		}
		else
		{
			// no valid path - just move directly towards them. 
			me->GetLocomotionInterface()->Approach( m_hVictim->GetAbsOrigin() );
		}
	}

	if( pVision->IsLineOfSightClearToEntity( m_hVictim ) && UTIL_IsFacingWithinTolerance( me, m_hVictim, 0.8f ) && (me->GetFlags() & FL_ONGROUND) )
	{
		if( me->IsCustomAbilityReadyToFire() && me->GetRangeSquaredTo( m_hVictim ) < Square( z_spitter_range.GetFloat() ) )
		{
			// Enemy is close enough to spit at, just make sure I'm aiming well.
			pMover->Stop();
			m_bIsSpitting = true;
		}
		else if( me->GetRangeSquaredTo( m_hVictim ) < Square( 42.0f ) )
		{
			// Just punch at them.
			me->PressMeleeButton();
		}
	}

	return Continue();
}




