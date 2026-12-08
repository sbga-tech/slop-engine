//========= Copyright c 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: data structures that studiomdl writes to disk and vphysics.dll is able to map 
//          and use directly in memory without patching or processing.
//
// $NoKeywords: $
//=============================================================================//
#ifndef PHZFILE_H
#define PHZFILE_H

#include "datalinker_interface.h"

// this structure size can be increased and decreased any time as long as the head (that's used by runtime) remains intact; 
// the structure size is written out by the tool as stride
struct Physics2RigidPolyShape_t
{
	DECLARE_BYTESWAP_DATADESC();
	uint32 m_nShapeType;
	DataLinker::Offset_t< void > m_shape; // rigid(prop) shape - polymorphic; may be any of the shape types!
	DataLinker::Offset_t< void > m_inertia;
	DataLinker::Offset_t< char > m_name; // the bone name
	uint32 m_nGlobalBoneIndex; // model-global bone index
	uint32 m_nLocalBoneIndex; // probably not needed for anything except debugging; doesn't hurt to have here
};

struct Physics2NoCollisionPair_t
{
	DECLARE_BYTESWAP_DATADESC();
	uint16 m_nBodyPart[2]; // these two body parts should never collide
};


struct Physics2CollisionHeader_t
{
	DECLARE_BYTESWAP_DATADESC();
	int32 m_nToolVersion; // this is the version of this structure;
	int32 m_nDataVersion; // this is the Serialize Version out of VPhysics

	uint32 m_nBoneCount; // 0 means a prop; > 0 means m_shapes must be as long as the m_numBones or shorter; shorter means the last joints don't get any collision
	DataLinker::OffsetSizeAndStride_t < Physics2RigidPolyShape_t > m_shapes;
	DataLinker::OffsetAndSize_t < Physics2NoCollisionPair_t > m_noCollisionPairs; // was: m_nReserved[2]
	DataLinker::Offset_t < char > m_surfaceProp; 
	int8 m_nCollisionGroup; // starting with m_nToolVersion >= 1; negative means none
	int8 m_nReserved8bit[3];
	float m_flDragCoefficient; // starting with m_nToolVersion >= 2
	Vector m_vecDragBase;      // starting with m_nToolVersion >= 2
	Vector m_vecAngDragBase;      // starting with m_nToolVersion >= 2
	int32 m_nReserved[4];
};		 


#endif
