//========= Copyright c 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose:  the interface to the old and new physics ragdoll glue code between Entity and Physics systems
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//=============================================================================//

#ifndef RAGDOLL_INTERFACE_H
#define RAGDOLL_INTERFACE_H


#ifdef CLIENT_DLL 
	class C_BaseEntity;
#else
	class CBaseEntity;
#endif

class CStudioHdr;
struct mstudiobone_t;
class Vector;
class IPhysicsObject;
class CBoneAccessor;

abstract_class IRagdoll
{
public:
	virtual ~IRagdoll() {}

#ifdef CLIENT_DLL 
	typedef class C_BaseEntity CBaseEntity;
#endif

	virtual void RagdollBone( CBaseEntity *ent, const mstudiobone_t *pbones, int boneCount, bool *boneSimulated, CBoneAccessor &pBoneToWorld ) = 0;
	virtual const Vector& GetRagdollOrigin( ) = 0;
	virtual void GetRagdollBounds( Vector &mins, Vector &maxs ) = 0;
	virtual int RagdollBoneCount() const = 0;
	virtual IPhysicsObject *GetElement( int elementNum ) = 0;
	virtual void DrawWireframe( void ) = 0;
	virtual bool VPhysicsUpdate( IPhysicsObject *pObject ) = 0;
	virtual bool AllowStretch() const = 0;
	virtual void BuildRagdollBounds( CBaseEntity *ent ) = 0;

	virtual bool SolvePenetrations(IPhysicsObject *pObj0, IPhysicsObject *pObj1) = 0;
	virtual datamap_t *GetDataMap() = 0;
	virtual void ResetRagdollSleepAfterTime(void) = 0;
	virtual float GetLastVPhysicsUpdateTime() const = 0;

	ragdoll_t *GetRagdoll( void ) {return NULL;} // the old ragdoll needs this for now
	virtual int GetRootBone() const = 0;

	virtual void Init( 
		CBaseEntity *ent, 
		CBaseEntity *pOwner,
		CStudioHdr *pstudiohdr, 
		const Vector &forceVector, 
		int forceBone, 
		const matrix3x4_t *pDeltaBones0, 
		const matrix3x4_t *pDeltaBones1, 
		const matrix3x4_t *pCurrentBonePosition, 
		float boneDt,
		float flScale ) = 0;
	virtual bool IsValid()const = 0;

	virtual int GetActiveWound( int iWound ) { return -1; }
	virtual void AddExplosionImpulseFrom(const Vector &vecEpicenter) {}
};

extern IRagdoll *CreateRagdoll();
extern IRagdoll *CreateRagdoll2();

#endif