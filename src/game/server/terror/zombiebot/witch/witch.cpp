// Witch.cpp
// The Witch NextBot
// Author: Michael Booth, August 2006
// Copyright (c) 2005 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "namedpoints.h"

#include "activitylist.h"
#include "doors.h"
#include "basepropdoor.h"
#include "abilities/tongue.h"
#include "director.h"
#include "terrorshared.h"
#include "terrorplayer.h"
#include "functorutils.h"
#include "witch.h"
#include "zombiebot/witch/behavior/witchdying.h"
#include "particle_parse.h"
#include "ai_criteria.h"
#include "terrorfunctorutils.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#pragma warning( disable : 4355 )			// warning 'this' used in base member initializer list - we're using it safely

ConVar WitchDiscardRange( "z_witch_discard_range", "2000", FCVAR_CHEAT );

ConVar ZombieWitchSpeed( "z_witch_speed", "300", FCVAR_REPLICATED | FCVAR_CHEAT );
ConVar ZombieWitchSpeedInjured( "z_witch_speed_inured", "200", FCVAR_REPLICATED | FCVAR_CHEAT );

ConVar ZombieWitchAngerRate( "z_witch_anger_rate", "0.2", FCVAR_CHEAT );
ConVar ZombieWitchRelaxRate( "z_witch_relax_rate", "0.05", FCVAR_CHEAT );
ConVar ZombieWitchThreatNormalRange( "z_witch_threat_normal_range", "300", FCVAR_CHEAT );
ConVar ZombieWitchThreatHostileRange( "z_witch_threat_hostile_range", "600", FCVAR_CHEAT );
ConVar ZombieWitchHostileAtMeAnger( "z_witch_hostile_at_me_anger", "2", FCVAR_CHEAT );
ConVar ZombieWitchTongueRange( "z_witch_tongue_range", "100", 0, "If a tongue passes this close to a witch's head, she will snap it" );
ConVar ZombieWitchAttackRange( "z_witch_attack_range", "60", FCVAR_CHEAT );

ConVar ZombieWitchFlashlightRange( "z_witch_flashlight_range", "400", FCVAR_CHEAT );

ConVar ZombieWitchAlwaysKills( "z_witch_always_kills", "0", FCVAR_NONE );

extern ConVar ZombieWitchThreatHostileRange;
extern ConVar ZombieWitchPersonalSpace;


static Activity ACT_TERROR_WITCH_COVER_EYES_BEGIN = ACT_INVALID;
static Activity ACT_TERROR_WITCH_COVER_EYES_LOOP = ACT_INVALID;
static Activity ACT_TERROR_WITCH_COVER_EYES_END = ACT_INVALID;
static Activity ACT_TERROR_WITCH_COVER_EARS_BEGIN = ACT_INVALID;
static Activity ACT_TERROR_WITCH_COVER_EARS_LOOP = ACT_INVALID;
static Activity ACT_TERROR_WITCH_COVER_EARS_END = ACT_INVALID;


//-----------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( witch, Witch );
PRECACHE_REGISTER( witch );

IMPLEMENT_SERVERCLASS_ST( Witch, DT_Witch )

#ifdef INFECTED_CLIENT_SIDE_ANIMATION
	SendPropFloat( SENDINFO( m_rage ), 8, SPROP_CHANGES_OFTEN, 0.0f, 1.0f ),
	SendPropFloat( SENDINFO( m_wanderrage ), 8, SPROP_CHANGES_OFTEN, 0.0f, 1.0f ),
#endif // INFECTED_CLIENT_SIDE_ANIMATION

END_SEND_TABLE()


//=========================================================
//=========================================================
CUtlVector<Witch *>TheWitches;


//----------------------------------------------------------------------------------------------------------
Witch::Witch( void )
{
	m_ragePoseParameter = -1;

	m_rage = 0.0f;
	m_fFirstDamageTime = -1.0f;

	m_flRageRampStartTime = -1.f;
	m_flRageRampDuration = 0.f;
	m_hPendingHarasser = NULL;

	TheWitches.AddToTail( this );
}


//----------------------------------------------------------------------------------------------------------
Witch::~Witch()
{
	if ( TheDirector )
	{
		TheDirector->OnWitchRemoved( this );
	}

	TheWitches.FindAndRemove( this );
}


//----------------------------------------------------------------------------------------------------------
void Witch::Spawn( void )
{
	// Set the model first so we have a valid gender in Infected::Spawn()
	if ( HasInfectedFlags( INFECTED_FLAG_WITCH_BRIDE ) )
	{
		SetModel( "models/infected/witch_bride.mdl" );
	}
	else
	{
		SetModel( "models/infected/witch.mdl" );
	}

	BaseClass::Spawn();

	m_iHealth = ZombieWitchHealth.GetFloat();
	m_iMaxHealth = ZombieWitchHealth.GetFloat();
	
	// too dangerous to accidentally hit
	RemoveFlag( FL_AIMTARGET );

	if ( TheDirector )
	{
		TheDirector->OnWitchAdded( this );
	}
	
	IGameEvent *event = gameeventmanager->CreateEvent( "witch_spawn" );

	if ( event )
	{
		event->SetInt("witchid", entindex() );
		gameeventmanager->FireEvent( event );
	}

	REGISTER_PRIVATE_ACTIVITY( ACT_TERROR_WITCH_COVER_EYES_BEGIN );
	REGISTER_PRIVATE_ACTIVITY( ACT_TERROR_WITCH_COVER_EYES_LOOP );
	REGISTER_PRIVATE_ACTIVITY( ACT_TERROR_WITCH_COVER_EYES_END );
	REGISTER_PRIVATE_ACTIVITY( ACT_TERROR_WITCH_COVER_EARS_BEGIN );
	REGISTER_PRIVATE_ACTIVITY( ACT_TERROR_WITCH_COVER_EARS_LOOP );
	REGISTER_PRIVATE_ACTIVITY( ACT_TERROR_WITCH_COVER_EARS_END );
}


//----------------------------------------------------------------------------------------------------------
void Witch::Precache()
{
	CBaseCombatCharacter::Precache();	// Skip the infected precache - it's a lot of stuff

	// If our max health is nonzero, we've already started spawning in once.  Precaching is moot now.
	if ( m_iMaxHealth != 0 )
	{
		return;
	}

	if ( FStrEq( STRING( gpGlobals->mapname ), "c6m1_riverbank" ) )
	{
		PrecacheModel( "models/infected/witch_bride.mdl" );
	}
	else
	{
		PrecacheModel( "models/infected/witch.mdl" );
	}

	PrecacheScriptSound( "WitchZombie.Despair" );
	PrecacheScriptSound( "WanderWitchZombie.Despair" );
	PrecacheScriptSound( "WitchZombie.Scream" );
	PrecacheScriptSound( "WitchZombie.Rage" );
	PrecacheScriptSound( "WitchZombie.Pain" );
	PrecacheScriptSound( "WitchZombie.PainFire" );
	PrecacheScriptSound( "WitchZombie.Surprised" );
	PrecacheScriptSound( "WitchZombie.GrowlLow" );
	PrecacheScriptSound( "WitchZombie.GrowlMedium" );
	PrecacheScriptSound( "WitchZombie.GrowlHigh" );
	PrecacheScriptSound( "WitchZombie.Die" );
	PrecacheScriptSound( "WitchZombie.HeadShot" );
	PrecacheScriptSound( "WitchZombie.ShredVictim" );
	PrecacheScriptSound( "WitchZombie.RetreatHorror" );
	PrecacheScriptSound( "WitchZombie.RageBeforeKillingFrenzy" );
	PrecacheScriptSound( "WitchZombie.KillingFrenzy" );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Instantiate the Witch's components
 */
void Witch::CreateComponents( void )
{
	m_locomotor = new WitchLocomotion( this );	
	m_body = new WitchBody( this );
	m_think = new WitchIntention( this );
	m_vision = new WitchVision( this );
}


//----------------------------------------------------------------------------------------------------------
/**
 * When the entity's model has been changed	
 */
void Witch::OnModelChanged( void )
{
	BaseClass::OnModelChanged();
	
	m_ragePoseParameter = LookupPoseParameter( "rage" );	
}


//----------------------------------------------------------------------------------------------------------
int	Witch::OnTakeDamage_Alive( const CTakeDamageInfo &info )
{
	int healthPrev = GetHealth();
	int ret = BaseClass::OnTakeDamage_Alive( info );
	const int healthAfter = GetHealth();
	CTerrorPlayer *player = ToTerrorPlayer( info.GetAttacker() );
	const int iInflictorUserID = player ? player->GetUserID() : -1;

	// Record the time of the first damage as well as the inflictor
	if ( -1.0f == m_fFirstDamageTime )
	{
		m_fFirstDamageTime = gpGlobals->curtime;
	}

	// Add this one to the unique list of damage inflictors
	if ( -1 == m_damageInflictorList.Find( iInflictorUserID ) )
	{
		m_damageInflictorList.AddToTail( iInflictorUserID );
	}

	// Update Witch damage counter
	int damage = healthPrev - healthAfter;
	if ( player )
	{
		player->IncrementDamageToWitch( damage );
	}
	return ret;
}


//--------------------------------------------------------------------------------------------------------------
/**
 * Return true if this Infected can be removed to make way given type
 */
bool Witch::IsSacrificeFor( ZombieClassType replacementType ) const
{
	// the Witch sacrifices herself for no-one
	return false;
}


//--------------------------------------------------------------------------------------------------------------
/**
 * Return true if we removed ourself
 */
bool Witch::TryToCull( void )
{
	// never cull for now
	return false;

#if 0
	if ( IsMarkedForDeletion() )
	{
		return false;
	}

	TerrorNavArea *area = (TerrorNavArea *)GetLastKnownArea();
	if ( area == NULL )
	{
		return false;
	}

	IBody *body = GetBodyInterface();
	if ( body && !body->IsArousal( IBody::NEUTRAL ) )
	{
		// if something is upsetting us, don't cull
		return false;
	}

	// if potentially visible to the Survivors, don't cull
	if ( area->IsPotentiallyVisibleToSurvivorTeam() )
	{
		return false;
	}

	// find the survivor closest to us
	ClosestPlayerScan closestSurvivor( GetAbsOrigin(), TEAM_SURVIVOR );
	ForEachPlayer( closestSurvivor );

	if ( closestSurvivor.m_close == NULL )
	{
		// no survivors yet
		return false;
	}

	if ( closestSurvivor.IsCloserThan( WitchDiscardRange.GetFloat() ) )
	{
		// too close to cull
		return false;
	}

	// we are beyond the discard range, or have not been seen and are out of the active set
	// do a final real visibility check before we cull
	if ( !TheDirector->GetTacticalServices()->IsVisibleToTeam( this, TEAM_SURVIVOR ) )
	{
		UTIL_Remove( this );
		return true;
	}		

	return false;
#endif
}

//----------------------------------------------------------------------------------------------------------
class MarkAsDamagingScan
{
public:
	bool operator() ( CNavArea *area )
	{
		area->MarkAsDamaging( 1.0f );
		return true;
	}
};


//----------------------------------------------------------------------------------------------------------
void Witch::Update( void )
{
	BaseClass::Update();

	if ( m_flRageRampStartTime > 0.f )
	{
		// Increase the witch's rage over time
		float flRageLevel = RemapValClamped( gpGlobals->curtime, m_flRageRampStartTime, m_flRageRampStartTime + m_flRageRampDuration, 0.f, 1.f );
		flRageLevel = MAX( flRageLevel, m_rage );

		// ChangeRageLevel adds the parameter to m_rage, so that's why I'm subtracting it off here
		ChangeRageLevel( flRageLevel - m_rage );

		if ( flRageLevel >= 1.f )
		{
			// Set her off!
			if ( m_hPendingHarasser )
			{
				SetHarasser( m_hPendingHarasser );
				m_hPendingHarasser = NULL;
			}
			OnCommandAttack( m_harasser );
			m_flRageRampStartTime = -1.f;
			m_flRageRampDuration = 0.f;
		}
	}

	// update model's rage pose
	SetPoseParameter( m_ragePoseParameter, m_rage );

	// mark the nav areas around us as DAMAGING so SurvivorBots will avoid us
	MarkAsDamagingScan markIt;
	if( TheDirector->GetWitchCount() > 1 )
	{
		// If wandering witches, mark a smaller space as damaging
		SearchSurroundingAreas( GetLastKnownArea(), GetAbsOrigin(), markIt, 120.0f );
	}
	else
	{
		SearchSurroundingAreas( GetLastKnownArea(), GetAbsOrigin(), markIt, ZombieWitchThreatNormalRange.GetFloat() );
	}
}


//--------------------------------------------------------------------------------------------------------------
/**
 * Return true if they are being very hostile
 */
bool Witch::IsHostileToMe( CBaseEntity *other ) const
{
	if ( other->IsPlayer() )
	{
		CTerrorPlayer *them = ToTerrorPlayer( other );
		
		if ( them->GetTeamNumber() == TEAM_ZOMBIE )
		{
			return false;
		}

		if ( IsInCommentaryMode() && !them->IsBot() )
			return false; //ignore hostility from human players in commentary mode
	
		// flashlights in my face are scary
		if ( them->FlashlightIsOn() && them->IsLookingTowards( this, DIRECTLY_AT_ME ) && IsRangeLessThan( them, ZombieWitchFlashlightRange.GetFloat() ) )
		{
			if ( GetVisionInterface()->IsAbleToSee( them, IVision::USE_FOV ) )
			{
				// flashlight in my face
				return true;
			}
		}

		// guns are loud and scary (unless they are silenced)
		if ( them->IsFiringWeapon() )
		{
			return true;
		}

		// if they are very close, that is also hostile
		return IsRangeLessThan( them, ZombieWitchPersonalSpace.GetFloat() );
	}
	
	return false;
}


//----------------------------------------------------------------------------------------------------------
/**
 * @todo Remove this hack
 */
ZombieAction *Witch::CreateDeathAction( const CTakeDamageInfo &info ) const
{
	return new WitchDying( info );
}


//----------------------------------------------------------------------------------------------------------
/**
 * Check if any Survivor is firing a gun nearby or pointing a flashlight in my face
 */
class AnnoyScan
{
public:
	AnnoyScan( Witch *me )
	{
		m_me = me;
		m_isLoudNoiseNearby = false;
		m_isFlashlightAimingAtMe = false;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && 
			 player->IsOnASurvivorTeam() && 
			 m_me->GetRangeTo( player ) < ZombieWitchThreatHostileRange.GetFloat() )
		{
			if ( player->GetTimeSinceLastFiredWeapon() < 3.0f )
			{
				// nearby gunfire
				m_isLoudNoiseNearby = true;					
			}
			
			if ( player->FlashlightIsOn() && player->IsLookingTowards( m_me, DIRECTLY_AT_ME ) && m_me->IsRangeLessThan( player, ZombieWitchFlashlightRange.GetFloat() ) )
			{
				if ( m_me->GetVisionInterface()->IsAbleToSee( player, IVision::USE_FOV ) )
				{
					// flashlight in my face
					m_isFlashlightAimingAtMe = true;
				}
			}
		}

		return true;
	}

	Witch *m_me;
	
	bool m_isLoudNoiseNearby;
	bool m_isFlashlightAimingAtMe;
	
};


//--------------------------------------------------------------------------------------------------------
bool Witch::ShouldCollide( int collisionGroup, int contentsMask ) const
{
	if( CTerrorGameRules::IsVersusMode() )
	{
		return NextBotCombatCharacter::ShouldCollide( collisionGroup, contentsMask ); // don't allow players to run through us
	}

	return BaseClass::ShouldCollide( collisionGroup, contentsMask );
}


//--------------------------------------------------------------------------------------------------
/**
 * Deal slashing damage to entities in our swipe arc.
 * Hit as many non-players as we like, but only damage the given victim if he's in range.
 */
class WitchSlashEnumerator : public IPartitionEnumerator
{
public:
	WitchSlashEnumerator( Witch *me, CBaseEntity *victim )
	{
		m_me = me;
		m_victim = victim;
		AngleVectors( m_me->EyeAngles(), &m_forward );
		m_didHit = false;
		m_didHitSurvivor = false;
	}

	virtual IterationRetval_t EnumElement( IHandleEntity *pHandleEntity )
	{
		CBaseEntity *target = gEntList.GetBaseEntity( pHandleEntity->GetRefEHandle() );

		if ( !target || target == m_me )
		{
			return ITERATION_CONTINUE;
		}

		if ( target->IsPlayer() )
		{
			if ( ( m_victim == NULL || target->entindex() != m_victim->entindex() ) )
			{
				// this is not the player we're looking for
				return ITERATION_CONTINUE;
			}

			if ( ToTerrorPlayer( target )->IsIncapacitated() )
			{
				// We have a separate "shred incap" state for this
				return ITERATION_CONTINUE;
			}

			// only hit players in front of us
			// relax this for non-players, because doors centers can be in odd places
			Vector to = target->GetAbsOrigin() - m_me->WorldSpaceCenter();
			if ( DotProduct( to, m_forward ) < 0.0f )
			{
				// behind us
				return ITERATION_CONTINUE;
			}
		}

		if ( m_me->IsRangeLessThan( target, ZombieWitchAttackRange.GetFloat() ) )
		{
			if ( m_me->GetVisionInterface()->IsLineOfSightClearToEntity( target ) )
			{	
				float witchDamage = 100.0f;

				if ( target->MyCombatCharacterPointer() != NULL )
				{
					if ( IsASurvivorTeam( target->GetTeamNumber() ) )
					{
						if ( m_didHitSurvivor )
						{
							// we have already hit a Survivor with this slash
							// for game balance reasons, don't hit any more
							return ITERATION_CONTINUE;
						}
						else
						{
							CTerrorPlayer *pSurvivorVictim = ToTerrorPlayer( target );
							if( pSurvivorVictim != NULL )
							{
								pSurvivorVictim->SetMyWitchAttacker( m_me );
							}
							m_didHitSurvivor = true;
						}				
					}

					// hit fleshy victim
					target->EmitSound( "WitchZombie.ShredVictim" );

					// blood spray
					CPVSFilter filter( m_me->WorldSpaceCenter() );
					filter.MakeReliable();
					UserMessageBegin( filter, "WitchBloodSplatter" );
						WRITE_VEC3COORD( m_me->WorldSpaceCenter() );
					MessageEnd();
				}
				else if ( FClassnameIs( target, "func_door_rotating" ) || 
						  FClassnameIs( target, "prop_door*" ) )
				{
					// door pound
					CBasePropDoor *door = dynamic_cast< CBasePropDoor * >( target );

					if ( door )
					{
						door->OnInfectedAttack();
					}
					else
					{
						target->EmitSound( "WoodenDoor.Pound" );
					}

					// bust through doors rapidly
					witchDamage = 1000.0f;
				}
				else
				{
					m_me->EmitSound( "Zombie.ClawScrape" );
				}

				CTakeDamageInfo info( m_me, m_me, witchDamage, DMG_SLASH );

				if ( ZombieWitchAlwaysKills.GetBool() && GetDifficulty() != DIFFICULTY_EASY )
				{
					info.AddDamageType( DMG_FORCE_INCAPACITATE );
				}

				Vector dir( target->WorldSpaceCenter() - m_me->EyePosition() );
				dir.NormalizeInPlace();

				CalculateMeleeDamageForce( &info, dir, m_me->EyePosition() );

				target->TakeDamage( info );

				m_didHit = true;
			}
		}

		return ITERATION_CONTINUE;
	}

	bool DidHit( void ) const
	{
		return m_didHit;
	}

private:
	Witch *m_me;
	CBaseEntity *m_victim;
	Vector m_forward;
	bool m_didHit;
	bool m_didHitSurvivor;
};


//----------------------------------------------------------------------------------------------
/**
 * Deal slashing damage to entities in our swipe arc
 */
bool Witch::DoAttack( CBaseEntity *victim )
{
	WitchSlashEnumerator slashScan( this, victim );
	partition->EnumerateElementsInSphere( PARTITION_ENGINE_SOLID_EDICTS, 
										  WorldSpaceCenter(), 
										  ZombieWitchAttackRange.GetFloat(), 
										  false, 
										  &slashScan );

	if ( !slashScan.DidHit() )
	{	
		// missed										 
		EmitSound( "Zombie.AttackMiss" );
		return false;
	}
	
	return true;
}


//----------------------------------------------------------------------------------------------
/**
 * Record who woke us up and will therefore get blamed if we hit anyone
 */
void Witch::SetHarasser( CBaseEntity *harasser ) 
{
	return Named::Witch_SetHarasser.Invoke( [&]() -> void
	{
	bool bFirst = ( m_harasser == NULL );
	m_harasser = harasser;

	if ( harasser && ToTerrorPlayer( harasser ) )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "witch_harasser_set" );
		if ( event )
		{
			event->SetInt( "userid", ToTerrorPlayer( harasser )->GetUserID() );
			event->SetInt( "witchid", entindex() );
			event->SetBool( "first", bFirst );
			gameeventmanager->FireEvent( event );
		}
	}
	}, this, harasser );
}


//--------------------------------------------------------------------------------------------------------
void Witch::DoBloodEffect( float flDamage, const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr )
{
	// This does smaller splotches on us and splats blood on the world.
	TraceBleed( flDamage, vecDir, ptr, info.GetDamageType() );

	// Now we bleed in a way specific to who we are.
	Vector bloodNormal = vecDir * -1;
	QAngle bloodAngles;
	VectorAngles( bloodNormal, bloodAngles );
	Vector vecVelocity = this->GetAbsVelocity();
	DispatchParticleEffect( "blood_impact_witch_01", ptr->endpos, vecVelocity, bloodAngles );
}

//----------------------------------------------------------------------------------------------
/**
* Our rage level is changing.  If people are around to witness us crossing a threshold, they'll say something.
*/
void Witch::ChangeRageLevel( float value )
{
	float oldRage = m_rage;

	m_rage = clamp( m_rage + value, 0.0f, 1.0f );

	const float TALK_ABOUT_ANGRY_WITCH = 0.5f;
	if( oldRage < TALK_ABOUT_ANGRY_WITCH && m_rage >= TALK_ABOUT_ANGRY_WITCH )
	{
		// We have crossed in to being angry enough that people will notice
		DispatchResponseToSurvivors dispatcher( "WitchGettingAngry" );
		ForEachSurvivor( dispatcher );
	}
}


//--------------------------------------------------------------------------------------------------------
const char *Witch::GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const
{
	static char s_footstepSound[64];
	V_snprintf( s_footstepSound, sizeof( s_footstepSound ), "Witch.%s", baseSound );
	return s_footstepSound;
}



//--------------------------------------------------------------------------------------------------------
/**
 * How often to update our eye offset
 */
float Witch::GetEyeOffsetUpdateInterval( void ) const
{
	// there is only ever one Witch, and attracting her attention is very dangerous
	return 0.3f;
}

//--------------------------------------------------------------------------------------------------------
bool Witch::IsAllowedToClimb() const
{
	// Wandering witches are not to climb.
	return !HasInfectedFlags( INFECTED_FLAG_WITCH_WANDERING );
}

//--------------------------------------------------------------------------------------------------------
void Witch::StartRageRamp( const float flDuration )
{
	m_flRageRampStartTime = gpGlobals->curtime;
	m_flRageRampDuration = flDuration;
}
