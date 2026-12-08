//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef PICKUP_CONTROLLER_H
#define PICKUP_CONTROLLER_H
#ifdef _WIN32
#pragma once
#endif

bool PlayerPickupControllerIsHoldingEntity( CBaseEntity *pPickupController, CBaseEntity *pHeldEntity );
float PlayerPickupGetHeldObjectMass( CBaseEntity *pPickupControllerEntity, IPhysicsObject *pHeldObject );
CBaseEntity *PlayerPickupWhatIsHeld( CBaseEntity *pPickupControllerEntity );

#endif // PICKUP_CONTROLLER_H
