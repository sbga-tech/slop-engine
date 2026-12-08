// NextBotVisionInterface.cpp
// Implementation of common vision system
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "nav.h"
#include "functorutils.h"

#include "nextbot.h"
#include "nextbotvisioninterface.h"
#include "nextbotbodyinterface.h"
#include "nextbotutil.h"
#include "querycache.h"

#include "tier0/vprof.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar NextBotBlind( "nb_blind", "0", FCVAR_CHEAT, "Disable vision" );


//------------------------------------------------------------------------------------------
/**
 * Reset to initial state
 */
void IVision::Reset( void )
{
	INextBotComponent::Reset();
	m_body = GetBot()->GetBodyInterface();

	m_recognizedSet.RemoveAll();
	m_threat = NULL;
	m_lastUpdateTimestamp = 0.0f;

	m_FOV = GetDefaultFieldOfView();
	m_cosHalfFOV = cos( 0.5f * m_FOV * M_PI / 180.0f );
	
	for( int i=0; i<MAX_TEAMS; ++i )
	{
		m_notVisibleTimer[i].Invalidate();
	}
}


//------------------------------------------------------------------------------------------
CBaseEntity *IVision::GetPrimaryRecognizedThreat( void ) const
{
	// check in case status changes between updates
	if ( m_threat.Get() && !IsIgnored( m_threat ) )
	{
		return m_threat;
	}
	
	return NULL;
}


//------------------------------------------------------------------------------------------
/**
 * Return the closest recognized entity
 */
CBaseEntity *IVision::GetClosestRecognized( int team ) const
{
	const Vector &myPos = GetBot()->GetPosition();
	
	CBaseEntity *close = NULL;
	float closeRange = 999999999.9f;
	
	for( int i=0; i < m_recognizedSet.Count(); ++i )
	{
		if ( m_recognizedSet[ i ].m_who.Get() != NULL )
		{
			if ( team == TEAM_ANY || m_recognizedSet[ i ].m_who->GetTeamNumber() == team )
			{
				Vector to = m_recognizedSet[ i ].m_who->GetAbsOrigin() - myPos;
				float rangeSq = to.LengthSqr();
				
				if ( rangeSq < closeRange )
				{
					close = m_recognizedSet[ i ].m_who;
					closeRange = rangeSq;
				}
			}
		}
	}
	
	return close;
}


//------------------------------------------------------------------------------------------
/**
 * Return the closest recognized entity that passes the given filter
 */
CBaseEntity *IVision::GetClosestRecognized( const INextBotEntityFilter &filter ) const
{
	const Vector &myPos = GetBot()->GetPosition();

	CBaseEntity *close = NULL;
	float closeRange = 999999999.9f;

	for( int i=0; i < m_recognizedSet.Count(); ++i )
	{
		if ( m_recognizedSet[ i ].m_who.Get() != NULL )
		{
			if ( filter.IsAllowed( m_recognizedSet[ i ].m_who) )
			{
				Vector to = m_recognizedSet[ i ].m_who->GetAbsOrigin() - myPos;
				float rangeSq = to.LengthSqr();

				if ( rangeSq < closeRange )
				{
					close = m_recognizedSet[ i ].m_who;
					closeRange = rangeSq;
				}
			}
		}
	}

	return close;	
}


//------------------------------------------------------------------------------------------
/**
 * Return the number of actors on the given team visible to us closer than rangeLimit
 */
int IVision::GetRecognizedCount( int team, float rangeLimit ) const
{
	int count = 0;

	FOR_EACH_VEC( m_recognizedSet, it )
	{
		const RecognizeInfo *info = &m_recognizedSet[ it ];

		if ( info->m_who != NULL )
		{
			if ( team == TEAM_ANY || info->m_who->GetTeamNumber() == team )
			{
				if ( rangeLimit < 0.0f || GetBot()->IsRangeLessThan( info->m_who, rangeLimit ) )
				{
					++count;
				}
			}
		}
	}

	return count;
}


//------------------------------------------------------------------------------------------
class ConsiderRecognizedSet
{
public:
	ConsiderRecognizedSet( INextBot *bot, float lastTime )
	{
		m_bot = bot;
		m_lastTime = lastTime;
		m_threat = NULL;
	}
	
	bool operator() ( CBaseEntity *who, const Vector &where, float when )
	{
		// track the gravest threat
		CBaseCombatCharacter *newThreat = who->MyCombatCharacterPointer();
		if ( newThreat )
		{
			if ( newThreat->IsAlive() && m_bot->IsEnemy( newThreat ) )
			{
				if ( m_threat == NULL )
				{
					m_threat = newThreat;
				}
				else
				{
					m_threat = m_bot->GetIntentionInterface()->SelectMoreDangerousThreat( m_bot, m_bot->GetEntity(), m_threat, newThreat );
				}
			}
		}
				
		// emit new recognize events
		if ( when > m_lastTime )
		{
			if ( m_bot->IsDebugging( NEXTBOT_VISION ) )
			{
				ConColorMsg( Color( 0, 255, 0, 255 ), "%3.2f: %s caught sight of %s(#%d)\n", 
								gpGlobals->curtime,
								m_bot->GetDebugIdentifier(),
								who->GetClassname(),
								who->entindex() );

				IBody *body = m_bot->GetBodyInterface();
				if ( body )
				{
					NDebugOverlay::Line( body->GetEyePosition(), who->WorldSpaceCenter(), 255, 255, 0, false, 0.2f );
				}
			}

			m_bot->OnSight( who );
		}
		else if ( m_bot->IsDebugging( NEXTBOT_VISION ) )
		{
			IBody *body = m_bot->GetBodyInterface();
			if ( body )
			{
				NDebugOverlay::Line( body->GetEyePosition(), who->WorldSpaceCenter(), 255, 0, 0, false, 0.2f );
			}
		}
		
		return true;
	}
	
	CBaseCombatCharacter *GetThreat( void ) const
	{
		return m_threat;
	}
	
	INextBot *m_bot;
	float m_lastTime;
	CBaseCombatCharacter *m_threat;
};


//------------------------------------------------------------------------------------------
class CollectVisible
{
public:
	CollectVisible( IVision *vision )
	{
		m_vision = vision;
	}
	
	bool operator() ( CBaseCombatCharacter *actor )
	{
		if ( !m_vision->IsIgnored( actor ) &&
			 actor->IsAlive() &&
			 !actor->IsGhost() &&
			 actor != m_vision->GetBot()->GetEntity() &&
			 m_vision->IsAbleToSee( actor, IVision::USE_FOV ) )
		{
			m_recognized.AddToTail( actor );	
		}
			
		return true;
	}
	
	bool Contains( CBaseEntity *entity ) const
	{
		for( int i=0; i < m_recognized.Count(); ++i )
		{
			if ( entity->entindex() == m_recognized[ i ]->entindex() )
			{
				return true;
			}
		}
		return false;
	}
	
	IVision *m_vision;
	CUtlVector< CBaseCombatCharacter * > m_recognized;
};


//------------------------------------------------------------------------------------------
void IVision::UpdateRecognizedSet( void )
{
	VPROF_BUDGET( "IVision::UpdateRecognizedSet", "NextBot" );

	// collect set of visible actors at this moment
	CollectVisible visibleNow( this );
	ForEachActor( visibleNow );
	
	// update recognized set with new data
	{	
		int i;
		for( i=0; i < m_recognizedSet.Count(); ++i )
		{
			// clear out invalid handles
			if ( m_recognizedSet[i].m_who.Get() == NULL )
			{
				m_recognizedSet.Remove( i );
				--i;
				continue;
			}
			
			if ( visibleNow.Contains( m_recognizedSet[i].m_who.Get() ) )
			{
				// already recognized - update position
				m_recognizedSet[i].m_pos = m_recognizedSet[i].m_who->GetAbsOrigin();
				
				// restart 'not seen' timer
				m_notVisibleTimer[ m_recognizedSet[i].m_who->GetTeamNumber() ].Start();
			}
			else
			{
				// previously recognized entity is no longer visible - forget
				const float forgetTime = 0.5f; //3.0f;
				if ( m_recognizedSet[i].m_recognizeTime < gpGlobals->curtime - forgetTime )
				{
					// lost sight of this subject
					if ( GetBot()->IsDebugging( NEXTBOT_VISION ) )
					{
						ConColorMsg( Color( 255, 0, 0, 255 ), "%3.2f: %s Lost sight of %s(#%d)\n", 
										gpGlobals->curtime,
										GetBot()->GetDebugIdentifier(),
										m_recognizedSet[i].m_who->GetClassname(),
										m_recognizedSet[i].m_who->entindex() );
					}

					GetBot()->OnLostSight( m_recognizedSet[i].m_who );
					
					m_recognizedSet.Remove( i );
					--i;
				}			
			}
		}
	}
		
	// check for new recognizes
	{
		int i, j;
		for( i=0; i < visibleNow.m_recognized.Count(); ++i )
		{	
			for( j=0; j < m_recognizedSet.Count(); ++j )
			{
				if ( visibleNow.m_recognized[i] == m_recognizedSet[j].m_who )
				{
					break;
				}
			}
			
			if ( j == m_recognizedSet.Count() )
			{
				// new recognize - emit OnSight() event after reaction time has passed
				RecognizeInfo info;
				info.m_who = visibleNow.m_recognized[i];
				info.m_pos = visibleNow.m_recognized[i]->GetAbsOrigin();
				info.m_recognizeTime = gpGlobals->curtime + GetMinRecognizeTime();
				
				m_recognizedSet.AddToTail( info );
			}
		}
	}
}


//------------------------------------------------------------------------------------------
/**
 * Update internal state
 */
void IVision::Update( void )
{
	VPROF_BUDGET( "IVision::Update", "NextBotExpensive" );

	// throttle update rate
	if ( !m_scanTimer.IsElapsed() )
	{
		return;
	}

	m_scanTimer.Start( 0.5f * GetMinRecognizeTime() );

	bool bIsBlind = NextBotBlind.GetBool();
	CTerrorPlayer *pBot = ToTerrorPlayer( GetBot()->GetEntity() );
	if ( pBot && ( pBot->GetSenseFlags() & CTerrorPlayer::CANT_SEE ) )
		bIsBlind = true;

	if ( bIsBlind )
	{
		m_recognizedSet.RemoveAll();
		m_threat = NULL;
		return;
	}

	UpdateRecognizedSet();

	// select the most dangerous threat	
	ConsiderRecognizedSet consider( GetBot(), m_lastUpdateTimestamp );
	ForEachRecognized( consider );

	if ( m_threat != consider.GetThreat() )
	{
		// our threat has changed
		m_threat = consider.GetThreat();

		GetBot()->OnThreatChanged( m_threat );
	}

	m_lastUpdateTimestamp = gpGlobals->curtime;
}


//------------------------------------------------------------------------------------------
bool IVision::IsAbleToSee( CBaseEntity *subject, FieldOfViewCheckType checkFOV, Vector *visibleSpot ) const
{
	VPROF_BUDGET( "IVision::IsAbleToSee", "NextBotExpensive" );

	if ( m_body == NULL )
	{
		return true;
	}

	if ( GetBot()->IsRangeGreaterThan( subject, GetMaxVisionRange() ) )
	{
		return false;
	}
	
	if ( GetBot()->GetEntity()->IsHiddenByFog( subject ) )
	{
		// lost in the fog
		return false;
	}

	if ( checkFOV == USE_FOV && !IsInFieldOfView( subject ) )
	{
		return false;
	}
	
	if ( !IsNoticed( subject ) )
	{
		return false;
	}

	// do actual line-of-sight trace
	return IsLineOfSightClearToEntity( subject );
}


//------------------------------------------------------------------------------------------
bool IVision::IsAbleToSee( const Vector &pos, FieldOfViewCheckType checkFOV ) const
{
	VPROF_BUDGET( "IVision::IsAbleToSee", "NextBotExpensive" );

	if ( m_body == NULL )
	{
		return true;
	}
	
	if ( GetBot()->IsRangeGreaterThan( pos, GetMaxVisionRange() ) )
	{
		return false;
	}

	if ( GetBot()->GetEntity()->IsHiddenByFog( pos ) )
	{
		// lost in the fog
		return false;
	}

	if ( checkFOV == USE_FOV && !IsInFieldOfView( pos ) )
	{
		return false;
	}

	// do actual line-of-sight trace	
	return IsLineOfSightClear( pos );
}


//------------------------------------------------------------------------------------------
/**
 * Angle given in degrees
 */
void IVision::SetFieldOfView( float horizAngle )
{
	m_FOV = horizAngle;
	m_cosHalfFOV = cos( 0.5f * m_FOV * M_PI / 180.0f );
}


//------------------------------------------------------------------------------------------
bool IVision::IsInFieldOfView( const Vector &pos ) const
{
	if ( m_body )
	{
#ifdef CHECK_OLD_CODE_AGAINST_NEW
		bool bCheck = PointWithinViewAngle( m_body->GetEyePosition(), pos, m_body->GetViewVector(), m_cosHalfFOV );
		Vector to = pos - m_body->GetEyePosition();
		to.NormalizeInPlace();
		
		float cosDiff = DotProduct( m_body->GetViewVector(), to );
		
		if ( ( cosDiff > m_cosHalfFOV ) != bCheck )
		{
			Assert(0);
			bool bCheck2 =
				PointWithinViewAngle( m_body->GetEyePosition(), pos, m_body->GetViewVector(), m_cosHalfFOV );

		}

		return ( cosDiff > m_cosHalfFOV );
#else
		return PointWithinViewAngle( m_body->GetEyePosition(), pos, m_body->GetViewVector(), m_cosHalfFOV );
#endif
	}
	
	return true;
}


//------------------------------------------------------------------------------------------
bool IVision::IsInFieldOfView( CBaseEntity *subject ) const
{
	/// @todo check more points
	if ( IsInFieldOfView( subject->WorldSpaceCenter() ) )
	{
		return true;
	}

	return IsInFieldOfView( subject->EyePosition() );
}


//------------------------------------------------------------------------------------------
/**
 * Return true if the ray to the given point is unobstructed
 */
bool IVision::IsLineOfSightClear( const Vector &pos ) const
{
	VPROF_BUDGET( "IVision::IsLineOfSightClear", "NextBot" );
	VPROF_INCREMENT_COUNTER( "IVision::IsLineOfSightClear", 1 );

	trace_t result;
	NextBotVisionTraceFilter filter( GetBot()->GetEntity(), COLLISION_GROUP_NONE );
	
	UTIL_TraceLine( m_body->GetEyePosition(), pos, MASK_L4D_VISION, &filter, &result );
	
	return ( result.fraction >= 1.0f && !result.startsolid );
}


//------------------------------------------------------------------------------------------
bool IVision::IsLineOfSightClearToEntity( CBaseEntity *subject, Vector *visibleSpot ) const
{
	VPROF_INCREMENT_COUNTER( "IVision::IsLineOfSightClearToEntity", 1 );
	VPROF_BUDGET( "IVision::IsLineOfSightClearToEntity", "NextBotSpiky" );

	bool bClear = IsLineOfSightBetweenTwoEntitiesClear( m_body->GetEntity(), EOFFSET_MODE_EYEPOSITION,
														subject, EOFFSET_MODE_WORLDSPACE_CENTER,
														subject, COLLISION_GROUP_NONE,
														MASK_L4D_VISION, VisionTraceFilterFunction, 1.0 );

#ifdef USE_NON_CACHE_QUERY
	trace_t result;
	NextBotTraceFilterIgnoreActors filter( subject, COLLISION_GROUP_NONE );
	
	UTIL_TraceLine( m_body->GetEyePosition(), subject->WorldSpaceCenter(), MASK_L4D_VISION, &filter, &result );
	Assert( result.DidHit() != bClear );
	if ( subject->IsPlayer() && ! bClear )
	{
		UTIL_TraceLine( m_body->GetEyePosition(), subject->EyePosition(), MASK_L4D_VISION, &filter, &result );
		bClear = IsLineOfSightBetweenTwoEntitiesClear( m_body->GetEntity(),
													   EOFFSET_MODE_EYEPOSITION,
													   subject, EOFFSET_MODE_EYEPOSITION,
													   subject, COLLISION_GROUP_NONE,
													   MASK_L4D_VISION, 
													   IgnoreActorsTraceFilterFunction, 1.0 );

		// this WILL assert - the query interface happens at a different time, and has hysteresis.
		Assert( result.DidHit() != bClear );
	}
#endif

	return bClear;
}


//------------------------------------------------------------------------------------------
/**
 * Are we looking directly at the given position
 */
bool IVision::IsLookingAt( const Vector &pos, float cosTolerance ) const
{
	Vector to = pos - GetBot()->GetBodyInterface()->GetEyePosition();
	to.NormalizeInPlace();

	Vector forward;
	AngleVectors( GetBot()->GetEntity()->EyeAngles(), &forward );

	return DotProduct( to, forward ) > cosTolerance;
}


//------------------------------------------------------------------------------------------
/**
 * Are we looking directly at the given actor
 */
bool IVision::IsLookingAt( const CBaseCombatCharacter *actor, float cosTolerance ) const
{
	return IsLookingAt( actor->EyePosition(), cosTolerance );
}


