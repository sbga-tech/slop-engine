//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Stores a group of response-rules contexts in their values in one place,
//			so that they may be saved to disk or persisted across levels.
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "ai_rr_lifeboat.h"
#include "world.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


/// If some contexts are already set here, they will be merged, but that
/// is almost never what you want to do.
void CAI_RR_Lifeboat::LoadFromEntity( CBaseEntity *pEnt )
{
	if ( !pEnt )
	{
		Assert( pEnt );
		return; 
	}

	// if this assert trips, you've tried to save contexts from the specified entity, but this 
	// class isn't empty. While legal, that's probably not what you wanted to do, since the existing
	// contexts here will be merged with whichever you're loading now, and a subsequent write-out
	// will have the union of them.
	AssertMsg1( IsEmpty(), "Loaded contexts from %s into a non-empty lifeboat.", pEnt->GetDebugName() );

	int count = pEnt->GetContextCount();
	if ( count > 0 )
	{
		m_contexts.EnsureCapacity( m_contexts.GetCount() + count + 1 ); // one for slack to prevent reallocation during insertion
		for ( int i = 0 ; i < count ; ++i )
		{
			const ResponseContext_t * const RESTRICT pOneContext = pEnt->GetContextData( i );
			// if this is a "permanent" (unexpiring) context, persist it.
			if ( pOneContext->m_fExpirationTime == 0 )
			{
				m_contexts.AppendCriteria( pOneContext->m_iszName.ToCStr(), pOneContext->m_iszValue.ToCStr() );
			}
		}
	}

#ifdef DEBUG
	Q_strncpy( m_sEntityName, pEnt->GetEntityName().ToCStr(), sizeof(m_sEntityName) );
#endif
}

/// Saves my contents back into the entity
void CAI_RR_Lifeboat::WriteToEntity( CBaseEntity *pEnt )
{
	if ( !pEnt )
	{
		Assert( pEnt );
		return; 
	}
#ifdef DEBUG
	AssertMsg2( Q_strcmp(m_sEntityName, pEnt->GetEntityName().ToCStr() ) == 0,
		"RR contexts that were saved from %s are being restored to %s!",
		m_sEntityName,
		pEnt->GetEntityName().ToCStr() );
#endif

	// walk over all my stored contexts, adding them one at a time.
	for ( int i = m_contexts.Head() ; m_contexts.IsValidIndex(i) ; i = m_contexts.Next(i)  )
	{
		pEnt->AddContext( m_contexts.GetName(i), m_contexts.GetValue(i), 0 );
	}
}

void CAI_RR_Lifeboat::Reset()
{
	#ifdef DEBUG
	COMPILE_TIME_ASSERT( sizeof(m_sEntityName) > 4 ); // make sure sizeof is of the array and not just a char or char *
	#endif

	m_contexts.Reset();
#ifdef DEBUG
	memset( m_sEntityName+0, 0, sizeof(m_sEntityName) );
#endif
}

static inline CWorld *GetWorld()
{
	CWorld *world = assert_cast< CWorld * >( CBaseEntity::Instance( INDEXENT( 0 ) ) );
	return world;
}


void CAI_RR_Lifeboat::SaveWorldContexts()
{
	CWorld *world = GetWorld();
	if ( world )
	{
		LoadFromEntity( world );
	}
	else
	{
		AssertMsg( false, "Could not save world RR context because the world does not exist." );
	}
}

void CAI_RR_Lifeboat::RestoreWorldContexts()
{
	CWorld *world = GetWorld();
	if ( world )
	{
		WriteToEntity( world );
	}
	else
	{
		AssertMsg( false, "Could not restore world RR context because the world does not exist." );
	}
}