//===== Copyright © 1996-2008, Valve Corporation, All rights reserved. ======//
//
// Purpose: Entity for displaying idling characters with no real AI
//
// $NoKeywords: $
//===========================================================================//

#include "cbase.h"
#include "basecombatcharacter.h"
#include "terrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//Not really a player or a bot. Just stands there and looks at nearby players without colliding or taking damage.
class CCommentaryDummy : public CBaseCombatCharacter
{
	DECLARE_CLASS( CCommentaryDummy, CBaseCombatCharacter );

public:
	DECLARE_DATADESC();

	virtual void Spawn( void )
	{
		BaseClass::Spawn();

		SetViewOffset( Vector( 0.0f, 0.0f, m_iEyeHeight ) );

		//give the dummy any requested weapons
		const char *szWeapons = m_iszStartingWeapons.ToCStr();
		if( szWeapons && szWeapons[0] )
		{
			int iLength = V_strlen( szWeapons ) + 1;
			char *szWorkString = (char *)stackalloc( iLength );
			memcpy( szWorkString, szWeapons, iLength );
			char *szStop = szWorkString + iLength;
			char *szCurrentStart = szWorkString;
			char *szParse = szWorkString;
			while( szParse < szStop )
			{
				if( (*szParse == ' ') || (*szParse == ',') || (*szParse == ';') || (*szParse == '\0') ) //allow several types of separators
				{
					*szParse = '\0';
					CBaseCombatWeapon *pWeapon = (CBaseCombatWeapon *)CreateEntityByName( szCurrentStart );
					if ( pWeapon != NULL )
					{
						pWeapon->SetLocalOrigin( EyePosition() );// Use eyes, not origin, or if touch fails the item risks falling through the ground
						pWeapon->AddSpawnFlags( SF_NORESPAWN );
						DispatchSpawn( pWeapon );
						Weapon_Equip( pWeapon );
					}
					szCurrentStart = szParse + 1;
				}
				++szParse;
			}
		}

		const char *pModelName = STRING( GetModelName() );
		PrecacheModel( pModelName );
		Precache();
		SetModel( pModelName );

		if( m_iszStartingAnim.ToCStr() == NULL )
		{
			m_iszStartingAnim = MAKE_STRING( "Idle_Calm_Pistol" );
		}

		int nSequence = LookupSequence( m_iszStartingAnim.ToCStr() );
		if( nSequence > ACTIVITY_NOT_AVAILABLE )
			ResetSequence( nSequence );
	}

	void InputSetAnimation( inputdata_t &inputdata )
	{
		int nSequence = LookupSequence( inputdata.value.String() );
		if( nSequence > ACTIVITY_NOT_AVAILABLE )
			ResetSequence( nSequence );
	}

	virtual void OnSequenceSet( int nOldSequence )
	{
		BaseClass::OnSequenceSet( nOldSequence );

		m_flAnimTime = gpGlobals->curtime;
		ResetClientsideFrame();
		SetPlaybackRate( 1.0f );
		SetCycle( 0.0f );

		m_headYawPoseParameter = -1;
		m_headPitchPoseParameter = -1;

		//really only need it on model change, but meh
		if( m_bLookAtPlayers )
		{
			if( m_iszHeadYawPoseParam.ToCStr() )
				m_headYawPoseParameter = LookupPoseParameter( m_iszHeadYawPoseParam.ToCStr() ); //"head_yaw"
			if( m_iszHeadPitchPoseParam.ToCStr() )
				m_headPitchPoseParameter = LookupPoseParameter( m_iszHeadPitchPoseParam.ToCStr() ); //"head_pitch"
		}

		SetThink( &CCommentaryDummy::AnimThink );
		if ( GetNextThink() <= gpGlobals->curtime )
			SetNextThink( gpGlobals->curtime + 0.1f );
	}

	Vector GetLookTarget( void )
	{
		Vector vForward;
		GetVectors( &vForward, NULL, NULL );
		Vector vEyePosition = EyePosition();

		CBaseEntity *pLookAt = NULL;
		float fMaxDistSq = FLT_MAX;

		for( int i=1; i<=gpGlobals->maxClients; ++i )
		{
			CTerrorPlayer *player = static_cast<CTerrorPlayer *>( UTIL_PlayerByIndex( i ) );

			if ( player == NULL )
				continue;

			if ( FNullEnt( player->edict() ) )
				continue;

			if ( !player->IsPlayer() )
				continue;

			if( !player->IsConnected() )
				continue;

			if( player->GetTeamNumber() != TEAM_SURVIVOR )
				continue;

			float flDistSq = (player->EyePosition() - vEyePosition).LengthSqr();

			if (fMaxDistSq > flDistSq)
			{
				//require that they be in front of the dummy
				Vector vLookNorm = player->EyePosition() - vEyePosition;
				vLookNorm.NormalizeInPlace();
				if( vLookNorm.Dot( vForward ) < 0.2f )
					continue;

				pLookAt = player;
				fMaxDistSq = flDistSq;
			}
		}

		if( pLookAt )
		{
			return pLookAt->EyePosition();
		}		

		return vEyePosition + (vForward * 64.0f); //look straight forward.
	}

	void AnimThink( void ) //adapted from dynamic props
	{
		if( IsSequenceFinished() && !SequenceLoops() )
		{
			SetCycle( 0.0f );
			ResetSequenceInfo(); //start over
		}

		float fSequenceLeft = (1.0f - GetCycle()) * SequenceDuration( GetSequence() );
		
		SetNextThink( gpGlobals->curtime + MIN( 0.1f, fSequenceLeft ) );		

		StudioFrameAdvance();
		DispatchAnimEvents(this);

		Vector vLookAt = GetLookTarget();		

		if( m_bLookAtPlayers )
		{
			SetHeadDirection( vLookAt );
			SetViewtarget( vLookAt );
		}
	}

	virtual void HandleAnimEvent( animevent_t *pEvent )
	{
		//eat all events to avoid warnings
	}

	//adapted from CAI_BaseNPC::SetHeadDirection() which isn't being compiled into the project
	void SetHeadDirection( const Vector &vTargetPos )
	{
		//--------------------------------------
		// Set head yaw
		//--------------------------------------
		Vector vEyePosition = EyePosition();
		float flDesiredYaw = UTIL_VecToYaw(vTargetPos - vEyePosition) - GetLocalAngles().y;
		if (flDesiredYaw > 180)
			flDesiredYaw -= 360;
		if (flDesiredYaw < -180)
			flDesiredYaw += 360;

		//const float iRate = 0.8;
		//m_flHeadYaw	= (iRate * m_flHeadYaw) + (1-iRate)*flDesiredYaw;

		float fTimePassed = gpGlobals->curtime - m_flLastHeadUpdate;
		m_flLastHeadUpdate = gpGlobals->curtime;
		float fRate = fTimePassed / 0.5f; //takes half a second to look at something. Not realistic by any means, but simple and good enough
		if( fRate > 1.0f )
			fRate = 1.0f;
		m_flHeadYaw	+= fRate * (flDesiredYaw - m_flHeadYaw);

		//if (m_flHeadYaw > 360)
		//	m_flHeadYaw = 0;

		//SetBoneController( 0, m_flHeadYaw );
		SetPoseParameter( m_headYawPoseParameter, m_flHeadYaw );



		//--------------------------------------
		// Set head pitch
		//--------------------------------------		
		float	fTargetDist		= (vTargetPos - vEyePosition).Length();
		float	fVertDist		= vTargetPos.z - vEyePosition.z;
		float	flDesiredPitch	= -RAD2DEG(atan(fVertDist/fTargetDist));

		// Make frame rate independent
		m_flHeadPitch += fRate * (flDesiredPitch - m_flHeadPitch);

		//if (m_flHeadPitch > 360)
		//	m_flHeadPitch = 0;

		//SetBoneController( 1, m_flHeadPitch );
		SetPoseParameter( m_headPitchPoseParameter, m_flHeadPitch );		
	}

	int m_iEyeHeight;
	float m_flHeadYaw;
	float m_flHeadPitch;
	float m_flLastHeadUpdate;
	int m_headYawPoseParameter;
	int m_headPitchPoseParameter;
	string_t m_iszHeadYawPoseParam;
	string_t m_iszHeadPitchPoseParam;
	string_t m_iszStartingAnim;
	string_t m_iszStartingWeapons;
	bool m_bLookAtPlayers;
};

LINK_ENTITY_TO_CLASS( commentary_dummy, CCommentaryDummy );

BEGIN_DATADESC( CCommentaryDummy )
DEFINE_KEYFIELD( m_iEyeHeight, FIELD_INTEGER, "EyeHeight"),
DEFINE_FIELD( m_flHeadYaw, FIELD_FLOAT ),
DEFINE_FIELD( m_flHeadPitch, FIELD_FLOAT ),
DEFINE_FIELD( m_flLastHeadUpdate, FIELD_FLOAT ),
DEFINE_FIELD( m_headYawPoseParameter, FIELD_INTEGER ),
DEFINE_FIELD( m_flLastHeadUpdate, FIELD_INTEGER ),
DEFINE_KEYFIELD( m_iszStartingAnim, FIELD_STRING, "StartingAnim"),
DEFINE_KEYFIELD( m_iszStartingWeapons, FIELD_STRING, "StartingWeapons"),
DEFINE_KEYFIELD( m_iszHeadYawPoseParam, FIELD_STRING, "HeadYawPoseParam"),
DEFINE_KEYFIELD( m_iszHeadPitchPoseParam, FIELD_STRING, "HeadPitchPoseParam"),
DEFINE_KEYFIELD( m_bLookAtPlayers, FIELD_BOOLEAN, "LookAtPlayers" ),
DEFINE_INPUTFUNC( FIELD_STRING,	"SetAnimation",	InputSetAnimation ),
END_DATADESC()

