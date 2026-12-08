//========= Copyright c 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Physics2 interfaces to vphysics DLL
//
// $NoKeywords: $
//=============================================================================//

#ifndef VPHYSICS2_INTERFACE_VERSION_FLAGS_H
#define VPHYSICS2_INTERFACE_VERSION_FLAGS_H

enum Physics2Flag_t
{
	PHYSICS2_IS_ACTOR_STATIC = 1,
	PHYSICS2_IS_ACTOR_FAST = 1 << 1,
	PHYSICS2_IS_ACTOR_RAGDOLL = 1 << 2,    // assumes that the actor will be created woken up
	PHYSICS2_IS_ACTOR_KINEMATIC = 1 << 3,
	PHYSICS2_IS_ACTOR_CCD       = 1 << 4,
	PHYSICS2_IS_ACTOR_WATER     = 1 << 5,

	// assert that Release() call is final
	PHYSICS2_ASSERT_RELEASE_IS_FINAL = 1
};


enum Physics2ConstraintFlag_t
{
	PHYSICS2_CONSTRAINT_RAGDOLL_DAMPING = 1 // apply ragdoll-strength damping to this constraint
};

enum Physics2CookedShapeType_t
{
	PHYSICS2_SHAPE_TYPE_NULL       = 0,
	PHYSICS2_SHAPE_TYPE_SPHERE     = 1,
	PHYSICS2_SHAPE_TYPE_CAPSULE    = 2,
	PHYSICS2_SHAPE_TYPE_CYLINDER   = 3,
	PHYSICS2_SHAPE_TYPE_BOX        = 4,
	PHYSICS2_SHAPE_TYPE_POLYTOPE   = 5,
	PHYSICS2_SHAPE_TYPE_POLYSOUP   = 6,
	PHYSICS2_SHAPE_TYPE_MOPP       = 7,
	PHYSICS2_SHAPE_TYPE_COMPOUND   = 8,
	PHYSICS2_SHAPE_TYPE_CUSTOM     = 254,
	PHYSICS2_SHAPE_TYPE_INVALID    = 255
};

enum Physics2StockShape_t
{
	PHYSICS2_STOCK_SPHERE_1M,
	PHYSICS2_STOCK_SPHERE_10CM,
	PHYSICS2_STOCK_BOX_1M,
	PHYSICS2_STOCK_BOX_10CM,
	PHYSICS2_STOCK_CAPSULE_1M,
	PHYSICS2_STOCK_CAPSULE_10CM,
	PHYSICS2_STOCK_SHAPE_COUNT
};

enum Physics2CreateWorldFlag_t
{
	PHYSICS2_CREATE_CLIENT_WORLD = 1<<0,
	PHYSICS2_CREATE_SERVER_WORLD = 1<<1
};

enum Physics2MotionType_t
{	
	PHYSICS2_MOTION_TYPE_INVALID,
	PHYSICS2_MOTION_TYPE_DYNAMIC,
	PHYSICS2_MOTION_TYPE_FIXED,
	PHYSICS2_MOTION_TYPE_KEYFRAMED
};

enum Physics2ScalingSupport_t
{
	PHYSICS2_SHAPE_DOES_NOT_SUPPORT_SCALING,
	PHYSICS2_SHAPE_SUPPORTS_SCALING
};


enum Physics2Option_t
{
	PHYSICS2_OPTION_LOG
};


enum Physics2CollisionGroup_t
{
	PHYSICS2_COLLISION_GROUP_WORLD   = 0,
	PHYSICS2_COLLISION_GROUP_RAGDOLL = 1,
	PHYSICS2_COLLISION_GROUP_DOOR    = 2,  // ragdolls ignore this after a few seconds
	PHYSICS2_COLLISION_GROUP_RESTING_RAGDOLL = 3, // this group ignores doors
	PHYSICS2_COLLISION_GROUP_NONSOLID  = 4,  // These are not solid, don't collide with anything else
};

enum Physics2MaterialEnum_t
{
	PHYSICS2_MATERIAL_DEFAULT = 0,
	PHYSICS2_MATERIAL_RAGDOLL = 1
};

enum Physics2FrameEvents_t
{
	PHYSICS2_FRAME_LOCK_JOB_POOLS   = 0,
	PHYSICS2_FRAME_UNLOCK_JOB_POOLS = 1,
};


#endif
