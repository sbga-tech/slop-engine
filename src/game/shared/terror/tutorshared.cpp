// TutorShared.cpp
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "tutorshared.h"

#ifdef CLIENT_DLL
#include "clientterrorplayer.h"
#include "tutorclient.h"
#include "c_basetempentity.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#ifdef GAME_DLL

//--------------------------------------------------------------------------------------------------------
/**
 * Server side
 */
class CTutorLesson : public CBaseTempEntity
{
public:
	DECLARE_CLASS( CTutorLesson, CBaseTempEntity );
	DECLARE_SERVERCLASS();

	CTutorLesson( const char *name ) : CBaseTempEntity( name )
	{
	}

	CNetworkVar( TutorLessonType, m_lesson );
	CNetworkVar( EHANDLE, m_subject );
};

IMPLEMENT_SERVERCLASS_ST_NOBASE( CTutorLesson, DT_TETutorLesson )
	SendPropInt( SENDINFO( m_lesson ), Q_log2( NUM_LESSON_TYPES ) + 1, SPROP_UNSIGNED ),
	SendPropEHandle( SENDINFO( m_subject ) ),
END_SEND_TABLE()

static CTutorLesson g_TETutorLesson( "TutorLesson" );

void TE_TutorLesson( CBasePlayer *pPlayer, TutorLessonType lesson, CBaseEntity *subject = NULL )
{
	CSingleUserPlusObserversFilter filter( pPlayer, false );

	g_TETutorLesson.m_lesson = lesson;
	g_TETutorLesson.m_subject = subject;
	
	g_TETutorLesson.Create( filter, 0 );
}

#else

//--------------------------------------------------------------------------------------------------------
/** 
 * Client side
 */
class C_TutorLesson : public C_BaseTempEntity
{
public:
	DECLARE_CLASS( C_TutorLesson, C_BaseTempEntity );
	DECLARE_CLIENTCLASS();

	virtual void PostDataUpdate( DataUpdateType_t updateType )
	{
		if ( updateType != DATA_UPDATE_CREATED )
			return;

		TheTutorDisplay().StartLesson( m_lesson, m_subject );
	}

public:
	TutorLessonType m_lesson;
	EHANDLE m_subject;
};


IMPLEMENT_CLIENTCLASS_EVENT( C_TutorLesson, DT_TETutorLesson, CTutorLesson );

BEGIN_RECV_TABLE_NOBASE( C_TutorLesson, DT_TETutorLesson )
	RecvPropInt( RECVINFO( m_lesson ) ),
	RecvPropEHandle( RECVINFO( m_subject ) ),
END_RECV_TABLE()

#endif

