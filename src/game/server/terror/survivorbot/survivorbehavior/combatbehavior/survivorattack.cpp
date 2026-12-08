// SurvivorAttack.cpp	
// Attack threats
// Author: Michael Booth, December 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorattack.h"
#include "terrorfunctorutils.h"
#include "abilities/baseability.h"
#include "weapons/terrorweapon.h"
#include "terrorgamerules.h"
#include "director_challenge.h"

#include "survivorbot/survivorbehavior/survivorcollectobject.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"

#include "zombiebot/infected/infected.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar SurvivorBotDontShoot( "sb_dont_shoot", "0", FCVAR_CHEAT, "Force SurvivorBots to not fire their weapons" );
ConVar SurvivorBotSidestepForHorde( "sb_sidestep_for_horde", "0", FCVAR_CHEAT, "Allow sidestepping left/right to acquire common infected targets" );

ConVar SurvivorBotVomitBlindTime( "sb_vomit_blind_time", "5", FCVAR_CHEAT, "How long Boomer vomit/explosion gore blinds us" );

ConVar sb_allow_shoot_through_survivors( "sb_allow_shoot_through_survivors", "1", FCVAR_CHEAT, "Allow survivorbots to shoot through fellow survivors" );

ConVar sb_melee_approach_victim( "sb_melee_approach_victim", "0" );

extern ConVar ZombieExplodingOuterRadius;
extern ConVar car_alarm_distance;

extern bool IsCarAlarmSetOff( CBaseEntity *carAlarmCar );
extern bool IsCarAlarmSpent( CBaseEntity *carAlarmCar );

extern ConVar z_witch_wander_hear_radius;

/**
 * NOTE:
 * This behavior is specifically firing our weapons and other offensive behavior, like ambushing Boomers.
 * As a result, this is basically a component behavior, and should be used as a child behavior of
 * another behavior that checks for situations where the offense needs to stop and something else should start.
 */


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
SurvivorActionResult SurvivorAttack::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	// If we don't init this value here, Valgrind will complain because we're
	// using the uninitialized value inside SelectTarget.
	m_targetFrame = 0; 
	m_bChasing = false;

	EquipBestWeapon( me );
	
	m_injuredCount = 0;
	m_injuredDecayTimer.Start( 0.9f );	// to set interval

	m_triggerToggle = false;

	m_target = NULL;
	m_targetFrame = 0;

	return Continue();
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


ConVar SurvivorBotCloseThreatRange( "sb_close_threat_range", "200", FCVAR_CHEAT );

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
CBaseCombatCharacter *SurvivorAttack::SelectTarget( SurvivorBot *me )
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

	CBaseCombatCharacter *pOldTarget = m_target;

	// if we have a near threat, use it, otherwise use the normal threat assessment
	if ( select.m_nearTarget )
	{
		m_target = select.m_nearTarget;
	}
	else
	{
		m_target = select.m_farTarget;
	}

	if ( m_bChasing && pOldTarget != m_target )
	{
		// clear out the old approach, new one will push later
		me->GetIntentionInterface()->PopLegsStack();
		m_bChasing = false;
	}

	m_targetFrame = gpGlobals->framecount;
	return m_target;
}




//----------------------------------------------------------------------------------------------
/**
 * Aiming simulation
 */
void SurvivorAttack::AimWeapon( SurvivorBot *me )
{
	CBaseCombatCharacter *target = SelectTarget( me );

	if ( target )
	{
		// for threats that aren't immediately dangerous to me, use a lower priority in case we're also trying to
		// do something else like open a door or pick up an item
		IBody::LookAtPriorityType priority = me->GetIntentionInterface()->IsImmediatelyDangerousTo( me, target ) ? IBody::IMPORTANT : IBody::INTERESTING;

		me->GetBodyInterface()->AimHeadTowards( target, priority, 3.0f, NULL, "Aiming at selected target" );

		return;
	}
}


//----------------------------------------------------------------------------------------------
/**
 * Determine if we should actually fire at our threat.
 * Return true if we are firing.
 */
bool SurvivorAttack::FireWeapon( SurvivorBot *me )
{
	VPROF_BUDGET("SurvivorAttack::FireWeapon", "SurvivorAttack::FireWeapon");
	const SurvivorTeamSituation &team = me->GetTeamSituation();

	if ( SurvivorBotDontShoot.GetBool() )
	{
		return false;
	}

	// This is a major reason bots stop helping someone up. (bots:sjb)
	if( me->IsRevivingSomeone() )
	{
		return false;
	}

	// in VS mode, don't shoot if the Smoker has tongued us, let the PZ have his fun
	if ( CTerrorGameRules::HasPlayerControlledZombies() && me->IsTongueVictim() )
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
			// the witch not attacking yet
			if ( !team.IsSurvivingTeamAllBots() || me->GetBodyInterface()->GetHeadSteadyDuration() < 10.0f || TheDirector->GetWitchCount() > 1 )
			{
				// the witch isn't attacking - don't shoot at her (unless we're an all-bot team who have been sighting her for awhile)
				if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
				{
					DevMsg( "%3.2f: %s: NOT FIRING because target Witch is calm\n", gpGlobals->curtime, me->GetDebugIdentifier() );
				}
				return false;
			}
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
	if ( threatClass == ZOMBIE_NORMAL && TheDirector->GetChallengeMode()->HeadshotOnly() )
	{
		toThreat = target->EyePosition() - eyePos;
	}

	float rangeToEnemy = toThreat.NormalizeInPlace();

	const float closeRange = 500.0f;
	const float farRange = 3000.0f;

	const float minSightTime = 0.3f;
	const float maxSightTime = 1.0f;
	float sightTime;

	if( rangeToEnemy > 80.0f && ( me->IsWieldingWeaponOfType( WEAPONTYPE_MELEE ) || me->IsWieldingWeaponOfType( WEAPONTYPE_CHAINSAW ) ) )
	{
		return false;
	}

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
				if ( me->IsWieldingWeaponOfType( WEAPONTYPE_SHOTGUN ) )
				{
					size = 4.0f;
				}
				else if ( me->IsWieldingWeaponOfType( WEAPONTYPE_SNIPER_RIFLE ) )
				{
					size = 1.0f;

					// hunting rifle *penetrates*
					const float minHuntingRifleRange = 2000.0f;
					if ( rangeToEnemy < minHuntingRifleRange )
					{
						rangeToEnemy = minHuntingRifleRange;
					}
				}

				Vector mins( -size, -size, -size );
				Vector maxs( size, size, size );

				Vector forward;
				me->EyeVectors( &forward );

				UTIL_TraceHull( me->EyePosition(), me->EyePosition() + rangeToEnemy * forward, mins, maxs, MASK_SHOT, &filter, &trace );

				//MB - adding this convar check so firing through a survivor is always an ok thing to do. Solves deadlocks when we are unable to sidestep to fire on a threat behind another survivor
				if ( !sb_allow_shoot_through_survivors.GetBool() )
				{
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
				}

				float dangerSpread = ( me->IsWieldingWeaponOfType( WEAPONTYPE_SHOTGUN ) ) ? 0.5f : 0.8f;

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
								DevMsg( "%3.2f: %s: NOT FIRING because we would pop the Boomer on a teammate\n", gpGlobals->curtime, me->GetDebugIdentifier() );
							}
							isFiringLineClear = false;
						}
					}
				}
			}

			if ( isFiringLineClear && me->GetVisionInterface()->IsLineOfSightClearToEntity( target ) )
			{
				// safe to fire
				// if we're using an automatic weapon, hold in the fire button
				if ( me->IsWieldingWeaponOfType( WEAPONTYPE_SUBMACHINEGUN ) ||
					 me->IsWieldingWeaponOfType( WEAPONTYPE_RIFLE ) ||
					 me->IsWieldingWeaponOfType( WEAPONTYPE_CHAINSAW ) )
				{
					me->PressFireButton( RandomFloat( 0.1f, 0.15f ) );
					if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
					{
						DevMsg( "%3.2f: %s: CONTINUOUS FIRE!\n", gpGlobals->curtime, me->GetDebugIdentifier() );
					}
				}
				else
				{
					// pump the trigger for non-automatic weapons
					if ( m_triggerToggle )
					{
						me->ReleaseFireButton();
						if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
						{
							DevMsg( "%3.2f: %s: Releasing trigger\n", gpGlobals->curtime, me->GetDebugIdentifier() );
						}
					}
					else
					{
						me->PressFireButton();
						if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
						{
							DevMsg( "%3.2f: %s: FIRE!\n", gpGlobals->curtime, me->GetDebugIdentifier() );
						}
					}
					m_triggerToggle = !m_triggerToggle;
				}

				return true;
			}

			// do NOT sidestep to acquire a common zombie to avoid strafing into friends lines of fire.
			// All bets are off if a team member is down right now. Sidestepping is important to clear 
			// mobs of infected that tend to clump around the group as the group gathers around the victim
			// trying to lend a hand. Let the group fan out and cut down the horde
			if ( threatClass != ZOMBIE_NORMAL || SurvivorBotSidestepForHorde.GetBool() || team.m_downHuman != NULL || team.m_down != NULL )
			{
				// sidestep to make firing line clear
				if ( m_sideStepTimer.IsElapsed() )
				{
					m_sideStepLeft = ( RandomInt( 0, 100 ) < 50 );
					m_sideStepTimer.Start( RandomFloat( 2.0f, 3.0f ) );
				}

				ILocomotion *mover = me->GetLocomotionInterface();
				const Vector &pos = mover->GetFeet();
				const Vector &forward = mover->GetMotionVector();
				Vector side( -forward.y, forward.x, forward.z );
				const float stepSize = 25.0f;

				if ( m_sideStepLeft )
				{
					// don't sidestep over cliffs
					if ( !me->GetLocomotionInterface()->HasPotentialGap( pos, pos + stepSize * side ) )
					{
						me->PressLeftButton();
					}
				}
				else
				{
					// don't sidestep over cliffs
					if ( !me->GetLocomotionInterface()->HasPotentialGap( pos, pos - stepSize * side ) )
					{
						me->PressRightButton();
					}
				}
			}
		}
	}

	return false;
}


//----------------------------------------------------------------------------------------------
/**
 * Fight our most dangerous threat
 */
SurvivorActionResult SurvivorAttack::Update( SurvivorBot *me, float interval )
{
	if ( me->GetLocomotionInterface()->IsUsingLadder() )
	{
		if ( me->GetTimeSinceAttackedByEnemy() < 1.0f )
		{
			// get the hell off this ladder
			me->PressJumpButton();
		}

		// can't use our weapons while we on a ladder
		return Continue();
	}

	// if we're blind and IT, flail around madly!
	if ( IsBlindedByVomit( me ) )
	{
		if ( m_meleeTimer.IsElapsed() )
		{
			m_meleeTimer.Start( RandomFloat( 0.5f, 1.0f ) );
			me->PressMeleeButton();
			me->LookAtRandomSpot();
		}

		return Continue();
	}

	if ( sb_melee_approach_victim.GetBool() )
	{
		if( ( me->IsWieldingWeaponOfType( WEAPONTYPE_MELEE ) || me->IsWieldingWeaponOfType( WEAPONTYPE_CHAINSAW ) ) && m_target.Get() != NULL )
		{
			if ( !m_bChasing )
			{
				me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsApproach( m_target ) );
				m_bChasing = true;
			}
		}
		else
		{
			// not melee anymore, clear legs if we were chasing
			if ( m_bChasing )
			{
				me->GetIntentionInterface()->PopLegsStack();
				m_bChasing = false;
			}
		}
	}

	SurvivorVision *vision = me->GetVisionInterface();
	const SurvivorTeamSituation &team = me->GetTeamSituation();

	CBaseCombatCharacter *victim = SelectTarget( me );

	if ( victim && me->IsDebugging( NEXTBOT_BEHAVIOR | NEXTBOT_LOOK_AT ) )
	{
		NDebugOverlay::HorzArrow( me->WorldSpaceCenter(), victim->WorldSpaceCenter(), 2.0f, 255, 0, 0, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
	}

	// grab our weapon and aim at the bad guys
	EquipBestWeapon( me );
	AimWeapon( me );

	// if we're not in a hurry, crouch if there are no teammates in our view - they must then be behind us
	/*
	if ( false && me->GetIntentionInterface()->ShouldHurry( me ) != ANSWER_YES )
	{
		const float nearRange = 300.0f;
		const int mobSize = 3;
		if ( !vision->GetClosestRecognized( TEAM_SURVIVOR ) && 
			 vision->GetRecognizedCount( TEAM_ZOMBIE ) >= mobSize &&
			 team.m_closestVisibleRange < nearRange )
		{
			// crouch for awhile to avoid popping up and down rapidly
			me->PressCrouchButton( RandomFloat( 3.0f, 5.0f ) );
		}
	}*/
	

	// decay our injury counter - we use this to track when we're being badly beaten upon
	if ( m_injuredDecayTimer.IsElapsed() )
	{
		if ( m_injuredCount )
		{
			--m_injuredCount;
		}

		m_injuredDecayTimer.Reset();
	}
	
	// is our threat a current danger to myself or my friends
	bool isThreatDangrous = false;

	if ( victim )
	{
		// is it dangerous to me?
		//isThreatDangrous = threat->WasEverVisible() && me->GetIntentionInterface()->IsDangerousTo( me, threat->GetActor() ) && threat->IsHiddenLessThan( 5.0f );
		isThreatDangrous = me->GetIntentionInterface()->IsDangerousTo( me, victim );

		// is it dangerous to my friends?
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
		}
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

	// threat is imminent - we're not safe

	// classify threat
	ZombieClassType threatClass = me->ClassifyZombie( victim );

	// chase down and shove Boomers that are close enough to explode on us
	if ( threatClass == ZOMBIE_BOOMER )
	{
		CTerrorPlayer *boomerThreat = ToTerrorPlayer( victim );

		// don't shove the boomer if he'll explode!
		if ( boomerThreat && !boomerThreat->IsNextShoveLethal() && !boomerThreat->IsStunned() && me->IsDistanceBetweenLessThan( boomerThreat, 0.8f * ZombieExplodingOuterRadius.GetFloat() ) && !me->IsWieldingWeaponOfType( WEAPONTYPE_MELEE ) && !me->IsWieldingWeaponOfType( WEAPONTYPE_CHAINSAW ) )
		{
			// close enough to a boomer to try an ambush
			return SuspendFor( new SurvivorAmbushBoomer( boomerThreat ), "Ambushing a nearby Boomer" );
		}
	}

	// check if we should shove them away
	bool tryShove = vision->IsInFieldOfView( victim ) && threatClass != ZOMBIE_TANK && threatClass != ZOMBIE_WITCH && !me->IsIncapacitated() && !me->IsRevivingSomeone();

	// don't shove Boomers that are have been shoved too much already
	if ( threatClass == ZOMBIE_BOOMER && ToTerrorPlayer( victim )->IsNextShoveLethal() )
	{
		tryShove = false;
	}

	// don't *always* shove pouncing Hunters out of the air - it looks superhuman
	const float parryChance = 25.0f;
	if ( threatClass == ZOMBIE_HUNTER && ToTerrorPlayer( victim )->IsPouncing() && RandomFloat( 0, 100 ) > parryChance )
	{
		tryShove = false;
	}

	// Only shove away jockeys some of the time
	if ( threatClass == ZOMBIE_JOCKEY && RandomFloat( 0, 100 ) > parryChance )
	{
		tryShove = false;
	}

	// don't shove already stumbling zombies
	if ( threatClass == ZOMBIE_NORMAL && !m_meleeTimer.IsElapsed() && !me->IsReloading() ) // && victim->MyInfectedPointer()->IsStumbling() )
	{
		tryShove = false;
	}

	// Can't shove chargers so don't try.
	if ( threatClass == ZOMBIE_CHARGER )
	{
		tryShove = false;
	}

	if ( tryShove )
	{
		const float shoveRange = 50.0f; // 75.0f;
		if ( me->IsDistanceBetweenLessThan( victim, shoveRange ) )
		{
			// shove 'em off (or knock them out)
			if( threatClass != ZOMBIE_BOOMER && ( me->IsWieldingWeaponOfType( WEAPONTYPE_MELEE ) || me->IsWieldingWeaponOfType( WEAPONTYPE_CHAINSAW ) ) )
			{
				me->PressFireButton();
			}
			else
			{
				me->PressMeleeButton();
			}

			me->GetBodyInterface()->AimHeadTowards( victim, IBody::CRITICAL, 0.5f, NULL, "Looking at melee shove target" );
			m_meleeTimer.Start( RandomFloat( 1.0f, 2.0f ) );

			if ( IsBeingBeatenOn() && team.m_friendCount && me->GetVisionInterface()->GetRecognizedCount( TEAM_ZOMBIE ) > 3 )
			{
				me->Say( "SurvivorBotHelpOverwhelmed", SurvivorBot::SAY_IMPORTANT, RandomFloat( 0.0f, 1.0f ) );
			}
		}
	}

	// shoot them
	FireWeapon( me );
	
	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorAttack::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	if ( m_bChasing )
	{
		me->GetIntentionInterface()->PopLegsStack();
		m_bChasing = false;
	}
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorAttack::OnSuspend( SurvivorBot *me, SurvivorAction *interruptingAction )
{
	if ( m_bChasing )
	{
		me->GetIntentionInterface()->PopLegsStack();
		m_bChasing = false;
	}
	return Continue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorAttack::OnInjured( SurvivorBot *me, const CTakeDamageInfo &info )
{
	if ( info.GetAttacker() && info.GetAttacker()->GetTeamNumber() == TEAM_ZOMBIE )
	{
		// track hits from infected
		++m_injuredCount;

		// delay before decay
		m_injuredDecayTimer.Reset();
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorAttack::OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result /*= NULL */ )
{
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorAttack::OnShoved( SurvivorBot *me, CBaseEntity *pusher )
{
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
void SurvivorAttack::EquipBestWeapon( SurvivorBot *me ) const
{
	// Verify we have a me!
	if ( !me )
		return;

	// Verify you have an active weapon - if not you don't need to switch it out!
	if ( !me->GetActiveWeapon() )
		return;

	const float minWeaponChangeInterval = 5.0f;
	if ( me->GetTimeSinceSwitchedWeapons() < minWeaponChangeInterval )
	{
		// just switched weapons - don't switch again
		return;
	}

	// To do 
	CTerrorWeapon *pPrimaryWeapon = (CTerrorWeapon *)me->Weapon_GetSlot( WEAPON_SLOT_PRIMARY );
	CTerrorWeapon *pSecondaryWeapon = (CTerrorWeapon *)me->Weapon_GetSlot( WEAPON_SLOT_SECONDARY );
	CTerrorWeapon *pPistol = NULL;
	CTerrorWeapon *pMeleeWeapon = NULL;

	bool bIsMeleeAppropriate = !TheDirector->IsFinale();

	if ( pSecondaryWeapon )
	{
		if( pSecondaryWeapon->GetWeaponType() == WEAPONTYPE_PISTOL )
		{
			pPistol = pSecondaryWeapon;
		}
		else if( pSecondaryWeapon->GetWeaponType() == WEAPONTYPE_MELEE || pSecondaryWeapon->GetWeaponType() == WEAPONTYPE_CHAINSAW )
		{
			pMeleeWeapon = pSecondaryWeapon;
		}
	}

	// greatly simplified - since shove doesn't cancel reload, just use rifle until we're out of ammo
	if ( pPrimaryWeapon && pPrimaryWeapon->HasAmmo() )
	{
		CBaseCombatCharacter *target = const_cast< SurvivorAttack * >( this )->SelectTarget( me );
	
		if ( target )
		{
			float flRangeToTarget = me->GetRangeTo( target );
			const float switchToMeleeRange = 180.0f;

			// Shotgun logic
			if ( pPrimaryWeapon->GetWeaponType() == WEAPONTYPE_SHOTGUN )
			{
				const float switchToPistolRange = 750.0f;
				const float switchAwayFromPistolRange = 500.0f;

				if ( target->IsA( ZOMBIE_TANK ) || target->IsA( ZOMBIE_WITCH ) )
				{
					// don't use pistols or melee against these bosses
					me->Weapon_Switch( pPrimaryWeapon );
					return;
				}

				if ( flRangeToTarget > switchToPistolRange && pPistol )
				{
					// too far for the shotgun, use pistol(s)
					me->Weapon_Switch( pPistol );	
				}
				else if( flRangeToTarget < switchToMeleeRange && pMeleeWeapon && bIsMeleeAppropriate)
				{
					me->Weapon_Switch( pMeleeWeapon );
				}
				else if ( flRangeToTarget < switchAwayFromPistolRange )
				{
					// too close for pistol(s), use shotgun
					me->Weapon_Switch( pPrimaryWeapon );	
				}

				return;
			}

			// Hunting Rifle logic
			if ( pPrimaryWeapon->GetWeaponType() == WEAPONTYPE_SNIPER_RIFLE )
			{
				if ( target->IsA( ZOMBIE_TANK ) || target->IsA( ZOMBIE_WITCH ) )
				{
					// don't use pistols against these bosses
					me->Weapon_Switch( pPrimaryWeapon );
					return;
				}

				const float switchToPistolRange = 300.0f;
				const float switchAwayFromPistolRange = 500.0f;
				if ( flRangeToTarget < switchToPistolRange && pPistol )
				{
					// too close for Hunting Rifle, use pistol(s)
					me->Weapon_Switch( pSecondaryWeapon );	
				}
				else if( flRangeToTarget < switchToMeleeRange && pMeleeWeapon && bIsMeleeAppropriate )
				{
					me->Weapon_Switch( pMeleeWeapon );
				}
				else if ( flRangeToTarget > switchAwayFromPistolRange )
				{
					// too far for pistol(s), use Hunting Rifle
					me->Weapon_Switch( pPrimaryWeapon );
				}

				return;
			}
		}

		if ( me->GetActiveWeapon() != pPrimaryWeapon && !me->GetActiveWeapon()->IsReloading() )
		{
			me->Weapon_Switch( pPrimaryWeapon );
		}

		return;
	}

	// no ammo for rifle - must use our secondary weapon.
	me->Weapon_Switch( pSecondaryWeapon );	
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorAttack::OnThreatChanged( SurvivorBot *me, CBaseEntity *threat )
{
	// stay on target
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
QueryResultType	SurvivorAttack::ShouldHurry( const INextBot *me ) const
{
	const RecognizedActor *threat = ((SurvivorBot*)me->GetEntity())->GetIntentionInterface()->GetThreat();

	if ( threat == NULL || threat->GetActor() == NULL || !threat->GetActor()->IsAlive() || !threat->WasEverVisible() )
	{
		return ANSWER_UNDEFINED;
	}

	if ( threat->GetActor()->IsA( ZOMBIE_BOOMER ) || threat->GetActor()->IsA( ZOMBIE_TANK ) )
	{
		return ANSWER_YES;
	}

	if ( threat->GetActor()->IsA( ZOMBIE_WITCH ) )
	{
		if ( threat->GetActor()->MyInfectedPointer() && threat->GetActor()->MyInfectedPointer()->GetBodyInterface()->IsArousal( IBody::INTENSE ) )
		{
			return ANSWER_YES;
		}
	}


	return ANSWER_UNDEFINED;
}


//----------------------------------------------------------------------------------------------
/**
 * Return true if we should wait for 'blocker' that is across our path somewhere up ahead.
 */
QueryResultType SurvivorAttack::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	const RecognizedActor *threat = ((SurvivorBot*)me->GetEntity())->GetIntentionInterface()->GetThreat();

	if ( threat == NULL || threat->GetActor() == NULL || !threat->GetActor()->IsAlive() || !threat->WasEverVisible() )
	{
		return ANSWER_UNDEFINED;
	}

	if ( threat->GetActor()->IsA( ZOMBIE_BOOMER ) || threat->GetActor()->IsA( ZOMBIE_TANK ) || threat->GetActor()->IsA( ZOMBIE_WITCH ) )
	{
		return ANSWER_NO;
	}

	return ANSWER_UNDEFINED;
}


//----------------------------------------------------------------------------------------------
/**
 * True if we're blinded from Boomer vomit
 */
bool SurvivorAttack::IsBlindedByVomit( SurvivorBot *me ) const
{
	return me->IsIT() && me->GetTimeSinceVomitedOn() < SurvivorBotVomitBlindTime.GetFloat();
}
























