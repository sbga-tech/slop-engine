// TerrorRagdollManager.cpp
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "ragdoll_shared.h"
#include "tier0/vprof.h"
#include "engine/ivdebugoverlay.h"


#if defined( GAME_DLL )		// SERVER
#include "physics_prop_ragdoll.h"
#else						// CLIENT
#include "c_baseanimating.h"
#endif

#ifdef CLIENT_DLL
#include "viewrender.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar g_debug_ragdoll_removal("g_debug_ragdoll_removal", "0", FCVAR_REPLICATED |FCVAR_CHEAT );
ConVar g_ragdoll_max_fps( "g_ragdoll_max_fps", "30", FCVAR_REPLICATED, "Clients with framerates less than this will reduce the ideal number of ragdolls to display" );
ConVar g_ragdoll_min_fps( "g_ragdoll_min_fps", "10", FCVAR_REPLICATED, "Clients with framerates less than this will only show 1 ragdoll of each type" );

#ifdef CLIENT_DLL
#define RAGDOLL_CONVAR_PREFIX "cl_"
#else
#define RAGDOLL_CONVAR_PREFIX "sv_"
#endif

ConVar g_ragdoll_maxcount_gib( RAGDOLL_CONVAR_PREFIX "ragdoll_maxcount_gib",			( !IsX360() ) ? "30" : "5",		FCVAR_DEVELOPMENTONLY, "Clients will only show this many gib ragdolls" );
ConVar g_ragdoll_maxcount_generic(RAGDOLL_CONVAR_PREFIX "ragdoll_maxcount_generic",		( !IsX360() ) ? "45" : "10",	FCVAR_DEVELOPMENTONLY, "Clients will only show this many generic infected ragdolls" );
ConVar g_ragdoll_maxcount_special(RAGDOLL_CONVAR_PREFIX "ragdoll_maxcount_special",		( !IsX360() ) ? "9"	 : "2",		FCVAR_DEVELOPMENTONLY, "Clients will only show this many special ragdolls" );
ConVar g_ragdoll_maxcount_boss(RAGDOLL_CONVAR_PREFIX "ragdoll_maxcount_boss",			"3",							FCVAR_DEVELOPMENTONLY, "Clients will only show this many boss ragdolls" );
ConVar g_ragdoll_maxcount_survivor(RAGDOLL_CONVAR_PREFIX "ragdoll_maxcount_survivor",	"3",							FCVAR_DEVELOPMENTONLY, "Clients will only show this many survivor ragdolls" );

ConVar *g_RagdolMaxByType[] = 
{
	&g_ragdoll_maxcount_gib,
	&g_ragdoll_maxcount_generic,
	&g_ragdoll_maxcount_special,
	&g_ragdoll_maxcount_boss,
	&g_ragdoll_maxcount_survivor,
};

ConVar g_ragdoll_maxcount(RAGDOLL_CONVAR_PREFIX "ragdoll_maxcount", ( !IsX360() ) ? "75" : "8", FCVAR_DEVELOPMENTONLY, "Clients will only show this many ragdolls overall" );

//--------------------------------------------------------------------------------------------------------
CRagdollLRURetirement s_RagdollLRU( "CRagdollLRURetirement" );


//--------------------------------------------------------------------------------------------------------
void CRagdollLRURetirement::LevelInitPreEntity( void )
{
#ifdef CLIENT_DLL
	m_lastRealTime = 0.0f;
	m_lastFPS = 0.0f;
#endif

	m_iMaxRagdolls = -1;
	for ( int i=0; i<RAGDOLL_MAXTYPES; ++i )
		m_LRU[i].RemoveAll();

	m_iRagdollCount = 0;
}


//--------------------------------------------------------------------------------------------------------
bool ShouldRemoveThisRagdoll( CBaseAnimating *pRagdoll )
{
	if ( g_RagdollLVManager.IsLowViolence() )
	{
		return true;
	}

	if (pRagdoll == NULL)
	{
		Msg("ALERT: why is Ragdoll pointer null?");
		return false;
	}

#ifdef CLIENT_DLL
	Vector vMins, vMaxs;

	Assert( pRagdoll->m_pRagdoll != NULL );
	if( pRagdoll->m_pRagdoll == NULL )
		return false;

	Vector origin = pRagdoll->m_pRagdoll->GetRagdollOrigin();
	pRagdoll->m_pRagdoll->GetRagdollBounds( vMins, vMaxs );
	
	Vector vecAbsMins, vecAbsMaxs;
	VectorAdd( vMins, origin, vecAbsMins );
	VectorAdd( vMaxs, origin, vecAbsMaxs );

	if ( FrustumCache()->IsValid() )
	{
		// A ragdoll must be outside both view frustum to retire
		bool bInFrustum = false;
		FOR_EACH_VALID_SPLITSCREEN_PLAYER( iSlot )
		{
			if ( !FrustumCache()->m_Frustums[iSlot].CullBox( vecAbsMins, vecAbsMaxs ) )
			{
				bInFrustum = true;
				break;
			}
		}

		if ( !bInFrustum )
		{
			if ( g_debug_ragdoll_removal.GetBool() )
			{
				debugoverlay->AddBoxOverlay( origin, vMins, vMaxs, QAngle( 0, 0, 0 ), 0, 255, 0, 16, 5 );
				debugoverlay->AddLineOverlay( origin, origin + Vector( 0, 0, 64 ), 0, 255, 0, true, 5 );
			}
			return true;
		}
	}

	/*
	NOTE: Don't think this will work in splitscreen. Not sure how to fix it.
	if( engine->IsBoxInViewCluster( vecAbsMins, vecAbsMaxs ) == false )
	{
		if ( g_debug_ragdoll_removal.GetBool() )
		{
			debugoverlay->AddBoxOverlay( origin, vMins, vMaxs, QAngle( 0, 0, 0 ), 0, 255, 0, 16, 5 );
			debugoverlay->AddLineOverlay( origin, origin + Vector( 0, 0, 64 ), 0, 255, 0, true, 5 );
		}
		return true;
	}
	*/

#else
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();

	if( !UTIL_FindClientInPVS( pRagdoll->edict() ) )
	{
		if ( g_debug_ragdoll_removal.GetBool() )
			NDebugOverlay::Line( pRagdoll->GetAbsOrigin(), pRagdoll->GetAbsOrigin() + Vector( 0, 0, 64 ), 0, 255, 0, true, 5 );

		return true;
	}
	else if( !pPlayer->FInViewCone( pRagdoll ) )
	{
		if ( g_debug_ragdoll_removal.GetBool() )
			NDebugOverlay::Line( pRagdoll->GetAbsOrigin(), pRagdoll->GetAbsOrigin() + Vector( 0, 0, 64 ), 0, 0, 255, true, 5 );

		return true;
	}

#endif

	return false;
}


struct RagdollSortDistance_t
{
	int i;
	float distSq;
};

int RagdollSortDistanceCompare( const RagdollSortDistance_t *pRhs,  const RagdollSortDistance_t *pLhs )
{
	return ( pLhs->distSq - pRhs->distSq );
}


ConVar g_ragdoll_max_remove_per_frame( RAGDOLL_CONVAR_PREFIX "_ragdoll_max_remove_per_frame", "1" );

bool CRagdollLRURetirement::ShouldCapRemoval()
{
	return ( m_iRemovedCount >= g_ragdoll_max_remove_per_frame.GetInt() );
}


void CRagdollLRURetirement::UpdateList( int ragdollListNum, bool bOnlyAsleep, bool bUseGlobalLimit )
{
	VPROF( "CRagdollLRURetirement::UpdateList" );
	// Compress out dead items
	int i, next;

	CUtlLinkedList< CRagdollHandle > &ragdollLRU = m_LRU[ragdollListNum];

	int iMaxRagdollCount = m_iMaxRagdolls;

	// fade them all for the low violence version
	if ( g_RagdollLVManager.IsLowViolence() )
	{
		iMaxRagdollCount = 0;
		bOnlyAsleep = false;
	}
	else if ( iMaxRagdollCount == -1 )
	{
		if ( !bUseGlobalLimit )
		{
			iMaxRagdollCount = g_RagdolMaxByType[ragdollListNum]->GetInt();
		}
		else
		{
			iMaxRagdollCount = g_ragdoll_maxcount.GetInt();
		}
	}

#ifdef CLIENT_DLL
	if ( iMaxRagdollCount > 0 && fabs( 1.0 - m_limitMultiplier ) > .01 )
	{
		if ( ragdollLRU.Count() && g_debug_ragdoll_removal.GetBool() && C_BasePlayer::GetLocalPlayer(0) )
		{
			engine->Con_NPrintf( 10 + ragdollListNum, "ragdoll famerate multiplier is %f (%d -> %d)\n", m_limitMultiplier, iMaxRagdollCount, RoundFloatToInt(iMaxRagdollCount * m_limitMultiplier) );
		}

		iMaxRagdollCount = RoundFloatToInt(iMaxRagdollCount * m_limitMultiplier);
		iMaxRagdollCount = MAX( 1, iMaxRagdollCount );	// ensure we still get 1 ragdoll
	}

#endif

#ifdef CLIENT_DLL
	#define RemoveRagdoll( p ) m_iRagdollCount--; m_iRemovedCount++; (p)->SUB_Remove();
#else
	#define RemoveRagdoll( p ) m_iRagdollCount--; m_iRemovedCount++; (p)->SUB_StartFadeOut( 0 );
#endif

	// Process any ragdoll fader entities
#ifdef CLIENT_DLL
	for ( int iter = ragdollLRU.Head(); iter < ragdollLRU.InvalidIndex(); iter = next )
	{
		next = ragdollLRU.Next(iter);
		CBaseAnimating *pRagdoll = ragdollLRU[iter].Get();

		if ( pRagdoll )
		{
			for ( int i = 0; i < m_FaderList.Count(); )
			{
				if ( m_FaderList[i] )
				{
					m_FaderList[i]->CheckRagdoll( pRagdoll );
					i++;
				}
				else
				{
					m_FaderList.Remove(i);
				}
			}
		}
	}
#endif


	if ( ragdollLRU.Count() <= iMaxRagdollCount )
	{
		return;
	}

	// Purge null ragdolls
	for ( i = ragdollLRU.Head(); i < ragdollLRU.InvalidIndex(); i = next )
	{
		next = ragdollLRU.Next(i);
		CBaseAnimating *pRagdoll = ragdollLRU[i].Get();
		if ( !pRagdoll )
		{
			ragdollLRU.Remove(i);
			m_iRagdollCount--;
		}
	}

	if ( ragdollLRU.Count() <= iMaxRagdollCount )
	{
		return;
	}

	// First, find ragdolls that are good candidates for deletion because they are not
	// visible at all, or are in a culled visibility box
	for ( i = ragdollLRU.Head(); i < ragdollLRU.InvalidIndex(); i = next )
	{
		next = ragdollLRU.Next(i);
		CBaseAnimating *pRagdoll = ragdollLRU[i].Get();

		IPhysicsObject *pObject = pRagdoll->VPhysicsGetObject();
		if (pObject && !pObject->IsAsleep())
		{
			m_iSimulatedRagdollCount++;
		}
		//Found one, we're done.
		if ( ShouldRemoveThisRagdoll( ragdollLRU[i] ) == true )
		{
			RemoveRagdoll( ragdollLRU[ i ] );
			ragdollLRU.Remove(i);
		}

		if ( ragdollLRU.Count() <= iMaxRagdollCount || ShouldCapRemoval() )
		{
			return;
		}
	}

	// If we get here, it means we couldn't find a suitable ragdoll to remove,
	// so just remove the furthest one.
	CUtlVector< CBasePlayer * > vecPlayers;
#ifdef CLIENT_DLL
	// This needs to look at the ragdoll's dist from either split screen player!!!
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer(hh);
		if ( pPlayer )
		{
			vecPlayers.AddToTail( pPlayer );
		}
	}
#else
	CBasePlayer  *pPlayer = engine->IsDedicatedServer() ? NULL : UTIL_GetListenServerHost();
	if ( pPlayer )
	{
		vecPlayers.AddToTail( pPlayer );
	}
#endif

	for ( i = ragdollLRU.Head(); i != ragdollLRU.InvalidIndex(); i = next )
	{
		if ( ragdollLRU.Count() <= iMaxRagdollCount || ShouldCapRemoval() )
			break;

		next = ragdollLRU.Next(i);

		CBaseAnimating *pRagdoll = ragdollLRU[i].Get();

		//Just ignore it until we're done burning/dissolving.
		IPhysicsObject *pObject = pRagdoll->VPhysicsGetObject();
		if ( bOnlyAsleep && (pRagdoll->GetEffectEntity() || ( pObject && !pObject->IsAsleep()) ) )
			continue;

		RemoveRagdoll( ragdollLRU[ i ] );
		ragdollLRU.Remove(i);
	}
}


//--------------------------------------------------------------------------------------------------------
void CRagdollLRURetirement::Update( float frametime )
{
	VPROF( "CRagdollLRURetirement::Update" );

#ifdef CLIENT_DLL
	// Cache off view directions for gross cull of ragdolls on creation
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( iSlot )
	{
		const CViewSetup *pPlayerView = view->GetPlayerViewSetup( iSlot );
		AngleVectors( pPlayerView->angles, &m_vecViewPlane[ iSlot ].normal );

		// NOTE: Adding extra slop to handle the case where the player is running backward
		m_vecViewPlane[ iSlot ].dist = DotProduct( m_vecViewPlane[ iSlot ].normal, pPlayerView->origin ) - 24.0f;
	}

	float realFrameTime = gpGlobals->realtime - m_lastRealTime;
	float curFPS;
	if ( realFrameTime > 0.0f )
	{
		curFPS = 1/realFrameTime;
	}
	else
	{
		curFPS = 60.0f;
	}
	m_lastRealTime = gpGlobals->realtime;

	if ( m_lastFPS > 23.0f && curFPS < 15.0  )
	{
		// Ignore spikes
		m_limitMultiplier = 1.0f;
		m_lastFPS = curFPS;
	}
	else
	{
		m_lastFPS = curFPS;

#ifndef _DEBUG
		float BestFramerate = g_ragdoll_max_fps.GetFloat();
		float WorstFramerate = g_ragdoll_min_fps.GetFloat();
		float lastFramerate = clamp( m_lastFPS, WorstFramerate, BestFramerate );
		if ( lastFramerate != BestFramerate )
		{
			float curMultiplier = 1.0f - ( ( ( BestFramerate - lastFramerate ) / ( BestFramerate - WorstFramerate ) ) );
			if ( curMultiplier > m_limitMultiplier)
			{
				m_limitMultiplier = curMultiplier;
			}
			else
			{
				// Soften descent
				m_limitMultiplier = ( m_limitMultiplier + curMultiplier ) / 2.0;
			}
		}
		else
#endif
		{
			m_limitMultiplier = 1.0f;
		}
	}
#endif

	int i;

	m_iSimulatedRagdollCount = 0;
	m_iRemovedCount = 0;
	for ( i=0; i<RAGDOLL_MAXTYPES; ++i )
	{
		UpdateList( i );
	}

	int iMaxGlobal = ( m_iMaxRagdolls >= 0 ) ? m_iMaxRagdolls : g_ragdoll_maxcount.GetInt();
#ifdef CLIENT_DLL
	if ( fabs( 1.0 - m_limitMultiplier ) > .01 )
	{
		iMaxGlobal = RoundFloatToInt( iMaxGlobal * m_limitMultiplier );
	}
#endif
	if ( m_iRagdollCount > iMaxGlobal )
	{
		m_iSimulatedRagdollCount = 0;
		for ( i=0; i<RAGDOLL_MAXTYPES; ++i )
		{
			UpdateList( i, false );
		}

		if ( m_iRagdollCount > iMaxGlobal )
		{
			m_iSimulatedRagdollCount = 0;
			for ( i=0; i<RAGDOLL_MAXTYPES; ++i )
			{
				UpdateList( i, false, true );
			}
		}
	}

#ifdef _DEBUG
	int iRagdollCount = 0;
	for ( i=0; i<RAGDOLL_MAXTYPES; ++i )
	{
		iRagdollCount += m_LRU[i].Count();
	}
	Assert( iRagdollCount == m_iRagdollCount );
#endif

	if ( g_debug_ragdoll_removal.GetBool() )
	{
#ifdef CLIENT_DLL
		int line = 20;
#else
		int line = 30;
#endif

		if ( !IsX360() || m_iRemovedCount )
		{
			engine->Con_NPrintf( line++, "%d simulated\n", m_iSimulatedRagdollCount );
			engine->Con_NPrintf( line++, "%d total\n", m_iRagdollCount );
			engine->Con_NPrintf( line++, "%d removed\n", m_iRemovedCount );
			for ( int i=0; i<RAGDOLL_MAXTYPES; ++i )
			{
				int count = m_LRU[i].Count();
				engine->Con_NPrintf( line++, "%d\n", count );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
//This is pretty hacky, it's only called on the server so it just calls the update method.
void CRagdollLRURetirement::FrameUpdatePostEntityThink( void )
{
	Update( 0 );
}


bool CRagdollLRURetirement::ShouldSuppressRagdollCreation( CBaseAnimating *pAnim, RagdollType ragdollType )
{
#ifdef CLIENT_DLL
	int iMaxGlobal = ( m_iMaxRagdolls >= 0 ) ? m_iMaxRagdolls : g_ragdoll_maxcount.GetInt();
	if ( fabs( 1.0 - m_limitMultiplier ) > .01 )
	{
		iMaxGlobal = RoundFloatToInt( iMaxGlobal * m_limitMultiplier );
	}
	if ( m_iRagdollCount + 1 < iMaxGlobal )
		return false;

	// A ragdoll must be outside both view frustum to retire
	// NOTE: Ragdolls are created during OnDataChanged, which is before
	// the point at which we know view frusta this frame. Let's use a plane
	// through the last frame's view point in the direction of the view.
	// NOTE: This may produce issues if the players are moving backward.
	bool bInFrustum = false;
	Vector vecMins, vecMaxs;
	pAnim->GetRenderBounds( vecMins, vecMaxs );
	const matrix3x4_t &renderToWorld = pAnim->RenderableToWorldTransform();
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( iSlot )
	{
		cplane_t testPlane;
		MatrixITransformPlane( renderToWorld, m_vecViewPlane[iSlot], testPlane );
		testPlane.type = 3;
		testPlane.signbits = SignbitsForPlane( &testPlane );
		if ( BoxOnPlaneSide( vecMins, vecMaxs, &testPlane ) != 2 ) 
		{
			bInFrustum = true;
			break;
		}
	}

	return !bInFrustum;
#else
	return false;
#endif
}


//--------------------------------------------------------------------------------------------------------
// Move it to the top of the LRU
void CRagdollLRURetirement::MoveToTopOfLRU( CBaseAnimating *pRagdoll, RagdollType ragdollType )
{
	bool bFound = false;
	CRagdollList &ragdollLRU = m_LRU[ragdollType];
					 
	for ( int i = ragdollLRU.Head(); i < ragdollLRU.InvalidIndex(); i = ragdollLRU.Next(i) )
	{
		if ( ragdollLRU[i].Get() == pRagdoll )
		{
			ragdollLRU.Remove(i);
			bFound = true;
			break;
		}
	}

	if ( !bFound )
	{
		m_iRagdollCount++;
	}
	ragdollLRU.AddToTail( pRagdoll );	
}


//--------------------------------------------------------------------------------------------------------




//--------------------------------------------------------------------------------------------------------
void CRagdollLRURetirement::AddFader( CFuncRagdollFader *pEnt )
{
	if ( !m_FaderList.HasElement( pEnt ) )
	{
		m_FaderList.AddToTail( pEnt );
	}
}	

//--------------------------------------------------------------------------------------------------------

void CRagdollLRURetirement::RemoveFader( CFuncRagdollFader *pEnt )
{
	m_FaderList.FindAndRemove( pEnt );
}



//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
// CFuncRagdollFader
//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------



IMPLEMENT_NETWORKCLASS_ALIASED( FuncRagdollFader, DT_FuncRagdollFader );

BEGIN_NETWORK_TABLE( CFuncRagdollFader, DT_FuncRagdollFader )
#if defined( GAME_DLL )
SendPropBool( SENDINFO( m_bDisabled ) ),
#else
RecvPropBool( RECVINFO( m_bDisabled ) ),
#endif
END_NETWORK_TABLE()

LINK_ENTITY_TO_CLASS( func_ragdoll_fader, CFuncRagdollFader );




BEGIN_DATADESC( CFuncRagdollFader )

DEFINE_KEYFIELD( m_bDisabled, FIELD_BOOLEAN,	"StartDisabled" ),

#if defined( GAME_DLL )
DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputEnable ),
DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputDisable ),
#endif

END_DATADESC()




//--------------------------------------------------------------------------------------------------------
// Constructor
//--------------------------------------------------------------------------------------------------------
CFuncRagdollFader::CFuncRagdollFader() : BaseClass()
{
	AddEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );
	m_bDisabled = false;
}

//--------------------------------------------------------------------------------------------------------
// Destructor
//--------------------------------------------------------------------------------------------------------
CFuncRagdollFader::~CFuncRagdollFader()
{
}

//--------------------------------------------------------------------------------------------------------
// Spawn
//--------------------------------------------------------------------------------------------------------
void CFuncRagdollFader::Spawn()
{
	BaseClass::Spawn();

	SetSolid( SOLID_BSP );	
	//SetSolid( SOLID_VPHYSICS );	

	AddSolidFlags( FSOLID_NOT_SOLID );
	if (m_bDisabled)
	{
		RemoveSolidFlags( FSOLID_TRIGGER | FSOLID_TRIGGER_TOUCH_DEBRIS );	
	}
	else
	{
		AddSolidFlags( FSOLID_TRIGGER | FSOLID_TRIGGER_TOUCH_DEBRIS );	
	}

	SetMoveType( MOVETYPE_NONE );
	AddEffects( EF_NODRAW );

#if defined( GAME_DLL )		// SERVER	
	SetModel( STRING( GetModelName() ) );    // set size and link into world
	SetTransmitState( FL_EDICT_PVSCHECK );
#endif
}


//--------------------------------------------------------------------------------------------------------
// Cleanup
//--------------------------------------------------------------------------------------------------------
void CFuncRagdollFader::UpdateOnRemove( void )
{
#if defined( GAME_DLL )		// SERVER
	if ( VPhysicsGetObject())
	{
		VPhysicsGetObject()->RemoveTrigger();
	}
#endif

	s_RagdollLRU.RemoveFader( this );

	BaseClass::UpdateOnRemove();
}



//--------------------------------------------------------------------------------------------------------
// CheckRagdoll
// Used to determine if an entity can be faded, checks for overlap
//--------------------------------------------------------------------------------------------------------
void CFuncRagdollFader::CheckRagdoll( CBaseAnimating *pEntity )
{
	Assert( pEntity );
	Assert( pEntity->GetCollideable() );
	Assert( this->GetCollideable() );

	if ( m_bDisabled )
		return;

	if ( !pEntity || !pEntity->GetCollideable() )
		return;

	if ( !GetCollideable() )
		return;		

	ICollideable *pTriggerCollideable = GetCollideable();
	ICollideable * pCollide = pEntity->GetCollideable();

	Vector vecStart = pCollide->GetCollisionOrigin();
	Vector vecMins, vecMaxs;

	if ( pCollide->GetSolid() == SOLID_BBOX )
	{
		vecMins = pCollide->OBBMins();
		vecMaxs = pCollide->OBBMaxs();
	}
	else
	{		
		pCollide->WorldSpaceSurroundingBounds( &vecMins, &vecMaxs );
		vecMins -= vecStart;
		vecMaxs -= vecStart;
	}

	Ray_t Ray;
	Ray.Init( vecStart, vecStart, vecMins, vecMaxs );	

	/*
	Vector vecTriggerMins, vecTriggerMaxs;
	pTriggerCollideable->WorldSpaceTriggerBounds( &vecTriggerMins, &vecTriggerMaxs ); 	
	if ( IsBoxIntersectingRay( vecTriggerMins, vecTriggerMaxs, Ray ) )
	{
	FadeRagdoll( pEntity );
	}
	NDebugOverlay::Box( vecStart, vecMins, vecMaxs, 255, 0, 0, 128, 0.1f );
	NDebugOverlay::Box( vecStart, vecTriggerMins, vecTriggerMaxs, 255, 130, 0, 128, 0.1f );
	*/

	trace_t trace;
	enginetrace->ClipRayToCollideable( Ray, MASK_SOLID, pTriggerCollideable, &trace );
	if ( trace.contents & MASK_SOLID )
	{
		FadeRagdoll( pEntity );
	}

}


//--------------------------------------------------------------------------------------------------------
// FadeRagdoll
//--------------------------------------------------------------------------------------------------------
void CFuncRagdollFader::FadeRagdoll( CBaseEntity *pEntity )
{
#if defined( GAME_DLL )		// SERVER

	if ( CRagdollProp *pRagdoll = dynamic_cast<CRagdollProp*>(pEntity) )
	{
		pRagdoll->FadeOut();
	}

#else	

	if ( C_ClientRagdoll *pRagdoll = dynamic_cast<C_ClientRagdoll*>(pEntity) )
	{
		//pRagdoll->FadeOut();
		pRagdoll->SUB_Remove();
	}

#endif
}



//--------------------------------------------------------------------------------------------------------
// Enable
//--------------------------------------------------------------------------------------------------------
void CFuncRagdollFader::Enable( void )
{
	m_bDisabled = false;

#if defined( GAME_DLL )		// SERVER
	if ( VPhysicsGetObject())
	{
		VPhysicsGetObject()->EnableCollisions( true );
	}

	if (!IsSolidFlagSet( FSOLID_TRIGGER ))
	{
		AddSolidFlags( FSOLID_TRIGGER | FSOLID_TRIGGER_TOUCH_DEBRIS ); 
		PhysicsTouchTriggers();
	}
#endif

#if defined( CLIENT_DLL )
	s_RagdollLRU.AddFader( this );
#endif
}


//--------------------------------------------------------------------------------------------------------
// Disable
//--------------------------------------------------------------------------------------------------------
void CFuncRagdollFader::Disable( void )
{
	m_bDisabled = true;

#if defined( GAME_DLL )		// SERVER
	if ( VPhysicsGetObject())
	{
		VPhysicsGetObject()->EnableCollisions( false );
	}

	if (IsSolidFlagSet(FSOLID_TRIGGER))
	{
		RemoveSolidFlags( FSOLID_TRIGGER | FSOLID_TRIGGER_TOUCH_DEBRIS ); 
		PhysicsTouchTriggers();
	}
#endif

#if defined( CLIENT_DLL )
	s_RagdollLRU.RemoveFader( this );
#endif
}


#if defined( GAME_DLL )

//--------------------------------------------------------------------------------------------------------
// StartTouch
//--------------------------------------------------------------------------------------------------------
void CFuncRagdollFader::StartTouch( CBaseEntity *pOther )
{
	if ( !m_bDisabled )
	{
		FadeRagdoll( pOther );
	}


	BaseClass::StartTouch(pOther);
}
//--------------------------------------------------------------------------------------------------------
// InputEnable
//--------------------------------------------------------------------------------------------------------
void CFuncRagdollFader::InputEnable( inputdata_t &inputdata )
{
	Enable();
}

//--------------------------------------------------------------------------------------------------------
// InputDisable
//--------------------------------------------------------------------------------------------------------
void CFuncRagdollFader::InputDisable( inputdata_t &inputdata )
{
	Disable();
}

#endif // #if defined( GAME_DLL )



#if defined( CLIENT_DLL )

//--------------------------------------------------------------------------------------------------------
// PostDataUpdate
// This event is triggered during the simulation phase if an entity's data has changed
//--------------------------------------------------------------------------------------------------------
void CFuncRagdollFader::PostDataUpdate( DataUpdateType_t updateType )
{
	if ( m_bDisabled )
	{
		s_RagdollLRU.RemoveFader( this );
	}
	else
	{
		s_RagdollLRU.AddFader( this );
	}

	BaseClass::PostDataUpdate( updateType );
}

#endif // #if defined( CLIENT_DLL )

