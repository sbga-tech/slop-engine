// ZombieBotBody.h
// Common infected zombie body interface
// Author: Michael Booth, May 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _ZOMBIE_BOT_BODY_H_
#define _ZOMBIE_BOT_BODY_H_

#include "nextbotbodyinterface.h"

class INextBot;
class NextBotCombatCharacter;

//--------------------------------------------------------------------------------------------
#ifdef TO_DO
class ActivityConstraints
{
public:
	ActivityConstraints( Activity act );
	virtual ~ActivityConstraints();

	/// return true if 'nextActivity' is a valid successor to this activity
	virtual bool CanChangeTo( Activity nextActivity ) const = 0;	
	
	/// return a valid activity in response to physical contact
	virtual Activity ContactReponse( CBaseEntity *other, CGameTrace *result = NULL ) const = 0;
};
#endif


//--------------------------------------------------------------------------------------------
class ZombieBotBody : public IBody
{
public:
	ZombieBotBody( INextBot *bot );

	virtual void Reset( void );										// reset locomotor to initial state
	virtual void Update( void );									// update body state

	virtual bool SetPosition( const Vector &pos );

	virtual const Vector &GetEyePosition( void ) const;				// return the eye position of the bot in world coordinates
	virtual const Vector &GetViewVector( void ) const;				// return the view unit direction vector in world coordinates
	virtual void AimHeadTowards( const Vector &lookAtPos, 
								 LookAtPriorityType priority = BORING, 
								 float duration = 0.0f,
								 INextBotReply *replyWhenAimed = NULL,
								 const char *reason = NULL );		// aim the bot's head towards the given goal
	virtual void AimHeadTowards( CBaseEntity *subject,
								 LookAtPriorityType priority = BORING, 
								 float duration = 0.0f,
								 INextBotReply *replyWhenAimed = NULL,
								 const char *reason = NULL );		// continually aim the bot's head towards the given subject

	virtual bool StartActivity( Activity act, unsigned int flags = 0 );
	virtual int SelectAnimationSequence( Activity act ) const;		// given an Activity, select and return a specific animation sequence within it

	virtual Activity GetActivity( void ) const;						// return currently animating activity
	virtual bool IsActivity( Activity act ) const;					// return true if currently animating activity matches the given one
	virtual bool HasActivityType( unsigned int flags ) const;		// return true if currently animating activity has any of the given flags

	virtual void SetDesiredPosture( PostureType posture );			// request a posture change
	virtual PostureType GetDesiredPosture( void ) const;			// get posture body is trying to assume
	virtual bool IsDesiredPosture( PostureType posture ) const;		// return true if body is trying to assume this posture
	virtual bool IsInDesiredPosture( void ) const;					// return true if body's actual posture matches its desired posture

	virtual PostureType GetActualPosture( void ) const;				// return body's current actual posture
	virtual bool IsActualPosture( PostureType posture ) const;		// return true if body is actually in the given posture

	virtual bool IsPostureMobile( void ) const;						// return true if body's current posture allows it to move around the world
	virtual bool IsPostureChanging( void ) const;					// return true if body's posture is in the process of changing to new posture
	

	virtual void SetArousal( ArousalType arousal );					// arousal level change
	virtual ArousalType GetArousal( void ) const;					// get arousal level
	virtual bool IsArousal( ArousalType arousal ) const;			// return true if body is at this arousal level


	virtual float GetHullWidth( void ) const;						// width of bot's collision hull in XY plane
	virtual float GetHullHeight( void ) const;						// height of bot's current collision hull based on posture
	virtual float GetStandHullHeight( void ) const;					// height of bot's collision hull when standing
	virtual float GetCrouchHullHeight( void ) const;				// height of bot's collision hull when crouched
	virtual const Vector &GetHullMins( void ) const;				// return current collision hull minimums based on actual body posture
	virtual const Vector &GetHullMaxs( void ) const;				// return current collision hull maximums based on actual body posture

	virtual unsigned int GetSolidMask( void ) const;				// return the bot's collision mask (hack until we get a general hull trace abstraction here or in the locomotion interface)

	// events ----------------------------------------------------------------------------------
	virtual void OnLeaveGround( CBaseEntity *ground );				// invoked when bot leaves ground for any reason
	virtual void OnLandOnGround( CBaseEntity *ground );				// invoked when bot lands on the ground after being in the air
	virtual void OnInjured( const CTakeDamageInfo &info );			// invoked when bot is damaged by something
	virtual void OnModelChanged( void );							// invoked when the bot's model has been changed
	virtual void OnAnimationEvent( animevent_t *event );			// when a QC-file animation event is triggered by the current animation sequence
	virtual CBaseEntity *GetEntity( void );


protected:
	NextBotCombatCharacter *m_nextBot;

	int m_eyeAttachmentIndex;						// attachment index for eye orientation and position
	Vector m_eyeOffset;								// keep offset from abs origin
	Vector m_viewVector;
	CountdownTimer m_eyePollTimer;
	
	PostureType m_desiredPosture;
	PostureType m_actualPosture;
	bool m_isChangingPosture;
	Activity GetPostureTransitionActivity( PostureType desiredPosture ) const;
	
	ArousalType m_arousal;

	Activity m_animActivity;
	unsigned int m_activityFlags;
	int m_animSequence;

	Activity m_desiredAnimActivity;
	unsigned int m_desiredActivityFlags;
	bool IsActivityTransitory( Activity act ) const;	// return true if this activity is transitory and our prior activity should resume once this is done
	bool IsActivityLandingAfterFalling( Activity act ) const;	// return true if this activity is some form of landing onto the ground after a fall

	bool m_hasMotionControlOverride;				// temp hack to resolve component contention

	int m_moveXPoseParameter;	
	int m_moveYPoseParameter;	
	int m_bodyYawPoseParameter;	
	int m_bodyPitchPoseParameter;	
	int m_leanYawPoseParameter;	
	int m_leanPitchPoseParameter;	

	CountdownTimer m_vocalizeInjuryTimer;

	CountdownTimer m_triggerTouchTimer;				// Rate limit updating which triggers we're touching
	Vector		   m_vecLastTriggerTouchPosition;

private:
	mutable Vector m_hullMins;						// DO NOT USE: Internal data for GetHullMins()
	mutable Vector m_hullMaxs;						// DO NOT USE: Internal data for GetHullMaxs()
	mutable Vector m_eyePosition;					// DO NOT USE: Internal data for GetEyePosition()
};

inline bool ZombieBotBody::HasActivityType( unsigned int flags ) const
{
	return (m_activityFlags & flags) ? true : false;
}


inline bool ZombieBotBody::IsActivity( Activity act ) const
{
	return (act == m_animActivity);
}


inline Activity ZombieBotBody::GetActivity( void ) const
{
	return m_animActivity;
}


inline bool ZombieBotBody::IsPostureMobile( void ) const
{
	return ( !m_isChangingPosture && m_actualPosture != SIT && m_actualPosture != LIE );
}


inline bool ZombieBotBody::IsPostureChanging( void ) const
{
	return m_isChangingPosture;
}


inline IBody::PostureType ZombieBotBody::GetDesiredPosture( void ) const
{
	return m_desiredPosture;
}


inline bool ZombieBotBody::IsDesiredPosture( IBody::PostureType posture ) const
{
	return posture == m_desiredPosture;
}


inline bool ZombieBotBody::IsInDesiredPosture( void ) const
{
	return m_desiredPosture == m_actualPosture;
}


inline IBody::PostureType ZombieBotBody::GetActualPosture( void ) const
{
	return m_actualPosture;
}


inline bool ZombieBotBody::IsActualPosture( IBody::PostureType posture ) const
{
	return posture == m_actualPosture;
}


inline void ZombieBotBody::SetArousal( IBody::ArousalType arousal )
{
	m_arousal = arousal;
}


inline IBody::ArousalType ZombieBotBody::GetArousal( void ) const
{
	return m_arousal;
}


inline bool ZombieBotBody::IsArousal( IBody::ArousalType arousal ) const
{
	return arousal == m_arousal;
}


inline unsigned int ZombieBotBody::GetSolidMask( void ) const
{
	return MASK_NPCSOLID;
}


#endif  // _ZOMBIE_BOT_BODY_H_
