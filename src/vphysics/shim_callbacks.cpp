// The reverse adapters: stock calls in, 2019 game handlers out.

#include "shim_callbacks.h"

namespace vps
{

void CPhysicsCollisionEventAdapter::Translate( const stock::vcollisionevent_t &stockEvent,
    vcollisionevent_t &event ) const
{
	event.pObjects[0] = WrapObject( stockEvent.pObjects[0] );
	event.pObjects[1] = WrapObject( stockEvent.pObjects[1] );
	event.surfaceProps[0] = stockEvent.surfaceProps[0];
	event.surfaceProps[1] = stockEvent.surfaceProps[1];
	event.isCollision = stockEvent.isCollision;
	event.isShadowCollision = stockEvent.isShadowCollision;
	event.deltaCollisionTime = stockEvent.deltaCollisionTime;
	event.collisionSpeed = stockEvent.collisionSpeed;
	event.pInternalData = reinterpret_cast<IPhysicsCollisionData *>( stockEvent.pInternalData );
}

void CPhysicsCollisionEventAdapter::PreCollision( stock::vcollisionevent_t *pEvent )
{
	if ( !m_pEvent )
	{
		return;
	}

	vcollisionevent_t event;
	Translate( *pEvent, event );
	m_pEvent->PreCollision( &event );
}

void CPhysicsCollisionEventAdapter::PostCollision( stock::vcollisionevent_t *pEvent )
{
	if ( !m_pEvent )
	{
		return;
	}

	vcollisionevent_t event;
	Translate( *pEvent, event );
	m_pEvent->PostCollision( &event );
}

void CPhysicsCollisionEventAdapter::Friction( stock::IPhysicsObject *pObject, float energy, int surfaceProps,
    int surfacePropsHit, stock::IPhysicsCollisionData *pData )
{
	if ( m_pEvent )
	{
		m_pEvent->Friction( WrapObject( pObject ), energy, surfaceProps, surfacePropsHit,
		    reinterpret_cast<IPhysicsCollisionData *>( pData ) );
	}
}

void CPhysicsCollisionEventAdapter::StartTouch( stock::IPhysicsObject *pObject1,
    stock::IPhysicsObject *pObject2, stock::IPhysicsCollisionData *pTouchData )
{
	if ( m_pEvent )
	{
		m_pEvent->StartTouch( WrapObject( pObject1 ), WrapObject( pObject2 ),
		    reinterpret_cast<IPhysicsCollisionData *>( pTouchData ) );
	}
}

void CPhysicsCollisionEventAdapter::EndTouch( stock::IPhysicsObject *pObject1, stock::IPhysicsObject *pObject2,
    stock::IPhysicsCollisionData *pTouchData )
{
	if ( m_pEvent )
	{
		m_pEvent->EndTouch( WrapObject( pObject1 ), WrapObject( pObject2 ),
		    reinterpret_cast<IPhysicsCollisionData *>( pTouchData ) );
	}
}

void CPhysicsCollisionEventAdapter::FluidStartTouch( stock::IPhysicsObject *pObject,
    stock::IPhysicsFluidController *pFluid )
{
	if ( m_pEvent )
	{
		m_pEvent->FluidStartTouch( WrapObject( pObject ),
		    reinterpret_cast<IPhysicsFluidController *>( pFluid ) );
	}
}

void CPhysicsCollisionEventAdapter::FluidEndTouch( stock::IPhysicsObject *pObject,
    stock::IPhysicsFluidController *pFluid )
{
	if ( m_pEvent )
	{
		m_pEvent->FluidEndTouch( WrapObject( pObject ),
		    reinterpret_cast<IPhysicsFluidController *>( pFluid ) );
	}
}

void CPhysicsCollisionEventAdapter::PostSimulationFrame()
{
	if ( m_pEvent )
	{
		m_pEvent->PostSimulationFrame();
	}
}

void CPhysicsCollisionEventAdapter::ObjectEnterTrigger( stock::IPhysicsObject *pTrigger,
    stock::IPhysicsObject *pObject )
{
	if ( m_pEvent )
	{
		m_pEvent->ObjectEnterTrigger( WrapObject( pTrigger ), WrapObject( pObject ) );
	}
}

void CPhysicsCollisionEventAdapter::ObjectLeaveTrigger( stock::IPhysicsObject *pTrigger,
    stock::IPhysicsObject *pObject )
{
	if ( m_pEvent )
	{
		m_pEvent->ObjectLeaveTrigger( WrapObject( pTrigger ), WrapObject( pObject ) );
	}
}

void CPhysicsObjectEventAdapter::ObjectWake( stock::IPhysicsObject *pObject )
{
	if ( m_pEvent )
	{
		m_pEvent->ObjectWake( WrapObject( pObject ) );
	}
}

void CPhysicsObjectEventAdapter::ObjectSleep( stock::IPhysicsObject *pObject )
{
	if ( m_pEvent )
	{
		m_pEvent->ObjectSleep( WrapObject( pObject ) );
	}
}

void CPhysicsConstraintEventAdapter::ConstraintBroken( stock::IPhysicsConstraint *pConstraint )
{
	if ( !m_pEvent )
	{
		return;
	}

	// A constraint wrapper stores itself in the stock constraint's game data.
	CPhysicsConstraintShim *pShim = pConstraint
		? static_cast<CPhysicsConstraintShim *>( pConstraint->GetGameData() ) : NULL;
	m_pEvent->ConstraintBroken( pShim );
}

int CPhysicsCollisionSolverAdapter::ShouldCollide( stock::IPhysicsObject *pObj0, stock::IPhysicsObject *pObj1,
    void *pGameData0, void *pGameData1 )
{
	if ( !m_pSolver )
	{
		return 1;
	}

	return m_pSolver->ShouldCollide( WrapObject( pObj0 ), WrapObject( pObj1 ),
	    UnwrapGameData( pGameData0 ), UnwrapGameData( pGameData1 ) );
}

int CPhysicsCollisionSolverAdapter::ShouldSolvePenetration( stock::IPhysicsObject *pObj0,
    stock::IPhysicsObject *pObj1, void *pGameData0, void *pGameData1, float dt )
{
	if ( !m_pSolver )
	{
		return 1;
	}

	return m_pSolver->ShouldSolvePenetration( WrapObject( pObj0 ), WrapObject( pObj1 ),
	    UnwrapGameData( pGameData0 ), UnwrapGameData( pGameData1 ), dt );
}

bool CPhysicsCollisionSolverAdapter::ShouldFreezeObject( stock::IPhysicsObject *pObject )
{
	return m_pSolver ? m_pSolver->ShouldFreezeObject( WrapObject( pObject ) ) : false;
}

int CPhysicsCollisionSolverAdapter::AdditionalCollisionChecksThisTick( int currentChecksDone )
{
	return m_pSolver ? m_pSolver->AdditionalCollisionChecksThisTick( currentChecksDone ) : 0;
}

bool CPhysicsCollisionSolverAdapter::ShouldFreezeContacts( stock::IPhysicsObject **pObjectList, int objectCount )
{
	if ( !m_pSolver )
	{
		return false;
	}

	m_Contacts.SetCount( objectCount );
	for ( int i = 0; i < objectCount; i++ )
	{
		m_Contacts[i] = WrapObject( pObjectList[i] );
	}

	return m_pSolver->ShouldFreezeContacts( m_Contacts.Base(), objectCount );
}

stock::IMotionEvent::simresult_e CPhysicsMotionEventAdapter::Simulate(
    stock::IPhysicsMotionController *pController, stock::IPhysicsObject *pObject, float deltaTime, Vector &linear,
    AngularImpulse &angular )
{
	if ( !m_pEvent )
	{
		return SIM_NOTHING;
	}

	return static_cast<simresult_e>(
	    m_pEvent->Simulate( m_pOwner, WrapObject( pObject ), deltaTime, linear, angular ) );
}

int CPhysicsPlayerControllerEventAdapter::ShouldMoveTo( stock::IPhysicsObject *pObject, const Vector &position )
{
	return m_pEvent ? m_pEvent->ShouldMoveTo( WrapObject( pObject ), position ) : 0;
}

} // namespace vps
