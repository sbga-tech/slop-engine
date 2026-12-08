//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef SERVERDEMO_TYPES_H_
#define SERVERDEMO_TYPES_H_
#ifdef _WIN32
#pragma once
#endif

//------------------------------------------------------------------------------------------------------------------------

#include "toolframework/itoolframework.h"
#include "tools/bonelist.h"

// L4D2 recording state, used by the server demo packets below (2019 moved it client-side).
// NOTE: This is going to go away soon...
struct BaseAnimatingOverlayRecordingState_t
{
	BaseAnimatingOverlayRecordingState_t() : m_nLayers(0) {}

	enum
	{
		MAX_OVERLAYS = 15,
	};

	uint8 m_nLayers;

	struct LayerData
	{
		float		m_flWeight;
		int			m_nSequence;
		float		m_flPrevCycle;
		float		m_flCycle;
		int			m_nOrder;
		float		m_flPlaybackRate;
		float		m_flLayerAnimtime;
		float		m_flLayerFadeOuttime;
	}
	m_layers[MAX_OVERLAYS];

	// Returns the size of the instance based on how many layers are active
	uint GetWriteSize() const
	{
		uint iNumActiveLayers = 0;
		for ( int i = 0; i < m_nLayers; ++i )
		{
			if ( m_layers[ i ].m_flWeight > 0.0f )
			{
				iNumActiveLayers = i + 1;
			}
		}
		return sizeof( m_nLayers ) + iNumActiveLayers * sizeof( LayerData );
	}
};

//------------------------------------------------------------------------------------------------------------------------

#define SERVER_DEMO_MAGIC_NUMBER		0xBADC0FFE

//------------------------------------------------------------------------------------------------------------------------

//
// An instance of this struct gets written to the circular buffer before each recording state packet.
//
struct DemoBufferPacketHeader_t
{
	DemoBufferPacketHeader_t() : m_uMagic( SERVER_DEMO_MAGIC_NUMBER ) {}

	enum PacketType_t
	{
		PACKETTYPE_INVALID = 0,
		PACKETTYPE_EFFECT,					
		PACKETTYPE_BASEENTITY,
		PACKETTYPE_SPRITE,
		PACKETTYPE_BASEANIMATING,
		PACKETTYPE_BASEANIMATINGOVERLAY,
		PACKETTYPE_BASEFLEX,
		PACKETTYPE_CAMERA,
		PACKETTYPE_MONITOR,
		PACKETTYPE_ENTITY_TELEPORTED,
//		PACKETTYPE_PORTAL,					
		PACKETTYPE_PARTICLESYSTEM_CREATED,
		PACKETTYPE_PARTICLESYSTEM_DESTROYED,
		PACKETTYPE_PARTICLESYSTEM_STOPEMISSION,
		PACKETTYPE_PARTICLESYSTEM_SETCONTROLPOINTOBJECTSTATE,
		PACKETTYPE_PARTICLESYSTEM_SETCONTROLPOINTPOSITION,
		PACKETTYPE_PARTICLESYSTEM_SETCONTROLPOINTORIENTATION,
		NUM_PACKETTYPES
	};

	uint				m_uMagic;
	unsigned char		m_ucType;
	float				m_flTime;		// TODO: Need this?
};

//------------------------------------------------------------------------------------------------------------------------

// NOTE: This is going to go away...
struct BaseServerDemoPacket_t
{
//	BaseServerDemoPacket_t() : m_nPacketSize( 0 ) {}
	BaseServerDemoPacket_t() : m_nPacketSize( 0 ), m_fModified( 0 ) {}

	uint32 m_nPacketSize;
	uint32 m_fModified;
};

//------------------------------------------------------------------------------------------------------------------------

#define DEFINE_GET_WRITE_SIZE( _s )		inline uint GetWriteSize() const { return _s; }
#define DECLARE_GET_WRITE_SIZE()		uint GetWriteSize() const;

#define DECLARE_WRITE_MODIFIED_ONLY_FUNCS( _this_type, _recording_state_type ) \
	void WriteModifiedDataToBuffer( CCircularBuffer* pBuffer ); \
	bool CompareAndCacheModifiedFields( _this_type const& other ); \
	void ReadModifiedDataFromBuffer( CCircularBuffer* pBuffer ); \
	void CopyModifiedFieldsToRecordingState( _recording_state_type& dst ); \
	void AddTextOverlaysForModifiedFields( Vector const& origin ) const;

#define DECLARE_MODIFIED_FIELD( _type )	\
	typedef _type ModifiedType_t; \
	ModifiedType_t m_fModified; \
	uint m_nPacketSize;

//------------------------------------------------------------------------------------------------------------------------

class CCircularBuffer;
struct EffectRecordingState_t;

//------------------------------------------------------------------------------------------------------------------------

struct ServerDemoPacket_BaseEntity
{
	ServerDemoPacket_BaseEntity()
	:	m_nEntIndex( 0 ),
		m_iModel( -1 ),
		m_nOwner( -1 ),
		m_fEffects( 0 ),
		m_bVisible( false ),
		m_iFollowEntity( - 1),
		m_bRecordFinalVisibleSample( false )
	{
		m_vecRenderOrigin.Init();
		m_vecRenderAngles.Init();
	}

	DECLARE_MODIFIED_FIELD( uint32 );

	int			m_nEntIndex;
	int16		m_iModel;					// Index into model list in CServerDemo
	bool		m_bVisible;
	int			m_nOwner;
	int			m_fEffects;
	bool		m_bRecordFinalVisibleSample;
	Vector		m_vecRenderOrigin;
	QAngle		m_vecRenderAngles;
	int			m_iFollowEntity;


	enum Fields_t
	{
		MODIFIEDFLAG_ENT_INDEX						= 1 << 0,			// NOTE: Must set these first two flags every frame, as we
		MODIFIEDFLAG_MODEL_INDEX					= 1 << 1,			// need to know which entity we're talking about
		MODIFIEDFLAG_OWNER							= 1 << 2,
		MODIFIEDFLAG_EFFECTS						= 1 << 3,
		MODIFIEDFLAG_IS_VISIBLE						= 1 << 4,
		MODIFIEDFLAG_RECORD_FINAL_VISIBLE_SAMPLE	= 1 << 5,
		MODIFIEDFLAG_RENDER_ORIGIN					= 1 << 6,
		MODIFIEDFLAG_RENDER_ANGLES					= 1 << 7,
		MODIFIEDFLAG_FOLLOW_ENTITY					= 1 << 10,
	};

	DEFINE_GET_WRITE_SIZE( sizeof( ServerDemoPacket_BaseEntity ) )
	DECLARE_WRITE_MODIFIED_ONLY_FUNCS( ServerDemoPacket_BaseEntity, BaseEntityRecordingState_t )
};

//------------------------------------------------------------------------------------------------------------------------

struct ServerDemoPacket_BaseAnimating
{
	ServerDemoPacket_BaseAnimating()
	:	m_nSkin( -1 ),
		m_nBody( -1 ),
		m_nSequence( -1 ),
		m_bClearIkTargets( false ),
		m_bIsRagdoll( false ),
		m_bShouldCreateIkContext( false ),
		m_bInterpEffectActive( false ),
		m_flCycle( 0.0f ),
		m_flPlaybackRate( 0.0f ),
		m_nFrameCount( 0 ),
		m_nNumPoseParams( 0 )
	{}

	DECLARE_MODIFIED_FIELD( uint64 );

	int16		m_nSkin;
	int16		m_nBody;
	int16		m_nSequence;

	bool		m_bClearIkTargets;
	bool		m_bIsRagdoll;
	bool		m_bShouldCreateIkContext;
	bool		m_bInterpEffectActive;

	float		m_flCycle;
	float		m_flPlaybackRate;
	int			m_nFrameCount;

	uint8		m_nNumPoseParams;
	float		m_poseParameters[MAXSTUDIOPOSEPARAM];

	CBoneList	m_BoneList;

	enum
	{
		NUM_SUPPORTED_POSEPARAMETERS				= 8,
		NUM_SUPPORTED_BONELIST_BONES				= 24
	};

	enum Fields_t
	{
		MODIFIEDFLAG_SKIN							= 1 <<  0,
		MODIFIEDFLAG_BODY							= 1 <<  1,
		MODIFIEDFLAG_SEQUENCE						= 1 <<  2,
		MODIFIEDFLAG_CLEAR_IK_TARGETS				= 1 <<  3,
		MODIFIEDFLAG_IS_RAGDOLL						= 1 <<  4,
		MODIFIEDFLAG_CREATE_IK_CONTEXT				= 1 <<  5,
		MODIFIEDFLAG_INTERP_EFFECT_ACTIVE			= 1 <<  6,
		MODIFIEDFLAG_CYCLE							= 1 <<  7,
		MODIFIEDFLAG_PLAYBACKRATE					= 1 <<  8,
		MODIFIEDFLAG_FRAMECOUNT						= 1 <<  9,

		MODIFIEDFLAG_NUM_POSEPARAMS					= 1 << 10,
		MODIFIEDFLAG_POSEPARAM_BEGIN				= 1 << 11,
		MODIFIEDFLAG_POSEPARAM_END					= MODIFIEDFLAG_POSEPARAM_BEGIN << NUM_SUPPORTED_POSEPARAMETERS,

		MODIFIEDFLAG_BONELIST						= MODIFIEDFLAG_POSEPARAM_END << 1,
		// using these is very suspect, values exceed 32bit
		//MODIFIEDFLAG_BONELIST_NUM_BONES			= MODIFIEDFLAG_BONELIST << 1,
		//MODIFIEDFLAG_BONELIST_BONE_BEGIN			= MODIFIEDFLAG_BONELIST_NUM_BONES << 1,
		//MODIFIEDFLAG_BONELIST_BONE_END			= MODIFIEDFLAG_BONELIST_BONE_BEGIN << NUM_SUPPORTED_BONELIST_BONES,
	};

	DEFINE_GET_WRITE_SIZE( sizeof( BaseServerDemoPacket_t ) - sizeof(m_BoneList) + m_BoneList.GetWriteSize() )
	DECLARE_WRITE_MODIFIED_ONLY_FUNCS( ServerDemoPacket_BaseAnimating, BaseAnimatingRecordingState_t )

	void ReadBoneList( CCircularBuffer* pBuffer );
	void WriteBoneList( CCircularBuffer* pBuffer );
};

//------------------------------------------------------------------------------------------------------------------------

struct ServerDemoPacket_BaseAnimatingOverlay// : public BaseServerDemoPacket_t
{
	ServerDemoPacket_BaseAnimatingOverlay() : m_nLayers(0), m_nPacketSize(0) {}

	enum
	{
		MAX_OVERLAYS		= 15,
		NUM_LAYER_FIELDS	=  9,
	};

	uint8 m_nLayers;

	struct LayerData
	{
		float		m_flWeight;
		int			m_nSequence;
		float		m_flPrevCycle;
		float		m_flCycle;
		int			m_nOrder;
		float		m_flPlaybackRate;
		float		m_flLayerAnimtime;
		float		m_flLayerFadeOuttime;
	}
	m_layers[MAX_OVERLAYS];

	enum Fields_t
	{
		MODIFIEDFLAG_NUMLAYERS						= 1 << 0,

		MODIFIEDFLAG_LAYERS_BEGIN					= 1 << 1,

		// These are relative to a given layer:
		MODIFIEDFLAG_LAYER_WEIGHT					= 1 << 0,
		MODIFIEDFLAG_LAYER_SEQUENCE					= 1 << 1,
		MODIFIEDFLAG_LAYER_PREVCYCLE				= 1 << 2,
		MODIFIEDFLAG_LAYER_CYCLE					= 1 << 3,
		MODIFIEDFLAG_LAYER_ORDER					= 1 << 4,
		MODIFIEDFLAG_LAYER_PLAYBACKRATE				= 1 << 6,
		MODIFIEDFLAG_LAYER_LAYERANIMTIME			= 1 << 7,
		MODIFIEDFLAG_LAYER_LAYERFADEOUTTIME			= 1 << 8,
	};

	inline uint8 GetFlagIndex( uint iLayer, uint uRelativeFlag ) const
	{
		return ( MODIFIEDFLAG_LAYERS_BEGIN << ( NUM_LAYER_FIELDS * iLayer ) << uRelativeFlag );
	}

	DEFINE_GET_WRITE_SIZE( sizeof( ServerDemoPacket_BaseAnimatingOverlay ) )
//	DEFINE_GET_WRITE_SIZE( sizeof( BaseServerDemoPacket_t ) + m_state.GetWriteSize() )
	DECLARE_WRITE_MODIFIED_ONLY_FUNCS( ServerDemoPacket_BaseAnimatingOverlay, BaseAnimatingOverlayRecordingState_t )
	DECLARE_MODIFIED_FIELD( uint64 )
};

//------------------------------------------------------------------------------------------------------------------------

struct ServerDemoPacket_BaseFlex : public BaseServerDemoPacket_t
{
	BaseFlexRecordingState_t m_state;
	DEFINE_GET_WRITE_SIZE( sizeof( ServerDemoPacket_BaseFlex ) )
	DECLARE_WRITE_MODIFIED_ONLY_FUNCS( ServerDemoPacket_BaseFlex, BaseFlexRecordingState_t )
};

//------------------------------------------------------------------------------------------------------------------------

struct ServerDemoPacket_Camera : public BaseServerDemoPacket_t
{
	CameraRecordingState_t m_state;
	DEFINE_GET_WRITE_SIZE( sizeof( ServerDemoPacket_Camera ) )
	DECLARE_WRITE_MODIFIED_ONLY_FUNCS( ServerDemoPacket_Camera, CameraRecordingState_t )
};

//------------------------------------------------------------------------------------------------------------------------

struct ServerDemoPacket_ParticleSystemCreated : public BaseServerDemoPacket_t
{
	int				m_nParticleSystemId;
	char			m_szName[256];
	float			m_flTime;
	int				m_nOwner;
	DEFINE_GET_WRITE_SIZE( sizeof( ServerDemoPacket_ParticleSystemCreated ) )
	DECLARE_WRITE_MODIFIED_ONLY_FUNCS( ServerDemoPacket_ParticleSystemCreated, ParticleSystemCreatedState_t )
};

//------------------------------------------------------------------------------------------------------------------------

#endif // SERVERDEMO_TYPES_H_
