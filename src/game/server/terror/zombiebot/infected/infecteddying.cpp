// InfectedDying.cpp	
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "activitylist.h"

#include "npcevent.h"
#include "eventlist.h"
#include "particle_parse.h"

#include "infected.h"
#include "infecteddying.h"
#include "terrorfunctorutils.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//----------------------------------------------------------------------------------------------
InfectedDying::InfectedDying( const CTakeDamageInfo &info ) : ZombieAction()
{
	m_info = info;

	// if we were killed during a brawl, play the whole thing for drama
	if ( info.GetAttacker() != NULL && !info.GetAttacker()->IsPlayer() )
	{
		m_whichEnd = 999;
	}
	else
	{
		/// @todo Count number of actual AE_OPTIONAL_END in our activity and choose
		m_whichEnd = RandomInt( 0, 10 );
	}
}

//----------------------------------------------------------------------------------------------
bool InfectedDying::TryToStartDeathThroes( Infected *me )
{
	ILocomotion *mover = me->GetLocomotionInterface();
	ZombieBotBody *body = me->GetBodyInterface();

	// If we were smacked by a Tank, ragdoll so we can be thrown
	CTerrorPlayer *attackingPlayer = ToTerrorPlayer( m_info.GetAttacker() );
	if ( attackingPlayer && attackingPlayer->IsA( ZOMBIE_TANK ) )
	{
		return false;
	}

	if ( m_info.GetDamageType() & DMG_FULLGIB )
	{
		const float FullGibForceScale = 20.0f;
		m_info.ScaleDamageForce( FullGibForceScale );
	}

	// ragdoll immediately if blasted by an explosion or full-body gibbed
	if ( m_info.GetDamageType() & ( DMG_BLAST | DMG_FULLGIB ) )
	{
		return false;
	}

	if ( m_info.GetDamageType() & DMG_BUCKSHOT )
	{
		const float ShotgunRagdollForceScale = 10.0f;
		m_info.ScaleDamageForce( ShotgunRagdollForceScale );
	}
	
	// If our head is blasted off, ragdoll in place, but not if it's melee damage
	if ( attackingPlayer && me->GetLastHitGroup() == HITGROUP_HEAD  && ( m_info.GetDamageType() & ( DMG_SLASH | DMG_CLUB ) ) == 0 )
	{
		// not only do we ragdoll immediately, we want to drop in place
		m_info.SetDamageForce( vec3_origin );

		// emit nasty gore effect
		Vector neckPos;
		QAngle neckAngles;
		me->GetAttachment( "Head", neckPos, neckAngles );

		if ( m_info.GetAttacker() != NULL )
		{
			// orient angles of effect along line between attacker and us
			Vector to = m_info.GetAttacker()->EyePosition() - neckPos;
			me->SetLimbForce( to );
		}

		return false;
	}

	// if we're stumbling, just ragdoll
	// don't do this as long as we use stumbles for "hit by bullet but not dead" reactions
	if ( IsStumbling( me ) && me->GetAbsVelocity().IsLengthGreaterThan( 10.0f ) )
	{
		return false;
	}

	// ragdoll if we're in the air
	if ( !me->GetLocomotionInterface()->IsOnGround() )
	{
		return false;
	}

	// we only have death throes for standing zombies, which includes being on ground
	if ( mover && ( !mover->IsOnGround() || mover->IsUsingLadder() ) )
		return false;

	// we need a body for death throes
	if ( !body )
		return false;

	// we only have death throes for standing posture
	if ( !body->IsActualPosture( IBody::STAND ) )
		return false;

	// If we're attacking or running at the survivors, ragdoll immediately to get out of their line of fire
// 	if ( body->IsArousal( IBody::INTENSE ) )
// 	{
// 		const float ragdollNearRange = 150.0f;
// 		if ( attackingPlayer && me->IsRangeLessThan( attackingPlayer, ragdollNearRange ) )
// 		{
// 			return false;
// 		}
// 	}

	// If we're changing from sitting etc to standing, we're not really standing
 	if ( body->IsPostureChanging() )
 		return false;

	// Check pelvis height above the ground, to make sure we weren't bashed etc
	// where we can be almost prone, but still in the standing posture.
	int boneIndex = me->LookupBone( "ValveBiped.bip01_pelvis" );
	if ( boneIndex >= 0 )
	{
		Vector position;
		QAngle angles;
		me->GetBonePosition( boneIndex, position, angles );

		// Standing pelvis is around 33 inches above the ground.  If my pelvis is below 75% of that (24 inches)
		// don't pop back to a standing death anim.
		const float PelvisMinHeight = 24.0f;
		float delta = position.z - me->GetAbsOrigin().z;
		if ( delta < PelvisMinHeight )
		{
			return false;
		}
	}

	Activity act = ACT_INVALID;

	CUtlVector<sDamageCutoutInfo> &damageInfo = GetDamageCutoutInfoArray( me->GetGender() );
	
	for ( int i = 0; i < 2; i++ )
	{
		if ( me->GetRequestedWound( i ) != -1 )
		{
			if ( damageInfo[ me->GetRequestedWound( i ) ].m_DeathThroes[0] != 0 )
			{
				// Wounds can specify no death animation at all
				if ( Q_strcmp( damageInfo[ me->GetRequestedWound( i ) ].m_DeathThroes, "none" ) == 0 )
					return false;

				// Or they can specify a particular activity to use
				if ( act == ACT_INVALID )
				{
					act = (Activity)ActivityList_IndexForName( damageInfo[ me->GetRequestedWound( i ) ].m_DeathThroes );
					m_curve = 0.0f;
				}
			}
		}
	}

	// shotgun reactions
	if ( act == ACT_INVALID )
	{
		if ( m_info.GetDamageType() & DMG_BUCKSHOT )
		{
			const float ShotgunDeathAnimRange = 500.0f;
			CTerrorPlayer *attackingPlayer = ToTerrorPlayer( m_info.GetAttacker() );
			if ( attackingPlayer )
			{
				if ( me->IsRangeLessThan( attackingPlayer, ShotgunDeathAnimRange ) )
				{
					Vector forward, right, up;
					const QAngle &angles = me->GetAbsAngles();
					AngleVectors( angles, &forward, &right, &up );

					Vector bulletDir = m_info.GetDamageForce();
					bulletDir.NormalizeInPlace();

					float backwardDot = forward.Dot( bulletDir );
					float leftDot = right.Dot( bulletDir );

					const float DotTolerance = CONE_45_DEGREES;

					if ( -backwardDot > DotTolerance )
					{
						act = ACT_TERROR_DIE_BACKWARD_FROM_SHOTGUN;
						m_curve = 0.0f;
					}
					else if ( backwardDot > DotTolerance )
					{
						act = ACT_TERROR_DIE_FORWARD_FROM_SHOTGUN;
						m_curve = 0.0f;
					}
					else if ( -leftDot > DotTolerance )
					{
						act = ACT_TERROR_DIE_LEFTWARD_FROM_SHOTGUN;
						m_curve = 0.0f;
					}
					else if ( leftDot > DotTolerance )
					{
						act = ACT_TERROR_DIE_RIGHTWARD_FROM_SHOTGUN;
						m_curve = 0.0f;
					}
				}
			}
		}
	}

	// melee reactions
	if ( act == ACT_INVALID )
	{
		if ( m_info.GetDamageType() & ( DMG_CLUB | DMG_SLASH ) )
		{
			CTerrorPlayer *attackingPlayer = ToTerrorPlayer( m_info.GetAttacker() );
			if ( attackingPlayer )
			{
				Vector forward, right, up;
				const QAngle &angles = me->GetAbsAngles();
				AngleVectors( angles, &forward, &right, &up );

				Vector attackDir = m_info.GetDamageDirection();
				attackDir.z = 0.0f;  // only care about left/right component of swings
				attackDir.NormalizeInPlace();

				float backwardDot = forward.Dot( attackDir );
				float leftDot = right.Dot( attackDir );

				const float DotTolerance = CONE_45_DEGREES;

				if ( -backwardDot > DotTolerance )
				{
					//Msg( "[%2.2f] BACK\n", gpGlobals->curtime );
					act = ( m_info.GetDamageType() & DMG_CLUB ) ? ACT_BLUDGEON_DEATH_BACK : ACT_SLICING_DEATH_BACK;
					m_curve = 0.0f;
				}
				else if ( backwardDot > DotTolerance )
				{
					//Msg( "[%2.2f] FORWARD\n", gpGlobals->curtime );
					act = ( m_info.GetDamageType() & DMG_CLUB ) ? ACT_BLUDGEON_DEATH_FORWARD : ACT_SLICING_DEATH_FORWARD;
					m_curve = 0.0f;
				}
				else if ( -leftDot > DotTolerance )
				{
					//Msg( "[%2.2f] LEFT\n", gpGlobals->curtime );
					act = ( m_info.GetDamageType() & DMG_CLUB ) ? ACT_BLUDGEON_DEATH_LEFT : ACT_SLICING_DEATH_LEFT;
					m_curve = 0.0f;
				}
				else if ( leftDot > DotTolerance )
				{
					//Msg( "[%2.2f] RIGHT\n", gpGlobals->curtime );
					act = ( m_info.GetDamageType() & DMG_CLUB ) ? ACT_BLUDGEON_DEATH_RIGHT : ACT_SLICING_DEATH_RIGHT;
					m_curve = 0.0f;
				}
			}
		}
	}

	if ( act == ACT_INVALID )
	{
		const float runningSpeed = 150.0f;
		if ( me->GetAbsVelocity().IsLengthGreaterThan( runningSpeed ) ) 
		{
			act = ACT_TERROR_DIE_WHILE_RUNNING;
			m_curve = RandomFloat( -70.0f, 70.0f );
		}
		else
		{
			act = ACT_TERROR_DIE_FROM_STAND;
			m_curve = 0.0f;
		}
	}

	if ( !body->StartActivity( act, IBody::MOTION_CONTROLLED_XY | IBody::ACTIVITY_UNINTERRUPTIBLE ) )
		return false;

	// Success!  Don't ragdoll yet!
	m_info.SetDamageForce( vec3_origin );
	
	return true;
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedDying::OnStart( Infected *me, ZombieAction *priorAction )
{
	if ( me->IsDebugging( NEXTBOT_DEBUG_ALL ) )
	{
		NDebugOverlay::Cross3D( m_info.GetDamagePosition(), 2.0f, 255, 0, 0, true, 10.0f );
		NDebugOverlay::HorzArrow( m_info.GetDamagePosition(), m_info.GetDamagePosition() + 0.002f * m_info.GetDamageForce(), 2.0f, 255, 255, 0, 255, true, 10.0f );
	}

	// Some things take a living infected directly to InfectedDying (infected headshots, witch grenade damage etc).
	// We still need an Event_Killed(), so death notices etc work.
	if ( me->m_lifeState == LIFE_ALIVE )
	{
		me->Event_Killed( m_info );
	}

	// Tell everybody that we were killed
	ZombieDeath deathNotice( me, ZOMBIE_NORMAL );
	ForEachPlayer( deathNotice );

	// stop any gestures (attacking arm animations)
	me->RemoveAllGestures();

	const char *deathCry = "Zombie.Die";

	// start 'death throes' animation if we are standing
	if ( !TryToStartDeathThroes( me ) ) 
	{
		if (  me->GetLastHitGroup() == HITGROUP_HEAD )
		{
			me->SetDamagedBodyGroupVariant( "Head", "Head" );
			me->SetDamagedBodyGroupVariant( "UpperBody", "Head" );
			deathCry = "Zombie.HeadlessCough";
		}
		// become a ragdoll using the incoming damage and force that killed us
		me->BecomeRagdoll( m_info, m_info.GetDamageForce() );
	}
	
	// death cry
	me->EmitSound( deathCry );

	return Continue();
}


//----------------------------------------------------------------------------------------------
ZombieActionResult InfectedDying::Update( Infected *me, float interval )
{
	// curve a bit while staggering
	me->SetLocalAngles( me->GetLocalAngles() + QAngle( 0, m_curve * interval, 0 ) );

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * Once we finish thrashing about, ragdoll
 */
ZombieEventDesiredResult InfectedDying::OnAnimationActivityComplete( Infected *me, int activity )
{
	switch ( activity )
	{
	case ACT_TERROR_DIE_WHILE_RUNNING:
	case ACT_TERROR_DIE_FROM_STAND:
	case ACT_TERROR_DIE_BACKWARD_FROM_SHOTGUN:
	case ACT_TERROR_DIE_FORWARD_FROM_SHOTGUN:
	case ACT_TERROR_DIE_LEFTWARD_FROM_SHOTGUN:
	case ACT_TERROR_DIE_RIGHTWARD_FROM_SHOTGUN:
	case ACT_BLUDGEON_DEATH_BACK: 
	case ACT_BLUDGEON_DEATH_FORWARD: 
	case ACT_BLUDGEON_DEATH_LEFT: 
	case ACT_BLUDGEON_DEATH_RIGHT: 
	case ACT_SLICING_DEATH_BACK:
	case ACT_SLICING_DEATH_FORWARD:
	case ACT_SLICING_DEATH_LEFT:
	case ACT_SLICING_DEATH_RIGHT:
		BecomeRagdoll( me );
		break;

	default:
		break;
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
ZombieEventDesiredResult InfectedDying::OnAnimationEvent( Infected *me, animevent_t *event )
{
	if ( event->event == AE_OPTIONAL_END && --m_whichEnd < 0 )
	{
		// we hit an optional ending - ok to ragdoll here
		BecomeRagdoll( me );
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * If we bump anything, ragdoll
 */
ZombieEventDesiredResult InfectedDying::OnContact( Infected *me, CBaseEntity *other, CGameTrace *result )
{
	// If we're playing any of the short melee reaction death anims, keep on playing them
	ZombieBotBody *body = me->GetBodyInterface();
	switch ( body->GetActivity() )
	{
		case ACT_BLUDGEON_DEATH_BACK: 
		case ACT_BLUDGEON_DEATH_FORWARD: 
		case ACT_BLUDGEON_DEATH_LEFT: 
		case ACT_BLUDGEON_DEATH_RIGHT: 
		case ACT_SLICING_DEATH_BACK:
		case ACT_SLICING_DEATH_FORWARD:
		case ACT_SLICING_DEATH_LEFT:
		case ACT_SLICING_DEATH_RIGHT:
			return TryContinue();
	}

	// ignore NextBot collisions so brawling looks good
	INextBot *bot = dynamic_cast< INextBot * >( other );
	if ( bot == NULL )
	{
		if ( other->IsPlayer() )
		{
			ComputeShoveForce( me, other->WorldSpaceCenter() ); // straight forward shove
		}
		BecomeRagdoll( me );
	}
	
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
/**
 * If we are shoved, ragdoll
 */
ZombieEventDesiredResult InfectedDying::OnShoved( Infected *me, CBaseEntity *other )
{
	ComputeShoveForce( me, other->GetAbsOrigin() ); // slight upwards shove
	BecomeRagdoll( me );

	return TryContinue();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Calculate a new CTakeDamageInfo to give our ragdoll some force
 */
void InfectedDying::ComputeShoveForce( Infected *me, const Vector& source )
{
	const float damage = 50.0f;	// fairly large magnitude
	Vector damagePosition = me->GetEntity()->WorldSpaceCenter();
	Vector damageForce = damagePosition - source;
	damageForce.NormalizeInPlace();

	CTakeDamageInfo damageInfo( me->GetEntity(), me->GetEntity(), 3.0f * damageForce, damagePosition, damage, DMG_CLUB );
	CalculateMeleeDamageForce( &damageInfo, damageForce, source );
	m_info = damageInfo;
}


//----------------------------------------------------------------------------------------------
void InfectedDying::BecomeRagdoll( Infected *me )
{
	CTakeDamageInfo info;
	me->BecomeRagdoll( info, vec3_origin );
}


//----------------------------------------------------------------------------------------------
/**
 * Return true if we are stumbling from a shove
 */
bool InfectedDying::IsStumbling( Infected *me ) const
{
	switch( me->GetBodyInterface()->GetActivity() )
	{
	case ACT_TERROR_SHOVED_BACKWARD:
	case ACT_TERROR_SHOVED_FORWARD:
	case ACT_TERROR_SHOVED_LEFTWARD:
	case ACT_TERROR_SHOVED_RIGHTWARD:
	case ACT_BLUDGEON_DEATH_BACK: 
	case ACT_BLUDGEON_DEATH_FORWARD: 
	case ACT_BLUDGEON_DEATH_LEFT: 
	case ACT_BLUDGEON_DEATH_RIGHT: 
	case ACT_SLICING_DEATH_BACK:
	case ACT_SLICING_DEATH_FORWARD:
	case ACT_SLICING_DEATH_LEFT:
	case ACT_SLICING_DEATH_RIGHT:
		return true;
	}
	
	return false;
}




