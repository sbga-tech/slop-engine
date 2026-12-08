// The module that owns the stock SDK 2013 physics binary: it loads sdk2013/vphysics.dll inside an
// activation context that binds it to its own tier0, serves the 2019 interfaces in front of it, and
// implements the 2019 IPhysics (and IAppSystem) surface.

#ifndef VPHYSICS_SHIM_H
#define VPHYSICS_SHIM_H
#ifdef _WIN32
#pragma once
#endif

#include "shim_common.h"
#include "shim_collision.h"
#include "shim_environment.h"
#include "shim_surfaceprops.h"

namespace vps
{

class CPhysicsShim : public IPhysics
{
public:
	CPhysicsShim();
	virtual ~CPhysicsShim();

	// IAppSystem
	virtual bool Connect( CreateInterfaceFn factory ) override;
	virtual void Disconnect() override;
	virtual void *QueryInterface( const char *pInterfaceName ) override;
	virtual InitReturnVal_t Init() override;
	virtual void Shutdown() override;

	// IPhysics
	virtual IPhysicsEnvironment *CreateEnvironment() override;
	virtual void DestroyEnvironment( IPhysicsEnvironment *pEnvironment ) override;
	virtual IPhysicsEnvironment *GetActiveEnvironmentByIndex( int index ) override;
	virtual IPhysicsObjectPairHash *CreateObjectPairHash() override;
	virtual void DestroyObjectPairHash( IPhysicsObjectPairHash *pHash ) override;
	virtual IPhysicsCollisionSet *FindOrCreateCollisionSet( unsigned int id, int maxElementCount ) override;
	virtual IPhysicsCollisionSet *FindCollisionSet( unsigned int id ) override;
	virtual void DestroyAllCollisionSets() override;

	CreateInterfaceFn EngineFactory() const { return m_EngineFactory; }

	CPhysicsCollisionShim *Collision() const { return m_pCollision; }

	CPhysicsSurfacePropsShim *SurfaceProps() const { return m_pSurfaceProps; }

	bool Loaded() const { return m_pStockPhysics != NULL; }

private:
	bool LoadStockModule();
	void ShutdownStockModule();
	void LogModulePaths() const;

	HMODULE m_hStockPhysics;
	HANDLE m_hActCtx;
	stock::IPhysics *m_pStockPhysics;
	CreateInterfaceFn m_EngineFactory;

	CPhysicsCollisionShim *m_pCollision;
	CPhysicsSurfacePropsShim *m_pSurfaceProps;

	CUtlVector<CPhysicsEnvironmentShim *> m_Environments;
};

// The three interfaces the module serves.
CPhysicsShim *PhysicsShim();
CPhysicsCollisionShim *CollisionShim();
CPhysicsSurfacePropsShim *SurfacePropsShim();

// The factory handed to the stock module: NULL for the stock module's ConVars and process utils,
// the engine's debug overlay unchanged, NULL for anything else.
void *StockPhysicsFactory( const char *pName, int *pReturnCode );

} // namespace vps

#endif // VPHYSICS_SHIM_H
