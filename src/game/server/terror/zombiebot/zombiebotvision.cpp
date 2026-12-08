// ZombieBotVision.cpp
// Implementation of the common infected vision system
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "zombiebot/zombiebotvision.h"
#include "zombiebot/infected/infected.h"
#include "nextbotutil.h"

#include "terrorplayer.h"
#include "terrorshared.h"
#include "terrorfunctorutils.h"
#include "playercollector.h"
#include "director_session.h"

#include "world.h" // for time of day

#include "tier0/vprof.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar ZombieNoticeNearRange( "z_notice_near_range", "100", FCVAR_CHEAT );

ConVar NextBotVisionNoticeHiddenRange( "nb_vision_notice_hidden_range", "50", FCVAR_CHEAT );

ConVar NextBotIgnoreSurvivors( "nb_vision_ignore_survivors", "0", FCVAR_CHEAT );

extern ConVar ZombieVisionRange;
extern ConVar ZombieVisionRangeObscured;
extern ConVar ZombieVisionRangeObscuredAlert;
extern ConVar ZombieVisionRangeAlert;
extern ConVar NextBotBlind;

extern bool IsInCommentaryMode( void );



//------------------------------------------------------------------------------------------
ZombieBotVision::ZombieBotVision( INextBot *bot ) : IVision( bot )
{
}


//------------------------------------------------------------------------------------------
/**
 * Reset to initial state
 */
void ZombieBotVision::Reset( void )
{
	IVision::Reset();
	
	m_neutralReactionTime = RandomFloat( 0.4f, 0.6f );
	m_alertReactionTime = RandomFloat( 0.2f, 0.4f );

	m_subject = NULL;
	m_subjectRangeSq = 999999999.9f;
	m_updateTimer.Invalidate();
}


//------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void ZombieBotVision::Update( void )
{
	VPROF_BUDGET( "ZombieBotVision::Update", "ZOMBIE" );

	bool bIsBlind = NextBotBlind.GetBool();
	CTerrorPlayer *pBot = ToTerrorPlayer( GetBot()->GetEntity() );
	if ( pBot && ( pBot->GetSenseFlags() & CTerrorPlayer::CANT_SEE ) )
		bIsBlind = true;

	// throttle update rate
	if ( !m_updateTimer.IsElapsed() || bIsBlind )
	{
		return;
	}


	if ( GetBot()->GetBodyInterface()->IsArousal( IBody::NEUTRAL ) )
	{
		// wandering zombies need to use their actual visual reaction time
		m_updateTimer.Start( 0.5f * GetMinRecognizeTime() );
	}
	else
	{
		// update much less often once the zombie is attacking
		// because it can't lose its target any only needs to 
		// periodically make sure its attacking the closest
		// target.
		m_updateTimer.Start( RandomFloat( 1.0f, 2.0f ) );
	}


	// collect all living survivors
	PlayerCollector theSurvivors( TEAM_SURVIVOR );
	ForEachSurvivor( theSurvivors );

	// find the closest visible
	m_subjectRangeSq = 99999999999.9f;
	CBaseEntity *close = NULL;

	TerrorNavArea *myArea = (TerrorNavArea *)GetBot()->GetEntity()->GetLastKnownArea();

	FOR_EACH_VEC( theSurvivors.m_playerVector, it )
	{
		CTerrorPlayer *survivor = theSurvivors.m_playerVector[ it ];

		if ( IsIgnored( survivor ) )
		{
			continue;
		}

		float rangeSq = GetBot()->GetRangeSquaredTo( survivor );
		if ( rangeSq < m_subjectRangeSq )
		{
			TerrorNavArea *survivorArea = survivor->GetLastKnownArea();

			// Don't trust IsPotentiallyVisible at short ranges - doors incorrectly block IsPotentiallyVisible
			if ( survivorArea == NULL || myArea == NULL || myArea->IsPotentiallyVisible( survivorArea ) || rangeSq < Sqr( 200 ) )
			{
				if ( IsAbleToSee( survivor, IVision::USE_FOV ) )
				{
					close = survivor;
					m_subjectRangeSq = rangeSq;
				}
			}
		}
	}

	if ( close != NULL )
	{
		m_timeSinceVisibleTimer.Start();
	}

	// if subject changed, call event handlers
	if ( close != m_subject )
	{
		CBaseEntity *oldSubject = m_subject;

		// in case event handlers access vision interface
		m_subject = close;

		// changed subject
		GetBot()->OnLostSight( oldSubject );

		if ( close )
		{
			GetBot()->OnSight( close );
		}

		GetBot()->OnThreatChanged( close );
	}
}


//------------------------------------------------------------------------------------------
extern ConVar ZombieVisionRangeDaylight;
float ZombieBotVision::GetMaxVisionRange( void ) const
{
	IBody *body = GetBot()->GetBodyInterface();
	
	bool isAlert = body && !body->IsArousal( IBody::NEUTRAL );

	// if we are standing in an OBSCURED area, we can't see very far
	TerrorNavArea *area = (TerrorNavArea *)GetBot()->GetEntity()->GetLastKnownArea();
	
	if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_OBSCURED ) )
	{
		if ( isAlert )
		{
			return ZombieVisionRangeObscuredAlert.GetFloat();
		}
		else
		{
			return ZombieVisionRangeObscured.GetFloat();
		}
	}

	if( IsTimeOfDayBetween( TIME_MORNING, TIME_DUSK ) || GetBot()->GetEntity()->GetGender() == GENDER_CLOWN || GetBot()->GetEntity()->GetGender() == GENDER_JIMMY ) 
	{
		// Everyone sees farther in the daytime. Clowns always see farther, in order to effect their personality
		// as being more confrontational than other common infected.  And Jimmy sees like a goddamn hawk.
		return ZombieVisionRangeDaylight.GetFloat();
	}
	
	if ( !isAlert )
	{
		return ZombieVisionRange.GetFloat();
	}
	else
	{
		return ZombieVisionRangeAlert.GetFloat();
	}

	return 0.0f;
}


//------------------------------------------------------------------------------------------
float ZombieBotVision::GetMinRecognizeTime( void ) const
{
	if ( !GetBot()->GetBodyInterface()->IsArousal( IBody::NEUTRAL ) )
	{
		return m_alertReactionTime;
	}

	return m_neutralReactionTime;
}


//------------------------------------------------------------------------------------------
/**
 * Anything closer than this range is always noticed
 */
extern ConVar ZombieVisionRangeDaylight;
float ZombieBotVision::GetNearNoticeRange( void ) const
{
	float flNoticeNearRange = ZombieNoticeNearRange.GetFloat();

	if ( IsTimeOfDayBetween( TIME_MORNING, TIME_DUSK ) || GetBot()->GetEntity()->GetGender() == GENDER_CLOWN || GetBot()->GetEntity()->GetGender() == GENDER_JIMMY )
	{
		// See farther in daytime maps, be less lethargic.
		flNoticeNearRange = ZombieVisionRangeDaylight.GetFloat();
	}

	return flNoticeNearRange;
}


//------------------------------------------------------------------------------------------
/**
 * Return true if we 'notice' the subject, even if we have clear LOS
 */
bool ZombieBotVision::IsNoticed( CBaseEntity *subject ) const
{
	if ( IsIgnored( subject ) )
	{
		// never notice this
		return false;
	}
	
	if ( !subject->IsPlayer() )
	{
		return true;
	}
	
	CTerrorPlayer *player = (CTerrorPlayer *)subject;
	if ( !player->IsOnASurvivorTeam() )
	{
		return true;
	}

	if ( NextBotIgnoreSurvivors.GetBool() )
	{
		return false;
	}

	if ( !GetBot()->ReactToSurvivorVisibility() )
	{
		return false;
	}

	// can't notice survivors during the ready time
	if ( TheDirector->GetSessionManager()->IsWaitingForTeamReady() )
	{
		return false;
	}

#if 0
	// can't notice "hidden" Survivors
	if ( GetBot()->IsRangeGreaterThan( subject, NextBotVisionNoticeHiddenRange.GetFloat() ) )
	{
		const float forgetTime = 2.0f;
		if ( player->IsCamouflaged( CTerrorPlayer::AT_LEAST_PARTIALLY ) &&
			player->GetCamouflagedDuration() > forgetTime )
		{
			return false;
		}
	}
#endif

	// if we are alert, notice everything
	IBody *body = GetBot()->GetBodyInterface();
	if ( body && !body->IsArousal( IBody::NEUTRAL ) )
	{
		return true;
	}
	
	// do we notice this Survivor?
	if ( player->IsIT() ) 					// always notice "IT"
	{
		return true;
	}
	
	float playerSpeedSq = player->GetAbsVelocity().LengthSqr();
	const float runSpeed = 150.0f;
	const float walkSpeed = 30.0f;
	if ( playerSpeedSq > runSpeed * runSpeed )
	{
		// always notice runners so Survivors can't just run through the world
		return true;
	}

	// notice if they point their flashlight at me
	bool isShiningFlashlightOnMe = false;

	if ( player->FlashlightIsOn() && body )
	{
		Vector toMe = body->GetEyePosition() - player->EyePosition();
		toMe.NormalizeInPlace();

		Vector lightVector;
		player->EyeVectors( &lightVector );

		const float twentyDegrees = 0.9396f;
		if ( DotProduct( toMe, lightVector ) > twentyDegrees )
		{
			// they are shining a light at me
			isShiningFlashlightOnMe = true;
		}
	}

	if ( isShiningFlashlightOnMe || ( playerSpeedSq > walkSpeed * walkSpeed && !player->IsStill() ) )
	{
		// notice walkers if they get close, or anyone shining a flashlight at me
		if ( GetBot()->IsRangeLessThan( player, GetNearNoticeRange() ) )
		{
			return true;
		}
	}
	
	// Survivors who are standing still are only noticed if we bump into them (or have our flashlight on)
	
	// we don't notice them
	return false;
}


//------------------------------------------------------------------------------------------
/**
 * Ignore other zombies - too expensive to track them all
 */
bool ZombieBotVision::IsIgnored( CBaseEntity *subject ) const
{
	if( IsInCommentaryMode() && subject->IsPlayer() && !((CBasePlayer *)subject)->IsBot() ) //Ignore human controlled survivors in commentary mode
	{
		return true;
	}

	if ( GetBot()->GetEntity()->GetTeamNumber() == TEAM_L4D1_SURVIVOR )
	{
		return true;
	}

	if ( GetBot()->GetEntity()->IsPlayer() )
	{
		// special infected notice everything (this prevents crouching hunters from failing the check below
		return false;
	}

	// if we're sitting or lying down with our eyes closed, we don't see anything
	if ( !GetBot()->GetBodyInterface()->IsActualPosture( IBody::STAND ) )
	{
		return true;
	}

	CBaseCombatCharacter *actor = subject->MyCombatCharacterPointer();
	
	return ( actor && actor->GetTeamNumber() == TEAM_ZOMBIE );
}


