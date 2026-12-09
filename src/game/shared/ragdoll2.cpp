//===== Copyright c 1996-2008, Valve Corporation, All rights reserved. ======//
//
// Purpose: Implementation of the physics2 IRagdoll
//
// $NoKeywords: $
//===========================================================================//

#include "cbase.h"
#include "mathlib/vmatrix.h"
#include "ragdoll2.h"
#include "bone_setup.h"
#include "materialsystem/imesh.h"
#include "engine/ivmodelinfo.h"
//#include "iviewrender.h"
#include "tier0/vprof.h"
//#include "view.h"
#include "physics_saverestore.h"
#include "vphysics/constraints.h"
//#include "clientalphaproperty.h"
#include "phzfile.h"
#include "vcollide2.h"
#include "vphysics2_interface_flags.h"
#include "vphysics2_interface.h"

#ifdef CLIENT_DLL
#include "terror/zombiebot/clientinfected.h"
#endif

#include "bone_setup.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


BEGIN_SIMPLE_DATADESC( CRagdoll2 )
DEFINE_FIELD( m_lastUpdate, FIELD_FLOAT ),
END_DATADESC()


ConVar g_cv_phys2_ragdoll_log( "phys2_ragdoll_log", "0", FCVAR_REPLICATED );
ConVar phys2_ragdoll_velocity( "phys2_ragdoll_velocity", "1", FCVAR_REPLICATED ); // ragdoll velocity computation doesn't produce correct results , if taken directly as in old system
ConVar g_cv_phys2_freeze_ragdolls( "g_cv_phys2_freeze_ragdolls", "0", FCVAR_REPLICATED );
ConVar phys2_ragdoll_create_constraints( "phys2_ragdoll_create_constraints", "1", FCVAR_REPLICATED );
uint CRagdoll2::s_globalCount = 0;
class IPhysics2Collection *CRagdoll2::s_pRecorder = NULL;

// Ipion has this magnitude at 0.3, but it means impulse there
// here it means velocity. The mass of a ragdoll is 100 kg. Therefore, AddHit(100) in old system will result is velocity force * magnitude / totalMass (100 * 0.3 / 100 = 0.3 m/s)
// in the new system it'll be force * magnitude (100 * 0.003 = 0.3 m/s) 
ConVar phys2_ragdoll_force_magnitude ( "phys2_ragdoll_force_magnitude", "5", FCVAR_REPLICATED ); // 3-5 results in ~10-15 m/s linear speed from pipe bomb explosion for ragdolls
ConVar phys2_ragdoll_torque_magnitude ( "phys2_ragdoll_torque_magnitude", "0.03", FCVAR_REPLICATED ); // 0.03 results in ~30 rad/s angular speeds for body parts

CRagdoll2::CRagdoll2()
{
	m_lastUpdate = -FLT_MAX;
	m_ragdoll.listCount = 0;
	m_nCollisionGroup = PHYSICS2_COLLISION_GROUP_WORLD;
}

void CRagdoll2::Init( CBaseEntity *ent,
					  CBaseEntity *pSpawner,
                      CStudioHdr *pstudiohdr,
                      const Vector &vecForce,
                      int forceBone,
                      const matrix3x4_t *pDeltaBones0,
                      const matrix3x4_t *pDeltaBones1,
                      const matrix3x4_t *pCurrentBonePosition,
                      float boneDt,
                      float flScale )
{
	m_maskBones = 0;
	COMPILE_TIME_ASSERT( sizeof( m_maskBones )*8 >= RAGDOLL_MAX_ELEMENTS );
	m_pSyncCreator = NULL;
	m_flCreationTime = gpGlobals->curtime;
	m_flScale = flScale;
	ragdollparams_t params;
	params.pGameData = static_cast<void *>( ent );
	params.modelIndex = ent->GetModelIndex();
	params.pCollide = modelinfo->GetVCollide( params.modelIndex );

	if ( !params.pCollide )
	{
		return;
	}

	params.pStudioHdr = pstudiohdr;
	params.forceVector = vecForce;
	params.forceBoneIndex = forceBone;
	params.forcePosition.Init();
	params.pCurrentBones = pCurrentBonePosition;
	params.jointFrictionScale = 1.0;
	params.allowStretch = false;

//	m_pOwnerInfected = ent->MyInfectedPointer();
//	m_nActiveWound = m_pOwnerInfected ? m_pOwnerInfected->GetActiveWound() : -1;

	C_Infected *pSpawnerInfected = NULL;
#ifdef CLIENT_DLL
	if( pSpawner )
	{
		pSpawnerInfected = pSpawner->MyInfectedPointer();
	}
#endif

	Create( params, pSpawnerInfected );

	GetRagdollOrigin( );

	ApplyAnimationVelocity( pDeltaBones0, pDeltaBones1, boneDt );

	// It's moving now...
	m_flAwakeTime = m_flLastOriginChangeTime = g_pPhys2World->GetSimulationTime();

	ent->VPhysicsSetObject( NULL );
	ent->VPhysicsSetObject( m_ragdoll.list[0].pObject );
	// Mark the ragdoll as debris.
	ent->SetCollisionGroup( COLLISION_GROUP_DEBRIS );
	// So traces hit it.
	ent->AddEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );
	ent->CollisionProp()->SetAutoCollisionGroup( false );

	if ( !m_ragdoll.listCount && !m_pSyncCreator )
		return;
		
	g_pPhys2World->RegisterSimulateListener( this );

	BuildRagdollBounds( ent );
	/*
		for ( int i = 0; i < m_ragdoll.listCount; i++ )
		{
			g_pPhysSaveRestoreManager->AssociateModel( m_ragdoll.list[i].pObject, ent->GetModelIndex() );
		}
	*/

	m_nDebugId = ++s_globalCount;
}




void CRagdoll2::ApplyAnimationVelocity( const matrix3x4_t *pPrevBones, const matrix3x4_t *pCurrentBones, float dt )
{
	if ( phys2_ragdoll_velocity.GetBool() )
	{
		CUtlVector<AddVel_t> arrAngVel;
		arrAngVel.EnsureCount( m_ragdoll.listCount );
		for ( int i = 0; i < m_ragdoll.listCount; i++ )
		{
			if ( m_maskBones & (1 << i) )
			{
				Vector velocity;
				AngularImpulse angVel;
				int boneIndex = m_ragdoll.boneIndex[i];
				CalcBoneDerivatives( velocity, angVel, pPrevBones[boneIndex], pCurrentBones[boneIndex], dt );
				arrAngVel[i].m_vel = velocity;
				arrAngVel[i].m_ang = angVel * ( M_PI / 180.0f ) ;
			}
		}

		if( m_pSyncCreator )
		{
			m_pSyncCreator->m_addVel.Swap( arrAngVel );
		}
		else
		{
			ApplyAnimationVelocity( arrAngVel );
		}
	}
}


void CRagdoll2::ApplyAnimationVelocity( const CUtlVector<AddVel_t>  &angVel )
{
	int numElements = MIN( angVel.Count(), m_ragdoll.listCount );
	for ( int i = 0; i < numElements; i++ )
	{		
		if( m_ragdoll.list[i].pActor )
		{
			m_ragdoll.list[i].pActor->AddVelocity( angVel[i].m_vel, angVel[i].m_ang );
		}
	}
}



/*
void CRagdoll2::AddExplosionImpulseFrom( const Vector &vecEpicenter )
{
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		if ( IPhysics2Actor *pActor = m_ragdoll.list[i].pActor )
		{
			Vector vecDelta = pActor->GetPosition() - vecEpicenter;
			pActor->AddVelocity( phys2_ragdoll_force_magnitude.GetFloat() / MAX( 36.0f, vecDelta.LengthSqr() ) * vecDelta, Vector( 0, 0, 0 ) );;
		}
	}
}
*/

float Min( float a , float b )
{
	return a < b ? a : b ;
}

void CRagdoll2::AddHit2( const ragdollparams_t &params )
{
	const cache_ragdollsolid_t *pSolids = m_pCache->GetSolids();
	int forceBoneOldIndex = params.forceBoneIndex;
	int forceBone = pSolids[forceBoneOldIndex].bodypart2Index;

	int i;
	float totalMass = 0;
	for ( i = 0; i < m_ragdoll.listCount; i++ )
	{
		if( m_ragdoll.list[i].pObject )
		{
			totalMass += m_ragdoll.list[i].pObject->GetMass();
		}
	}
	totalMass = MAX(totalMass,1);

	// apply force to the model
	Vector nudgeForce = params.forceVector;
	Vector forcePosition = params.forcePosition;
	// UNDONE: Test scaling the force by total mass on all bones

	// UNDONE: forcebone can be out of range when a body part breaks off - it uses the shared force bone from the original model
	// UNDONE: Remap this?
	if ( forceBone >= 0 && forceBone < m_ragdoll.listCount && m_ragdoll.list[forceBone].pObject )
	{
		m_ragdoll.list[forceBone].pObject->ApplyForceCenter( nudgeForce );
		//nudgeForce *= 0.5;
		m_ragdoll.list[forceBone].pObject->GetPosition( &forcePosition, NULL );
	}

	if ( forcePosition != vec3_origin )
	{
		for ( i = 0; i < m_ragdoll.listCount; i++ )
		{
			if ( forceBone != i )
			{
				if( m_ragdoll.list[i].pObject )
				{
					float scale = m_ragdoll.list[i].pObject->GetMass() / totalMass;
					m_ragdoll.list[i].pObject->ApplyForceOffset( scale * nudgeForce, forcePosition );
				}
			}
		}
	}
}

ConVar phys2_ragdoll_clamp_linear_velocity( "phys2_ragdoll_clamp_linear_velocity", "600"/*15 m/s, or 15*40 in/s*/, FCVAR_REPLICATED );
ConVar phys2_ragdoll_clamp_angular_velocity( "phys2_ragdoll_clamp_angular_velocity", "30", FCVAR_REPLICATED );

void CRagdoll2::AddHit( const Vector &vecForce, const Vector &vecRoot )
{
	float totalMass = 0;
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		if( m_ragdoll.list[i].pObject )
		{
			totalMass += m_ragdoll.list[i].pObject->GetMass();
		}
	}
	totalMass = MAX(totalMass,1);

	Vector vecCentralVelocity  = ( phys2_ragdoll_force_magnitude.GetFloat() / totalMass ) * vecForce;

	float flCentralVelocity = vecCentralVelocity.Length();
	if ( flCentralVelocity < 0.01f )
		return;
	Vector vecDirection = vecCentralVelocity / flCentralVelocity; // SIMDizable
	float flInvInertia = phys2_ragdoll_torque_magnitude.GetFloat();

	//float flCentralVelocityCapped = Min( flCentralVelocity, RandomFloat( 1200, 2000 ) );

	//Msg("CRagdoll2::AddVelocity({%g,%g,%g})\n", vecImpulse.x, vecImpulse.y, vecImpulse.z);
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		if ( IPhysics2Actor *pActor = m_ragdoll.list[i].pActor )
		{
			Vector vecPosition = pActor->GetCMassGlobalPosition();
			Vector vecLever = vecRoot - vecPosition;
			// we need to achieve the same velocity of the central point for all bodies with angular and linear velocities
			// we'll need to assign some "angular" and "linear" inertia relative terms to prefer one to the other

			// it's similar to : find impulse such that impulse * (1/mass) + impulse * ((lever^dir)^lever) * dir/inertia == velocity
			Vector vecTorqueDirection = vecLever.Cross( vecDirection );
			float flImpulse = RandomFloat( 0.85f, 1.15f ) * flCentralVelocity / ( 1.0f + vecTorqueDirection.Cross( vecLever ).Dot( vecDirection ) * flInvInertia );
			Vector vecAddAngular = vecTorqueDirection * ( flImpulse * flInvInertia );
			Vector vecAddLinear = flImpulse * vecDirection;

			pActor->AddVelocity( vecAddLinear, vecAddAngular );
			pActor->ClampSpeed(  phys2_ragdoll_clamp_linear_velocity.GetFloat(), phys2_ragdoll_clamp_angular_velocity.GetFloat() );
		}
	}
}




CRagdoll2::~CRagdoll2()
{
	if( m_pSyncCreator )
	{
		g_pPhys2World->RemoveSyncCallback( m_pSyncCreator );
		delete m_pSyncCreator;
		m_pSyncCreator = NULL;
	}
	if ( IsValid() )
	{
		--s_globalCount;
	}
	g_pPhys2World->UnregisterSimulateListener( this );

	for ( int i = 0; i < m_ragdoll.listCount; ++i )
	{
		g_pPhys2World->Destroy( m_ragdoll.list[i].pConstraint2 );
	}

	for ( int i = 0; i < m_ragdoll.listCount; ++i )
	{
		g_pPhys2World->Destroy( m_ragdoll.list[i].pActor );
	}
}



void CRagdoll2::Create( const ragdollparams_t &params, C_Infected *pInfected)
{
	memset( &m_ragdoll, 0, sizeof( m_ragdoll ) );
	m_ragdoll.allowStretch = params.allowStretch;

	if ( !params.pCollide || params.pCollide->solidCount > RAGDOLL_MAX_ELEMENTS )
		return;

	cache_ragdoll_t *pCache = ( cache_ragdoll_t * )params.pCollide->pUserData;

	if ( !pCache )
	{
		// note: there's no need to parse the collisions here, but we can do that just to compare the new collisions with the old collisions
		pCache = ParseRagdollIntoCache( params.pStudioHdr, params.pCollide, params.modelIndex );
	}
	m_pCache = pCache;
	// 2019's model info carries no physics2 collide data, so a CRagdoll2 is never created (plan 5.3)
	m_pCollision2 = NULL;
	if ( !m_pCollision2 )
	{
		return ;
	}
	if ( g_cv_phys2_ragdoll_log.GetBool() )
	{
		s_pRecorder = g_pPhysics2->GetCook()->CreateCollection();
	}
	AdjustScale( params );

	if ( !m_pCollision2 || !m_pCollision2->m_nBoneCount )
		return;
	
	m_pSyncCreator = new CSyncCreator(this, pCache, params, pInfected );
	PrepareAddSolids( params, const_cast<cache_ragdollsolid_t *>( pCache->GetSolids() ), pCache->solidCount, pCache->GetConstraints(), pCache->constraintCount , pCache->GetRagdoll2Bodyparts() , m_pSyncCreator->m_nWound, m_pSyncCreator->m_nGender );
	
	g_pPhys2World->AddSyncCallback( m_pSyncCreator );
	
	if ( s_pRecorder )
	{
		char szPath[100];
		Q_snprintf( szPath, sizeof( szPath ), "d:/ragdoll/%03d.xml", s_globalCount );
		if ( !s_pRecorder->SaveFile( szPath ) )
			Warning( "Cannot save file %s\n", szPath );
		g_pPhysics2->GetCook()->DestroyCollection( s_pRecorder );
		s_pRecorder = NULL;
	}
}



CRagdoll2::CSyncCreator::CSyncCreator( CRagdoll2 *pRagdoll, cache_ragdoll_t *pCache, const ragdollparams_t &params, C_Infected *pInfected )
{
	m_nWound = -1;
	m_nGender = GENDER_NONE;

#ifdef CLIENT_DLL
	if( pInfected )
	{
		m_nWound = pInfected->GetActiveWound(0)	;
		m_nGender = pInfected->GetGender();
	}
#endif
	m_pRagdoll = pRagdoll;
	m_pCache = pCache;
	m_flJointFrictionScale = params.jointFrictionScale;
	m_pGameData = params.pGameData;
	m_nForceBone = params.forceBoneIndex;
	m_vecForce = params.forceVector;
}


void CRagdoll2::SyncCreate(  )
{
	cache_ragdoll_t *pCache = m_pSyncCreator->m_pCache;
	FinishAddSolids(  );
	AddNoCollisions();
	AddConstraints( m_pSyncCreator->m_flJointFrictionScale, const_cast<cache_ragdollsolid_t *>( pCache->GetSolids() ), pCache->solidCount, pCache->GetConstraints(), pCache->constraintCount );
	
	ApplyAnimationVelocity( m_pSyncCreator->m_addVel );
	
	delete m_pSyncCreator;
	m_pSyncCreator = NULL;
}


void CRagdoll2::AdjustScale( const ragdollparams_t &params )
{
	// Find out whether all shapes support scaling
	for ( uint32 nBodypart2 = 0; m_flScale != 1.0f && nBodypart2 < m_pCollision2->m_nBoneCount; nBodypart2++ )
	{
		if ( m_pCollision2->m_ppShapes[nBodypart2]
		 && g_pPhysics2ResourceManager->GetShapeScalingSupport( m_pCollision2->m_ppShapes[nBodypart2] ) != PHYSICS2_SHAPE_SUPPORTS_SCALING )
		{
			m_flScale = 1.0f;
		}
	}
}



inline const Vector VectorTransform( const matrix3x4_t &tm, const Vector &v )
{
	Vector result;
	VectorTransform( v, tm, result );
	return result;
}

#define BONE_PREFIX
static const char *s_pLeftHalfWoundSkipBones[] = {BONE_PREFIX "R_Hand", BONE_PREFIX "R_Forearm", BONE_PREFIX "R_UpperArm", BONE_PREFIX "Head1"};
static const char *s_pRightHalfWoundSkipBones[] = {BONE_PREFIX "L_Hand", BONE_PREFIX "L_Forearm", BONE_PREFIX "L_UpperArm", BONE_PREFIX "L_Foot", BONE_PREFIX "L_Calf", BONE_PREFIX "L_Thigh"};
static const char *s_pTopHalfWoundSkipBones[] = {BONE_PREFIX "L_Thigh", BONE_PREFIX "L_Calf", BONE_PREFIX "L_Foot", BONE_PREFIX "L_Toe0", BONE_PREFIX "R_Thigh", BONE_PREFIX "R_Calf", BONE_PREFIX "R_Foot", BONE_PREFIX "R_Toe0"};
static const char *s_pBottomHalfWoundSkipBones[] = {/*BONE_PREFIX "Spine", */BONE_PREFIX "Spine2", BONE_PREFIX "Head1", BONE_PREFIX "L_Clavicle", BONE_PREFIX "L_UpperArm", BONE_PREFIX "L_Forearm", BONE_PREFIX "R_Clavicle", BONE_PREFIX "R_UpperArm", BONE_PREFIX "R_Forearm"};
#undef BONE_PREFIX


void CRagdoll2::PrepareAddSolids( const ragdollparams_t &params, cache_ragdollsolid_t *pSolids, int solidCount, const cache_ragdollconstraint_t *pConstraints, int constraintCount, const cache_ragdoll2bodypart_t * bodyparts, int nWound, gender_t nGender )
{
	const char ** ppSkipBones = NULL;
	int numBonesToSkip = 0;
	
	m_nActiveWound = -1;
#ifdef CLIENT_DLL
	if( nWound >= 0 )
	{
		m_nActiveWound = nWound;

		//Assert(nWound == m_nActiveWound);

		if( uint( nWound ) < uint( GetDamageCutoutInfoArray( nGender ).Count() ) )
		{
			sDamageCutoutInfo &woundInfo = GetDamageCutoutInfoArray( nGender )[nWound];
			if( Q_stristr( woundInfo.m_pszModelname, "w_l_half" ) )
			{
				ppSkipBones = s_pLeftHalfWoundSkipBones;
				numBonesToSkip = ARRAYSIZE( s_pLeftHalfWoundSkipBones );
			}
			else
				if( Q_stristr( woundInfo.m_pszModelname, "w_r_half" ) )
				{
					ppSkipBones = s_pRightHalfWoundSkipBones;
					numBonesToSkip = ARRAYSIZE( s_pRightHalfWoundSkipBones );
				}
				else
					if( Q_stristr( woundInfo.m_pszModelname, "w_t_half" ) )
					{
						ppSkipBones = s_pTopHalfWoundSkipBones;
						numBonesToSkip = ARRAYSIZE( s_pTopHalfWoundSkipBones );
					}
					else
						if( Q_stristr( woundInfo.m_pszModelname, "w_b_half" ) )
						{
							ppSkipBones = s_pBottomHalfWoundSkipBones;
							numBonesToSkip = ARRAYSIZE( s_pBottomHalfWoundSkipBones );
						}
						else
						{
							//Msg("ragdoll wound: %s\n", woundInfo.m_pszModelname);
						}
		}
	}
#endif

	//const char *pszName = params.pStudioHdr->pszName();
	Vector position;
	// init parent index
	for ( uint32 i = 0; i < m_pCollision2->m_nBoneCount; i++ )
	{
		m_ragdoll.list[i].parentIndex = -1;
	}

	/*CUtlVector<int> mapSolidToShape2;
	mapSolidToShape2.SetSize(solidCount);
	memset(mapSolidToShape2.Base(), 0, sizeof(mapSolidToShape2[0])*solidCount);
	for ( int i = 0; i < m_pCollision2->m_numBones; i++ )
	if(bodyparts[i].mapToOldSolid >= 0)
	mapSolidToShape2[bodyparts[i].mapToOldSolid] = i;*/

	// now set from constraints
	for ( int i = 0; i < constraintCount; i++ )
	{
		// save parent index
		int childBodypart2 = pSolids[pConstraints[i].childIndex].bodypart2Index;
		int parentBodypart2 = pSolids[pConstraints[i].parentIndex].bodypart2Index;
		m_ragdoll.list[childBodypart2].parentIndex = parentBodypart2;
		Vector &refOriginParentSpace = m_ragdoll.list[childBodypart2].originParentSpace;
		MatrixGetColumn( pConstraints[i].constraintToAttached, 3, refOriginParentSpace );
		refOriginParentSpace *= m_flScale;
	}
	bool bRefreshOrigins = true;

	// now setup the solids, using parent indices
	uint nBoneCount = m_pCollision2->m_nBoneCount;
	if( nBoneCount > RAGDOLL_MAX_ELEMENTS )
	{
		Warning("bone count is huge %u\n", nBoneCount);
		nBoneCount = RAGDOLL_MAX_ELEMENTS;
	}

	m_pSyncCreator->m_arrXforms.SetCount( nBoneCount );
	m_maskBones = 0;
	COMPILE_TIME_ASSERT( sizeof( m_maskBones )*8 >= RAGDOLL_MAX_ELEMENTS );
	
	for ( uint32 nBodypart2 = 0; nBodypart2 < nBoneCount; nBodypart2++ )
	{
		m_ragdoll.boneIndex[nBodypart2] = bodyparts[nBodypart2].boneIndex;
		m_ragdoll.list[nBodypart2].pActor = NULL;
		m_ragdoll.list[nBodypart2].pObject = NULL;
		if ( bodyparts[nBodypart2].boneIndex >= 0 )
		{
			// temporary solution to test half-body wounds
			bool bSkip = false;
			if( const char *pBodypartName = m_pCollision2->m_ppNames[nBodypart2] )
			{
				for( int i = 0;i < numBonesToSkip; ++i)
				{
					if( strstr(pBodypartName, ppSkipBones[i]) )
					{
						bSkip = true; 
						break;
					}
				}
			}

			if ( !bSkip )
			{
				// additional parameters that may be useful here: bodyparts[nBodypart2].surfacePropIndex, &pSolids[mapSolid].params
				
				int parentIndex = m_ragdoll.list[nBodypart2].parentIndex;
				matrix3x4_t &xform = m_pSyncCreator->m_arrXforms[nBodypart2];
				MatrixCopy( params.pCurrentBones[m_ragdoll.boneIndex[nBodypart2]], xform );
				if ( parentIndex >= 0 && bRefreshOrigins && m_ragdoll.list[parentIndex].pActor )
				{
					Assert( uint( parentIndex ) < nBodypart2 );
					position = VectorTransform( m_ragdoll.list[parentIndex].pActor->GetTransform(), m_ragdoll.list[nBodypart2].originParentSpace );
					MatrixSetColumn( position, 3, xform );
				}
				
				m_maskBones |= 1 << nBodypart2;
				// Deferred Part: we aren't creating actors yet
				//////////////////////////////////////////////////////////////////////////

			}
		}
	}
	m_ragdoll.listCount = nBoneCount;
}


void CRagdoll2::FinishAddSolids()
{
	const cache_ragdollsolid_t *pSolids = m_pSyncCreator->m_pCache->GetSolids();
	const cache_ragdoll2bodypart_t *bodyparts = m_pSyncCreator->m_pCache->GetRagdoll2Bodyparts();
	uint nBoneCount = m_pSyncCreator->m_arrXforms.Count();
	Assert( nBoneCount <= RAGDOLL_MAX_ELEMENTS );
	int nPhysics2Flags = PHYSICS2_IS_ACTOR_RAGDOLL | PHYSICS2_IS_ACTOR_CCD;
	if ( g_cv_phys2_freeze_ragdolls.GetBool() )
	{
		nPhysics2Flags |= PHYSICS2_IS_ACTOR_STATIC;
	}
	for ( uint32 nBodypart2 = 0; nBodypart2 < nBoneCount; nBodypart2++ )
	{
		if( m_maskBones & (1<<nBodypart2) )
		{
			matrix3x4_t &xform = m_pSyncCreator->m_arrXforms[nBodypart2];
			IPhysics2Actor *pNewActor = g_pPhys2World->AddActor2( m_pCollision2->m_ppShapes[nBodypart2], xform, m_flScale, nPhysics2Flags );

			if ( pNewActor )
			{
				int mapSolid = bodyparts[nBodypart2].mapToOldSolid;
				if ( mapSolid < 0 )
					mapSolid = 0;
					
				pNewActor->BindSurfaceProp( bodyparts[nBodypart2].surfacePropIndex );
				//matrix3x4_t testXform = pNewActor->GetTransform();
				//Assert(!memcmp(&testXform,&xform, sizeof(xform)));
				pNewActor->AddGameFlags( FVPHYSICS_PART_OF_RAGDOLL );
				pNewActor->SetUserData( ( uintptr_t )m_pSyncCreator->m_pGameData );
				pNewActor->SetDebugName( "ragdoll%d %s", s_globalCount, m_pCollision2->m_ppNames[nBodypart2] );
				pNewActor->ScaleMassTo( sqrtf( pSolids[mapSolid].params.mass ) );

				int nCollisionGroup = m_pCollision2->m_nCollisionGroup;
				if( nCollisionGroup < 0 )
				{
					nCollisionGroup = PHYSICS2_COLLISION_GROUP_RAGDOLL; // default collision group is ragdoll
				}
				pNewActor->SetCollisionGroup( nCollisionGroup );

				if ( s_pRecorder )
					s_pRecorder->Add( pNewActor );
				m_ragdoll.list[nBodypart2].pActor = pNewActor;
				m_ragdoll.list[nBodypart2].pObject = pNewActor->GetPhysicsObject();
			}
			else
			{
				Warning( "Ragdoll2: Cannot create body part %s\n", m_pCollision2->m_ppNames[nBodypart2] );
			}
		}
	}	
	if( m_pSyncCreator->m_arrXforms.Count() )
	{
		int forceBone = m_pSyncCreator->m_nForceBone;

		if ( uint( forceBone ) < uint( m_ragdoll.listCount ) )
		{
			Vector vecRootTranslation;
			int nBodypart2 = pSolids[forceBone].bodypart2Index;
			
			if( uint( nBodypart2 ) < uint( m_ragdoll.listCount ) && m_ragdoll.list[nBodypart2].pObject )
			{
				m_ragdoll.list[nBodypart2].pObject->GetPosition( &vecRootTranslation, NULL );
			}
			else
			{
				MatrixGetColumn( m_pSyncCreator->m_arrXforms[0], 3, vecRootTranslation );
			}
			AddHit( m_pSyncCreator->m_vecForce , vecRootTranslation );
		}
	}
}




void CRagdoll2::AddSolids( const ragdollparams_t &params, cache_ragdollsolid_t *pSolids, int solidCount, const cache_ragdollconstraint_t *pConstraints, int constraintCount, const cache_ragdoll2bodypart_t * bodyparts, int nWound, gender_t nGender )
{
	const char ** ppSkipBones = NULL;
	int numBonesToSkip = 0;

	m_nActiveWound = -1;
#ifdef CLIENT_DLL
	if( nWound >= 0 )
	{
		m_nActiveWound = nWound;

		//Assert(nWound == m_nActiveWound);

		if( uint( nWound ) < uint( GetDamageCutoutInfoArray( nGender ).Count() ) )
		{
			sDamageCutoutInfo &woundInfo = GetDamageCutoutInfoArray( nGender )[nWound];
			if( Q_stristr( woundInfo.m_pszModelname, "w_l_half" ) )
			{
				ppSkipBones = s_pLeftHalfWoundSkipBones;
				numBonesToSkip = ARRAYSIZE( s_pLeftHalfWoundSkipBones );
			}
			else
			if( Q_stristr( woundInfo.m_pszModelname, "w_r_half" ) )
			{
				ppSkipBones = s_pRightHalfWoundSkipBones;
				numBonesToSkip = ARRAYSIZE( s_pRightHalfWoundSkipBones );
			}
			else
			if( Q_stristr( woundInfo.m_pszModelname, "w_t_half" ) )
			{
				ppSkipBones = s_pTopHalfWoundSkipBones;
				numBonesToSkip = ARRAYSIZE( s_pTopHalfWoundSkipBones );
			}
			else
			if( Q_stristr( woundInfo.m_pszModelname, "w_b_half" ) )
			{
				ppSkipBones = s_pBottomHalfWoundSkipBones;
				numBonesToSkip = ARRAYSIZE( s_pBottomHalfWoundSkipBones );
			}
			else
			{
				//Msg("ragdoll wound: %s\n", woundInfo.m_pszModelname);
			}
		}
	}
#endif

	//const char *pszName = params.pStudioHdr->pszName();
	Vector position;
	matrix3x4_t xform;
	// init parent index
	for ( uint32 i = 0; i < m_pCollision2->m_nBoneCount; i++ )
	{
		m_ragdoll.list[i].parentIndex = -1;
	}

	/*CUtlVector<int> mapSolidToShape2;
	mapSolidToShape2.SetSize(solidCount);
	memset(mapSolidToShape2.Base(), 0, sizeof(mapSolidToShape2[0])*solidCount);
	for ( int i = 0; i < m_pCollision2->m_numBones; i++ )
	if(bodyparts[i].mapToOldSolid >= 0)
	mapSolidToShape2[bodyparts[i].mapToOldSolid] = i;*/

	// now set from constraints
	for ( int i = 0; i < constraintCount; i++ )
	{
		// save parent index
		int childBodypart2 = pSolids[pConstraints[i].childIndex].bodypart2Index;
		int parentBodypart2 = pSolids[pConstraints[i].parentIndex].bodypart2Index;
		m_ragdoll.list[childBodypart2].parentIndex = parentBodypart2;
		Vector &refOriginParentSpace = m_ragdoll.list[childBodypart2].originParentSpace;
		MatrixGetColumn( pConstraints[i].constraintToAttached, 3, refOriginParentSpace );
		refOriginParentSpace *= m_flScale;
	}
	bool bRefreshOrigins = true;

	int nPhysics2Flags = PHYSICS2_IS_ACTOR_RAGDOLL | PHYSICS2_IS_ACTOR_CCD;
	if ( g_cv_phys2_freeze_ragdolls.GetBool() )
	{
		nPhysics2Flags |= PHYSICS2_IS_ACTOR_STATIC;
	}

	// now setup the solids, using parent indices
	uint nBoneCount = m_pCollision2->m_nBoneCount;
	if( nBoneCount > RAGDOLL_MAX_ELEMENTS )
	{
		Warning("bone count is huge %u\n", nBoneCount);
		nBoneCount = RAGDOLL_MAX_ELEMENTS;
	}
	for ( uint32 nBodypart2 = 0; nBodypart2 < nBoneCount; nBodypart2++ )
	{
		m_ragdoll.boneIndex[nBodypart2] = bodyparts[nBodypart2].boneIndex;
		m_ragdoll.list[nBodypart2].pActor = NULL;
		m_ragdoll.list[nBodypart2].pObject = NULL;
		if ( bodyparts[nBodypart2].boneIndex >= 0 )
		{
			int mapSolid = bodyparts[nBodypart2].mapToOldSolid;
			if ( mapSolid < 0 )
				mapSolid = 0;

			IPhysics2Actor *pNewActor = NULL;

			// temporary solution to test half-body wounds
			bool bSkip = false;
			if( const char *pBodypartName = m_pCollision2->m_ppNames[nBodypart2] )
			{
				for( int i = 0;i < numBonesToSkip; ++i)
				{
					if( strstr(pBodypartName, ppSkipBones[i]) )
					{
						bSkip = true; 
						break;
					}
				}
			}

			if ( !bSkip )
			{
				// additional parameters that may be useful here: bodyparts[nBodypart2].surfacePropIndex, &pSolids[mapSolid].params

				int parentIndex = m_ragdoll.list[nBodypart2].parentIndex;
				MatrixCopy( params.pCurrentBones[m_ragdoll.boneIndex[nBodypart2]], xform );
				if ( parentIndex >= 0 && bRefreshOrigins && m_ragdoll.list[parentIndex].pActor )
				{
					Assert( uint( parentIndex ) < nBodypart2 );
					position = VectorTransform( m_ragdoll.list[parentIndex].pActor->GetTransform(), m_ragdoll.list[nBodypart2].originParentSpace );
					MatrixSetColumn( position, 3, xform );
				}
				pNewActor = g_pPhys2World->AddActor2( m_pCollision2->m_ppShapes[nBodypart2], xform, m_flScale, nPhysics2Flags );
				
				if ( pNewActor )
				{
					pNewActor->BindSurfaceProp( bodyparts[nBodypart2].surfacePropIndex );
					//matrix3x4_t testXform = pNewActor->GetTransform();
					//Assert(!memcmp(&testXform,&xform, sizeof(xform)));
					pNewActor->AddGameFlags( FVPHYSICS_PART_OF_RAGDOLL );
					pNewActor->SetUserData( ( uintptr_t )params.pGameData );
					pNewActor->SetDebugName( "ragdoll%d %s", s_globalCount, m_pCollision2->m_ppNames[nBodypart2] );
					pNewActor->ScaleMassTo( sqrtf( pSolids[mapSolid].params.mass ) );

					int nCollisionGroup = m_pCollision2->m_nCollisionGroup;
					if( nCollisionGroup < 0 )
					{
						nCollisionGroup = PHYSICS2_COLLISION_GROUP_RAGDOLL; // default collision group is ragdoll
					}
					pNewActor->SetCollisionGroup( nCollisionGroup );

					if ( s_pRecorder )
						s_pRecorder->Add( pNewActor );
					m_ragdoll.list[nBodypart2].pActor = pNewActor;
					m_ragdoll.list[nBodypart2].pObject = pNewActor->GetPhysicsObject();
				}
				else
				{
					Warning( "Ragdoll2: Cannot create body part %s\n", m_pCollision2->m_ppNames[nBodypart2] );
				}
			}
		}
	}
	m_ragdoll.listCount = nBoneCount;
}


void CRagdoll2::AddNoCollisions()
{
	for( int i = 0; i < m_pCollision2->m_nNoCollisionPairCount; ++i )
	{
		const Physics2NoCollisionPair_t &noColl = m_pCollision2->m_pNoCollisionPairs[i];
		g_pPhys2World->DisableCollisionPair( m_ragdoll.list[noColl.m_nBodyPart[0]].pActor, m_ragdoll.list[noColl.m_nBodyPart[1]].pActor );
	}
}



void CRagdoll2::AddConstraints( float flJointFrictionScale, cache_ragdollsolid_t *pSolids, int solidCount, const cache_ragdollconstraint_t *pConstraints, int constraintCount )
{
	constraint_ragdollparams_t constraint;
	if ( m_ragdoll.listCount && phys2_ragdoll_create_constraints.GetBool() )
		for ( int nConstraint = 0; nConstraint < constraintCount; nConstraint++ )
		{
			constraint.Defaults();
			V_memcpy( constraint.axes, pConstraints[nConstraint].axes, sizeof( constraint.axes ) );
			if ( flJointFrictionScale > 0 )
			{
				for ( int k = 0; k < 3; k++ )
				{
					constraint.axes[k].torque *= flJointFrictionScale;
				}
			}
			int parentBodypart2 = pSolids[pConstraints[nConstraint].parentIndex].bodypart2Index;
			int childBodypart2 = pSolids[pConstraints[nConstraint].childIndex].bodypart2Index;

			if ( parentBodypart2 < m_ragdoll.listCount && childBodypart2 < m_ragdoll.listCount &&
			        m_ragdoll.list[childBodypart2].pActor && m_ragdoll.list[parentBodypart2].pActor )
			{
				constraint.childIndex = childBodypart2;
				constraint.parentIndex = parentBodypart2;
				constraint.useClockwiseRotations = true;
				constraint.constraintToAttached = pConstraints[nConstraint].constraintToAttached;

				constraint.constraintToAttached.m_flMatVal[0][3] *= m_flScale;
				constraint.constraintToAttached.m_flMatVal[1][3] *= m_flScale;
				constraint.constraintToAttached.m_flMatVal[2][3] *= m_flScale;
				// UNDONE: We could transform the constraint limit axes relative to the bone space
				// using this data.  Do we need that feature?
				SetIdentityMatrix( constraint.constraintToReference );

				if ( g_cv_phys2_ragdoll_log.GetBool() )
				{
					Msg( "New Constraint: %s-%s (%g..%g,%g..%g,%g..%g)\n", m_pCollision2->m_ppNames[childBodypart2], m_pCollision2->m_ppNames[parentBodypart2],
					     constraint.axes[0].minRotation, constraint.axes[0].maxRotation,
					     constraint.axes[1].minRotation, constraint.axes[1].maxRotation,
					     constraint.axes[2].minRotation, constraint.axes[2].maxRotation );
				}
				m_ragdoll.list[childBodypart2].pConstraint2 = g_pPhys2World->CreateRagdollConstraint( m_ragdoll.list[childBodypart2].pActor, m_ragdoll.list[parentBodypart2].pActor, constraint, PHYSICS2_CONSTRAINT_RAGDOLL_DAMPING );
				if ( s_pRecorder )
				{
					s_pRecorder->Add( m_ragdoll.list[childBodypart2].pConstraint2 );
				}
			}
		}
}


// Typical constraints generated:
// New Constraint: ValveBiped.Bip01_Spine-ValveBiped.Bip01_Pelvis (-12-12,-10-10,-10-20)
// New Constraint: ValveBiped.Bip01_Spine2-ValveBiped.Bip01_Spine (-22-22,-20-20,-10-60)
// New Constraint: ValveBiped.Bip01_L_Clavicle-ValveBiped.Bip01_Spine2 (0-0,-10-10,0-12)
// New Constraint: ValveBiped.Bip01_L_UpperArm-ValveBiped.Bip01_L_Clavicle (-75-75,-80-20,-80-25)
// New Constraint: ValveBiped.Bip01_L_Forearm-ValveBiped.Bip01_L_UpperArm (0-0,0-0,-120--1)
// New Constraint: ValveBiped.Bip01_R_Clavicle-ValveBiped.Bip01_Spine2 (0-0,-10-10,0-12)
// New Constraint: ValveBiped.Bip01_R_UpperArm-ValveBiped.Bip01_R_Clavicle (-75-75,-20-80,-80-25)
// New Constraint: ValveBiped.Bip01_R_Forearm-ValveBiped.Bip01_R_UpperArm (0-0,0-0,-120--1)
// New Constraint: ValveBiped.Bip01_R_Thigh-ValveBiped.Bip01_Pelvis (-15-50,-25-55,-80-15)
// New Constraint: ValveBiped.Bip01_R_Calf-ValveBiped.Bip01_R_Thigh (0-0,0-0,0-145)
// New Constraint: ValveBiped.Bip01_R_Foot-ValveBiped.Bip01_R_Calf (-20-40,0-0,-25-30)
// New Constraint: ValveBiped.Bip01_L_Thigh-ValveBiped.Bip01_Pelvis (-50-15,-55-25,-80-15)
// New Constraint: ValveBiped.Bip01_L_Calf-ValveBiped.Bip01_L_Thigh (0-0,0-0,0-145)
// New Constraint: ValveBiped.Bip01_L_Foot-ValveBiped.Bip01_L_Calf (-40-20,0-0,-25-30)
// New Constraint: ValveBiped.Bip01_Head1-ValveBiped.Bip01_Spine2 (-70-70,-30-30,-50-40)



void CRagdoll2::RagdollBone( CBaseEntity *ent, const mstudiobone_t *pbones, int boneCount, bool *boneSimulated, CBoneAccessor &pBoneToWorld )
{
	for ( int i = 0; i < m_ragdoll.listCount; i++ )
	{
		if ( GetBoneMatrix( pBoneToWorld, i ) )
		{
			boneSimulated[m_ragdoll.boneIndex[i]] = true;
		}
	}

}


bool CRagdoll2::GetBoneMatrix( CBoneAccessor &pBoneToWorld, int objectIndex )
{
	int boneIndex = m_ragdoll.boneIndex[objectIndex];
	if ( boneIndex < 0 )
		return false;

	const ragdollelement_t &element = m_ragdoll.list[objectIndex];

	// during restore if a model has changed since the file was saved, this could be NULL
	if ( !element.pActor )
		return false;
	matrix3x4_t xform = element.pActor->GetTransform();
	if ( element.parentIndex >= 0 && !m_ragdoll.allowStretch )
	{
		// overwrite the position from physics to force rigid attachment
		// NOTE: On the client we actually override this with the proper parent bone in each LOD
		int parentBoneIndex = m_ragdoll.boneIndex[element.parentIndex];
		Vector out = VectorTransform( pBoneToWorld.GetBone( parentBoneIndex ), element.originParentSpace );
		MatrixSetColumn( out, 3, xform );
	}

	for ( int i = 0; i < 3; ++i )
	{
		for ( int j = 0; j < 3; ++j )
		{
			xform.m_flMatVal[i][j] *= m_flScale;
		}
	}

	pBoneToWorld.GetBoneForWrite( boneIndex ) = xform;
	return true;
}




const Vector &CRagdoll2::GetRagdollOrigin( )
{
	m_origin.Init( 0, 0, 0 ); // default
	if( m_pSyncCreator )
	{
		for( int i = 0;i  < m_pSyncCreator->m_arrXforms.Count(); ++i )
		{
			if( m_maskBones & ( 1 << i ) )
			{
				MatrixGetColumn( m_pSyncCreator->m_arrXforms[i], 3, m_origin ) ;
			}
		}
	}
	else
	{
		if ( m_ragdoll.listCount && m_ragdoll.list[0].pActor )
		{
			m_origin = m_ragdoll.list[0].pActor->GetPosition();
		}
	}
	return m_origin;
}



void CRagdoll2::GetRagdollBounds( Vector &mins, Vector &maxs )
{
	mins = m_mins - m_origin;
	maxs = m_maxs - m_origin;
}



int CRagdoll2::RagdollBoneCount() const
{
	return m_ragdoll.listCount;
}


IPhysicsObject *CRagdoll2::GetElement( int elementNum )
{
	return m_ragdoll.list[elementNum].pObject;
}


const Vector ToVector( const fltx4 &f )
{
	return Vector( SubFloat( f, 0 ), SubFloat( f, 1 ), SubFloat( f, 2 ) );
}


void CRagdoll2::DrawWireframe( void )
{
	// low-priority debug function..
	IMaterial *pWireframe = materials->FindMaterial( "debug/debugwireframevertexcolor", TEXTURE_GROUP_OTHER );
	if( !pWireframe )
	{
		return;
	}
	CMatRenderContextPtr pRenderContext( materials );
	IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, pWireframe );
	if( ! pMesh )
	{
		return;
	}
	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_LINES, m_ragdoll.listCount*2 );
	for ( int i = 0; i < m_ragdoll.listCount; ++i )
	{
		int parent = m_ragdoll.list[i].parentIndex;
		if ( parent >= 0 && parent < m_ragdoll.listCount && m_ragdoll.list[i].pActor && m_ragdoll.list[parent].pActor)
		{
			const Vector pos0 = ( m_ragdoll.list[i].pActor->GetPosition() );
			const Vector pos1 = ( m_ragdoll.list[parent].pActor->GetPosition() );

			meshBuilder.Position3fv( &pos0.x );
			meshBuilder.Color4ub( 128, 255, 255, 255 );
			meshBuilder.TexCoord2f( 0, 0, 0 );
			meshBuilder.AdvanceVertex();

			meshBuilder.Position3fv( &pos1.x );
			meshBuilder.Color4ub( 0, 255, 0, 255 );
			meshBuilder.TexCoord2f( 1, 1, 1 );
			meshBuilder.AdvanceVertex();
		}
	}
	meshBuilder.End();
	pMesh->Draw();
}



ConVar ragdoll_slowdown("ragdoll_slowdown", "1.0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY);
ConVar ragdoll_slowdown_time("ragdoll_slowdown_time", "5.0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY);
ConVar ragdoll_door_uncollide_time( "ragdoll_door_uncollide_time", "4.0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar ragdoll_force_to_sleep_time( "ragdoll_force_to_sleep_time", "10", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );

bool CRagdoll2::VPhysicsUpdate( IPhysicsObject *pObject )
{
	//Assert( !m_pOwnerInfected || m_pOwnerInfected->GetActiveWound() == m_nActiveWound );
	 
	if ( m_lastUpdate == gpGlobals->curtime )
		return false;

	m_lastUpdate = gpGlobals->curtime;
	GetRagdollOrigin();

	Vector vMin( FLT_MAX, FLT_MAX, FLT_MAX ), vMax( -FLT_MAX, -FLT_MAX, -FLT_MAX );
	float flAge = gpGlobals->curtime - m_flCreationTime;
	float flSlowdown = Sqr( 1.0f - exp( Min( 0.0f, 2.0f-flAge ) / ragdoll_slowdown_time.GetFloat() ) ) * ragdoll_slowdown.GetFloat();
	for ( int i = 0; i < m_ragdoll.listCount; ++i )
	{
		if ( m_ragdoll.list[i].pActor )
		{
			m_ragdoll.list[i].pActor->Slowdown( flSlowdown );
			Vector position = m_ragdoll.list[i].pActor->GetPosition();
			float radius = m_ragdoll.list[i].pActor->GetSkinWidth();
			VectorMin( vMin, position - Vector( radius, radius, radius ), vMin );
			VectorMax( vMax, position + Vector( radius, radius, radius ), vMax );
		}
	}
	
	m_mins = vMin;
	m_maxs = vMax;
	return true;
}


void CRagdoll2::Physics2AfterOneSecondSimulate()
{
	float flAge = gpGlobals->curtime - m_flCreationTime;
	if( flAge > ragdoll_door_uncollide_time.GetFloat() )
	{
		SetCollisionGroup( PHYSICS2_COLLISION_GROUP_RESTING_RAGDOLL );
	}

	if( flAge > ragdoll_force_to_sleep_time.GetFloat() )
	{
		PutToSleep();
	}
}

void CRagdoll2::PutToSleep()
{
	for ( int i = 0; i < m_ragdoll.listCount; ++i )
	{
		if ( m_ragdoll.list[i].pActor )
		{
			m_ragdoll.list[i].pActor->PutToSleep();
		}
	}
}

void CRagdoll2::SetCollisionGroup( int nGroup )
{
	if( nGroup != m_nCollisionGroup )
	{
		m_nCollisionGroup = nGroup;
		for ( int i = 0; i < m_ragdoll.listCount; ++i )
		{
			if ( m_ragdoll.list[i].pActor )
			{
				m_ragdoll.list[i].pActor->SetCollisionGroup( nGroup );
			}
		}
	}
}


bool CRagdoll2::AllowStretch() const
{
	return m_ragdoll.allowStretch;
}


bool CRagdoll2::SolvePenetrations( IPhysicsObject *pObj0, IPhysicsObject *pObj1 )
{
	return true;
}


void CRagdoll2::BuildRagdollBounds( CBaseEntity *ent )
{
	Vector mins, maxs, size;
	modelinfo->GetModelBounds( ent->GetModel(), mins, maxs );
	size = ( maxs - mins ) * 0.5;
	float radius = size.Length();

	m_mins.Init( -radius, -radius, -radius );
	m_maxs.Init( radius, radius, radius );

	m_mins += m_origin;
	m_maxs += m_origin;
}


void CRagdoll2::ResetRagdollSleepAfterTime( void )
{

}

float CRagdoll2::GetLastVPhysicsUpdateTime() const
{
	return m_lastUpdate;
}



IRagdoll *CreateRagdoll2()
{
	return new CRagdoll2();
}

