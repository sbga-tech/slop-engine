// FriendlyFireAwardTemplate.cpp
// An award given for shooting a friend.  Can also be reversed to punish the victim if we decide it was their fault.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "friendlyfireawardtemplate.h"

#include "team.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// How many shots count as a trigger
#define SHOT_THRESHOLD 1
// Or, how much damage counts as a trigger
#define DAMAGE_THRESHOLD 15
// And in how much time does either of these need to take place
#define TIME_THRESHOLD 10

const float FRIENDLY_FIRE_RATE=2;

//-----------------------------------------------------------------------------------------------------------
CFriendlyFireAwardTemplate::CFriendlyFireAwardTemplate( int userid ) : CAwardTemplate( userid )
{
}

//-----------------------------------------------------------------------------------------------------------
CFriendlyFireAwardTemplate::~CFriendlyFireAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CFriendlyFireAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "map_transition" );
	ListenForGameEvent( "player_first_spawn" );
}

//-----------------------------------------------------------------------------------------------------------
void CFriendlyFireAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	if( FStrEq(eventName, "player_hurt") )
	{
		int damageType = event->GetInt( "type" );
		if ( damageType == (DMG_BURN | DMG_BLAMELESS_FRIENDLY_FIRE) )
		{
			// DMG_BURN | DMG_BLAMELESS_FRIENDLY_FIRE is a special case - molotov burning too long to count as FF demerit.
			// Maybe it should be reckless?
			return;
		}

		if ( (damageType & (DMG_BULLET | DMG_BUCKSHOT)) != 0 && m_lastBulletGroup == CCSPlayer::GetBulletGroup() )
			return;	// only one FF/Reckless per bullet/shotgun blast

		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );
		if( victim && attacker && (victim != owner) && (attacker == owner) && (victim->GetTeamNumber() == attacker->GetTeamNumber()) )
		{
			CTeam *survivorTeam = GetGlobalTeam(TEAM_SURVIVOR);
			if ( !survivorTeam )
				return;

			// First we are going to check if it was their own fault for getting shot.  If our aim is still, and we have fired recently, and they aren't still, then dood.
			const float STILL_TIME = 1.0f;
			const float FIRE_TIME = 2.0f;
			const float RECKLESS_RATE = 2.0f;
			float victimStillTime = victim->GetStillTime( MOVEMENT_ONLY );
			float attackerStillTime = attacker->GetStillTime( MOVEMENT_AND_VISION );
			float attackerFireTime = attacker->GetTimeSinceLastFiredWeapon();

			// Being pushed or pulled means nobody is to blame.
			if( victim->GetOtherResponsibleForMovement() != NULL )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -FriendlyFire- Nobody to blame since we were pushed or pulled or thrown.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				return;
			}

			// Us moving when a friend shoots a boomer means it can't be reckless, but could be FF.
			bool validAttackType = true;
			if( FStrEq( event->GetString("weapon"), "boomer" ) || FStrEq( event->GetString("weapon"), "env_explosion" ) )
				validAttackType = false;

			float timeInView = attacker->GetTimeFriendInFOV( victim );
			const float InViewForgivenessTime = 1.0f;
			if ( validAttackType && attackerStillTime > STILL_TIME && timeInView < InViewForgivenessTime && timeInView >= 0.0f )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -FriendlyFire- Nobody to blame since we were still and not firing, and friend ran into view just as we shot.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				//Warning( "%s", UTIL_VarArgs("%s(%d) -FriendlyFire- Nobody to blame since we were still and not firing, and friend ran into view just as we shot.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				return;
			}

			if( validAttackType && victimStillTime < STILL_TIME && attackerStillTime > STILL_TIME  &&  attackerFireTime < FIRE_TIME )
			{
				if( m_recklessAssignedTimer.GetElapsedTime() >= RECKLESS_RATE )
				{
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Reckless- SUCCESS, reversed from %s(%d). VictimStillTime %.1f, AttackerStillTime %.1f, AttackerLastShot %.1f.\n", 
																victim->GetPlayerName(), victim->GetUserID(), owner->GetPlayerName(), owner->GetUserID(), 
																victimStillTime, attackerStillTime, attackerFireTime
																) 
												);

					IGameEvent *friendlyFireEvent = gameeventmanager->CreateEvent( "friendly_fire" );
					if ( friendlyFireEvent )
					{
						friendlyFireEvent->SetInt( "attacker", attacker->GetUserID() );
						friendlyFireEvent->SetInt( "victim", victim->GetUserID() );
						friendlyFireEvent->SetInt( "guilty", victim->GetUserID() );
						friendlyFireEvent->SetInt( "type", damageType );
						gameeventmanager->FireEvent( friendlyFireEvent );
					}

					victim->OnAwardEarned( AWARD_RECKLESS, owner );
					m_recklessAssignedTimer.Start();
					return;
				}

				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Reckless- Blame reversed from %s(%d).\n", victim->GetPlayerName(), victim->GetUserID(), owner->GetPlayerName(), owner->GetUserID() ) );
				return;
			}

			// Otherwise, get ready to record the incident in the Book of Grudges
			IncidentList *listToUse = NULL;
			for( int whichSurvivor = 0; whichSurvivor < survivorTeam->GetNumPlayers() && whichSurvivor < INCIDENT_LIST_COUNT; whichSurvivor++ )
			{
				if( victim == survivorTeam->GetPlayer(whichSurvivor) )
				{
					listToUse = &m_incidentLists[whichSurvivor];
					break;
				}
			}
			if( listToUse == NULL )
				return;

			// Shooting a friend when it is our fault needs to suppress the reckless timer, or else if we unload on someone and he tries to 
			// move away, he'll get reckless for moving.  (Sounds funny, but it happened.)
			m_recklessAssignedTimer.Start();

			// I think these function names rock on their own, but I like the look of a line of green text here.
			PruneOldIncidents( listToUse );
			AddIncidentToList( listToUse, event->GetInt( "dmg_health" ) );
			int totalShots, totalDamage;
			SumIncidentTotals( listToUse, &totalShots, &totalDamage );
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -FriendlyFire- Incidents:%d, Damage:%d.\n", owner->GetPlayerName(), owner->GetUserID(), totalShots, totalDamage ) );

			if ( ( totalShots >= SHOT_THRESHOLD || totalDamage >= DAMAGE_THRESHOLD ) && m_friendlyFireAssignedTimer.GetElapsedTime() >= FRIENDLY_FIRE_RATE )
			{
				// This award is given if in a span of nn seconds we hurt a friend for enough damage or enough individual times.
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -FriendlyFire- SUCCESS on shots.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_FRIENDLY_FIRE );

				IGameEvent *friendlyFireEvent = gameeventmanager->CreateEvent( "friendly_fire" );
				if ( friendlyFireEvent )
				{
					friendlyFireEvent->SetInt( "attacker", attacker->GetUserID() );
					friendlyFireEvent->SetInt( "victim", victim->GetUserID() );
					friendlyFireEvent->SetInt( "guilty", attacker->GetUserID() );
					friendlyFireEvent->SetInt( "type", damageType );
					gameeventmanager->FireEvent( friendlyFireEvent );
				}

				// Prevent this award from firing again until we're done with this bullet/shotgun blast
				m_lastBulletGroup = CCSPlayer::GetBulletGroup();

				listToUse->RemoveAll();// Success clears the totals out so the 3rd and the 4th shot don't both trigger.
				victim->OnFriendlyFire( attacker, event );
				m_friendlyFireAssignedTimer.Start();
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *attacker = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "attacker" ) );

		int damageType = event->GetInt( "type" );
		if ( (damageType & (DMG_BULLET | DMG_BUCKSHOT)) != 0 && m_lastBulletGroup == CCSPlayer::GetBulletGroup() )
			return;	// only one FF/Reckless per bullet/shotgun blast

		if( victim && attacker && (victim != owner) )
		{
			if( (attacker == owner) && (victim->GetTeamNumber() == attacker->GetTeamNumber())) 
			{
				// First we are going to check if it was their own fault for getting shot.  If our aim is still, and we have fired recently, and they aren't still, then dood.
				const float STILL_TIME = 1.0f;
				const float FIRE_TIME = 2.0f;
				const float RECKLESS_RATE = 2.0f;
				if( victim->GetStillTime( MOVEMENT_ONLY ) < STILL_TIME && attacker->GetStillTime( MOVEMENT_AND_VISION ) > STILL_TIME  &&  attacker->GetTimeSinceLastFiredWeapon() < FIRE_TIME )
				{
					if( m_recklessAssignedTimer.GetElapsedTime() >= RECKLESS_RATE )
					{
						AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Reckless- SUCCESS, reversed from %s(%d).\n", victim->GetPlayerName(), victim->GetUserID(), owner->GetPlayerName(), owner->GetUserID() ) );
						victim->OnAwardEarned( AWARD_RECKLESS, owner );
						m_recklessAssignedTimer.Start();
					}

					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Reckless- Blame reversed from %s(%d).\n", victim->GetPlayerName(), victim->GetUserID(), owner->GetPlayerName(), owner->GetUserID() ) );
					return;
				}

				if ( m_friendlyFireAssignedTimer.GetElapsedTime() >= FRIENDLY_FIRE_RATE )
				{
					// This award is also triggered if we directly incapacitate someone on our own team (the blow that incaps doesn't make a player_hurt)
					AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -FriendlyFire- SUCCESS on incap.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					OnConditionsMet( AWARD_FRIENDLY_FIRE );
					m_friendlyFireAssignedTimer.Start();
				}

				// Prevent this award from firing again until we're done with this bullet/shotgun blast
				m_lastBulletGroup = CCSPlayer::GetBulletGroup();
			}
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -FriendlyFire- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		Reset();
	}
	else if( FStrEq(eventName, "player_first_spawn") )
	{
		CBaseEntity *player = NULL;
		if( event->GetInt( "userid" ) )
			player = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );

		if( owner == player )
		{
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -FriendlyFire- Clearing memory.\n", owner->GetPlayerName(), owner->GetUserID() ) );
			Reset();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CFriendlyFireAwardTemplate::Reset( void )
{
	m_lastBulletGroup = CCSPlayer::GetBulletGroup() - 1;

	for( int listIndex = 0; listIndex < INCIDENT_LIST_COUNT; listIndex++ )
	{
		m_incidentLists[listIndex].RemoveAll();
	}

	m_recklessAssignedTimer.Invalidate();
	m_friendlyFireAssignedTimer.Invalidate();
}


//-----------------------------------------------------------------------------------------------------------
void CFriendlyFireAwardTemplate::AddIncidentToList( IncidentList *targetList, int damage )
{
	float now = gpGlobals->curtime;

	// If we already have an entry with this exact timestamp, then just modify the damage entry on it, it is probably a shotgun blast.
	// We want incidents of FF, which is one per trigger pull.
	FOR_EACH_LL( (*targetList), index )
	{
		if( ((*targetList).Element(index)).m_timestamp == now )
		{
			((*targetList).Element(index)).m_damageAmount += damage;
			return;
		}
	}

	// New entries get added to the end
	CFriendlyFireIncident newIncident;
	newIncident.m_damageAmount = damage;
	newIncident.m_timestamp = now;
	targetList->AddToTail( newIncident );
}

//-----------------------------------------------------------------------------------------------------------
void CFriendlyFireAwardTemplate::PruneOldIncidents( IncidentList *targetList )
{
	// Since new ones are added to the end, we keep erasing the front one until we have none or we reach one that is still good
	float tooOld = gpGlobals->curtime - TIME_THRESHOLD;
	while( targetList->Count() > 0 && targetList->Element( targetList->Head() ).m_timestamp < tooOld ) 
	{
		targetList->Remove( targetList->Head() );
	}
}

//-----------------------------------------------------------------------------------------------------------
void CFriendlyFireAwardTemplate::SumIncidentTotals( IncidentList *targetList, int *shots, int *damage )
{
	*shots = 0;
	*damage = 0;
	FOR_EACH_LL( (*targetList), index )
	{
		*shots += 1;
		*damage += ((*targetList).Element(index)).m_damageAmount;
	}
}



