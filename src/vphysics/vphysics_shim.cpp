// Module entry: serves VPhysics031, VPhysicsCollision007 and VPhysicsSurfaceProps001 in front of
// the stock SDK 2013 physics binary, loaded from sdk2013 beside this module.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#include <stdio.h>

#include "tier0/dbg.h"
#include "tier1/interface.h"

#include "vphysics_shim.h"

namespace vps
{

// The stock tier0 must be the one loaded beside the stock physics, not the engine's tier0.dll: the
// stock binary imports CThreadFastMutex::Lock( const uint32, unsigned ), which only that copy
// exports. A private assembly named "tier0" in the stock directory, and a manifest that depends on
// it, makes the loader bind the dependency before it looks at the already loaded module of the
// same name. .tools/setup_physics.ps1 installs that assembly manifest beside the DLLs; the shim
// only depends on it.

static const char *s_pApplicationManifest =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
    "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\">\n"
    "  <assemblyIdentity type=\"win32\" name=\"VPhysicsShim\" version=\"1.0.0.0\" "
    "processorArchitecture=\"amd64\"/>\n"
    "  <dependency>\n"
    "    <dependentAssembly>\n"
    "      <assemblyIdentity type=\"win32\" name=\"tier0\" version=\"1.0.0.0\" "
    "processorArchitecture=\"amd64\"/>\n"
    "    </dependentAssembly>\n"
    "  </dependency>\n"
    "</assembly>\n";

static CPhysicsShim g_PhysicsShim;
static CPhysicsCollisionShim g_CollisionShim;
static CPhysicsSurfacePropsShim g_SurfacePropsShim;

static bool WriteTextFile( const char *pPath, const char *pText )
{
	FILE *pFile = fopen( pPath, "wb" );
	if ( !pFile )
	{
		return false;
	}

	fwrite( pText, 1, strlen( pText ), pFile );
	fclose( pFile );
	return true;
}

static bool FileExists( const char *pPath )
{
	FILE *pFile = fopen( pPath, "rb" );
	if ( !pFile )
	{
		return false;
	}

	fclose( pFile );
	return true;
}

// Directory of this module: the shim always sits in game/bin/x64.
static bool GetThisModule( char *pPath, int pathSize )
{
	HMODULE hModule = NULL;
	if ( !GetModuleHandleExA( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
	         reinterpret_cast<LPCSTR>( &GetThisModule ), &hModule ) )
	{
		return false;
	}

	if ( !GetModuleFileNameA( hModule, pPath, pathSize ) )
	{
		return false;
	}

	return true;
}

static bool GetThisModuleDirectory( char *pDirectory, int directorySize )
{
	if ( !GetThisModule( pDirectory, directorySize ) )
	{
		return false;
	}

	V_StripFilename( pDirectory );
	return true;
}

static HMODULE FindLoadedModule( const char *pFullPath )
{
	HMODULE modules[1024];
	DWORD needed = 0;
	if ( !EnumProcessModules( GetCurrentProcess(), modules, sizeof( modules ), &needed ) )
	{
		return NULL;
	}

	int count = (int)( needed / sizeof( HMODULE ) );
	for ( int i = 0; i < count; i++ )
	{
		char path[MAX_PATH];
		if ( !GetModuleFileNameA( modules[i], path, sizeof( path ) ) )
		{
			continue;
		}

		if ( !V_stricmp( path, pFullPath ) )
		{
			return modules[i];
		}
	}

	return NULL;
}

// The stock tier0 spews through the SDK 2013 callback; 2019 has no such types, so the ABI is
// declared here as SDK 2013 tier0/dbg.h has it.
enum StockSpewType_t
{
	STOCK_SPEW_MESSAGE = 0,
	STOCK_SPEW_WARNING,
	STOCK_SPEW_ASSERT,
	STOCK_SPEW_ERROR,
	STOCK_SPEW_LOG,
};

enum StockSpewRetval_t
{
	STOCK_SPEW_DEBUGGER = 0,
	STOCK_SPEW_CONTINUE,
	STOCK_SPEW_ABORT,
};

typedef StockSpewRetval_t ( *StockSpewOutputFunc_t )( StockSpewType_t, const char * );
typedef StockSpewOutputFunc_t ( *SetStockSpewOutputFunc_t )( StockSpewOutputFunc_t );

// Stock spew goes to the 2019 logging; the stock tier0 still formats the message.
static StockSpewRetval_t __cdecl StockSpewOutput( StockSpewType_t spewType, const char *pMsg )
{
	switch ( spewType )
	{
	case STOCK_SPEW_WARNING:
	case STOCK_SPEW_ASSERT:
		Warning( "%s", pMsg );
		break;
	case STOCK_SPEW_ERROR:
		Error( "%s", pMsg );
		break;
	default:
		Msg( "%s", pMsg );
		break;
	}

	return STOCK_SPEW_CONTINUE;
}

CPhysicsShim::CPhysicsShim()
    : m_hStockPhysics( NULL ),
      m_hActCtx( INVALID_HANDLE_VALUE ),
      m_pStockPhysics( NULL ),
      m_EngineFactory( NULL ),
      m_pCollision( &g_CollisionShim ),
      m_pSurfaceProps( &g_SurfacePropsShim )
{
}

CPhysicsShim::~CPhysicsShim()
{
	Disconnect();
}

CPhysicsShim *PhysicsShim()
{
	return &g_PhysicsShim;
}

CPhysicsCollisionShim *CollisionShim()
{
	return &g_CollisionShim;
}

CPhysicsSurfacePropsShim *SurfacePropsShim()
{
	return &g_SurfacePropsShim;
}

void *StockPhysicsFactory( const char *pName, int *pReturnCode )
{
	void *pResult = NULL;

	if ( !V_stricmp( pName, VPHYSICS_DEBUG_OVERLAY_INTERFACE_VERSION ) )
	{
		// The engine's overlay has the stock shape: pass it through unchanged.
		CreateInterfaceFn pEngineFactory = PhysicsShim()->EngineFactory();
		if ( pEngineFactory )
		{
			pResult = pEngineFactory( pName, NULL );
		}
	}

	if ( pReturnCode )
	{
		*pReturnCode = pResult ? IFACE_OK : IFACE_FAILED;
	}

	return pResult;
}

bool CPhysicsShim::LoadStockModule()
{
	char moduleDirectory[MAX_PATH];
	if ( !GetThisModuleDirectory( moduleDirectory, sizeof( moduleDirectory ) ) )
	{
		Warning( "vphysics shim: cannot find this module's directory\n" );
		return false;
	}

	char stockDirectory[MAX_PATH];
	V_snprintf( stockDirectory, sizeof( stockDirectory ), "%s%s", moduleDirectory,
	    VPHYSICS_SHIM_STOCK_SUBDIR );

	char stockPhysics[MAX_PATH];
	V_snprintf( stockPhysics, sizeof( stockPhysics ), "%s\\vphysics.dll", stockDirectory );

	char stockAssemblyManifest[MAX_PATH];
	V_snprintf( stockAssemblyManifest, sizeof( stockAssemblyManifest ), "%s\\tier0.manifest",
	    stockDirectory );
	if ( !FileExists( stockAssemblyManifest ) )
	{
		Warning( "vphysics shim: missing %s; run .tools/setup_physics.ps1\n", stockAssemblyManifest );
		return false;
	}

	char tempDirectory[MAX_PATH];
	if ( !GetTempPathA( sizeof( tempDirectory ), tempDirectory ) )
	{
		Warning( "vphysics shim: no temp directory\n" );
		return false;
	}

	char applicationManifest[MAX_PATH];
	V_snprintf( applicationManifest, sizeof( applicationManifest ), "%svphysics_shim_%u.manifest",
	    tempDirectory, GetCurrentProcessId() );
	if ( !WriteTextFile( applicationManifest, s_pApplicationManifest ) )
	{
		Warning( "vphysics shim: cannot write %s\n", applicationManifest );
		return false;
	}

	ACTCTXA activationContext = {};
	activationContext.cbSize = sizeof( activationContext );
	activationContext.dwFlags = ACTCTX_FLAG_ASSEMBLY_DIRECTORY_VALID;
	activationContext.lpSource = applicationManifest;
	activationContext.lpAssemblyDirectory = stockDirectory;

	m_hActCtx = CreateActCtxA( &activationContext );
	DeleteFileA( applicationManifest );
	if ( m_hActCtx == INVALID_HANDLE_VALUE )
	{
		Warning( "vphysics shim: cannot create the tier0 redirection context (error %lu)\n",
		    GetLastError() );
		return false;
	}

	ULONG_PTR cookie = 0;
	if ( !ActivateActCtx( m_hActCtx, &cookie ) )
	{
		Warning( "vphysics shim: cannot activate the tier0 redirection context (error %lu)\n",
		    GetLastError() );
		ReleaseActCtx( m_hActCtx );
		m_hActCtx = INVALID_HANDLE_VALUE;
		return false;
	}

	m_hStockPhysics = LoadLibraryExA( stockPhysics, NULL, LOAD_WITH_ALTERED_SEARCH_PATH );
	DeactivateActCtx( 0, cookie );

	if ( !m_hStockPhysics )
	{
		Warning( "vphysics shim: cannot load %s (error %lu)\n", stockPhysics, GetLastError() );
		ReleaseActCtx( m_hActCtx );
		m_hActCtx = INVALID_HANDLE_VALUE;
		return false;
	}

	return true;
}

void CPhysicsShim::ShutdownStockModule()
{
	if ( m_pStockPhysics )
	{
		m_pStockPhysics->Disconnect();
		m_pStockPhysics = NULL;
	}

	m_pCollision->Attach( NULL );
	m_pSurfaceProps->Attach( NULL );

	if ( m_hStockPhysics )
	{
		FreeLibrary( m_hStockPhysics );
		m_hStockPhysics = NULL;
	}

	if ( m_hActCtx != INVALID_HANDLE_VALUE )
	{
		ReleaseActCtx( m_hActCtx );
		m_hActCtx = INVALID_HANDLE_VALUE;
	}
}

bool CPhysicsShim::Connect( CreateInterfaceFn factory )
{
	m_EngineFactory = factory;

	if ( m_pStockPhysics )
	{
		return true;
	}

	if ( !LoadStockModule() )
	{
		return false;
	}

	typedef void *( *StockCreateInterface_t )( const char *, int * );
	StockCreateInterface_t pCreateInterface =
	    reinterpret_cast<StockCreateInterface_t>( GetProcAddress( m_hStockPhysics, "CreateInterface" ) );
	if ( !pCreateInterface )
	{
		Warning( "vphysics shim: stock module has no CreateInterface\n" );
		ShutdownStockModule();
		return false;
	}

	m_pStockPhysics = static_cast<stock::IPhysics *>(
	    pCreateInterface( VPHYSICS_INTERFACE_VERSION, NULL ) );
	m_pCollision->Attach( static_cast<stock::IPhysicsCollision *>(
	    pCreateInterface( VPHYSICS_COLLISION_INTERFACE_VERSION, NULL ) ) );
	m_pSurfaceProps->Attach( static_cast<stock::IPhysicsSurfaceProps *>(
	    pCreateInterface( VPHYSICS_SURFACEPROPS_INTERFACE_VERSION, NULL ) ) );

	if ( !m_pStockPhysics || !m_pCollision->StockCollision() || !m_pSurfaceProps->StockSurfaceProps() )
	{
		Warning( "vphysics shim: stock module did not serve the physics interfaces\n" );
		ShutdownStockModule();
		return false;
	}

	if ( !m_pStockPhysics->Connect( StockPhysicsFactory ) )
	{
		Warning( "vphysics shim: stock physics refused to connect\n" );
		ShutdownStockModule();
		return false;
	}

	if ( m_pStockPhysics->Init() != stock::INIT_OK )
	{
		Warning( "vphysics shim: stock physics failed to initialise\n" );
		ShutdownStockModule();
		return false;
	}

	// Route the stock tier0's spew into the 2019 logging.
	char moduleDirectory[MAX_PATH];
	char stockTier0[MAX_PATH];
	if ( GetThisModuleDirectory( moduleDirectory, sizeof( moduleDirectory ) ) )
	{
		V_snprintf( stockTier0, sizeof( stockTier0 ), "%s\\%s", moduleDirectory,
		    VPHYSICS_SHIM_STOCK_TIER0 );
		HMODULE hStockTier0 = FindLoadedModule( stockTier0 );
		if ( hStockTier0 )
		{
			SetStockSpewOutputFunc_t pSetSpewOutputFunc =
			    reinterpret_cast<SetStockSpewOutputFunc_t>( GetProcAddress( hStockTier0, "SpewOutputFunc" ) );
			if ( pSetSpewOutputFunc )
			{
				pSetSpewOutputFunc( StockSpewOutput );
			}
		}
	}

	return true;
}

void CPhysicsShim::Disconnect()
{
	// Environments are the engine's to destroy before Disconnect.
	for ( int i = 0; i < m_Environments.Count(); i++ )
	{
		delete m_Environments[i];
	}
	m_Environments.RemoveAll();

	ShutdownStockModule();
}

void *CPhysicsShim::QueryInterface( const char *pInterfaceName )
{
	if ( !V_stricmp( pInterfaceName, VPHYSICS_INTERFACE_VERSION ) )
	{
		return static_cast<IPhysics *>( this );
	}

	// The engine hands the game DLL g_AppSystemFactory as its physics factory (engine/sv_main.cpp), so the
	// collision and surface-props interfaces have to be answered here as well as through the module's
	// exported CreateInterface; CPhysicsHook::Init asks for all three and fails without them.
	if ( !V_stricmp( pInterfaceName, VPHYSICS_COLLISION_INTERFACE_VERSION ) )
	{
		return static_cast<IPhysicsCollision *>( m_pCollision );
	}

	if ( !V_stricmp( pInterfaceName, VPHYSICS_SURFACEPROPS_INTERFACE_VERSION ) )
	{
		return static_cast<IPhysicsSurfaceProps *>( m_pSurfaceProps );
	}

	return NULL;
}

InitReturnVal_t CPhysicsShim::Init()
{
	LogModulePaths();

	if ( !m_pStockPhysics )
	{
		return INIT_FAILED;
	}

	// Exit criterion for this stage: one environment created and destroyed through the stock module.
	CPhysicsEnvironmentShim *pEnvironment =
	    static_cast<CPhysicsEnvironmentShim *>( CreateEnvironment() );
	if ( !pEnvironment )
	{
		Warning( "vphysics shim: stock physics could not create an environment\n" );
		return INIT_FAILED;
	}

	DestroyEnvironment( pEnvironment );
	Msg( "vphysics shim: stock environment created and destroyed\n" );
	return INIT_OK;
}

void CPhysicsShim::LogModulePaths() const
{
	char shimPath[MAX_PATH] = "";
	char stockPath[MAX_PATH] = "";
	GetThisModule( shimPath, sizeof( shimPath ) );

	if ( m_hStockPhysics )
	{
		GetModuleFileNameA( m_hStockPhysics, stockPath, sizeof( stockPath ) );
	}

	Msg( "vphysics shim: shim module   %s\n", shimPath );
	Msg( "vphysics shim: stock physics %s\n", stockPath );

	char moduleDirectory[MAX_PATH];
	char stockTier0[MAX_PATH] = "";
	if ( GetThisModuleDirectory( moduleDirectory, sizeof( moduleDirectory ) ) )
	{
		V_snprintf( stockTier0, sizeof( stockTier0 ), "%s\\%s", moduleDirectory,
		    VPHYSICS_SHIM_STOCK_TIER0 );
		HMODULE hStockTier0 = FindLoadedModule( stockTier0 );
		if ( hStockTier0 )
		{
			GetModuleFileNameA( hStockTier0, stockTier0, sizeof( stockTier0 ) );
		}
		Msg( "vphysics shim: stock tier0   %s\n", stockTier0 );
	}
}

void CPhysicsShim::Shutdown()
{
	if ( m_pStockPhysics )
	{
		m_pStockPhysics->Shutdown();
	}
}

IPhysicsEnvironment *CPhysicsShim::CreateEnvironment()
{
	if ( !m_pStockPhysics )
	{
		return NULL;
	}

	stock::IPhysicsEnvironment *pStockEnvironment = m_pStockPhysics->CreateEnvironment();
	if ( !pStockEnvironment )
	{
		return NULL;
	}

	CPhysicsEnvironmentShim *pEnvironment = new CPhysicsEnvironmentShim( pStockEnvironment );
	m_Environments.AddToTail( pEnvironment );
	return pEnvironment;
}

void CPhysicsShim::DestroyEnvironment( IPhysicsEnvironment *pEnvironment )
{
	CPhysicsEnvironmentShim *pShim = static_cast<CPhysicsEnvironmentShim *>( pEnvironment );
	m_Environments.FindAndRemove( pShim );
	m_pStockPhysics->DestroyEnvironment( pShim->StockEnvironment() );
	delete pShim;
}

IPhysicsEnvironment *CPhysicsShim::GetActiveEnvironmentByIndex( int index )
{
	if ( !m_pStockPhysics )
	{
		return NULL;
	}

	stock::IPhysicsEnvironment *pStockEnvironment = m_pStockPhysics->GetActiveEnvironmentByIndex( index );
	if ( !pStockEnvironment )
	{
		return NULL;
	}

	for ( int i = 0; i < m_Environments.Count(); i++ )
	{
		if ( m_Environments[i]->StockEnvironment() == pStockEnvironment )
		{
			return m_Environments[i];
		}
	}

	return NULL;
}

IPhysicsObjectPairHash *CPhysicsShim::CreateObjectPairHash()
{
	return reinterpret_cast<IPhysicsObjectPairHash *>( m_pStockPhysics->CreateObjectPairHash() );
}

void CPhysicsShim::DestroyObjectPairHash( IPhysicsObjectPairHash *pHash )
{
	m_pStockPhysics->DestroyObjectPairHash( reinterpret_cast<stock::IPhysicsObjectPairHash *>( pHash ) );
}

IPhysicsCollisionSet *CPhysicsShim::FindOrCreateCollisionSet( unsigned int id, int maxElementCount )
{
	return reinterpret_cast<IPhysicsCollisionSet *>(
	    m_pStockPhysics->FindOrCreateCollisionSet( id, maxElementCount ) );
}

IPhysicsCollisionSet *CPhysicsShim::FindCollisionSet( unsigned int id )
{
	return reinterpret_cast<IPhysicsCollisionSet *>( m_pStockPhysics->FindCollisionSet( id ) );
}

void CPhysicsShim::DestroyAllCollisionSets()
{
	m_pStockPhysics->DestroyAllCollisionSets();
}

} // namespace vps

using namespace vps;

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CPhysicsShim, IPhysics, VPHYSICS_INTERFACE_VERSION, g_PhysicsShim );
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CPhysicsCollisionShim, IPhysicsCollision,
    VPHYSICS_COLLISION_INTERFACE_VERSION, g_CollisionShim );
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CPhysicsSurfacePropsShim, IPhysicsSurfaceProps,
    VPHYSICS_SURFACEPROPS_INTERFACE_VERSION, g_SurfacePropsShim );
