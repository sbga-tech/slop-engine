// Wrappers that carry no translation of their own, plus the key parser's solid_t translation.

#include "shim_wrappers.h"

#include "shim_callbacks.h"

namespace vps
{

// The two solid_t layouts differ: 2019 moved index behind the names and added contents.
static void SolidToStock( const solid_t &solid, stock::solid_t &stockSolid )
{
	memcpy( stockSolid.name, solid.name, sizeof( stockSolid.name ) );
	memcpy( stockSolid.parent, solid.parent, sizeof( stockSolid.parent ) );
	memcpy( stockSolid.surfaceprop, solid.surfaceprop, sizeof( stockSolid.surfaceprop ) );
	stockSolid.massCenterOverride = solid.massCenterOverride;
	stockSolid.index = solid.index;
	ObjectParamsToStock( solid.params, stockSolid.params );
}

static void SolidFromStock( const stock::solid_t &stockSolid, solid_t &solid )
{
	memcpy( solid.name, stockSolid.name, sizeof( solid.name ) );
	memcpy( solid.parent, stockSolid.parent, sizeof( solid.parent ) );
	memcpy( solid.surfaceprop, stockSolid.surfaceprop, sizeof( solid.surfaceprop ) );
	solid.massCenterOverride = stockSolid.massCenterOverride;
	solid.index = stockSolid.index;
	ObjectParamsFromStock( stockSolid.params, solid.params );
}

void CStockSolidKeyHandler::SyncTo2019()
{
	SolidFromStock( *m_pStockSolid, *m_pSolid );
}

void CStockSolidKeyHandler::SyncToStock()
{
	SolidToStock( *m_pSolid, *m_pStockSolid );
}

void CStockSolidKeyHandler::SetDefaults( void *pData )
{
	Assert( pData == m_pStockSolid );
	SyncTo2019();
	m_pHandler->SetDefaults( m_pSolid );
	SyncToStock();
}

void CStockSolidKeyHandler::ParseKeyValue( void *pData, const char *pKey, const char *pValue )
{
	Assert( pData == m_pStockSolid );
	SyncTo2019();
	m_pHandler->ParseKeyValue( m_pSolid, pKey, pValue );
	SyncToStock();
}

void CVPhysicsKeyParserShim::ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler *unknownKeyHandler )
{
	stock::solid_t stockSolid;
	SolidToStock( *pSolid, stockSolid );

	if ( unknownKeyHandler )
	{
		m_SolidHandler.Begin( pSolid, &stockSolid, unknownKeyHandler );
		m_pStock->ParseSolid( &stockSolid, &m_SolidHandler );
	}
	else
	{
		m_pStock->ParseSolid( &stockSolid, NULL );
	}

	SolidFromStock( stockSolid, *pSolid );
}

void CVPhysicsKeyParserShim::Destroy()
{
	stock::IPhysicsCollision *pCollision = m_pStockCollision;
	stock::IVPhysicsKeyParser *pParser = m_pStock;
	m_pStockCollision = NULL;
	m_pStock = NULL;

	if ( pCollision && pParser )
	{
		pCollision->VPhysicsKeyParserDestroy( pParser );
	}

	delete this;
}

CPhysicsConstraintShim::CPhysicsConstraintShim( CPhysicsEnvironmentShim *pEnvironment,
    stock::IPhysicsConstraint *pConstraint )
    : m_pEnvironment( pEnvironment ), m_pStock( pConstraint ), m_pGameData( NULL )
{
	// Keeps stock -> wrapper lookup one load, like objects.
	m_pStock->SetGameData( this );
}

CPhysicsMotionControllerShim::CPhysicsMotionControllerShim( CPhysicsEnvironmentShim *pEnvironment,
    IMotionEvent *pHandler )
    : m_pEnvironment( pEnvironment ),
      m_pStock( NULL ),
      m_pEventAdapter( new CPhysicsMotionEventAdapter( pHandler ) )
{
	m_pEventAdapter->SetOwner( this );
}

CPhysicsMotionControllerShim::~CPhysicsMotionControllerShim()
{
	delete m_pEventAdapter;
}

void CPhysicsMotionControllerShim::SetEventHandler( IMotionEvent *handler )
{
	m_pEventAdapter->SetEvent( handler );
}

void CPhysicsMotionControllerShim::GetObjects( IPhysicsObject **pObjectList )
{
	int nCount = m_pStock->CountObjects();
	m_Objects.SetCount( nCount );
	if ( nCount )
	{
		m_pStock->GetObjects( m_Objects.Base() );
	}

	for ( int i = 0; i < nCount; i++ )
	{
		pObjectList[i] = CPhysicsObjectShim::FromStock( m_Objects[i] );
	}
}

CPhysicsPlayerControllerShim::CPhysicsPlayerControllerShim( CPhysicsEnvironmentShim *pEnvironment,
    stock::IPhysicsPlayerController *pController )
    : m_pEnvironment( pEnvironment ),
      m_pStock( pController ),
      m_pEventAdapter( new CPhysicsPlayerControllerEventAdapter( NULL ) )
{
}

CPhysicsPlayerControllerShim::~CPhysicsPlayerControllerShim()
{
	delete m_pEventAdapter;
}

void CPhysicsPlayerControllerShim::SetEventHandler( IPhysicsPlayerControllerEvent *handler )
{
	m_pEventAdapter->SetEvent( handler );
	m_pStock->SetEventHandler( handler ? m_pEventAdapter : NULL );
}

} // namespace vps
