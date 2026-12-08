//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "serverdemo.h"
#include "serverdemo_types.h"
#include "vstdlib/ikeyvaluessystem.h"
#include "tier1/circularbuffer.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/itoolframework.h"
#include "toolframework/iserverenginetools.h"
#include "serverdemo_types.h"
#include "keyvalues.h"
#include "debugoverlay_shared.h"

//------------------------------------------------------------------------------------------------------------------------

CServerDemo::CServerDemo()
:	m_pBuffer( NULL ),
	m_flStartTime( 0.0f )
{
}

CServerDemo::~CServerDemo()
{
	FreeCircularBuffer( m_pBuffer );
}

bool CServerDemo::Init( char const* pMapName, float flStartTime )
{
	int const kNumMegs = 64;
	int const kBufSize = 1024 * 1024 * kNumMegs;

	m_pBuffer = AllocateCircularBuffer( kBufSize );
	if ( !m_pBuffer )
	{
		return false;
	}

	// Cache map name
	V_strncpy( m_szMapName, pMapName, sizeof( m_szMapName ) );

	// Set start time
	m_flStartTime = flStartTime;

	return true;
}

char const* CServerDemo::LookupModelName( int iModel ) const
{
	if ( iModel < 0 || iModel >= m_vModels.Count() )
	{
		Assert( !"Invalid model index!" );
		return NULL;
	}

	return m_vModels[ iModel ];
}

int	CServerDemo::LookupOrAddModel( char const* pszModelName )
{
	if ( !pszModelName || pszModelName[0] == '\0' )
	{
		Assert( !"Trying to add invalid model to server demo list!" );
		return -1;
	}

	// TODO: This is slow...
	for ( int i = 0; i < m_vModels.Count(); ++i )
	{
		if ( !strcmp( pszModelName, m_vModels[ i ] ) )
			return i;
	}

	// Didn't find it - so add
	return m_vModels.AddToTail( pszModelName );
}

void CServerDemo::ReadHeader( DemoBufferPacketHeader_t& header )
{
	m_pBuffer->Read( &header, sizeof( header ) );
}

void CServerDemo::ReadBaseEntity( ServerDemoPacket_BaseEntity& entity )
{
	m_pBuffer->Read( &entity.m_fModified, sizeof( entity.m_fModified ) );
	entity.ReadModifiedDataFromBuffer( m_pBuffer );
}

void CServerDemo::ReadBaseAnimating( ServerDemoPacket_BaseAnimating& baseAnimating )
{
	m_pBuffer->Read( &baseAnimating.m_fModified, sizeof( baseAnimating.m_fModified ) );
	baseAnimating.ReadModifiedDataFromBuffer( m_pBuffer );
}

void CServerDemo::ReadBaseAnimatingOverlay( ServerDemoPacket_BaseAnimatingOverlay& baseAnimatingOverlay )
{
	m_pBuffer->Read( &baseAnimatingOverlay.m_fModified, sizeof( baseAnimatingOverlay.m_fModified ) );
	baseAnimatingOverlay.ReadModifiedDataFromBuffer( m_pBuffer );
}

void CServerDemo::WriteHeader( DemoBufferPacketHeader_t const& header )
{
	m_pBuffer->Write( (void*)&header, sizeof( header ) );
}

// TODO: Phase this out...
#define OLD_WRITE_TO_BUFFER( _type, _keyname )	\
	static HKeySymbol hSym = KeyValuesSystem()->GetSymbolForString( _keyname ); \
	_type* pData = (_type*)pMsg->GetPtr( hSym ); \
	if ( !pData ) \
	{ \
		Assert( 0 ); \
		return; \
	} \
	pData->m_nPacketSize = pData->GetWriteSize(); \
	pData->m_fModified = 0xFFFFFFFF; \
	Assert( pData->m_nPacketSize ); \
	m_pBuffer->Write( pData, pData->m_nPacketSize );

#define NEW_WRITE_TO_BUFFER( _type, _keyname )	\
	static HKeySymbol hSym = KeyValuesSystem()->GetSymbolForString( _keyname ); \
	_type* pData = (_type*)pMsg->GetPtr( hSym ); \
	if ( !pData ) \
	{ \
		Assert( 0 ); \
		return; \
	} \
	m_pBuffer->Write( &pData->m_fModified, sizeof( pData->m_fModified ) ); \
	pData->WriteModifiedDataToBuffer( m_pBuffer );

void CServerDemo::WriteBaseEntity( KeyValues* pMsg )
{
	NEW_WRITE_TO_BUFFER( ServerDemoPacket_BaseEntity, "baseentity" );
}

void CServerDemo::WriteBaseAnimating( KeyValues* pMsg )
{
	NEW_WRITE_TO_BUFFER( ServerDemoPacket_BaseAnimating, "baseanimating" );
}

void CServerDemo::WriteBaseAnimatingOverlay( KeyValues* pMsg )
{
	NEW_WRITE_TO_BUFFER( ServerDemoPacket_BaseAnimatingOverlay, "baseanimatingoverlay" );
	Assert( pData->m_nLayers < ServerDemoPacket_BaseAnimatingOverlay::MAX_OVERLAYS );
}

void CServerDemo::WriteBaseFlex( KeyValues* pMsg )
{
	OLD_WRITE_TO_BUFFER( ServerDemoPacket_BaseFlex, "baseflex" );
}

void CServerDemo::WriteCamera( KeyValues* pMsg )
{
	OLD_WRITE_TO_BUFFER( ServerDemoPacket_Camera, "camera" );
}

void CServerDemo::WriteParticleSystemCreated( KeyValues* pMsg )
{
	OLD_WRITE_TO_BUFFER( ServerDemoPacket_ParticleSystemCreated, "particlesystem_created" );
}

void CServerDemo::PostRecordingMessage( KeyValues* pMsg, float flCurTime )
{
	if ( !m_pBuffer )
	{
		Assert( 0 );
		return;
	}

	// NOTE: This will go away eventually - right now the buffer corrupts after it loops
	if ( m_pBuffer->GetWriteAvailable() < 500 )
	{
		Warning( "Server demo buffer ran out...\n" );
		return;
	}

	static const HKeySymbol hTypeSymbol = KeyValuesSystem()->GetSymbolForString( "type" );
	const uint8 ucType = (uint8)pMsg->GetInt( hTypeSymbol, DemoBufferPacketHeader_t::PACKETTYPE_INVALID );

	// Setup and write the packet header
	static DemoBufferPacketHeader_t s_header;
	s_header.m_ucType = ucType;
	s_header.m_flTime = flCurTime - m_flStartTime;
	WriteHeader( s_header );

	// Write payload
	switch ( ucType )
	{
		case DemoBufferPacketHeader_t::PACKETTYPE_CAMERA:
		{
			WriteCamera( pMsg );	// NOTE: Message only gets sent from CBasePlayer
			// NOTE: Intentional fall through
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_BASEFLEX:
		{
			WriteBaseFlex( pMsg );
			// NOTE: Intentional fall through
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_BASEANIMATINGOVERLAY:
		{
			WriteBaseAnimatingOverlay( pMsg );
			// NOTE: Intentional fall through
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_BASEANIMATING:
		{
			WriteBaseAnimating( pMsg );
			// NOTE: Intentional fall through
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_BASEENTITY:
		{
			WriteBaseEntity( pMsg );
			break;
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_SPRITE:
		{
			break;
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_EFFECT:
		{
			break;
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_MONITOR:
		{
			break;
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_ENTITY_TELEPORTED:
		{
			break;
		}

// 		case DemoBufferPacketHeader_t::PACKETTYPE_PORTAL:				
// 		{
// 			break;
// 		}

		case DemoBufferPacketHeader_t::PACKETTYPE_PARTICLESYSTEM_CREATED:
		{
			WriteParticleSystemCreated( pMsg );
			break;
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_PARTICLESYSTEM_DESTROYED:
		{
			break;
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_PARTICLESYSTEM_STOPEMISSION:
		{
			break;
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_PARTICLESYSTEM_SETCONTROLPOINTOBJECTSTATE:
		{
			break;
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_PARTICLESYSTEM_SETCONTROLPOINTPOSITION:
		{
			break;
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_PARTICLESYSTEM_SETCONTROLPOINTORIENTATION:
		{
			break;
		}

		case DemoBufferPacketHeader_t::PACKETTYPE_INVALID:		// Fall through
		default:
			Assert( !"Invalid packet type for server demo recording!" );
	}
}

uint CServerDemo::GetNextPacketSize() const
{
	unsigned int iResult;
	Assert( m_pBuffer && m_pBuffer->GetReadAvailable() >= sizeof(unsigned int) );
	m_pBuffer->Peek( (char*)&iResult, sizeof(unsigned int) );
	return iResult;
}

//------------------------------------------------------------------------------------------------------------------------

#define COMPARE_AND_CACHE_MODIFIED_FIELDS( _mask, _data_member ) \
	if ( _data_member != other._data_member ) \
	{ \
		_data_member = other._data_member; \
		m_fModified |= _mask; \
	}

#define WRITE_IF_MODIFIED( _flag, _data ) \
	if ( m_fModified & (_flag) ) \
	{ \
		pBuffer->Write( &(_data), sizeof( _data ) ); \
	}

#define READ_IF_MODIFIED( _flag, _out ) \
	if ( m_fModified & (_flag) ) \
	{ \
		pBuffer->Read( &(_out), sizeof( _out ) ); \
	}

#define COPY_IF_MODIFIED( _flag, _dst, _src ) \
	if ( m_fModified & (_flag) ) \
	{ \
		(_dst) = (_src); \
	}

#define SETUP_TEXT_OVERLAYS( _start_line ) \
	int iLine = 0; \
	int const iStartLine = _start_line; \
	float flDuration = 1.0f;

#define ADD_TEXT_OVERLAY( _flag, _txt ) \
	if ( m_fModified & (_flag) ) \
	{ \
		debugoverlay->AddTextOverlay( origin, iStartLine + iLine, flDuration, "%s", _txt ); \
	} \
	++iLine;

#define ADD_INDEXED_TEXT_OVERLAY( _index, _flag, _txt ) \
	if ( m_fModified & (_flag) ) \
	{ \
		debugoverlay->AddTextOverlay( origin, iStartLine + iLine, flDuration, "%d: " _txt, i ); \
	} \
	++iLine;

//------------------------------------------------------------------------------------------------------------------------

bool ServerDemoPacket_BaseEntity::CompareAndCacheModifiedFields( ServerDemoPacket_BaseEntity const& other )
{
	// NOTE: Intentionally not writing m_nEntityIndex and m_iModel since they are stored every frame regardless of whether
	// or not they've changed.

	// Reset
	m_fModified = 0;

	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_OWNER        , m_nOwner );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_RENDER_ORIGIN, m_vecRenderOrigin );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_RENDER_ANGLES, m_vecRenderAngles );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_IS_VISIBLE   , m_bVisible);
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_RECORD_FINAL_VISIBLE_SAMPLE, m_bRecordFinalVisibleSample );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_FOLLOW_ENTITY, m_iFollowEntity );

	bool const bStateChanged = m_fModified != 0;

	// Explicitly set flags for ent index and model index
	m_fModified |= ServerDemoPacket_BaseEntity::MODIFIEDFLAG_ENT_INDEX | ServerDemoPacket_BaseEntity::MODIFIEDFLAG_MODEL_INDEX;

	return bStateChanged;
}

void ServerDemoPacket_BaseEntity::ReadModifiedDataFromBuffer( CCircularBuffer* pBuffer )
{
	READ_IF_MODIFIED( MODIFIEDFLAG_ENT_INDEX    , m_nEntIndex );
	READ_IF_MODIFIED( MODIFIEDFLAG_MODEL_INDEX  , m_iModel );
	READ_IF_MODIFIED( MODIFIEDFLAG_OWNER        , m_nOwner );
	READ_IF_MODIFIED( MODIFIEDFLAG_IS_VISIBLE   , m_bVisible );
	READ_IF_MODIFIED( MODIFIEDFLAG_RENDER_ORIGIN, m_vecRenderOrigin );
	READ_IF_MODIFIED( MODIFIEDFLAG_RENDER_ANGLES, m_vecRenderAngles );
	READ_IF_MODIFIED( MODIFIEDFLAG_RECORD_FINAL_VISIBLE_SAMPLE, m_bRecordFinalVisibleSample );
	READ_IF_MODIFIED( MODIFIEDFLAG_FOLLOW_ENTITY, m_iFollowEntity );
}

void ServerDemoPacket_BaseEntity::WriteModifiedDataToBuffer( CCircularBuffer* pBuffer )
{
	WRITE_IF_MODIFIED( MODIFIEDFLAG_ENT_INDEX    , m_nEntIndex );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_MODEL_INDEX  , m_iModel );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_OWNER        , m_nOwner );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_IS_VISIBLE   , m_bVisible );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_RENDER_ORIGIN, m_vecRenderOrigin );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_RENDER_ANGLES, m_vecRenderAngles );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_RECORD_FINAL_VISIBLE_SAMPLE, m_bRecordFinalVisibleSample );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_FOLLOW_ENTITY, m_iFollowEntity );
}

void ServerDemoPacket_BaseEntity::CopyModifiedFieldsToRecordingState( BaseEntityRecordingState_t& dst )
{
	// NOTE: m_iModel and m_nEntIndex are server-demo packet specific
	COPY_IF_MODIFIED( MODIFIEDFLAG_RENDER_ORIGIN, dst.m_vecRenderOrigin, m_vecRenderOrigin );
	COPY_IF_MODIFIED( MODIFIEDFLAG_RENDER_ANGLES, dst.m_vecRenderAngles, m_vecRenderAngles );
	COPY_IF_MODIFIED( MODIFIEDFLAG_OWNER        , dst.m_nOwner         , m_nOwner );
	COPY_IF_MODIFIED( MODIFIEDFLAG_EFFECTS      , dst.m_fEffects       , m_fEffects );
	COPY_IF_MODIFIED( MODIFIEDFLAG_IS_VISIBLE   , dst.m_bVisible       , m_bVisible );
	COPY_IF_MODIFIED( MODIFIEDFLAG_RECORD_FINAL_VISIBLE_SAMPLE, dst.m_bRecordFinalVisibleSample, m_bRecordFinalVisibleSample );

	// TODO: Need a way to setup bones based on a follow entity index
//	COPY_IF_MODIFIED( MODIFIEDFLAG_FOLLOW_ENTITY, dst.m_iFollowEntity  , m_iFollowEntity );
}

void ServerDemoPacket_BaseEntity::AddTextOverlaysForModifiedFields( Vector const& origin ) const
{
	SETUP_TEXT_OVERLAYS( 0 );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_RENDER_ORIGIN, "origin" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_RENDER_ANGLES, "orientation" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_OWNER        , "owner" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_EFFECTS      , "effects" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_IS_VISIBLE   , "visible" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_RECORD_FINAL_VISIBLE_SAMPLE, "final visible sample" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_FOLLOW_ENTITY, "follow entity" );
}

//------------------------------------------------------------------------------------------------------------------------

bool ServerDemoPacket_BaseAnimating::CompareAndCacheModifiedFields( ServerDemoPacket_BaseAnimating const& other )
{
	// Reset
	m_fModified = 0;

	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_SKIN                , m_nSkin );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_BODY                , m_nBody );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_SEQUENCE            , m_nSequence );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_CLEAR_IK_TARGETS    , m_bClearIkTargets );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_IS_RAGDOLL          , m_bIsRagdoll );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_CREATE_IK_CONTEXT   , m_bShouldCreateIkContext );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_INTERP_EFFECT_ACTIVE, m_bInterpEffectActive );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_CYCLE               , m_flCycle );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_PLAYBACKRATE        , m_flPlaybackRate );
	COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_FRAMECOUNT          , m_nFrameCount );

	// Set the bone list flag 

	// NOTE: This code only supports up to 8 pose parameters - if this turns out to be unreasonable
	// we can have one bit which will determine whether all pose parameters are written
	Assert( other.m_nNumPoseParams <= NUM_SUPPORTED_POSEPARAMETERS );

	// Compare and cache pose parameters - we use the other's # since ours has not necessarily been set
	for ( int i = 0; i < other.m_nNumPoseParams; ++i )
	{
		COMPARE_AND_CACHE_MODIFIED_FIELDS( MODIFIEDFLAG_POSEPARAM_BEGIN << i, m_poseParameters[ i ] );
	}

#if 0
	// Assume that the number of bones does not change
	Assert( m_BoneList.m_nBones == other.m_BoneList.m_nBones );
	m_BoneList.m_nBones = other.m_BoneList.m_nBones;

	// Compare each bone
	for ( int i = 0; i < other.m_BoneList.m_nBones; ++i )
	{
		if ( m_BoneList.m_quatRot[ i ] != other.m_BoneList.m_quatRot[ i ] ||
			 m_BoneList.m_vecPos [ i ] != other.m_BoneList.m_vecPos [ i ] )
		{
			// Store the full bone state (translation AND rotation)
			m_BoneList.m_quatRot[ i ] = other.m_BoneList.m_quatRot[ i ];
			m_BoneList.m_vecPos [ i ] = other.m_BoneList.m_vecPos [ i ];

			// Set flag for this bone
			m_fModified |= MODIFIEDFLAG_BONELIST_BONE_BEGIN << i;

			// Set this every time, avoid another branch
			m_fModified |= MODIFIEDFLAG_BONELIST;
		}
	}
#endif

	bool const bStateChanged = m_fModified != 0;

	// Write # pose parameters every frame
	m_fModified |= MODIFIEDFLAG_NUM_POSEPARAMS;

//	// Write bone list every frame since its size is determined by the number of bones
//	if ( m_fModified & MODIFIEDFLAG_BONELIST )
//	{
//		m_fModified |= MODIFIEDFLAG_BONELIST_NUM_BONES;
//	}

	return bStateChanged;
}

void ServerDemoPacket_BaseAnimating::CopyModifiedFieldsToRecordingState( BaseAnimatingRecordingState_t& dst )
{
	COPY_IF_MODIFIED( MODIFIEDFLAG_SKIN                , dst.m_nSkin                                  , m_nSkin );
	COPY_IF_MODIFIED( MODIFIEDFLAG_BODY                , dst.m_nBody                                  , m_nBody );
	COPY_IF_MODIFIED( MODIFIEDFLAG_SEQUENCE            , dst.m_nSequence                              , m_nSequence );
	COPY_IF_MODIFIED( MODIFIEDFLAG_CLEAR_IK_TARGETS    , dst.m_highLevelState.m_bClearIkTargets       , m_bClearIkTargets );
	COPY_IF_MODIFIED( MODIFIEDFLAG_IS_RAGDOLL          , dst.m_highLevelState.m_bIsRagdoll            , m_bIsRagdoll );
	COPY_IF_MODIFIED( MODIFIEDFLAG_CREATE_IK_CONTEXT   , dst.m_highLevelState.m_bShouldCreateIkContext, m_bShouldCreateIkContext );
	COPY_IF_MODIFIED( MODIFIEDFLAG_INTERP_EFFECT_ACTIVE, dst.m_highLevelState.m_bInterpEffectActive   , m_bInterpEffectActive );
	COPY_IF_MODIFIED( MODIFIEDFLAG_CYCLE               , dst.m_highLevelState.m_flCycle               , m_flCycle );
	COPY_IF_MODIFIED( MODIFIEDFLAG_PLAYBACKRATE        , dst.m_highLevelState.m_flPlaybackRate        , m_flPlaybackRate );
	COPY_IF_MODIFIED( MODIFIEDFLAG_FRAMECOUNT          , dst.m_highLevelState.m_nFrameCount           , m_nFrameCount );

	// Hook up bonelist ptr
	if ( ( m_fModified & MODIFIEDFLAG_BONELIST ) && m_BoneList.m_nBones > 0 )
	{
		dst.m_pBoneList = &m_BoneList;
	}

	COPY_IF_MODIFIED( MODIFIEDFLAG_NUM_POSEPARAMS      , dst.m_highLevelState.m_nNumPoseParams, m_nNumPoseParams );		// NOTE: # pose param flag set every frame
	for ( int i = 0; i < m_nNumPoseParams; ++i )
	{
		COPY_IF_MODIFIED( MODIFIEDFLAG_POSEPARAM_BEGIN << i, dst.m_highLevelState.m_flPoseParameter[ i ], m_poseParameters[ i ] );
	}
}

void ServerDemoPacket_BaseAnimating::ReadBoneList( CCircularBuffer* pBuffer )
{
	// TODO: Only read modified bones
	uint16 uSize;
	pBuffer->Read( &uSize, sizeof( uSize ) );
	pBuffer->Read( &m_BoneList, uSize );
}

void ServerDemoPacket_BaseAnimating::WriteBoneList( CCircularBuffer* pBuffer )
{
	// TODO: Only write modified bones
	uint16 uSize = m_BoneList.GetWriteSize();
	pBuffer->Write( &uSize, sizeof( uSize ) );
	pBuffer->Write( &m_BoneList, uSize );
}

void ServerDemoPacket_BaseAnimating::ReadModifiedDataFromBuffer( CCircularBuffer* pBuffer )
{
	READ_IF_MODIFIED( MODIFIEDFLAG_SKIN                , m_nSkin );
	READ_IF_MODIFIED( MODIFIEDFLAG_BODY                , m_nBody );
	READ_IF_MODIFIED( MODIFIEDFLAG_SEQUENCE            , m_nSequence );
	READ_IF_MODIFIED( MODIFIEDFLAG_CLEAR_IK_TARGETS    , m_bClearIkTargets );
	READ_IF_MODIFIED( MODIFIEDFLAG_IS_RAGDOLL          , m_bIsRagdoll );
	READ_IF_MODIFIED( MODIFIEDFLAG_CREATE_IK_CONTEXT   , m_bShouldCreateIkContext );
	READ_IF_MODIFIED( MODIFIEDFLAG_INTERP_EFFECT_ACTIVE, m_bInterpEffectActive );
	READ_IF_MODIFIED( MODIFIEDFLAG_CYCLE               , m_flCycle );
	READ_IF_MODIFIED( MODIFIEDFLAG_PLAYBACKRATE        , m_flPlaybackRate );
	READ_IF_MODIFIED( MODIFIEDFLAG_FRAMECOUNT          , m_nFrameCount );

	if ( m_fModified & MODIFIEDFLAG_BONELIST )
	{
		ReadBoneList( pBuffer );
	}

	READ_IF_MODIFIED( MODIFIEDFLAG_NUM_POSEPARAMS      , m_nNumPoseParams );
	for ( int i = 0; i < m_nNumPoseParams; ++i )
	{
		READ_IF_MODIFIED( MODIFIEDFLAG_POSEPARAM_BEGIN << i, m_poseParameters[ i ] );
	}
}

void ServerDemoPacket_BaseAnimating::WriteModifiedDataToBuffer( CCircularBuffer* pBuffer )
{
	WRITE_IF_MODIFIED( MODIFIEDFLAG_SKIN                , m_nSkin );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_BODY                , m_nBody );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_SEQUENCE            , m_nSequence );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_CLEAR_IK_TARGETS    , m_bClearIkTargets );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_IS_RAGDOLL          , m_bIsRagdoll );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_CREATE_IK_CONTEXT   , m_bShouldCreateIkContext );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_INTERP_EFFECT_ACTIVE, m_bInterpEffectActive );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_CYCLE               , m_flCycle );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_PLAYBACKRATE        , m_flPlaybackRate );
	WRITE_IF_MODIFIED( MODIFIEDFLAG_FRAMECOUNT          , m_nFrameCount );

	if ( m_fModified & MODIFIEDFLAG_BONELIST )
	{
		WriteBoneList( pBuffer );
	}

	WRITE_IF_MODIFIED( MODIFIEDFLAG_NUM_POSEPARAMS      , m_nNumPoseParams );	// NOTE: Written every frame
	for ( int i = 0; i < m_nNumPoseParams; ++i )
	{
		WRITE_IF_MODIFIED(
			m_fModified & ( MODIFIEDFLAG_POSEPARAM_BEGIN << i ),
			m_poseParameters[ i ]
		);
	}
}

void ServerDemoPacket_BaseAnimating::AddTextOverlaysForModifiedFields( Vector const& origin ) const
{
	SETUP_TEXT_OVERLAYS( 6 );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_SKIN                , "skin" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_BODY                , "body" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_SEQUENCE            , "sequence" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_CLEAR_IK_TARGETS    , "clear ik targets" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_IS_RAGDOLL          , "ragdoll" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_CREATE_IK_CONTEXT   , "create ik context" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_INTERP_EFFECT_ACTIVE, "interp effect active" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_CYCLE               , "cycle" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_PLAYBACKRATE        , "playback rate" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_FRAMECOUNT          , "frame count" );
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_BONELIST            , "bone list" );

	ADD_TEXT_OVERLAY( MODIFIEDFLAG_NUM_POSEPARAMS      , "# pose params" );
	char str[32];
	for ( int i = 0; i < m_nNumPoseParams; ++i )
	{
		V_snprintf( str, sizeof(str), "pose parameter %d", i );
		ADD_TEXT_OVERLAY( MODIFIEDFLAG_POSEPARAM_BEGIN << i, str );
	}
}

//------------------------------------------------------------------------------------------------------------------------

bool ServerDemoPacket_BaseAnimatingOverlay::CompareAndCacheModifiedFields( ServerDemoPacket_BaseAnimatingOverlay const& other )
{
	// Reset
	m_fModified = 0;

	for ( int i = 0; i < other.m_nLayers; ++i )	// NOTE: we use other's # layers since it contains the current state
	{
		COMPARE_AND_CACHE_MODIFIED_FIELDS( GetFlagIndex( i, MODIFIEDFLAG_LAYER_WEIGHT           ), m_layers[ i ].m_flWeight );
		COMPARE_AND_CACHE_MODIFIED_FIELDS( GetFlagIndex( i, MODIFIEDFLAG_LAYER_SEQUENCE         ), m_layers[ i ].m_nSequence );
		COMPARE_AND_CACHE_MODIFIED_FIELDS( GetFlagIndex( i, MODIFIEDFLAG_LAYER_PREVCYCLE        ), m_layers[ i ].m_flPrevCycle );
		COMPARE_AND_CACHE_MODIFIED_FIELDS( GetFlagIndex( i, MODIFIEDFLAG_LAYER_CYCLE            ), m_layers[ i ].m_flCycle );
		COMPARE_AND_CACHE_MODIFIED_FIELDS( GetFlagIndex( i, MODIFIEDFLAG_LAYER_ORDER            ), m_layers[ i ].m_nOrder );
		COMPARE_AND_CACHE_MODIFIED_FIELDS( GetFlagIndex( i, MODIFIEDFLAG_LAYER_PLAYBACKRATE     ), m_layers[ i ].m_flPlaybackRate );
		COMPARE_AND_CACHE_MODIFIED_FIELDS( GetFlagIndex( i, MODIFIEDFLAG_LAYER_LAYERANIMTIME    ), m_layers[ i ].m_flLayerAnimtime );
		COMPARE_AND_CACHE_MODIFIED_FIELDS( GetFlagIndex( i, MODIFIEDFLAG_LAYER_LAYERFADEOUTTIME ), m_layers[ i ].m_flLayerFadeOuttime );
	}

	bool const bStateChanged = m_fModified != 0;

	// Write # layers every frame
	m_fModified |= ServerDemoPacket_BaseAnimatingOverlay::MODIFIEDFLAG_NUMLAYERS;

	return bStateChanged;
}

void ServerDemoPacket_BaseAnimatingOverlay::ReadModifiedDataFromBuffer( CCircularBuffer* pBuffer )
{
	READ_IF_MODIFIED( MODIFIEDFLAG_NUMLAYERS, m_nLayers );

	for ( int i = 0; i < m_nLayers; ++i )	// NOTE: we use other's # layers since it contains the current state
	{
		READ_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_WEIGHT           ), m_layers[ i ].m_flWeight );
		READ_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_SEQUENCE         ), m_layers[ i ].m_nSequence );
		READ_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_PREVCYCLE        ), m_layers[ i ].m_flPrevCycle );
		READ_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_CYCLE            ), m_layers[ i ].m_flCycle );
		READ_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_ORDER            ), m_layers[ i ].m_nOrder );
		READ_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_PLAYBACKRATE     ), m_layers[ i ].m_flPlaybackRate );
		READ_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_LAYERANIMTIME    ), m_layers[ i ].m_flLayerAnimtime );
		READ_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_LAYERFADEOUTTIME ), m_layers[ i ].m_flLayerFadeOuttime );
	}
}

void ServerDemoPacket_BaseAnimatingOverlay::WriteModifiedDataToBuffer( CCircularBuffer* pBuffer )
{
	WRITE_IF_MODIFIED( MODIFIEDFLAG_NUMLAYERS, m_nLayers );

	for ( int i = 0; i < m_nLayers; ++i )	// NOTE: we use other's # layers since it contains the current state
	{
		WRITE_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_WEIGHT           ), m_layers[ i ].m_flWeight );
		WRITE_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_SEQUENCE         ), m_layers[ i ].m_nSequence );
		WRITE_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_PREVCYCLE        ), m_layers[ i ].m_flPrevCycle );
		WRITE_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_CYCLE            ), m_layers[ i ].m_flCycle );
		WRITE_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_ORDER            ), m_layers[ i ].m_nOrder );
		WRITE_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_PLAYBACKRATE     ), m_layers[ i ].m_flPlaybackRate );
		WRITE_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_LAYERANIMTIME    ), m_layers[ i ].m_flLayerAnimtime );
		WRITE_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_LAYERFADEOUTTIME ), m_layers[ i ].m_flLayerFadeOuttime );
	}
}

void ServerDemoPacket_BaseAnimatingOverlay::CopyModifiedFieldsToRecordingState( BaseAnimatingOverlayRecordingState_t& dst )
{
	COPY_IF_MODIFIED( MODIFIEDFLAG_NUMLAYERS, dst.m_nLayers, m_nLayers );

	for ( int i = 0; i < m_nLayers; ++i )	// NOTE: we use other's # layers since it contains the current state
	{
		COPY_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_WEIGHT           ), dst.m_layers[ i ].m_flWeight          , m_layers[ i ].m_flWeight );
		COPY_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_SEQUENCE         ), dst.m_layers[ i ].m_nSequence         , m_layers[ i ].m_nSequence );
		COPY_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_PREVCYCLE        ), dst.m_layers[ i ].m_flPrevCycle       , m_layers[ i ].m_flPrevCycle );
		COPY_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_CYCLE            ), dst.m_layers[ i ].m_flCycle           , m_layers[ i ].m_flCycle );
		COPY_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_ORDER            ), dst.m_layers[ i ].m_nOrder            , m_layers[ i ].m_nOrder );
		COPY_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_PLAYBACKRATE     ), dst.m_layers[ i ].m_flPlaybackRate    , m_layers[ i ].m_flPlaybackRate );
		COPY_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_LAYERANIMTIME    ), dst.m_layers[ i ].m_flLayerAnimtime   , m_layers[ i ].m_flLayerAnimtime );
		COPY_IF_MODIFIED( GetFlagIndex( i, MODIFIEDFLAG_LAYER_LAYERFADEOUTTIME ), dst.m_layers[ i ].m_flLayerFadeOuttime, m_layers[ i ].m_flLayerFadeOuttime );
	}
}

void ServerDemoPacket_BaseAnimatingOverlay::AddTextOverlaysForModifiedFields( Vector const& origin ) const
{
	SETUP_TEXT_OVERLAYS( 22 );	
	ADD_TEXT_OVERLAY( MODIFIEDFLAG_NUMLAYERS, "# layers" );

	for ( int i = 0; i < m_nLayers; ++i )	// NOTE: we use other's # layers since it contains the current state
	{
		ADD_INDEXED_TEXT_OVERLAY( i, GetFlagIndex( i, MODIFIEDFLAG_LAYER_WEIGHT           ), "weight" );
		ADD_INDEXED_TEXT_OVERLAY( i, GetFlagIndex( i, MODIFIEDFLAG_LAYER_SEQUENCE         ), "sequence" );
		ADD_INDEXED_TEXT_OVERLAY( i, GetFlagIndex( i, MODIFIEDFLAG_LAYER_PREVCYCLE        ), "prev cycle" );
		ADD_INDEXED_TEXT_OVERLAY( i, GetFlagIndex( i, MODIFIEDFLAG_LAYER_CYCLE            ), "cycle" );
		ADD_INDEXED_TEXT_OVERLAY( i, GetFlagIndex( i, MODIFIEDFLAG_LAYER_ORDER            ), "order" );
		ADD_INDEXED_TEXT_OVERLAY( i, GetFlagIndex( i, MODIFIEDFLAG_LAYER_PLAYBACKRATE     ), "playback rate" );
		ADD_INDEXED_TEXT_OVERLAY( i, GetFlagIndex( i, MODIFIEDFLAG_LAYER_LAYERANIMTIME    ), "anim time" );
		ADD_INDEXED_TEXT_OVERLAY( i, GetFlagIndex( i, MODIFIEDFLAG_LAYER_LAYERFADEOUTTIME ), "fade out time" );
	}
}

//------------------------------------------------------------------------------------------------------------------------

void ServerDemoPacket_BaseFlex::WriteModifiedDataToBuffer( CCircularBuffer* pBuffer )
{

}

void ServerDemoPacket_Camera::WriteModifiedDataToBuffer( CCircularBuffer* pBuffer )
{

}
