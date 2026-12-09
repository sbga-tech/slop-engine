//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef C_PROPS_H
#define C_PROPS_H
#ifdef _WIN32
#pragma once
#endif

#include "c_breakableprop.h"
#include "props_shared.h"

#define CDynamicProp C_DynamicProp
class C_TerrorPlayer;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class C_DynamicProp : public C_BreakableProp
{
	DECLARE_CLASS( C_DynamicProp, C_BreakableProp );
public:
	DECLARE_NETWORKCLASS();

	// constructor, destructor
	C_DynamicProp( void );
	~C_DynamicProp( void );

	void GetRenderBounds( Vector& theMins, Vector& theMaxs );
	unsigned int ComputeClientSideAnimationFlags();
	bool TestBoneFollowers( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	bool TestCollision( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	virtual void OnDataChanged( DataUpdateType_t nUpdateType );

private:
	C_DynamicProp( const C_DynamicProp & );

	bool	m_bUseHitboxesForRenderBox;
	int		m_iCachedFrameCount;
	Vector	m_vecCachedRenderMins;
	Vector	m_vecCachedRenderMaxs;
};


//--------------------------------------------------------------------------------------------------------
class C_BasePropDoor : public C_DynamicProp
{
	DECLARE_CLASS( C_BasePropDoor, C_DynamicProp );
public:
	DECLARE_CLIENTCLASS();

	// constructor, destructor
	C_BasePropDoor( void );
	virtual ~C_BasePropDoor( void );

	virtual void OnDataChanged( DataUpdateType_t type );
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	virtual int	ObjectCaps( void );
	virtual bool TestCollision( const Ray_t &ray, unsigned int mask, trace_t& trace );
	virtual unsigned int PhysicsSolidMaskForEntity( void ) const
	{
		return BaseClass::PhysicsSolidMaskForEntity() | CONTENTS_IGNORE_GHOSTS;
	}

	virtual char *GetIDString( void );
	virtual bool InSameTeam( C_BaseEntity *other );
	virtual wchar_t *GetUseString( CBaseEntity *pActivator );
	virtual bool IsAbleToGlow( void ) { return false; }

	inline bool IsDoorOpen( void ) const;
	inline bool IsDoorAjar( void ) const;
	inline bool IsDoorOpening( void ) const;
	inline bool IsDoorClosed( void ) const;
	inline bool IsDoorClosing( void ) const;
	inline bool IsDoorLocked( void ) const;

	enum DoorInteractionType
	{
		OPEN_DOOR	= 1,
		CLOSE_DOOR	= 2,
		LOCK_DOOR	= 4,
		UNLOCK_DOOR	= 8,
	};
	virtual int GetAvailableInteractions( C_TerrorPlayer *player );

private:
	C_BasePropDoor( const C_BasePropDoor & );

protected:
	enum DoorState_t
	{
		DOOR_STATE_CLOSED = 0,
		DOOR_STATE_OPENING,
		DOOR_STATE_OPEN,
		DOOR_STATE_CLOSING,
		DOOR_STATE_AJAR,
	};

	DoorState_t m_eDoorState;	// Holds whether the door is open, closed, opening, or closing.

	int m_spawnflags;
	bool m_modelChanged;
	bool m_bLocked;
	bool m_isRescueDoor;
	CNetworkHandle( C_BasePropDoor, m_hMaster );
};


//--------------------------------------------------------------------------------------------------------
class C_PropDoorRotatingCheckpoint : public C_BasePropDoor
{
	DECLARE_CLASS( C_PropDoorRotatingCheckpoint, C_BasePropDoor );
public:
	DECLARE_CLIENTCLASS();

	// constructor, destructor
	C_PropDoorRotatingCheckpoint( void )
	{
		m_createdCrossbar = false;
		m_crossbarBoneIndex = -1;
	}

	virtual ~C_PropDoorRotatingCheckpoint( void ) {}

	virtual bool InSameTeam( C_BaseEntity *other )
	{
		return true;
	}

	virtual wchar_t *GetUseString( CBaseEntity *pActivator );
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	virtual CStudioHdr *OnNewModel( void );
	virtual void UpdateClientSideAnimation( void );

	virtual bool IsExitDoor( void ) const
	{
		return m_hasUnlockSequence;
	}
	virtual bool IsAbleToGlow( void ) { return !IsExitDoor(); }

	virtual int GetAvailableInteractions( C_TerrorPlayer *player );

	virtual UsePriorityType GetUsePriority( C_BaseEntity *pActivator )
	{
		// A checkpoint door that is open is a high priority use item, since there can
		// exist a crucial need to close the door. We don't want other high priority
		// items (incapped survivors) preventing that.
		if ( IsDoorOpen() )
			return USE_PRIORITY_HIGH;

		return USE_PRIORITY_LOW;
	}

private:
	C_PropDoorRotatingCheckpoint( const C_PropDoorRotatingCheckpoint & );

	Vector m_startingBonePos;
	QAngle m_startingBoneAngles;
	bool m_hasUnlockSequence;
	char m_crossbarModelName[256];
	int m_crossbarBoneIndex;
	Vector m_crossbarBonePosition;
	Vector m_crossbarBoneVelocity;
	float m_crossbarBoneTime;
	bool m_firstTimeInitDone;
	bool m_createdCrossbar;
};


//--------------------------------------------------------------------------------------------------------
bool C_BasePropDoor::IsDoorOpen( void ) const
{
	return m_eDoorState == DOOR_STATE_OPEN;
}

bool C_BasePropDoor::IsDoorAjar( void ) const
{
	return ( m_eDoorState == DOOR_STATE_AJAR );
}

bool C_BasePropDoor::IsDoorOpening( void ) const
{
	return m_eDoorState == DOOR_STATE_OPENING;
}

bool C_BasePropDoor::IsDoorClosed( void ) const
{
	return m_eDoorState == DOOR_STATE_CLOSED;
}

bool C_BasePropDoor::IsDoorClosing( void ) const
{
	return m_eDoorState == DOOR_STATE_CLOSING;
}

#endif // C_PROPS_H
