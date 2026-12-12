//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Code for a spitter to find a location to ambush from
//
// $NoKeywords: $
#include "cbase.h"
#include "zoneswitches.h"
#include "director.h"
#include "abilities/baseability.h"
#include "nextbot/nextbotbodyinterface.h"
#include "nextbot/nextbotvisioninterface.h"
#include "nextbot/nextbotlocomotioninterface.h"

#include "../spitter.h"
#include "spitterprepareambush.h"
#include "spitterassault.h"
#include "nextbot/behavior/behaviormoveto.h"
#include "zombiebot/infected/infected.h"		// for path cost
#include "terrornav.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieAllowAIToUseAbilities;
extern ConVar ZombieAttackFlowRange;

ConVar z_spitter_range("z_spitter_range", "850", FCVAR_CHEAT );
ConVar z_spitter_high_chance("z_spitter_high_chance", "10", FCVAR_CHEAT );
ConVar z_spitter_max_wait_time("z_spitter_max_wait_time", "30", FCVAR_CHEAT );

#undef SPITTER_VERBOSE


//----------------------------------------------------------------------------------------------
SpitterPrepareAmbush::SpitterPrepareAmbush( void ) 
{
}


//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
ActionResult< Spitter > SpitterPrepareAmbush::OnStart( Spitter *me, Action< Spitter > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	m_pAmbushTargetArea = NULL;
	m_path.Invalidate();

	m_nNumPathfindingFailures = 0;

	return Continue();
}


//----------------------------------------------------------------------------------------------
ActionResult< Spitter > SpitterPrepareAmbush::Update( Spitter *me, float interval )
{
	ILocomotion *pMover = me->GetLocomotionInterface();
	IBody *pBody = me->GetBodyInterface();

	if( ( TheDirector->IsFinale() || me->ShouldAdvanceOnSurvivors() ) && me->IsCustomAbilityReadyToFire() )
	{
		// Get into the mix.
		return ChangeTo( new SpitterAttack, "Finale started" );
	}

	if( m_pAmbushTargetArea == NULL )
	{
		m_pAmbushTargetArea = FindAmbushTargetArea( me, z_spitter_range.GetFloat() * 1.5f );
	}

	if( m_pAmbushTargetArea )
	{
		TerrorNavArea *pMyNavArea = me->GetLastKnownArea();

		if( pMyNavArea == m_pAmbushTargetArea )
		{
			m_path.Invalidate();
			if (!pBody->IsActivity( ACT_IDLE ) )
			{
				pBody->StartActivity( ACT_IDLE );
			}

			return ChangeTo( new SpitterWaitInAmbush, "Made it to my ambush spot. Waiting." );
		}

		if( !m_path.IsValid() )
		{
			InfectedPathCost cost( me );

			if( !m_path.Compute( me, m_pAmbushTargetArea->GetCenter(), cost ) )
			{
				// Can't get there, so it's not a good ambush area. Force a re-selection.
				m_nNumPathfindingFailures++;
				m_pAmbushTargetArea = NULL;
			}
		}

		if( m_path.IsValid() )
		{
			m_nNumPathfindingFailures = 0;
			m_path.Update( me );	

			// set animation state	
			if ( !pMover->IsClimbingOrJumping() && !pMover->IsUsingLadder() && pMover->IsOnGround() )
			{	
				if (!pBody->IsActivity( ACT_RUN ) )
				{
					pBody->StartActivity( ACT_RUN );
				}
			}

			if( pMover->IsStuck() )
			{
				if ( g_ZoneServer.ShowMessage( 22 ) )
					Msg("Spitter %d mover is STUCK\n", me->entindex() );
				return ChangeTo( new SpitterAttack, "Mover got stuck - attacking" );
			}
		}
	}
	else
	{
		if( TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR ) )
		{
			return ChangeTo( new SpitterAttack, "Did not locate an ambush spot - EXPOSED" );
		}

		return ChangeTo( new SpitterWaitInAmbush, "Did not locate an ambush spot but still hidden" );
	}

	if( m_nNumPathfindingFailures > 10 )
	{
		Msg("Spitter %d is failing excessively\n", me->entindex() );
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Spitter > SpitterPrepareAmbush::OnInjured( Spitter *me, const CTakeDamageInfo &info )
{
	if( me->IsCustomAbilityReadyToFire() )
	{
		return TryChangeTo( new SpitterAttack );
	}

	return TryToSustain();
}

//--------------------------------------------------------------------------------------------------------
class SpitterAmbushAreaCollector
{
	bool m_checkForDuplicates;
public:
	SpitterAmbushAreaCollector( TerrorNavArea *pHighestFlowArea, bool checkForDuplicates = false )
	{
		m_pHighestFlowArea = pHighestFlowArea;
		m_flHighestFlowDist = pHighestFlowArea->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL );
		m_checkForDuplicates = checkForDuplicates;
	}

	bool operator() ( CNavArea *area )
	{
		TerrorNavArea *pTerrorNavArea = dynamic_cast<TerrorNavArea*>(area);

		if( pTerrorNavArea != NULL )
		{
			if ( m_checkForDuplicates && m_area.HasElement( pTerrorNavArea ) )
				return true;

			if( pTerrorNavArea->HasSpawnAttributes(TerrorNavArea::SPAWN_ESCAPE_ROUTE) && !area->HasAvoidanceObstacle() )
			{
				if( pTerrorNavArea->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL ) > m_flHighestFlowDist && !pTerrorNavArea->IsCompletelyVisible( m_pHighestFlowArea ) )
				{
					if( pTerrorNavArea->GetSizeX() >= 30.0f && pTerrorNavArea->GetSizeY() >= 30.0f && !pTerrorNavArea->HasAttributes( NAV_MESH_CROUCH ) && !pTerrorNavArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
					{
						// Don't hide in a saferoom or under anything.
						m_area.AddToTail( pTerrorNavArea );
					}
				}
			}
		}

		return true;
	}

	TerrorNavArea *m_pHighestFlowArea;
	float m_flHighestFlowDist;
	CUtlVector< TerrorNavArea * > m_area;
};

//----------------------------------------------------------------------------------------------
// Pick a nearby spot on the escape route that we're going to use as the target area. When 
// Survivors get near, we'll pop up and spit at them. This is different than the spot at which
// we will stand in order to do so.
//----------------------------------------------------------------------------------------------
TerrorNavArea *SpitterPrepareAmbush::FindAmbushTargetArea( Spitter *me, float flRange ) const
{
	CTerrorPlayer *pHighestSurvivor = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();

	if( !pHighestSurvivor )
	{
		return NULL;
	}

	TerrorNavArea *pHighestArea = pHighestSurvivor->GetLastKnownArea();

	if( !pHighestArea )
	{
		return NULL;
	}

	SpitterAmbushAreaCollector collector( pHighestArea );
	collector.m_area.EnsureCapacity( 512 );
	SearchSurroundingAreas( me->GetLastKnownArea(), me->GetAbsOrigin(), collector, flRange );

	if( collector.m_area.Count() < 1 )
		return NULL;

	if( RandomInt( 1, 100 ) <= 20 )
	{
		// Take the highest spot available.
		float highest = -99999.0f;
		int highestIndex = -1;

		for( int i = 0 ; i < collector.m_area.Count() ; i++ )
		{
			if( collector.m_area[ i ]->GetCenter().z > highest )
			{
				highestIndex = i;
				highest = collector.m_area[ i ]->GetCenter().z;
			}
		}

		if( highestIndex > -1 )
		{
			return collector.m_area[ highestIndex ];
		}
	}

	// Return a random nav area.
	return collector.m_area[ RandomInt( 0, collector.m_area.Count() - 1 ) ];
}

//----------------------------------------------------------------------------------------------
// Move in to attack at all cost
//----------------------------------------------------------------------------------------------
EventDesiredResult< Spitter > SpitterPrepareAmbush::OnCommandAssault( Spitter *me )
{
	return TryChangeTo( new SpitterAssault, RESULT_CRITICAL, "Assault!" );
}




//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
SpitterWaitInAmbush::SpitterWaitInAmbush()
{

}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
ActionResult< Spitter > SpitterWaitInAmbush::OnStart( Spitter *me, Action< Spitter > *priorAction )
{
	IBody *body = me->GetBodyInterface();
	body->SetArousal( IBody::INTENSE );
	body->SetDesiredPosture( IBody::STAND );

	m_pAmbushArea = NULL;

#if defined(SPITTER_VERBOSE)
	Msg("SPITTER: Reached ambush spot\n" );
#endif

	m_TimerStopWaiting.Start( z_spitter_max_wait_time.GetFloat() );

	return Continue();
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
EventDesiredResult< Spitter > SpitterWaitInAmbush::OnInjured( Spitter *me, const CTakeDamageInfo &info )
{
	if( me->IsCustomAbilityReadyToFire() )
	{
		return TryChangeTo( new SpitterAttack );
	}

	return TryToSustain();
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
ActionResult< Spitter > SpitterWaitInAmbush::Update( Spitter *me, float interval )
{
	IBody *pBody = me->GetBodyInterface();

	CTerrorPlayer *pPlayer = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();

	pBody->AimHeadTowards( pPlayer );

	if( TheDirector->IsFinale() && me->IsCustomAbilityReadyToFire() )
	{
		// Get into the mix.
		return ChangeTo( new SpitterAttack, "Finale started" );
	}

	if( !m_pAmbushArea )
	{
		m_pAmbushArea = me->GetLastKnownArea();
	}

	if( !m_pAmbushArea )
	{
		return Continue();
	}

	// If I have been hiding for a long time, go out there and fight so that spitters don't seem like such
	// rare creatures.
	if( m_TimerStopWaiting.HasStarted() && m_TimerStopWaiting.IsElapsed() )
	{
		return ChangeTo( new SpitterAttack, "I have been hiding for too long." );
	}

	// If the survivors have passed me on the flow, go on into attack mode.
	CTerrorPlayer *pHighestFlowSurvivor = TheDirector->GetTacticalServices()->GetHighestFlowSurvivor();
	if( pHighestFlowSurvivor != NULL && me->GetFlowDistance() < pHighestFlowSurvivor->GetFlowDistance() )
	{
		return ChangeTo( new SpitterAttack, "Survivors passed me on the flow" );
	}

	if( TheDirector->GetTacticalServices()->IsVisibleToTeam( me, TEAM_SURVIVOR, 0, 0.0f, m_pAmbushArea ) )
	{
		if( me->IsCustomAbilityReadyToFire() )
		{
			return ChangeTo( new SpitterAttack, "Survivors revealed my position" );
		}

		return ChangeTo( new SpitterPrepareAmbush, "I can't spit so I have to move" );
	}

	if( pPlayer != NULL )
	{
		TerrorNavArea *pSurvivorNavArea = pPlayer->GetLastKnownArea();
		if( pSurvivorNavArea != NULL )
		{
			float flDist = m_pAmbushArea->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL ) - pSurvivorNavArea->GetFlowDistance( TerrorNavArea::INCREASING_TOWARD_GOAL );

			if( flDist <= 60.0f * 12.0f && me->IsCustomAbilityReadyToFire() )
			{
				return ChangeTo( new SpitterAttack, "Springing my ambush!" );
			}
		}
	}

	return Continue();
}

//----------------------------------------------------------------------------------------------
// Move in to attack at all cost
//----------------------------------------------------------------------------------------------
EventDesiredResult< Spitter > SpitterWaitInAmbush::OnCommandAssault( Spitter *me )
{
	return TryChangeTo( new SpitterAssault, RESULT_CRITICAL, "Assault!" );
}



//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
SpitterAttack::SpitterAttack()
{
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
ActionResult< Spitter > SpitterAttack::OnStart( Spitter *me, Action< Spitter > *priorAction )
{
	m_hVictim = NULL;
	m_chasePath.Invalidate();
	m_resumeAmbushTimer.Invalidate();
	m_bIsSpitting = false;
	me->SetSpitTarget( NULL );
#if defined(SPITTER_VERBOSE)
	Msg("SPITTER: Beginning attack\n");
#endif
	return Continue();
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
ActionResult< Spitter > SpitterAttack::Update( Spitter *me, float interval )
{
	assert( me->GetCustomAbility() != NULL );

	IBody *pBody = me->GetBodyInterface();
	ILocomotion *pMover = me->GetLocomotionInterface();
	ZombieBotVision *pVision = me->GetVisionInterface();

	if( m_bIsSpitting && !m_resumeAmbushTimer.HasStarted() )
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

	if ( me->ShouldRetreatToCover() )
	{
		// Director told me to retreat
		// TODO: Need a retreat behavior
	}

	if( !m_bIsSpitting )
	{
		// Only choose new victims if I am not spitting right now. I commit to 
		// the person I started out spitting at. This way we don't have the 
		// bugs where the spit flies at an odd angle because the spitter made
		// a last-minute change of target.
		m_hVictim = me->ChooseVictim( m_hVictim );
	}

	if( !m_hVictim )
	{
		// If we have no victim, go back to ambushing.
		pMover->Stop();
		return ChangeTo( new SpitterPrepareAmbush );
	}

	// Make my victim my spit target.
	me->SetSpitTarget( m_hVictim );

	// Always track the victim with our head.
	pBody->AimHeadTowards( m_hVictim, IBody::CRITICAL, 0.5f );

	if( m_bIsSpitting )
	{
		// In the process of spitting. Wait until we're facing them, then press the button.
		// Make this a 2D check.
		if( !m_resumeAmbushTimer.HasStarted() )
		{
			Vector vecTargetPosition = me->GetSpitTarget()->GetAbsOrigin();
			vecTargetPosition.z = me->GetAbsOrigin().z;
			if( UTIL_IsFacingWithinTolerance( me, vecTargetPosition, 0.98f ) && me->IsCustomAbilityReadyToFire() )
			{
				me->PressFireButton();

				if( !m_resumeAmbushTimer.HasStarted() )
				{
					m_resumeAmbushTimer.Start( 1.0f );
				}
			}
		}
		else if( m_resumeAmbushTimer.IsElapsed() )
		{
			if( RandomInt( 0, 100 ) < 50 )
			{
				// 50% chance that I'll run off and prepare another ambush. Otherwise, I'll charge in.
				return ChangeTo( new SpitterPrepareAmbush, "Done spitting" );
			}

			m_resumeAmbushTimer.Invalidate();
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

//----------------------------------------------------------------------------------------------
// Move in to attack at all cost
//----------------------------------------------------------------------------------------------
EventDesiredResult< Spitter > SpitterAttack::OnCommandAssault( Spitter *me )
{
	return TryChangeTo( new SpitterAssault, RESULT_CRITICAL, "Assault!" );
}


