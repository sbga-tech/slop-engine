// Object wrapper: the stock pointer, the game's data pointer and the 2019-only state.

#include "shim_object.h"

#include "shim_environment.h"

namespace vps
{

CPhysicsObjectShim::CPhysicsObjectShim( CPhysicsEnvironmentShim *pEnvironment, void *pGameData )
    : m_pStock( NULL ),
      m_pEnvironment( pEnvironment ),
      m_pGameData( pGameData ),
      m_bUseAlternateGravity( false ),
      m_CollisionHints( 0 )
{
}

CPhysicsObjectShim *CPhysicsObjectShim::Attach( stock::IPhysicsObject *pObject )
{
	m_pStock = pObject;
	m_pEnvironment->AddObject( this );
	return this;
}

void CPhysicsObjectShim::SetUseAlternateGravity( bool bSet )
{
	m_bUseAlternateGravity = bSet;

	// The flag picks the alternate vector instead of the environment's gravity, so the stock
	// solver must not add its own on top of the impulse the shim applies in Simulate().
	m_pStock->EnableGravity( !bSet );
}

bool CPhysicsObjectShim::AcceptsTarget( bool bFinite ) const
{
	static bool s_bWarned = false;
	if ( !bFinite && !s_bWarned )
	{
		s_bWarned = true;
		Warning( "vphysics shim: refused a non-finite position for %s\n", m_pStock->GetName() );
	}
	return bFinite;
}

bool CPhysicsObjectShim::GetContactPoint( Vector *contactPoint, IPhysicsObject **contactObject ) const
{
	stock::IPhysicsObject *pStockObject = NULL;
	bool bResult = m_pStock->GetContactPoint( contactPoint, contactObject ? &pStockObject : NULL );
	if ( contactObject )
	{
		*contactObject = FromStock( pStockObject );
	}
	return bResult;
}

IPhysicsFrictionSnapshot *CPhysicsObjectShim::CreateFrictionSnapshot()
{
	return new CPhysicsFrictionSnapshotShim( m_pStock->CreateFrictionSnapshot() );
}

void CPhysicsObjectShim::DestroyFrictionSnapshot( IPhysicsFrictionSnapshot *pSnapshot )
{
	CPhysicsFrictionSnapshotShim *pShim = static_cast<CPhysicsFrictionSnapshotShim *>( pSnapshot );
	m_pStock->DestroyFrictionSnapshot( pShim->StockSnapshot() );
	delete pShim;
}

} // namespace vps
