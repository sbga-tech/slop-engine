//========= Copyright c 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose:  the implementation of physics2 IRagdoll
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//=============================================================================//
#ifndef RAGDOLL2_H
#define RAGDOLL2_H

#include "ragdoll_shared.h"
#include "ragdoll_interface.h"
#include "vphysics2_interface.h"

class C_Infected;
struct Physics2VCollide_t;

class CRagdoll2: public IRagdoll, public IPhysics2OneSecondSimulateListener
{
protected:
	struct AddVel_t
	{
		Vector m_vel;
		AngularImpulse m_ang;
		AddVel_t() {m_vel.Init(0,0,0);m_ang.Init(0,0,0);}
	};
public:
	DECLARE_SIMPLE_DATADESC();
	datamap_t *GetDataMap()
	{
		return &m_DataMap;
	}

	CRagdoll2();
	~CRagdoll2();

	void Init( CBaseEntity *ent,
			   CBaseEntity *pOwner,
	           CStudioHdr *pstudiohdr,
	           const Vector &forceVector,
	           int forceBone,
	           const matrix3x4_t *pDeltaBones0,
	           const matrix3x4_t *pDeltaBones1,
	           const matrix3x4_t *pCurrentBonePosition,
	           float boneDt,
	           float flScale );
	void ApplyAnimationVelocity( const matrix3x4_t *pPrevBones, const matrix3x4_t *pCurrentBones, float dt );
	void ApplyAnimationVelocity( const CUtlVector<AddVel_t>  &angVel );
	virtual void RagdollBone( CBaseEntity *ent, const mstudiobone_t *pbones, int boneCount, bool *boneSimulated, CBoneAccessor &pBoneToWorld );
	virtual const Vector& GetRagdollOrigin( );
	virtual void GetRagdollBounds( Vector &mins, Vector &maxs );
	virtual int RagdollBoneCount() const;
	virtual IPhysicsObject *GetElement( int elementNum );
	virtual void DrawWireframe( void );
	virtual bool VPhysicsUpdate( IPhysicsObject *pObject );
	virtual void Physics2AfterOneSecondSimulate();
	virtual bool AllowStretch() const;
	virtual bool SolvePenetrations( IPhysicsObject *pObj0, IPhysicsObject *pObj1 );
	virtual void BuildRagdollBounds( CBaseEntity *ent );
	virtual void ResetRagdollSleepAfterTime( void );
	virtual float GetLastVPhysicsUpdateTime() const;
	bool IsValid()const
	{
		return m_ragdoll.listCount > 0;
	}
	bool GetBoneMatrix( CBoneAccessor &pBoneToWorld, int objectIndex );
	//void AddExplosionImpulseFrom( const Vector &vecEpicenter );
	void AddHit( const Vector &vecImpulse , const Vector &vecRoot );
	void AddHit2( const ragdollparams_t &params );

	int GetActiveWound() { return m_nActiveWound; }
	virtual int GetRootBone() const { return m_ragdoll.boneIndex[0]; }
	
	void SetCollisionGroup( int nGroup );
	void PutToSleep();
	
	void SyncCreate(  );
protected:
	void Create( const ragdollparams_t &params, C_Infected *pInfected );
	void PrepareAddSolids( const ragdollparams_t &params, cache_ragdollsolid_t *pSolids, int solidCount, const cache_ragdollconstraint_t *pConstraints, int constraintCount, const cache_ragdoll2bodypart_t * bodyparts , int nWound, gender_t nGender );
	void AddSolids( const ragdollparams_t &params, cache_ragdollsolid_t *pSolids, int solidCount, const cache_ragdollconstraint_t *pConstraints, int constraintCount, const cache_ragdoll2bodypart_t * bodyparts , int nWound, gender_t nGender );
	void AddNoCollisions();
	void AddConstraints( float flJointFrictionScale, cache_ragdollsolid_t *pSolids, int solidCount, const cache_ragdollconstraint_t *pConstraints, int constraintCount );
	void AdjustScale( const ragdollparams_t &params );
	void FinishAddSolids();

	static class IPhysics2Collection *s_pRecorder;
protected:
	class CSyncCreator: public IPhysics2Callback
	{
	public:
		CSyncCreator( CRagdoll2*pRagdoll, cache_ragdoll_t *pCache, const ragdollparams_t &params, C_Infected *pInfected );
		void Execute(ExecTypeEnum_t){ m_pRagdoll->SyncCreate( ); }
		
	public:
		CUtlVector<matrix3x4_t>m_arrXforms; // bone/actor xforms
		CUtlVector<AddVel_t> m_addVel;
		int m_nWound;
		gender_t m_nGender;
	public:
		CRagdoll2 *m_pRagdoll;
		cache_ragdoll_t *m_pCache;
		int m_nForceBone;
		Vector m_vecForce;
		
		// data copied from params
		float m_flJointFrictionScale;
		void *m_pGameData;
	};
protected:
	ragdoll_t m_ragdoll;
	uint32	m_maskBones; // has 1's for each bone that needs an actor created
	int		m_nCollisionGroup;
	Vector	m_origin;
	float	m_lastUpdate;
	float	m_flLastOriginChangeTime;
	float	m_flAwakeTime;
	float	m_flCreationTime;
	Vector	m_mins;
	Vector	m_maxs;
	const Physics2VCollide_t * m_pCollision2;
	static uint s_globalCount;
	float m_flScale;
	cache_ragdoll_t *m_pCache;
	
	/*C_Infected * m_pOwnerInfected;*/
	int m_nActiveWound;
	int m_nDebugId;
	
	CSyncCreator *m_pSyncCreator; 
	
};

#endif