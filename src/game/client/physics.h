//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: insulates client DLL from dependencies on vphysics
//
// $NoKeywords: $
//=============================================================================//

#ifndef PHYSICS_H
#define PHYSICS_H
#ifdef _WIN32
#pragma once
#endif


#include "interface.h"
#include "physics_shared.h"
#include "tier1/callqueue.h"

struct objectparams_t;
struct solid_t;

// HACKHACK: Make this part of IClientSystem somehow???
extern bool PhysicsDLLInit( CreateInterfaceFn physicsFactory );

extern void PhysicsReset();
extern void PhysicsStartFrame();
extern void PhysicsBeginSimulation();
extern void PhysicsGatherResults();
extern float PhysGetSyncCreateTime();
extern void VPhysicsShadowDataChanged( bool bCreate, C_BaseEntity *pEntity );
extern void VPhysicsShadowUpdateHierarchy( C_BaseEntity *pEntity, IPhysicsObject *pObject, const Vector &vPosition, const QAngle &angles, float flArrivalTime );
extern void PhysicsDebugDraw();

extern bool PhysicsIsQueued();
extern CCallQueue g_SimulationQueue;
extern CCallQueue *g_pThreadedPreSimulation;

#endif // PHYSICS_H
