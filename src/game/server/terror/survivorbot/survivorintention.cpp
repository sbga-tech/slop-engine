// SurvivorIntention.cpp
// Implementation of the common infected behavior
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "tier0/vprof.h"
#include "abilities/baseability.h"
#include "terrorgamerules.h"

#include "survivorbot.h"
#include "survivorintention.h"
#include "survivorbehavior/survivorbehavior.h"
#include "survivorbehavior/l4d1survivorbehavior.h"
#include "survivorlegs/survivorlegsstayclose.h"
#include "survivorlegs/l4d1survivorlegsbattlestations.h"

#include "zombiebot/infected/infected.h"

#include "director_scriptedevents.h"
#include "director_challenge.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar bot_mimic;

ConVar SurvivorBotHoldPosition( "sb_hold_position", "0", FCVAR_CHEAT, "Force SurvivorBots to stand still" );
ConVar SurvivorBotThreatCloseRange( "sb_threat_close_range", "150", FCVAR_CHEAT, "Very close range for threats" );
ConVar SurvivorBotThreatMediumRange( "sb_threat_medium_range", "300", FCVAR_CHEAT, "Too close for comfort, even when neutral" );
ConVar SurvivorBotThreatFarRange( "sb_threat_far_range", "600", FCVAR_CHEAT, "Close enough to be a threat if near several other threats" );
ConVar SurvivorBotThreatVeryFarRange( "sb_threat_very_far_range", "1500", FCVAR_CHEAT, "Too far to be a threat, even for boss infected" );

ConVar SurvivorBotFarHearingRange( "sb_far_hearing_range", "1500", FCVAR_CHEAT );
ConVar SurvivorBotNearHearingRange( "sb_near_hearing_range", "500", FCVAR_CHEAT );

ConVar sb_l4d1_survivor_behavior( "sb_l4d1_survivor_behavior", "1", FCVAR_CHEAT );

extern ConVar ZombieVomitRange;
extern ConVar ZombieExplodingOuterRadius;
extern ConVar TongueRange;

extern bool IsInCommentaryMode( void );


//------------------------------------------------------------------------------------------
SurvivorIntention::SurvivorIntention( INextBot *bot ) : IIntention( bot )
{
	m_survivorBot = NULL;
	m_behavior = NULL;

	m_legsBehavior[0] = NULL;
	m_legsBehaviorIndex = 0;
}


//------------------------------------------------------------------------------------------
SurvivorIntention::~SurvivorIntention()
{
	if ( m_behavior )
	{
		delete m_behavior;
	}	
	m_behavior = NULL;
	DestroyLegsStack();
}


//------------------------------------------------------------------------------------------
/**
 * Reset to initial state
 */
void SurvivorIntention::Reset( void )
{
	m_recognizedSet.RemoveAll();
	m_audibleSet.RemoveAll();

	m_survivorBot = static_cast< SurvivorBot * >( GetBot()->GetEntity() );

	if ( m_behavior )
	{
		delete m_behavior;
	}	
	m_behavior = NULL;

	// start the behaviors
	if ( m_survivorBot->GetTeamNumber() == TEAM_L4D1_SURVIVOR && sb_l4d1_survivor_behavior.GetBool() )
	{
		m_behavior = new Behavior< SurvivorBot >( new L4D1SurvivorBehavior );
		ResetLegsStack( new L4D1SurvivorLegsBattleStations );
	}
	else
	{
		m_behavior = new Behavior< SurvivorBot >( new SurvivorBehavior );
		ResetLegsStack( new SurvivorLegsStayClose );
	}

	BaseClass::Reset();
}


//------------------------------------------------------------------------------------------
class VisibleThreatCollector
{
public:
	bool operator() ( CBaseEntity *who, const Vector &pos, float when )
	{
		if ( who->MyCombatCharacterPointer() )
		{
			m_vector.AddToTail( who->MyCombatCharacterPointer() );
		}
		return true;
	}

	CUtlVector< CBaseCombatCharacter * > m_vector;
};


//------------------------------------------------------------------------------------------
RecognizedActor *SurvivorIntention::FindRecognized( CBaseCombatCharacter *who )
{
	for( int i=0; i<m_recognizedSet.Count(); ++i )
	{
		CBaseCombatCharacter *actor = m_recognizedSet[i].GetActor();

		if ( actor && actor->entindex() == who->entindex() )
		{
			return &m_recognizedSet[i];
		}
	}

	return NULL;
}


//------------------------------------------------------------------------------------------
/**
 * TODO: Move this to a more sane place.
 */
RecognizedActor::RecognizedActor( CBaseCombatCharacter *who )
{
	m_who = who;
	m_lastKnownPos = ( m_who->WorldSpaceCenter() + m_who->EyePosition() ) / 2.0f;
	m_lastKnownArea = who->GetLastKnownArea();
	m_isVisible = false;

	// assume hidden indefinitely until next update
	m_hiddenTimer.Invalidate();

	m_ageTimer.Start();
}


//------------------------------------------------------------------------------------------
/**
 * Update internal state referring to visible threat.
 * TODO: Move this to a more sane place.
 */
void RecognizedActor::UpdateVisible( void )
{
	if ( m_who.Get() == NULL )
	{
		return;
	}

	// update existing threat
	if ( m_who->GetGroundEntity() != NULL )
	{
		m_lastKnownPos = ( m_who->WorldSpaceCenter() + m_who->EyePosition() ) / 2.0f;

		// aim at crouched Hunters
		if ( m_who->IsPlayer() )
		{
			CTerrorPlayer *player = ToTerrorPlayer( m_who );
			if ( player->IsA( ZOMBIE_HUNTER ) && ( player->IsDucked() || player->IsPouncing() ) )
			{
				m_lastKnownPos = m_who->WorldSpaceCenter();
			}
		}

		m_lastKnownArea = m_who->GetLastKnownArea();
	}

	// not hidden - zero timer
	m_hiddenTimer.Start();

	m_isVisible = true;
}


//------------------------------------------------------------------------------------------
/**
 * Update internal state referring to audible threat.
 * TODO: Move this to a more sane place.
 */
void RecognizedActor::UpdateAudible( void )
{
	if ( m_who.Get() == NULL )
	{
		return;
	}

	// update existing threat
	if ( m_who->GetGroundEntity() != NULL )
	{
		m_lastKnownPos = ( m_who->WorldSpaceCenter() + m_who->EyePosition() ) / 2.0f;
		m_lastKnownArea = m_who->GetLastKnownArea();
	}
}


//------------------------------------------------------------------------------------------
/**
 * Force a new threat to this bot's attention
 */
void SurvivorIntention::AddThreat( CBaseCombatCharacter *threat )
{
	RecognizedActor newRecognize( threat );
	newRecognize.UpdateAudible();

	m_recognizedSet.AddToTail( newRecognize );
}

class CDominatedSurvivorsScan
{
public:
	bool operator() ( CTerrorPlayer *pSurvivor )
	{
		if( pSurvivor->IsAlive() && pSurvivor->IsDominatedBySpecialInfected() )
		{
			m_ListDominatedSurvivors.AddToTail( pSurvivor );
		}
		return true;
	}

public:
	CUtlVector<CTerrorPlayer *>m_ListDominatedSurvivors;
};

//------------------------------------------------------------------------------------------
/**
 * Maintain our sorted set of threats we are aware of
 */
void SurvivorIntention::UpdateThreats( void )
{
	const float visibleTimeout = 30.0f;
	const float audibleTimeout = 5.0f;

	// clear out dead/gone entities
	int i;
	for( i=0; i<m_recognizedSet.Count(); ++i )
	{
		RecognizedActor &recon = m_recognizedSet[i];
		bool isGone = false;

		// clear visible flag - it will be reset below if we're still visible
		recon.MarkAsNotVisible();

		if ( recon.GetActor() == NULL || !recon.GetActor()->IsAlive() || recon.GetActor()->IsGhost() )
		{
			isGone = true;
		}

		if ( recon.WasEverVisible() )
		{
			if ( recon.IsHiddenGreaterThan( visibleTimeout ) )
			{
				isGone = true;
			}
		}
		else
		{
			// audible recognizes are short lived
			if ( recon.GetAge() > audibleTimeout )
			{
				isGone = true;
			}
		}

		if ( isGone )
		{
			m_recognizedSet.Remove( i );
			--i;
			continue;
		}
	}


	// update position of visible threats
	VisibleThreatCollector collect;
	GetBot()->GetVisionInterface()->ForEachRecognized( collect );

	for( i=0; i<collect.m_vector.Count(); ++i )
	{
		if ( !collect.m_vector[i]->IsAlive() || !GetBot()->IsEnemy( collect.m_vector[i] ) )
		{
			// not a threat
			continue;
		}

		RecognizedActor *recognized = FindRecognized( collect.m_vector[i] );
		if ( recognized )
		{
			// update existing threat
			recognized->UpdateVisible();
		}
		else
		{
			// new threat
			RecognizedActor newRecognize( collect.m_vector[i] );
			newRecognize.UpdateVisible();

			m_recognizedSet.AddToTail( newRecognize );
		}
	}

	// add newly recognized audible threats
	for( int j=0; j<m_audibleSet.Count(); ++j )
	{
		if ( m_audibleSet[j].m_who != NULL && m_audibleSet[j].m_whenAware <= gpGlobals->curtime )
		{
			// reaction time has passed - move to recognized set
			RecognizedActor *recognized = FindRecognized( m_audibleSet[j].m_who );
			if ( recognized )
			{
				// update existing threat
				recognized->UpdateAudible();
			}
			else
			{
				// newly recognized
				RecognizedActor newRecognize( m_audibleSet[j].m_who );
				newRecognize.UpdateAudible();

				m_recognizedSet.AddToTail( newRecognize );
			}

			// we've recognized this audible threat
			m_audibleSet.Remove( j );
			--j;
		}
	}

	// Force knowledge of specials that are attacking friends.
	CDominatedSurvivorsScan dominatedScan;
	ForEachSurvivor( dominatedScan );

	for( i = 0 ; i < dominatedScan.m_ListDominatedSurvivors.Count() ; i++ )
	{
		CTerrorPlayer *pDominatingInfected = dominatedScan.m_ListDominatedSurvivors[ i ]->GetSpecialInfectedDominatingMe();
		AddThreat( pDominatingInfected );
	}

	// sort threats by danger
	// Insertion sort:  http://en.wikipedia.org/wiki/Insertion_sort
	for( i=1; i<m_recognizedSet.Count(); ++i )
	{
		RecognizedActor threat = m_recognizedSet[i];
		int j = i-1;

		while( j >= 0 )
		{
			CBaseCombatCharacter *worstThreat = SelectMoreDangerousThreat( GetBot(), GetBot()->GetEntity(), threat.GetActor(), m_recognizedSet[j].GetActor() );

			if ( worstThreat && worstThreat->entindex() == m_recognizedSet[j].GetActor()->entindex() )
			{
				break;
			}

			m_recognizedSet[ j+1 ] = m_recognizedSet[ j ];
			--j;
		}

		m_recognizedSet[ j+1 ] = threat;
	}

	if ( GetBot()->IsDebugging( NEXTBOT_LOOK_AT ) )
	{
		for( i=0; i<m_recognizedSet.Count(); ++i )
		{
			CBaseCombatCharacter *actor = m_recognizedSet[i].GetActor();
			if ( actor )
			{
				int r, g, b;
				switch( i )
				{
				case 0:
					r = 255, g = 0, b = 0;
					break;
				case 1:
					r = 255, g = 100, b = 0;
					break;
				case 2:
					r = 255, g = 255, b = 0;
					break;
				default:
					r = 0, g = 255, b = 0;
				}
				NDebugOverlay::Circle( actor->GetAbsOrigin(), QAngle( -90.0f, 0, 0 ), 10.0f, r, g, b, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );
				//NDebugOverlay::HorzArrow( m_recognizedSet[i].GetLastKnownPosition(), actor->GetAbsOrigin(), 2.0f, 0, 0, 255, 255, true, NDEBUG_PERSIST_TILL_NEXT_SERVER );

				if ( m_recognizedSet[i].IsVisible() )
				{
					NDebugOverlay::Text( actor->GetAbsOrigin(), CFmtStr( "%d", i ), false, NDEBUG_PERSIST_TILL_NEXT_SERVER );
				}
				else
				{
					NDebugOverlay::Text( actor->GetAbsOrigin(), CFmtStr( "(%d)", i ), false, NDEBUG_PERSIST_TILL_NEXT_SERVER );
				}
			}
		}
	}
}


//------------------------------------------------------------------------------------------
/**
 * When an entity emits a sound. "pos" is world coordinates of sound. "keys" are from sound's GameData
 */
void SurvivorIntention::OnSound( CBaseEntity *noisemaker, const Vector &pos, KeyValues *keys )
{
	// Only pay attention to sounds from actors for now
	// In VS mode, SurvivorBots are deaf so they don't ruin the PZ's fun
	CBaseCombatCharacter *actor = noisemaker->MyCombatCharacterPointer();
	if ( actor && !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		// I heard something
		if ( actor->GetTeamNumber() == TEAM_ZOMBIE && !actor->IsGhost() )
		{
			if ( GetBot()->IsRangeLessThan( noisemaker, SurvivorBotFarHearingRange.GetFloat() ) )
			{
				// chance of hearing sound increases as they get closer
				float chance;

				if ( GetBot()->IsRangeLessThan( noisemaker, SurvivorBotNearHearingRange.GetFloat() ) )
				{
					chance = 100.0f;
				}
				else
				{
					float range = GetBot()->GetRangeTo( actor );
					chance = 100.0f * ( 1.0f - ( range - SurvivorBotNearHearingRange.GetFloat() ) / ( SurvivorBotFarHearingRange.GetFloat() - SurvivorBotNearHearingRange.GetFloat() ) );
				}

				if ( RandomFloat( 0, 100 ) < chance && IsUnheard( actor ) )
				{
					// new threat - recognize it after our reaction time expires
					AudibleThreat audible;
					audible.m_who = actor;
					audible.m_whenAware = gpGlobals->curtime + RandomFloat( 0.3f, 1.0f );
					m_audibleSet.AddToTail( audible );
				}
			}
		}
	}

	return BaseClass::OnSound( noisemaker, pos, keys );
}


//------------------------------------------------------------------------------------------
/**
 * Being hurt makes me recognize the attacker
 */
void SurvivorIntention::OnInjured( const CTakeDamageInfo &info )
{
	CBaseEntity *attacker = info.GetAttacker();
	
	if ( attacker == NULL )
	{
		return;
	}

	CBaseCombatCharacter *actor = attacker->MyCombatCharacterPointer();

	if ( actor == NULL )
	{
		return;
	}

	if ( actor->GetTeamNumber() == TEAM_ZOMBIE )
	{
		RecognizedActor *recognized = FindRecognized( actor );
		if ( recognized )
		{
			// update existing threat
			recognized->UpdateVisible();
		}
		else
		{
			// newly recognized
			RecognizedActor newRecognize( actor );
			newRecognize.UpdateVisible();

			m_recognizedSet.AddToTail( newRecognize );
		}
	}

	BaseClass::OnInjured( info );
}


//------------------------------------------------------------------------------------------
/**
 * Are we in a hurry?
 */
QueryResultType SurvivorIntention::ShouldHurry( const INextBot *me ) const
{
	// if the rescue vehicle is here - RUUUN!
	if ( TheDirector->IsFinale() && TheDirector->IsFinaleVehicleReady() )
	{
		return ANSWER_YES;
	}

	// if the Tank is active - RUN!
	if ( TheDirector->IsTankInPlay() )
	{
		return ANSWER_YES;
	}

	// car alarms/etc cause chaos
	if ( TheDirector->GetScriptedEventManager()->IsPanicEventActive() )
	{
		return ANSWER_YES;
	}

	if ( TheDirector->GetChallengeMode()->ShouldHurry() )
	{
		return ANSWER_YES;
	}

	SurvivorBot *bot = static_cast< SurvivorBot * >( me->GetEntity() );
	const SurvivorTeamSituation &team = bot->GetTeamSituation();

	// if anyone is close to the next checkpoint - RUN in there
	if ( team.IsAnyTeammateNearCheckpoint() )
	{
		return ANSWER_YES;
	}

	if( bot->IsBeingHeroic() )
	{
		return ANSWER_YES;
	}

	return BaseClass::ShouldHurry( me );
}


//------------------------------------------------------------------------------------------
QueryResultType	SurvivorIntention::IsPositionAllowed( const INextBot *me, const Vector &pos ) const
{
	// anything goes when we're in the air/etc
	if ( me->GetLocomotionInterface()->IsScrambling() )
	{
		return ANSWER_YES;
	}

	// anything goes when we're being jockeyed
	CTerrorPlayer *pPlayer = ToTerrorPlayer( me->GetEntity() );
	if ( pPlayer && pPlayer->IsJockeyVictim() )
	{
		return ANSWER_YES;
	}


	// if we are at a DROP_DOWN segment of our path, allow us to drop
	const Path *path = me->GetIntentionInterface()->QueryCurrentPath( me );
	if ( path && path->IsValid() )
	{
		const Path::Segment *goal = path->GetCurrentGoal();
		if ( goal )
		{ 
			if ( goal->type == Path::DROP_DOWN || me->GetLocomotionInterface()->GetFeet().z - goal->pos.z >= me->GetLocomotionInterface()->GetMaxJumpHeight() )
			{
				// our goal requires us to drop down
				return ANSWER_YES;
			}
		}
	}

	// do not fall off someplace we can't get back up from!
	trace_t result;
	NextBotTraceFilterIgnoreActors filter( me->GetEntity(), COLLISION_GROUP_PLAYER_MOVEMENT );
	ILocomotion *mover = me->GetLocomotionInterface();
	IBody *body = me->GetBodyInterface();

	// slightly smaller to allow skirting the edge
	float halfWidth = 0.4f * body->GetHullWidth();

	mover->TraceHull( pos + Vector( 0, 0, mover->GetStepHeight() ),	// start up a bit to handle rough terrain
					  pos + Vector( 0, 0, -mover->GetMaxJumpHeight() ), 
					  Vector( -halfWidth, -halfWidth, 0 ), 
					  Vector( halfWidth, halfWidth, body->GetHullHeight() ), 
					  body->GetSolidMask(), 
					  &filter, 
					  &result );

	if ( result.DidHit() )
	{
		// there is ground safe beneath us
		return ANSWER_YES;
	}

	// ask the current behavior if it's ok to drop down
	// if the behavior doesn't say it's ok, it's not ok.
	return ( BaseClass::IsPositionAllowed( me, pos ) == ANSWER_YES ) ? ANSWER_YES : ANSWER_NO;
}


//------------------------------------------------------------------------------------------
/**
 * Return true if given common/Boss infected is in range for an immediate attack
 */
bool SurvivorIntention::IsImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *infected ) const
{
	if ( infected && infected->IsAlive() )
	{
		switch ( m_survivorBot->ClassifyZombie( infected ) )
		{
		case ZOMBIE_TANK:
			return IsTankImmediatelyDangerousTo( survivor, infected );

		case ZOMBIE_WITCH:
			return IsWitchImmediatelyDangerousTo( survivor, infected );

		case ZOMBIE_HUNTER:
			return IsHunterImmediatelyDangerousTo( survivor, infected );

		case ZOMBIE_CHARGER:
			return IsChargerImmediatelyDangerousTo( survivor, infected );

		case ZOMBIE_SPITTER:
			return IsSpitterImmediatelyDangerousTo( survivor, infected );

		case ZOMBIE_JOCKEY:
			return IsJockeyImmediatelyDangerousTo( survivor, infected );

		case ZOMBIE_SMOKER:
			return IsSmokerImmediatelyDangerousTo( survivor, infected );

		case ZOMBIE_BOOMER:
			return IsBoomerImmediatelyDangerousTo( survivor, infected );

		case ZOMBIE_NORMAL:
			return IsCommonImmediatelyDangerousTo( survivor, infected );
		}
	}

	return false;
}


//------------------------------------------------------------------------------------------
/**
 * Return true if given common/Boss infected is dangerous, but hasn't reached us yet
 */
bool SurvivorIntention::IsDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *infected ) const
{
	bool bIsSelf;
	m_survivorBot == survivor ? bIsSelf = true : bIsSelf = false;

	if ( infected && infected->IsAlive() )
	{
		switch ( m_survivorBot->ClassifyZombie( infected ) )
		{
		case ZOMBIE_TANK:
			return true;

		case ZOMBIE_HUNTER:
		case ZOMBIE_SMOKER:
		case ZOMBIE_BOOMER:
		case ZOMBIE_CHARGER:
		case ZOMBIE_SPITTER:
		case ZOMBIE_JOCKEY:
			if ( IsInCommentaryMode() && !TheDirector->IsFinale() )
			{
				if ( survivor->IsBot() )
				{
					return false; //don't save bots in commentary mode
				}
				else
				{
					//survivor is a human player
					if( !(survivor->IsIncapacitated() || survivor->IsIT() || survivor->IsTongueVictim() || survivor->IsPounceVictim()) )
					{
						return false; //don't shoot common boss infected in commentary mode unless they're already beating up a human player (shouldn't happen, but just in case)
					}
				}
			}

		case ZOMBIE_WITCH:
			if ( infected->GetDistanceToEntity( survivor ) < SurvivorBotThreatVeryFarRange.GetFloat() )
			{
				return true;
			}

			// they are way out - ignore them for now
			return false;

		case ZOMBIE_NORMAL:
			{
				INextBot *commonBot = infected->MyNextBotPointer();

				// If there is a beeping pipe bomb out there, assume the common will run to it.
				// If they still come after us, they will eventually become *immediately* dangerous anyhow.
				if ( TheDirector->IsActivePipeBombInPlay() )
				{
					return false;
				}

				float flDistanceToSurvivor = infected->GetDistanceToEntity( survivor );

				bool bRet = false;

				if ( !bIsSelf && ( TheDirector->IsTankInPlay() || m_survivorBot->IsBeingHeroic() ) )
				{
					// If there's a tank or we're being heroic, we're worried less about commons near this survivor
					// unless this surivvor is incapped or dominated.
					if ( flDistanceToSurvivor <= 48.0f && (survivor->IsIncapacitated() || survivor->IsDominatedBySpecialInfected()) )
					{
						return true;
					}
				}
				if( infected->MyInfectedPointer()->HasInfectedFlags( INFECTED_FLAG_CHEST_PROTECTED ) )
				{
					// Ignore riot control instead of constantly drilling them right in the armor.
					// But only if their back is turned! They will become immediately dangerous if
					// they get closer and can be dealt with through bashes.
					Infected *pInfected = infected->MyInfectedPointer();
					bool bIsStumbling = ( pInfected != NULL && pInfected->IsStumbling() );
					if( !bIsStumbling && infected->IsInFieldOfView( m_survivorBot ) && flDistanceToSurvivor > 48.0f )
					{
						// Ignore them unless they are stumbling, facing me, or really close
						return false;
					}
				}
				if ( !commonBot || !commonBot->GetBodyInterface()->IsArousal( IBody::NEUTRAL ) )
				{
					// alert or enraged
					bRet = true;
				}
				else
				{
					if ( flDistanceToSurvivor < SurvivorBotThreatMediumRange.GetFloat() )
					{
						// not alert or enraged but too close for comfort
						bRet = true;
					}
					else if ( flDistanceToSurvivor < SurvivorBotThreatFarRange.GetFloat() )
					{
						const int iManyThreats = 3;
						int iNearbyThreatsCount = 0;

						// Count nearby threats
						for ( int i = 0; i < m_recognizedSet.Count() && iNearbyThreatsCount < iManyThreats; ++i )
						{
							const RecognizedActor *pThreat = &(m_recognizedSet[ i ]);
							const CBaseCombatCharacter *pWho = pThreat->GetActor();
							if ( pThreat->GetActor() != infected )
							{
								if ( infected->GetDistanceToEntity( pWho ) < 250 )
								{
									++iNearbyThreatsCount;
								}
							}
						}

						if ( iNearbyThreatsCount >= iManyThreats )
						{
							// far, but hanging out with enough buddies to be dangerous
							bRet = true;
						}
					}
				}
				if ( bRet )
				{
					// behind cover
					if ( !survivor->IsLineOfSightClear( infected, CBaseCombatCharacter::IGNORE_ACTORS ) ) 
						return false;
				}
				return bRet;
			}
		}
	}

	return false;
}


//------------------------------------------------------------------------------------------
bool SurvivorIntention::IsTankImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *baseTank ) const
{
	CTerrorPlayer *tank = ToTerrorPlayer( baseTank );

	CBaseAbility *ability = tank->GetCustomAbility();
	if ( ability && ability->IsActive() )
	{
		// he's chucking a rock!
		if ( survivor->IsLineOfSightClear( tank, CBaseCombatCharacter::IGNORE_ACTORS ) )
		{
			return true;
		}
	}

	const float tooClose = 300.0f;
	if ( ( survivor->GetAbsOrigin() - tank->GetAbsOrigin() ).IsLengthLessThan( tooClose ) )
	{
		// too close - back off!
		return true;
	}

	if ( !tank->IsLookingTowards( survivor, 0.7f ) )
	{
		// he's not looking at me
		return false;
	}

	const float farAway = 750.0f;
	if ( ( survivor->GetAbsOrigin() - tank->GetAbsOrigin() ).IsLengthGreaterThan( farAway ) )
	{
		// far enough away to not be *immediately* dangerous
		return false;
	}

	TerrorNavArea *tankArea = tank->GetLastKnownArea();
	if ( tankArea && tankArea->IsPotentiallyVisibleToSurvivor( survivor->GetCharacter() ) )
	{
		return true;
	}

	return false;
}


//------------------------------------------------------------------------------------------
bool SurvivorIntention::IsWitchImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *witch ) const
{
	INextBot *witchBot = witch->MyNextBotPointer();

	if ( !witchBot )
	{
		return true;
	}

	if ( witchBot->GetBodyInterface()->IsArousal( IBody::NEUTRAL ) )
	{
		// calm Witch
		return false;
	}

	if ( witchBot->GetBodyInterface()->IsArousal( IBody::ALERT ) )
	{
		// Witch is getting mad - if she's looking at me, she's an immediate threat
		const float cos45 = 0.7071f;
		if ( witchBot->GetVisionInterface()->IsLookingAt( survivor, cos45 ) )
		{
			return true;
		}

		return false;
	}

	// very dangerous Witch
	return true;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if Boomer is in range and can vomit or explode on/near the given Survivor
 */
bool SurvivorIntention::IsBoomerImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *boomerActor ) const
{
	CTerrorPlayer *boomer = ToTerrorPlayer( boomerActor );

	if ( boomer == NULL )
	{
		return false;
	}

	CBaseAbility *ability = boomer->GetCustomAbility();

	if ( !boomer->IsAlive() || !ability )
	{
		return false;
	}

	float boomerRange = ( survivor->GetAbsOrigin() - boomer->GetAbsOrigin() ).Length();

	// determine current danger from the Boomer exploding
	float farExplosionRange = 1.2f * ZombieExplodingOuterRadius.GetFloat();

	if ( boomerRange < farExplosionRange )
	{
		if ( survivor->IsLineOfSightClear( boomer, CBaseCombatCharacter::IGNORE_ACTORS ) )
		{
			// he could explode on me
			return true;
		}
	}

	// determine danger from Boomer vomiting
	if ( ability->IsAbilityReadyToFire() || ability->IsActive() )
	{
		float farVomitRange = 2.0f * ZombieVomitRange.GetFloat();	// to account for loaded Boomer approaching

		if ( boomerRange < farVomitRange )
		{
			if ( survivor->IsLineOfSightClear( boomer, CBaseCombatCharacter::IGNORE_ACTORS ) )
			{
				// he could vomit on me
				return true;
			}
		}
	}

	// too far away and/or can't vomit
	return false;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if Smoker is in range and can grab given Survivor with his tongue
 */
bool SurvivorIntention::IsSmokerImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *smokerActor ) const
{
	if ( survivor->IsTongueVictim() )
	{
		// smoker's got me!
		return true;
	}

	CTerrorPlayer *smoker = ToTerrorPlayer( smokerActor );

	if ( smoker == NULL || !smoker->IsAlive() )
	{
		return false;
	}

	if( smoker->GetTongueVictim() != NULL )
	{
		if( smoker->GetTongueVictim()->entindex() == survivor->entindex() )
		{
			// He's captured this survivor with his tongue
			return true;
		}

		// He's captured some other survivor, so he's not immediately dangerous to this survivor.
		return false;
	}

	CBaseAbility *ability = smoker->GetCustomAbility();

	if ( !ability )
	{
		return false;
	}

	if ( ability->IsAbilityReadyToFire() || ability->IsActive() )
	{
		if ( ( survivor->GetAbsOrigin() - smoker->GetAbsOrigin() ).IsLengthLessThan( 1.25f * TongueRange.GetFloat() ) )
		{
			if ( survivor->IsLineOfSightClear( smoker, CBaseCombatCharacter::IGNORE_ACTORS ) )
			{
				return true;
			}
		}
	}

	if ( ( survivor->GetAbsOrigin() - smoker->GetAbsOrigin() ).IsLengthLessThan( SurvivorBotThreatMediumRange.GetFloat() ) )
	{
		// right next to us
		return survivor->IsLineOfSightClear( smoker, CBaseCombatCharacter::IGNORE_ACTORS );
	}

	return false;
}


//----------------------------------------------------------------------------------------------------------
/**
 * Return true if Hunter is pouncing at the given Survivor
 */
bool SurvivorIntention::IsHunterImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *hunterActor ) const
{
	CTerrorPlayer *hunter = ToTerrorPlayer( hunterActor );

	if ( !hunter || !hunter->IsAlive() )
	{
		return false;
	}

	if ( hunter->GetPounceVictim() != NULL )
	{
		if ( hunter->GetPounceVictim()->entindex() == survivor->entindex() )
		{
			// Hunter's got me!
			return true;
		}
		else
		{
			// the hunter has pounced on someone else - he is no longer a threat to me
			return false;
		}
	}

	if ( hunter->IsAttemptingToPounce() )
	{
		Vector to = survivor->GetAbsOrigin() - hunter->GetAbsOrigin();
		to.NormalizeInPlace();

		Vector pounceDirection = hunter->GetAbsVelocity();
		pounceDirection.NormalizeInPlace();

		if ( DotProduct( to, pounceDirection ) > 0.8f )
		{
			return true;
		}
	}

	if ( ( survivor->GetAbsOrigin() - hunter->GetAbsOrigin() ).IsLengthLessThan( SurvivorBotThreatMediumRange.GetFloat() ) )
	{
		// right next to us
		return survivor->IsLineOfSightClear( hunter, CBaseCombatCharacter::IGNORE_ACTORS );
	}

	return false;
}


//----------------------------------------------------------------------------------------------------------
// Yes if the charger is very near, or within charging range.
//----------------------------------------------------------------------------------------------------------
bool SurvivorIntention::IsChargerImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *chargerActor ) const
{
	CTerrorPlayer *charger = ToTerrorPlayer( chargerActor );

	if ( !charger || !charger->IsAlive() )
	{
		return false;
	}

	if( charger->GetPummelVictim() )
	{
		if( charger->GetPummelVictim()->entindex() == survivor->entindex() )
		{
			// Charger is pummeling this dude!
			return true;
		}

		// Charger is pummeling someone, but it's not this survivor, so it can't possibly threaten them.
		return false;
	}

	if ( ( survivor->GetAbsOrigin() - charger->GetAbsOrigin() ).IsLengthLessThan( SurvivorBotThreatMediumRange.GetFloat() ) )
	{
		// right next to us
		return survivor->IsLineOfSightClear( charger, CBaseCombatCharacter::IGNORE_ACTORS );
	}

	return false;
}


//----------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------
extern ConVar z_spit_range;
bool SurvivorIntention::IsSpitterImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *spitterActor ) const
{
	CTerrorPlayer *pSpitter = ToTerrorPlayer( spitterActor );

	if ( !pSpitter || !pSpitter->IsAlive() )
	{
		return false;
	}

	if ( ( survivor->GetAbsOrigin() - pSpitter->GetAbsOrigin() ).IsLengthLessThan( z_spit_range.GetFloat() ) )
	{
		return survivor->IsLineOfSightClear( pSpitter, CBaseCombatCharacter::IGNORE_ACTORS );
	}

	return false;
}

//----------------------------------------------------------------------------------------------------------
// Yes if the Jockey is within leap range
//----------------------------------------------------------------------------------------------------------

extern ConVar JockeyLeapRange;

bool SurvivorIntention::IsJockeyImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *jockeyActor ) const
{
	CTerrorPlayer *jockey = ToTerrorPlayer( jockeyActor );

	if ( !jockey || !jockey->IsAlive() )
	{
		return false;
	}

	if( jockey->GetJockeyVictim() )
	{
		if( jockey->GetJockeyVictim()->entindex() == survivor->entindex() )
		{
			// Jockey is riding this survivor, so he's definitely immediately dangerous.
			return true;
		}

		// He's riding someone, but not this survivor, so he's no threat to them.
		return false;
	}

	if ( ( survivor->GetAbsOrigin() - jockey->GetAbsOrigin() ).IsLengthLessThan( JockeyLeapRange.GetFloat() ) )
	{
		return survivor->IsLineOfSightClear( jockey, CBaseCombatCharacter::IGNORE_ACTORS );
	}

	return false;
}


//------------------------------------------------------------------------------------------
bool SurvivorIntention::IsCommonImmediatelyDangerousTo( const CTerrorPlayer *survivor, CBaseCombatCharacter *actor ) const
{
	const float veryCloseRange = 100.0f;
	const float criticalCloseRange = 36.0f;

	if( TheDirector->IsTankInPlay() || survivor->IsBeingHeroic() )
	{
		// When a tank is running around, we're only worried about the commons that are very, very close indeed.
		// This also applies for anyone being heroic, even if there is not a tank. (sjb:bots)
		if ( ( survivor->GetAbsOrigin() - actor->GetAbsOrigin() ).IsLengthGreaterThan( criticalCloseRange ) )
		{
			return false;
		}
	}

	if ( ( survivor->GetAbsOrigin() - actor->GetAbsOrigin() ).IsLengthGreaterThan( veryCloseRange ) )
	{
		// common infected is not in our face - not *immediately* dangerous
		return false;
	}

	Infected *infected = actor->MyInfectedPointer();
	if ( !infected )
	{
		return false;
	}

	// stumbling infected are not *immediately* dangerous if we have bigger fish to fry
/*
	if ( infected->IsStumbling() )
	{
		return false;
	}
*/

	if ( infected->GetBodyInterface()->IsArousal( IBody::INTENSE ) && infected->GetVisionInterface()->IsLookingAt( survivor, 0.5f ) )
	{
		// infected raging at us - immediate threat
		if ( survivor->IsLineOfSightClear( actor, CBaseCombatCharacter::IGNORE_ACTORS ) )
			return true;
	}

	return false;
}



//------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void SurvivorIntention::Update( void )
{
	VPROF_BUDGET( "SurvivorIntention::Update", "NextBotExpensive" );

	if ( bot_mimic.GetBool() )
	{
		return;
	}

	if ( m_behavior )
	{
		m_behavior->Update( m_survivorBot, GetUpdateInterval() );
	}

	if ( m_legsBehavior[ m_legsBehaviorIndex ] && !SurvivorBotHoldPosition.GetBool() )
	{
		m_legsBehavior[ m_legsBehaviorIndex ]->Update( m_survivorBot, GetUpdateInterval() );
	}

	// prioritize threats we are aware of
	UpdateThreats();
}

