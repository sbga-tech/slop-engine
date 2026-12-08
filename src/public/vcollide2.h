//========= Copyright c 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef VCOLLIDE2_H
#define VCOLLIDE2_H
#ifdef _WIN32
#pragma once
#endif

struct Physics2NoCollisionPair_t;
class CPhysics2Shape;
class CPhysics2Inertia;

struct Physics2VCollide_t
{
	uint16 m_nBoneCount;
	uint16 m_nShapeCount;
	uint16 m_nNoCollisionPairCount;
	uint16 m_nDefaultSurfaceProp;
	CPhysics2Shape **m_ppShapes;
	CPhysics2Inertia ** m_ppInertias;
	float m_flCombinedMass; // will be 0.0 if no combined mass was computed
	Physics2NoCollisionPair_t *m_pNoCollisionPairs;
	uint16 *m_pGlobalBoneIndex;
	uint16 *m_pLocalBoneIndex;
	const char ** m_ppNames;
	float m_flDragCoefficient;
	Vector m_vecDragBase, m_vecAngDragBase;
	int8 m_nCollisionGroup;
};

#endif // VCOLLIDE_H
