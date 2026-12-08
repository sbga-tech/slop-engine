// BoomerBehavior.cpp	
// Author: Michael Booth, May 2008

#include "cbase.h"

#include "obstacle_pushaway.h"	// for isbreakableentity()

#include "../boomer.h"
#include "boomerbehavior.h"
#include "boomerattack.h"
#include "boomerassault.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------
Action< Boomer > *BoomerBehavior::InitialContainedAction( Boomer *me )
{
	if ( TheDirector->SpecialsShouldAssault() )
	{
		return new BoomerAssault;
	}
	return new BoomerAttack;
}


//----------------------------------------------------------------------------------------
ActionResult< Boomer > BoomerBehavior::Update( Boomer *me, float interval )
{
	return Continue();
}


//----------------------------------------------------------------------------------------
EventDesiredResult< Boomer > BoomerBehavior::OnStuck( Boomer *me )
{
	m_timeStuck = gpGlobals->curtime;

	return TryContinue();
}

//----------------------------------------------------------------------------------------
EventDesiredResult< Boomer > BoomerBehavior::OnContact( Boomer *me, CBaseEntity *other, CGameTrace *result /*= NULL */ )
{
	static PressAltFireButtonReply pressAltFireButton;

	if ( other )
	{	
		bool isBreakable = IsBreakableEntity( other, me->IsA( ZOMBIE_TANK ), IS_MOB_RUSH ) || 
			 FClassnameIs( other, "prop_door*" ) || 
			 FClassnameIs( other, "func_door*" );

		// Special code to handle doors being touched but touch link indicating world
		if ( !isBreakable && result && other->IsWorld() && result->fraction < .6f && gpGlobals->curtime - m_timeStuck < 1.0 )
		{
			static float range = 36;
			Vector mins, maxs;
			mins = me->GetAbsOrigin() - me->WorldAlignMins() - Vector( range, range, 0.0f );
			maxs = me->GetAbsOrigin() + me->WorldAlignMaxs() + Vector( range, range, 0.0f );

			CBaseEntity *pEnts[128];
			int numEnts = UTIL_EntitiesInBox( pEnts, 128, mins, maxs, 0 );

			for ( int i = 0; i < numEnts; i++ )
			{
				if ( pEnts[i]->GetClassname()[0] == 'p' || pEnts[i]->GetClassname()[0] == 'f' )
				{
					isBreakable = FClassnameIs( pEnts[i], "prop_door*" ) || FClassnameIs( pEnts[i], "func_door*" );
				}
				if ( isBreakable )
				{
					other = pEnts[i];
					break;
				}
			}
		}

		if ( isBreakable )
		{
			if ( !result || result->plane.normal.z < 0.8f )
			{
				// if we don't look at the door and break it, we're stuck...
				me->GetBodyInterface()->AimHeadTowards( other->WorldSpaceCenter(), IBody::CRITICAL, 1.0f, &pressAltFireButton, "Looking at door I'm trying to break" );
			}
		}
		else if ( other->MyCombatCharacterPointer() != NULL )
		{
			// attack actors in our way
			me->GetBodyInterface()->AimHeadTowards( other->WorldSpaceCenter(), IBody::IMPORTANT, 1.0f, &pressAltFireButton, "Looking at actor I'm trying to attack" );
		}
	}

	return TryContinue();
}

