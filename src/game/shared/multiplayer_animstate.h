//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
//=============================================================================//
#ifndef MULTIPLAYERANIMSTATE_H
#define MULTIPLAYERANIMSTATE_H
#ifdef _WIN32
#pragma once
#endif

#include "convar.h"
#include "basecombatweapon_shared.h"

#if defined( CLIENT_DLL )
class C_BasePlayer;
#define CPlayer C_BasePlayer
#else
class CBasePlayer;
#endif

enum PlayerAnimEvent_t
{
	PLAYERANIMEVENT_INVALID,

	PLAYERANIMEVENT_ATTACK_PRIMARY,
	PLAYERANIMEVENT_ATTACK_SECONDARY,
	PLAYERANIMEVENT_ATTACK_GRENADE,
	PLAYERANIMEVENT_RELOAD,
	PLAYERANIMEVENT_RELOAD_LOOP,
	PLAYERANIMEVENT_RELOAD_END,
	PLAYERANIMEVENT_JUMP,
	PLAYERANIMEVENT_JUMPLAND,
	PLAYERANIMEVENT_SWIM,
	PLAYERANIMEVENT_DIE,
	PLAYERANIMEVENT_FLINCH_CHEST,
	PLAYERANIMEVENT_FLINCH_HEAD,
	PLAYERANIMEVENT_FLINCH_LEFTARM,
	PLAYERANIMEVENT_FLINCH_RIGHTARM,
	PLAYERANIMEVENT_FLINCH_LEFTLEG,
	PLAYERANIMEVENT_FLINCH_RIGHTLEG,
	PLAYERANIMEVENT_DOUBLEJUMP,
	PLAYERANIMEVENT_ATTACK_CANCEL,

	// Cancel.
	PLAYERANIMEVENT_CANCEL,
	PLAYERANIMEVENT_SPAWN,

	// Snap to current yaw exactly
	PLAYERANIMEVENT_SNAP_YAW,

	PLAYERANIMEVENT_CUSTOM,				// Used to play specific activities
	PLAYERANIMEVENT_CUSTOM_GESTURE,
	PLAYERANIMEVENT_CUSTOM_SEQUENCE,	// Used to play specific sequences
	PLAYERANIMEVENT_CUSTOM_GESTURE_SEQUENCE,

	// TF Specific. Here until there's a derived game solution to this.
	PLAYERANIMEVENT_ATTACK_PRE,
	PLAYERANIMEVENT_ATTACK_POST,
	PLAYERANIMEVENT_GRENADE1_DRAW,
	PLAYERANIMEVENT_GRENADE2_DRAW,
	PLAYERANIMEVENT_GRENADE1_THROW,
	PLAYERANIMEVENT_GRENADE2_THROW,
	PLAYERANIMEVENT_VOICE_COMMAND_GESTURE,

	// L4D specific
	PLAYERANIMEVENT_MELEE,
	PLAYERANIMEVENT_MELEE_SWEEP,
	PLAYERANIMEVENT_MELEE_SHOVE,
	PLAYERANIMEVENT_MELEE_STRAIGHT,
	PLAYERANIMEVENT_MELEE_STOMP,

	PLAYERANIMEVENT_RELOAD_START, // @TODO: probably redundant with PLAYERANIMEVENT_RELOAD, remove at some point

	PLAYERANIMEVENT_CHAINSAW_STARTUP,

	PLAYERANIMEVENT_FIRE_GUN_PRIMARY,
	PLAYERANIMEVENT_FIRE_GUN_SECONDARY,

	PLAYERANIMEVENT_HEAL_SELF_START,
	PLAYERANIMEVENT_HEAL_FRIEND_START,
	PLAYERANIMEVENT_HEAL_INCAPACITATED_START,
	PLAYERANIMEVENT_HEAL_INCAPACITATED_ABOVE_START,
	PLAYERANIMEVENT_HEAL_END,

	PLAYERANIMEVENT_REVIVE_START,	// we are being revived, and should start standing up
	PLAYERANIMEVENT_REVIVE_CANCEL,	// we were being revived, but it was canceled and we should flop back down
	PLAYERANIMEVENT_REVIVE_END,		// we have been successfully revived

	PLAYERANIMEVENT_USE_DEFIBRILLATOR,
	PLAYERANIMEVENT_REVIVE_FROM_DEATH,
	PLAYERANIMEVENT_USE_UPGRADEPACK,

	PLAYERANIMEVENT_USE_GAS_CAN_START,
	PLAYERANIMEVENT_USE_GAS_CAN_END,

	PLAYERANIMEVENT_USE_COLA_START,
	PLAYERANIMEVENT_USE_COLA_END,

	PLAYERANIMEVENT_FLINCH_FRONT,
	PLAYERANIMEVENT_FLINCH_BACK,

	PLAYERANIMEVENT_GRENADE_HAULBACK,
	PLAYERANIMEVENT_GRENADE_HOLD_LOOP,
	PLAYERANIMEVENT_GRENADE_TOSS,
	PLAYERANIMEVENT_THROW_GRENADE,
	PLAYERANIMEVENT_GRENADE_CANCEL,

	PLAYERANIMEVENT_PICKUP_ITEM,
	PLAYERANIMEVENT_DEPLOY,
	PLAYERANIMEVENT_GESTURE,
	PLAYERANIMEVENT_TUG,

	PLAYERANIMEVENT_STAGGER,	// 0 = forward, 1 = backward, 2 = left, 3 = right
	PLAYERANIMEVENT_CANCELSTAGGER,

	// Spitter
	PLAYERANIMEVENT_SPIT,
	
	// Charger
	PLAYERANIMEVENT_CHARGESTART,
	PLAYERANIMEVENT_CHARGESTOP,
	PLAYERANIMEVENT_CHARGER_PUMMEL,
	PLAYERANIMEVENT_CHARGER_POUND,
	PLAYERANIMEVENT_CHARGER_SLAMMING_INTO_GROUND,

	// Survivor
	PLAYERANIMEVENT_CHARGERHIT,
	PLAYERANIMEVENT_CHARGER_PUMMELED_ME,
	PLAYERANIMEVENT_CHARGER_POUNDED_ME,
	PLAYERANIMEVENT_CHARGER_CARRYING_ME,
	PLAYERANIMEVENT_CHARGER_SLAMMED_ME_INTO_WALL,
	PLAYERANIMEVENT_CHARGER_SLAMMED_ME_INTO_GROUND,

	// Hunter
	PLAYERANIMEVENT_HUNTER_POUNCING,
	PLAYERANIMEVENT_HUNTER_POUNCE_LANDED,  

	// Jockey
	PLAYERANIMEVENT_JOCKEY_RIDING,

	// Survivor
	PLAYERANIMEVENT_RIDDEN,

	// Survivor
	PLAYERANIMEVENT_POUNCEDON,
	
	// Smoker
	PLAYERANIMEVENT_SMOKER_TONGUE_PREPARE,
	PLAYERANIMEVENT_SMOKER_TONGUE_SHOOT,
	PLAYERANIMEVENT_SMOKER_TONGUE_REELIN,
	PLAYERANIMEVENT_SMOKER_TONGUE_MELEE,
	PLAYERANIMEVENT_SMOKER_TONGUE_RELEASE,

	// Survivor
	PLAYERANIMEVENT_SMOKER_TONGUE_ATTACKED,

	// Tank
	PLAYERANIMEVENT_TANK_THROW,     // 0 = underhand, 1 = overhand
	PLAYERANIMEVENT_TANK_CLIMB,		// 0 to 5 based on height
	PLAYERANIMEVENT_TANK_RAGE,		// 0 = at knockdown, 1 = at enemy, 2 = victory #1, 3 = victory #2

	// Survivor
	PLAYERANIMEVENT_TANKPUNCHED,


	PLAYERANIMEVENT_CUSTOMACTIVITY,
	PLAYERANIMEVENT_FIDGET,

	PLAYERANIMEVENT_COUNT
};

// Gesture Slots.
enum
{
	GESTURE_SLOT_ATTACK_AND_RELOAD,
	GESTURE_SLOT_GRENADE,
	GESTURE_SLOT_JUMP,
	GESTURE_SLOT_FIDGET,
	GESTURE_SLOT_FLINCH,
	GESTURE_SLOT_VCD,
	GESTURE_SLOT_CUSTOM,

	GESTURE_SLOT_COUNT,
};

#define GESTURE_SLOT_INVALID	-1

struct GestureSlot_t
{
	int					m_iGestureSlot;
	Activity			m_iActivity;
	bool				m_bAutoKill;
	bool				m_bLoop;
	bool				m_bActive;
	float				m_flFadeDuration;   // Total duration of forced fadeout
	float				m_flFadeCur;		// How much time is remaining in the forced fadeout
	CAnimationLayer		*m_pAnimLayer;
};

inline bool IsCustomPlayerAnimEvent( PlayerAnimEvent_t event )
{
	return ( event == PLAYERANIMEVENT_CUSTOM ) || ( event == PLAYERANIMEVENT_CUSTOM_GESTURE ) ||
		( event == PLAYERANIMEVENT_CUSTOM_SEQUENCE ) || ( event == PLAYERANIMEVENT_CUSTOM_GESTURE_SEQUENCE );
}

struct MultiPlayerPoseData_t
{
	int			m_iMoveX;
	int			m_iMoveY;
	int			m_iLeanX;
	int			m_iLeanY;

	int			m_iHeadAimPitch;
	int			m_iHeadAimYaw;
	int			m_iBodyAimPitch;
	int			m_iBodyAimYaw;

	int			m_iDismount;
	int			m_iTongueAngle;

	int			m_iVertVel;
	int			m_iHorizVel;

	int			m_iJockeyX;
	int			m_iJockeyY;

	float		m_flEstimateYaw;
	float		m_flLastAimTurnTime;

	void Init()
	{
		m_iMoveX = -1;
		m_iMoveY = -1;
		m_iLeanX = -1;
		m_iLeanY = -1;

		m_iHeadAimPitch = -1;
		m_iHeadAimYaw = -1;
		m_iBodyAimPitch = -1;
		m_iBodyAimYaw = -1;

		m_iDismount = -1;
		m_iTongueAngle = -1;
		
		m_iVertVel = -1;
		m_iHorizVel = -1;

		m_iJockeyX = -1;
		m_iJockeyY = -1;

		m_flEstimateYaw = 0.0f;
		m_flLastAimTurnTime = 0.0f;
	}
};

struct DebugPlayerAnimData_t
{
	float		m_flSpeed;
	float		m_flAimPitch;
	float		m_flAimYaw;
	float		m_flBodyHeight;
	Vector2D	m_vecMoveYaw;

	float		m_flHeadAimPitch;
	float		m_flHeadAimYaw;
	float		m_flBodyAimPitch;
	float		m_flBodyAimYaw;

	float		m_flCurrentFeetYaw;
	float		m_flGoalFeetYaw;
	bool		m_bIsBackpedaling;

	float		m_flEyeFeetDelta;
	float		m_flEyeGoalDelta;

	bool		m_bJumping;
	bool		m_bFalling;
	bool		m_bInAir;

	bool		m_bIncapped;
	bool		m_bBeingRevived;
	bool		m_bHangingFromLedge;

	Vector2D	m_vecWalk;
	Vector2D	m_vecRun;
	Vector2D	m_vecCrouch;
	Vector2D	m_vecAccel;

	float		m_flDismount;
	float		m_flTongueAngle;
	void Init()
	{
		m_flSpeed = 0.0f;
		m_flAimPitch = 0.0f;
		m_flAimYaw = 0.0f;
		m_flBodyHeight = 0.0f;
		m_vecMoveYaw.Init();

		m_flHeadAimPitch = 0.0f;
		m_flHeadAimYaw = 0.0f;
		m_flBodyAimPitch = 0.0f;
		m_flBodyAimYaw = 0.0f;

		m_flCurrentFeetYaw = 0.0f;
		m_flGoalFeetYaw = 0.0f;
		m_bIsBackpedaling = false;

		m_flEyeFeetDelta = 0.0f;
		m_flEyeGoalDelta = 0.0f;

		m_bJumping = false;
		m_bFalling = false;
		m_bInAir = false;

		m_bIncapped = false;
		m_bBeingRevived = false;
		m_bHangingFromLedge = false;

		m_vecWalk.Init();
		m_vecRun.Init();
		m_vecCrouch.Init();
		m_vecAccel.Init();

		m_flDismount = 0.0f;
		m_flTongueAngle = 0.0f;
	}
};

struct MultiPlayerMovementData_t
{
	// Set speeds to -1 if they are not used.
	float		m_flWalkSpeed;
	float		m_flRunSpeed;
	float		m_flSprintSpeed;	
	float		m_flBodyYawRate;
};


//=============================================================================
//
// Multi-Player Animation State
//
class CMultiPlayerAnimState
{
public:

	DECLARE_CLASS_NOBASE( CMultiPlayerAnimState );

	// Creation/Destruction
	CMultiPlayerAnimState() {}
	CMultiPlayerAnimState( CBasePlayer *pPlayer );
	~CMultiPlayerAnimState();

	// This is called by both the client and the server in the same way to trigger events for
	// players firing, jumping, throwing grenades, etc.
	virtual void ClearAnimationState();
	virtual void DoAnimationEvent( PlayerAnimEvent_t event, int nData = 0 );
	virtual Activity CalcMainActivity();	
	virtual void Update( float eyeYaw, float eyePitch );
	virtual void Release( void );

	Activity GetMainActivity() const;

	virtual void ResetMainActivity();

	const QAngle &GetRenderAngles();

	float GetEyeYaw() const { return m_flEyeYaw; }
	float GetFootYaw() const { return m_flCurrentFeetYaw; }

	virtual Activity TranslateActivity( Activity actDesired );
	virtual Activity UnTranslateActivity( Activity actTranslated ) const;

	// Debug
	virtual void ShowDebugInfo( void );
	virtual void DebugShowAnimState( int iStartLine );

	void OnNewModel( void );

	// Gestures.
	void		StartGesture( int iGestureSlot, Activity iGestureActivity, bool bLoop = false );
	void		StopGesture( int iGestureSlot, float flFadeOut = 0.0f );
	void		StopAllGestures();

	virtual void OnGestureStart( int iGestureSlot, Activity iGestureActivity, int iGestureSequence );
	virtual void OnGestureStop( int iGestureSlot );

	bool		IsGestureSlotActive( int iGestureSlot ) const;
	Activity	GetGestureSlotActivity( int iGestureSlot ) const;
	bool		IsGestureSlotComplete( int iGestureSlot, Activity iGestureActivity = ACT_INVALID );
	bool		IsGestureSlotPlaying( int iGestureSlot, Activity iGestureActivity );
	CAnimationLayer *GetGestureAnimLayer( int iGestureSlot );
	void		DebugGestureInfo( void );

	// Feet.
	bool	m_bForceAimYaw;

	// Need to get access to this so that the client.dll can report it's animation state when submitting bugs.
	const MultiPlayerPoseData_t* GetPoseParameterData() const { return &m_PoseParameterData; }

protected:

	virtual void Init( CBasePlayer *pPlayer ); 
	CBasePlayer *GetBasePlayer( void )				{ return m_pPlayer; }

	// Allow inheriting classes to override SelectWeightedSequence
	virtual int SelectWeightedSequence( Activity activity ) { return GetBasePlayer()->SelectWeightedSequence( activity ); }
	virtual void RestartMainSequence();
	virtual int  GetGestureSequence( int iGestureSlot, Activity iGestureActivity, CBasePlayer *pPlayer );

	void GetOuterAbsVelocity( Vector& vel );
	float GetOuterXYSpeed();

	virtual bool HandleJumping( Activity &idealActivity );
	virtual bool HandleDucking( Activity &idealActivity );
	virtual bool HandleMoving( Activity &idealActivity );
	virtual bool HandleSwimming( Activity &idealActivity );
	virtual bool HandleDying( Activity &idealActivity );

	// Gesture Slots
private:
	bool	InitGestureSlots( void );
	void	ShutdownGestureSlots( void );
	void	ResetGestureSlots( void );
	void	ResetGestureSlot( int iGestureSlot );
	int		RestartGesture( int iGestureSlot, Activity iGestureActivity, bool bLoop = false, bool bAutoKill = true );
	void	AddToGestureSlot( int iGestureSlot, Activity iGestureActivity, int iGestureSequence, bool bLoop, bool bAutoKill );
	void	AddVCDSequenceToGestureSlot( int iGestureSlot, int iGestureSequence, bool bLoop = false, bool bAutoKill = true );
	void	ComputeGestureSequence( CStudioHdr *pStudioHdr );
	void	UpdateGestureSlot( CStudioHdr *pStudioHdr, int iGestureSlot );

#ifdef CLIENT_DLL
	void	RunGestureSlotAnimEventsToCompletion( GestureSlot_t *pGesture );
#endif

	CUtlVector<GestureSlot_t>		m_aGestureSlots;

protected:


	virtual void PlayFlinchGesture( Activity iActivity );

	virtual float CalcMovementPlaybackRate( bool *bIsMoving );

	// Pose paramters.
	bool				SetupPoseParameters( CStudioHdr *pStudioHdr );
	virtual void		ComputePoseParam_MoveYaw( CStudioHdr *pStudioHdr );
	virtual void		ComputePoseParam_AimPitch( CStudioHdr *pStudioHdr );
	virtual void		ComputePoseParam_AimYaw( CStudioHdr *pStudioHdr );
	void				ComputePoseParam_BodyHeight( CStudioHdr *pStudioHdr );
	virtual void		EstimateYaw( void );
	void				ConvergeYawAngles( float flGoalYaw, float flYawRate, float flDeltaTime, float &flCurrentYaw );

	virtual float GetCurrentMaxGroundSpeed();
	virtual void ComputeSequences( CStudioHdr *pStudioHdr );
	virtual void ComputeMainSequence();
	void UpdateInterpolators();
	void ResetGroundSpeed( void );
	float GetInterpolatedGroundSpeed( void );

	void ComputeFireSequence();
	void ComputeDeployedSequence();

	bool ShouldUpdateAnimState();

	void				DebugShowAnimStateForPlayer( bool bIsServer );
	void				DebugShowEyeYaw( void );

// Client specific.
#ifdef CLIENT_DLL

	// Debug.
	void				DebugShowActivity( Activity activity );

#endif

protected:

	CBasePlayer	*m_pPlayer;

	QAngle				m_angRender;

	// Pose parameters.
	bool						m_bPoseParameterInit;
	MultiPlayerPoseData_t		m_PoseParameterData;
	DebugPlayerAnimData_t		m_DebugAnimData;

	bool						m_bCurrentFeetYawInitialized;
	float						m_flLastAnimationStateClearTime;
	
	float m_flEyeYaw;
	float m_flEyePitch;
	float m_flGoalFeetYaw;
	float m_flCurrentFeetYaw;
	float m_flLastAimTurnTime;

	// Jumping.
	bool	m_bJumping;
	float	m_flJumpStartTime;	
	bool	m_bFirstJumpFrame;

	// Swimming.
	bool	m_bInSwim;
	bool	m_bFirstSwimFrame;

	// Dying
	bool	m_bDying;
	bool	m_bFirstDyingFrame;

	// Specific full-body sequence to play
	int		m_nSpecificMainSequence;

	// Weapon data.
	CHandle<CBaseCombatWeapon>	m_hActiveWeapon;

	// Ground speed interpolators.
#ifdef CLIENT_DLL
	float m_flLastGroundSpeedUpdateTime;
	CInterpolatedVar<float> m_iv_flMaxGroundSpeed;
#endif
	float m_flMaxGroundSpeed;

private:

	// Current "main" activity that we're playing
#ifdef GAME_DLL
	Activity m_eCurrentMainSequenceActivity;
#else
	Activity m_eDerivedMainSequenceActivity;		// client version derived from networked sequence
#endif

};

// If this is set, then the game code needs to make sure to send player animation events
// to the local player if he's the one being watched.
extern ConVar cl_showanimstate;

#endif // DOD_PLAYERANIMSTATE_H