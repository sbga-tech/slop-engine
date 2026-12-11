// 2019 IPhysicsEnvironment in front of a stock SDK 2013 environment. One wrapper per environment,
// one wrapper per object it creates; the 2019-only methods are the environment's own state.

#ifndef VPHYSICS_SHIM_ENVIRONMENT_H
#define VPHYSICS_SHIM_ENVIRONMENT_H
#ifdef _WIN32
#pragma once
#endif

#include "shim_common.h"
#include "shim_object.h"
#include "shim_callbacks.h"

namespace vps
{

class CPhysicsEnvironmentShim : public IPhysicsEnvironment
{
public:
	CPhysicsEnvironmentShim( stock::IPhysicsEnvironment *pEnvironment );
	virtual ~CPhysicsEnvironmentShim();

	stock::IPhysicsEnvironment *StockEnvironment() const { return m_pStock; }

	// Object registry: alternate gravity walks it, destroy unregisters.
	void AddObject( CPhysicsObjectShim *pObject );
	void RemoveObject( CPhysicsObjectShim *pObject );

	virtual void SetDebugOverlay( CreateInterfaceFn debugOverlayFactory ) override;
	virtual IVPhysicsDebugOverlay *GetDebugOverlay() override;

	virtual void SetGravity( const Vector &gravityVector ) override { m_pStock->SetGravity( gravityVector ); }

	virtual void GetGravity( Vector *pGravityVector ) const override { m_pStock->GetGravity( pGravityVector ); }

	virtual void SetAirDensity( float density ) override { m_pStock->SetAirDensity( density ); }

	virtual float GetAirDensity() const override { return m_pStock->GetAirDensity(); }

	virtual IPhysicsObject *CreatePolyObject( const CPhysCollide *pCollisionModel, int materialIndex,
	    const Vector &position, const QAngle &angles, objectparams_t *pParams ) override;
	virtual IPhysicsObject *CreatePolyObjectStatic( const CPhysCollide *pCollisionModel, int materialIndex,
	    const Vector &position, const QAngle &angles, objectparams_t *pParams ) override;
	virtual IPhysicsObject *CreateSphereObject( float radius, int materialIndex, const Vector &position,
	    const QAngle &angles, objectparams_t *pParams, bool isStatic ) override;
	virtual void DestroyObject( IPhysicsObject *pObject ) override;

	virtual IPhysicsFluidController *CreateFluidController( IPhysicsObject *pFluidObject,
	    fluidparams_t *pParams ) override;
	virtual void DestroyFluidController( IPhysicsFluidController *pFluidController ) override;

	virtual IPhysicsSpring *CreateSpring( IPhysicsObject *pObjectStart, IPhysicsObject *pObjectEnd,
	    springparams_t *pParams ) override;
	virtual void DestroySpring( IPhysicsSpring *pSpring ) override;

	virtual IPhysicsConstraint *CreateRagdollConstraint( IPhysicsObject *pReferenceObject,
	    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup,
	    const constraint_ragdollparams_t &ragdoll ) override;
	virtual IPhysicsConstraint *CreateHingeConstraint( IPhysicsObject *pReferenceObject,
	    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup,
	    const constraint_hingeparams_t &hinge ) override;
	virtual IPhysicsConstraint *CreateFixedConstraint( IPhysicsObject *pReferenceObject,
	    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup,
	    const constraint_fixedparams_t &fixed ) override;
	virtual IPhysicsConstraint *CreateSlidingConstraint( IPhysicsObject *pReferenceObject,
	    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup,
	    const constraint_slidingparams_t &sliding ) override;
	virtual IPhysicsConstraint *CreateBallsocketConstraint( IPhysicsObject *pReferenceObject,
	    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup,
	    const constraint_ballsocketparams_t &ballsocket ) override;
	virtual IPhysicsConstraint *CreatePulleyConstraint( IPhysicsObject *pReferenceObject,
	    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup,
	    const constraint_pulleyparams_t &pulley ) override;
	virtual IPhysicsConstraint *CreateLengthConstraint( IPhysicsObject *pReferenceObject,
	    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup,
	    const constraint_lengthparams_t &length ) override;
	virtual void DestroyConstraint( IPhysicsConstraint *pConstraint ) override;

	virtual IPhysicsConstraintGroup *CreateConstraintGroup( const constraint_groupparams_t &groupParams ) override;
	virtual void DestroyConstraintGroup( IPhysicsConstraintGroup *pGroup ) override;

	virtual IPhysicsShadowController *CreateShadowController( IPhysicsObject *pObject, bool allowTranslation,
	    bool allowRotation ) override;
	virtual void DestroyShadowController( IPhysicsShadowController *pController ) override;

	virtual IPhysicsPlayerController *CreatePlayerController( IPhysicsObject *pObject ) override;
	virtual void DestroyPlayerController( IPhysicsPlayerController *pController ) override;

	virtual IPhysicsMotionController *CreateMotionController( IMotionEvent *pHandler ) override;
	virtual void DestroyMotionController( IPhysicsMotionController *pController ) override;

	virtual IPhysicsVehicleController *CreateVehicleController( IPhysicsObject *pVehicleBodyObject,
	    const vehicleparams_t &params, unsigned int nVehicleType, IPhysicsGameTrace *pGameTrace ) override;
	virtual void DestroyVehicleController( IPhysicsVehicleController *pController ) override;

	virtual void SetCollisionSolver( IPhysicsCollisionSolver *pSolver ) override;

	virtual void Simulate( float deltaTime ) override;

	virtual bool IsInSimulation() const override { return m_pStock->IsInSimulation(); }

	virtual float GetSimulationTimestep() const override { return m_pStock->GetSimulationTimestep(); }

	virtual void SetSimulationTimestep( float timestep ) override { m_pStock->SetSimulationTimestep( timestep ); }

	virtual float GetSimulationTime() const override { return m_pStock->GetSimulationTime(); }

	virtual void ResetSimulationClock() override { m_pStock->ResetSimulationClock(); }

	virtual float GetNextFrameTime() const override { return m_pStock->GetNextFrameTime(); }

	virtual void SetCollisionEventHandler( IPhysicsCollisionEvent *pCollisionEvents ) override;
	virtual void SetObjectEventHandler( IPhysicsObjectEvent *pObjectEvents ) override;
	virtual void SetConstraintEventHandler( IPhysicsConstraintEvent *pConstraintEvents ) override;

	virtual void SetQuickDelete( bool bQuick ) override { m_pStock->SetQuickDelete( bQuick ); }

	virtual int GetActiveObjectCount() const override { return m_pStock->GetActiveObjectCount(); }

	virtual void GetActiveObjects( IPhysicsObject **pOutputObjectList ) const override;
	virtual const IPhysicsObject **GetObjectList( int *pOutputObjectCount ) const override;
	virtual bool TransferObject( IPhysicsObject *pObject, IPhysicsEnvironment *pDestinationEnvironment ) override;

	virtual void CleanupDeleteList() override;

	virtual void EnableDeleteQueue( bool enable ) override;

	// Save and restore are not carried through the shim; L4D2 has no save games.
	virtual bool Save( const physsaveparams_t &params ) override { return false; }

	virtual void PreRestore( const physprerestoreparams_t &params ) override {}

	virtual bool Restore( const physrestoreparams_t &params ) override { return false; }

	virtual void PostRestore() override {}

	virtual bool IsCollisionModelUsed( CPhysCollide *pCollide ) const override
	{
		return m_pStock->IsCollisionModelUsed( ToStock( pCollide ) );
	}

	virtual void TraceRay( const Ray_t &ray, unsigned int fMask, IPhysicsTraceFilter *pTraceFilter,
	    trace_t *pTrace ) override;
	virtual void SweepCollideable( const CPhysCollide *pCollide, const Vector &vecAbsStart,
	    const Vector &vecAbsEnd, const QAngle &vecAngles, unsigned int fMask,
	    IPhysicsTraceFilter *pTraceFilter, trace_t *pTrace ) override;

	virtual void GetPerformanceSettings( physics_performanceparams_t *pOutput ) const override;
	virtual void SetPerformanceSettings( const physics_performanceparams_t *pSettings ) override;
	virtual void ReadStats( physics_stats_t *pOutput ) override;

	virtual void ClearStats() override { m_pStock->ClearStats(); }

	virtual unsigned int GetObjectSerializeSize( IPhysicsObject *pObject ) const override;
	virtual void SerializeObjectToBuffer( IPhysicsObject *pObject, unsigned char *pBuffer,
	    unsigned int bufferSize ) override;
	virtual IPhysicsObject *UnserializeObjectFromBuffer( void *pGameData, unsigned char *pBuffer,
	    unsigned int bufferSize, bool enableCollisions ) override;

	virtual void EnableConstraintNotify( bool bEnable ) override { m_pStock->EnableConstraintNotify( bEnable ); }

	virtual void DebugCheckContacts() override { m_pStock->DebugCheckContacts(); }

	// 2019-only: wrapper state, applied to the stock objects as the plan's table says.
	virtual void SetAlternateGravity( const Vector &gravityVector ) override
	{
		m_AlternateGravity = gravityVector;
		m_bHasAlternateGravity = true;
	}

	virtual void GetAlternateGravity( Vector *pGravityVector ) const override
	{
		*pGravityVector = m_AlternateGravity;
	}

	// The frame time that runs at most maxTicks more steps: what is left until the next step plus maxTicks steps.
	// The client clamps its physics frame to this (cl_phys_maxticks), so it must not depend on the last frame.
	virtual float GetDeltaFrameTime( int maxTicks ) const override
	{
		return maxTicks * m_pStock->GetSimulationTimestep() +
		    ( m_pStock->GetNextFrameTime() - m_pStock->GetSimulationTime() );
	}

	virtual void ForceObjectsToSleep( IPhysicsObject **pList, int listCount ) override;

	virtual void SetPredicted( bool bPredicted ) override {}

	virtual bool IsPredicted() override { return false; }

	virtual void SetPredictionCommandNum( int iCommandNum ) override {}

	virtual int GetPredictionCommandNum() override { return 0; }

	virtual void DoneReferencingPreviousCommands( int iCommandNum ) override {}

	virtual void RestorePredictedSimulation() override {}

	virtual void DestroyCollideOnDeadObjectFlush( CPhysCollide *pCollide ) override {}

	// Deletes a wrapper the environment handed out and asks the stock module to drop the object.
	void DestroyWrappedConstraint( IPhysicsConstraint *pConstraint );
	void DestroyWrappedConstraintGroup( IPhysicsConstraintGroup *pGroup );
	void DestroyWrappedMotionController( IPhysicsMotionController *pController );
	void DestroyWrappedPlayerController( IPhysicsPlayerController *pController );
	void DestroyWrappedVehicleController( IPhysicsVehicleController *pController );

private:
	void ApplyAlternateGravity( float deltaTime );
	void DeleteDeadObjects();

	stock::IPhysicsEnvironment *m_pStock;

	CUtlVector<CPhysicsObjectShim *> m_Objects;

	// Wrappers of objects the game destroyed but the stock environment still holds on its delete list. Until
	// that list is flushed the stock object keeps colliding and reaching the callbacks with this wrapper as
	// its game data, so the wrapper is freed with it. Main thread, like every environment call.
	CUtlVector<CPhysicsObjectShim *> m_DeadObjects;
	bool m_bQueueDeleteObject;

	// Scratch for the two list calls, which fill a caller-sized array per call.
	mutable CUtlVector<const IPhysicsObject *> m_ObjectList;
	mutable CUtlVector<stock::IPhysicsObject *> m_StockObjectList;

	Vector m_AlternateGravity;
	bool m_bHasAlternateGravity;

	CPhysicsTraceFilterAdapter m_TraceFilterAdapter;
	CPhysicsCollisionEventAdapter *m_pCollisionEvent;
	CPhysicsObjectEventAdapter *m_pObjectEvent;
	CPhysicsConstraintEventAdapter *m_pConstraintEvent;
	CPhysicsCollisionSolverAdapter *m_pCollisionSolver;
};

} // namespace vps

#endif // VPHYSICS_SHIM_ENVIRONMENT_H
