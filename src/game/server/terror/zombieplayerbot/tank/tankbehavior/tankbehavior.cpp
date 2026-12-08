// TankBehavior.cpp	
// Author: Michael Booth, May 2008

#include "cbase.h"

#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "../tank.h"
#include "tankbehavior.h"
#include "tankattack.h"
#include "tankidle.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar TankGroundPoundDuration;
extern ConVar HulkWindupTime;
extern ConVar HulkSwingDuration;

//----------------------------------------------------------------------------------------
Action< Tank > *TankBehavior::InitialContainedAction( Tank *me )
{
	if ( TheDirector->IsFinale() || me->ShouldAdvanceOnSurvivors() )
	{
		// don't wait for them to find me if this is a finale or survival - ATTACK!
		// start in attack in versus - we'll only get here if players idle out of the tank multiple times
		return new TankAttack;
	}

	// Wait around until a Survivor sees me, hurts me, etc
	// This keeps Tank encounters happening in varied locations. Otherwise, the Tank chases 
	// Survivors who tend to wait in the same spots every time.
	return new TankIdle;
}


//----------------------------------------------------------------------------------------
ActionResult< Tank > TankBehavior::Update( Tank *me, float interval )
{
	if ( me->IsInStasis() )
		return Continue();

	IVision *vision = me->GetVisionInterface();
	ILocomotion *mover = me->GetLocomotionInterface();
	IBody *body = me->GetBodyInterface();

	// opportunistically swipe at victims
	CTerrorPlayer *victim = (CTerrorPlayer *)vision->GetPrimaryRecognizedThreat();

	// don't attack while climbing a ladder
	if ( !mover->IsUsingLadder() )
	{
		// start swinging if we get close 
		const float attackRange = 50.0f;
		if ( victim && me->IsRangeLessThan( victim, attackRange ) )
		{
			// don't swing unless we can actually hit them
			if ( vision->IsLineOfSightClearToEntity( victim ) )
			{
				// look at our victim for the duration of the attack
				float duration = (victim->IsIncapacitated() ) ? TankGroundPoundDuration.GetFloat() : HulkWindupTime.GetFloat() + HulkSwingDuration.GetFloat();
				body->AimHeadTowards( victim, IBody::IMPORTANT, duration );

				me->PressFireButton();
			}
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------
EventDesiredResult< Tank > TankBehavior::OnContact( Tank *me, CBaseEntity *other, CGameTrace *result /*= NULL */ )
{
	static PressFireButtonReply pressFireButton;

	if ( other )
	{	
		if ( IsBreakableEntity( other, me->IsA( ZOMBIE_TANK ), IS_MOB_RUSH ) || 
			 FClassnameIs( other, "prop_door*" ) || 
			 FClassnameIs( other, "func_door*" ) )
		{
			if ( !result || result->plane.normal.z < 0.8f )
			{
				// if we don't look at the door and break it, we're stuck...
				me->GetBodyInterface()->AimHeadTowards( other->WorldSpaceCenter(), IBody::CRITICAL, 1.0f, &pressFireButton, "Looking at door I'm trying to break" );
			}
		}
		else
		{
			CPhysicsProp* pPhysicsProp = dynamic_cast< CPhysicsProp * >( other );

			// if we didn't hit a physics prop, perhaps we hit a dynamic prop representing the glass in a car. Use the parent.
			if ( pPhysicsProp == NULL && dynamic_cast< CDynamicProp * >( other ) != NULL )
			{
				CBaseEntity *parent = other->GetParent();
				if ( parent )
				{
					pPhysicsProp = dynamic_cast< CPhysicsProp * >( parent );
				}
			}

			if ( me->IsA( ZOMBIE_TANK ) && pPhysicsProp )
			{
				const float flMass = pPhysicsProp->GetMass();
				if ( flMass < 25.0f )
				{
					// knock small objects aside when moving through them

					IPhysicsObject* pPhysObj = pPhysicsProp->VPhysicsGetObject();
					if ( pPhysObj )
					{
						const float flPushStrength = 4000.0f; // beware, this does not operate on a normalized vector so it does not indicate a standard unit value.						
						Vector vForceVector = other->GetAbsOrigin() - me->GetAbsOrigin();
						vForceVector.z = 0.0f;
						vForceVector.NormalizeInPlace();
						vForceVector.z = 0.4f; // knock it up
						vForceVector *= flMass * flPushStrength;; // all small objects get pushed at same speed regardless of mass, so include mass in force vector
						pPhysObj->ApplyForceCenter( vForceVector );

						const float flAngularVelocityScale = 1000.0f;
						AngularImpulse angularImpulse = RandomVector( -1.0f, 1.0f );
						angularImpulse.NormalizeInPlace();
						angularImpulse *= flAngularVelocityScale;
						pPhysicsProp->ApplyLocalAngularVelocityImpulse( angularImpulse );
					}
				}
				else
				{
					// slug large physics props around
					me->PressFireButton();
				}
			}
			else 
			{				
				if ( me->IsOnLadder() )
				{
					CTerrorPlayer *otherPlayer = ToTerrorPlayer( other );

					// knock away players when climbing ladders
					if ( otherPlayer &&
						!otherPlayer->IsDominatedBySpecialInfected() && 
						!( otherPlayer->GetFlags() & ( FL_FROZEN | FL_ATCONTROLS ) ) )
					{
						const float flPushStrength = 400.0f;
						Vector vForceVector = other->GetAbsOrigin() - me->GetAbsOrigin();
						if ( otherPlayer->GetMoveType() == MOVETYPE_LADDER )
						{
							otherPlayer->SetMoveType( MOVETYPE_WALK );
							vForceVector = otherPlayer->GetLadderNormal();
						}
						vForceVector.z = 0.0f;
						vForceVector.NormalizeInPlace();
						vForceVector.z = 0.4f; // knock it up
						vForceVector *= flPushStrength;
						otherPlayer->SetAbsVelocity( vForceVector );
					}
				}
				else if ( other->MyCombatCharacterPointer() != NULL )
				{
					// attack actors in our way
					me->GetBodyInterface()->AimHeadTowards( other->WorldSpaceCenter(), IBody::IMPORTANT, 1.0f, &pressFireButton, "Looking at actor I'm trying to attack" );
				}
			}
		}
	}

	return TryContinue();
}

