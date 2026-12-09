//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//===========================================================================//

#include "cbase.h"
#include "mathlib/vmatrix.h"
#include "ragdoll_shared.h"
#include "ragdoll.h"
#include "bone_setup.h"
#include "materialsystem/imesh.h"
#include "engine/ivmodelinfo.h"
//#include "iviewrender.h"
#include "tier0/vprof.h"
//#include "view.h"
#include "physics_saverestore.h"
#include "vphysics/constraints.h"
#include "tier1/miniprofiler_hash.h"
//#include "clientalphaproperty.h"
#ifdef CLIENT_DLL
#include "physics.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar phys_ragdoll_force_magnitude ( "phys_ragdoll_force_magnitude", "0.3", FCVAR_REPLICATED );

#ifdef _DEBUG
extern ConVar r_FadeProps;
#endif

extern ConVar r_sequence_debug;

uint CRagdoll::s_globalCount = 0;


CRagdoll::CRagdoll()
{
	m_ragdoll.listCount = 0;
	m_vecLastOrigin.Init();
	m_flLastOriginChangeTime = - 1.0f;
	m_flAwakeTime = -1.0f;
	m_lastUpdate = -FLT_MAX;
}

#define DEFINE_RAGDOLL_ELEMENT( i ) \
	DEFINE_FIELD( m_ragdoll.list[i].originParentSpace, FIELD_VECTOR ), \
	DEFINE_PHYSPTR( m_ragdoll.list[i].pObject ), \
	DEFINE_PHYSPTR( m_ragdoll.list[i].pConstraint ), \
	DEFINE_FIELD( m_ragdoll.list[i].parentIndex, FIELD_INTEGER )

BEGIN_SIMPLE_DATADESC( CRagdoll )

	DEFINE_AUTO_ARRAY( m_ragdoll.boneIndex,	FIELD_INTEGER ),
	DEFINE_FIELD( m_ragdoll.listCount, FIELD_INTEGER ),
	DEFINE_FIELD( m_ragdoll.allowStretch, FIELD_BOOLEAN ),
	DEFINE_PHYSPTR( m_ragdoll.pGroup ),

	DEFINE_RAGDOLL_ELEMENT( 0 ),
	DEFINE_RAGDOLL_ELEMENT( 1 ),
	DEFINE_RAGDOLL_ELEMENT( 2 ),
	DEFINE_RAGDOLL_ELEMENT( 3 ),
	DEFINE_RAGDOLL_ELEMENT( 4 ),
	DEFINE_RAGDOLL_ELEMENT( 5 ),
	DEFINE_RAGDOLL_ELEMENT( 6 ),
	DEFINE_RAGDOLL_ELEMENT( 7 ),
	DEFINE_RAGDOLL_ELEMENT( 8 ),
	DEFINE_RAGDOLL_ELEMENT( 9 ),
	DEFINE_RAGDOLL_ELEMENT( 10 ),
	DEFINE_RAGDOLL_ELEMENT( 11 ),
	DEFINE_RAGDOLL_ELEMENT( 12 ),
	DEFINE_RAGDOLL_ELEMENT( 13 ),
	DEFINE_RAGDOLL_ELEMENT( 14 ),
	DEFINE_RAGDOLL_ELEMENT( 15 ),
	DEFINE_RAGDOLL_ELEMENT( 16 ),
	DEFINE_RAGDOLL_ELEMENT( 17 ),
	DEFINE_RAGDOLL_ELEMENT( 18 ),
	DEFINE_RAGDOLL_ELEMENT( 19 ),
	DEFINE_RAGDOLL_ELEMENT( 20 ),
	DEFINE_RAGDOLL_ELEMENT( 21 ),
	DEFINE_RAGDOLL_ELEMENT( 22 ),
	DEFINE_RAGDOLL_ELEMENT( 23 ),

END_DATADESC()

IPhysicsObject *CRagdoll::GetElement( int elementNum )
{ 
	return m_ragdoll.list[elementNum].pObject;
}

void CRagdoll::BuildRagdollBounds( CBaseEntity *ent )
{
	Vector mins, maxs, size;
	modelinfo->GetModelBounds( ent->GetModel(), mins, maxs );
	size = (maxs - mins) * 0.5;
	float radius = size.Length();

	m_mins.Init(-radius,-radius,-radius);
	m_maxs.Init(radius,radius,radius);
}

ConVar ragdoll_self_collision( "ragdoll_self_collision", IsX360() ? "0" : "1", FCVAR_DEVELOPMENTONLY | FCVAR_REPLICATED );
ConVar ragdoll_collide( "ragdoll_collide", "0", FCVAR_DEVELOPMENTONLY | FCVAR_REPLICATED );

void CRagdoll::Init( 
	CBaseEntity *ent, 
	CBaseEntity *pOwner,
	CStudioHdr *pstudiohdr, 
	const Vector &forceVector, 
	int forceBone, 
	const matrix3x4_t *pDeltaBones0, 
	const matrix3x4_t *pDeltaBones1, 
	const matrix3x4_t *pCurrentBonePosition, 
	float dt,
	float flScale )
{
	ragdollparams_t params;
	params.pGameData = static_cast<void *>( ent );
	params.modelIndex = ent->GetModelIndex();
	params.pCollide = modelinfo->GetVCollide( params.modelIndex );

	if ( !params.pCollide )
	{
		return;
	}

	params.pStudioHdr = pstudiohdr;
	params.forceVector = forceVector * phys_ragdoll_force_magnitude.GetFloat();
	params.forceBoneIndex = forceBone;
	params.forcePosition.Init();
	params.pCurrentBones = pCurrentBonePosition;
	params.jointFrictionScale = 1.0;
	params.allowStretch = false;

	if ( !RagdollCreate( m_ragdoll, params, physenv ) )
	{
		DevWarning("Failed to create ragdoll for %s\n", params.pStudioHdr->name() );
		return;
	}

	ent->VPhysicsSetObject( NULL );
	ent->VPhysicsSetObject( m_ragdoll.list[0].pObject );
	// Mark the ragdoll as debris.
	ent->SetCollisionGroup( COLLISION_GROUP_DEBRIS );
	// forcibly disable ragdoll self collisions on the client in L4D / x360 to save perf
#if TERROR
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		m_ragdoll.list[i].pObject->SetUseAlternateGravity(true);
		if ( !ragdoll_self_collision.GetBool() && !ragdoll_collide.GetBool() )
		{
			PhysSetGameFlags(m_ragdoll.list[i].pObject, FVPHYSICS_NO_SELF_COLLISIONS);
			m_ragdoll.list[i].pObject->SetCollisionHints(COLLISION_HINT_DEBRIS);
		}
	}
#endif

	RagdollApplyAnimationAsVelocity( m_ragdoll, pDeltaBones0, pDeltaBones1, dt );
#ifdef CLIENT_DLL
	class CCallQueue *pQueue = g_pThreadedPreSimulation;
#else
	class CCallQueue *pQueue = NULL;
#endif

	RagdollActivate( m_ragdoll, params.pCollide, ent->GetModelIndex(), pQueue );
	m_ragdoll.list[0].pObject->GetPosition( &m_origin, 0 );

	// It's moving now...
	m_flLastOriginChangeTime = physenv->GetSimulationTime();
	m_flAwakeTime = physenv->GetSimulationTime();

	// So traces hit it.
	ent->AddEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );

	if ( !m_ragdoll.listCount )
		return;

	BuildRagdollBounds( ent );

	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		g_pPhysSaveRestoreManager->AssociateModel( m_ragdoll.list[i].pObject, ent->GetModelIndex() );
	}

#if RAGDOLL_VISUALIZE
	memcpy( m_savedBone1, &pDeltaBones0[0], sizeof(matrix3x4_t) * pstudiohdr->numbones() );
	memcpy( m_savedBone2, &pDeltaBones1[0], sizeof(matrix3x4_t) * pstudiohdr->numbones() );
	memcpy( m_savedBone3, &pCurrentBonePosition[0], sizeof(matrix3x4_t) * pstudiohdr->numbones() );
#endif

	if(m_ragdoll.listCount)
		++s_globalCount;
}


//ConVar disable_collision_before_deleting_ragdoll("disable_collision_before_deleting_ragdoll", "1" );

CRagdoll::~CRagdoll( void )
{
	//MINI_PROFILE("~CRagdoll");
	//VPROF_BUDGET( "CRagdoll:Destructor", VPROF_BUDGETGROUP_PHYSICS );
	
	if(m_ragdoll.listCount)
		++s_globalCount;
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		IPhysicsObject *pObject = m_ragdoll.list[i].pObject;
		if ( pObject )
		{
			g_pPhysSaveRestoreManager->ForgetModel( m_ragdoll.list[i].pObject );
			// Disable collision on all ragdoll parts before calling RagdollDestroy
			// (which might cause touch callbacks on the ragdoll otherwise, which is
			// very bad for a half deleted ragdoll).
			//if( disable_collision_before_deleting_ragdoll.GetBool() )
			{
				pObject->EnableCollisions( false );
			}
		}
	}

	RagdollDestroy( m_ragdoll );
}


void CRagdoll::RagdollBone( CBaseEntity *ent, const mstudiobone_t *pbones, int boneCount, bool *boneSimulated, CBoneAccessor &pBoneToWorld )
{
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		if ( RagdollGetBoneMatrix( m_ragdoll, pBoneToWorld, i ) )
		{
			boneSimulated[m_ragdoll.boneIndex[i]] = true;
		}
	}
}

const Vector &CRagdoll::GetRagdollOrigin( )
{
	return m_origin;
}

void CRagdoll::GetRagdollBounds( Vector &theMins, Vector &theMaxs )
{
	theMins = m_mins;
	theMaxs = m_maxs;
}

bool CRagdoll::VPhysicsUpdate( IPhysicsObject *pPhysics )
{
	if ( m_lastUpdate == gpGlobals->curtime )
		return false;

	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		m_ragdoll.list[i].pObject->GetPositionMatrix( &m_ragdoll.list[i].m_xform );
	}
	
	m_ragdoll.list[0].GetPosition( m_origin );
	m_lastUpdate = gpGlobals->curtime;

	Vector origin = GetRagdollOrigin();
	RagdollComputeApproximateBbox( m_ragdoll, origin, m_mins, m_maxs );
	m_mins -= origin;
	m_maxs -= origin;
	bool bWasAsleep = m_allAsleep;
	m_allAsleep = RagdollIsAsleep( m_ragdoll );

	if ( !m_allAsleep )
	{
		if ( m_ragdoll.pGroup->IsInErrorState() )
		{
			CBaseEntity *pEntity = static_cast<CBaseEntity *>(m_ragdoll.list[0].pObject->GetGameData());
			RagdollSolveSeparation( m_ragdoll, pEntity );
		}
		// See if we should go to sleep...
		if ( bWasAsleep )
		{
			ResetRagdollSleepAfterTime();
		}
		else
		{
			CheckSettleStationaryRagdoll();
		}
	}
	return true;
}

bool CRagdoll::SolvePenetrations(IPhysicsObject *pObj0, IPhysicsObject *pObj1)
{
	//IPhysicsConstraintGroup *pGroup = GetConstraintGroup();
	if ( m_ragdoll.pGroup )
	{
		m_ragdoll.pGroup->SolvePenetration( pObj0, pObj1 );
		return false;
	}
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CRagdoll::PhysForceRagdollToSleep()
{
	IPhysicsObject *pList[32];
	Vector vel;
	AngularImpulse angVel;
	vel.Init();
	angVel.Init();
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		if ( m_ragdoll.list[i].pObject )
		{
			m_ragdoll.list[i].pObject->SetVelocity( &vel, &angVel );
			pList[i] = m_ragdoll.list[i].pObject;
		}
	}
	physenv->ForceObjectsToSleep(pList, m_ragdoll.listCount);
}

#define RAGDOLL_SLEEP_TOLERANCE	1.0f
static ConVar ragdoll_sleepaftertime( "ragdoll_sleepaftertime", "5", FCVAR_REPLICATED, "After this many seconds of being basically stationary, the ragdoll will go to sleep." );

void CRagdoll::CheckSettleStationaryRagdoll()
{
	float dt = physenv->GetSimulationTime() - m_flAwakeTime;
	float tolerance = clamp( (RAGDOLL_SLEEP_TOLERANCE * dt), RAGDOLL_SLEEP_TOLERANCE, (RAGDOLL_SLEEP_TOLERANCE * 10) );

	Vector delta = GetRagdollOrigin() - m_vecLastOrigin;
	for ( int i = 0; i < 3; ++i )
	{
		// It's still moving...
		if ( fabs( delta[ i ] ) > tolerance )
		{
			m_flLastOriginChangeTime = physenv->GetSimulationTime();
			m_vecLastOrigin = GetRagdollOrigin();
			//Msg( "%d [%p] Still moving (tolerance is %f, dt is %f)\n", gpGlobals->tickcount, this, tolerance, dt );
			return;
		}
	}

	//Msg( "%d [%p] Settling - tolerance is %f, delta is %f %f %f\n", gpGlobals->tickcount, this, tolerance, delta.x, delta.y, delta.z );

	// It has stopped moving, see if it
	dt = physenv->GetSimulationTime() - m_flLastOriginChangeTime;
	if ( dt < ragdoll_sleepaftertime.GetFloat() )
		return;

	//Msg( "%d [%p] FORCE SLEEP\n",gpGlobals->tickcount, this );

	// Force it to go to sleep
	PhysForceRagdollToSleep();
	m_allAsleep = true;
}

void CRagdoll::ResetRagdollSleepAfterTime( void )
{
	m_flLastOriginChangeTime = physenv->GetSimulationTime();
	m_flAwakeTime = physenv->GetSimulationTime();
}

void CRagdoll::DrawWireframe()
{
#ifdef CLIENT_DLL
	IMaterial *pWireframe = materials->FindMaterial("debug/debugwireframevertexcolor", TEXTURE_GROUP_OTHER);

	int i;
	matrix3x4_t matrix;
	for ( i = 0; i < m_ragdoll.listCount; i++ )
	{
		static color32 debugColor = {0,255,255,0};

		// draw the actual physics positions, not the cleaned up animation position
		m_ragdoll.list[i].pObject->GetPositionMatrix( &matrix );
		const CPhysCollide *pCollide = m_ragdoll.list[i].pObject->GetCollide();
		engine->DebugDrawPhysCollide( pCollide, pWireframe, matrix, debugColor );
	}

#if RAGDOLL_VISUALIZE
	for ( i = 0; i < m_ragdoll.listCount; i++ )
	{
		static color32 debugColor = {255,0,0,0};

		const CPhysCollide *pCollide = m_ragdoll.list[i].pObject->GetCollide();
		engine->DebugDrawPhysCollide( pCollide, pWireframe, m_savedBone1[m_ragdoll.boneIndex[i]], debugColor );
	}
	for ( i = 0; i < m_ragdoll.listCount; i++ )
	{
		static color32 debugColor = {0,255,0,0};

		const CPhysCollide *pCollide = m_ragdoll.list[i].pObject->GetCollide();
		engine->DebugDrawPhysCollide( pCollide, pWireframe, m_savedBone2[m_ragdoll.boneIndex[i]], debugColor );
	}

	for ( i = 0; i < m_ragdoll.listCount; i++ )
	{
		static color32 debugColor = {0,0,255,0};

		const CPhysCollide *pCollide = m_ragdoll.list[i].pObject->GetCollide();
		engine->DebugDrawPhysCollide( pCollide, pWireframe, m_savedBone3[m_ragdoll.boneIndex[i]], debugColor );
	}
#endif
#endif
}



IRagdoll *CreateRagdoll()
{
	return new CRagdoll;
}


