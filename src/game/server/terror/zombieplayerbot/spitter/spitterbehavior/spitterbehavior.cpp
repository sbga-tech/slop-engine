//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"

#include "../spitter.h"
#include "spitterbehavior.h"
#include "spitterprepareambush.h"
#include "obstacle_pushaway.h"
#include "spitterassault.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//----------------------------------------------------------------------------------------
Action< Spitter > *SpitterBehavior::InitialContainedAction( Spitter *me )
{
	if ( TheDirector->SpecialsShouldAssault() )
	{
		return new SpitterAssault;
	}
	return new SpitterPrepareAmbush;
}


//----------------------------------------------------------------------------------------
ActionResult< Spitter > SpitterBehavior::Update( Spitter *me, float interval )
{
	return Continue();
}


//----------------------------------------------------------------------------------------
EventDesiredResult< Spitter > SpitterBehavior::OnStuck( Spitter *me )
{
	m_timeStuck = gpGlobals->curtime;

	return TryContinue();
}

//----------------------------------------------------------------------------------------
EventDesiredResult< Spitter > SpitterBehavior::OnContact( Spitter *me, CBaseEntity *other, CGameTrace *result /*= NULL */ )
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
		else if ( other->MyCombatCharacterPointer() != NULL && other->GetTeamNumber() == TEAM_SURVIVOR )
		{
			me->GetBodyInterface()->AimHeadTowards( other->WorldSpaceCenter(), IBody::IMPORTANT, 1.0f, &pressAltFireButton, "Looking at actor I'm trying to attack" );
		}
	}

	return TryContinue();
}

