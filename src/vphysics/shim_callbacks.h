// Reverse adapters: the stock module calls back through SDK 2013 interfaces, the game implements
// 2019 ones. Each adapter translates stock objects and the game data the stock side carries back
// into the 2019 objects the game knows. The 2019 names are global-qualified: inside a class derived
// from a stock interface, the base's injected class name would otherwise win.

#ifndef VPHYSICS_SHIM_CALLBACKS_H
#define VPHYSICS_SHIM_CALLBACKS_H
#ifdef _WIN32
#pragma once
#endif

#include "shim_common.h"
#include "shim_object.h"
#include "shim_wrappers.h"

namespace vps
{

inline ::IPhysicsObject *WrapObject( stock::IPhysicsObject *pObject )
{
	return CPhysicsObjectShim::FromStock( pObject );
}

// The stock side stores the wrapper in its game data; the game must see its own pointer again.
inline void *UnwrapGameData( void *pStockGameData )
{
	CPhysicsObjectShim *pObject = static_cast<CPhysicsObjectShim *>( pStockGameData );
	return pObject ? pObject->GetGameData() : NULL;
}

class CPhysicsCollisionEventAdapter : public stock::IPhysicsCollisionEvent
{
public:
	explicit CPhysicsCollisionEventAdapter( ::IPhysicsCollisionEvent *pEvent ) : m_pEvent( pEvent ) {}

	void SetEvent( ::IPhysicsCollisionEvent *pEvent ) { m_pEvent = pEvent; }

	virtual void PreCollision( stock::vcollisionevent_t *pEvent ) override;
	virtual void PostCollision( stock::vcollisionevent_t *pEvent ) override;
	virtual void Friction( stock::IPhysicsObject *pObject, float energy, int surfaceProps, int surfacePropsHit,
	    stock::IPhysicsCollisionData *pData ) override;
	virtual void StartTouch( stock::IPhysicsObject *pObject1, stock::IPhysicsObject *pObject2,
	    stock::IPhysicsCollisionData *pTouchData ) override;
	virtual void EndTouch( stock::IPhysicsObject *pObject1, stock::IPhysicsObject *pObject2,
	    stock::IPhysicsCollisionData *pTouchData ) override;
	virtual void FluidStartTouch( stock::IPhysicsObject *pObject,
	    stock::IPhysicsFluidController *pFluid ) override;
	virtual void FluidEndTouch( stock::IPhysicsObject *pObject,
	    stock::IPhysicsFluidController *pFluid ) override;
	virtual void PostSimulationFrame() override;
	virtual void ObjectEnterTrigger( stock::IPhysicsObject *pTrigger, stock::IPhysicsObject *pObject ) override;
	virtual void ObjectLeaveTrigger( stock::IPhysicsObject *pTrigger, stock::IPhysicsObject *pObject ) override;

private:
	void Translate( const stock::vcollisionevent_t &stockEvent, ::vcollisionevent_t &event ) const;

	::IPhysicsCollisionEvent *m_pEvent;
};

class CPhysicsObjectEventAdapter : public stock::IPhysicsObjectEvent
{
public:
	explicit CPhysicsObjectEventAdapter( ::IPhysicsObjectEvent *pEvent ) : m_pEvent( pEvent ) {}

	void SetEvent( ::IPhysicsObjectEvent *pEvent ) { m_pEvent = pEvent; }

	virtual void ObjectWake( stock::IPhysicsObject *pObject ) override;
	virtual void ObjectSleep( stock::IPhysicsObject *pObject ) override;

private:
	::IPhysicsObjectEvent *m_pEvent;
};

class CPhysicsConstraintEventAdapter : public stock::IPhysicsConstraintEvent
{
public:
	explicit CPhysicsConstraintEventAdapter( ::IPhysicsConstraintEvent *pEvent ) : m_pEvent( pEvent ) {}

	void SetEvent( ::IPhysicsConstraintEvent *pEvent ) { m_pEvent = pEvent; }

	virtual void ConstraintBroken( stock::IPhysicsConstraint *pConstraint ) override;

private:
	::IPhysicsConstraintEvent *m_pEvent;
};

class CPhysicsCollisionSolverAdapter : public stock::IPhysicsCollisionSolver
{
public:
	explicit CPhysicsCollisionSolverAdapter( ::IPhysicsCollisionSolver *pSolver ) : m_pSolver( pSolver ) {}

	void SetSolver( ::IPhysicsCollisionSolver *pSolver ) { m_pSolver = pSolver; }

	virtual int ShouldCollide( stock::IPhysicsObject *pObj0, stock::IPhysicsObject *pObj1,
	    void *pGameData0, void *pGameData1 ) override;
	virtual int ShouldSolvePenetration( stock::IPhysicsObject *pObj0, stock::IPhysicsObject *pObj1,
	    void *pGameData0, void *pGameData1, float dt ) override;
	virtual bool ShouldFreezeObject( stock::IPhysicsObject *pObject ) override;
	virtual int AdditionalCollisionChecksThisTick( int currentChecksDone ) override;
	virtual bool ShouldFreezeContacts( stock::IPhysicsObject **pObjectList, int objectCount ) override;

private:
	::IPhysicsCollisionSolver *m_pSolver;
	CUtlVector<::IPhysicsObject *> m_Contacts;
};

class CPhysicsMotionEventAdapter : public stock::IMotionEvent
{
public:
	explicit CPhysicsMotionEventAdapter( ::IMotionEvent *pEvent ) : m_pEvent( pEvent ) {}

	void SetEvent( ::IMotionEvent *pEvent ) { m_pEvent = pEvent; }

	void SetOwner( CPhysicsMotionControllerShim *pOwner ) { m_pOwner = pOwner; }

	virtual simresult_e Simulate( stock::IPhysicsMotionController *pController,
	    stock::IPhysicsObject *pObject, float deltaTime, Vector &linear,
	    AngularImpulse &angular ) override;

private:
	::IMotionEvent *m_pEvent;
	CPhysicsMotionControllerShim *m_pOwner = NULL;
};

class CPhysicsPlayerControllerEventAdapter : public stock::IPhysicsPlayerControllerEvent
{
public:
	explicit CPhysicsPlayerControllerEventAdapter( ::IPhysicsPlayerControllerEvent *pEvent )
	    : m_pEvent( pEvent )
	{
	}

	void SetEvent( ::IPhysicsPlayerControllerEvent *pEvent ) { m_pEvent = pEvent; }

	virtual int ShouldMoveTo( stock::IPhysicsObject *pObject, const Vector &position ) override;

private:
	::IPhysicsPlayerControllerEvent *m_pEvent;
};

// Reused per TraceRay/SweepCollideable call: the filter is set before each call.
class CPhysicsTraceFilterAdapter : public stock::IPhysicsTraceFilter
{
public:
	void SetFilter( ::IPhysicsTraceFilter *pFilter ) { m_pFilter = pFilter; }

	virtual bool ShouldHitObject( stock::IPhysicsObject *pObject, int contentsMask ) override
	{
		return m_pFilter ? m_pFilter->ShouldHitObject( WrapObject( pObject ), contentsMask ) : true;
	}

	virtual stock::PhysicsTraceType_t GetTraceType() const override
	{
		if ( !m_pFilter )
		{
			return stock::VPHYSICS_TRACE_EVERYTHING;
		}

		return static_cast<stock::PhysicsTraceType_t>( m_pFilter->GetTraceType() );
	}

private:
	::IPhysicsTraceFilter *m_pFilter = NULL;
};

} // namespace vps

#endif // VPHYSICS_SHIM_CALLBACKS_H
