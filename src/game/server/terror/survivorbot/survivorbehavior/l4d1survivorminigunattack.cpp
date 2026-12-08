//========= Copyright © 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: Minigun attack behavior
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "l4d1survivorminigunattack.h"
#include "terrorfunctorutils.h"
#include "abilities/baseability.h"
#include "weapons/terrorweapon.h"
#include "terrorgamerules.h"

#include "survivorbot/survivorbehavior/survivorcollectobject.h"
#include "survivorbot/survivorlegs/survivorlegswait.h"

#include "zombiebot/infected/infected.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar SurvivorBotDontShoot;
extern ConVar SurvivorBotVomitBlindTime;
extern ConVar ZombieExplodingOuterRadius;
extern ConVar car_alarm_distance;

extern bool IsCarAlarmSetOff( CBaseEntity *carAlarmCar );
extern bool IsCarAlarmSpent( CBaseEntity *carAlarmCar );

extern ConVar z_witch_wander_hear_radius;

//----------------------------------------------------------------------------------------------
class BoomerFilter : public INextBotEntityFilter
{
public:
	virtual bool IsAllowed( CBaseEntity *entity ) const
	{
		if ( entity && entity->IsPlayer() && entity->IsAlive() )
		{
			CTerrorPlayer *player = ToTerrorPlayer( entity );
			return player->IsA( ZOMBIE_BOOMER );
		}
		return false;
	}
};


//----------------------------------------------------------------------------------------------
/**
* NOTE: Attacking behavior does not modify leg behavior, so we can approach something while attacking
*/
SurvivorActionResult L4D1SurvivorMinigunAttack::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_target = NULL;
	m_targetFrame = 0;

	me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsWait );

	return Continue();
}


//----------------------------------------------------------------------------------------------
void L4D1SurvivorMinigunAttack::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->GetIntentionInterface()->PopLegsStack();
}


//----------------------------------------------------------------------------------------------
class AnyoneTooCloseToBoomerCheck
{
public:
	AnyoneTooCloseToBoomerCheck( CBaseEntity *boomer )
	{
		m_boomer = boomer;
	}

	bool operator() ( CTerrorPlayer *survivor )
	{
		if ( survivor->IsAlive() && !survivor->IsIncapacitated() )
		{
			// check range to boomer
			Vector toVictim = survivor->GetAbsOrigin() - m_boomer->GetAbsOrigin();
			float range = toVictim.NormalizeInPlace();
			if ( range < 1.1f * ZombieExplodingOuterRadius.GetFloat() )
			{
				// ignore Boomers above us
				if ( toVictim.z >= -0.7071f )
				{
					if ( survivor->IsLineOfSightClear( m_boomer, CBaseCombatCharacter::IGNORE_ACTORS ) )
					{
						// in range and unobstructed line to boomer - not safe
						return false;			
					}
				}
			}			
		}

		return true;
	}

	CBaseEntity *m_boomer;
};


extern ConVar SurvivorBotCloseThreatRange;

//----------------------------------------------------------------------------------------------
class ThreatSelector
{
public:
	ThreatSelector( SurvivorBot *me )
	{
		m_me = me;	
		me->EyeVectors( &m_myViewVector );

		// 		if ( me->IsDebugging( NEXTBOT_BEHAVIOR | NEXTBOT_LOOK_AT ) )
		// 		{
		// 			NDebugOverlay::HorzArrow( me->EyePosition(), me->EyePosition() + 50.0f * m_myViewVector, 2.0f, 0, 255, 0, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
		// 		}

		m_nearTarget = NULL;
		m_targetAimError = FLT_MAX;
		m_farTarget = NULL;
	}

	bool operator() ( const RecognizedActor &recognized )
	{
		CBaseCombatCharacter *threat = recognized.GetActor();

		if ( threat->IsAlive() )
		{
			if ( m_me->IsRangeLessThan( threat, SurvivorBotCloseThreatRange.GetFloat() ) )
			{
				// so close we want to prioritize minimizing head turns over danger
				Vector toThreat = threat->EyePosition() - m_me->EyePosition();
				toThreat.z = 0.0f;
				toThreat.NormalizeInPlace();

				// 0 = dead on, 0.5 = side, 1 = behind
				float aimError = 1.0f - ( 0.5f * ( DotProduct( m_myViewVector, toThreat ) + 1.0f ) );

				if ( aimError < m_targetAimError )
				{
					if ( m_me->GetVisionInterface()->IsLineOfSightClearToEntity( threat ) )
					{
						m_targetAimError = aimError;
						m_nearTarget = threat;
					}
				}
			}
			else if ( m_farTarget == NULL )
			{
				// threat is out a bit - keep the most dangerous (ie: first) one
				if ( m_me->GetVisionInterface()->IsLineOfSightClearToEntity( threat ) )
				{
					m_farTarget = threat;
				}
			}
		}

		return true;
	}

	SurvivorBot *m_me;
	Vector m_myViewVector;

	CBaseCombatCharacter *m_nearTarget;
	float m_targetAimError;

	CBaseCombatCharacter *m_farTarget;
};


//----------------------------------------------------------------------------------------------
/**
* Evaluate our current set of threats and pick the best target to
* actually fire at right now, based on minimizing head turns, etc.
*/
CBaseCombatCharacter *L4D1SurvivorMinigunAttack::SelectTarget( SurvivorBot *me )
{
	// we don't have a target if we're blinded by Boomer vomit
	if ( IsBlindedByVomit( me ) )
	{
		return NULL;
	}

	if ( gpGlobals->framecount == m_targetFrame )
	{
		return m_target;
	}

	ThreatSelector select( me );
	me->GetIntentionInterface()->ForEachThreat( select );

	// if we have a near threat, use it, otherwise use the normal threat assessment
	if ( select.m_nearTarget )
	{
		m_target = select.m_nearTarget;
	}
	else
	{
		m_target = select.m_farTarget;
	}

	m_targetFrame = gpGlobals->framecount;
	return m_target;
}


//----------------------------------------------------------------------------------------------
/**
* Aiming simulation
*/
void L4D1SurvivorMinigunAttack::AimWeapon( SurvivorBot *me )
{
	CBaseCombatCharacter *target = SelectTarget( me );

	if ( target )
	{
		me->GetBodyInterface()->AimHeadTowards( target, IBody::IMPORTANT, 3.0f, NULL, "Aiming at selected target" );
	}
}


//----------------------------------------------------------------------------------------------
/**
* Determine if we should actually fire at our threat.
* Return true if we are firing.
*/
bool L4D1SurvivorMinigunAttack::FireWeapon( SurvivorBot *me )
{
	VPROF_BUDGET("L4D1SurvivorMinigunAttack::FireWeapon", "L4D1SurvivorMinigunAttack::FireWeapon");
	//const SurvivorTeamSituation &team = me->GetTeamSituation();

	if ( SurvivorBotDontShoot.GetBool() )
	{
		return false;
	}

	CBaseCombatCharacter *target = SelectTarget( me );

	if ( target == NULL || !target->IsAlive() )
	{
		if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
		{
			DevMsg( "%3.2f: %s: NOT FIRING because target is dead/gone\n", gpGlobals->curtime, me->GetDebugIdentifier() );
		}
		return false;
	}

	// don't shoot calm Witches!
	ZombieClassType threatClass = me->ClassifyZombie( target );
	if ( threatClass == ZOMBIE_WITCH )
	{
		Infected *infectedThreat = dynamic_cast< Infected * >( target );

		if ( !infectedThreat->GetBodyInterface()->IsArousal( IBody::INTENSE ) )
		{
			// the witch isn't attacking - don't shoot at her
			if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
			{
				DevMsg( "%3.2f: %s: NOT FIRING because target Witch is calm\n", gpGlobals->curtime, me->GetDebugIdentifier() );
			}
			return false;
		}
	}

	// The above check tells us whether or not to directly engage a witch. Now we have to make sure that we don't accidentally make a
	// witch mad by firing near her when attacking a different target (sjb)
	if( threatClass != ZOMBIE_WITCH && TheDirector->GetWitchCount() > 0 && me->IsAnyWitchCloserThan( z_witch_wander_hear_radius.GetFloat() + 24.0f ) ) // 2 foot buffer space
	{
		DevMsg( "%3.2f: %s: NOT FIRING because I am very close to a calm witch.\n", gpGlobals->curtime, me->GetDebugIdentifier() );
		return false;
	}

	// weapon firing
	const Vector &eyePos = me->EyePosition();
	Vector toThreat = target->WorldSpaceCenter() - eyePos;

	float rangeToEnemy = toThreat.NormalizeInPlace();

	const float closeRange = 500.0f;
	const float farRange = 3000.0f;

	const float minSightTime = 0.3f;
	const float maxSightTime = 1.0f;
	float sightTime;

	if ( rangeToEnemy < closeRange )
	{
		sightTime = minSightTime;
	}
	else if ( rangeToEnemy > farRange )
	{
		sightTime = maxSightTime;
	}
	else
	{
		sightTime = minSightTime + ( maxSightTime - minSightTime ) * ( rangeToEnemy - closeRange ) / ( farRange - closeRange );
	}

	const float sprayRange = 150.0f;
	bool isSpraying = rangeToEnemy < sprayRange && me->GetVisionInterface()->IsInFieldOfView( target );

	if ( !isSpraying && ( !me->GetBodyInterface()->IsHeadSteady() || me->GetBodyInterface()->GetHeadSteadyDuration() < sightTime ) )
	{
		if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
		{
			DevMsg( "%3.2f: %s: NOT FIRING because our head hasn't been still long enough\n", gpGlobals->curtime, me->GetDebugIdentifier() );
		}
	}
	else
	{
		//
		// Do we have an enemy in our sights?
		//
		const float size = MAX( target->WorldAlignSize().x, target->WorldAlignSize().y );

		// aiming tolerance depends on how close the target is - closer targets subtend larger angles
		float aimTolerance = (float)cos( atan( size / rangeToEnemy ) );

		float onTarget = DotProduct( toThreat, me->GetBodyInterface()->GetViewVector() );

		if ( !isSpraying && onTarget < aimTolerance )
		{
			if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
			{
				DevMsg( "%3.2f: %s: NOT FIRING because our aim is off\n", gpGlobals->curtime, me->GetDebugIdentifier() );
			}
		}
		else
		{
			// fire!

			// don't shoot friends! (unless we're incapacitated and they are beating on us)
			bool isFiringLineClear = true;

			if ( !me->IsIncapacitated() )
			{
				trace_t trace;
				CTraceFilterSimple filter( me, COLLISION_GROUP_NONE );

				float size = 2.0f;

				Vector mins( -size, -size, -size );
				Vector maxs( size, size, size );

				Vector forward;
				me->EyeVectors( &forward );

				UTIL_TraceHull( me->EyePosition(), me->EyePosition() + rangeToEnemy * forward, mins, maxs, MASK_SHOT, &filter, &trace );

				if ( trace.DidHitNonWorldEntity() )
				{
					if ( trace.m_pEnt->IsPlayer() &&
						trace.m_pEnt->IsAlive() &&
						IsASurvivorTeam( trace.m_pEnt->GetTeamNumber() ) )
					{
						// if friend is down, pummeled, tongued, hanging or jockeyed, OK to fire.
						CTerrorPlayer *survivor = (CTerrorPlayer *)trace.m_pEnt;
						isFiringLineClear = survivor->IsIncapacitatedOnGround() || survivor->IsJockeyVictim() || survivor->IsPummelVictim() || survivor->IsPounceVictim() || survivor->IsTongueVictim() || survivor->IsHangingFromLedge();
					}
				}

				float dangerSpread = 0.8f;

				// don't shoot armed car alarms
				const CUtlVector< CBaseEntity * > &forbiddenTargets = TheDirector->GetForbiddenTargets();
				for ( int i=0; i<forbiddenTargets.Count() && isFiringLineClear; ++i )
				{
					CBaseEntity *forbiddenTarget = forbiddenTargets[i];
					if ( !forbiddenTarget )
					{
						continue;
					}

					if ( me->IsRangeLessThan( forbiddenTarget, 1.1f * car_alarm_distance.GetFloat() ) )
					{
						Vector toCar = forbiddenTarget->WorldSpaceCenter() - me->EyePosition();
						toCar.NormalizeInPlace();

						if ( DotProduct( forward, toCar ) > dangerSpread )
						{
							TerrorNavArea *carArea = (TerrorNavArea *)TheTerrorNavMesh()->GetNearestNavArea( forbiddenTarget, GETNAVAREA_CHECK_GROUND | GETNAVAREA_CHECK_LOS );
							TerrorNavArea *myArea = me->GetLastKnownArea();

							if ( carArea && myArea && myArea->IsPotentiallyVisible( carArea ) )
							{
								// we would likely hit the car alarm!
								isFiringLineClear = false;
								if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
								{
									DevMsg( "%3.2f: %s: NOT FIRING because we might hit the car alarm\n", gpGlobals->curtime, me->GetDebugIdentifier() );
								}
							}
						}
					}
				}

				// we may be aiming at something else and a Boomer could be in our line of fire
				// unless we're already IT, then just blast him.
				if ( !me->IsIT() )
				{
					BoomerFilter boomerFilter;
					CTerrorPlayer *boomerThreat = ToTerrorPlayer( me->GetVisionInterface()->GetClosestRecognized( boomerFilter ) );

					// don't shoot Boomers that are too close to any Survivor
					if ( boomerThreat && me->GetVisionInterface()->IsLookingAt( boomerThreat, dangerSpread ) )
					{
						AnyoneTooCloseToBoomerCheck boomerCheck( boomerThreat );
						if ( ForEachSurvivor( boomerCheck ) == false )
						{
							// someone is too close to the Boomer - hold your fire!
							if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
							{
								DevMsg( "%3.2f: %s: NOT FIRING because we would pop the Boomer on a survivor\n", gpGlobals->curtime, me->GetDebugIdentifier() );
							}
							isFiringLineClear = false;
						}
					}
				}
			}

			if ( isFiringLineClear && me->GetVisionInterface()->IsLineOfSightClearToEntity( target ) )
			{
				// safe to fire
				// hold in the fire button
				me->PressFireButton( RandomFloat( 0.1f, 0.15f ) );
				if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
				{
					DevMsg( "%3.2f: %s: CONTINUOUS FIRE!\n", gpGlobals->curtime, me->GetDebugIdentifier() );
				}			

				return true;
			}			
		}
	}

	return false;
}


//----------------------------------------------------------------------------------------------
/**
* Fight our most dangerous threat
*/
SurvivorActionResult L4D1SurvivorMinigunAttack::Update( SurvivorBot *me, float interval )
{
	if ( !me->IsUsingMountedGun() )
		return Done();

	CBaseCombatCharacter *victim = SelectTarget( me );

	if ( victim && me->IsDebugging( NEXTBOT_BEHAVIOR | NEXTBOT_LOOK_AT ) )
	{
		NDebugOverlay::HorzArrow( me->WorldSpaceCenter(), victim->WorldSpaceCenter(), 2.0f, 255, 0, 0, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
	}

	// grab our weapon and aim at the bad guys
	AimWeapon( me );

	// is our threat a current danger to myself or my friends
	bool isThreatDangrous = false;

	if ( victim )
	{
		// is it dangerous to me?
		//isThreatDangrous = threat->WasEverVisible() && me->GetIntentionInterface()->IsDangerousTo( me, threat->GetActor() ) && threat->IsHiddenLessThan( 5.0f );
		isThreatDangrous = me->GetIntentionInterface()->IsDangerousTo( me, victim );

		// is it dangerous to my friends?
		/*
		if ( !isThreatDangrous )
		{
			for( int i=0; i<team.m_friendCount; ++i )
			{
				CTerrorPlayer *buddy = team.m_friend[i];

				if ( me->GetIntentionInterface()->IsDangerousTo( buddy, victim ) )
				{
					isThreatDangrous = true;
					break;
				}
			}
		}*/

		// todo - is it dangerous to the survivors
		
	}

	if ( !isThreatDangrous )
	{
		// wait a moment in case another threat shows up
		if ( victim && me->IsDebugging( NEXTBOT_BEHAVIOR ) )
		{
			DevMsg( "%3.2f: %s: NOT FIRING because threat is not dangerous\n", gpGlobals->curtime, me->GetDebugIdentifier() );
		}

		return Continue();
	}

	// shoot them
	FireWeapon( me );

	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult L4D1SurvivorMinigunAttack::OnSuspend( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult L4D1SurvivorMinigunAttack::OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result /*= NULL */ )
{
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult L4D1SurvivorMinigunAttack::OnShoved( SurvivorBot *me, CBaseEntity *pusher )
{
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult L4D1SurvivorMinigunAttack::OnThreatChanged( SurvivorBot *me, CBaseEntity *threat )
{
	// stay on target
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
QueryResultType	L4D1SurvivorMinigunAttack::ShouldHurry( const INextBot *me ) const
{
	return ANSWER_UNDEFINED;
}


//----------------------------------------------------------------------------------------------
/**
* Return true if we should wait for 'blocker' that is across our path somewhere up ahead.
*/
QueryResultType L4D1SurvivorMinigunAttack::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	return ANSWER_UNDEFINED;
}


//----------------------------------------------------------------------------------------------
/**
* True if we're blinded from Boomer vomit
*/
bool L4D1SurvivorMinigunAttack::IsBlindedByVomit( SurvivorBot *me ) const
{
	return me->IsIT() && me->GetTimeSinceVomitedOn() < SurvivorBotVomitBlindTime.GetFloat();
}
























