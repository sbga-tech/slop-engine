//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Maintains a list of glowing props on the client
//
//=============================================================================//

#include "cbase.h"
#include "glowmanager.h"
#include "clientterrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


CGlowManager *g_pGlowManager;

ConVar glow_use_tolerance( "glow_use_tolerance", "0.85", FCVAR_REPLICATED | FCVAR_CHEAT );

//-----------------------------------------------------------------------------
bool CGlowManager::Init()
{
	g_pGlowManager = this;
	return true;
}

//-----------------------------------------------------------------------------
void CGlowManager::LevelShutdown()  
{ 
	m_glowList.Purge();
}

//-----------------------------------------------------------------------------
void CGlowManager::PreRender()
{
	UpdateGlows();
}

//-----------------------------------------------------------------------------
//	Cheaper, less strict version of FindUseEntity() for the +use glow type
//-----------------------------------------------------------------------------
bool CGlowManager::CanUse( C_TerrorPlayer *pPlayer, CGlowProperty *pGlow )
{
	C_BaseEntity *pObject = pGlow->GetOuter();

	if ( !pObject->IsPotentiallyUsable() )
		return false;

	// view centers on origin when doing range checks so looking around doesn't make ents pop into/out of range
	Vector playerOrigin;
	pPlayer->EyePositionZOnly( &playerOrigin );

	// Check the range
	float flPotentialUseRangeSqr = Square( pGlow->GetGlowRange() );
	float distanceToObjectSqr = pObject->CollisionProp()->CalcSqrDistanceFromPoint( playerOrigin );
	if ( distanceToObjectSqr > flPotentialUseRangeSqr )
		return false;

	Vector forward, up;
	pPlayer->EyeVectors( &forward, NULL, &up );

	Vector dir;
	VectorSubtract( pObject->WorldSpaceCenter(), playerOrigin, dir );
	VectorNormalize(dir);
	float dot = DotProduct( dir, forward );

	// Need to be looking at the object more or less
	if ( dot < glow_use_tolerance.GetFloat() )
		return false;

	// Make sure the object isn't behind glass or a grate.
	int useableContents = MASK_SOLID_BRUSHONLY | MASK_OPAQUE_AND_NPCS | CONTENTS_IGNORE_NODRAW_OPAQUE;

	trace_t trCheckOccluded;
	CTraceFilterSimple filter( pPlayer, COLLISION_GROUP_NONE );
	UTIL_TraceLine( pPlayer->EyePosition(), pObject->WorldSpaceCenter(), useableContents, &filter, &trCheckOccluded );

	if ( trCheckOccluded.fraction < 1.0 && trCheckOccluded.m_pEnt != pObject )
		return false;

	return true;
}

//-----------------------------------------------------------------------------
//	Determine which props in the glow list should be glowing
//-----------------------------------------------------------------------------
void CGlowManager::UpdateGlows( void )
{
	if ( !m_glowList.Count() )
		return;

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();
	if ( !localPlayer )
		return;

	FOR_EACH_VEC( m_glowList, iter )
	{
		CGlowProperty *pGlow = m_glowList[iter];
		pGlow->StopGlowing();

		const int dist = localPlayer->GetAbsOrigin().DistTo( pGlow->GetOuter()->GetAbsOrigin() );

		const int range = pGlow->GetGlowRange();
		if ( range > 0 && dist > range )
			continue;

		const int rangeMin = pGlow->GetGlowRangeMin();
		if ( rangeMin > 0 && dist < rangeMin )
			continue;


		switch( pGlow->GetGlowState() )
		{
		case GLOWSTATE_USE:
			if ( CanUse( localPlayer, pGlow ) )
			{
				pGlow->StartGlowing();
			}
			break;

		case GLOWSTATE_LOOKAT:
			if ( localPlayer->IsAbleToSee( pGlow->GetOuter(), C_BaseCombatCharacter::DISREGARD_FOV ) )
			{
				pGlow->StartGlowing();
			}
			break;

		case GLOWSTATE_ON:
			pGlow->StartGlowing();
			break;
		}
	}
}

//-----------------------------------------------------------------------------
//	Only props in the glow list are considered for glow rendering
//-----------------------------------------------------------------------------
void CGlowManager::AddToGlowList( CGlowProperty *pGlow )
{
	if ( pGlow )
	{
		if ( !m_glowList.HasElement( pGlow ) )
		{
			m_glowList.AddToTail( pGlow );
//			Msg( "Adding a Glow. Count: %d\n", m_glowList.Count() );
		}
	}
}

//-----------------------------------------------------------------------------
void CGlowManager::RemoveFromGlowList( CGlowProperty *pGlow )
{
	if ( pGlow )
	{
		m_glowList.FindAndFastRemove( pGlow );
//		Msg( "Removing a Glow. Count: %d\n", m_glowList.Count() );
	}
}

//-----------------------------------------------------------------------------
GlowList_t &CGlowManager::GetGlowList( void )
{
	return m_glowList;
}

//-----------------------------------------------------------------------------
CGlowManager *GetGlowManager( void )
{
	return g_pGlowManager;
}

static CGlowManager g_GlowManager( "CGlowManager" );
